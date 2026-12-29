#include "activite.h"
#include "badgeservice.h"
#include "base.h"
#include "employeerepository.h"
#include "notifications.h"
#include "refus.h"
#include <QJsonArray>
#include <QMap>
#include <algorithm>

namespace {
const QString kArrivee = QStringLiteral("ARRIVEE"), kDepart = QStringLiteral("DEPART");
const QString kBadge = QStringLiteral("BADGE"), kLigne = QStringLiteral("LIGNE");
const QSet<QString> kSujets{QStringLiteral("badges"), QStringLiteral("pointages"), QStringLiteral("journal")};

QString minute(const QDateTime &t)
{
    return t.time().toString(QStringLiteral("HH:mm"));
}

// Une journée reconstituée à partir des passages enregistrés.
class Journee {
public:
    QDateTime arrivee, depart;
    int pause = 0;

    void ajouter(const QString &sens, const QDateTime &le)
    {
        if (sens != kArrivee) {
            depart = arrivee.isValid() ? le : depart;
        } else if (!arrivee.isValid()) {
            arrivee = le;
        } else if (depart.isValid()) {
            pause += std::max(0, int(depart.secsTo(le) / 60));
            depart = QDateTime();
        }
    }
};
}

void Activite::enregistrerBadges(Operations &ops)
{
    ops.ajouter("pointages.liste", Acces::Admin, false, [this](const Appelant &, const QJsonObject &) {
        return pointages();
    });
    ops.ajouter("pointages.corriger", Acces::Admin, true, [this](const Appelant &, const QJsonObject &o) {
        return corriger(o);
    });
    ops.ajouter("badges.liste", Acces::Admin, false, [this](const Appelant &, const QJsonObject &) {
        return badges();
    });
    ops.ajouter("badges.associer", Acces::Admin, true, [this](const Appelant &, const QJsonObject &o) {
        return associer(BadgeService::normalize(o.value("uid").toString()), o.value("employe").toInt());
    });
    ops.ajouter("badges.retirer", Acces::Admin, true, [](const Appelant &, const QJsonObject &o) {
        QSqlQuery q = Base::executer(
            QStringLiteral("DELETE FROM employee_badges WHERE employee_id = ?"), {o.value("employe").toInt()});
        if (!q.numRowsAffected()) {
            throw Refus(Erreur::Introuvable, QStringLiteral("Cet employé n'a pas de badge."));
        }
        return Resultat::reussi({}, {QStringLiteral("badges")});
    });
    ops.ajouter("badges.administrateur", Acces::Admin, true, [](const Appelant &a, const QJsonObject &o) {
        const QString uid = BadgeService::normalize(o.value("uid").toString());
        if (!o.value("uid").toString().isEmpty() && uid.isEmpty()) {
            throw Refus(Erreur::Invalide, QStringLiteral("Numéro de badge invalide (4 à 20 caractères 0-9, A-F)."));
        }
        if (Base::executer(QStringLiteral("SELECT 1 FROM employee_badges WHERE uid_badge = ?"), {uid}).next()) {
            throw Refus(Erreur::Conflit, QStringLiteral("Ce badge est déjà associé à un employé."));
        }
        Base::executer(QStringLiteral("DELETE FROM parametres WHERE nom IN ('admin_badge', 'admin_badge_compte')"));
        if (!uid.isEmpty()) {
            Base::executer(QStringLiteral("INSERT INTO parametres(nom, valeur) VALUES('admin_badge', ?)"), {uid});
            Base::executer(QStringLiteral("INSERT INTO parametres(nom, valeur) VALUES('admin_badge_compte', ?)"),
                {QString::number(a.compte)});
        }
        return Resultat::reussi({}, {QStringLiteral("badges"), QStringLiteral("parametres")});
    });
    ops.ajouter("badges.scanner", Acces::Admin, true, [this](const Appelant &, const QJsonObject &o) {
        return scan(BadgeService::normalize(o.value("uid").toString()));
    });
    // L'employé présente son propre badge pour quitter le bureau.
    ops.ajouter("seances.badge", Acces::Employe, true, [this](const Appelant &a, const QJsonObject &o) {
        const QString uid = BadgeService::normalize(o.value("uid").toString());
        if (uid.isEmpty()
            || !Base::executer(QStringLiteral("SELECT 1 FROM employee_badges WHERE uid_badge = ? AND employee_id = ?"),
                {uid, a.employe})
                    .next()) {
            return Resultat::reussi(QJsonObject{{"reponse", "NO;Autre badge"}});
        }
        bool arrivee = false;
        const QString reponse = scanner(a.employe, uid, &arrivee);
        return Resultat::reussi(QJsonObject{{"reponse", reponse}, {"arrivee", arrivee}}, kSujets);
    });
}

