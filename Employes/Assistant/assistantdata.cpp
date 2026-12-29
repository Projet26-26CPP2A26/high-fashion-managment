#include "adminassistant.h"
#include "activitystore.h"
#include "employeerepository.h"
#include "employeetile.h"
#include "taskcatalog.h"
#include <QHash>
#include <QLocale>
#include <QMap>
#include <QSqlQuery>
#include <algorithm>

QString AdminAssistant::database()
{
    QStringList out;
    QSqlQuery q;
    if (q.exec("SELECT e.name FROM employee_badges b JOIN employees e ON e.id = b.employee_id ORDER BY UPPER(e.name)")) {
        QStringList names;
        while (q.next()) {
            names << q.value(0).toString();
        }
        out << QStringLiteral("Employés ayant un badge (%1) : %2")
                   .arg(names.size())
                   .arg(names.isEmpty() ? QStringLiteral("aucun") : names.join(", "));
    }
    if (q.exec("SELECT e.name, TRUNC(s.date_scan), MIN(CASE WHEN s.sens = 'ARRIVEE' THEN s.date_scan END), "
               "MAX(CASE WHEN s.sens = 'DEPART' THEN s.date_scan END), COUNT(*) FROM badge_scans s "
               "JOIN employees e ON e.id = s.employee_id WHERE s.date_scan >= TRUNC(SYSDATE) - 6 "
               "GROUP BY e.name, TRUNC(s.date_scan) ORDER BY 2 DESC, 1")) {
        out << QStringLiteral("Badges Oracle, 7 derniers jours : jour | employé | 1re arrivée | dernier départ | passages");
        int rows = 0;
        while (q.next() && rows++ < 120) {
            const QDateTime first = q.value(2).toDateTime(), last = q.value(3).toDateTime();
            out << QStringLiteral("%1 | %2 | %3 | %4 | %5")
                       .arg(q.value(1).toDate().toString("dd/MM"), q.value(0).toString(),
                           first.isValid() ? first.toString("HH:mm") : "-", last.isValid() ? last.toString("HH:mm") : "-")
                       .arg(q.value(4).toInt());
        }
    }
    if (q.exec("SELECT COUNT(*), SUM(CASE WHEN date_scan >= TRUNC(SYSDATE) THEN 1 ELSE 0 END) FROM badge_scans "
               "WHERE sens = 'REFUSE' AND date_scan >= TRUNC(SYSDATE) - 6")
        && q.next()) {
        out << QStringLiteral("Badges refusés : %1 sur 7 jours, %2 aujourd'hui").arg(q.value(0).toInt()).arg(q.value(1).toInt());
    }
    return out.join('\n');
}

