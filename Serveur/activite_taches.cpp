#include "activite.h"
#include "base.h"
#include "employeerepository.h"
#include "notifications.h"
#include "refus.h"
#include "taskcatalog.h"
#include <QFileInfo>
#include <QJsonArray>
#include <algorithm>

namespace {
const QSet<QString> kSujets{QStringLiteral("taches"), QStringLiteral("journal"), QStringLiteral("seances")};

Refus disparue()
{
    return {Erreur::Introuvable, QStringLiteral("Cette tâche n'existe plus.")};
}

// Le contenu doit correspondre au type annoncé : un programme renommé en .pdf est refusé.
bool contenuValable(const QString &nom, const QByteArray &contenu)
{
    const QString type = QFileInfo(nom).suffix().toLower();
    if (type == "pdf") {
        return contenu.startsWith("%PDF");
    }
    if (type == "png") {
        return contenu.startsWith("\x89PNG");
    }
    if (type == "jpg" || type == "jpeg") {
        return contenu.startsWith("\xFF\xD8\xFF");
    }
    if (type == "docx" || type == "xlsx") {
        return contenu.startsWith("PK\x03\x04");
    }
    return type == "txt" && !contenu.startsWith("MZ") && !contenu.contains('\0');
}

QString nomSimple(QString nom)
{
    nom = nom.section('/', -1).section('\\', -1);
    static const QString interdits = QStringLiteral("<>:\"|?*");
    nom.removeIf([](QChar c) {
        return c.unicode() < 32 || interdits.contains(c);
    });
    return nom.trimmed().right(120);
}
}

void Activite::enregistrerTaches(Operations &ops)
{
    const QString ordre = QStringLiteral("t.id");
    ops.ajouter("taches.miennes", Acces::Employe, false, [this](const Appelant &a, const QJsonObject &) {
        return miennes(a.employe);
    });
    ops.ajouter("taches.demarrer", Acces::Employe, true, [this](const Appelant &a, const QJsonObject &o) {
        return demarrer(a.employe, o.value("id").toInt());
    });
    ops.ajouter("taches.etapes", Acces::Employe, true, [](const Appelant &a, const QJsonObject &o) {
        QSqlQuery q = Base::executer(
            QStringLiteral("SELECT etapes FROM taches_employe WHERE id = ? AND employee_id = ? AND etat = 1"),
            {o.value("id").toInt(), a.employe});
        if (!q.next()) {
            throw disparue();
        }
        const int toutes = (1 << q.value(0).toString().split('\n', Qt::SkipEmptyParts).size()) - 1;
        Base::executer(QStringLiteral("UPDATE taches_employe SET etapes_faites = ? WHERE id = ?"),
            {o.value("faites").toInt() & toutes, o.value("id").toInt()});
        return Resultat::reussi({}, {QStringLiteral("taches")});
    });
    ops.ajouter("taches.deposer", Acces::Employe, true, [this](const Appelant &a, const QJsonObject &o) {
        return deposer(a.employe, o);
    });
    ops.ajouter("taches.liste", Acces::Admin, false, [=, this](const Appelant &, const QJsonObject &) {
        return taches(QStringLiteral("t.etat <> 2 OR t.finie_le >= ?"), {QDateTime(heure().date(), QTime(0, 0))}, ordre);
    });
    ops.ajouter("taches.aRevoir", Acces::Admin, false, [=, this](const Appelant &, const QJsonObject &) {
        return taches(QStringLiteral("t.etat = 3"), {}, ordre);
    });
    ops.ajouter("taches.revoir", Acces::Admin, true, [this](const Appelant &, const QJsonObject &o) {
        return revoir(o);
    });
    ops.ajouter("taches.qualite", Acces::Admin, false, [this](const Appelant &, const QJsonObject &) {
        QSqlQuery q = Base::executer(
            QStringLiteral("SELECT SUM(CASE WHEN finie_le >= ? THEN 1 ELSE 0 END), AVG(evaluation) "
                           "FROM taches_employe WHERE etat = 2 AND evaluation > 0"),
            {QDateTime(heure().date(), QTime(0, 0))});
        q.next();
        return Resultat::reussi(QJsonObject{{"acceptees", q.value(0).toInt()}, {"moyenne", q.value(1).toDouble()}});
    });
    ops.ajouter("taches.bilan", Acces::Admin, false, [](const Appelant &, const QJsonObject &o) {
        QSqlQuery q = Base::executer(QStringLiteral("SELECT COUNT(*), AVG(NULLIF(evaluation, 0)) FROM taches_employe "
                                                    "WHERE etat = 2 AND employee_id = ?"),
            {o.value("employe").toInt()});
        q.next();
        return Resultat::reussi(QJsonObject{{"acceptees", q.value(0).toInt()}, {"moyenne", q.value(1).toDouble()}});
    });
    ops.ajouter("affectations.ajouter", Acces::Admin, true, [this](const Appelant &, const QJsonObject &o) {
        return affecter(o);
    });
    ops.ajouter("affectations.liste", Acces::Admin, false, [this](const Appelant &, const QJsonObject &) {
        return affectations();
    });
    ops.ajouter("affectations.terminer", Acces::Admin, true, [this](const Appelant &, const QJsonObject &o) {
        return terminer(o.value("id").toInt());
    });
    ops.ajouter("fichiers.lire", Acces::Connecte, false, [this](const Appelant &a, const QJsonObject &o) {
        return lireFichier(a, o.value("depot").toInt());
    });
}

