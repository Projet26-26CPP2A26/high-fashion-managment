#include "base.h"
#include "employeerepository.h"
#include "refus.h"
#include <algorithm>

namespace {
void verifier(const Employee &e)
{
    const QString probleme = EmployeeRepository::validate(e);
    if (!probleme.isEmpty()) {
        throw Refus(Erreur::Invalide, probleme);
    }
    QSqlQuery q = Base::executer(QStringLiteral("SELECT COUNT(*) FROM employees WHERE UPPER(email) = UPPER(?) AND id <> ?"),
        {e.email().trimmed(), e.id()});
    if (q.next() && q.value(0).toInt()) {
        throw Refus(Erreur::Conflit, QStringLiteral("Cette adresse e-mail est déjà utilisée."));
    }
}

Refus disparu()
{
    return {Erreur::Introuvable, QStringLiteral("Cet employé n'existe plus.")};
}

int chargeDesTaches(int employe)
{
    QSqlQuery q = Base::executer(
        QStringLiteral("SELECT NVL(SUM(charge), 0) FROM taches_employe WHERE employee_id = ? AND etat <> 2"), {employe});
    return q.next() ? q.value(0).toInt() : 0;
}
}

QVector<Employee> EmployeeRepository::loadEmployees()
{
    QVector<Employee> liste;
    QSqlQuery q = Base::executer(QStringLiteral(
        "SELECT e.id, e.name, e.email, e.position, e.specialty, e.hired, e.available, e.base_load, e.version, "
        "(SELECT NVL(SUM(t.charge), 0) FROM taches_employe t WHERE t.employee_id = e.id AND t.etat <> 2) "
        "FROM employees e ORDER BY UPPER(e.name)"));
    while (q.next()) {
        Employee e;
        e.setId(q.value(0).toInt());
        e.setName(q.value(1).toString());
        e.setEmail(q.value(2).toString());
        e.setPosition(q.value(3).toString());
        e.setSpecialty(q.value(4).toString());
        e.setHired(q.value(5).toDate());
        e.setAvailable(q.value(6).toInt() == 1);
        e.setBaseLoad(q.value(7).toInt());
        e.setVersion(q.value(8).toInt());
        e.setLoad(std::min(100, e.baseLoad() + q.value(9).toInt()));
        liste.append(e);
    }
    return liste;
}

Employee EmployeeRepository::findEmployee(int id)
{
    const QVector<Employee> liste = loadEmployees();
    for (const Employee &e : liste) {
        if (e.id() == id) {
            return e;
        }
    }
    throw disparu();
}

bool EmployeeRepository::addEmployee(Employee &e)
{
    e.setId(0);
    verifier(e);
    e.setId(Base::suivant(QStringLiteral("employees")));
    e.setVersion(1);
    e.setLoad(e.baseLoad());
    Base::executer(QStringLiteral("INSERT INTO employees(id, name, email, position, specialty, hired, available, "
                                  "base_load) VALUES(?, ?, ?, ?, ?, ?, ?, ?)"),
        {e.id(), e.name().trimmed(), e.email().trimmed(), e.position().trimmed(), e.specialty().trimmed(), e.hired(),
            e.available() ? 1 : 0, e.baseLoad()});
    return true;
}

bool EmployeeRepository::updateEmployee(const Employee &e)
{
    const Employee actuel = findEmployee(e.id());
    if (actuel.version() != e.version()) {
        throw Refus::conflit();
    }
    verifier(e);
    if (e.baseLoad() > actuel.baseLoad() && e.baseLoad() + chargeDesTaches(e.id()) > 100) {
        throw Refus(Erreur::Invalide,
            QStringLiteral("Cette charge initiale provoquerait une surcharge avec les tâches en cours."));
    }
    QSqlQuery q = Base::executer(
        QStringLiteral("UPDATE employees SET name = ?, email = ?, position = ?, specialty = ?, hired = ?, "
                       "available = ?, base_load = ?, version = version + 1 WHERE id = ? AND version = ?"),
        {e.name().trimmed(), e.email().trimmed(), e.position().trimmed(), e.specialty().trimmed(), e.hired(),
            e.available() ? 1 : 0, e.baseLoad(), e.id(), e.version()});
    if (q.numRowsAffected() != 1) {
        throw Refus::conflit();
    }
    return true;
}

bool EmployeeRepository::deleteEmployee(int id)
{
    if (Base::executer(QStringLiteral("DELETE FROM employees WHERE id = ?"), {id}).numRowsAffected() != 1) {
        throw disparu();
    }
    return true;
}
