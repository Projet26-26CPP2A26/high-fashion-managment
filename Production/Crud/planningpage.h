#pragma once
#include "productionstore.h"
#include <QWidget>

class QCalendarWidget;
class QLabel;
class QListWidget;
class QTableWidget;

class PlanningPage : public QWidget {
    Q_OBJECT
public:
    explicit PlanningPage(QWidget *parent = nullptr);
    void setTasks(const QVector<Task> &tasks);

private:
    QVector<Task> plan;
    QTableWidget *table;
    QCalendarWidget *calendar;
    QListWidget *dayList;
    QLabel *dayTitle;
    void showDay();
};
