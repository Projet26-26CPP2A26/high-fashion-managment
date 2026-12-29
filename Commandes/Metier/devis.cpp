#include "dialogskin.h"
#include "orderdialog.h"
#include "orderspage.h"
#include "orderui.h"
#include <QComboBox>
#include <QDateTime>
#include <QDoubleSpinBox>
#include <QLabel>
#include <QLineEdit>
#include <QTableWidget>
#include <cmath>

void OrdersPage::onDevisClientChanged()
{
    const int id = m_dvClient->currentData().toInt();
    const bool vip = isVip(id);
    m_dvLastVip = vip ? 1 : 0;
    const QString cumul = OrderUi::fmtMoneyAuto(AtelierClient::cumul(id));
    m_dvVipLabel->setText(vip ? QStringLiteral("★ Client VIP · %1 cumulés").arg(cumul)
                              : QStringLiteral("Client standard · %1 cumulés").arg(cumul));
    m_dvRemise->setValue(vip ? AtelierClient::RemiseVip : 0.0);
    updateDevis();
}

void OrdersPage::addDevisLine()
{
    const int id = m_dvMatiere->currentData().toInt();
    if (id <= 0) return;
    for (const AtelierMaterial &m : AtelierMaterial::afficher()) {
        if (m.id() != id) continue;
        for (QuoteLine &l : m_dvLines)
            if (l.matiereId() == id) {
                l.setQte(l.qte() + m_dvQte->value());
                updateDevis();
                return;
            }
        m_dvLines.push_back(QuoteLine(m.id(), m.nom(), m_dvQte->value(), m.prix()));
        break;
    }
    updateDevis();
}

void OrdersPage::removeDevisLine()
{
    const int r = m_dvTable->currentRow();
    if (r < 0 || r >= m_dvLines.size()) return;
    m_dvLines.removeAt(r);
    updateDevis();
}

void OrdersPage::updateDevis()
{
    if (!m_dvTable) return;
    double mat = 0;
    m_dvTable->setRowCount(0);
    for (const QuoteLine &l : m_dvLines) {
        const int r = m_dvTable->rowCount();
        m_dvTable->insertRow(r);
        OrderUi::setCell(m_dvTable, r, 0, l.nom());
        OrderUi::setCell(m_dvTable, r, 1, QString::number(l.qte(), 'f', 1));
        OrderUi::setCell(m_dvTable, r, 2, OrderUi::fmtMoney(l.prix()));
        OrderUi::setCell(m_dvTable, r, 3, OrderUi::fmtMoney(l.qte() * l.prix()));
        mat += l.qte() * l.prix();
    }
    const double mo = m_dvHeures->value() * m_dvTaux->value();
    const double sub = mat + mo;
    const double rem = sub * m_dvRemise->value() / 100.0;

    m_dvMat->setText(OrderUi::fmtMoney(mat));
    m_dvMO->setText(OrderUi::fmtMoney(mo));
    m_dvSub->setText(OrderUi::fmtMoney(sub));
    m_dvRem->setText(QStringLiteral("- ") + OrderUi::fmtMoney(rem));
    m_dvTotal->setText(OrderUi::fmtMoney(sub - rem));

    if (m_dvLivraison)
        m_dvLivraison->setText(QStringLiteral("Livraison estimée : ")
                               + AtelierOrder::dateLivraisonSuggeree(m_dvHeures->value()).toString(QStringLiteral("dd/MM/yyyy")));
}

