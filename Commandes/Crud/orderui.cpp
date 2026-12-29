#include "orderui.h"
#include "dialogskin.h"
#include "pdfexport.h"
#include <QDesktopServices>
#include <QDir>
#include <QFileDialog>
#include <QFrame>
#include <QGridLayout>
#include <QHBoxLayout>
#include <QHeaderView>
#include <QLabel>
#include <QLocale>
#include <QPainter>
#include <QTableWidget>
#include <QUrl>
#include <cmath>

const QColor OrderUi::Gold("#e2cf9f");
const QColor OrderUi::Vert("#7fc08a");
const QColor OrderUi::Orange("#e0b062");
const QColor OrderUi::Rouge("#d98b8b");
const QColor OrderUi::Bleu("#86a9c7");
const QColor OrderUi::Muted("#8f8c86");
const QColor OrderUi::CardBg("#232326");

QString OrderUi::fmtMoney(double v, int dec)
{
    return QLocale(QLocale::French).toString(v, 'f', dec) + QStringLiteral(" DT");
}

QString OrderUi::fmtMoneyAuto(double v)
{
    return fmtMoney(v, std::abs(v - std::round(v)) < 0.005 ? 0 : 2);
}

QString OrderUi::cmdCode(int id)
{
    return QStringLiteral("CMD-%1").arg(id, 4, 10, QChar('0'));
}

void OrderUi::setupTable(QTableWidget *t, const QStringList &headers)
{
    t->setColumnCount(headers.size());
    t->setHorizontalHeaderLabels(headers);
    t->verticalHeader()->setVisible(false);
    t->verticalHeader()->setDefaultSectionSize(42);
    t->setFrameShape(QFrame::NoFrame);
    t->setEditTriggers(QAbstractItemView::NoEditTriggers);
    t->setSelectionBehavior(QAbstractItemView::SelectRows);
    t->setSelectionMode(QAbstractItemView::SingleSelection);
    t->setShowGrid(false);
    t->setWordWrap(false);
    t->setFocusPolicy(Qt::NoFocus);
    t->horizontalHeader()->setSectionResizeMode(QHeaderView::Stretch);
    t->horizontalHeader()->setHighlightSections(false);
    t->horizontalHeader()->setDefaultAlignment(Qt::AlignLeft | Qt::AlignVCenter);
}

QTableWidgetItem *OrderUi::setCell(QTableWidget *t, int row, int col, const QString &text, int id)
{
    auto *it = new QTableWidgetItem(text);
    if (id >= 0) it->setData(Qt::UserRole, id);
    t->setItem(row, col, it);
    return it;
}

QTableWidgetItem *OrderUi::setKeyCell(QTableWidget *t, int row, int col, const QString &text, double key, int id)
{
    auto *it = new NumericItem(text);
    it->setData(Qt::UserRole + 1, key);
    if (id >= 0) it->setData(Qt::UserRole, id);
    t->setItem(row, col, it);
    return it;
}

int OrderUi::selectedId(QTableWidget *t)
{
    const int r = t->currentRow();
    if (r < 0 || !t->item(r, 0)) return -1;
    return t->item(r, 0)->data(Qt::UserRole).toInt();
}

QFrame *OrderUi::makeCard(const QString &title, QLayout **bodyOut, QWidget *rightWidget)
{
    auto *f = new QFrame;
    f->setProperty("card", true);
    auto *v = new QVBoxLayout(f);
    v->setContentsMargins(18, 16, 18, 16);
    v->setSpacing(10);

    auto *head = new QHBoxLayout;
    auto *t = new QLabel(title);
    t->setProperty("section", true);
    head->addWidget(t);
    head->addStretch(1);
    if (rightWidget) head->addWidget(rightWidget);
    v->addLayout(head);

    auto *body = new QVBoxLayout;
    body->setSpacing(8);
    v->addLayout(body, 1);
    if (bodyOut) *bodyOut = body;
    return f;
}

