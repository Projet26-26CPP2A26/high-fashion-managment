#include "employeespage.h"
#include "TransitionAnimation.h"
#include "UiAnimations.h"
#include "activityboard.h"
#include "adminassistant.h"
#include "badgepage.h"
#include "companylink.h"
#include "companysimulator.h"
#include "employeemodule.h"
#include "heures.h"
#include "passagefeed.h"
#include "polish.h"
#include "reviewboard.h"
#include <QButtonGroup>
#include <QHBoxLayout>
#include <QLineEdit>
#include <QPushButton>
#include <QSqlDatabase>
#include <QStackedWidget>
#include <QTabBar>
#include <QTabWidget>
#include <QTimer>
#include <QVBoxLayout>
#include <algorithm>

EmployeesPage::EmployeesPage(ActivityStore &store, bool demo, QWidget *parent)
    : ModulePage(
          {
              Section(QStringLiteral("Tableau de bord"), QStringLiteral("Tableau de bord"),
                  QStringLiteral("Activité, temps de travail et pauses de l'équipe, en direct."), Icons::Grid),
              Section(QStringLiteral("Revues"), QStringLiteral("Revues"),
                  QStringLiteral("Dépôts des employés : validez, notez ou demandez une correction."), Icons::Check),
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
    m_board = new ActivityBoard(store, this);
    MorphOverlay::breathe();
    m_reviews = new ReviewBoard(*m_board, this);
    m_badges = new BadgePage(m_module->repository(), store, this);
    MorphOverlay::breathe();
    m_pages = new QStackedWidget(this);
    m_pages->addWidget(m_board);
    m_pages->addWidget(m_module);
    m_pages->addWidget(m_reviews);
    m_pages->addWidget(m_badges);
    auto *layout = new QVBoxLayout(this);
    layout->setContentsMargins(26, 22, 26, 18);
    layout->addWidget(m_pages);
    connect(m_badges, &BadgePage::attendanceChanged, m_module, &EmployeeModule::refresh);
    buildAttendance();
    if (m_module->ready()) {
        buildSimulator(demo);
        m_link = new CompanyLink(m_module->repository(), store, *m_board, this);
        m_board->assignHandler = [this](int id, const QString &title, int minutes) {
            return m_link->assignTask(id, title, minutes);
        };
        connect(m_link, &CompanyLink::changed, m_module, &EmployeeModule::refresh);
    }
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

void EmployeesPage::buildSimulator(bool demo)
{
    auto *simulator = new CompanySimulator(
        m_store, m_module->repository().loadEmployees(), this, QString(), demo, m_badges->holders());
    connect(m_badges, &BadgePage::passed, simulator, &CompanySimulator::badge);
    connect(m_module, &QObject::destroyed, simulator, &QObject::deleteLater);
    auto *people = new QTimer(this);
    people->start(15000);
    connect(people, &QTimer::timeout, simulator, [this, simulator] {
        const auto list = m_module->repository().loadEmployees();
        if (m_module->repository().error().isEmpty()) {
            simulator->setEmployees(list);
        }
    });
}

void EmployeesPage::buildAssistant(QWidget *host, const std::function<void()> &refreshed)
{
    if (!m_module->ready()) {
        return;
    }
    auto *assistant = new AdminAssistant(m_store, m_module->repository(), host);
    assistant->assignTask = m_board->assignHandler;
    assistant->reviewTask = [this](const WorkTask &task, bool accept, int rating, const QString &feedback) {
        return m_board->review(task, accept, rating, feedback);
    };
    assistant->sessionsToday = [this] {
        return m_board->sessionsToday();
    };
    assistant->refreshed = refreshed;
}

void EmployeesPage::watchCounters()
{
    for (const AccessEntry &entry : m_store.entries(200)) {
        m_lastEntry = std::max(m_lastEntry, entry.id);
    }
    auto *timer = new QTimer(this);
    timer->start(1000);
    connect(timer, &QTimer::timeout, this, [this] {
        for (const AccessEntry &entry : m_store.entriesAfter(m_lastEntry)) {
            m_lastEntry = std::max(m_lastEntry, entry.id);
            if (entry.kind == "REFUSE" && current() != Badges) {
                ++m_refusals;
            }
        }
        emit sectionCounted(Badges, m_refusals);
        emit sectionCounted(Reviews, int(m_board->reviews().size()));
    });
}

void EmployeesPage::refreshData()
{
    m_module->refresh();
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
    case Badges:
        m_refusals = 0;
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
        "Affectation : modèle de tâche, spécialité, durée, classement puis confirmation. Une surcharge est refusée. "
        "Terminer une tâche libère sa charge.\n\n"
        "Pointage : tous les passages en direct, au bureau et en ligne. « Heures travaillées » : arrivée, départ, "
        "pause, travail net et heures supplémentaires.\n\n"
        "Badges : carte Arduino, association des badges et accès refusés.");
}
