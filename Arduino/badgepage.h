#pragma once
#include "badgeservice.h"
#include "employeerepository.h"
#include <QHash>
#include <QWidget>
#include <functional>

class QComboBox;
class QLabel;
class QLineEdit;
class QPushButton;
class QTimer;
class ActivityStore;
class LinkLight;
class VirtualBoard;

class BadgePage : public QWidget {
    Q_OBJECT
public:
    BadgePage(EmployeeRepository &repository, ActivityStore &store, QWidget *parent = nullptr);
    ~BadgePage() override;
    void enter();
    BadgeService &service()
    {
        return m_service;
    }
    QHash<int, bool> holders();
    QString virtualScan(const QString &uid);
    std::function<void()> leave;

signals:
    void attendanceChanged();
    void passed(int employeeId, bool arrival);

private:
    enum Tool { Idle, Program, Identify, Copy, Paste, Format };

    void refreshPorts();
    void toggleSerial();
    void showLink();
    void refresh();
    void report(bool ok, const QString &text);
    void say(QLabel *hint, int tone, const QString &text);
    QString handle(const QString &line, bool mirror = false);
    void start(Tool tool, int employeeId = 0);
    void stop(bool ok, const QString &text);
    QString toolScan(const QString &line);
    QString ownerOf(const QString &uid, int *id = nullptr);
    void showCopy();
    void fillPeople(QComboBox *box);

    EmployeeRepository &m_repository;
    ActivityStore &m_store;
    BadgeService m_service;
    LinkLight *m_light;
    QVector<QWidget *> m_cards;
    bool m_ready = false;
    QLabel *m_state, *m_hint;
    QComboBox *m_ports, *m_people, *m_target;
    QLineEdit *m_uid;
    QPushButton *m_connect, *m_program, *m_identify, *m_copy, *m_paste, *m_format;
    QLabel *m_progHint, *m_identifyHint, *m_copyHint, *m_formatHint;
    QLabel *m_owner, *m_number, *m_content;
    VirtualBoard *m_board;
    Tool m_tool = Idle;
    int m_toolId = 0;
    QString m_toolName;
    int m_left = 0;
    QTimer *m_countdown;
    QPushButton *m_toolButton = nullptr;
    QString m_toolText;
    QLabel *m_toolHint = nullptr;
};
