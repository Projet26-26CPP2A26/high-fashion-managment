#pragma once
#include "horloge.h"
#include <QDateTime>
#include <QHash>
#include <QJsonObject>
#include <QString>
#include <QStringList>
#include <QVector>

class WorkSession {
public:
    int id = 0;
    QString name;
    QString position, task, state, endReason, via;
    QDateTime login, lastSeen, logout;
    int work = 0, pause = 0, idle = 0, off = 0;
    QString nextTask;
    int taskSpent = 0, taskPlanned = 0, tasksDone = 0, tasksTotal = 0;
    // Vrai seulement si le poste de l'employé est connecté au serveur en ce moment.
    bool online = false;

    bool ended() const
    {
        return logout.isValid();
    }

    bool lost() const
    {
        return id && !ended() && !online;
    }
    QString status() const;

    int activePercent() const
    {
        const int total = work + idle + off;
        return total > 0 ? int(work * 100LL / total) : 0;
    }
};

namespace WorkRules {
const int Day = 8 * 3600, Pause = 3600;
}

class WorkTask {
public:
    enum State { Todo, Current, Done, Submitted, Rework };
    int id = 0, planned = 0, spent = 0, state = Todo, stepsDone = 0, rating = 0;
    // Numéro du fichier joint, gardé par le serveur, et son nom.
    int attachment = 0;
    QString who, title, specialty, details, note, file, feedback;
    QStringList steps;
    bool ready() const
    {
        return stepsDone == (1 << steps.size()) - 1;
    }
};

class ReviewStats {
public:
    int accepted = 0;
    double rating = 0;
};

class ActivityEvent {
public:
    QDateTime at;
    QString who, text;
};

enum class EntryFilter { All, Passages, Refusals };

class AccessEntry {
public:
    int id = 0;
    QDateTime at;
    QString who, label, via, kind, detail;
};

// Ce que l'ouverture d'une journée apprend au poste de l'employé.
class DayStart {
public:
    int work = 0, pause = 0, sessionsEver = 0, sessionsToday = 0;
};

// Activité de l'équipe, lue et modifiée sur le serveur.
class ActivityStore {
public:
    QString error() const
    {
        return m_error;
    }

    // Poste de l'employé
    bool start(WorkSession &session, DayStart *day);
    static QJsonObject totals(const WorkSession &session);
    // Travail gardé sur ce poste tant que le serveur ne l'a pas reçu ; message : celui qui n'a pas pu partir.
    static void keepForLater(const WorkSession &session, const QJsonObject &message);
    static void forgetKept(const WorkSession &session);
    QVector<WorkTask> myTasks(double *rating = nullptr);
    bool saveNow(const QJsonObject &message);
    bool startTask(int id);
    bool setSteps(int id, int mask);
    bool submit(const WorkTask &task, const QString &note, const QString &file);

    // Poste du responsable
    QVector<WorkSession> sessions(const QDate &day);
    QVector<ActivityEvent> events(const QDate &day, const QString &who = QString());
    QVector<WorkTask> tasks(const QString &who);
    QHash<QString, QVector<WorkTask>> tasksByPerson();
    QVector<WorkTask> openTasks();
    QVector<WorkTask> pendingReviews();
    bool review(int id, bool accept, int rating, const QString &feedback);
    bool readFile(int attachment, QString *name, QByteArray *content);
    int acceptedToday();
    double averageRating();
    ReviewStats reviewStats(const QString &who);
    QVector<int> dailyWork(const QString &who, int days);
    int countEvents(const QString &who, const QString &text, const QDate &day);
    bool log(const QString &who, const QString &text);
    QVector<AccessEntry> entries(int limit, const QString &via = QString(), EntryFilter filter = EntryFilter::All);

    static int idOf(const QString &reference);
    static QString referenceOf(int employeeId);

private:
    QVector<WorkTask> allTasks();
    QString m_error;
};

QString clockText(int seconds);
