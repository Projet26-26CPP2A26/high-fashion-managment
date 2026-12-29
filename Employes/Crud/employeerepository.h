#pragma once
#include "employee.h"
#include <QStringList>
#include <QVector>

class EmployeeRepository {
public:
    QVector<Employee> loadEmployees();
    Employee findEmployee(int id);
    bool addEmployee(Employee &employee);
    bool updateEmployee(const Employee &employee);
    bool deleteEmployee(int id);

    QVector<Attendance> hours();
    bool correctDeparture(int employeeId, const QDate &day, const QTime &departure);

    QVector<EmployeeCandidate> rank(const QString &specialty, int hours);
    bool assign(int employeeId, const QString &title, const QString &specialty, int hours, int minutes = 0);
    QVector<Assignment> assignments();
    bool completeAssignment(int id);

    QString error() const;
    static QStringList positions();
    static QStringList specialties();
    static QString validate(const Employee &employee);
    static int taskLoad(int hours);

private:
    bool fail(const QString &message);
    QString lastError;
};
