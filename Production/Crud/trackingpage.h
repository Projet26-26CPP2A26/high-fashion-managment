#pragma once
#include "productionstore.h"
#include <QWidget>

class QLabel;
class QVBoxLayout;
class BarChart;

class TrackingPage : public QWidget {
    Q_OBJECT
public:
    explicit TrackingPage(QWidget *parent = nullptr);
    void setTasks(const QVector<Task> &tasks);

private:
    QVBoxLayout *ordersLayout;
    QLabel *stepName, *stepText;
    BarChart *delayChart;
};