bool Activite::present(int employe, int *secondes)
{
    const QDateTime maintenant = heure();
    QSqlQuery q = Base::executer(
        QStringLiteral("SELECT sens, date_scan FROM badge_scans WHERE employee_id = ? AND date_scan >= ? "
                       "AND date_scan < ? AND sens <> 'REFUSE' ORDER BY date_scan DESC, id DESC"),
        {employe, QDateTime(maintenant.date(), QTime(0, 0)), QDateTime(maintenant.date().addDays(1), QTime(0, 0))});
    if (!q.next()) {
        return false;
    }
    if (secondes) {
        *secondes = int(q.value(1).toDateTime().secsTo(maintenant));
    }
    return q.value(0).toString() == kArrivee;
}

// Enregistre une entrée ou une sortie, sauf si la personne est déjà dans cet état.
bool Activite::passer(int employe, bool arrivee, const QString &origine)
{
    if (present(employe) == arrivee) {
        return false;
    }
    pointer(employe, arrivee, origine, heure());
    majPointage(employe, heure().date());
    return true;
}

void Activite::pointer(int employe, bool arrivee, const QString &origine, const QDateTime &le)
{
    const QString sens = arrivee ? kArrivee : kDepart;
    Base::executer(QStringLiteral("INSERT INTO badge_scans(id, uid_badge, employee_id, sens, date_scan) "
                                  "VALUES(?, ?, ?, ?, ?)"),
        {Base::suivant(QStringLiteral("badge_scans")), origine, employe, sens, le});
    QSqlQuery q = Base::executer(QStringLiteral("SELECT name FROM employees WHERE id = ?"), {employe});
    passage(employe, q.next() ? q.value(0).toString() : QString(), origine == kLigne ? kLigne : kBadge, sens, {}, le);
}

// Départ fait pendant une coupure, connu seulement plus tard : il prend sa place parmi les passages du jour.
void Activite::partir(int employe, const QDateTime &le, const QDateTime &seanceSuivante)
{
    const QDateTime demain(le.date().addDays(1), QTime(0, 0));
    QString avant, apres;
    QDateTime prochain;
    QSqlQuery q = Base::executer(
        QStringLiteral("SELECT sens, date_scan FROM badge_scans WHERE employee_id = ? AND date_scan >= ? "
                       "AND date_scan < ? AND sens <> 'REFUSE' ORDER BY date_scan, id"),
        {employe, QDateTime(le.date(), QTime(0, 0)), demain});
    while (q.next() && apres.isEmpty()) {
        if (q.value(1).toDateTime() <= le) {
            avant = q.value(0).toString();
        } else {
            apres = q.value(0).toString();
            prochain = q.value(1).toDateTime();
        }
    }
    const bool revenu = seanceSuivante.isValid() && seanceSuivante < demain;
    if (avant != kArrivee || (apres == kDepart && !(revenu && seanceSuivante <= prochain))) {
        return;
    }
    pointer(employe, false, kLigne, le);
    if (revenu && apres != kArrivee) {
        pointer(employe, true, kLigne, seanceSuivante);
    }
}

