#pragma once

#include <QString>
#include <QStringList>
#include <QVector>

class TaskModel {
public:
    QString title, details;
    QStringList steps;
    int minutes;
};

class TaskCatalog {
public:
    static QVector<TaskModel> forSpecialty(const QString &s);
};