void OrdersPage::exportDevisPdf()
{
    if (m_dvLines.isEmpty() && m_dvHeures->value() <= 0) {
        DialogSkin::info(this, QStringLiteral("Devis"), QStringLiteral("Ajoutez des matières ou des heures de travail."));
        return;
    }
    double mat = 0;
    for (const QuoteLine &l : m_dvLines) mat += l.qte() * l.prix();
    const double mo = m_dvHeures->value() * m_dvTaux->value();
    const double sub = mat + mo;
    const double rem = sub * m_dvRemise->value() / 100.0;
    const double total = sub - rem;

    const QDateTime now = QDateTime::currentDateTime();
    const QString num = QStringLiteral("DEV-") + now.toString(QStringLiteral("yyyyMMdd-HHmm"));
    const QString client = m_dvClient->currentText().toHtmlEscaped();
    const QString modele = m_dvModele->text().trimmed().isEmpty() ? QStringLiteral("—") : m_dvModele->text().trimmed().toHtmlEscaped();

    const QString cell = QStringLiteral("<td style=\"border-bottom:1px solid #ddd;\">");
    const QString cellR = QStringLiteral("<td align=\"right\" style=\"border-bottom:1px solid #ddd;\">");

    QString html = OrderUi::pdfHead();
    html += QStringLiteral("<table width=\"100%\"><tr><td><h1 style=\"color:#8a6d2b; margin:0;\">DEVIS</h1></td>"
                           "<td align=\"right\">N° <b>%1</b><br>Date : %2<br>Validité : 30 jours</td></tr></table><hr>")
                .arg(num, now.toString(QStringLiteral("dd/MM/yyyy")));
    html += QStringLiteral("<p><b>Client :</b> %1<br><b>Modèle :</b> %2<br><b>Livraison estimée :</b> %3</p>")
                .arg(client, modele,
                     AtelierOrder::dateLivraisonSuggeree(m_dvHeures->value()).toString(QStringLiteral("dd/MM/yyyy")));

    html += QStringLiteral("<table width=\"100%\" cellspacing=\"0\" cellpadding=\"6\">");
    html += OrderUi::pdfHeaderRow();
    html += QStringLiteral("<th align=\"left\">Désignation</th><th align=\"right\">Quantité</th>"
                           "<th align=\"right\">Prix unitaire</th><th align=\"right\">Total</th></tr>");
    for (const QuoteLine &l : m_dvLines)
        html += QStringLiteral("<tr>") + cell + l.nom().toHtmlEscaped() + QStringLiteral("</td>")
                + cellR + QString::number(l.qte(), 'f', 1) + QStringLiteral("</td>")
                + cellR + OrderUi::fmtMoney(l.prix()) + QStringLiteral("</td>")
                + cellR + OrderUi::fmtMoney(l.qte() * l.prix()) + QStringLiteral("</td></tr>");
    html += QStringLiteral("<tr>") + cell + QStringLiteral("Main-d'œuvre</td>")
            + cellR + QString::number(m_dvHeures->value(), 'f', 1) + QStringLiteral(" h</td>")
            + cellR + OrderUi::fmtMoney(m_dvTaux->value()) + QStringLiteral(" / h</td>")
            + cellR + OrderUi::fmtMoney(mo) + QStringLiteral("</td></tr></table>");

    html += QStringLiteral("<br><table align=\"right\" cellspacing=\"0\" cellpadding=\"5\">");
    html += QStringLiteral("<tr><td>Matières</td><td align=\"right\">") + OrderUi::fmtMoney(mat) + QStringLiteral("</td></tr>");
    html += QStringLiteral("<tr><td>Main-d'œuvre</td><td align=\"right\">") + OrderUi::fmtMoney(mo) + QStringLiteral("</td></tr>");
    html += QStringLiteral("<tr><td>Sous-total</td><td align=\"right\">") + OrderUi::fmtMoney(sub) + QStringLiteral("</td></tr>");
    if (m_dvRemise->value() > 0)
        html += QStringLiteral("<tr><td>Remise VIP (%1 %)</td><td align=\"right\">- %2</td></tr>")
                    .arg(m_dvRemise->value(), 0, 'f', 1).arg(OrderUi::fmtMoney(rem));
    html += QStringLiteral("<tr bgcolor=\"#e5d5a1\"><td><b>TOTAL NET</b></td><td align=\"right\"><b style=\"font-size:13pt;\">")
            + OrderUi::fmtMoney(total) + QStringLiteral("</b></td></tr></table>");
    html += QStringLiteral("<p style=\"clear:both;\"></p><br><br><p style=\"color:#777; font-size:8.5pt;\">"
                           "Devis établi automatiquement à partir du prix des matières, des heures de travail et de la remise client.</p>");
    html += QStringLiteral("</body></html>");

    OrderUi::exportPdf(this, html, num + QStringLiteral(".pdf"), false);
}

void OrdersPage::createCommandeFromDevis()
{
    if (m_dvLines.isEmpty() && m_dvHeures->value() <= 0) {
        DialogSkin::info(this, QStringLiteral("Devis"), QStringLiteral("Ajoutez des matières ou des heures de travail."));
        return;
    }
    double mat = 0;
    for (const QuoteLine &l : m_dvLines) mat += l.qte() * l.prix();
    const double sub = mat + m_dvHeures->value() * m_dvTaux->value();
    const double total = sub - sub * m_dvRemise->value() / 100.0;

    AtelierOrder c;
    c.setClientId(m_dvClient->currentData().toInt());
    c.setModele(m_dvModele->text().trimmed());
    c.setMontant(std::round(total * 100) / 100.0);
    c.setAcompte(std::round(total * 30) / 100.0);
    c.setLivraison(AtelierOrder::dateLivraisonSuggeree(m_dvHeures->value()));
    if (!OrderDialog::ouvrir(this, QStringLiteral("Nouvelle commande depuis le devis"), c, m_clients)) return;

    if (!stockSuffisant() || !insertCommande(c)) return;
    deduireStock(c.id());
    m_dvLines.clear();
    refreshAll();
    showPage(1);
}

bool OrdersPage::stockSuffisant()
{
    QStringList manque;
    for (const QuoteLine &l : m_dvLines) {
        const AtelierMaterial m = AtelierMaterial::charger(l.matiereId());
        if (m.quantite() < l.qte())
            manque << QStringLiteral("%1 : %2 demandé, %3 en stock").arg(l.nom()).arg(l.qte()).arg(m.quantite());
    }
    if (manque.isEmpty())
        return true;
    DialogSkin::warn(this, QStringLiteral("Stock insuffisant"), manque.join('\n'));
    return false;
}

void OrdersPage::deduireStock(int commandeId)
{
    QStringList bas, echecs;
    for (const QuoteLine &l : m_dvLines) {
        if (!AtelierMaterial::consommer(commandeId, l.matiereId(), l.qte())) {
            echecs << l.nom();
            continue;
        }
        const AtelierMaterial m = AtelierMaterial::charger(l.matiereId());
        if (m.quantite() <= m.seuil())
            bas << QStringLiteral("%1 : reste %2 (seuil %3)").arg(m.nom()).arg(m.quantite()).arg(m.seuil());
    }
    if (!echecs.isEmpty())
        DialogSkin::warn(this, QStringLiteral("Stock non déduit"),
                         QStringLiteral("Le stock n'a pas changé pour :\n") + echecs.join('\n'));
    if (!bas.isEmpty())
        DialogSkin::warn(this, QStringLiteral("Stock bas"), QStringLiteral("À réapprovisionner :\n") + bas.join('\n'));
}
