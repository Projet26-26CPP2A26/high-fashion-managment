#pragma once
#include "productionkit.h"
#include <QDate>

class QFrame;
class QHBoxLayout;
class QLabel;
class QLayout;
class QProgressBar;
class QTableWidget;
class QTableWidgetItem;

class ProductionUi {
public:
    static QLabel *mk(const QString &text, const char *prop = nullptr);
    static QFrame *newCard(QLayout *layout, int margin = 20);
    static QString fmt(const QDate &d);
    static QColor prioColor(const QString &p);
    static QString initialsOf(const QString &name);
    static QProgressBar *bar(int value);
    static void clearLayout(QLayout *l);
    static QWidget *iconBox(Kit::Icon icon);
    static QHBoxLayout *cardHeader(const QString &title, const QString &chip = {});
    static void setupTable(QTableWidget *t, int rowHeight = 46);
    static QTableWidgetItem *cell(const QString &text, const QColor &color = Kit::text);
    static QString document(const QString &title, const QString &body);
    static QString headerRow(const QStringList &v);
    static QString htmlRow(const QStringList &v);
    static void savePdf(QWidget *parent, const QString &name, const QString &html, bool landscape);
};
