#include "employeerepository.h"
#include "oracleconnection.h"
#include <QDateTime>
#include <QSqlError>
#include <QSqlQuery>
#include <algorithm>

QVector<Attendance> EmployeeRepository::attendance() const
{
    return attendanceList;
}

QVector<Attendance> EmployeeRepository::hours() const
{
    QVector<Attendance> list = attendanceList;
    QSqlQuery q;
    if (!q.exec("SELECT s.employee_id, e.name, s.sens, s.date_scan FROM badge_scans s "
                "JOIN employees e ON e.id = s.employee_id WHERE s.sens <> 'REFUSE' "
                "ORDER BY s.employee_id, s.date_scan, s.id")) {
        return list;
    }
    QVector<Attendance> days;
    while (q.next()) {
        const int id = q.value(0).toInt();
        const QDateTime at = q.value(3).toDateTime();
        const QTime time(at.time().hour(), at.time().minute());
        const bool arrival = q.value(2).toString() == QStringLiteral("ARRIVEE");
        if (days.isEmpty() || days.last().employeeId() != id || days.last().day() != at.date()) {
            if (arrival) {
                Attendance a;
                a.setEmployeeId(id);
                a.setName(q.value(1).toString());
                a.setDay(at.date());
                a.setArrival(time);
                days.append(a);
            }
            continue;
        }
        Attendance &day = days.last();
        if (!arrival) {
            day.setDeparture(time);
        } else if (day.departure().isValid()) {
            day.setPause(day.pause() + std::max(0, day.departure().secsTo(time) / 60));
            day.setDeparture(QTime());
        }
    }

    const QDate today = QDate::currentDate();
    for (const Attendance &d : days) {
        bool found = false;
        for (Attendance &a : list) {
            if (a.employeeId() != d.employeeId() || a.day() != d.day()) {
                continue;
            }
            found = true;
            a.setArrival(d.arrival());
            if (d.departure().isValid() || d.day() == today) {
                a.setDeparture(d.departure());
            }
            a.setPause(std::max(a.pause(), d.pause()));
        }
        if (!found) {
            list.append(d);
        }
    }
    return list;
}

bool EmployeeRepository::clockIn(int employeeId, const QTime &time)
{
    lastError.clear();
    const Employee e = findEmployee(employeeId);
    if (e.id() == 0) {
        return fail("Sélectionnez un employé existant.");
    }
    const QDate today = QDate::currentDate();
    for (const Attendance &a : attendanceList) {
        if (a.employeeId() == employeeId && a.day() == today) {
            return fail("L'arrivée est déjà enregistrée aujourd'hui.");
        }
    }
    Attendance a;
    a.setId(nextAttendanceId++);
    a.setEmployeeId(employeeId);
    a.setName(e.name());
    a.setDay(today);
    a.setArrival(time);
    attendanceList.prepend(a);
    return true;
}

bool EmployeeRepository::clockOut(int employeeId, const QTime &time)
{
    lastError.clear();
    const QDate today = QDate::currentDate();
    for (int i = 0; i < attendanceList.size(); ++i) {
        if (attendanceList[i].employeeId() != employeeId || attendanceList[i].day() != today) {
            continue;
        }
        if (attendanceList[i].departure().isValid()) {
            return fail("Le départ est déjà enregistré.");
        }
        if (attendanceList[i].arrival().secsTo(time) <= 0) {
            return fail("Le départ doit suivre l'arrivée.");
        }
        attendanceList[i].setDeparture(time);
        return true;
    }
    return fail("Aucune arrivée en cours pour cet employé aujourd'hui.");
}

bool EmployeeRepository::saveAttendance(
    int employeeId, const QDate &day, const QTime &arrival, const QTime &departure, int pause)
{
    lastError.clear();
    const Employee e = findEmployee(employeeId);
    if (e.id() == 0) {
        return fail("Sélectionnez un employé existant.");
    }
    if (!day.isValid() || day > QDate::currentDate() || day < e.hired()) {
        return fail("La date doit être comprise entre l'embauche et aujourd'hui.");
    }
    const int presence = arrival.secsTo(departure) / 60;
    if (!arrival.isValid() || !departure.isValid() || presence <= 0) {
        return fail("Le départ doit suivre l'arrivée, dans la même journée.");
    }
    if (pause < 0 || pause > 240 || pause >= presence) {
        return fail("La pause doit être inférieure à la durée de présence (0 à 240 min).");
    }

    for (int i = 0; i < attendanceList.size(); ++i) {
        if (attendanceList[i].employeeId() == employeeId && attendanceList[i].day() == day) {
            attendanceList[i].setArrival(arrival);
            attendanceList[i].setDeparture(departure);
            attendanceList[i].setPause(pause);
            return true;
        }
    }
    Attendance a;
    a.setId(nextAttendanceId++);
    a.setEmployeeId(employeeId);
    a.setName(e.name());
    a.setDay(day);
    a.setArrival(arrival);
    a.setDeparture(departure);
    a.setPause(pause);
    attendanceList.prepend(a);
    return true;
}

bool EmployeeRepository::removeAttendance(int id)
{
    lastError.clear();
    for (int i = 0; i < attendanceList.size(); ++i) {
        if (attendanceList[i].id() == id) {
            attendanceList.removeAt(i);
            return true;
        }
    }
    return fail("Ce pointage n'existe plus.");
}

bool EmployeeRepository::correctDeparture(int employeeId, const QDate &day, const QTime &departure)
{
    lastError.clear();
    Attendance found;
    for (const Attendance &a : hours()) {
        if (a.employeeId() == employeeId && a.day() == day) {
            found = a;
        }
    }
    if (!found.arrival().isValid()) {
        return fail("Aucune arrivée n'est enregistrée ce jour-là.");
    }
    if (found.arrival().secsTo(departure) <= found.pause() * 60) {
        return fail("Le départ doit suivre l'arrivée et la pause.");
    }
    const int id = OracleConnection::nextId("badge_scans");
    if (!id) {
        return fail("Identifiant de pointage indisponible.");
    }
    QSqlQuery query;
    query.prepare("INSERT INTO badge_scans(id, uid_badge, employee_id, sens, date_scan) "
                  "VALUES(?, 'CORRECTION', ?, 'DEPART', ?)");
    query.addBindValue(id);
    query.addBindValue(employeeId);
    query.addBindValue(QDateTime(day, departure));
    if (!query.exec()) {
        return fail(query.lastError().text());
    }
    for (int i = 0; i < attendanceList.size(); ++i) {
        if (attendanceList[i].employeeId() == employeeId && attendanceList[i].day() == day) {
            attendanceList[i].setDeparture(departure);
        }
    }
    return true;
}
