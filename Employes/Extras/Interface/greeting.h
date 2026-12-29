#pragma once

#include "activitystore.h"
#include <QTime>

class Greeting {
public:
    static QString hello(int ever, int today, const QString &name, const QTime &now = QTime::currentTime());
    static QString plural(int n, const QString &one, const QString &many);
    static QString tasks(const QVector<WorkTask> &list);
    static QString team(int connected, int reviews);
};
