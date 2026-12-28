#pragma once
#include "productionstore.h"
#include <QWidget>

class QVBoxLayout;
class BarChart;

class StatsPage : public QWidget {
    Q_OBJECT
public:
    explicit StatsPage(QWidget *parent = nullptr);
    void setTasks(const QVector<Task> &tasks);

private:
    QVector<Task> tasks;
    BarChart *stepChart;
    QVBoxLayout *prioLayout, *stateLayout;
    void exportPdf();
};
