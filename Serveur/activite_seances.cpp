#include "activite.h"
#include "base.h"
#include "employeerepository.h"
#include "refus.h"
#include "taskcatalog.h"
#include <QJsonArray>
#include <algorithm>

namespace {
const QString kActif = QStringLiteral("Actif");
const QString kArret = QStringLiteral("Arrêt inattendu (PC éteint ou application fermée)");
constexpr int kTolerance = 120;

QString iso(const QDateTime &t)
{
    return t.isValid() ? t.toString(Qt::ISODate) : QString();
}
QDateTime debutDuJour(const QDate &jour)
{
    return QDateTime(jour, QTime(0, 0));
}
const QSet<QString> kSujets{QStringLiteral("seances"), QStringLiteral("taches"), QStringLiteral("journal"),
    QStringLiteral("pointages"), QStringLiteral("badges")};
}

void Activite::enregistrerSeances(Operations &ops)
{
    ops.ajouter("seances.ouvrir", Acces::Employe, true, [this](const Appelant &a, const QJsonObject &o) {
        return ouvrir(a, o);
    });
    ops.ajouter("seances.enregistrer", Acces::Employe, true, [this](const Appelant &a, const QJsonObject &o) {
        return sauver(a, o, false);
    });
    ops.ajouter("seances.fermer", Acces::Employe, true, [this](const Appelant &a, const QJsonObject &o) {
        return sauver(a, o, true);
    });
    ops.ajouter("seances.liste", Acces::Admin, false, [this](const Appelant &, const QJsonObject &o) {
        const QDate jour = QDate::fromString(o.value("jour").toString(), Qt::ISODate);
        return seances(jour.isValid() ? jour : heure().date());
    });
    ops.ajouter("seances.semaine", Acces::Admin, false, [this](const Appelant &, const QJsonObject &o) {
        return semaine(o.value("employe").toInt(), std::clamp(o.value("jours").toInt(7), 1, 31));
    });
}

Resultat Activite::ouvrir(const Appelant &appelant, const QJsonObject &args)
{
    const Employee employe = EmployeeRepository().findEmployee(appelant.employe);
    const QDateTime maintenant = heure();
    const QSet<int> ouvertes = connexions();

    // Heures comptées pendant une coupure plus longue que la connexion, gardées par le poste.
    const QJsonObject reprise = args.value("reprise").toObject();
    QSqlQuery q = Base::executer(
        QStringLiteral("SELECT id, vue FROM seances_travail WHERE employee_id = ? AND fin IS NULL"),
        {appelant.employe});
    QList<int> anciennes;
    while (q.next()) {
        const int id = q.value(0).toInt(), tenue = m_tenues.value(id);
        if (tenue && tenue != appelant.connexion && ouvertes.contains(tenue)) {
            throw Refus(Erreur::Conflit, QStringLiteral("Votre journée est déjà ouverte sur un autre poste."));
        }
        if (reprise.value("id").toInt() != id) {
            clore(id, appelant.employe, q.value(1).toDateTime(), kArret);
        }
        anciennes.append(id);
    }
    if (!reprise.isEmpty()) {
        rattraper(appelant.employe, reprise);
    }

    QJsonObject r;
    const QDateTime aujourdhui = debutDuJour(maintenant.date());
    q = Base::executer(QStringLiteral("SELECT COUNT(*), SUM(CASE WHEN debut >= ? THEN 1 ELSE 0 END), "
                                      "SUM(CASE WHEN debut >= ? THEN travail ELSE 0 END), "
                                      "SUM(CASE WHEN debut >= ? THEN pause ELSE 0 END) "
                                      "FROM seances_travail WHERE employee_id = ?"),
        {aujourdhui, aujourdhui, aujourdhui, appelant.employe});
    q.next();
    r.insert("jamais", q.value(0).toInt());
    r.insert("avant", q.value(1).toInt());
    r.insert("travailAvant", q.value(2).toInt());
    r.insert("pauseAvant", q.value(3).toInt());

    premieresTaches(employe);
    const int id = Base::suivant(QStringLiteral("seances_travail"));
    const QString via = appelant.badge ? QStringLiteral("BADGE") : QStringLiteral("LIGNE");
    Base::executer(QStringLiteral("INSERT INTO seances_travail(id, employee_id, etat, debut, vue, via) "
                                  "VALUES(?, ?, ?, ?, ?, ?)"),
        {id, appelant.employe, kActif, maintenant, maintenant, via});
    noter(appelant.employe, {}, QStringLiteral("Connexion"), maintenant);
    passer(appelant.employe, true, via);
    r.insert("id", id);
    r.insert("debut", iso(maintenant));
    r.insert("via", via);

    Resultat resultat = Resultat::reussi(r, kSujets + QSet<QString>{QStringLiteral("employes")});
    resultat.apres = [this, id, anciennes, connexion = appelant.connexion] {
        for (const int ancienne : anciennes) {
            m_tenues.remove(ancienne);
        }
        m_tenues.insert(id, connexion);
    };
    return resultat;
}

