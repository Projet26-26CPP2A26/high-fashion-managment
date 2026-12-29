#include "adminassistant.h"
#include "AnimationSpeed.h"
#include "activitystore.h"
#include "badgeservice.h"
#include "employeerepository.h"
#include "taskcatalog.h"
#include "uihelpers.h"
#include <QFrame>
#include <QGraphicsOpacityEffect>
#include <QHBoxLayout>
#include <QHash>
#include <QJsonDocument>
#include <QLabel>
#include <QPropertyAnimation>
#include <QPushButton>
#include <QSet>
#include <QVBoxLayout>
#include <algorithm>

class AssistantLookup {
public:
    static inline const QStringList Cards = {"01020304", "55667788", "AABBCCDD", "C0FFEE99"};

    static QString badgeFrom(const QString &text)
    {
        static const QList<QPair<QString, QString>> names = {{"bleue", "01020304"}, {"jaune", "55667788"},
            {"rouge", "AABBCCDD"}, {"porte", "C0FFEE99"}, {"verte", "11223344"}};
        const QString lower = text.toLower();
        for (const auto &name : names) {
            if (lower.contains(name.first)) {
                return name.second;
            }
        }
        return BadgeService::normalize(text);
    }

    static bool catalogTask(const QString &wanted, TaskModel &model, QString &specialty)
    {
        for (const QString &s : EmployeeRepository::specialties()) {
            for (const TaskModel &m : TaskCatalog::forSpecialty(s)) {
                if (m.title.compare(wanted, Qt::CaseInsensitive) == 0
                    || (wanted.size() > 4 && m.title.contains(wanted, Qt::CaseInsensitive))) {
                    model = m;
                    specialty = s;
                    return true;
                }
            }
        }
        return false;
    }

    static QString findPerson(const QString &text, const QVector<Employee> &staff, Employee &out)
    {
        const QString wanted = QString(text).remove('#').trimmed();
        bool numeric = false;
        const int id = wanted.toInt(&numeric);
        QVector<Employee> found;
        for (const Employee &e : staff) {
            if ((numeric && e.id() == id) || e.name().compare(wanted, Qt::CaseInsensitive) == 0
                || e.reference().compare(wanted, Qt::CaseInsensitive) == 0) {
                out = e;
                return QString();
            }
            if (!wanted.isEmpty() && e.name().contains(wanted, Qt::CaseInsensitive)) {
                found.append(e);
            }
        }
        if (found.size() == 1) {
            out = found.first();
            return QString();
        }
        if (found.isEmpty()) {
            return QStringLiteral("Aucun employé ne correspond à « %1 ».").arg(wanted);
        }
        QStringList names;
        for (const Employee &e : found) {
            names << e.name();
        }
        return QStringLiteral("Plusieurs employés correspondent : %1. Précisez le nom complet.").arg(names.join(", "));
    }

    static QString personOf(const Employee &e)
    {
        return QStringLiteral("<b>%1</b> (%2)").arg(e.name().toHtmlEscaped(), e.reference());
    }

    static QString pick(const QString &wanted, const QStringList &allowed)
    {
        for (const QString &a : allowed) {
            if (a.compare(wanted, Qt::CaseInsensitive) == 0) {
                return a;
            }
        }
        for (const QString &a : allowed) {
            if (!wanted.isEmpty() && (a.contains(wanted, Qt::CaseInsensitive) || wanted.contains(a, Qt::CaseInsensitive))) {
                return a;
            }
        }
        return QString();
    }
};