QString AdminAssistant::context()
{
    const QDateTime now = QDateTime::currentDateTime();
    if (snapshotAt.isValid() && snapshotAt.secsTo(now) < 60) {
        return snapshot;
    }
    const QLocale locale;
    const QDate today = now.date();
    QStringList out;
    out << QStringLiteral("Maintenant : ") + locale.toString(now, "dddd d MMMM yyyy HH:mm");

    const QVector<Employee> staff = people.loadEmployees();
    const int count = std::min<int>(int(staff.size()), 80);
    QHash<QString, QString> names;
    for (const Employee &e : staff) {
        names.insert(e.reference(), e.name());
    }
    const auto nameOf = [&names](const QString &reference) {
        return names.value(reference, reference);
    };
    if (!people.error().isEmpty()) {
        out << QStringLiteral("Employés : lecture Oracle impossible.");
    } else {
        out << QStringLiteral("Employés (%1) : id | nom | poste | spécialité | embauche | disponible | charge %")
                   .arg(staff.size());
        for (int i = 0; i < count; ++i) {
            const Employee &e = staff[i];
            out << QStringLiteral("%1 | %2 | %3 | %4 | %5 | %6 | %7")
                       .arg(e.id())
                       .arg(e.name(), e.position(), e.specialty(), e.hired().toString("dd/MM/yyyy"),
                           e.available() ? "oui" : "non")
                       .arg(e.load());
        }
        if (staff.size() > 80) {
            out << QStringLiteral("(liste tronquée)");
        }
        out << QStringLiteral("Travail enregistré par jour, 7 derniers jours en heures (J-6 … aujourd'hui) : nom | "
                              "heures | total");
        for (int i = 0; i < count; ++i) {
            const QVector<int> days = store.dailyWork(staff[i].reference(), 7);
            int total = 0;
            QStringList hours;
            for (int seconds : days) {
                total += seconds;
                hours << QString::number(seconds / 3600.0, 'f', 1);
            }
            if (total > 0) {
                out << staff[i].name() + " | " + hours.join(' ') + " | " + QString::number(total / 3600.0, 'f', 1);
            }
        }
    }
    out << database();

    QVector<Assignment> assigned;
    for (const Assignment &a : people.assignments()) {
        if (!a.completed()) {
            assigned.append(a);
        }
    }
    out << QStringLiteral("Affectations en cours (%1) : tâche | employé | spécialité | heures | charge ajoutée %")
               .arg(assigned.size());
    for (int i = 0; i < std::min<int>(int(assigned.size()), 30); ++i) {
        const Assignment &a = assigned[i];
        out << QStringLiteral("%1 | %2 | %3 | %4 | %5").arg(a.title(), a.name(), a.specialty()).arg(a.hours()).arg(a.load());
    }

    out << QStringLiteral("Postes possibles : ") + EmployeeRepository::positions().join(", ");
    out << QStringLiteral("Spécialités possibles : ") + EmployeeRepository::specialties().join(", ");
    out << QStringLiteral("Catalogue des tâches (spécialité : tâche durée min) :");
    for (const QString &s : EmployeeRepository::specialties()) {
        QStringList models;
        for (const TaskModel &m : TaskCatalog::forSpecialty(s)) {
            models << QStringLiteral("%1 %2").arg(m.title).arg(m.minutes);
        }
        out << s + " : " + models.join(" ; ");
    }

    static const QStringList states = {"à faire", "en cours", "terminée", "déposée", "à corriger"};
    const QVector<WorkTask> open = store.openTasks();
    out << QStringLiteral("Tâches ouvertes (%1) : employé | tâche | état | prévu min | passé min").arg(open.size());
    for (int i = 0; i < std::min<int>(int(open.size()), 40); ++i) {
        const WorkTask &t = open[i];
        out << QStringLiteral("%1 | %2 | %3 | %4 | %5")
                   .arg(nameOf(t.who), t.title, states.value(t.state))
                   .arg(t.planned / 60)
                   .arg(t.spent / 60);
    }

    const QVector<WorkTask> pending = store.pendingReviews();
    out << QStringLiteral("Revues en attente (%1) : employé | tâche").arg(pending.size());
    for (int i = 0; i < std::min<int>(int(pending.size()), 20); ++i) {
        out << nameOf(pending[i].who) + " | " + pending[i].title;
    }
    out << QStringLiteral("Revues acceptées aujourd'hui : %1 ; note moyenne : %2")
               .arg(store.acceptedToday())
               .arg(store.averageRating(), 0, 'f', 1);

    static const QMap<QString, QString> words = {{"ARRIVEE", "arrivées"}, {"DEPART", "départs"},
        {"PAUSE", "pauses"}, {"RETOUR", "retours de pause"}, {"REFUSE", "accès refusés"}};
    QMap<QString, int> kinds;
    for (const AccessEntry &e : store.entries(3000)) {
        if (e.at.date() != today) {
            break;
        }
        if (e.who != QStringLiteral("ADMIN") && e.label != QStringLiteral("Responsable RH")) {
            ++kinds[words.value(e.kind, e.kind)];
        }
    }
    QStringList counts;
    for (auto it = kinds.cbegin(); it != kinds.cend(); ++it) {
        counts << QString::number(it.value()) + " " + it.key();
    }
    out << QStringLiteral("Passages du jour par type : ") + (counts.isEmpty() ? "aucun" : counts.join(", "));

    out << AtelierAssistant::data();
    snapshot = out.join('\n');
    snapshotAt = now;
    return snapshot;
}