Resultat Activite::taches(const QString &condition, const QVariantList &valeurs, const QString &ordre)
{
    QJsonArray liste;
    QSqlQuery q = Base::executer(
        QStringLiteral("SELECT t.id, t.employee_id, t.titre, t.prevu, t.passe, t.etat, t.specialite, t.details, "
                       "t.etapes, t.etapes_faites, t.note, t.retour, t.evaluation, d.id, d.nom "
                       "FROM taches_employe t LEFT JOIN depots d ON d.tache_id = t.id WHERE ")
            + condition + QStringLiteral(" ORDER BY ") + ordre,
        valeurs);
    while (q.next()) {
        liste.append(QJsonObject{{"id", q.value(0).toInt()}, {"employe", q.value(1).toInt()},
            {"titre", q.value(2).toString()}, {"prevu", q.value(3).toInt()}, {"passe", q.value(4).toInt()},
            {"etat", q.value(5).toInt()}, {"specialite", q.value(6).toString()}, {"details", q.value(7).toString()},
            {"etapes", QJsonArray::fromStringList(q.value(8).toString().split('\n', Qt::SkipEmptyParts))},
            {"faites", q.value(9).toInt()}, {"note", q.value(10).toString()}, {"retour", q.value(11).toString()},
            {"evaluation", q.value(12).toInt()}, {"depot", q.value(13).toInt()}, {"fichier", q.value(14).toString()}});
    }
    return Resultat::reussi(liste);
}

Resultat Activite::miennes(int employe)
{
    const Resultat liste = taches(QStringLiteral("t.employee_id = ? AND (t.etat <> 2 OR t.finie_le >= ?)"),
        {employe, QDateTime(heure().date(), QTime(0, 0))},
        QStringLiteral("CASE t.etat WHEN 1 THEN 0 WHEN 4 THEN 1 WHEN 0 THEN 2 WHEN 3 THEN 3 ELSE 4 END, t.id"));
    QSqlQuery q = Base::executer(
        QStringLiteral("SELECT AVG(NULLIF(evaluation, 0)) FROM taches_employe WHERE etat = 2 AND employee_id = ?"), {employe});
    q.next();
    return Resultat::reussi(QJsonObject{{"taches", liste.donnees}, {"moyenne", q.value(0).toDouble()}});
}

Resultat Activite::demarrer(int employe, int tache)
{
    QSqlQuery q = Base::executer(QStringLiteral("SELECT titre FROM taches_employe "
                                                "WHERE id = ? AND employee_id = ? AND etat IN (0, 1, 4)"),
        {tache, employe});
    if (!q.next()) {
        throw disparue();
    }
    const QString titre = q.value(0).toString();
    Base::executer(QStringLiteral("UPDATE taches_employe SET etat = CASE WHEN retour IS NOT NULL THEN 4 ELSE 0 END "
                                  "WHERE employee_id = ? AND etat = 1"),
        {employe});
    Base::executer(QStringLiteral("UPDATE taches_employe SET etat = 1 WHERE id = ?"), {tache});
    noter(employe, {}, QStringLiteral("Tâche démarrée : ") + titre, heure());
    return Resultat::reussi({}, kSujets);
}

