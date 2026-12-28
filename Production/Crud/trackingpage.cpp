#include "trackingpage.h"
#include "analytics.h"
#include "productionui.h"
#include <QtWidgets>

TrackingPage::TrackingPage(QWidget *parent) : QWidget(parent)
{
    ordersLayout = new QVBoxLayout;
    ordersLayout->setSpacing(10);
    auto *ol = new QVBoxLayout;
    ol->setSpacing(14);
    ol->addLayout(ProductionUi::cardHeader("Avancement par commande", "Moyenne des tâches"));
    ol->addLayout(ordersLayout);
    ol->addStretch();

    stepName = ProductionUi::mk("—", "bigserif");
    stepText = ProductionUi::mk("", "muted");
    stepText->setWordWrap(true);
    delayChart = new BarChart;
    auto *method = ProductionUi::mk("Retard = avancement attendu d'après les dates − avancement réel.", "muted");
    method->setWordWrap(true);
    auto *sl = new QVBoxLayout;
    sl->setSpacing(10);
    sl->addLayout(ProductionUi::cardHeader("Étape qui ralentit l'atelier"));
    sl->addWidget(stepName);
    sl->addWidget(stepText);
    sl->addSpacing(8);
    sl->addWidget(ProductionUi::mk("Retard moyen par étape", "muted"));
    sl->addWidget(delayChart);
    sl->addStretch();
    sl->addWidget(method);

    auto *scrollContent = new QWidget;
    auto *root = new QHBoxLayout(scrollContent);
    root->setContentsMargins(26, 22, 20, 18);
    root->setSpacing(18);
    auto *left = ProductionUi::newCard(ol, 22), *right = ProductionUi::newCard(sl, 22);
    root->addWidget(left, 5, Qt::AlignTop);
    root->addWidget(right, 5, Qt::AlignTop);
    auto *scroll = new QScrollArea;
    scroll->setWidgetResizable(true);
    scroll->setFrameShape(QFrame::NoFrame);
    scroll->setWidget(scrollContent);
    auto *outer = new QVBoxLayout(this);
    outer->setContentsMargins(0, 0, 0, 0);
    outer->addWidget(scroll);
}

void TrackingPage::setTasks(const QVector<Task> &tasks)
{
    ProductionUi::clearLayout(ordersLayout);
    const QVector<OrderSummary> orders = Analytics::orders(tasks);
    for (const OrderSummary &o : orders) {
        auto *f = new QFrame;
        f->setProperty("row", true);
        auto *g = new QGridLayout(f);
        g->setContentsMargins(16, 12, 16, 12);
        g->setHorizontalSpacing(14);
        g->setVerticalSpacing(8);
        auto *title = new QLabel(QStringLiteral("CMD-%1").arg(o.order, 4, 10, QChar('0')));
        QFont tf = title->font();
        tf.setWeight(QFont::DemiBold);
        title->setFont(tf);
        auto *info = ProductionUi::mk(QString("%1 tâche%2").arg(o.tasks).arg(o.tasks > 1 ? "s" : "") +
                                          (o.late ? QString("  ·  %1 en retard").arg(o.late) : QString()),
                                      "muted");
        if (o.late)
            info->setProperty("crit", true);
        auto *pct = new QLabel(QString::number(o.progress) + " %");
        g->addWidget(title, 0, 0);
        g->addWidget(info, 0, 1);
        g->addWidget(pct, 0, 2, Qt::AlignRight);
        g->setColumnStretch(1, 1);
        g->addWidget(ProductionUi::bar(o.progress), 1, 0, 1, 3);
        ordersLayout->addWidget(f);
    }
    if (orders.isEmpty())
        ordersLayout->addWidget(ProductionUi::mk("Aucune commande en production.", "muted"));

    const QVector<StepDelay> delays = Analytics::delays(tasks);
    QVector<QPair<QString, double>> rows;
    for (int i = 0; i < std::min<int>(6, delays.size()); ++i)
        rows.append({delays[i].step, delays[i].gap});
    delayChart->setData(rows, " pts");
    if (delays.isEmpty()) {
        stepName->setText("Aucune");
        stepText->setText("Toutes les étapes avancent comme prévu : aucun retard détecté.");
    } else {
        const StepDelay &d = delays.first();
        stepName->setText(d.step);
        stepText->setText(QString("Cette étape accuse en moyenne %1 points de retard sur %2 tâche%3, dont %4 dépassent "
                                  "leur date de livraison.")
                              .arg(qRound(d.gap))
                              .arg(d.tasks)
                              .arg(d.tasks > 1 ? "s" : "")
                              .arg(d.late));
    }
}
