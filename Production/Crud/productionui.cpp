#include "horloge.h"
#include "productionui.h"
#include "dialogskin.h"
#include "pdfexport.h"
#include "productionstore.h"
#include <QtWidgets>

QLabel *ProductionUi::mk(const QString &text, const char *prop)
{
    auto *l = new QLabel(text);
    if (prop)
        l->setProperty(prop, true);
    return l;
}

QFrame *ProductionUi::newCard(QLayout *layout, int margin)
{
    auto *f = new QFrame;
    f->setProperty("card", true);
    layout->setContentsMargins(margin, margin, margin, margin);
    f->setLayout(layout);
    return f;
}

QString ProductionUi::fmt(const QDate &d)
{
    return d.toString("dd/MM/yyyy");
}

QColor ProductionUi::prioColor(const QString &p)
{
    return p == "Haute" ? Kit::crit : p == "Moyenne" ? Kit::warn : Kit::ok;
}

QString ProductionUi::initialsOf(const QString &name)
{
    Person p;
    p.name = name;
    return p.initials();
}

QProgressBar *ProductionUi::bar(int value)
{
    auto *b = new QProgressBar;
    b->setRange(0, 100);
    b->setValue(value);
    b->setTextVisible(false);
    b->setProperty("done", value >= 100);
    return b;
}

void ProductionUi::clearLayout(QLayout *l)
{
    while (QLayoutItem *it = l->takeAt(0)) {
        if (QWidget *w = it->widget())
            w->deleteLater();
        if (QLayout *c = it->layout())
            clearLayout(c);
        delete it;
    }
}

QWidget *ProductionUi::iconBox(Kit::Icon icon)
{
    auto *box = new QFrame;
    box->setObjectName("iconBox");
    box->setFixedSize(36, 36);
    auto *l = new QVBoxLayout(box);
    l->setContentsMargins(0, 0, 0, 0);
    auto *i = new QLabel;
    i->setPixmap(Kit::pixmap(icon, 18, Kit::gold));
    i->setAlignment(Qt::AlignCenter);
    l->addWidget(i);
    return box;
}

QHBoxLayout *ProductionUi::cardHeader(const QString &title, const QString &chip)
{
    auto *h = new QHBoxLayout;
    h->addWidget(mk(title, "section"));
    h->addStretch();
    if (!chip.isEmpty()) {
        auto *c = new QLabel(chip);
        c->setObjectName("chip");
        h->addWidget(c);
    }
    return h;
}

void ProductionUi::setupTable(QTableWidget *t, int rowHeight)
{
    t->verticalHeader()->hide();
    t->verticalHeader()->setDefaultSectionSize(rowHeight);
    t->setEditTriggers(QAbstractItemView::NoEditTriggers);
    t->setSelectionMode(QAbstractItemView::NoSelection);
    t->setFocusPolicy(Qt::NoFocus);
    t->setShowGrid(false);
    t->setWordWrap(false);
    t->horizontalHeader()->setHighlightSections(false);
    t->horizontalHeader()->setDefaultAlignment(Qt::AlignLeft | Qt::AlignVCenter);
    t->horizontalHeader()->setStretchLastSection(true);
}

QTableWidgetItem *ProductionUi::cell(const QString &text, const QColor &color)
{
    auto *i = new QTableWidgetItem(text);
    i->setForeground(color);
    return i;
}

QString ProductionUi::document(const QString &title, const QString &body)
{
    return QStringLiteral("<html><body style='font-family:Segoe UI;font-size:9pt;color:#222'><h1>AUREA — %1</h1>"
                          "<p>Atelier de couture · %2</p>%3</body></html>")
        .arg(title.toHtmlEscaped(), Horloge::aujourdhui().toString("dd/MM/yyyy"), body);
}

QString ProductionUi::headerRow(const QStringList &v)
{
    QString out = "<tr bgcolor='#c9a95f'>";
    for (const QString &s : v)
        out += "<th align='left'>" + s.toHtmlEscaped() + "</th>";
    return out + "</tr>";
}

QString ProductionUi::htmlRow(const QStringList &v)
{
    QString out = "<tr>";
    for (const QString &s : v)
        out += "<td>" + s.toHtmlEscaped() + "</td>";
    return out + "</tr>";
}

void ProductionUi::savePdf(QWidget *parent, const QString &name, const QString &html, bool landscape)
{
    const QString path = QFileDialog::getSaveFileName(parent, "Exporter en PDF", name, "PDF (*.pdf)");
    if (path.isEmpty())
        return;
    QString error;
    if (!Reports::writePdf(path, html, &error, landscape))
        DialogSkin::warn(parent, "Export PDF", error);
    else
        DialogSkin::info(parent, "Export PDF", "PDF créé :\n" + path);
}
