#include "horloge.h"
#include "orderspage.h"
#include "UiAnimations.h"
#include "badgelink.h"
#include "dialogskin.h"
#include "ordercharts.h"
#include "orderdialog.h"
#include "orderui.h"
#include "polish.h"
#include "stockmessage.h"
#include <QComboBox>
#include <QDoubleSpinBox>
#include <QHeaderView>
#include <QLabel>
#include <QLineEdit>
#include <QLocale>
#include <QPushButton>
#include <QStackedWidget>
#include <QTableWidget>
#include <QTimer>
#include <QVBoxLayout>
#include <algorithm>

OrdersPage::OrdersPage(QWidget *parent)
    : ModulePage(
          {
              Section(QStringLiteral("Tableau de bord"), QStringLiteral("Tableau de bord des commandes"),
                      QStringLiteral("Chiffre d'affaires, statuts et livraisons à surveiller."), Icons::Grid),
              Section(QStringLiteral("Commandes"), QStringLiteral("Commandes"),
                      QStringLiteral("Ajoutez, suivez et exportez les commandes de l'atelier."), Icons::Assign),
              Section(QStringLiteral("Devis"), QStringLiteral("Devis automatique"),
                      QStringLiteral("Prix calculé à partir des matières, des heures et de la remise VIP."), Icons::Document),
          },
          parent)
{
    auto *layout = new QVBoxLayout(this);
    layout->setContentsMargins(0, 0, 0, 0);
    layout->setSpacing(0);
    m_pages = new QStackedWidget;
    m_pages->addWidget(buildDashboardPage());
    m_pages->addWidget(buildCommandesPage());
    m_pages->addWidget(buildDevisPage());
    layout->addWidget(m_pages, 1);
    m_footer = new QLabel;
    m_footer->setObjectName(QStringLiteral("footerNote"));
    layout->addWidget(m_footer);
    updateFooter();

    connect(m_arduino.getserial(), &QSerialPort::errorOccurred, this, [this](QSerialPort::SerialPortError e) {
        if (e == QSerialPort::ResourceError) {
            m_arduino.close_arduino();
            updateFooter();
        }
    });
    m_arduinoTimer = new QTimer(this);
    connect(m_arduinoTimer, &QTimer::timeout, this, &OrdersPage::arduinoTick);

    m_tray = new QSystemTrayIcon(QIcon(QStringLiteral(":/assets/logo_aurea.png")), this);
    m_tray->show();
    auto *alertes = new QTimer(this);
    connect(alertes, &QTimer::timeout, this, &OrdersPage::verifierAlertes);
    alertes->start(60 * 60 * 1000);
    QTimer::singleShot(1500, this, &OrdersPage::verifierAlertes);

    TablePolish::apply(this);
    refreshAll();
    suivre({"commandes", "clients", "matieres"}, [this] { refreshAll(); });
    suivre({"environnement"}, [this] { refreshEnv(true); });
}

void OrdersPage::openSection(int index)
{
    showPage(index);
}

void OrdersPage::showPage(int index)
{
    Fx::switchPage(m_pages, index);
    announce(index);
}

void OrdersPage::search(const QString &text)
{
    m_cmdFilter = text.trimmed();
    applyCommandeFilter();
    if (!text.trimmed().isEmpty() && current() != 1)
        showPage(1);
}

QString OrdersPage::searchHint() const
{
    return QStringLiteral("Rechercher une commande…");
}

QString OrdersPage::help() const
{
    return QStringLiteral("Commandes : ajouter, modifier (double-clic), supprimer, rechercher, trier et exporter en PDF.\n\n"
                          "Suivi : vert = à temps, orange = à risque ou surcharge, rouge = en retard ou critique. "
                          "Une notification s'affiche pour les livraisons à J-3.\n\n"
                          "Devis : choisissez le client, les matières et les heures. La remise VIP est automatique et la date "
                          "de livraison dépend de la charge. « Créer la commande » l'enregistre et déduit les matières du stock.");
}

void OrdersPage::setActive(bool active)
{
    if (active) {
        refreshAll();
        if (BadgeLink::instance().pause(true))
            connectArduino();
        m_arduinoTimer->start(200);
    } else {
        m_arduinoTimer->stop();
        m_arduino.close_arduino();
        BadgeLink::instance().pause(false);
    }
    updateFooter();
}