// Les compteurs arrivent en totaux : rejouer un envoi, ou en perdre un, ne fausse jamais les heures.
void Activite::cumuler(int seance, int plafond, const QJsonObject &args)
{
    const auto total = [&](const char *nom) {
        return std::clamp(args.value(QLatin1String(nom)).toInt(), 0, std::max(0, plafond));
    };
    Base::executer(QStringLiteral("UPDATE seances_travail SET travail = GREATEST(travail, ?), "
                                  "pause = GREATEST(pause, ?), inactif = GREATEST(inactif, ?), "
                                  "hors_poste = GREATEST(hors_poste, ?) WHERE id = ?"),
        {total("travail"), total("pause"), total("inactif"), total("horsPoste"), seance});
}

bool Activite::avancerTache(int employe, int plafond, const QJsonObject &args)
{
    const int tache = args.value("tache").toInt();
    if (!tache) {
        return false;
    }
    Base::executer(QStringLiteral("UPDATE taches_employe SET passe = GREATEST(passe, LEAST(?, passe + ?)) "
                                  "WHERE id = ? AND employee_id = ? AND etat = 1"),
        {args.value("passe").toInt(), plafond, tache, employe});
    return true;
}

// Travail fait pendant une coupure et remis plus tard, même si la journée a été reprise ailleurs entre-temps.
// Il ne dépasse jamais le début de la séance suivante : aucune heure n'est comptée deux fois.
void Activite::rattraper(int employe, const QJsonObject &args)
{
    const int id = args.value("id").toInt();
    QSqlQuery q = Base::executer(
        QStringLiteral("SELECT debut, vue, fin, motif_fin, (SELECT MIN(s.debut) FROM seances_travail s "
                       "WHERE s.employee_id = t.employee_id AND s.id > t.id) "
                       "FROM seances_travail t WHERE id = ? AND employee_id = ?"),
        {id, employe});
    if (!q.next()) {
        return;
    }
    const QDateTime maintenant = heure(), debut = q.value(0).toDateTime(), fin = q.value(2).toDateTime(),
                    suivante = q.value(4).toDateTime();
    const bool ouverte = q.value(2).isNull(), interrompue = ouverte || q.value(3).toString() == kArret;
    const QDateTime connue = ouverte ? q.value(1).toDateTime() : fin;
    q.finish();
    QDateTime limite = connue;
    if (interrompue) {
        const QDateTime vue = QDateTime::fromString(args.value("vue").toString(), Qt::ISODate);
        limite = vue.isValid() ? vue : ouverte ? connue : maintenant;
        limite = std::clamp(limite, std::min(connue, maintenant), maintenant);
        if (suivante.isValid()) {
            limite = std::max(debut, std::min(limite, suivante));
        }
    }
    const int plafond = int(debut.secsTo(limite)) + (suivante.isValid() ? 0 : kTolerance);
    cumuler(id, plafond, args);
    avancerTache(employe, plafond, args);
    noterRetard(employe, debut, args.value("notes").toArray());
    if (!interrompue) {
        return;
    }
    const QString motif = args.value("motif").toString().trimmed().left(150);
    Base::executer(QStringLiteral("UPDATE seances_travail SET fin = ?, vue = ?, motif_fin = ? WHERE id = ?"),
        {limite, limite, motif.isEmpty() ? kArret : motif, id});
    if (!motif.isEmpty()) {
        noter(employe, {}, QStringLiteral("Déconnexion : ") + motif, limite);
        partir(employe, limite, suivante);
    } else if (ouverte) {
        noter(employe, {}, kArret, limite);
    }
    majPointage(employe, limite.date());
}

