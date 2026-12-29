#include "base.h"
#include "notifications.h"
#include "refus.h"
#include "registre.h"
#include <QJsonArray>

namespace {
const QString kSujet = QStringLiteral("demandes");
constexpr int kTexteMax = 500;

QString nomDe(int employe)
{
    QSqlQuery q = Base::executer(QStringLiteral("SELECT name FROM employees WHERE id = ?"), {employe});
    if (!q.next()) {
        throw Refus(Erreur::Introuvable, QStringLiteral("Cet employé n'existe plus."));
    }
    return q.value(0).toString();
}

QString fr(const QDate &jour)
{
    return jour.toString(QStringLiteral("dd/MM/yyyy"));
}

QString resume(const QString &type, const QDate &du, const QDate &au)
{
    if (type == QLatin1String("CONGE")) {
        return du == au ? QStringLiteral("Congé le %1").arg(fr(du))
                        : QStringLiteral("Congé du %1 au %2").arg(fr(du), fr(au));
    }
    return type == QLatin1String("HEURES") ? QStringLiteral("Correction des heures du %1").arg(fr(du))
                                           : QStringLiteral("Nouvelle tâche");
}

Resultat liste(const QString &condition, const QVariantList &valeurs)
{
    QJsonArray lignes;
    QSqlQuery q = Base::executer(
        QStringLiteral("SELECT d.id, d.employee_id, e.name, d.type, d.du, d.au, d.motif, d.etat, d.reponse, d.creee_le, "
                       "d.decidee_le FROM demandes d JOIN employees e ON e.id = d.employee_id WHERE ")
            + condition + QStringLiteral(" ORDER BY CASE d.etat WHEN 'ATTENTE' THEN 0 ELSE 1 END, d.creee_le DESC, d.id DESC"),
        valeurs);
    while (lignes.size() < 300 && q.next()) {
        lignes.append(QJsonObject{{"id", q.value(0).toInt()}, {"employe", q.value(1).toInt()},
            {"nom", q.value(2).toString()}, {"type", q.value(3).toString()},
            {"du", q.value(4).toDate().toString(Qt::ISODate)}, {"au", q.value(5).toDate().toString(Qt::ISODate)},
            {"motif", q.value(6).toString()}, {"etat", q.value(7).toString()}, {"reponse", q.value(8).toString()},
            {"creee", q.value(9).toDateTime().toString(Qt::ISODate)},
            {"decidee", q.value(10).toDateTime().toString(Qt::ISODate)}});
    }
    return Resultat::reussi(lignes);
}

Resultat creer(const Appelant &appelant, const QJsonObject &o)
{
    const QString type = o.value("type").toString(), motif = o.value("motif").toString().trimmed();
    const QDate du = QDate::fromString(o.value("du").toString(), Qt::ISODate);
    QDate au = QDate::fromString(o.value("au").toString(), Qt::ISODate);
    const QDate aujourdhui = QDate::currentDate();
    QString probleme;
    if (type == QLatin1String("CONGE")) {
        if (!du.isValid() || !au.isValid() || au < du) {
            probleme = QStringLiteral("La fin du congé doit suivre son début.");
        } else if (du < aujourdhui.addDays(-31) || du > aujourdhui.addYears(2) || du.daysTo(au) > 366) {
            probleme = QStringLiteral("Ces dates de congé ne sont pas acceptées.");
        }
    } else if (type == QLatin1String("HEURES")) {
        au = du;
        if (!du.isValid() || du > aujourdhui) {
            probleme = QStringLiteral("Choisissez un jour déjà travaillé.");
        } else if (motif.isEmpty()) {
            probleme = QStringLiteral("Expliquez la correction à faire.");
        }
    } else if (type != QLatin1String("TACHE")) {
        probleme = QStringLiteral("Type de demande inconnu.");
    }
    if (motif.size() > kTexteMax) {
        probleme = QStringLiteral("Le motif est trop long (500 caractères au plus).");
    }
    if (!probleme.isEmpty()) {
        throw Refus(Erreur::Invalide, probleme);
    }
    const bool tache = type == QLatin1String("TACHE");
    if (tache
        && Base::executer(QStringLiteral("SELECT 1 FROM demandes WHERE employee_id = ? AND type = 'TACHE' AND etat = 'ATTENTE'"),
            {appelant.employe})
               .next()) {
        throw Refus(Erreur::Conflit, QStringLiteral("Vous avez déjà demandé une tâche. La réponse arrive ici."));
    }
    const QVariant vide(QMetaType::fromType<QDate>());
    const int id = Base::suivant(QStringLiteral("demandes"));
    Base::executer(QStringLiteral("INSERT INTO demandes(id, employee_id, type, du, au, motif, creee_le) "
                                  "VALUES(?, ?, ?, ?, ?, ?, ?)"),
        {id, appelant.employe, type, tache ? vide : QVariant(du), tache ? vide : QVariant(au), motif,
            QDateTime::currentDateTime()});
    Resultat r = Resultat::reussi(QJsonObject{{"id", id}}, {kSujet}, {appelant.employe});
    Notifications::administrateurs(r, QStringLiteral("Nouvelle demande"),
        nomDe(appelant.employe) + QStringLiteral(" : ") + resume(type, du, au), kSujet);
    return r;
}

Resultat decider(const Appelant &appelant, const QJsonObject &o)
{
    const int id = o.value("id").toInt();
    const bool accepte = o.value("accepte").toBool();
    const QString reponse = o.value("reponse").toString().trimmed();
    if (reponse.size() > kTexteMax || (!accepte && reponse.isEmpty())) {
        throw Refus(Erreur::Invalide, QStringLiteral("Expliquez le refus (500 caractères au plus)."));
    }
    QSqlQuery q = Base::executer(QStringLiteral("SELECT employee_id, type, du, au FROM demandes WHERE id = ?"), {id});
    if (!q.next()) {
        throw Refus(Erreur::Introuvable, QStringLiteral("Cette demande n'existe plus."));
    }
    const int employe = q.value(0).toInt();
    const QString objet = resume(q.value(1).toString(), q.value(2).toDate(), q.value(3).toDate());
    if (Base::executer(QStringLiteral("UPDATE demandes SET etat = ?, reponse = ?, decidee_le = ?, decidee_par = ? "
                                      "WHERE id = ? AND etat = 'ATTENTE'"),
            {accepte ? QStringLiteral("ACCEPTEE") : QStringLiteral("REFUSEE"), reponse, QDateTime::currentDateTime(),
                appelant.compte, id})
            .numRowsAffected()
        != 1) {
        throw Refus(Erreur::Conflit, QStringLiteral("Cette demande a déjà reçu une réponse."));
    }
    Resultat r = Resultat::reussi({}, {kSujet}, {employe});
    Notifications::employe(r, employe, accepte ? QStringLiteral("Demande acceptée") : QStringLiteral("Demande refusée"),
        reponse.isEmpty() ? objet : objet + QStringLiteral(" : ") + reponse, kSujet);
    return r;
}
}

