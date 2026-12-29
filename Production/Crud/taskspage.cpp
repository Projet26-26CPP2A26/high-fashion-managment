#include "horloge.h"
#include "taskspage.h"
#include "dialogskin.h"
#include "productiontable.h"
#include "productionui.h"
#include "taskdialog.h"
#include <QtWidgets>

TasksPage::TasksPage(TaskStore *s, QWidget *parent) : QWidget(parent), store(s)
{
    model = new ProductionTaskModel;
    proxy = new TaskProxy(this);
    proxy->setSourceModel(model);
    proxy->setSortRole(Qt::UserRole);

    stateBox = new QComboBox;
    stateBox->addItems({"Toutes les tâches", "En retard", "En cours", "Terminées"});
    prioBox = new QComboBox;
    prioBox->addItems({"Toutes les priorités", "Haute", "Moyenne", "Basse"});
    stateBox->setMinimumWidth(170);
    prioBox->setMinimumWidth(180);
    count = ProductionUi::mk("", "muted");

    auto *bEdit = new QPushButton("Modifier");
    auto *bDel = new QPushButton("Supprimer");
    bDel->setProperty("danger", true);
    auto *bPdf = new QPushButton("Exporter PDF");
    auto *bAdd = new QPushButton("+  Nouvelle tâche");
    bAdd->setProperty("primary", true);
    for (auto *b : {bEdit, bDel, bPdf, bAdd})
        b->setCursor(Qt::PointingHandCursor);

    auto *tool = new QHBoxLayout;
    tool->setSpacing(10);
    tool->addWidget(stateBox);
    tool->addWidget(prioBox);
    tool->addStretch();
    tool->addWidget(count);
    tool->addSpacing(8);
    tool->addWidget(bEdit);
    tool->addWidget(bDel);
    tool->addWidget(bPdf);
    tool->addWidget(bAdd);

    view = new QTableView;
    view->setModel(proxy);
    auto *del = new TaskDelegate(view);
    del->onEdit = [this](const QModelIndex &ix) {
        const int id = ix.data(ProductionTaskModel::TaskRole).value<Task>().id;
        QTimer::singleShot(0, this, [this, id] { editById(id); });
    };
    del->onDelete = [this](const QModelIndex &ix) {
        const int id = ix.data(ProductionTaskModel::TaskRole).value<Task>().id;
        QTimer::singleShot(0, this, [this, id] { deleteById(id); });
    };
    view->setItemDelegate(del);
    view->setMouseTracking(true);
    view->setShowGrid(false);
    view->setFrameShape(QFrame::NoFrame);
    view->setSelectionBehavior(QAbstractItemView::SelectRows);
    view->setSelectionMode(QAbstractItemView::SingleSelection);
    view->setEditTriggers(QAbstractItemView::NoEditTriggers);
    view->setFocusPolicy(Qt::NoFocus);
    view->setHorizontalScrollMode(QAbstractItemView::ScrollPerPixel);
    view->verticalHeader()->hide();
    view->verticalHeader()->setDefaultSectionSize(60);
    auto *h = view->horizontalHeader();
    h->setSortIndicatorShown(false);
    h->setHighlightSections(false);
    h->setDefaultAlignment(Qt::AlignLeft | Qt::AlignVCenter);
    h->setSectionResizeMode(QHeaderView::Fixed);
    const int widths[] = {80, 90, 0, 150, 92, 94, 98, 100, 172};
    for (int i = 0; i < 9; ++i)
        if (widths[i])
            h->resizeSection(i, widths[i]);
    h->setSectionResizeMode(2, QHeaderView::Stretch);
    h->setMinimumSectionSize(60);
    view->setSortingEnabled(true);
    view->sortByColumn(0, Qt::AscendingOrder);
    h->setSortIndicatorShown(false);

    auto *tableLayout = new QVBoxLayout;
    tableLayout->addWidget(view);
    auto *card = ProductionUi::newCard(tableLayout, 10);

    auto *root = new QVBoxLayout(this);
    root->setContentsMargins(26, 22, 26, 18);
    root->setSpacing(16);
    root->addLayout(tool);
    root->addWidget(card, 1);

    connect(stateBox, &QComboBox::currentIndexChanged, this, [this](int i) {
        proxy->setState(i);
        updateCount();
    });
    connect(prioBox, &QComboBox::currentIndexChanged, this, [this](int i) {
        proxy->setPriority(i == 0 ? QString() : prioBox->currentText());
        updateCount();
    });
    connect(view, &QTableView::doubleClicked, this, [this](const QModelIndex &ix) {
        if (ix.column() != 8)
            editById(ix.data(ProductionTaskModel::TaskRole).value<Task>().id);
    });
    connect(bAdd, &QPushButton::clicked, this, [this] { addTask(); });
    connect(bEdit, &QPushButton::clicked, this, [this] {
        const int id = selectedId();
        if (id)
            editById(id);
        else
            DialogSkin::info(this, "AUREA — Production", "Sélectionnez d'abord une tâche dans le tableau.");
    });
    connect(bDel, &QPushButton::clicked, this, [this] {
        const int id = selectedId();
        if (id)
            deleteById(id);
        else
            DialogSkin::info(this, "AUREA — Production", "Sélectionnez d'abord une tâche dans le tableau.");
    });
    connect(bPdf, &QPushButton::clicked, this, [this] { exportPdf(); });
}

