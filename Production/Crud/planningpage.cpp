#include "planningpage.h"
#include "analytics.h"
#include "productionui.h"
#include <QtWidgets>

PlanningPage::PlanningPage(QWidget *parent) : QWidget(parent)
{
    table = new QTableWidget(0, 6);
    ProductionUi::setupTable(table, 52);
    table->setHorizontalHeaderLabels({"#", "Étape", "Commande", "Priorité", "Fin prévue", "Avancement"});
    table->horizontalHeader()->setSectionResizeMode(QHeaderView::Stretch);
    for (int c : {0, 2, 3, 4, 5})
        table->horizontalHeader()->setSectionResizeMode(c, QHeaderView::Fixed);
    table->setColumnWidth(0, 40);
    table->setColumnWidth(2, 96);
    table->setColumnWidth(3, 84);
    table->setColumnWidth(4, 98);
    table->setColumnWidth(5, 100);
    auto *tl = new QVBoxLayout;
    tl->setSpacing(10);
    tl->addLayout(ProductionUi::cardHeader("Ordre de travail", "Priorité puis date de livraison"));
    auto *info = ProductionUi::mk("Le planning se calcule seul : les tâches non terminées sont classées par priorité, "
                                  "puis par date de fin prévue.",
                                  "muted");
    info->setWordWrap(true);
    tl->addWidget(info);
    tl->addWidget(table, 1);

    calendar = new QCalendarWidget;
    calendar->setGridVisible(false);
    calendar->setFirstDayOfWeek(Qt::Monday);
    calendar->setVerticalHeaderFormat(QCalendarWidget::NoVerticalHeader);
    QTextCharFormat plain;
    plain.setForeground(Kit::text);
    calendar->setWeekdayTextFormat(Qt::Saturday, plain);
    calendar->setWeekdayTextFormat(Qt::Sunday, plain);
    QTextCharFormat head;
    head.setForeground(Kit::muted);
    calendar->setHeaderTextFormat(head);
    if (auto *prev = calendar->findChild<QToolButton *>("qt_calendar_prevmonth")) {
        QPixmap pm = Kit::pixmap(Kit::Icon::Chevron, 16, Kit::gold);
        prev->setIcon(QIcon(pm.transformed(QTransform().scale(-1, 1))));
    }
    if (auto *next = calendar->findChild<QToolButton *>("qt_calendar_nextmonth"))
        next->setIcon(QIcon(Kit::pixmap(Kit::Icon::Chevron, 16, Kit::gold)));
    dayTitle = ProductionUi::mk("", "section");
    dayList = new QListWidget;
    dayList->setFocusPolicy(Qt::NoFocus);
    auto *cl = new QVBoxLayout;
    cl->setSpacing(12);
    cl->addLayout(ProductionUi::cardHeader("Calendrier"));
    cl->addWidget(calendar);
    cl->addWidget(dayTitle);
    cl->addWidget(dayList, 1);

    auto *root = new QHBoxLayout(this);
    root->setContentsMargins(26, 22, 26, 18);
    root->setSpacing(18);
    root->addWidget(ProductionUi::newCard(tl, 22), 6);
    root->addWidget(ProductionUi::newCard(cl, 22), 4);
    connect(calendar, &QCalendarWidget::selectionChanged, this, [this] { showDay(); });
}

void PlanningPage::setTasks(const QVector<Task> &tasks)
{
    plan = Analytics::planning(tasks);
    table->setRowCount(plan.size());
    for (int r = 0; r < plan.size(); ++r) {
        const Task &t = plan[r];
        table->setItem(r, 0, ProductionUi::cell(QString::number(r + 1), Kit::gold));
        table->setItem(r, 1, ProductionUi::cell(t.step));
        table->setItem(r, 2, ProductionUi::cell(t.orderRef()));
        table->setItem(r, 3, ProductionUi::cell(t.priority, ProductionUi::prioColor(t.priority)));
        table->setItem(r, 4, ProductionUi::cell(ProductionUi::fmt(t.end), t.late() ? Kit::crit : Kit::text));
        table->setItem(r, 5, ProductionUi::cell(QString::number(t.progress) + " %"));
    }
    calendar->setDateTextFormat(QDate(), QTextCharFormat());
    QMap<QDate, int> rank;
    for (const Task &t : plan)
        for (QDate d = t.start; d <= t.end; d = d.addDays(1))
            rank[d] = std::min(rank.value(d, 9), t.priorityRank());
    for (auto it = rank.cbegin(); it != rank.cend(); ++it) {
        QTextCharFormat f;
        f.setBackground(it.value() == 0   ? QColor(226, 104, 95, 70)
                        : it.value() == 1 ? QColor(226, 169, 79, 60)
                                          : QColor(127, 192, 139, 45));
        f.setForeground(QColor("#fbf7ee"));
        calendar->setDateTextFormat(it.key(), f);
    }
    showDay();
}

void PlanningPage::showDay()
{
    const QDate d = calendar->selectedDate();
    dayTitle->setText("Tâches du " + QLocale().toString(d, "d MMMM yyyy"));
    dayList->clear();
    for (int i = 0; i < plan.size(); ++i) {
        const Task &t = plan[i];
        if (t.start <= d && d <= t.end) {
            auto *it = new QListWidgetItem(QString("%1   %2 · %3 · %4%5")
                                               .arg(i + 1, 2, 10, QChar('0'))
                                               .arg(t.step, t.orderRef(), t.priority)
                                               .arg(t.end == d ? "   (livraison)" : ""));
            it->setForeground(ProductionUi::prioColor(t.priority));
            dayList->addItem(it);
        }
    }
    if (dayList->count() == 0) {
        auto *it = new QListWidgetItem("Aucune tâche prévue ce jour.");
        it->setForeground(Kit::muted);
        it->setFlags(Qt::NoItemFlags);
        dayList->addItem(it);
    }
}