void OrdersPage::connectArduino()
{
    m_arduino.connect_arduino();
    m_lastSent = -1;
    updateFooter();
}

void OrdersPage::updateFooter()
{
    m_footer->setText(m_arduino.is_connected()
                          ? QStringLiteral("Arduino connecté · ") + m_arduino.getarduino_port_name()
                          : QStringLiteral("Arduino non connecté"));
}

void OrdersPage::arduinoTick()
{
    if (!m_arduino.is_connected()) {
        if (++m_arduinoWait >= 25) {
            m_arduinoWait = 0;
            if (BadgeLink::instance().pause(true))
                connectArduino();
        }
        return;
    }
    for (QString line = m_arduino.readLine(); !line.isEmpty(); line = m_arduino.readLine()) {
        if (line == QLatin1String("LIVRE")) {
            const int id = AtelierOrder::livrerPlusUrgente();
            refreshAll();
            if (id > 0)
                Fx::toast(this, OrderUi::cmdCode(id) + QStringLiteral(" marquée comme livrée."));
        } else if (line.count(',') == 2) {
            traiterReleve(line.section(':', -1));
        }
    }
    if (m_lastSent != m_retards) {
        m_lastSent = m_retards;
        m_arduino.write_to_arduino(QByteArray::number(m_retards) + '\n');
    }
}

bool OrdersPage::insertCommande(AtelierOrder &c)
{
    if (!c.ajouter()) {
        DialogSkin::warn(this, QStringLiteral("AUREA"), AtelierOrder::derniereErreur());
        return false;
    }
    return true;
}

bool OrdersPage::isVip(int clientId) const
{
    if (m_vipAuto.contains(clientId)) return true;
    for (const AtelierClient &c : m_clients)
        if (c.id() == clientId) return c.vip();
    return false;
}

QString OrdersPage::clientLabel(int clientId) const
{
    for (const AtelierClient &c : m_clients)
        if (c.id() == clientId)
            return QStringLiteral("C%1 · %2").arg(c.id(), 3, 10, QChar('0')).arg(c.nom());
    return QStringLiteral("C%1").arg(clientId, 3, 10, QChar('0'));
}

void OrdersPage::verifierAlertes()
{
    QStringList lignes;
    for (const AtelierOrder &c : AtelierOrder::afficher()) {
        if (c.statut() == QStringLiteral("Livrée") || c.statut() == QStringLiteral("Terminée")) continue;
        const int j = c.joursRestants();
        if (j >= 0 && j <= 3 && !m_alertes.contains(c.id())) {
            m_alertes.insert(c.id());
            lignes << QStringLiteral("%1 · %2 (J-%3)")
                          .arg(OrderUi::cmdCode(c.id()), clientLabel(c.clientId()).section(QStringLiteral(" · "), 1))
                          .arg(j);
        }
    }
    if (!lignes.isEmpty())
        m_tray->showMessage(QStringLiteral("AUREA — Livraisons proches"), lignes.join('\n'),
                            QSystemTrayIcon::Warning, 8000);
}

double OrdersPage::valeurTissus() const
{
    double valeur = 0;
    for (const AtelierMaterial &m : AtelierMaterial::afficher())
        if (m.type() == QLatin1String("Tissu") || m.type() == QLatin1String("Dentelle"))
            valeur += m.quantite() * m.prix();
    return valeur;
}

void OrdersPage::traiterReleve(const QString &payload)
{
    ReleveEnv r;
    if (!ReleveEnv::depuisLigne(payload, r)) {
        return;
    }
    m_releve = r;
    m_releveValide = true;

    bool enregistre = false;
    const QDateTime now = Horloge::maintenant();
    if (!m_envLastSave.isValid() || m_envLastSave.secsTo(now) >= 60) {
        if (r.ajouter()) {
            m_envLastSave = now;
            enregistre = true;
        }
    }

    const int n = r.niveau();
    if (n == 2 && m_envNiveauPrec != 2)
        m_tray->showMessage(QStringLiteral("AUREA — Armoire à tissus en danger"),
                            r.diagnostic() + QStringLiteral("\nValeur exposée : ") + OrderUi::fmtMoneyAuto(valeurTissus()),
                            QSystemTrayIcon::Critical, 10000);
    m_envNiveauPrec = n;

    refreshEnv(enregistre);
}

