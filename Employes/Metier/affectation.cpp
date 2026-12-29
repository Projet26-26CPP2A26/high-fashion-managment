#include "employeerepository.h"
#include <algorithm>

static bool betterCandidate(const EmployeeCandidate &a, const EmployeeCandidate &b)
{
    if (a.fits() != b.fits()) {
        return a.fits();
    }
    if (a.score() != b.score()) {
        return a.score() > b.score();
    }
    if (a.employee().load() != b.employee().load()) {
        return a.employee().load() < b.employee().load();
    }
    return QString::localeAwareCompare(a.employee().name(), b.employee().name()) < 0;
}

QVector<EmployeeCandidate> EmployeeRepository::rank(const QString &specialty, int hours)
{
    QVector<EmployeeCandidate> list;
    if (hours < 1 || hours > 40) {
        return list;
    }
    const int extra = taskLoad(hours);
    const QVector<Employee> employees = loadEmployees();
    for (const Employee &e : employees) {
        if (!e.available()) {
            continue;
        }
        const int remaining = std::max(0, 100 - e.load());
        EmployeeCandidate c;
        c.setEmployee(e);
        c.setFits(extra <= remaining);
        c.setSpecialtyPoints(e.specialty().compare(specialty, Qt::CaseInsensitive) == 0 ? 50 : 0);
        c.setLoadPoints(qRound(40.0 * remaining / 100.0));
        c.setCapacityPoints(c.fits() ? 10 : qRound(10.0 * remaining / extra));
        list.append(c);
    }
    std::sort(list.begin(), list.end(), betterCandidate);
    return list;
}
