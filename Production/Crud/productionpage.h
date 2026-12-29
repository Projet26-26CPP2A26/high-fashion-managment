#pragma once
#include "modulepage.h"
#include "productionstore.h"

class DashboardPage;
class PlanningPage;
class QStackedWidget;
class StatsPage;
class TasksPage;
class TrackingPage;

class ProductionPage : public ModulePage {
    Q_OBJECT
public:
    explicit ProductionPage(QWidget *parent = nullptr);
    void openSection(int index) override;
    void search(const QString &text) override;
    QString searchHint() const override;
    QString help() const override;
    void refreshData() override;
    void setActive(bool active) override;

private:
    void reload();

    TaskStore store;
    QStackedWidget *stack;
    DashboardPage *dashboard;
    TasksPage *tasks;
    PlanningPage *planning;
    TrackingPage *tracking;
    StatsPage *stats;
};
