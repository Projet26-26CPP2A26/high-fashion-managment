#include "adminassistant.h"
#include "activitystore.h"
#include "appels.h"
#include "badgeservice.h"
#include "employeerepository.h"
#include "employeetile.h"
#include "taskcatalog.h"
#include <QHash>
#include <QLocale>
#include <QMap>
#include <algorithm>

QString AdminAssistant::database()
{
    QStringList out, names;
    const QHash<int, bool> holders = BadgeService().holders();
    for (const Employee &e : people.loadEmployees()) {
        if (holders.contains(e.id())) {
            names << e.name();
        }
    }
    out << QStringLiteral("Employés ayant un badge (%1) : %2")
               .arg(names.size())
               .arg(names.isEmpty() ? QStringLiteral("aucun") : names.join(", "));
    out << QStringLiteral("Pointage, 7 derniers jours : jour | employé | arrivée | départ | pause min");
    const QDate today = Horloge::aujourdhui();
    int rows = 0;
    for (const Attendance &a : people.hours()) {
        if (a.day() <= today.addDays(-7) || rows++ >= 120) {
            continue;
        }
        out << QStringLiteral("%1 | %2 | %3 | %4 | %5")
                   .arg(a.day().toString("dd/MM"), a.name(), a.arrival().toString("HH:mm"),
                       a.departure().isValid() ? a.departure().toString("HH:mm") : "-")
                   .arg(a.pause());
    }
    int week = 0, day = 0;
    for (const AccessEntry &e : store.entries(500, QString(), EntryFilter::Refusals)) {
        week += e.at.date() > today.addDays(-7);
        day += e.at.date() == today;
    }
    out << QStringLiteral("Accès refusés : %1 sur 7 jours, %2 aujourd'hui").arg(week).arg(day);
    return out.join('\n');
}

QString AdminAssistant::context()
{
    const QDateTime now = Horloge::maintenant();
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
        out << QStringLiteral("Employés : lecture impossible.");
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
        const QStringList alerts = sessionAlerts(s);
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
                         s.login.isValid() ? s.login.time().toString("HH:mm") : QStringLiteral("-"), clockText(s.work),
                         clockText(s.pause), clockText(extra),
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
               .arg(clockText(work), clockText(overtime))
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
    const QDate today = Horloge::aujourdhui();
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
    QSet<int> asking;
    for (const QJsonValue &v : Appels::liste("demandes.liste", {"demandes", "employes"})) {
        if (v["type"].toString() == QLatin1String("TACHE") && v["etat"].toString() == QLatin1String("ATTENTE")) {
            asking.insert(v["employe"].toInt());
        }
    }
    for (const WorkSession &s : store.sessions(today)) {
        const QString who = names.value(s.name, s.name);
        bool waiting = asking.contains(ActivityStore::idOf(s.name));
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
    const QDateTime now = Horloge::maintenant();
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
