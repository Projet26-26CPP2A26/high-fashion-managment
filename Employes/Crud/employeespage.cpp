#include "employeespage.h"
#include "TransitionAnimation.h"
#include "UiAnimations.h"
#include "activityboard.h"
#include "adminassistant.h"
#include "api.h"
#include "badgepage.h"
#include "demandesboard.h"
#include "employeemodule.h"
#include "heures.h"
#include "passagefeed.h"
#include "polish.h"
#include "reviewboard.h"
#include <QButtonGroup>
#include <QHBoxLayout>
#include <QLineEdit>
#include <QPushButton>
#include <QStackedWidget>
#include <QTabBar>
#include <QTabWidget>
#include <QVBoxLayout>
#include <algorithm>

EmployeesPage::EmployeesPage(ActivityStore &store, QWidget *parent)
    : ModulePage(
          {
              Section(QStringLiteral("Tableau de bord"), QStringLiteral("Tableau de bord"),
                  QStringLiteral("Activité, temps de travail et pauses de l'équipe, en direct."), Icons::Grid),
              Section(QStringLiteral("Revues"), QStringLiteral("Revues"),
                  QStringLiteral("Dépôts des employés : validez, notez ou demandez une correction."), Icons::Check),
              Section(QStringLiteral("Demandes"), QStringLiteral("Demandes"),
                  QStringLiteral("Congés, heures et tâches demandés par l'équipe."), Icons::Calendar),
              Section(QStringLiteral("Employés"), QStringLiteral("Employés"),
                  QStringLiteral("Fiches, disponibilité et charge de travail."), Icons::People),
              Section(QStringLiteral("Affectation"), QStringLiteral("Affectation intelligente"),
                  QStringLiteral("Spécialité, disponibilité et capacité : un choix expliqué."), Icons::Assign),
              Section(QStringLiteral("Pointage"), QStringLiteral("Pointage"),
                  QStringLiteral("Passages en direct, heures travaillées et heures supplémentaires."), Icons::Clock),
              Section(QStringLiteral("Badges"), QStringLiteral("Badges"),
                  QStringLiteral("Carte Arduino, titulaires des badges et accès refusés."), Icons::Badge),
              Section(QStringLiteral("Statistiques"), QStringLiteral("Statistiques"),
                  QStringLiteral("Comprendre la répartition de votre effectif."), Icons::Chart),
          },
          parent)
    , m_store(store)
{
    m_module = new EmployeeModule(this);
    MorphOverlay::breathe();
    m_board = new ActivityBoard(store, m_module->repository(), this);
    MorphOverlay::breathe();
    m_reviews = new ReviewBoard(*m_board, this);
    m_badges = new BadgePage(m_module->repository(), this);
    m_requests = new DemandesBoard(this);
    MorphOverlay::breathe();
    m_pages = new QStackedWidget(this);
    m_pages->addWidget(m_board);
    m_pages->addWidget(m_module);
    m_pages->addWidget(m_reviews);
    m_pages->addWidget(m_badges);
    m_pages->addWidget(m_requests);
    auto *layout = new QVBoxLayout(this);
    layout->setContentsMargins(26, 22, 26, 18);
    layout->addWidget(m_pages);
    buildAttendance();
    if (m_module->ready()) {
        m_board->setEmployees(m_module->repository().loadEmployees());
        buildAssistant();
    }
    suivre({"employes", "taches", "pointages"}, [this] {
        m_module->refresh();
        const QVector<Employee> people = m_module->repository().loadEmployees();
        if (m_module->repository().error().isEmpty()) {
            m_board->setEmployees(people);
        }
    });
    MorphOverlay::breathe();
    auto *tabs = m_module->findChild<QTabWidget *>("employeeTabs");
    tabs->tabBar()->hide();
    connect(tabs, &QTabWidget::currentChanged, this, [this](int tab) {
        const QList<int> sections = {Dashboard, People, Assignments, Attendances, Statistics};
        openSection(sections.value(tab));
    });
    watchCounters();
    TablePolish::apply(this);
    openSection(Dashboard);
}

