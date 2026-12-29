#pragma once
#include "modulepage.h"

class ActivityBoard;
class ActivityStore;
class BadgePage;
class DemandesBoard;
class EmployeeModule;
class QStackedWidget;
class ReviewBoard;

class EmployeesPage : public ModulePage {
    Q_OBJECT
public:
    enum Tab { Dashboard, Reviews, Requests, People, Assignments, Attendances, Badges, Statistics };

    explicit EmployeesPage(ActivityStore &store, QWidget *parent = nullptr);
    bool ready() const;
    void openSection(int index) override;
    void search(const QString &text) override;
    QString searchHint() const override;
    QString help() const override;

private:
    void buildAttendance();
    void buildAssistant();
    void watchCounters();

    ActivityStore &m_store;
    EmployeeModule *m_module;
    ActivityBoard *m_board;
    ReviewBoard *m_reviews;
    BadgePage *m_badges;
    DemandesBoard *m_requests;
    QStackedWidget *m_pages;
    int m_lastEntry = 0, m_refusals = 0;
};
