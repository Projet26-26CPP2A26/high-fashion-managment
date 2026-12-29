#include "materialspage.h"
#include "OrderAnimation.h"
#include "dialogskin.h"
#include "stockreports.h"
#include "sound.h"
#include "ui_materialspage.h"
#include "materialui.h"
#include <QDateTime>
#include <QDesktopServices>
#include <QMap>
#include <QTimer>
#include <QUrl>
#include <algorithm>
#include <cmath>

bool Material::low() const
{
    return m_quantity < m_minimum;
}

double Material::toOrder() const
{
    return low() ? std::round((2 * m_minimum - m_quantity) * 100.0) / 100.0 : 0;
}

void MaterialsPage::connectOrders()
{
    connect(ui->purchaseOrderButton, &QPushButton::clicked, this, &MaterialsPage::purchaseOrder);
    connect(ui->orderAllButton, &QPushButton::clicked, this, &MaterialsPage::orderAll);
    connect(ui->receiveButton, &QPushButton::clicked, this, [this] { changeStock(selectedId(ui->alertsTable), true); });
    connect(ui->alertsTable, &QTableWidget::itemSelectionChanged, this, &MaterialsPage::alertSelected);
    connect(ui->reorderQuantity, &QDoubleSpinBox::valueChanged, this, &MaterialsPage::showOrderStep);
}

void MaterialsPage::refreshAlerts()
{
    QVector<Material> lowList, newLow;
    QSet<int> ids;
    for (const auto &m : materials)
        if (m.low()) {
            lowList.append(m);
            ids.insert(m.id());
            if (!lowIds.contains(m.id()))
                newLow.append(m);
        }
    lowIds = ids;
    emit sectionCounted(2, int(lowList.size()));
    std::stable_sort(lowList.begin(), lowList.end(), [](const Material &a, const Material &b) {
        return a.quantity() / a.minimum() < b.quantity() / b.minimum();
    });
    const int keptAlert = selectedId(ui->alertsTable);
    ui->alertsTable->setRowCount(0);
    for (const auto &m : lowList) {
        const int row = ui->alertsTable->rowCount();
        ui->alertsTable->insertRow(row);
        const QStringList vals = {m.name(),
                                  m.supplier(),
                                  StockReports::quantity(m.quantity()),
                                  StockReports::quantity(m.minimum()),
                                  m.unit(),
                                  StockReports::quantity(m.minimum() - m.quantity()),
                                  m.lot(),
                                  ordered.contains(m.id()) ? QString("Commandé") : StockUi::state(m)};
        for (int c = 0; c < vals.size(); ++c)
            ui->alertsTable->setItem(row, c, StockUi::cell(vals[c], m.id()));
        ui->alertsTable->item(row, 0)->setForeground(QColor(m.quantity() == 0 ? "#e8a9b0" : "#e2cf9f"));
    }
    const bool haveAlerts = ui->alertsTable->rowCount() > 0;
    ui->purchaseOrderButton->setEnabled(haveAlerts);
    ui->orderAllButton->setEnabled(haveAlerts);
    ui->receiveButton->setEnabled(haveAlerts);
    ui->reorderQuantity->setEnabled(haveAlerts);
    if (haveAlerts) {
        int row = 0;
        for (int i = 0; i < ui->alertsTable->rowCount(); ++i)
            if (ui->alertsTable->item(i, 0)->data(Qt::UserRole).toInt() == keptAlert)
                row = i;
        ui->alertsTable->selectRow(row);
    }
    showOrderStep();
    if (!newLow.isEmpty())
        QTimer::singleShot(600, this, [this, newLow] { showAlert(newLow); });
}

void MaterialsPage::showAlert(const QVector<Material> &list)
{
    if (!isVisible())
        return;
    Sound::play("alerte");
    QStringList lines;
    for (const auto &m : list.mid(0, 8))
        lines.append(QString("• %1 : %2 / %3 %4 (%5)")
                         .arg(m.name(), StockReports::quantity(m.quantity()), StockReports::quantity(m.minimum()),
                              m.unit(), StockUi::state(m)));
    if (list.size() > 8)
        lines.append(QString("… et %1 autre(s)").arg(list.size() - 8));
    if (DialogSkin::ask(this, QString("Alerte de stock"),
                        QString("%1 matière(s) sous le seuil minimal :\n\n").arg(list.size()) + lines.join('\n'),
                        QString("Commander"), QString("Plus tard")))
        showPage(2);
}

void MaterialsPage::alertSelected()
{
    const Material m = repo.findMaterial(selectedId(ui->alertsTable));
    const bool enabled = m.id() != 0;
    ui->purchaseOrderButton->setEnabled(enabled);
    ui->receiveButton->setEnabled(enabled);
    ui->reorderQuantity->setEnabled(enabled);
    ui->reorderQuantity->setDecimals((m.unit() == QString("pièce") || m.unit() == QString("bobine")) ? 0 : 2);
    ui->reorderQuantity->setSuffix(enabled ? " " + m.unit() : QString());
    ui->reorderQuantity->setValue(ordered.value(m.id(), m.toOrder()));
    showOrderStep();
}