void AdminAssistant::proposeAll(const QJsonArray &actions)
{
    collecting = true;
    pendingLoad.clear();
    batchText.clear();
    batchTitle.clear();
    batchRun.clear();
    QStringList problems;
    for (const QJsonValue &value : actions) {
        const QString problem = propose(value.toObject());
        if (!problem.isEmpty() && !problems.contains(problem)) {
            problems << problem;
        }
    }
    collecting = false;
    if (!problems.isEmpty()) {
        bubble(problems.join('\n'), "error");
        note(QStringLiteral("Vérification échouée : ") + problems.join(" ; "));
    }
    if (batchRun.size() == 1) {
        card(batchText.first(), batchTitle.first(), batchRun.first());
        return;
    }
    if (batchRun.isEmpty()) {
        return;
    }
    QStringList numbered;
    for (int i = 0; i < batchText.size(); ++i) {
        numbered << QStringLiteral("<b>%1.</b> ").arg(i + 1) + batchText[i];
    }
    const QVector<std::function<bool(QString &)>> runs = batchRun;
    card(QStringLiteral("<b>%1 actions</b> en une fois :<br><br>").arg(runs.size()) + numbered.join("<br><br>"),
        QStringLiteral("ACTIONS EFFECTUÉES"), [runs](QString &message) {
            QStringList lines;
            int done = 0;
            for (const auto &run : runs) {
                QString line;
                const bool ok = run(line);
                done += ok;
                lines << (ok ? QStringLiteral("✓ ") : QStringLiteral("✗ ")) + line;
            }
            message = QStringLiteral("%1/%2 actions réussies.\n").arg(done).arg(runs.size()) + lines.join('\n');
            return done > 0;
        });
}

QString AdminAssistant::propose(const QJsonObject &action)
{
    const QString name = action.value("name").toString();
    const QJsonObject args = action.value("args").toObject();
    if (AtelierAssistant::handles(name)) {
        return atelier.propose(name, args);
    }
    const QString wanted = args.value("employe").toString().trimmed();
    Employee who;
    QString problem;
    const bool global = name == "affecter_toutes" || name == "ajouter_employe" || name == "traiter_revue";
    if (!global && (name != "affecter_tache" || !wanted.isEmpty())) {
        problem = AssistantLookup::findPerson(wanted, people.loadEmployees(), who);
    }
    if (problem.isEmpty()) {
        if (name == "affecter_toutes") {
            problem = bulkAction(args);
        } else if (name == "traiter_revue") {
            problem = reviewAction(args);
        } else if (name.endsWith("_employe")) {
            problem = employeeAction(name, args, who);
        } else if (name == "affecter_tache") {
            problem = taskAction(args, who);
        } else {
            problem = badgeAction(args, who, name == "attribuer_badge");
        }
    }
    return problem;
}

QString AdminAssistant::badgeAction(const QJsonObject &args, const Employee &who, bool assign)
{
    BadgeService service;
    const QString current = service.badgeOf(who.id());
    if (!assign) {
        if (current.isEmpty()) {
            return QStringLiteral("%1 n'a pas de badge.").arg(who.name());
        }
        card(QStringLiteral("Retirer le badge de %1.").arg(AssistantLookup::personOf(who)), QStringLiteral("BADGE RETIRÉ"),
            [who](QString &message) {
                BadgeService s;
                if (!s.release(who.id())) {
                    message = s.error();
                    return false;
                }
                message = QStringLiteral("Badge retiré à %1 (%2).").arg(who.name(), who.reference());
                return true;
            });
        return QString();
    }
    const QString given = args.value("badge").toString().trimmed();
    const QString admin = BadgeService::admin();
    QString uid = given.isEmpty() ? QString() : AssistantLookup::badgeFrom(given);
    if (given.isEmpty()) {
        for (const QString &c : AssistantLookup::Cards) {
            if (c != admin && !service.employeeOf(c)) {
                uid = c;
                break;
            }
        }
    }
    if (uid.isEmpty()) {
        return given.isEmpty() ? QStringLiteral("Aucune carte libre : indiquez le numéro d'une nouvelle carte.")
                               : QStringLiteral("Identifiant de badge invalide : 4 à 20 caractères 0-9 et A-F.");
    }
    if (uid == admin) {
        return QStringLiteral("Ce badge est réservé au responsable RH.");
    }
    const int owner = service.employeeOf(uid);
    if (owner && owner != who.id()) {
        return QStringLiteral("Ce badge appartient déjà à %1.").arg(people.findEmployee(owner).name());
    }
    if (current == uid) {
        return QStringLiteral("%1 possède déjà ce badge.").arg(who.name());
    }
    card(QStringLiteral("Créer le <b>Badge de %1</b> (%2) avec %3.")
                .arg(who.name().toHtmlEscaped(), who.reference(),
                    given.isEmpty() ? QStringLiteral("une carte libre choisie automatiquement")
                                    : QStringLiteral("la carte indiquée"))
            + (current.isEmpty() ? QString()
                                 : QStringLiteral("<br><span style='color:#8f8c86'>Son badge actuel sera remplacé.</span>")),
        QStringLiteral("BADGE CRÉÉ"), [who, uid](QString &message) {
            BadgeService s;
            if (!s.assign(uid, who.id())) {
                message = s.error();
                return false;
            }
            message = QStringLiteral("Badge de %1 créé (%2), visible dans la page Badges.").arg(who.name(), who.reference());
            return true;
        });
    return QString();
}