QLabel *OrderUi::makePill(const QString &text)
{
    auto *pill = new QLabel(text);
    pill->setProperty("pill", true);
    return pill;
}

QFrame *OrderUi::makeStatCard(const QString &title, Icons::Kind icon, QLabel **value, QLabel **sub)
{
    auto *f = new QFrame;
    f->setProperty("card", true);
    auto *g = new QGridLayout(f);
    g->setContentsMargins(16, 14, 16, 14);
    g->setVerticalSpacing(4);

    auto *t = new QLabel(title);
    t->setProperty("muted", true);
    auto *ic = new QLabel;
    ic->setProperty("iconbox", true);
    ic->setFixedSize(30, 30);
    ic->setAlignment(Qt::AlignCenter);
    ic->setPixmap(Icons::pixmap(icon, Gold, 18));

    *value = new QLabel(QStringLiteral("0"));
    (*value)->setProperty("kpi", true);
    *sub = new QLabel;
    (*sub)->setProperty("muted", true);

    auto *row = new QHBoxLayout;
    row->setSpacing(8);
    row->addWidget(*value, 0, Qt::AlignBottom);
    row->addWidget(*sub, 0, Qt::AlignBottom);
    row->addStretch(1);

    g->addWidget(t, 0, 0);
    g->addWidget(ic, 0, 1, Qt::AlignRight);
    g->addLayout(row, 1, 0, 1, 2);
    return f;
}

QLabel *OrderUi::fieldLabel(const QString &text)
{
    auto *l = new QLabel(text);
    l->setProperty("muted", true);
    return l;
}

void OrderUi::tintRow(QTableWidget *t, int row, const QColor &c)
{
    for (int col = 0; col < t->columnCount(); ++col)
        if (t->item(row, col)) t->item(row, col)->setBackground(QBrush(tint(c)));
}

QColor OrderUi::tint(const QColor &c)
{
    const double a = 0.14;
    return QColor(int(CardBg.red() * (1 - a) + c.red() * a),
                  int(CardBg.green() * (1 - a) + c.green() * a),
                  int(CardBg.blue() * (1 - a) + c.blue() * a));
}

void OrderUi::exportPdf(QWidget *parent, const QString &html, const QString &defaultName, bool landscape)
{
    QString path = QFileDialog::getSaveFileName(parent, QStringLiteral("Enregistrer le PDF"),
                                                QDir::homePath() + "/" + defaultName,
                                                QStringLiteral("Documents PDF (*.pdf)"));
    if (path.isEmpty()) return;
    if (!path.endsWith(QLatin1String(".pdf"), Qt::CaseInsensitive)) path += QLatin1String(".pdf");

    QString error;
    if (!Reports::writePdf(path, html, &error, landscape)) {
        DialogSkin::warn(parent, QStringLiteral("AUREA"), error);
        return;
    }
    if (DialogSkin::ask(parent, QStringLiteral("Export PDF"),
                    QStringLiteral("PDF enregistré :\n%1\n\nL'ouvrir maintenant ?").arg(path),
                    QStringLiteral("Ouvrir"), QStringLiteral("Plus tard")))
        QDesktopServices::openUrl(QUrl::fromLocalFile(path));
}

QString OrderUi::pdfHead()
{
    return QStringLiteral(
        "<html><body style=\"font-family:Inter,'Segoe UI',Arial,sans-serif; color:#222; font-size:9pt;\">"
        "<table width=\"100%\"><tr>"
        "<td><img src=\":/assets/logo_aurea.png\" width=\"90\"></td>"
        "<td align=\"right\"><span style=\"font-size:9pt; color:#777;\">AUREA — Atelier haute couture</span></td>"
        "</tr></table>");
}

QString OrderUi::pdfHeaderRow()
{
    return QStringLiteral("<tr bgcolor=\"#e5d5a1\">");
}