Resultat Activite::deposer(int employe, const QJsonObject &args)
{
    const int tache = args.value("id").toInt();
    QSqlQuery q = Base::executer(QStringLiteral("SELECT titre, etat, etapes, etapes_faites, passe FROM taches_employe "
                                                "WHERE id = ? AND employee_id = ?"),
        {tache, employe});
    if (!q.next()) {
        throw disparue();
    }
    const QString titre = q.value(0).toString();
    if (q.value(1).toInt() != 1) {
        throw Refus(Erreur::Conflit, QStringLiteral("Cette tâche n'est plus en cours."));
    }
    if (q.value(3).toInt() != (1 << q.value(2).toString().split('\n', Qt::SkipEmptyParts).size()) - 1) {
        throw Refus(Erreur::Invalide, QStringLiteral("Cochez toutes les étapes avant de déposer."));
    }
    const QString note = args.value("note").toString().trimmed();
    if (note.isEmpty() || note.size() > 1000) {
        throw Refus(Erreur::Invalide, QStringLiteral("Le compte rendu est obligatoire (1000 caractères au plus)."));
    }
    const QString nom = nomSimple(args.value("nom").toString());
    const QByteArray contenu = QByteArray::fromBase64(args.value("contenu").toString().toLatin1());
    if (!nom.isEmpty() || !contenu.isEmpty()) {
        if (contenu.isEmpty() || contenu.size() > TailleMax || !contenuValable(nom, contenu)) {
            throw Refus(Erreur::Invalide,
                QStringLiteral("Fichier refusé : image, PDF, Word, Excel ou texte, 10 Mo au plus."));
        }
    }
    const int passe = std::clamp(args.value("passe").toInt(), q.value(4).toInt(), 365 * 24 * 3600);
    Base::executer(QStringLiteral("UPDATE taches_employe SET etat = 3, note = ?, passe = ? WHERE id = ?"),
        {note, passe, tache});
    Base::executer(QStringLiteral("DELETE FROM depots WHERE tache_id = ?"), {tache});
    if (!contenu.isEmpty()) {
        Base::executer(QStringLiteral("INSERT INTO depots(id, tache_id, nom, taille, contenu, depose_le) "
                                      "VALUES(?, ?, ?, ?, ?, ?)"),
            {Base::suivant(QStringLiteral("depots")), tache, nom, int(contenu.size()), contenu, heure()});
    }
    noter(employe, {}, QStringLiteral("Dépôt pour revue : ") + titre, heure());
    Resultat r = Resultat::reussi({}, kSujets, {employe});
    Notifications::administrateurs(r, QStringLiteral("Travail déposé"),
        EmployeeRepository().findEmployee(employe).name() + QStringLiteral(" : ") + titre, QStringLiteral("taches"));
    return r;
}

Resultat Activite::revoir(const QJsonObject &args)
{
    const int tache = args.value("id").toInt(), note = args.value("note").toInt();
    const bool accepte = args.value("accepte").toBool();
    const QString retour = args.value("retour").toString().trimmed().left(500);
    if (accepte ? note < 1 || note > 5 : retour.isEmpty()) {
        throw Refus(Erreur::Invalide,
            accepte ? QStringLiteral("Donnez une note de 1 à 5.") : QStringLiteral("Expliquez la correction à faire."));
    }
    QSqlQuery q = Base::executer(QStringLiteral("SELECT employee_id, titre FROM taches_employe WHERE id = ?"), {tache});
    if (!q.next()) {
        throw disparue();
    }
    const int employe = q.value(0).toInt();
    const QString titre = q.value(1).toString();
    q = Base::executer(QStringLiteral("UPDATE taches_employe SET etat = ?, evaluation = ?, retour = ?, finie_le = ?, "
                                      "etapes_faites = CASE WHEN ? = 1 THEN etapes_faites ELSE 0 END "
                                      "WHERE id = ? AND etat = 3"),
        {accepte ? 2 : 4, accepte ? note : 0, retour,
            accepte ? QVariant(heure()) : QVariant(QMetaType::fromType<QDateTime>()), accepte ? 1 : 0, tache});
    if (q.numRowsAffected() != 1) {
        throw Refus(Erreur::Conflit, QStringLiteral("Ce dépôt a déjà été traité."));
    }
    noter(employe, {},
        accepte ? QStringLiteral("Dépôt validé (%1/5) : %2").arg(note).arg(titre)
                : QStringLiteral("Correction demandée : ") + titre,
        heure());
    Resultat r = Resultat::reussi({}, kSujets + QSet<QString>{QStringLiteral("employes")}, {employe});
    Notifications::employe(r, employe, accepte ? QStringLiteral("Travail validé") : QStringLiteral("Correction demandée"),
        accepte ? QStringLiteral("%1 (%2/5)").arg(titre).arg(note) : titre + QStringLiteral(" : ") + retour,
        QStringLiteral("taches"));
    return r;
}