void Registre::demandes(Operations &ops)
{
    ops.ajouter("demandes.creer", Acces::Employe, true, creer);
    ops.ajouter("demandes.miennes", Acces::Employe, false, [](const Appelant &a, const QJsonObject &) {
        return liste(QStringLiteral("d.employee_id = ?"), {a.employe});
    });
    ops.ajouter("demandes.liste", Acces::Admin, false, [](const Appelant &, const QJsonObject &) {
        return liste(QStringLiteral("1 = 1"), {});
    });
    ops.ajouter("demandes.decider", Acces::Admin, true, decider);

    ops.ajouter("notifications.liste", Acces::Connecte, false, [](const Appelant &a, const QJsonObject &) {
        QJsonArray lignes;
        QSqlQuery q = Base::executer(QStringLiteral("SELECT id, titre, texte, sujet, creee_le, lue_le FROM notifications "
                                                    "WHERE compte_id = ? ORDER BY creee_le DESC, id DESC"),
            {a.compte});
        while (lignes.size() < 60 && q.next()) {
            lignes.append(QJsonObject{{"id", q.value(0).toInt()}, {"titre", q.value(1).toString()},
                {"texte", q.value(2).toString()}, {"sujet", q.value(3).toString()},
                {"le", q.value(4).toDateTime().toString(Qt::ISODate)}, {"lue", !q.value(5).isNull()}});
        }
        return Resultat::reussi(lignes);
    });
    ops.ajouter("notifications.lues", Acces::Connecte, true, [](const Appelant &a, const QJsonObject &) {
        Base::executer(QStringLiteral("UPDATE notifications SET lue_le = ? WHERE compte_id = ? AND lue_le IS NULL"),
            {QDateTime::currentDateTime(), a.compte});
        return Resultat::reussi({}, {QStringLiteral("notifications")}, {a.employe});
    });
}