void TasksPage::setTasks(const QVector<Task> &t)
{
    const int chosen = selectedId();
    tasks = t;
    model->setRows(t);
    for (int row = 0; chosen && row < proxy->rowCount(); ++row) {
        if (proxy->index(row, 0).data(ProductionTaskModel::TaskRole).value<Task>().id == chosen)
            view->setCurrentIndex(proxy->index(row, 0));
    }
    updateCount();
}

void TasksPage::setSearch(const QString &text)
{
    proxy->setSearch(text);
    updateCount();
}

void TasksPage::setStateFilter(int i)
{
    stateBox->setCurrentIndex(i);
}

void TasksPage::updateCount()
{
    count->setText(
        QString("%1 sur %2 tâche%3").arg(proxy->rowCount()).arg(tasks.size()).arg(tasks.size() > 1 ? "s" : ""));
}

int TasksPage::selectedId() const
{
    const QModelIndex i = view->currentIndex();
    if (!i.isValid() || !view->selectionModel()->hasSelection())
        return 0;
    return i.data(ProductionTaskModel::TaskRole).value<Task>().id;
}

void TasksPage::addTask()
{
    Task t;
    const QVector<OrderInfo> real = store->orders();
    if (real.isEmpty()) {
        DialogSkin::info(this, "Nouvelle tâche", "Créez d'abord une commande dans le module Gestion des commandes.");
        return;
    }
    t.order = real.last().id;
    t.start = Horloge::aujourdhui();
    t.end = Horloge::aujourdhui().addDays(7);
    TaskDialog d(this, "Nouvelle tâche", t, store->people(), tasks, real);
    while (DialogSkin::run(d) == QDialog::Accepted) {
        Task n = d.result();
        if (store->save(n)) {
            emit changed();
            return;
        }
        DialogSkin::warn(this, "Erreur", store->error());
    }
}

void TasksPage::editById(int id)
{
    for (const Task &t : tasks) {
        if (t.id != id)
            continue;
        TaskDialog d(this, "Modifier la tâche " + t.ref(), t, store->people(), tasks, store->orders());
        while (DialogSkin::run(d) == QDialog::Accepted) {
            Task n = d.result();
            if (store->save(n)) {
                emit changed();
                return;
            }
            DialogSkin::warn(this, "Erreur", store->error());
        }
        return;
    }
}

void TasksPage::deleteById(int id)
{
    for (const Task &t : tasks) {
        if (t.id != id)
            continue;
        if (!DialogSkin::ask(this, "Confirmer", QString("Supprimer la tâche %1 (%2) ?").arg(t.ref(), t.step),
                             "Supprimer", "Annuler"))
            return;
        if (!store->remove(id)) {
            DialogSkin::warn(this, "Erreur", store->error());
            return;
        }
        emit changed();
        return;
    }
}

QString TasksPage::reportHtml() const
{
    QString body = "<table width='100%' cellspacing='0' cellpadding='6'>" +
                   ProductionUi::headerRow(
                       {"Réf", "Commande", "Étape", "Employé", "Début", "Fin prévue", "Priorité", "Avancement"});
    for (int r = 0; r < proxy->rowCount(); ++r) {
        const Task t = proxy->index(r, 0).data(ProductionTaskModel::TaskRole).value<Task>();
        body += ProductionUi::htmlRow(
            {t.ref(), t.orderRef(), t.step, t.employeeLabel().isEmpty() ? QStringLiteral("—") : t.employeeLabel(),
             ProductionUi::fmt(t.start), ProductionUi::fmt(t.end), t.priority, QString::number(t.progress) + " %"});
    }
    return ProductionUi::document("Production — Liste des tâches", body + "</table>");
}

void TasksPage::exportPdf()
{
    ProductionUi::savePdf(this, "production_taches.pdf", reportHtml(), true);
}