Resultat Activite::affecter(const QJsonObject &args)
{
    const QString titre = args.value("titre").toString().trimmed(), specialite = args.value("specialite").toString().trimmed();
    const int minutes = args.value("minutes").toInt(args.value("heures").toInt() * 60);
    const int heures = (minutes + 59) / 60;
    if (titre.isEmpty() || titre.size() > 200 || specialite.isEmpty() || specialite.size() > 100 || minutes < 1 || heures > 40) {
        throw Refus(Erreur::Invalide,
            QStringLiteral("Renseignez une tâche, une spécialité et une durée de 1 à 40 h (une semaine)."));
    }
    const Employee e = EmployeeRepository().findEmployee(args.value("employe").toInt());
    if (!e.available()) {
        throw Refus(Erreur::Invalide, QStringLiteral("L'employé doit exister et être disponible."));
    }
    const int charge = EmployeeRepository::taskLoad(heures);
    if (e.load() + charge > 100) {
        throw Refus(Erreur::Invalide,
            QStringLiteral("Capacité insuffisante : réduisez la durée ou choisissez un autre employé."));
    }
    QString details = QStringLiteral("Affectée par le responsable RH.");
    QStringList etapes;
    for (const TaskModel &m : TaskCatalog::forSpecialty(specialite)) {
        if (m.title == titre) {
            details = m.details;
            etapes = m.steps;
        }
    }
    const int id = Base::suivant(QStringLiteral("taches_employe"));
    Base::executer(QStringLiteral("INSERT INTO taches_employe(id, employee_id, titre, specialite, details, etapes, "
                                  "prevu, charge, creee_le) VALUES(?, ?, ?, ?, ?, ?, ?, ?, ?)"),
        {id, e.id(), titre, specialite, details, etapes.join('\n'), minutes * 60, charge, heure()});
    noter(e.id(), {}, QStringLiteral("Tâche affectée par le responsable RH : ") + titre, heure());
    Resultat r = Resultat::reussi(QJsonObject{{"id", id}}, kSujets + QSet<QString>{QStringLiteral("employes")}, {e.id()});
    Notifications::employe(r, e.id(), QStringLiteral("Nouvelle tâche"),
        QStringLiteral("%1 (%2 min prévues)").arg(titre).arg(minutes), QStringLiteral("taches"));
    return r;
}

Resultat Activite::affectations()
{
    QJsonArray liste;
    QSqlQuery q = Base::executer(
        QStringLiteral("SELECT t.id, t.employee_id, e.name, t.titre, t.specialite, t.prevu, t.charge, t.creee_le, t.etat "
                       "FROM taches_employe t JOIN employees e ON e.id = t.employee_id "
                       "WHERE t.etat <> 2 OR t.finie_le >= ? ORDER BY t.id DESC"),
        {heure().addDays(-30)});
    while (q.next()) {
        liste.append(QJsonObject{{"id", q.value(0).toInt()}, {"employe", q.value(1).toInt()},
            {"nom", q.value(2).toString()}, {"titre", q.value(3).toString()}, {"specialite", q.value(4).toString()},
            {"heures", (q.value(5).toInt() + 3599) / 3600}, {"charge", q.value(6).toInt()},
            {"creee", q.value(7).toDateTime().toString(Qt::ISODate)}, {"terminee", q.value(8).toInt() == 2}});
    }
    return Resultat::reussi(liste);
}

Resultat Activite::terminer(int tache)
{
    QSqlQuery q = Base::executer(
        QStringLiteral("SELECT employee_id, titre FROM taches_employe WHERE id = ? AND etat <> 2"), {tache});
    if (!q.next()) {
        throw Refus(Erreur::Conflit, QStringLiteral("Cette tâche est déjà terminée ou n'existe plus."));
    }
    const int employe = q.value(0).toInt();
    noter(employe, {}, QStringLiteral("Tâche terminée par le responsable RH : ") + q.value(1).toString(), heure());
    Base::executer(QStringLiteral("UPDATE taches_employe SET etat = 2, finie_le = ? WHERE id = ?"), {heure(), tache});
    return Resultat::reussi({}, kSujets + QSet<QString>{QStringLiteral("employes")}, {employe});
}

Resultat Activite::lireFichier(const Appelant &appelant, int depot)
{
    QSqlQuery q = Base::executer(QStringLiteral("SELECT t.employee_id, d.nom FROM depots d "
                                                "JOIN taches_employe t ON t.id = d.tache_id WHERE d.id = ?"),
        {depot});
    if (!q.next()) {
        throw Refus(Erreur::Introuvable, QStringLiteral("Ce fichier n'existe plus."));
    }
    if (!appelant.admin && q.value(0).toInt() != appelant.employe) {
        throw Refus(Erreur::Interdit, QStringLiteral("Ce fichier appartient à un autre employé."));
    }
    const QString nom = q.value(1).toString();
    q = Base::executer(QStringLiteral("SELECT contenu FROM depots WHERE id = ?"), {depot});
    q.next();
    return Resultat::reussi(
        QJsonObject{{"nom", nom}, {"contenu", QString::fromLatin1(q.value(0).toByteArray().toBase64())}});
}
