#include "productionpage.h"
#include "UiAnimations.h"
#include "dashboardpage.h"
#include "dialogskin.h"
#include "planningpage.h"
#include "statspage.h"
#include "taskspage.h"
#include "trackingpage.h"
#include <QStackedWidget>
#include <QVBoxLayout>

ProductionPage::ProductionPage(QWidget *parent)
    : ModulePage(
          {
              Section("Tableau de bord", "Tableau de bord", "La production de votre atelier, au quotidien.",
                      Icons::Grid),
              Section("Tâches", "Tâches de production", "Créer, modifier et suivre les tâches de l'atelier.",
                      Icons::Document),
              Section("Planning", "Planning automatique",
                      "Priorité puis date de livraison : l'ordre de travail se calcule seul.", Icons::Calendar),
              Section("Suivi", "Suivi de l'avancement", "Progression par commande et étape qui ralentit l'atelier.",
                      Icons::Clock),
              Section("Statistiques", "Statistiques", "Comprendre la répartition de la production.", Icons::Chart),
          },
          parent)
{
    dashboard = new DashboardPage;
    tasks = new TasksPage(&store);
    planning = new PlanningPage;
    tracking = new TrackingPage;
    stats = new StatsPage;
    stack = new QStackedWidget;
    for (QWidget *page : QList<QWidget *>{dashboard, tasks, planning, tracking, stats})
        stack->addWidget(page);
    auto *root = new QVBoxLayout(this);
    root->setContentsMargins(0, 0, 0, 0);
    root->addWidget(stack);

    connect(tasks, &TasksPage::changed, this, &ProductionPage::reload);
    connect(dashboard, &DashboardPage::lateClicked, this, [this] {
        tasks->setStateFilter(1);
        openSection(1);
    });
    connect(dashboard, &DashboardPage::trackingClicked, this, [this] { openSection(3); });
    if (!store.init())
        DialogSkin::warn(this, "AUREA", store.error());
    suivre({"production", "employes", "commandes"}, [this] { reload(); });
}

void ProductionPage::openSection(int index)
{
    Fx::switchPage(stack, index);
    announce(index);
}

void ProductionPage::search(const QString &text)
{
    tasks->setSearch(text);
    if (!text.trimmed().isEmpty() && current() != 1)
        openSection(1);
}

QString ProductionPage::searchHint() const
{
    return "Rechercher une tâche…";
}

QString ProductionPage::help() const
{
    return "Tâches : ajouter, modifier, supprimer, rechercher, filtrer, trier et exporter en PDF.\n\n"
           "Planning : les tâches non terminées sont classées par priorité puis par date de fin prévue.\n\n"
           "Suivi : l'étape qui ralentit l'atelier est celle dont le retard moyen est le plus élevé.\n\n"
           "Chaque tâche est rattachée à une commande et à un employé. Le bouton « Suggérer » propose "
           "l'employé disponible le plus adapté.";
}

void ProductionPage::setActive(bool active)
{
    if (active)
        reload();
}

void ProductionPage::reload()
{
    const QVector<Task> all = store.all();
    dashboard->setTasks(all);
    tasks->setTasks(all);
    planning->setTasks(all);
    tracking->setTasks(all);
    stats->setTasks(all);
    int late = 0;
    for (const Task &task : all)
        late += task.late();
    emit sectionCounted(1, late);
}