void Activite::clore(int seance, int employe, const QDateTime &fin, const QString &motif)
{
    Base::executer(QStringLiteral("UPDATE seances_travail SET fin = ?, motif_fin = ? WHERE id = ? AND fin IS NULL"),
        {fin, motif, seance});
    noter(employe, {}, motif, fin);
    majPointage(employe, fin.date());
}

Resultat Activite::sauver(const Appelant &appelant, const QJsonObject &args, bool fermer)
{
    static const QStringList etats{
        kActif, QStringLiteral("En pause"), QStringLiteral("Inactif"), QStringLiteral("PC coupé")};
    const int id = args.value("id").toInt();
    QSqlQuery q = Base::executer(
        QStringLiteral("SELECT debut, fin, etat FROM seances_travail WHERE id = ? AND employee_id = ?"),
        {id, appelant.employe});
    if (!q.next()) {
        throw Refus(Erreur::Introuvable, QStringLiteral("Cette séance de travail n'existe plus."));
    }
    if (!q.value(1).isNull()) {
        rattraper(appelant.employe, args);
        return Resultat::reussi(QJsonObject{{"terminee", true}}, kSujets);
    }
    const QDateTime maintenant = heure(), debut = q.value(0).toDateTime();
    const QString etat = etats.contains(args.value("etat").toString()) ? args.value("etat").toString()
                                                                      : q.value(2).toString();
    const int plafond = int(debut.secsTo(maintenant)) + kTolerance;
    cumuler(id, plafond, args);
    Base::executer(QStringLiteral("UPDATE seances_travail SET etat = ?, vue = ? WHERE id = ?"), {etat, maintenant, id});
    QSet<QString> sujets{QStringLiteral("seances")};
    if (avancerTache(appelant.employe, plafond, args)) {
        sujets.insert(QStringLiteral("taches"));
    }
    if (noterRetard(appelant.employe, debut, args.value("notes").toArray())) {
        sujets.insert(QStringLiteral("journal"));
    }
    if (fermer) {
        const QString motif = args.value("motif").toString().trimmed().left(150);
        Base::executer(
            QStringLiteral("UPDATE seances_travail SET fin = ?, motif_fin = ? WHERE id = ?"), {maintenant, motif, id});
        noter(appelant.employe, {}, QStringLiteral("Déconnexion : ") + motif, maintenant);
        passer(appelant.employe, false, appelant.badge ? QStringLiteral("BADGE") : QStringLiteral("LIGNE"));
        majPointage(appelant.employe, maintenant.date());
        sujets = kSujets;
    }
    Resultat r = Resultat::reussi(QJsonObject{{"terminee", false}}, sujets);
    r.apres = [this, id, fermer, connexion = appelant.connexion] {
        if (fermer) {
            m_tenues.remove(id);
        } else {
            m_tenues.insert(id, connexion);
        }
    };
    return r;
}

// Lignes de journal écrites pendant une coupure ; un second envoi ne les double pas.
bool Activite::noterRetard(int employe, const QDateTime &debut, const QJsonArray &notes)
{
    bool ajout = false;
    for (qsizetype i = 0; i < std::min<qsizetype>(notes.size(), 100); ++i) {
        const QJsonObject note = notes.at(i).toObject();
        const QString texte = note.value("texte").toString().trimmed().left(500);
        const QDateTime date = QDateTime::fromString(note.value("le").toString(), Qt::ISODate);
        const QDateTime le = std::clamp(date.isValid() ? date : heure(), std::min(debut, heure()), heure());
        if (texte.isEmpty()
            || Base::executer(QStringLiteral("SELECT 1 FROM journal WHERE employee_id = ? AND texte = ? "
                                             "AND le BETWEEN ? AND ?"),
                {employe, texte, le.addSecs(-3), le.addSecs(3)})
                   .next()) {
            continue;
        }
        noter(employe, {}, texte, le);
        ajout = true;
    }
    return ajout;
}