void MaterialsPage::showOrderStep()
{
    const Material m = repo.findMaterial(selectedId(ui->alertsTable));
    if (!m.id()) {
        orderGuide->setStep(ui->alertsTable->rowCount() ? 1 : 0);
        ui->alertHeadline->setText(ui->alertsTable->rowCount()
                                       ? QString("Choisissez une matière dans le tableau")
                                       : QString("Rien à commander : votre stock est au-dessus des seuils"));
        return;
    }
    const double amount = ui->reorderQuantity->value();
    if (ordered.contains(m.id())) {
        orderGuide->setStep(3);
        ui->alertHeadline->setText(
            QString("%1 : %2 %3 commandés chez %4. À l’arrivée, cliquez sur « Marchandise reçue ».")
                .arg(m.name(), StockReports::quantity(ordered.value(m.id())), m.unit(), m.supplier()));
    } else {
        orderGuide->setStep(2);
        ui->alertHeadline->setText(
            QString("%1 : %2. Commandez %3 %4 chez %5 (environ %6).")
                .arg(m.name(),
                     m.quantity() == 0 ? QString("rupture")
                                       : QString("reste %1 %2").arg(StockReports::quantity(m.quantity()), m.unit()),
                     StockReports::quantity(amount), m.unit(), m.supplier(), StockReports::money(amount * m.price())));
    }
}

void MaterialsPage::purchaseOrder()
{
    const Material m = repo.findMaterial(selectedId(ui->alertsTable));
    if (!m.id()) {
        failure(QString("Choisissez d’abord une matière dans le tableau."));
        return;
    }
    const double amount = ui->reorderQuantity->value();
    if (amount <= 0) {
        failure(QString("La quantité à commander doit être positive."));
        return;
    }
    const QString path = pdfPath(QString("AUREA-commande-") + m.lot() + QString(".pdf"));
    if (path.isEmpty())
        return;
    QString error;
    if (!StockReports::writePdf(path, StockReports::purchaseHtml(m, amount), &error)) {
        failure(error);
        return;
    }
    ordered.insert(m.id(), amount);
    refresh();
    orderReady(
        path,
        QString("%1 %2 de « %3 » chez %4.").arg(StockReports::quantity(amount), m.unit(), m.name(), m.supplier()));
}

QString StockReports::purchaseHtml(const Material &m, double amount)
{
    QString body =
        QString("<p><b>Fournisseur :</b> %1<br><b>Référence du document :</b> "
                "BC-%2-%3</p><table><thead><tr><th>Matière</th><th>Couleur</th><th>Lot de référence</th><th>Quantité "
                "demandée</th><th>Prix estimé / unité</th><th>Montant estimé</th></tr></thead><tbody>")
            .arg(m.supplier().toHtmlEscaped(), QDateTime::currentDateTime().toString(QString("yyyyMMdd-HHmmss")),
                 QString::number(m.id()));
    body += cells(
        {m.name(), m.color(), m.lot(), quantity(amount) + " " + m.unit(), money(m.price()), money(amount * m.price())});
    body +=
        QString(
            "</tbody></table><p class='total'>Total estimatif : %1</p><p>Prix à confirmer par le fournisseur. Taxes et "
            "frais de transport non inclus.</p><p>Adresse de livraison : ______________________________</p><p>Date "
            "souhaitée : ______________________________</p><p>Visa du responsable : ______________________________</p>")
            .arg(money(amount * m.price()).toHtmlEscaped());
    return shell(QString("Bon de commande fournisseur"),
                 QString("Document préparé pour validation par le responsable de stock."), body);
}

void MaterialsPage::orderReady(const QString &path, const QString &text)
{
    if (DialogSkin::ask(this, QString("Bon de commande prêt"),
                        text + QString("\n\n1. Envoyez ce PDF au fournisseur.\n2. À l’arrivée de la "
                                       "marchandise, cliquez sur « Marchandise reçue » : le stock remontera."),
                        QString("Ouvrir le PDF")))
        QDesktopServices::openUrl(QUrl::fromLocalFile(path));
}

void MaterialsPage::orderAll()
{
    const QString path = pdfPath(QString("AUREA-commandes.pdf"));
    if (path.isEmpty())
        return;
    QString error;
    if (!StockReports::writePdf(path, StockReports::allOrdersHtml(materials), &error, true)) {
        failure(error);
        return;
    }
    int count = 0;
    for (const auto &m : materials)
        if (m.low()) {
            ordered.insert(m.id(), m.toOrder());
            ++count;
        }
    refresh();
    orderReady(path, QString("%1 matière(s), une page par fournisseur.").arg(count));
}

QString StockReports::allOrdersHtml(const QVector<Material> &materials)
{
    QMap<QString, QVector<Material>> suppliers;
    for (const auto &m : materials)
        if (m.low())
            suppliers[m.supplier()].append(m);
    QString body;
    bool first = true;
    for (auto it = suppliers.cbegin(); it != suppliers.cend(); ++it) {
        double total = 0;
        body +=
            QString(
                "<h2%1>Fournisseur : %2</h2><table><thead><tr><th>Matière</th><th>Couleur</th><th>Lot</th><th>Stock / "
                "seuil</th><th>À commander</th><th>Prix / unité</th><th>Montant</th></tr></thead><tbody>")
                .arg(first ? QString() : QString(" style='page-break-before:always'"), it.key().toHtmlEscaped());
        for (const auto &m : it.value()) {
            body += cells({m.name(), m.color(), m.lot(), quantity(m.quantity()) + " / " + quantity(m.minimum()),
                           quantity(m.toOrder()) + " " + m.unit(), money(m.price()), money(m.toOrder() * m.price())});
            total += m.toOrder() * m.price();
        }
        body += QString("</tbody></table><p class='total'>Total estimatif : %1</p><p>Prix à confirmer par le "
                        "fournisseur.</p><p>Visa du responsable : ______________________________</p>")
                    .arg(money(total).toHtmlEscaped());
        first = false;
    }
    return shell(QString("Bons de commande fournisseurs"),
                 QString("Matières sous le seuil minimal, regroupées par fournisseur."), body);
}