void Activite::majPointage(int employe, const QDate &jour)
{
    const QDateTime debut(jour, QTime(0, 0)), fin(jour.addDays(1), QTime(0, 0));
    Journee journee;
    QSqlQuery q = Base::executer(
        QStringLiteral("SELECT sens, date_scan FROM badge_scans WHERE employee_id = ? AND date_scan >= ? "
                       "AND date_scan < ? AND sens <> 'REFUSE' ORDER BY date_scan, id"),
        {employe, debut, fin});
    while (q.next()) {
        journee.ajouter(q.value(0).toString(), q.value(1).toDateTime());
    }
    if (!journee.arrivee.isValid()) {
        return;
    }
    q = Base::executer(QStringLiteral("SELECT NVL(SUM(pause), 0) FROM seances_travail "
                                      "WHERE employee_id = ? AND debut >= ? AND debut < ?"),
        {employe, debut, fin});
    const int pause = std::min(1440, journee.pause + (q.next() ? q.value(0).toInt() / 60 : 0));
    Base::executer(QStringLiteral("DELETE FROM pointages WHERE employee_id = ? AND jour = ?"), {employe, jour});
    Base::executer(QStringLiteral("INSERT INTO pointages(employee_id, jour, arrivee, depart, pause, note_le) "
                                  "VALUES(?, ?, ?, ?, ?, ?)"),
        {employe, jour, minute(journee.arrivee),
            journee.depart.isValid() ? minute(journee.depart) : QString(), pause, heure()});
}

Resultat Activite::pointages()
{
    class Ligne {
    public:
        QString nom, arrivee, depart;
        int pause = 0;
    };
    QMap<QPair<QDate, int>, Ligne> jours;
    // Passages d'avant la mise en réseau : aucune ligne de pointage n'existe pour ces journées.
    QMap<QPair<QDate, int>, QPair<QString, Journee>> anciens;
    QSqlQuery q = Base::executer(
        QStringLiteral("SELECT s.employee_id, e.name, s.sens, s.date_scan FROM badge_scans s "
                       "JOIN employees e ON e.id = s.employee_id WHERE s.sens <> 'REFUSE' AND NOT EXISTS "
                       "(SELECT 1 FROM pointages p WHERE p.employee_id = s.employee_id AND p.jour = TRUNC(s.date_scan)) "
                       "ORDER BY s.date_scan, s.id"));
    while (q.next()) {
        const QDateTime le = q.value(3).toDateTime();
        auto &ancien = anciens[{le.date(), q.value(0).toInt()}];
        ancien.first = q.value(1).toString();
        ancien.second.ajouter(q.value(2).toString(), le);
    }
    for (auto it = anciens.cbegin(); it != anciens.cend(); ++it) {
        const Journee &j = it->second;
        if (j.arrivee.isValid()) {
            jours.insert(it.key(), {it->first, minute(j.arrivee), j.depart.isValid() ? minute(j.depart) : QString(), j.pause});
        }
    }
    q = Base::executer(QStringLiteral("SELECT p.employee_id, e.name, p.jour, p.arrivee, p.depart, p.pause "
                                      "FROM pointages p JOIN employees e ON e.id = p.employee_id"));
    while (q.next()) {
        jours.insert({q.value(2).toDate(), q.value(0).toInt()},
            {q.value(1).toString(), q.value(3).toString(), q.value(4).toString(), q.value(5).toInt()});
    }
    QJsonArray liste;
    for (auto it = jours.cbegin(); it != jours.cend(); ++it) {
        liste.append(QJsonObject{{"employe", it.key().second}, {"nom", it->nom},
            {"jour", it.key().first.toString(Qt::ISODate)}, {"arrivee", it->arrivee}, {"depart", it->depart},
            {"pause", it->pause}});
    }
    return Resultat::reussi(liste);
}

