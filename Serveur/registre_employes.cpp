#include "base.h"
#include "comptes.h"
#include "conversions.h"
#include "employeerepository.h"
#include "notifications.h"
#include "registre.h"

void Registre::employes(Operations &ops, Comptes &comptes)
{
    const QString sujet = QStringLiteral("employes");
    ops.ajouter("employes.liste", Acces::Admin, false, [](const Appelant &, const QJsonObject &) {
        return Resultat::reussi(listeJson(EmployeeRepository().loadEmployees()));
    });
    ops.ajouter("employes.ajouter", Acces::Admin, true, [sujet](const Appelant &, const QJsonObject &a) {
        Employee e = employeDe(a);
        EmployeeRepository().addEmployee(e);
        return Resultat::reussi(versJson(e), {sujet});
    });
    ops.ajouter("employes.modifier", Acces::Admin, true, [sujet](const Appelant &, const QJsonObject &a) {
        const Employee e = employeDe(a);
        EmployeeRepository().updateEmployee(e);
        Resultat r = Resultat::reussi({}, {sujet}, {e.id()});
        Notifications::employe(r, e.id(), QStringLiteral("Profil mis à jour"),
            QStringLiteral("L'administrateur a modifié votre fiche."), sujet);
        return r;
    });
    ops.ajouter("employes.supprimer", Acces::Admin, true, [sujet, &comptes](const Appelant &, const QJsonObject &a) {
        const int id = a.value("id").toInt();
        QSqlQuery q = Base::executer(QStringLiteral("SELECT id FROM comptes WHERE employee_id = ?"), {id});
        const int compte = q.next() ? q.value(0).toInt() : 0;
        EmployeeRepository().deleteEmployee(id);
        Resultat r = Resultat::reussi({}, {sujet, "taches", "seances", "pointages", "badges", "comptes", "production",
                                              "demandes"});
        r.apres = [&comptes, compte] {
            if (compte && comptes.couper) {
                comptes.couper(compte, 0, QStringLiteral("Votre fiche a été supprimée par l'administrateur."));
            }
        };
        return r;
    });
    ops.ajouter("profil.lire", Acces::Connecte, false, [](const Appelant &appelant, const QJsonObject &) {
        return appelant.employe ? Resultat::reussi(versJson(EmployeeRepository().findEmployee(appelant.employe)))
                                : Resultat::reussi(QJsonObject());
    });
}