void OrdersPage::refreshEnv(bool rechargerCourbe)
{
    if (!m_releveValide) {
        m_envEtat->setText(QStringLiteral("En attente des mesures de l'Arduino…"));
        m_envEtat->setStyleSheet(QStringLiteral("color:%1;").arg(OrderUi::Muted.name()));
        m_envValeur->clear();
    } else {
        const int n = m_releve.niveau();
        const QColor col = n == 0 ? OrderUi::Vert : (n == 1 ? OrderUi::Orange : OrderUi::Rouge);
        m_envTemp->setText(QString::number(m_releve.temperature(), 'f', 1) + QStringLiteral(" °C"));
        m_envHum->setText(QString::number(m_releve.humidite(), 'f', 0) + QStringLiteral(" %"));
        m_envLum->setText(QString::number(m_releve.lumierePct(), 'f', 0) + QStringLiteral(" %"));
        m_envEtat->setText(m_releve.diagnostic());
        m_envEtat->setStyleSheet(QStringLiteral("color:%1; font-weight:600;").arg(col.name()));
        m_envValeur->setText((n > 0 ? QStringLiteral("Valeur des tissus exposés : %1")
                                    : QStringLiteral("Valeur des tissus protégés : %1")).arg(OrderUi::fmtMoneyAuto(valeurTissus())));
    }

    if (rechargerCourbe) {
        QStringList heures;
        const QVector<ReleveEnv> hist = ReleveEnv::afficher(12, &heures);
        QVector<double> vals;
        for (const ReleveEnv &r : hist) vals << r.humidite();
        m_envChart->setData(heures, vals, QStringLiteral(" %"));
    }
}

void OrdersPage::refreshAll()
{
    m_clients = AtelierClient::afficher();
    m_vipAuto = AtelierClient::clientsVipAuto();
    reloadCombos();
    refreshCommandes();
    refreshDashboard();
    updateDevis();
}

void OrdersPage::reloadCombos()
{
    const int oldClient = m_dvClient->currentData().toInt();
    m_dvClient->blockSignals(true);
    m_dvClient->clear();
    for (const AtelierClient &c : m_clients)
        m_dvClient->addItem(QStringLiteral("C%1 · %2").arg(c.id(), 3, 10, QChar('0')).arg(c.nom()), c.id());
    const int ci = m_dvClient->findData(oldClient);
    if (ci >= 0) m_dvClient->setCurrentIndex(ci);
    m_dvClient->blockSignals(false);
    if (ci < 0 || int(isVip(m_dvClient->currentData().toInt())) != m_dvLastVip) onDevisClientChanged();

    const int oldMat = m_dvMatiere->currentData().toInt();
    m_dvMatiere->clear();
    for (const AtelierMaterial &m : AtelierMaterial::afficher())
        m_dvMatiere->addItem(QStringLiteral("%1 — %2").arg(m.nom(), OrderUi::fmtMoney(m.prix())), m.id());
    const int mi = m_dvMatiere->findData(oldMat);
    if (mi >= 0) m_dvMatiere->setCurrentIndex(mi);
}