QString AdminAssistant::taskAction(const QJsonObject &args, Employee who)
{
    if (!assignTask) {
        return QStringLiteral("L'affectation de tâches est indisponible.");
    }
    QString title = args.value("tache").toString().trimmed().left(200);
    if (title.isEmpty()) {
        return QStringLiteral("Indiquez la tâche à affecter.");
    }
    TaskModel model;
    QString specialty;
    const bool known = AssistantLookup::catalogTask(title, model, specialty);
    if (known) {
        title = model.title;
    }
    int minutes = args.value("duree_minutes").toInt();
    if (minutes <= 0 && known) {
        minutes = model.minutes;
    }
    if (minutes <= 0) {
        return QStringLiteral("Indiquez la durée de « %1 ».").arg(title);
    }
    if (minutes > 40 * 60) {
        return QStringLiteral("Durée trop longue : 40 h au maximum.");
    }
    const int hours = std::clamp((minutes + 59) / 60, 1, 40);
    QString why;
    if (!who.id()) {
        for (const EmployeeCandidate &c : people.rank(specialty, hours)) {
            if (c.employee().load() + pendingLoad.value(c.employee().id()) + EmployeeRepository::taskLoad(hours) <= 100) {
                who = c.employee();
                why = QStringLiteral(" · choisi par l'affectation intelligente (score %1/100)").arg(c.score());
                break;
            }
        }
        if (!who.id()) {
            return QStringLiteral("Aucun employé disponible n'a la capacité pour cette tâche.");
        }
    }
    if (!who.available()) {
        return QStringLiteral("%1 n'est pas disponible.").arg(who.name());
    }
    const int extra = EmployeeRepository::taskLoad(hours);
    const int load = who.load() + pendingLoad.value(who.id());
    if (load + extra > 100) {
        return QStringLiteral("%1 n'a pas la capacité pour « %2 » (charge %3 %). Choisissez un autre employé ou une durée "
                              "plus courte.")
            .arg(who.name(), title)
            .arg(load);
    }
    pendingLoad[who.id()] += extra;
    card(QStringLiteral("Affecter « <b>%1</b> » (%2) à %3.")
                .arg(title.toHtmlEscaped(), UiHelpers::duration(minutes), AssistantLookup::personOf(who))
            + QStringLiteral("<br><span style='color:#8f8c86'>%1 · charge %2 % → %3 %%4</span>")
                  .arg(who.specialty().toHtmlEscaped())
                  .arg(load)
                  .arg(load + extra)
                  .arg(why),
        QStringLiteral("TÂCHE AFFECTÉE"), [this, who, title, minutes](QString &message) {
            message = assignTask(who.id(), title, minutes);
            if (!message.isEmpty()) {
                return false;
            }
            message = QStringLiteral("Tâche « %1 » affectée à %2 (%3), visible sur son bureau.")
                          .arg(title, who.name(), who.reference());
            return true;
        });
    return QString();
}

