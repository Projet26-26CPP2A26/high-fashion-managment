#include "horloge.h"
#include "dashboardpage.h"
#include "analytics.h"
#include "productionui.h"
#include <QtWidgets>

DashboardPage::DashboardPage(QWidget *parent) : QWidget(parent)
{
    auto kpi = [](const QString &title, Kit::Icon icon, QLabel *&value, QLabel *&suffix) {
        auto *v = new QVBoxLayout;
        v->setSpacing(6);
        auto *top = new QHBoxLayout;
        top->addWidget(ProductionUi::mk(title, "muted"));
        top->addStretch();
        top->addWidget(ProductionUi::iconBox(icon));
        value = ProductionUi::mk("0", "kpi");
        suffix = ProductionUi::mk("", "muted");
        auto *row = new QHBoxLayout;
        row->setSpacing(8);
        row->addWidget(value, 0, Qt::AlignBottom);
        row->addWidget(suffix, 0, Qt::AlignBottom);
        row->addStretch();
        v->addLayout(top);
        v->addLayout(row);
        return ProductionUi::newCard(v, 18);
    };
    QLabel *dummy = nullptr;
    auto *k1 = kpi("Tâches", Kit::Icon::List, vTotal, dummy);
    dummy->setText("au total");
    auto *k2 = kpi("En cours", Kit::Icon::Clock, vActive, vActiveSub);
    auto *k3 = kpi("Terminées", Kit::Icon::Check, vDone, vDonePct);
    vDonePct->setProperty("ok", true);
    QLabel *dummy2 = nullptr;
    auto *k4 = kpi("Avancement moyen", Kit::Icon::Trend, vAvg, dummy2);
    dummy2->setText("toutes tâches");
    callout = new QPushButton;
    callout->setObjectName("callout");
    callout->setCursor(Qt::PointingHandCursor);
    callout->setMinimumHeight(92);
    callout->setIconSize(QSize(22, 22));
    connect(callout, &QPushButton::clicked, this, &DashboardPage::lateClicked);

    auto *kpis = new QHBoxLayout;
    kpis->setSpacing(16);
    for (auto *k : {k1, k2, k3, k4})
        kpis->addWidget(k, 3);
    kpis->addWidget(callout, 4);

    chart = new AreaChart;
    auto *cl = new QVBoxLayout;
    cl->setSpacing(10);
    cl->addLayout(ProductionUi::cardHeader("Charge de production", "7 prochains jours"));
    cl->addWidget(chart);
    auto *chartCard = ProductionUi::newCard(cl, 22);

    dueTable = new QTableWidget(0, 5);
    ProductionUi::setupTable(dueTable);
    dueTable->setHorizontalHeaderLabels({"Réf", "Étape", "Employé", "Fin prévue", "Avancement"});
    dueTable->horizontalHeader()->setSectionResizeMode(QHeaderView::Stretch);
    dueTable->horizontalHeader()->setSectionResizeMode(0, QHeaderView::Fixed);
    dueTable->horizontalHeader()->setSectionResizeMode(3, QHeaderView::Fixed);
    dueTable->horizontalHeader()->setSectionResizeMode(4, QHeaderView::Fixed);
    dueTable->setColumnWidth(0, 96);
    dueTable->setColumnWidth(3, 108);
    dueTable->setColumnWidth(4, 100);
    auto *dl = new QVBoxLayout;
    dl->setSpacing(8);
    dl->addLayout(ProductionUi::cardHeader("Échéances proches", "Date de fin croissante"));
    dl->addWidget(dueTable);
    auto *dueCard = ProductionUi::newCard(dl, 22);

    auto *left = new QVBoxLayout;
    left->setSpacing(18);
    left->addWidget(chartCard);
    left->addWidget(dueCard);
    left->addStretch();

    miniGrid = new QGridLayout;
    miniGrid->setSpacing(12);
    auto *pl = new QVBoxLayout;
    pl->setSpacing(14);
    pl->addLayout(ProductionUi::cardHeader("Tâches prioritaires", "Haute priorité en premier"));
    pl->addLayout(miniGrid);
    auto *prioCard = ProductionUi::newCard(pl, 22);

    bnName = ProductionUi::mk("—", "bigserif");
    bnText = ProductionUi::mk("", "muted");
    bnText->setWordWrap(true);
    auto *more = new QPushButton("Voir le suivi de l'avancement  ›");
    more->setObjectName("link");
    more->setCursor(Qt::PointingHandCursor);
    connect(more, &QPushButton::clicked, this, &DashboardPage::trackingClicked);
    auto *bl = new QVBoxLayout;
    bl->setSpacing(8);
    bl->addLayout(ProductionUi::cardHeader("Étape qui ralentit l'atelier"));
    bl->addWidget(bnName);
    bl->addWidget(bnText);
    bl->addWidget(more);
    auto *bnCard = ProductionUi::newCard(bl, 22);

    auto *right = new QVBoxLayout;
    right->setSpacing(18);
    right->addWidget(prioCard);
    right->addWidget(bnCard);
    right->addStretch();

    auto *cols = new QHBoxLayout;
    cols->setSpacing(18);
    cols->addLayout(left, 6);
    cols->addLayout(right, 5);

    auto *content = new QWidget;
    auto *cv = new QVBoxLayout(content);
    cv->setContentsMargins(26, 22, 20, 18);
    cv->setSpacing(18);
    cv->addLayout(kpis);
    cv->addLayout(cols);
    cv->addStretch();

    auto *scroll = new QScrollArea;
    scroll->setWidgetResizable(true);
    scroll->setFrameShape(QFrame::NoFrame);
    scroll->setWidget(content);
    auto *root = new QVBoxLayout(this);
    root->setContentsMargins(0, 0, 0, 0);
    root->addWidget(scroll);
}