Resultat Activite::corriger(const QJsonObject &args)
{
    const int employe = args.value("employe").toInt();
    const QDate jour = QDate::fromString(args.value("jour").toString(), Qt::ISODate);
    const QTime depart = QTime::fromString(args.value("depart").toString(), QStringLiteral("HH:mm"));
    if (!jour.isValid() || !depart.isValid() || QDateTime(jour, depart) > heure()) {
        throw Refus(Erreur::Invalide, QStringLiteral("L'heure de départ n'est pas valide."));
    }
    QTime arrivee;
    int pause = 0;
    const QJsonArray liste = pointages().donnees.toArray();
    for (const QJsonValue &v : liste) {
        const QJsonObject o = v.toObject();
        if (o.value("employe").toInt() == employe && o.value("jour").toString() == jour.toString(Qt::ISODate)) {
            arrivee = QTime::fromString(o.value("arrivee").toString(), QStringLiteral("HH:mm"));
            pause = o.value("pause").toInt();
        }
    }
    if (!arrivee.isValid()) {
        throw Refus(Erreur::Introuvable, QStringLiteral("Aucune arrivée n'est enregistrée ce jour-là."));
    }
    if (arrivee.secsTo(depart) <= pause * 60) {
        throw Refus(Erreur::Invalide, QStringLiteral("Le départ doit suivre l'arrivée et la pause."));
    }
    // Une sortie enregistrée plus tard que la correction la contredirait.
    Base::executer(QStringLiteral("DELETE FROM badge_scans WHERE employee_id = ? AND sens = 'DEPART' "
                                  "AND date_scan >= ? AND date_scan < ?"),
        {employe, QDateTime(jour, depart), QDateTime(jour.addDays(1), QTime(0, 0))});
    Base::executer(QStringLiteral("INSERT INTO badge_scans(id, uid_badge, employee_id, sens, date_scan) "
                                  "VALUES(?, 'CORRECTION', ?, 'DEPART', ?)"),
        {Base::suivant(QStringLiteral("badge_scans")), employe, QDateTime(jour, depart)});
    majPointage(employe, jour);
    return Resultat::reussi({}, {QStringLiteral("pointages"), QStringLiteral("badges")}, {employe});
}

int Activite::travailBadge(int employe)
{
    QSqlQuery q = Base::executer(QStringLiteral("SELECT sens, date_scan FROM badge_scans WHERE employee_id = ? "
                                                "AND date_scan >= ? AND sens <> 'REFUSE' ORDER BY date_scan, id"),
        {employe, QDateTime(heure().date(), QTime(0, 0))});
    qint64 secondes = 0;
    QDateTime entree;
    while (q.next()) {
        if (q.value(0).toString() == kArrivee) {
            entree = q.value(1).toDateTime();
        } else if (entree.isValid()) {
            secondes += entree.secsTo(q.value(1).toDateTime());
            entree = QDateTime();
        }
    }
    return int(secondes / 60);
}

QString Activite::scanner(int employe, const QString &uid, bool *arrivee)
{
    QSqlQuery q = Base::executer(QStringLiteral("SELECT name FROM employees WHERE id = ?"), {employe});
    q.next();
    const QString nom = BadgeService::plain(q.value(0).toString().section(' ', 0, 0), 10);
    int depuis = -1;
    const bool dedans = present(employe, &depuis);
    if (depuis >= 0 && depuis < 5) {
        return QStringLiteral("WAIT;") + nom;
    }
    *arrivee = !dedans;
    passer(employe, *arrivee, uid);
    if (*arrivee) {
        return QStringLiteral("IN;%1;%2").arg(nom, minute(heure()));
    }
    const int minutes = travailBadge(employe);
    return QStringLiteral("OUT;%1;%2h%3").arg(nom).arg(minutes / 60).arg(minutes % 60, 2, 10, QChar('0'));
}