QString AdminAssistant::bulkAction(const QJsonObject &args)
{
    if (!assignTask) {
        return QStringLiteral("L'affectation de tâches est indisponible.");
    }
    class Plan {
    public:
        Employee who;
        QString title;
        int minutes = 0;
    };
    const QString only = args.value("specialite").toString().trimmed();
    QHash<QString, QSet<QString>> busy;
    for (const WorkTask &t : store.openTasks()) {
        if (t.state != WorkTask::Submitted) {
            busy[t.who].insert(t.title.toLower());
        }
    }
    QVector<Plan> plans;
    QStringList lines, full;
    for (const Employee &e : people.loadEmployees()) {
        if (!e.available() || !busy.value(e.reference()).isEmpty()
            || (!only.isEmpty() && !e.specialty().contains(only, Qt::CaseInsensitive))) {
            continue;
        }
        const int load = e.load() + pendingLoad.value(e.id());
        bool placed = false;
        for (const TaskModel &m : TaskCatalog::forSpecialty(e.specialty())) {
            const int extra = EmployeeRepository::taskLoad(std::clamp((m.minutes + 59) / 60, 1, 40));
            if (load + extra > 100) {
                continue;
            }
            pendingLoad[e.id()] += extra;
            plans.append(Plan{e, m.title, m.minutes});
            lines << QStringLiteral("• <b>%1</b> → %2 (%3) <span style='color:#8f8c86'>· charge %4 % → %5 %</span>")
                         .arg(e.name().toHtmlEscaped(), m.title.toHtmlEscaped(), UiHelpers::duration(m.minutes))
                         .arg(load)
                         .arg(load + extra);
            placed = true;
            break;
        }
        if (!placed) {
            full << e.name();
        }
        if (plans.size() >= 25) {
            break;
        }
    }
    if (plans.isEmpty()) {
        return full.isEmpty() ? QStringLiteral("Tous les employés disponibles ont déjà une tâche en cours.")
                              : QStringLiteral("Aucune capacité libre pour : %1.").arg(full.join(", "));
    }
    QString summary =
        QStringLiteral("Donner une tâche de sa spécialité à <b>%1 employé(s)</b> sans tâche en cours :<br>").arg(plans.size())
        + lines.join("<br>");
    if (!full.isEmpty()) {
        summary += QStringLiteral("<br><span style='color:#8f8c86'>Sans capacité suffisante : %1</span>")
                       .arg(full.join(", ").toHtmlEscaped());
    }
    card(summary, QStringLiteral("TÂCHES AFFECTÉES"), [this, plans](QString &message) {
        QStringList lines;
        int done = 0;
        for (const Plan &p : plans) {
            const QString error = assignTask(p.who.id(), p.title, p.minutes);
            done += error.isEmpty();
            lines << (error.isEmpty() ? QStringLiteral("✓ %1 → %2").arg(p.who.name(), p.title)
                                      : QStringLiteral("✗ %1 → %2 : %3").arg(p.who.name(), p.title, error));
        }
        message = QStringLiteral("%1/%2 tâche(s) affectée(s), visibles sur les bureaux.\n").arg(done).arg(plans.size())
            + lines.join('\n');
        return done > 0;
    });
    return QString();
}

QString AdminAssistant::employeeAction(const QString &name, const QJsonObject &args, const Employee &who)
{
    if (name == "supprimer_employe") {
        card(QStringLiteral("<span style='color:#f0b9bb'>Supprimer définitivement</span> %1 ? Ses tâches de production "
                            "et son badge seront supprimés.")
                 .arg(AssistantLookup::personOf(who)),
            QStringLiteral("EMPLOYÉ SUPPRIMÉ"), [this, who](QString &message) {
                if (!people.deleteEmployee(who.id())) {
                    message = people.error();
                    return false;
                }
                message = QStringLiteral("%1 a été supprimé(e).").arg(who.name());
                return true;
            });
        return QString();
    }
    const bool adding = name == "ajouter_employe";
    Employee e = adding ? Employee() : who;
    QStringList changes;
    const auto text = [&args](const char *key) {
        return args.value(QLatin1String(key)).toString().trimmed();
    };
    if (!text("nom").isEmpty()) {
        e.setName(text("nom"));
        changes << QStringLiteral("nom : <b>%1</b>").arg(e.name().toHtmlEscaped());
    }
    if (!text("email").isEmpty()) {
        e.setEmail(text("email"));
        changes << QStringLiteral("e-mail : <b>%1</b>").arg(e.email().toHtmlEscaped());
    }
    if (!text("poste").isEmpty()) {
        const QString position = AssistantLookup::pick(text("poste"), EmployeeRepository::positions());
        if (position.isEmpty()) {
            return QStringLiteral("Poste inconnu. Postes possibles : %1.").arg(EmployeeRepository::positions().join(", "));
        }
        e.setPosition(position);
        changes << QStringLiteral("poste : <b>%1</b>").arg(position.toHtmlEscaped());
    }
    if (!text("specialite").isEmpty()) {
        const QString specialty = AssistantLookup::pick(text("specialite"), EmployeeRepository::specialties());
        if (specialty.isEmpty()) {
            return QStringLiteral("Spécialité inconnue. Spécialités possibles : %1.")
                .arg(EmployeeRepository::specialties().join(", "));
        }
        e.setSpecialty(specialty);
        changes << QStringLiteral("spécialité : <b>%1</b>").arg(specialty.toHtmlEscaped());
    }
    if (args.contains("disponible")) {
        e.setAvailable(args.value("disponible").toBool());
        changes << QStringLiteral("disponible : <b>%1</b>").arg(e.available() ? "oui" : "non");
    } else if (adding) {
        e.setAvailable(true);
    }
    if (args.contains("charge_base")) {
        e.setBaseLoad(std::clamp(args.value("charge_base").toInt(), 0, 100));
        changes << QStringLiteral("charge de base : <b>%1 %</b>").arg(e.baseLoad());
    } else if (adding) {
        e.setBaseLoad(0);
    }
    if (adding) {
        e.setHired(QDate::currentDate());
    }
    if (changes.isEmpty()) {
        return QStringLiteral("Indiquez ce qu'il faut modifier pour %1.").arg(who.name());
    }
    const QString problem = EmployeeRepository::validate(e);
    if (!problem.isEmpty()) {
        return problem;
    }
    const QString summary = adding
        ? QStringLiteral("Ajouter l'employé <b>%1</b> :<br>%2").arg(e.name().toHtmlEscaped(), changes.join("<br>"))
        : QStringLiteral("Modifier %1 :<br>%2").arg(AssistantLookup::personOf(who), changes.join("<br>"));
    card(summary, adding ? QStringLiteral("EMPLOYÉ AJOUTÉ") : QStringLiteral("FICHE MODIFIÉE"),
        [this, e, adding](QString &message) {
            Employee saved = e;
            if (!(adding ? people.addEmployee(saved) : people.updateEmployee(saved))) {
                message = people.error();
                return false;
            }
            message = adding ? QStringLiteral("%1 a été ajouté(e) à l'équipe.").arg(saved.name())
                             : QStringLiteral("Fiche de %1 mise à jour.").arg(saved.name());
            return true;
        });
    return QString();
}