QString AdminAssistant::dashboard()
{
    if (!sessionsToday) {
        return QString();
    }
    QHash<QString, QString> names;
    for (const Employee &e : people.loadEmployees()) {
        names.insert(e.reference(), e.name());
    }
    int online = 0, paused = 0, work = 0, overtime = 0, watch = 0;
    QStringList lines, watched;
    QMap<QString, QStringList> byStatus;
    for (const WorkSession &s : sessionsToday()) {
        const QString status = s.status();
        const QStringList alerts = SessionStatus::sessionAlerts(s);
        const int extra = std::max(0, s.work - WorkRules::Day);
        work += s.work;
        overtime += extra;
        online += status == QStringLiteral("Actif") || status == QStringLiteral("En pause") || status == QStringLiteral("Inactif");
        paused += status == QStringLiteral("En pause");
        watch += !alerts.isEmpty();
        byStatus[status] << names.value(s.name, s.name);
        if (!alerts.isEmpty()) {
            watched << names.value(s.name, s.name) + " (" + alerts.join(", ") + ")";
        }
        lines << QStringLiteral("%1 | %2 | %3 | %4 | %5 | %6 | %7 | %8/%9 | %10")
                     .arg(names.value(s.name, s.name), status,
                         s.login.isValid() ? s.login.time().toString("HH:mm") : QStringLiteral("-"), WorkRules::clockText(s.work),
                         WorkRules::clockText(s.pause), WorkRules::clockText(extra),
                         s.task.isEmpty() ? QStringLiteral("-")
                                          : QStringLiteral("%1 (%2 / %3 min)")
                                                .arg(s.task)
                                                .arg(s.taskSpent / 60)
                                                .arg(s.taskPlanned / 60))
                     .arg(s.tasksDone)
                     .arg(s.tasksTotal)
                     .arg(alerts.isEmpty() ? QStringLiteral("-") : alerts.join(", "));
    }
    return QStringLiteral("Tableau de bord en direct (%1, chiffres identiques à l'écran) : connectés %2, en pause %3, "
                          "heures travaillées %4, heures supplémentaires %5, employés à surveiller %6\n")
               .arg(QTime::currentTime().toString("HH:mm:ss"))
               .arg(online)
               .arg(paused)
               .arg(WorkRules::clockText(work), WorkRules::clockText(overtime))
               .arg(watch)
        + QStringLiteral("À surveiller : ") + (watched.isEmpty() ? QStringLiteral("personne") : watched.join(" ; ")) + "\n"
        + [&byStatus] {
              QStringList groups;
              for (auto it = byStatus.cbegin(); it != byStatus.cend(); ++it) {
                  groups << QStringLiteral("%1 (%2) : %3").arg(it.key()).arg(it.value().size()).arg(it.value().join(", "));
              }
              return QStringLiteral("Par statut : ") + groups.join(" ; ") + "\n";
          }()
        + QStringLiteral("Détail par employé : nom | statut | arrivée | travail | pause | heures sup | tâche en cours "
                         "(passé / prévu) | tâches terminées/total | à surveiller\n")
        + lines.join('\n');
}

QVector<QStringList> AdminAssistant::issues()
{
    const QDate today = QDate::currentDate();
    const QString day = today.toString(Qt::ISODate);
    QVector<QStringList> out;
    QHash<QString, QString> names;
    for (const Employee &e : people.loadEmployees()) {
        names.insert(e.reference(), e.name());
        if (e.available() && e.load() >= 90) {
            out.append({"load:" + QString::number(e.id()) + day,
                QStringLiteral("**%1** est chargé(e) à **%2 %**").arg(e.name()).arg(e.load()),
                QStringLiteral("Qui peut reprendre une partie des tâches de %1 ?").arg(e.name())});
        }
    }
    const int reviews = int(store.pendingReviews().size());
    if (reviews > 0) {
        out.append({"reviews:" + day + QString::number(reviews),
            QStringLiteral("**%1 revue(s)** à valider").arg(reviews), QStringLiteral("Résume les revues en attente")});
    }
    for (const WorkSession &s : store.sessions(today)) {
        const QString who = names.value(s.name, s.name);
        bool waiting = store.countEvents(s.name, QStringLiteral("Demande une nouvelle tâche"), today) > 0;
        for (const WorkTask &t : store.tasks(s.name)) {
            if (t.state == WorkTask::Todo || t.state == WorkTask::Current || t.state == WorkTask::Rework) {
                waiting = false;
            }
        }
        if (waiting) {
            out.append({"ask:" + s.name + day, QStringLiteral("**%1** demande une nouvelle tâche").arg(who),
                QStringLiteral("Affecte une tâche à %1").arg(who)});
        }
        if (!s.ended() && s.work >= WorkRules::Day) {
            out.append({"over:" + s.name + day, QStringLiteral("**%1** dépasse **8 h** de travail").arg(who),
                QStringLiteral("Quelles sont les heures de %1 aujourd'hui ?").arg(who)});
        }
    }
    out += AtelierAssistant::issues();
    return out;
}

void AdminAssistant::scan()
{
    current.clear();
    for (const QStringList &issue : issues()) {
        current << QString(issue[1]).remove(QStringLiteral("**"));
        if (seen.contains(issue[0])) {
            continue;
        }
        seen.insert(issue[0]);
        queued << issue[1];
        if (queuedAction.isEmpty()) {
            queuedAction = issue[2];
        }
    }
    const QDateTime now = QDateTime::currentDateTime();
    if (queued.isEmpty() || (digestAt.isValid() && digestAt.secsTo(now) < 600)) {
        return;
    }
    QStringList shown = queued.mid(0, 5);
    if (queued.size() > 5) {
        shown << QStringLiteral("et %1 autre(s)").arg(queued.size() - 5);
    }
    alert(queued.size() == 1 ? queued.first() + "."
                             : QStringLiteral("**%1 points à surveiller**\n\n- ").arg(queued.size()) + shown.join("\n- "),
        queuedAction);
    queued.clear();
    queuedAction.clear();
    digestAt = now;
}