void OrdersPage::refreshDashboard()
{
    const QVector<AtelierOrder> cmds = AtelierOrder::afficher();
    const QSet<int> surch = AtelierOrder::surcharges(cmds);

    int enCours = 0, livrees = 0, retards = 0;
    double ca = 0, acomptes = 0;
    QVector<int> parStatut(AtelierOrder::statuts().size(), 0);
    for (const AtelierOrder &c : cmds) {
        ca += c.montant();
        acomptes += c.acompte();
        if (c.statut() == QLatin1String("En cours")) ++enCours;
        if (c.statut() == QStringLiteral("Livrée")) ++livrees;
        const int si = AtelierOrder::statuts().indexOf(c.statut());
        if (si >= 0) ++parStatut[si];
        if (Suivi::pour(c, surch.contains(c.id())).niveau() == 2) ++retards;
    }

    m_retards = retards;

    const QLocale fr(QLocale::French);
    m_statTotal->setText(QString::number(cmds.size()));
    m_statTotalSub->setText(QStringLiteral("au total"));
    m_statEnCours->setText(QString::number(enCours));
    m_statEnCoursSub->setText(QStringLiteral("sur %1").arg(cmds.size()));
    m_statLivrees->setText(QString::number(livrees));
    m_statLivreesSub->setText(QStringLiteral("sur %1").arg(cmds.size()));
    m_statCA->setText(fr.toString(qRound(ca)));
    m_statCASub->setText(QStringLiteral("DT · acomptes %1").arg(fr.toString(qRound(acomptes))));

    m_alertBtn->setText(retards > 0 ? QStringLiteral("Retards : %1   ›").arg(retards)
                                    : QStringLiteral("Aucun retard   ›"));

    QStringList labels;
    QVector<double> values;
    const QDate firstOfMonth(Horloge::aujourdhui().year(), Horloge::aujourdhui().month(), 1);
    for (int i = 5; i >= 0; --i) {
        const QDate m = firstOfMonth.addMonths(-i);
        labels << fr.toString(m, QStringLiteral("MMM")).remove('.');
        double sum = 0;
        for (const AtelierOrder &c : cmds)
            if (c.date().year() == m.year() && c.date().month() == m.month()) sum += c.montant();
        values << sum;
    }
    m_caChart->setData(labels, values, QStringLiteral(" DT"));

    QVector<double> sv;
    for (int n : parStatut) sv << n;
    m_statutChart->setData(AtelierOrder::statuts(), sv, {OrderUi::Muted, OrderUi::Gold, OrderUi::Vert, OrderUi::Bleu});

    QVector<AtelierOrder> open;
    for (const AtelierOrder &c : cmds)
        if (c.statut() != QStringLiteral("Livrée")) open << c;
    std::sort(open.begin(), open.end(), [](const AtelierOrder &a, const AtelierOrder &b) { return a.livraison() < b.livraison(); });
    m_dashRetards->setRowCount(0);
    for (int i = 0; i < open.size() && i < 8; ++i) {
        const AtelierOrder &c = open[i];
        const Suivi s = Suivi::pour(c, surch.contains(c.id()));
        const int r = m_dashRetards->rowCount();
        m_dashRetards->insertRow(r);
        OrderUi::setCell(m_dashRetards, r, 0, OrderUi::cmdCode(c.id()));
        OrderUi::setCell(m_dashRetards, r, 1, clientLabel(c.clientId()).section(QStringLiteral(" · "), 1));
        OrderUi::setCell(m_dashRetards, r, 2, c.livraison().toString(QStringLiteral("dd/MM/yy")));
        auto *it = OrderUi::setCell(m_dashRetards, r, 3, s.texte());
        it->setForeground(s.couleur());
        OrderUi::tintRow(m_dashRetards, r, s.couleur());
    }

    QVector<AtelierOrder> recent = cmds;
    std::sort(recent.begin(), recent.end(), [](const AtelierOrder &a, const AtelierOrder &b) {
        return a.date() != b.date() ? a.date() > b.date() : a.id() > b.id();
    });
    m_dashRecent->setRowCount(0);
    for (int i = 0; i < recent.size() && i < 8; ++i) {
        const AtelierOrder &c = recent[i];
        const int r = m_dashRecent->rowCount();
        m_dashRecent->insertRow(r);
        OrderUi::setCell(m_dashRecent, r, 0, c.date().toString(QStringLiteral("dd/MM/yy")));
        OrderUi::setCell(m_dashRecent, r, 1, clientLabel(c.clientId()).section(QStringLiteral(" · "), 1));
        OrderUi::setCell(m_dashRecent, r, 2, c.modele());
        OrderUi::setCell(m_dashRecent, r, 3, OrderUi::fmtMoney(c.montant(), 0));
    }

    refreshEnv(true);
}