QString AdminAssistant::reviewAction(const QJsonObject &args)
{
    if (!reviewTask) {
        return QStringLiteral("Les revues sont indisponibles.");
    }
    QHash<QString, QString> names;
    for (const Employee &e : people.loadEmployees()) {
        names.insert(e.reference(), e.name());
    }
    const QString wanted = args.value("revue").toString().trimmed();
    QVector<WorkTask> found;
    const QVector<WorkTask> pending = store.pendingReviews();
    for (const WorkTask &t : pending) {
        if (wanted.contains(names.value(t.who, t.who), Qt::CaseInsensitive) && wanted.contains(t.title, Qt::CaseInsensitive)) {
            found.append(t);
        }
    }
    for (const WorkTask &t : found.isEmpty() ? pending : QVector<WorkTask>()) {
        const QString who = names.value(t.who, t.who);
        if (wanted.isEmpty() || who.contains(wanted, Qt::CaseInsensitive) || t.title.contains(wanted, Qt::CaseInsensitive)
            || wanted.contains(who, Qt::CaseInsensitive)) {
            found.append(t);
        }
    }
    if (found.isEmpty()) {
        return QStringLiteral("Aucune revue en attente ne correspond à « %1 ».").arg(wanted);
    }
    if (found.size() > 1) {
        QStringList list;
        for (const WorkTask &t : found) {
            list << names.value(t.who, t.who) + " · " + t.title;
        }
        return QStringLiteral("Plusieurs revues correspondent : %1. Précisez l'employé ou la tâche.").arg(list.join(" ; "));
    }
    const WorkTask task = found.first();
    const bool accept = args.value("decision").toString().toLower().startsWith('v');
    const int rating = std::clamp(args.value("note").toInt(accept ? 4 : 2), 1, 5);
    const QString feedback = args.value("commentaire").toString().trimmed().left(500);
    if (!accept && feedback.isEmpty()) {
        return QStringLiteral("Indiquez ce qu'il faut corriger pour « %1 ».").arg(task.title);
    }
    const QString who = names.value(task.who, task.who);
    const QString summary = (accept ? QStringLiteral("Valider « <b>%1</b> » de <b>%2</b> avec la note <b>%3/5</b>.")
                                    : QStringLiteral("Demander une correction sur « <b>%1</b> » de <b>%2</b>."))
                                .arg(task.title.toHtmlEscaped(), who.toHtmlEscaped())
                                .arg(rating)
        + (feedback.isEmpty() ? QString()
                              : QStringLiteral("<br><span style='color:#8f8c86'>Commentaire : %1</span>")
                                    .arg(feedback.toHtmlEscaped()));
    card(summary, accept ? QStringLiteral("DÉPÔT VALIDÉ") : QStringLiteral("CORRECTION DEMANDÉE"),
        [this, task, accept, rating, feedback, who](QString &message) {
            if (!reviewTask(task, accept, rating, feedback)) {
                message = store.error();
                return false;
            }
            message = accept ? QStringLiteral("« %1 » de %2 validé (%3/5).").arg(task.title, who).arg(rating)
                             : QStringLiteral("Correction demandée à %1 pour « %2 ».").arg(who, task.title);
            return true;
        });
    return QString();
}

