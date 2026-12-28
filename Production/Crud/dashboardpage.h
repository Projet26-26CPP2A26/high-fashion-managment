#pragma once
#include "productionstore.h"
#include <QWidget>

class QGridLayout;
class QLabel;
class QPushButton;
class QTableWidget;
class AreaChart;

class DashboardPage : public QWidget {
    Q_OBJECT
public:
    explicit DashboardPage(QWidget *parent = nullptr);
    void setTasks(const QVector<Task> &tasks);
signals:
    void lateClicked();
    void trackingClicked();

private:
    QLabel *vTotal, *vActive, *vActiveSub, *vDone, *vDonePct, *vAvg, *bnName, *bnText;
    QPushButton *callout;
    AreaChart *chart;
    QGridLayout *miniGrid;
    QTableWidget *dueTable;
};
