#pragma once
#include "atelierassistant.h"
#include <QDateTime>
#include <QHash>
#include <QJsonArray>
#include <QJsonObject>
#include <QObject>
#include <QPointer>
#include <QSet>
#include <QStringList>
#include <QVector>
#include <functional>

class ActivityStore;
class Employee;
class WorkTask;
class WorkSession;
class EmployeeRepository;
class QFrame;
class QLabel;
class QLineEdit;
class QNetworkAccessManager;
class QNetworkReply;
class QPushButton;
class QScrollArea;
class QTimer;
class QVBoxLayout;
class QWidget;

class AdminAssistant : public QObject {
    Q_OBJECT
public:
    AdminAssistant(ActivityStore &store, EmployeeRepository &people, QWidget *host);
    std::function<QString(int, const QString &, int)> assignTask;
    std::function<bool(const WorkTask &, bool, int, const QString &)> reviewTask;
    std::function<void()> refreshed;
    std::function<QVector<WorkSession>()> sessionsToday;

protected:
    bool eventFilter(QObject *watched, QEvent *event) override;

private:
    void toggle();
    void place();
    void clear();
    void fresh();
    void ask(const QString &question);
    void feed();
    void ended();
    void step();
    void settle(const QString &error);
    void drawDots();
    void scan();
    QVector<QStringList> issues();
    void alert(const QString &text, const QString &action);
    void note(const QString &text);
    void proposeAll(const QJsonArray &actions);
    QString propose(const QJsonObject &action);
    QString badgeAction(const QJsonObject &args, const Employee &who, bool assign);
    QString taskAction(const QJsonObject &args, Employee who);
    QString bulkAction(const QJsonObject &args);
    QString employeeAction(const QString &name, const QJsonObject &args, const Employee &who);
    QString reviewAction(const QJsonObject &args);
    void card(const QString &summary, const QString &doneTitle, const std::function<bool(QString &)> &run);
    void dropTyping();
    QLabel *bubble(const QString &text, const QString &kind);
    QString context();
    QString database();
    QString dashboard();
    static QString tidy(const QString &text);
    static void repolish(QWidget *w);

    ActivityStore &store;
    EmployeeRepository &people;
    QWidget *host;
    QNetworkAccessManager *net;
    QPointer<QNetworkReply> reply;
    QPushButton *launcher, *send;
    QFrame *panel, *shade;
    QScrollArea *scroll;
    QVBoxLayout *thread;
    QWidget *suggestions;
    QLineEdit *input;
    QLabel *typing = nullptr, *live = nullptr;
    QTimer *dots, *reveal, *watch;
    QLabel *badge;
    QPushButton *toast;
    QSet<QString> seen;
    QDateTime digestAt;
    QStringList queued, current;
    QString queuedAction;
    int unread = 0;
    QJsonArray history;
    QJsonArray calls;
    QStringList batchText, batchTitle;
    QVector<std::function<bool(QString &)>> batchRun;
    bool collecting = false;
    QHash<int, int> pendingLoad;
    AtelierAssistant atelier;
    QByteArray pending, raw;
    QString target, snapshot;
    QDateTime snapshotAt, pausedUntil;
    int shown = 0, phase = 0;
    bool busy = false, stopped = false, done = false;
};