void AdminAssistant::card(const QString &summary, const QString &doneTitle, const std::function<bool(QString &)> &run)
{
    if (collecting) {
        batchText << summary;
        batchTitle << doneTitle;
        batchRun << run;
        return;
    }
    auto *frame = new QFrame;
    frame->setObjectName("assistantCard");
    auto *box = new QVBoxLayout(frame);
    box->setContentsMargins(14, 12, 14, 12);
    box->setSpacing(8);
    auto *title = new QLabel(QStringLiteral("CONFIRMATION REQUISE"));
    title->setObjectName("cardTitle");
    auto *text = new QLabel(summary);
    text->setTextFormat(Qt::RichText);
    text->setWordWrap(true);
    auto *buttons = new QWidget;
    auto *row = new QHBoxLayout(buttons);
    row->setContentsMargins(0, 4, 0, 0);
    row->addStretch();
    auto *cancel = new QPushButton(QStringLiteral("Annuler"));
    auto *confirm = new QPushButton(QStringLiteral("Confirmer"));
    confirm->setProperty("primary", true);
    for (QPushButton *b : {cancel, confirm}) {
        b->setCursor(Qt::PointingHandCursor);
        row->addWidget(b);
    }
    box->addWidget(title);
    box->addWidget(text);
    box->addWidget(buttons);
    auto *line = new QHBoxLayout;
    line->addWidget(frame);
    thread->insertLayout(thread->count() - 1, line);
    auto *fade = new QGraphicsOpacityEffect(frame);
    frame->setGraphicsEffect(fade);
    auto *in = new QPropertyAnimation(fade, "opacity", frame);
    in->setDuration(Motion::Slow);
    in->setEasingCurve(QEasingCurve::OutCubic);
    in->setStartValue(0.0);
    in->setEndValue(1.0);
    connect(in, &QAbstractAnimation::finished, frame, [frame] {
        frame->setGraphicsEffect(nullptr);
    });
    in->start(QAbstractAnimation::DeleteWhenStopped);

    const auto close = [title, buttons](const QString &label, const QString &color) {
        title->setText(label);
        title->setStyleSheet(QStringLiteral("color: %1;").arg(color));
        buttons->hide();
    };
    connect(cancel, &QPushButton::clicked, this, [this, close] {
        close(QStringLiteral("ANNULÉ"), QStringLiteral("#8f8c86"));
        note(QStringLiteral("Action annulée par l'administrateur."));
    });
    connect(confirm, &QPushButton::clicked, this, [this, close, text, summary, doneTitle, run] {
        QString message;
        if (!run(message)) {
            close(QStringLiteral("ÉCHEC"), QStringLiteral("#d98b8b"));
            text->setText(
                summary + QStringLiteral("<br><span style='color:#f0b9bb'>%1</span>").arg(message.toHtmlEscaped().replace('\n', "<br>")));
            note(QStringLiteral("Échec : ") + message);
            return;
        }
        close(doneTitle, QStringLiteral("#7fc08a"));
        text->setText(QStringLiteral("<span style='color:#7fc08a'>✓</span> ") + message.toHtmlEscaped().replace('\n', "<br>")
            + QStringLiteral("<br><span style='color:#8f8c86'>Enregistré à %1.</span>")
                  .arg(QTime::currentTime().toString("HH:mm")));
        store.logAt(QStringLiteral("ADMIN"), message, QDateTime::currentDateTime());
        snapshotAt = QDateTime();
        if (refreshed) {
            refreshed();
        }
        note(QStringLiteral("Action effectuée : ") + message);
    });
}
