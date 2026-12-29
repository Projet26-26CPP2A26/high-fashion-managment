#include "statspage.h"
#include "analytics.h"
#include "productionui.h"
#include <QtWidgets>

StatsPage::StatsPage(QWidget *parent) : QWidget(parent)
{
    stepChart = new BarChart;
    auto *sl = new QVBoxLayout;
    sl->setSpacing(14);
    sl->addLayout(ProductionUi::cardHeader("Tâches par étape"));
    sl->addWidget(stepChart);
    sl->addStretch();

    prioLayout = new QVBoxLayout;
    prioLayout->setSpacing(10);
    stateLayout = new QVBoxLayout;
    stateLayout->setSpacing(10);
    auto *rl = new QVBoxLayout;
    rl->setSpacing(14);
    rl->addLayout(ProductionUi::cardHeader("Répartition par priorité"));
    rl->addLayout(prioLayout);
    rl->addSpacing(10);
    rl->addLayout(ProductionUi::cardHeader("Répartition par état"));
    rl->addLayout(stateLayout);
    rl->addStretch();

    auto *bPdf = new QPushButton("Exporter PDF");
    bPdf->setCursor(Qt::PointingHandCursor);
    connect(bPdf, &QPushButton::clicked, this, [this] { exportPdf(); });
    auto *tool = new QHBoxLayout;
    tool->addStretch();
    tool->addWidget(bPdf);

    auto *cols = new QHBoxLayout;
    cols->setSpacing(18);
    cols->addWidget(ProductionUi::newCard(sl, 22), 6, Qt::AlignTop);
    cols->addWidget(ProductionUi::newCard(rl, 22), 4, Qt::AlignTop);
    auto *root = new QVBoxLayout(this);
    root->setContentsMargins(26, 22, 26, 18);
    root->setSpacing(16);
    root->addLayout(tool);
    root->addLayout(cols);
    root->addStretch();
}

void StatsPage::setTasks(const QVector<Task> &t)
{
    tasks = t;
    QMap<QString, int> steps;
    for (const Task &x : t)
        ++steps[x.step];
    QVector<QPair<QString, double>> rows;
    for (auto it = steps.cbegin(); it != steps.cend(); ++it)
        rows.append({it.key(), double(it.value())});
    std::sort(rows.begin(), rows.end(), [](const auto &a, const auto &b) { return a.second > b.second; });
    stepChart->setData(rows);

    auto fill = [&t](QVBoxLayout *l, const QVector<QPair<QString, int>> &items) {
        ProductionUi::clearLayout(l);
        for (const auto &it : items) {
            auto *g = new QGridLayout;
            g->setHorizontalSpacing(12);
            g->addWidget(new QLabel(it.first), 0, 0);
            g->addWidget(ProductionUi::mk(QString::number(it.second), "muted"), 0, 1, Qt::AlignRight);
            g->addWidget(ProductionUi::bar(t.isEmpty() ? 0 : it.second * 100 / t.size()), 1, 0, 1, 2);
            g->setColumnStretch(0, 1);
            l->addLayout(g);
        }
    };
    int hi = 0, mid = 0, lo = 0, done = 0, late = 0, running = 0;
    for (const Task &x : t) {
        (x.priority == "Haute" ? hi : x.priority == "Moyenne" ? mid : lo)++;
        if (x.done())
            ++done;
        else if (x.late())
            ++late;
        else
            ++running;
    }
    fill(prioLayout, {{"Haute", hi}, {"Moyenne", mid}, {"Basse", lo}});
    fill(stateLayout, {{"Terminées", done}, {"En cours", running}, {"En retard", late}});
}

void StatsPage::exportPdf()
{
    QMap<QString, int> steps, prios;
    int done = 0, late = 0, running = 0;
    for (const Task &t : tasks) {
        ++steps[t.step];
        ++prios[t.priority];
        if (t.done())
            ++done;
        else if (t.late())
            ++late;
        else
            ++running;
    }
    auto table = [](const QString &title, const QMap<QString, int> &m) {
        QString s = "<h3>" + title + "</h3><table width='60%' cellspacing='0' cellpadding='6'>" +
                    ProductionUi::headerRow({title, "Tâches"});
        for (auto it = m.cbegin(); it != m.cend(); ++it)
            s += ProductionUi::htmlRow({it.key(), QString::number(it.value())});
        return s + "</table>";
    };
    QString body = QString("<p>%1 tâche(s) · %2 terminée(s) · %3 en cours · %4 en retard</p>")
                       .arg(tasks.size())
                       .arg(done)
                       .arg(running)
                       .arg(late);
    body += table("Étape", steps) + table("Priorité", prios);
    const QVector<StepDelay> delays = Analytics::delays(tasks);
    if (!delays.isEmpty())
        body +=
            QString(
                "<h3>Étape qui ralentit l'atelier</h3><p><b>%1</b> — retard moyen de %2 points sur %3 tâche(s).</p>")
                .arg(delays.first().step.toHtmlEscaped())
                .arg(qRound(delays.first().gap))
                .arg(delays.first().tasks);
    ProductionUi::savePdf(this, "production_statistiques.pdf",
                          ProductionUi::document("Production — Statistiques", body), false);
}