void EmployeesPage::buildAttendance()
{
    auto *views = new QStackedWidget;
    views->addWidget(new PassageFeed(m_store));
    views->addWidget(new HoursView(m_module->repository(), m_store));
    auto *choices = new QHBoxLayout;
    choices->setSpacing(8);
    auto *group = new QButtonGroup(this);
    const QStringList names = {QStringLiteral("Passages en direct"), QStringLiteral("Heures travaillées")};
    for (int i = 0; i < names.size(); ++i) {
        auto *button = new QPushButton(names[i]);
        button->setProperty("choice", true);
        button->setCheckable(true);
        button->setChecked(i == 0);
        button->setCursor(Qt::PointingHandCursor);
        group->addButton(button);
        choices->addWidget(button);
        connect(button, &QPushButton::clicked, this, [views, i] {
            Fx::switchPage(views, i);
        });
    }
    choices->addStretch();
    auto *page = qobject_cast<QVBoxLayout *>(m_module->findChild<QWidget *>("attendancePage")->layout());
    page->addLayout(choices);
    page->addWidget(views, 1);
}

void EmployeesPage::buildAssistant()
{
    auto *assistant = new AdminAssistant(m_store, m_module->repository(), this);
    assistant->assignTask = [this](int id, const QString &title, int minutes) {
        EmployeeRepository &people = m_module->repository();
        return people.assign(id, title, people.findEmployee(id).specialty(), 0, minutes) ? QString() : people.error();
    };
    assistant->reviewTask = [this](const WorkTask &task, bool accept, int rating, const QString &feedback) {
        return m_board->review(task, accept, rating, feedback);
    };
    assistant->sessionsToday = [this] {
        return m_board->sessionsToday();
    };
    assistant->refreshed = [this] {
        m_module->refresh();
    };
}

void EmployeesPage::watchCounters()
{
    connect(m_requests, &DemandesBoard::compte, this, [this](int waiting) {
        emit sectionCounted(Requests, waiting);
    });
    const auto refusals = [this](bool count) {
        int last = m_lastEntry;
        for (const AccessEntry &entry : m_store.entries(200, QString(), EntryFilter::Refusals)) {
            if (count && entry.id > m_lastEntry && current() != Badges) {
                ++m_refusals;
            }
            last = std::max(last, entry.id);
        }
        m_lastEntry = last;
        emit sectionCounted(Badges, m_refusals);
    };
    const auto reviews = [this] {
        emit sectionCounted(Reviews, int(m_board->reviews().size()));
    };
    connect(&Api::instance(), &Api::change, this, [refusals, reviews](const QSet<QString> &subjects) {
        if (subjects.contains("journal")) {
            refusals(true);
        }
        if (subjects.contains("taches")) {
            reviews();
        }
    });
    // Les compteurs partent après la création de la barre des sections.
    QMetaObject::invokeMethod(
        this,
        [this, refusals, reviews] {
            refusals(false);
            reviews();
            m_requests->relire();
        },
        Qt::QueuedConnection);
}

bool EmployeesPage::ready() const
{
    return m_module->ready();
}

void EmployeesPage::openSection(int index)
{
    switch (index) {
    case Dashboard:
        m_module->setSection(0);
        Fx::switchPage(m_pages, 0);
        break;
    case Reviews:
        Fx::switchPage(m_pages, 2);
        m_reviews->enter();
        break;
    case Requests:
        m_requests->relire();
        Fx::switchPage(m_pages, 4);
        break;
    case Badges:
        m_refusals = 0;
        emit sectionCounted(Badges, 0);
        m_badges->enter();
        Fx::switchPage(m_pages, 3);
        break;
    default:
        m_module->setSection(index == People ? 1 : index == Assignments ? 2 : index == Attendances ? 3 : 4);
        Fx::switchPage(m_pages, 1);
    }
    announce(index);
}

void EmployeesPage::search(const QString &text)
{
    m_module->findChild<QLineEdit *>("employeeSearch")->setText(text);
    m_board->setSearch(text);
    if (!text.trimmed().isEmpty() && current() != Dashboard) {
        openSection(People);
    }
}

QString EmployeesPage::searchHint() const
{
    return QStringLiteral("Rechercher un employé…");
}

QString EmployeesPage::help() const
{
    return QStringLiteral(
        "Employés : ajouter, modifier, supprimer, rechercher, filtrer, trier et exporter en PDF.\n\n"
        "Demandes : congés, corrections d'heures et nouvelles tâches. Un refus doit être expliqué.\n\n"
        "Affectation : modèle de tâche, spécialité, durée, classement puis confirmation. Une surcharge est refusée. "
        "Terminer une tâche libère sa charge.\n\n"
        "Pointage : tous les passages en direct, au bureau et en ligne. « Heures travaillées » : arrivée, départ, "
        "pause, travail net et heures supplémentaires.\n\n"
        "Badges : carte Arduino, association des badges et accès refusés.");
}
