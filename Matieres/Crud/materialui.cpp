#include "materialui.h"
#include <QFrame>
#include <QHeaderView>
#include <QLabel>
#include <QLayout>
#include <QTableWidget>

QTableWidgetItem *StockUi::cell(const QString &text, int id)
{
    auto *item = new QTableWidgetItem(text);
    item->setData(Qt::UserRole, id);
    return item;
}

QTableWidgetItem *StockUi::number(double value, int id)
{
    auto *item = new QTableWidgetItem;
    item->setData(Qt::DisplayRole, value);
    item->setData(Qt::UserRole, id);
    return item;
}

void StockUi::configure(QTableWidget *table, const QList<int> &widths)
{
    table->horizontalHeader()->setDefaultAlignment(Qt::AlignLeft | Qt::AlignVCenter);
    table->verticalHeader()->setDefaultSectionSize(52);
    table->verticalHeader()->hide();
    table->setWordWrap(false);
    table->setSortingEnabled(false);
    for (int i = 0; i < widths.size(); ++i)
        table->setColumnWidth(i, widths[i]);
    table->horizontalHeader()->setStretchLastSection(true);
    table->setHorizontalScrollMode(QAbstractItemView::ScrollPerPixel);
}

QString StockUi::state(const Material &m)
{
    if (m.quantity() == 0)
        return QStringLiteral("Rupture");
    return m.low() ? QStringLiteral("À commander") : QStringLiteral("Disponible");
}

QFrame *StockUi::card(QLayout *content)
{
    auto *frame = new QFrame;
    frame->setProperty("card", true);
    content->setContentsMargins(20, 18, 20, 18);
    frame->setLayout(content);
    return frame;
}

QLabel *StockUi::text(const QString &value, const char *role)
{
    auto *label = new QLabel(value);
    label->setProperty(role, true);
    label->setWordWrap(true);
    return label;
}
