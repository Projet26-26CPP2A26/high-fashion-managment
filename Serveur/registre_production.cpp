#include "base.h"
#include "conversions.h"
#include "refus.h"
#include "registre.h"

namespace {
const QSet<QString> kSujet{QStringLiteral("production")};

Refus disparue()
{
    return {Erreur::Introuvable, QStringLiteral("Cette tâche n'existe plus.")};
}

Task lire(const QJsonObject &o)
{
    const Task t = tacheDe(o);
    const QString probleme = TaskStore::validate(t);
    if (!probleme.isEmpty()) {
        throw Refus(Erreur::Invalide, probleme);
    }
    if (!Base::executer(QStringLiteral("SELECT 1 FROM commandes WHERE id = ?"), {t.order}).next()) {
        throw Refus(Erreur::Introuvable, QStringLiteral("Cette commande n'existe plus."));
    }
    if (t.employeeId && !Base::executer(QStringLiteral("SELECT 1 FROM employees WHERE id = ?"), {t.employeeId}).next()) {
        throw Refus(Erreur::Introuvable, QStringLiteral("Cet employé n'existe plus."));
    }
    return t;
}

QVariantList valeurs(const Task &t)
{
    return {t.order, t.step, t.employeeId > 0 ? QVariant(t.employeeId) : QVariant(QMetaType::fromType<int>()), t.start,
        t.end, t.priority, t.progress};
}
}

void Registre::production(Operations &ops)
{
    ops.ajouter("production.liste", Acces::Admin, false, [](const Appelant &, const QJsonObject &) {
        QVector<Task> liste;
        QSqlQuery q = Base::executer(QStringLiteral("SELECT id, id_commande, etape, id_employe, date_debut, "
                                                    "date_fin_prevue, priorite, avancement, version FROM tache ORDER BY id"));
        while (q.next()) {
            Task t;
            t.id = q.value(0).toInt();
            t.order = q.value(1).toInt();
            t.step = q.value(2).toString();
            t.employeeId = q.value(3).toInt();
            t.start = q.value(4).toDate();
            t.end = q.value(5).toDate();
            t.priority = q.value(6).toString();
            t.progress = q.value(7).toInt();
            t.version = q.value(8).toInt();
            liste.append(t);
        }
        return Resultat::reussi(listeJson(liste));
    });
    ops.ajouter("production.ajouter", Acces::Admin, true, [](const Appelant &, const QJsonObject &o) {
        const Task t = lire(o);
        const int id = Base::suivant(QStringLiteral("tache"));
        Base::executer(QStringLiteral("INSERT INTO tache(id_commande, etape, id_employe, date_debut, date_fin_prevue, "
                                      "priorite, avancement, id) VALUES(?, ?, ?, ?, ?, ?, ?, ?)"),
            valeurs(t) + QVariantList{id});
        return Resultat::reussi(QJsonObject{{"id", id}}, kSujet);
    });
    ops.ajouter("production.modifier", Acces::Admin, true, [](const Appelant &, const QJsonObject &o) {
        const Task t = lire(o);
        if (!Base::executer(QStringLiteral("SELECT 1 FROM tache WHERE id = ?"), {t.id}).next()) {
            throw disparue();
        }
        if (Base::executer(QStringLiteral("UPDATE tache SET id_commande = ?, etape = ?, id_employe = ?, date_debut = ?, "
                                          "date_fin_prevue = ?, priorite = ?, avancement = ?, version = version + 1 "
                                          "WHERE id = ? AND version = ?"),
                valeurs(t) + QVariantList{t.id, t.version})
                .numRowsAffected()
            != 1) {
            throw Refus::conflit();
        }
        return Resultat::reussi({}, kSujet);
    });
    ops.ajouter("production.supprimer", Acces::Admin, true, [](const Appelant &, const QJsonObject &o) {
        if (Base::executer(QStringLiteral("DELETE FROM tache WHERE id = ?"), {o.value("id").toInt()}).numRowsAffected() != 1) {
            throw disparue();
        }
        return Resultat::reussi({}, kSujet);
    });
}
