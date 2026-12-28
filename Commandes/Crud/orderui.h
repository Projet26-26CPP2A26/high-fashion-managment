#pragma once
#include "icons.h"
#include <QColor>
#include <QString>
#include <QTableWidgetItem>

class QFrame;
class QLabel;
class QLayout;
class QTableWidget;
class QWidget;

class OrderUi {
public:
    static const QColor Gold, Vert, Orange, Rouge, Bleu, Muted, CardBg;

    static QString fmtMoney(double v, int dec = 2);
    static QString fmtMoneyAuto(double v);
    static QString cmdCode(int id);
    static void setupTable(QTableWidget *t, const QStringList &headers);
    static QTableWidgetItem *setCell(QTableWidget *t, int row, int col, const QString &text, int id = -1);
    static QTableWidgetItem *setKeyCell(QTableWidget *t, int row, int col, const QString &text, double key, int id = -1);
    static int selectedId(QTableWidget *t);
    static QFrame *makeCard(const QString &title, QLayout **bodyOut, QWidget *rightWidget = nullptr);
    static QLabel *makePill(const QString &text);
    static QFrame *makeStatCard(const QString &title, Icons::Kind icon, QLabel **value, QLabel **sub);
    static QLabel *fieldLabel(const QString &text);
    static void tintRow(QTableWidget *t, int row, const QColor &c);
    static QColor tint(const QColor &c);
    static void exportPdf(QWidget *parent, const QString &html, const QString &defaultName, bool landscape);
    static QString pdfHead();
    static QString pdfHeaderRow();
};

class NumericItem : public QTableWidgetItem {
public:
    using QTableWidgetItem::QTableWidgetItem;
    bool operator<(const QTableWidgetItem &other) const override
    {
        return data(Qt::UserRole + 1).toDouble() < other.data(Qt::UserRole + 1).toDouble();
    }
};

