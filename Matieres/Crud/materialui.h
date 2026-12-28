#pragma once
#include "material.h"
#include <QList>
#include <QString>

class QFrame;
class QLabel;
class QLayout;
class QTableWidget;
class QTableWidgetItem;
class QWidget;

class StockUi {
public:
    static QTableWidgetItem *cell(const QString &text, int id = 0);
    static QTableWidgetItem *number(double value, int id = 0);
    static void configure(QTableWidget *table, const QList<int> &widths);
    static QString state(const Material &m);
    static QFrame *card(QLayout *content);
    static QLabel *text(const QString &value, const char *role);
};
