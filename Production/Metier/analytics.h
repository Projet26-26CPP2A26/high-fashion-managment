#pragma once
#include "productionstore.h"

class StepDelay {
public:
    QString step;
    int tasks = 0, late = 0;
    double gap = 0;
};

class OrderSummary {
public:
    int order = 0, tasks = 0, late = 0, progress = 0;
};

class Analytics {
public:
    static QVector<Task> planning(QVector<Task> tasks);
    static QVector<OrderSummary> orders(const QVector<Task> &tasks);
    static QVector<StepDelay> delays(const QVector<Task> &tasks);
    static QVector<int> workload(const QVector<Task> &tasks, int days);
};