void OrdersPage::refreshCommandes()
{
    const QVector<AtelierOrder> cmds = AtelierOrder::afficher();
    const QSet<int> surch = AtelierOrder::surcharges(cmds);

    const int garde = OrderUi::selectedId(m_cmdTable);
    m_cmdTable->setSortingEnabled(false);
    m_cmdTable->setRowCount(0);
    for (const AtelierOrder &c : cmds) {
        const Suivi s = Suivi::pour(c, surch.contains(c.id()));
        const int r = m_cmdTable->rowCount();
        m_cmdTable->insertRow(r);
        OrderUi::setKeyCell(m_cmdTable, r, 0, OrderUi::cmdCode(c.id()), c.id(), c.id());
        OrderUi::setKeyCell(m_cmdTable, r, 1, c.date().toString(QStringLiteral("dd/MM/yy")), c.date().toJulianDay());
        OrderUi::setCell(m_cmdTable, r, 2, clientLabel(c.clientId()) + (isVip(c.clientId()) ? QStringLiteral("  ★") : QString()));
        OrderUi::setCell(m_cmdTable, r, 3, c.modele());
        OrderUi::setKeyCell(m_cmdTable, r, 4, OrderUi::fmtMoneyAuto(c.montant()), c.montant());
        OrderUi::setKeyCell(m_cmdTable, r, 5, OrderUi::fmtMoneyAuto(c.acompte()), c.acompte());
        OrderUi::setKeyCell(m_cmdTable, r, 6, c.livraison().toString(QStringLiteral("dd/MM/yy")), c.livraison().toJulianDay());
        OrderUi::setKeyCell(m_cmdTable, r, 7, c.statut(), AtelierOrder::statuts().indexOf(c.statut()));
        auto *it = OrderUi::setKeyCell(m_cmdTable, r, 8, s.texte(), s.niveau() * 1000 - Horloge::aujourdhui().daysTo(c.livraison()));
        it->setForeground(s.couleur());
        QFont f = it->font();
        f.setBold(true);
        it->setFont(f);
        OrderUi::tintRow(m_cmdTable, r, s.couleur());
    }
    m_cmdTable->setSortingEnabled(true);
    for (int r = 0; r < m_cmdTable->rowCount(); ++r)
        if (m_cmdTable->item(r, 0)->data(Qt::UserRole).toInt() == garde)
            m_cmdTable->selectRow(r);
    applyCommandeFilter();
}

void OrdersPage::applyCommandeFilter()
{
    const QString f = m_cmdFilter;
    for (int r = 0; r < m_cmdTable->rowCount(); ++r) {
        bool match = f.isEmpty();
        for (int c = 0; c < m_cmdTable->columnCount() && !match; ++c)
            if (m_cmdTable->item(r, c) && m_cmdTable->item(r, c)->text().contains(f, Qt::CaseInsensitive)) match = true;
        m_cmdTable->setRowHidden(r, !match);
    }
}

void OrdersPage::applyCommandeSort()
{
    const int col = m_cmdSort->currentData().toInt();
    const Qt::SortOrder order = m_cmdSortDir->property("desc").toBool() ? Qt::DescendingOrder : Qt::AscendingOrder;
    m_cmdTable->sortByColumn(col, order);
}

void OrdersPage::addCommande()
{
    AtelierOrder c;
    if (!m_clients.isEmpty()) c.setClientId(m_clients.first().id());
    if (!OrderDialog::ouvrir(this, QStringLiteral("Nouvelle commande"), c, m_clients)) return;
    if (insertCommande(c)) refreshAll();
}

void OrdersPage::editCommande()
{
    const int id = OrderUi::selectedId(m_cmdTable);
    if (id < 0) {
        DialogSkin::info(this, QStringLiteral("Commandes"), QStringLiteral("Sélectionnez d'abord une commande."));
        return;
    }
    AtelierOrder c;
    for (const AtelierOrder &x : AtelierOrder::afficher())
        if (x.id() == id) c = x;
    if (!OrderDialog::ouvrir(this, QStringLiteral("Modifier la commande ") + OrderUi::cmdCode(id), c, m_clients)) return;

    if (!c.modifier()) {
        DialogSkin::warn(this, QStringLiteral("AUREA"), AtelierOrder::derniereErreur());
        return;
    }

    if (c.statut() == QStringLiteral("En cours") && m_arduino.is_connected()) {
        const StockMessage msg = StockMessage::pourCommande(id);
        m_arduino.write_to_arduino(msg.enLigne());
    }

    refreshAll();
}

