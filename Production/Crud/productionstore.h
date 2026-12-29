#pragma once
#include "horloge.h"
#include <QDate>
#include <QMetaType>
#include <QString>
#include <QVector>

class Task {
public:
    int id = 0, order = 1, employeeId = 0, progress = 0, version = 0;
    QString step, priority = QStringLiteral("Moyenne"), employeeName;
    QDate start, end;
    bool employeeAvailable = true;

    bool done() const
    {
        return progress >= 100;
    }

    bool late(const QDate &today = Horloge::aujourdhui()) const
    {
        return !done() && end.isValid() && end < today;
    }

    QString ref() const
    {
        return QStringLiteral("TSK-%1").arg(id, 4, 10, QChar('0'));
    }

    QString orderRef() const
    {
        return QStringLiteral("CMD-%1").arg(order, 4, 10, QChar('0'));
    }

    QString employeeRef() const
    {
        return employeeId ? QStringLiteral("EMP-%1").arg(employeeId, 3, 10, QChar('0')) : QString();
    }

    QString employeeLabel() const
    {
        return employeeName.isEmpty() ? employeeRef() : employeeName;
    }

    int priorityRank() const
    {
        return priority == QLatin1String("Haute") ? 0 : priority == QLatin1String("Moyenne") ? 1 : 2;
    }

    int expected(const QDate &today = Horloge::aujourdhui()) const;
    int gap(const QDate &today = Horloge::aujourdhui()) const;
};
Q_DECLARE_METATYPE(Task)

class Person {
public:
    int id = 0;
    QString name, position, specialty;
    bool available = true;
    QString initials() const;
};

class OrderInfo {
public:
    int id = 0;
    QString model, status;
    QDate delivery;

    QString ref() const
    {
        return QStringLiteral("CMD-%1").arg(id, 4, 10, QChar('0'));
    }
};

class TaskStore {
public:
    bool init();
    QVector<Task> all();
    bool save(Task &task);
    bool remove(int id);
    QVector<Person> people() const;
    QVector<OrderInfo> orders() const;

    QString error() const
    {
        return lastError;
    }

    static QStringList steps();
    static QString validate(const Task &task);

    static QStringList priorities()
    {
        return {QStringLiteral("Haute"), QStringLiteral("Moyenne"), QStringLiteral("Basse")};
    }

private:
    QString lastError;

    bool fail(const QString &m)
    {
        lastError = m;
        return false;
    }
};
