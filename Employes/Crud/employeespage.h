#pragma once
#include "modulepage.h"
#include <functional>

class ActivityBoard;
class ActivityStore;
class BadgePage;
class CompanyLink;
class EmployeeModule;
class QStackedWidget;
class ReviewBoard;

class EmployeesPage : public ModulePage {
    Q_OBJECT
public:
    enum Tab { Dashboard, Reviews, People, Assignments, Attendances, Badges, Statistics };

    explicit EmployeesPage(ActivityStore &store, bool demo = false, QWidget *parent = nullptr);
    bool ready() const;
    void buildAssistant(QWidget *host, const std::function<void()> &refreshed);
    void refreshData() override;
    void openSection(int index) override;
    void search(const QString &text) override;
    QString searchHint() const override;
    QString help() const override;

private:
    void buildAttendance();
    void buildSimulator(bool demo);
    void watchCounters();

    ActivityStore &m_store;
    EmployeeModule *m_module;
    ActivityBoard *m_board;
    ReviewBoard *m_reviews;
    BadgePage *m_badges;
    CompanyLink *m_link = nullptr;
    QStackedWidget *m_pages;
    int m_lastEntry = 0, m_refusals = 0;
};
