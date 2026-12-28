#include "productionstore.h"
#include "oracleconnection.h"
#include <QSqlError>
#include <QSqlQuery>
#include <QVariant>
#include <algorithm>
#include <QMap>

QString Person::initials() const
{
    const QStringList parts = name.split(QLatin1Char(' '), Qt::SkipEmptyParts);
    QString s;
    for (int i = 0; i < parts.size() && i < 2; ++i)
        s += parts[i].left(1).toUpper();
    return s.isEmpty() ? QStringLiteral("–") : s;
}

int Task::expected(const QDate &today) const
{
    if (!start.isValid() || !end.isValid() || today < start)
        return 0;
    const int days = start.daysTo(end) + 1, elapsed = start.daysTo(today) + 1;
    return std::min(100, elapsed * 100 / std::max(1, days));
}

int Task::gap(const QDate &today) const
{
    return done() ? 0 : std::max(0, expected(today) - progress);
}

QStringList TaskStore::steps()
{
    return {"Patronage", "Couture haute précision", "Broderie main", "Drapé et moulage",
            "Finitions", "Contrôle qualité",        "Essayage"};
}

bool TaskStore::init()
{
    lastError.clear();
    QSqlQuery q;
    return q.exec("SELECT COUNT(*) FROM tache") || fail(q.lastError().text());
}

QVector<Person> TaskStore::people() const
{
    QVector<Person> out;
    QSqlQuery q;
    if (!q.exec("SELECT id, name, position, specialty, available "
                "FROM employees ORDER BY UPPER(name)"))
        return out;
    while (q.next()) {
        Person p;
        p.id = q.value(0).toInt();
        p.name = q.value(1).toString();
        p.position = q.value(2).toString();
        p.specialty = q.value(3).toString();
        p.available = q.value(4).toInt() != 0;
        out.append(p);
    }
    return out;
}

QVector<OrderInfo> TaskStore::orders() const
{
    QVector<OrderInfo> out;
    QSqlQuery q;
    if (!q.exec("SELECT id, modele, date_livraison, statut FROM commandes ORDER BY id"))
        return out;
    while (q.next()) {
        OrderInfo o;
        o.id = q.value(0).toInt();
        o.model = q.value(1).toString();
        o.delivery = q.value(2).toDate();
        o.status = q.value(3).toString();
        out.append(o);
    }
    return out;
}

QVector<Task> TaskStore::all()
{
    QVector<Task> out;
    QMap<int, Person> map;
    for (const Person &p : people())
        map.insert(p.id, p);
    QSqlQuery q;
    if (!q.exec("SELECT id, id_commande, etape, id_employe, date_debut, date_fin_prevue, priorite, avancement "
                "FROM tache ORDER BY id")) {
        fail(q.lastError().text());
        return out;
    }
    while (q.next()) {
        Task t;
        t.id = q.value(0).toInt();
        t.order = q.value(1).toInt();
        t.step = q.value(2).toString();
        t.employeeId = q.value(3).isNull() ? 0 : q.value(3).toInt();
        t.start = q.value(4).toDate();
        t.end = q.value(5).toDate();
        t.priority = q.value(6).toString();
        t.progress = q.value(7).toInt();
        if (map.contains(t.employeeId)) {
            t.employeeName = map[t.employeeId].name;
            t.employeeAvailable = map[t.employeeId].available;
        }
        out.append(t);
    }
    return out;
}

bool TaskStore::save(Task &t)
{
    lastError.clear();
    t.step = t.step.trimmed();
    if (t.step.isEmpty())
        return fail(QStringLiteral("L'étape est obligatoire."));
    if (t.order < 1)
        return fail(QStringLiteral("L'identifiant de commande doit être positif."));
    if (!t.start.isValid() || !t.end.isValid() || t.end < t.start)
        return fail(QStringLiteral("La date de fin prévue doit être après la date de début."));
    if (t.progress < 0 || t.progress > 100)
        return fail(QStringLiteral("L'avancement doit être compris entre 0 et 100 %."));
    if (!priorities().contains(t.priority))
        return fail(QStringLiteral("Priorité invalide."));
    const bool added = t.id == 0;
    if (added)
        t.id = OracleConnection::nextId("tache");
    QSqlQuery q;
    q.prepare(added ? "INSERT INTO tache(id_commande, etape, id_employe, date_debut, date_fin_prevue, priorite, "
                      "avancement, id) VALUES(?,?,?,?,?,?,?,?)"
                    : "UPDATE tache SET id_commande=?, etape=?, id_employe=?, date_debut=?, date_fin_prevue=?, "
                      "priorite=?, avancement=? WHERE id=?");
    q.addBindValue(t.order);
    q.addBindValue(t.step);
    q.addBindValue(t.employeeId > 0 ? QVariant(t.employeeId) : QVariant(QMetaType::fromType<int>()));
    q.addBindValue(t.start);
    q.addBindValue(t.end);
    q.addBindValue(t.priority);
    q.addBindValue(t.progress);
    q.addBindValue(t.id);
    if (q.exec())
        return true;
    if (added)
        t.id = 0;
    return fail(q.lastError().text());
}

bool TaskStore::remove(int id)
{
    lastError.clear();
    QSqlQuery q;
    q.prepare("DELETE FROM tache WHERE id=?");
    q.addBindValue(id);
    return q.exec() ? true : fail(q.lastError().text());
}
