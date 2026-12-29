#include "appels.h"
#include "conversions.h"
#include "productionstore.h"
#include <QHash>

bool TaskStore::init()
{
    Appels::liste("production.liste", {"production"}, &lastError);
    return lastError.isEmpty();
}

QVector<Person> TaskStore::people() const
{
    QVector<Person> out;
    for (const Employee &e : listeDe<Employee>(Appels::liste("employes.liste", {"employes"}), employeDe)) {
        Person p;
        p.id = e.id();
        p.name = e.name();
        p.position = e.position();
        p.specialty = e.specialty();
        p.available = e.available();
        out.append(p);
    }
    return out;
}

QVector<OrderInfo> TaskStore::orders() const
{
    QVector<OrderInfo> out;
    const QJsonArray commandes = Appels::liste("commandes.liste", {"commandes"});
    for (const QJsonValue &v : commandes) {
        OrderInfo o;
        o.id = v["id"].toInt();
        o.model = v["modele"].toString();
        o.delivery = QDate::fromString(v["livraison"].toString(), Qt::ISODate);
        o.status = v["statut"].toString();
        out.append(o);
    }
    return out;
}

QVector<Task> TaskStore::all()
{
    QHash<int, Person> staff;
    for (const Person &p : people()) {
        staff.insert(p.id, p);
    }
    QVector<Task> out = listeDe<Task>(Appels::liste("production.liste", {"production"}, &lastError), tacheDe);
    for (Task &t : out) {
        const auto p = staff.constFind(t.employeeId);
        if (p != staff.cend()) {
            t.employeeName = p->name;
            t.employeeAvailable = p->available;
        }
    }
    return out;
}

bool TaskStore::save(Task &task)
{
    const QString problem = validate(task);
    if (!problem.isEmpty()) {
        return fail(problem);
    }
    QJsonObject retour;
    if (!Appels::faire(task.id ? "production.modifier" : "production.ajouter", versJson(task), &lastError, &retour)) {
        return false;
    }
    if (!task.id) {
        task.id = retour.value("id").toInt();
    }
    return true;
}

bool TaskStore::remove(int id)
{
    return Appels::faire("production.supprimer", {{"id", id}}, &lastError);
}
