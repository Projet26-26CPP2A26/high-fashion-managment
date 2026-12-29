#include "employeerepository.h"
#include "appels.h"
#include "conversions.h"

QVector<Employee> EmployeeRepository::loadEmployees()
{
    return listeDe<Employee>(Appels::liste("employes.liste", {"employes"}, &lastError), employeDe);
}

Employee EmployeeRepository::findEmployee(int id)
{
    for (const Employee &e : loadEmployees()) {
        if (e.id() == id) {
            return e;
        }
    }
    return Employee();
}

bool EmployeeRepository::addEmployee(Employee &employee)
{
    const QString probleme = validate(employee);
    if (!probleme.isEmpty()) {
        return fail(probleme);
    }
    QJsonObject cree;
    if (!Appels::faire("employes.ajouter", versJson(employee), &lastError, &cree)) {
        return false;
    }
    employee = employeDe(cree);
    return true;
}

bool EmployeeRepository::updateEmployee(const Employee &employee)
{
    const QString probleme = validate(employee);
    return probleme.isEmpty() ? Appels::faire("employes.modifier", versJson(employee), &lastError) : fail(probleme);
}

bool EmployeeRepository::deleteEmployee(int id)
{
    return Appels::faire("employes.supprimer", {{"id", id}}, &lastError);
}

QVector<Attendance> EmployeeRepository::hours()
{
    return listeDe<Attendance>(Appels::liste("pointages.liste", {"pointages", "employes"}, &lastError), [](const QJsonObject &o) {
        Attendance a;
        a.setEmployeeId(o.value("employe").toInt());
        a.setName(o.value("nom").toString());
        a.setDay(QDate::fromString(o.value("jour").toString(), Qt::ISODate));
        a.setArrival(QTime::fromString(o.value("arrivee").toString(), QStringLiteral("HH:mm")));
        a.setDeparture(QTime::fromString(o.value("depart").toString(), QStringLiteral("HH:mm")));
        a.setPause(o.value("pause").toInt());
        return a;
    });
}

bool EmployeeRepository::correctDeparture(int employeeId, const QDate &day, const QTime &departure)
{
    return Appels::faire("pointages.corriger",
        {{"employe", employeeId}, {"jour", day.toString(Qt::ISODate)},
            {"depart", departure.toString(QStringLiteral("HH:mm"))}},
        &lastError);
}

bool EmployeeRepository::assign(int employeeId, const QString &title, const QString &specialty, int hours, int minutes)
{
    return Appels::faire("affectations.ajouter",
        {{"employe", employeeId}, {"titre", title}, {"specialite", specialty},
            {"minutes", minutes > 0 ? minutes : hours * 60}},
        &lastError);
}

QVector<Assignment> EmployeeRepository::assignments()
{
    return listeDe<Assignment>(Appels::liste("affectations.liste", {"employes", "taches"}, &lastError), [](const QJsonObject &o) {
        Assignment a;
        a.setId(o.value("id").toInt());
        a.setEmployeeId(o.value("employe").toInt());
        a.setName(o.value("nom").toString());
        a.setTitle(o.value("titre").toString());
        a.setSpecialty(o.value("specialite").toString());
        a.setHours(o.value("heures").toInt());
        a.setLoad(o.value("charge").toInt());
        a.setCreated(o.value("creee").toString());
        a.setCompleted(o.value("terminee").toBool());
        return a;
    });
}

bool EmployeeRepository::completeAssignment(int id)
{
    return Appels::faire("affectations.terminer", {{"id", id}}, &lastError);
}