void OrdersPage::envoyerAfficheur()
{
    const int id = OrderUi::selectedId(m_cmdTable);
    if (id < 0) {
        DialogSkin::info(this, QStringLiteral("Afficheur"),
                                 QStringLiteral("Sélectionnez d'abord une commande."));
        return;
    }
    if (!m_arduino.is_connected()) {
        DialogSkin::info(this, QStringLiteral("Afficheur"),
                                 QStringLiteral("L'afficheur Arduino n'est pas connecté."));
        return;
    }

    const StockMessage msg = StockMessage::pourCommande(id);
    m_arduino.write_to_arduino(msg.enLigne());

    Fx::toast(this, QStringLiteral("Message envoyé à l'afficheur."));
}

void OrdersPage::deleteCommande()
{
    const int id = OrderUi::selectedId(m_cmdTable);
    if (id < 0) {
        DialogSkin::info(this, QStringLiteral("Commandes"), QStringLiteral("Sélectionnez d'abord une commande."));
        return;
    }
    if (!DialogSkin::ask(this, QStringLiteral("Supprimer"), QStringLiteral("Supprimer la commande %1 ?").arg(OrderUi::cmdCode(id)),
                     QStringLiteral("Supprimer"), QStringLiteral("Annuler")))
        return;
    if (!AtelierOrder::supprimer(id)) {
        DialogSkin::warn(this, QStringLiteral("AUREA"), AtelierOrder::derniereErreur());
        return;
    }
    refreshAll();
}

void OrdersPage::exportCommandesPdf()
{
    QString html = OrderUi::pdfHead();
    html += QStringLiteral("<h2 style=\"color:#8a6d2b; margin-bottom:0;\">Liste des commandes</h2>"
                           "<p style=\"color:#777;\">Édité le %1</p>"
                           "<table width=\"100%\" cellspacing=\"0\" cellpadding=\"5\" style=\"font-size:8.5pt;\">")
                .arg(Horloge::aujourdhui().toString(QStringLiteral("dd/MM/yyyy")));
    html += OrderUi::pdfHeaderRow();
    const int cols = m_cmdTable->columnCount();
    for (int c = 0; c < cols; ++c)
        html += QStringLiteral("<th align=\"left\">") + m_cmdTable->horizontalHeaderItem(c)->text().toHtmlEscaped() + QStringLiteral("</th>");
    html += QStringLiteral("</tr>");

    int count = 0;
    double total = 0, acomptes = 0;
    for (int r = 0; r < m_cmdTable->rowCount(); ++r) {
        if (m_cmdTable->isRowHidden(r)) continue;
        ++count;
        total += m_cmdTable->item(r, 4)->data(Qt::UserRole + 1).toDouble();
        acomptes += m_cmdTable->item(r, 5)->data(Qt::UserRole + 1).toDouble();
        html += QStringLiteral("<tr>");
        for (int c = 0; c < cols; ++c) {
            QString cell = m_cmdTable->item(r, c)->text().toHtmlEscaped();
            if (c == 8)
                cell = QStringLiteral("<b><font color=\"%1\">%2</font></b>")
                           .arg(m_cmdTable->item(r, c)->foreground().color().darker(150).name(), cell);
            html += QStringLiteral("<td style=\"border-bottom:1px solid #ddd;\">") + cell + QStringLiteral("</td>");
        }
        html += QStringLiteral("</tr>");
    }
    html += QStringLiteral("</table>");
    html += QStringLiteral("<p><b>%1 commande(s)</b> — Montant total : <b>%2</b> — Acomptes : %3 — Reste à encaisser : %4</p>")
                .arg(count).arg(OrderUi::fmtMoney(total), OrderUi::fmtMoney(acomptes), OrderUi::fmtMoney(total - acomptes));
    html += QStringLiteral("</body></html>");

    OrderUi::exportPdf(this, html, QStringLiteral("AUREA_commandes_%1.pdf").arg(Horloge::aujourdhui().toString(QStringLiteral("yyyyMMdd"))), true);
}