void DashboardPage::setTasks(const QVector<Task> &tasks)
{
    int active = 0, done = 0, late = 0, sum = 0;
    for (const Task &t : tasks) {
        (t.done() ? done : active)++;
        late += t.late();
        sum += t.progress;
    }
    vTotal->setText(QString::number(tasks.size()));
    vActive->setText(QString::number(active));
    vActiveSub->setText(QString("sur %1").arg(tasks.size()));
    vDone->setText(QString::number(done));
    vDonePct->setText(tasks.isEmpty() ? QString() : QString("%1 %").arg(done * 100 / tasks.size()));
    vAvg->setText(tasks.isEmpty() ? "0 %" : QString("%1 %").arg(qRound(sum / double(tasks.size()))));
    if (late > 0) {
        callout->setText(QString("  %1 tâche%2 en retard    ›").arg(late).arg(late > 1 ? "s" : ""));
        callout->setIcon(QIcon(Kit::pixmap(Kit::Icon::Alert, 22, QColor("#2a2418"))));
    } else {
        callout->setText("  Aucun retard    ›");
        callout->setIcon(QIcon(Kit::pixmap(Kit::Icon::Check, 22, QColor("#2a2418"))));
    }

    QStringList labels;
    for (int i = 0; i < 7; ++i)
        labels << QLocale().toString(Horloge::aujourdhui().addDays(i), "ddd");
    QVector<double> w;
    for (int v : Analytics::workload(tasks, 7))
        w << v;
    chart->setData(w, labels);

    ProductionUi::clearLayout(miniGrid);
    const QVector<Task> plan = Analytics::planning(tasks);
    for (int i = 0; i < std::min<int>(6, plan.size()); ++i) {
        const Task &t = plan[i];
        auto *f = new QFrame;
        f->setProperty("mini", true);
        auto *v = new QVBoxLayout(f);
        v->setContentsMargins(14, 14, 14, 14);
        v->setSpacing(8);
        auto *top = new QHBoxLayout;
        auto *av =
            new QLabel(t.employeeName.isEmpty() ? QStringLiteral("–") : ProductionUi::initialsOf(t.employeeName));
        av->setObjectName("avatar");
        av->setFixedSize(34, 34);
        av->setAlignment(Qt::AlignCenter);
        auto *names = new QVBoxLayout;
        names->setSpacing(1);
        auto *n = new QLabel(t.step);
        n->setWordWrap(true);
        QFont nf = n->font();
        nf.setWeight(QFont::DemiBold);
        n->setFont(nf);
        names->addWidget(n);
        names->addWidget(ProductionUi::mk(t.orderRef() + "  ·  " + t.priority, "muted"));
        top->addWidget(av, 0, Qt::AlignTop);
        top->addLayout(names, 1);
        auto *pr = new QHBoxLayout;
        pr->addWidget(ProductionUi::mk("Avancement", "muted"));
        pr->addStretch();
        pr->addWidget(ProductionUi::mk(QString::number(t.progress) + " %", "muted"));
        v->addLayout(top);
        v->addLayout(pr);
        v->addWidget(ProductionUi::bar(t.progress));
        miniGrid->addWidget(f, i / 2, i % 2);
    }
    if (plan.isEmpty())
        miniGrid->addWidget(ProductionUi::mk("Aucune tâche en cours.", "muted"), 0, 0);

    QVector<Task> due;
    for (const Task &t : tasks)
        if (!t.done())
            due.append(t);
    std::sort(due.begin(), due.end(),
              [](const Task &a, const Task &b) { return a.end != b.end ? a.end < b.end : a.id < b.id; });
    const int rows = std::min<int>(5, due.size());
    dueTable->setRowCount(rows);
    for (int r = 0; r < rows; ++r) {
        const Task &t = due[r];
        dueTable->setItem(r, 0, ProductionUi::cell(t.ref(), Kit::muted));
        dueTable->setItem(r, 1, ProductionUi::cell(t.step));
        dueTable->setItem(r, 2,
                          ProductionUi::cell(t.employeeLabel().isEmpty() ? QStringLiteral("—") : t.employeeLabel()));
        dueTable->setItem(r, 3, ProductionUi::cell(ProductionUi::fmt(t.end), t.late() ? Kit::crit : Kit::text));
        dueTable->setItem(r, 4, ProductionUi::cell(QString::number(t.progress) + " %"));
    }
    dueTable->setFixedHeight(46 + std::max(2, rows) * 46 + 4);

    const QVector<StepDelay> delays = Analytics::delays(tasks);
    if (delays.isEmpty()) {
        bnName->setText("Aucune");
        bnText->setText("Toutes les étapes avancent comme prévu.");
    } else {
        const StepDelay &d = delays.first();
        bnName->setText(d.step);
        bnText->setText(QString("Retard moyen de %1 points sur %2 tâche%3, dont %4 en retard de livraison.")
                            .arg(qRound(d.gap))
                            .arg(d.tasks)
                            .arg(d.tasks > 1 ? "s" : "")
                            .arg(d.late));
    }
}