Resultat Activite::scan(const QString &uid)
{
    if (uid.isEmpty()) {
        passage(0, QStringLiteral("Badge illisible"), kBadge, QStringLiteral("REFUSE"), {});
        return Resultat::reussi(QJsonObject{{"reponse", "NO;Badge illisible"}, {"refuse", true}}, kSujets);
    }
    if (Base::executer(QStringLiteral("SELECT 1 FROM parametres WHERE nom = 'admin_badge' AND valeur = ?"), {uid}).next()) {
        return Resultat::reussi(
            QJsonObject{{"reponse", QStringLiteral("IN;Admin;") + minute(heure())}, {"administrateur", true}});
    }
    QSqlQuery q = Base::executer(QStringLiteral("SELECT employee_id FROM employee_badges WHERE uid_badge = ?"), {uid});
    if (!q.next()) {
        Base::executer(QStringLiteral("INSERT INTO badge_scans(id, uid_badge, sens, date_scan) VALUES(?, ?, 'REFUSE', ?)"),
            {Base::suivant(QStringLiteral("badge_scans")), uid, heure()});
        refuser(QStringLiteral("Test accès non autorisé"), kBadge, uid);
        Resultat r = Resultat::reussi(QJsonObject{{"reponse", "NO;Badge inconnu"}, {"refuse", true}}, kSujets);
        Notifications::administrateurs(
            r, QStringLiteral("Badge refusé"), QStringLiteral("Badge inconnu : ") + uid, QStringLiteral("badges"));
        return r;
    }
    const int employe = q.value(0).toInt();
    bool arrivee = false;
    const QString reponse = scanner(employe, uid, &arrivee);
    const bool attente = reponse.startsWith(QLatin1String("WAIT"));
    return Resultat::reussi(
        QJsonObject{{"reponse", reponse}, {"employe", attente ? 0 : employe}, {"arrivee", arrivee}}, kSujets);
}

Resultat Activite::badges()
{
    QJsonArray liste;
    QSqlQuery q = Base::executer(QStringLiteral("SELECT b.uid_badge, b.employee_id, e.name FROM employee_badges b "
                                                "JOIN employees e ON e.id = b.employee_id ORDER BY UPPER(e.name)"));
    while (q.next()) {
        liste.append(QJsonObject{{"uid", q.value(0).toString()}, {"employe", q.value(1).toInt()},
            {"nom", q.value(2).toString()}, {"dedans", present(q.value(1).toInt())}});
    }
    q = Base::executer(QStringLiteral("SELECT valeur FROM parametres WHERE nom = 'admin_badge'"));
    return Resultat::reussi(
        QJsonObject{{"badges", liste}, {"administrateur", q.next() ? q.value(0).toString() : QString()}});
}

Resultat Activite::associer(const QString &uid, int employe)
{
    if (uid.isEmpty()) {
        throw Refus(Erreur::Invalide, QStringLiteral("Numéro de badge invalide (4 à 20 caractères 0-9, A-F)."));
    }
    EmployeeRepository().findEmployee(employe);
    if (Base::executer(QStringLiteral("SELECT 1 FROM parametres WHERE nom = 'admin_badge' AND valeur = ?"), {uid}).next()) {
        throw Refus(Erreur::Conflit, QStringLiteral("Ce badge appartient au responsable RH."));
    }
    QSqlQuery q = Base::executer(QStringLiteral("SELECT e.name FROM employee_badges b JOIN employees e "
                                                "ON e.id = b.employee_id WHERE b.uid_badge = ? AND b.employee_id <> ?"),
        {uid, employe});
    if (q.next()) {
        throw Refus(
            Erreur::Conflit, QStringLiteral("Ce badge appartient déjà à ") + q.value(0).toString() + QChar('.'));
    }
    Base::executer(QStringLiteral("DELETE FROM employee_badges WHERE employee_id = ?"), {employe});
    Base::executer(QStringLiteral("INSERT INTO employee_badges(uid_badge, employee_id) VALUES(?, ?)"), {uid, employe});
    return Resultat::reussi({}, {QStringLiteral("badges")});
}