Resultat Activite::seances(const QDate &jour)
{
    const QSet<int> ouvertes = connexions();
    QJsonArray liste;
    QSqlQuery q = Base::executer(
        QStringLiteral("SELECT s.id, s.employee_id, e.position, s.etat, s.debut, s.vue, s.fin, s.motif_fin, s.travail, "
                       "s.pause, s.inactif, s.hors_poste, s.via, (SELECT MIN(t.titre) FROM taches_employe t "
                       "WHERE t.employee_id = s.employee_id AND t.etat = 1) "
                       "FROM seances_travail s JOIN employees e ON e.id = s.employee_id "
                       "WHERE s.debut < ? AND (s.vue >= ? OR s.fin >= ?) ORDER BY s.debut DESC, s.id DESC"),
        {debutDuJour(jour.addDays(1)), debutDuJour(jour), debutDuJour(jour)});
    while (q.next()) {
        const int id = q.value(0).toInt();
        const bool finie = !q.value(6).isNull();
        liste.append(QJsonObject{{"id", id}, {"employe", q.value(1).toInt()}, {"poste", q.value(2).toString()},
            {"etat", q.value(3).toString()}, {"debut", iso(q.value(4).toDateTime())},
            {"vue", iso(q.value(5).toDateTime())}, {"fin", iso(q.value(6).toDateTime())},
            {"motif", q.value(7).toString()}, {"travail", q.value(8).toInt()}, {"pause", q.value(9).toInt()},
            {"inactif", q.value(10).toInt()}, {"horsPoste", q.value(11).toInt()}, {"via", q.value(12).toString()},
            {"tache", finie ? QString() : q.value(13).toString()},
            {"enLigne", !finie && ouvertes.contains(m_tenues.value(id))}});
    }
    return Resultat::reussi(liste);
}

Resultat Activite::semaine(int employe, int jours)
{
    const QDate premier = heure().date().addDays(1 - jours);
    QVector<int> travail(jours, 0);
    QSqlQuery q = Base::executer(QStringLiteral("SELECT TRUNC(debut), SUM(travail) FROM seances_travail "
                                                "WHERE employee_id = ? AND debut >= ? GROUP BY TRUNC(debut)"),
        {employe, debutDuJour(premier)});
    while (q.next()) {
        const qint64 i = premier.daysTo(q.value(0).toDate());
        if (i >= 0 && i < jours) {
            travail[i] = q.value(1).toInt();
        }
    }
    QJsonArray liste;
    for (const int secondes : travail) {
        liste.append(secondes);
    }
    return Resultat::reussi(liste);
}

void Activite::premieresTaches(const Employee &employe)
{
    QSqlQuery q = Base::executer(QStringLiteral("SELECT COUNT(*) FROM taches_employe WHERE employee_id = ?"), {employe.id()});
    if (q.next() && q.value(0).toInt()) {
        return;
    }
    int charge = employe.load();
    for (const TaskModel &m : TaskCatalog::forSpecialty(employe.specialty())) {
        const int ajout = EmployeeRepository::taskLoad((m.minutes + 59) / 60);
        const bool compte = employe.available() && charge + ajout <= 100;
        charge += compte ? ajout : 0;
        Base::executer(QStringLiteral("INSERT INTO taches_employe(id, employee_id, titre, specialite, details, etapes, "
                                      "prevu, charge, creee_le) VALUES(?, ?, ?, ?, ?, ?, ?, ?, ?)"),
            {Base::suivant(QStringLiteral("taches_employe")), employe.id(), m.title, employe.specialty(), m.details,
                m.steps.join('\n'), m.minutes * 60, compte ? ajout : 0, heure()});
    }
}
