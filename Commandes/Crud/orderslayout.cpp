#include "ordercharts.h"
#include "orderdialog.h"
#include "orderspage.h"
#include "orderui.h"
#include <QComboBox>
#include <QDoubleSpinBox>
#include <QFrame>
#include <QGridLayout>
#include <QHBoxLayout>
#include <QHeaderView>
#include <QLabel>
#include <QLineEdit>
#include <QPushButton>
#include <QScrollArea>
#include <QTableWidget>
#include <QVBoxLayout>

QWidget *OrdersPage::buildDashboardPage()
{
    auto *scroll = new QScrollArea;
    scroll->setWidgetResizable(true);
    scroll->setFrameShape(QFrame::NoFrame);
    auto *content = new QWidget;
    content->setObjectName(QStringLiteral("pageContent"));
    scroll->setWidget(content);

    auto *v = new QVBoxLayout(content);
    v->setContentsMargins(26, 22, 26, 12);
    v->setSpacing(16);

    auto *stats = new QHBoxLayout;
    stats->setSpacing(14);
    stats->addWidget(OrderUi::makeStatCard(QStringLiteral("Commandes"), Icons::Assign, &m_statTotal, &m_statTotalSub), 1);
    stats->addWidget(OrderUi::makeStatCard(QStringLiteral("En cours"), Icons::Clock, &m_statEnCours, &m_statEnCoursSub), 1);
    stats->addWidget(OrderUi::makeStatCard(QStringLiteral("Livrées"), Icons::Check, &m_statLivrees, &m_statLivreesSub), 1);
    stats->addWidget(OrderUi::makeStatCard(QStringLiteral("Chiffre d'affaires"), Icons::Chart, &m_statCA, &m_statCASub), 1);
    m_alertBtn = new QPushButton;
    m_alertBtn->setObjectName(QStringLiteral("alertButton"));
    m_alertBtn->setIcon(Icons::pixmap(Icons::Alert, QColor("#2a2417"), 20));
    m_alertBtn->setIconSize(QSize(20, 20));
    m_alertBtn->setCursor(Qt::PointingHandCursor);
    m_alertBtn->setMinimumWidth(230);
    connect(m_alertBtn, &QPushButton::clicked, this, [this]() {
        m_cmdFilter.clear();
        m_cmdSortDir->setProperty("desc", true);
        m_cmdSortDir->setText(QStringLiteral("↓ Décroissant"));
        const int idx = m_cmdSort->findData(8);
        if (idx >= 0) m_cmdSort->setCurrentIndex(idx);
        applyCommandeSort();
        showPage(1);
    });
    stats->addWidget(m_alertBtn, 1);
    v->addLayout(stats);

    auto *cols = new QHBoxLayout;
    cols->setSpacing(16);
    auto *left = new QVBoxLayout;
    left->setSpacing(16);
    auto *right = new QVBoxLayout;
    right->setSpacing(16);

    QLayout *body = nullptr;

    left->addWidget(OrderUi::makeCard(QStringLiteral("Chiffre d'affaires"), &body, OrderUi::makePill(QStringLiteral("6 derniers mois"))), 3);
    m_caChart = new RevenueChart;
    body->addWidget(m_caChart);

    left->addWidget(OrderUi::makeCard(QStringLiteral("Commandes par statut"), &body, OrderUi::makePill(QStringLiteral("Toutes les commandes"))), 2);
    m_statutChart = new StatusChart;
    m_statutChart->setMinimumHeight(200);
    body->addWidget(m_statutChart);

    right->addWidget(OrderUi::makeCard(QStringLiteral("Livraisons à surveiller"), &body, OrderUi::makePill(QStringLiteral("Plus urgentes en premier"))), 3);
    m_dashRetards = new QTableWidget;
    OrderUi::setupTable(m_dashRetards, {QStringLiteral("Commande"), QStringLiteral("Client"), QStringLiteral("Livraison"), QStringLiteral("Suivi")});
    m_dashRetards->setMinimumHeight(300);
    body->addWidget(m_dashRetards);

    right->addWidget(OrderUi::makeCard(QStringLiteral("Commandes récentes"), &body), 2);
    m_dashRecent = new QTableWidget;
    OrderUi::setupTable(m_dashRecent, {QStringLiteral("Date"), QStringLiteral("Client"), QStringLiteral("Modèle"), QStringLiteral("Montant")});
    m_dashRecent->setMinimumHeight(260);
    body->addWidget(m_dashRecent);

    cols->addLayout(left, 1);
    cols->addLayout(right, 1);
    v->addLayout(cols, 1);

    QLayout *envBody = nullptr;
    v->addWidget(OrderUi::makeCard(QStringLiteral("Conservation des tissus · armoire connectée"), &envBody,
                          OrderUi::makePill(QStringLiteral("Humidité · 12 derniers relevés"))));
    auto *envRow = new QHBoxLayout;
    envRow->setSpacing(24);
    auto *info = new QVBoxLayout;
    info->setSpacing(10);
    auto *kpis = new QHBoxLayout;
    kpis->setSpacing(28);
    auto addKpi = [&](const QString &titre, QLabel **val) {
        auto *col = new QVBoxLayout;
        col->setSpacing(2);
        col->addWidget(OrderUi::fieldLabel(titre));
        *val = new QLabel(QStringLiteral("—"));
        (*val)->setProperty("kpi", true);
        col->addWidget(*val);
        kpis->addLayout(col);
    };
    addKpi(QStringLiteral("Température"), &m_envTemp);
    addKpi(QStringLiteral("Humidité"), &m_envHum);
    addKpi(QStringLiteral("Lumière"), &m_envLum);
    kpis->addStretch(1);
    info->addLayout(kpis);
    m_envEtat = new QLabel;
    m_envEtat->setWordWrap(true);
    m_envValeur = OrderUi::fieldLabel(QString());
    info->addWidget(m_envEtat);
    info->addWidget(m_envValeur);
    info->addStretch(1);
    m_envChart = new RevenueChart;
    m_envChart->setMinimumHeight(190);
    envRow->addLayout(info, 2);
    envRow->addWidget(m_envChart, 3);
    static_cast<QVBoxLayout *>(envBody)->addLayout(envRow);
    return scroll;
}

QWidget *OrdersPage::buildCommandesPage()
{
    auto *page = new QWidget;
    page->setObjectName(QStringLiteral("pageContent"));
    auto *v = new QVBoxLayout(page);
    v->setContentsMargins(26, 22, 26, 12);
    v->setSpacing(14);

    auto *bar = new QHBoxLayout;
    bar->setSpacing(8);

    m_cmdSort = new QComboBox;
    m_cmdSort->addItem(QStringLiteral("Trier : commande"), 1);
    m_cmdSort->addItem(QStringLiteral("Trier : livraison"), 6);
    m_cmdSort->addItem(QStringLiteral("Trier : montant"), 4);
    m_cmdSort->addItem(QStringLiteral("Trier : statut"), 7);
    m_cmdSort->addItem(QStringLiteral("Trier : client"), 2);
    m_cmdSort->addItem(QStringLiteral("Trier : suivi"), 8);
    m_cmdSort->setCurrentIndex(1);
    connect(m_cmdSort, &QComboBox::currentIndexChanged, this, &OrdersPage::applyCommandeSort);

    m_cmdSortDir = new QPushButton(QStringLiteral("↑ Croissant"));
    m_cmdSortDir->setProperty("desc", false);
    connect(m_cmdSortDir, &QPushButton::clicked, this, [this]() {
        const bool desc = !m_cmdSortDir->property("desc").toBool();
        m_cmdSortDir->setProperty("desc", desc);
        m_cmdSortDir->setText(desc ? QStringLiteral("↓ Décroissant") : QStringLiteral("↑ Croissant"));
        applyCommandeSort();
    });

    auto *add = new QPushButton(QStringLiteral("+  Ajouter"));
    add->setProperty("primary", true);
    auto *edit = new QPushButton(QStringLiteral("Modifier"));
    auto *del = new QPushButton(QStringLiteral("Supprimer"));
    del->setProperty("danger", true);
    auto *pdf = new QPushButton(QStringLiteral("Exporter en PDF"));
    for (QPushButton *b : {add, edit, del, pdf, m_cmdSortDir}) b->setCursor(Qt::PointingHandCursor);
    connect(add, &QPushButton::clicked, this, &OrdersPage::addCommande);
    auto *afficheur = new QPushButton(QStringLiteral("Envoyer à l'afficheur"));
    connect(afficheur, &QPushButton::clicked, this, &OrdersPage::envoyerAfficheur);
    connect(edit, &QPushButton::clicked, this, &OrdersPage::editCommande);
    connect(del, &QPushButton::clicked, this, &OrdersPage::deleteCommande);
    connect(pdf, &QPushButton::clicked, this, &OrdersPage::exportCommandesPdf);

    bar->addWidget(m_cmdSort);
    bar->addWidget(m_cmdSortDir);
    bar->addStretch(1);
    bar->addWidget(pdf);
    bar->addWidget(afficheur);
    bar->addWidget(add);
    bar->addWidget(edit);
    bar->addWidget(del);
    v->addLayout(bar);

    auto *legend = new QLabel(QStringLiteral("<span style='color:%1'>● À temps</span> &nbsp;&nbsp; "
                                             "<span style='color:%2'>● À risque</span> &nbsp;&nbsp; "
                                             "<span style='color:%3'>● En retard / critique</span>")
                                  .arg(OrderUi::Vert.name(), OrderUi::Orange.name(), OrderUi::Rouge.name()));
    legend->setProperty("muted", true);
    v->addWidget(legend);

    QLayout *body = nullptr;
    v->addWidget(OrderUi::makeCard(QStringLiteral("Liste des commandes"), &body), 1);
    m_cmdTable = new QTableWidget;
    OrderUi::setupTable(m_cmdTable, {QStringLiteral("Réf."), QStringLiteral("Date"), QStringLiteral("Client"), QStringLiteral("Modèle"),
                            QStringLiteral("Montant"), QStringLiteral("Acompte"), QStringLiteral("Livraison"),
                            QStringLiteral("Statut"), QStringLiteral("Suivi")});
    m_cmdTable->horizontalHeader()->setSectionResizeMode(QHeaderView::Interactive);
    const QList<int> widths = {104, 92, 195, 180, 82, 84, 100, 130, 110};
    for (int i = 0; i < widths.size(); ++i)
        m_cmdTable->setColumnWidth(i, widths[i]);
    m_cmdTable->horizontalHeader()->setSortIndicator(6, Qt::AscendingOrder);
    m_cmdTable->setSortingEnabled(true);
    connect(m_cmdTable, &QTableWidget::cellDoubleClicked, this, [this]() { editCommande(); });
    body->addWidget(m_cmdTable);

    return page;
}

QWidget *OrdersPage::buildDevisPage()
{
    auto *scroll = new QScrollArea;
    scroll->setWidgetResizable(true);
    scroll->setFrameShape(QFrame::NoFrame);
    auto *page = new QWidget;
    page->setObjectName(QStringLiteral("pageContent"));
    scroll->setWidget(page);

    auto *v = new QVBoxLayout(page);
    v->setContentsMargins(26, 22, 26, 12);
    v->setSpacing(16);

    auto *cols = new QHBoxLayout;
    cols->setSpacing(16);
    auto *left = new QVBoxLayout;
    left->setSpacing(16);
    auto *right = new QVBoxLayout;
    right->setSpacing(16);

    QLayout *body = nullptr;

    left->addWidget(OrderUi::makeCard(QStringLiteral("Paramètres"), &body));
    auto *grid = new QGridLayout;
    grid->setHorizontalSpacing(14);
    grid->setVerticalSpacing(12);
    m_dvClient = new QComboBox;
    m_dvClient->setSizeAdjustPolicy(QComboBox::AdjustToMinimumContentsLengthWithIcon);
    m_dvClient->setMinimumContentsLength(14);
    m_dvVipLabel = new QLabel;
    m_dvVipLabel->setObjectName(QStringLiteral("vipBadge"));
    m_dvModele = new QLineEdit;
    m_dvModele->setPlaceholderText(QStringLiteral("Ex. Robe de soirée drapée"));
    m_dvHeures = new QDoubleSpinBox;
    m_dvHeures->setRange(0, 1000);
    m_dvHeures->setDecimals(1);
    m_dvHeures->setSingleStep(0.5);
    m_dvHeures->setValue(20);
    m_dvHeures->setSuffix(QStringLiteral(" h"));
    m_dvTaux = new QDoubleSpinBox;
    m_dvTaux->setRange(0, 10000);
    m_dvTaux->setDecimals(2);
    m_dvTaux->setValue(AtelierOrder::TauxHoraire);
    m_dvTaux->setSuffix(QStringLiteral(" DT / h"));
    m_dvRemise = new QDoubleSpinBox;
    m_dvRemise->setRange(0, 100);
    m_dvRemise->setDecimals(1);
    m_dvRemise->setSuffix(QStringLiteral(" %"));

    grid->addWidget(OrderUi::fieldLabel(QStringLiteral("Client")), 0, 0);
    grid->addWidget(m_dvClient, 0, 1);
    grid->addWidget(m_dvVipLabel, 0, 2);
    auto *newCli = new QPushButton(QStringLiteral("+ Nouveau client"));
    newCli->setCursor(Qt::PointingHandCursor);
    grid->addWidget(newCli, 0, 3);
    connect(newCli, &QPushButton::clicked, this, [this]() {
        QString nom;
        const int id = OrderDialog::nouveauClient(this, m_clients, &nom);
        if (id < 0) return;
        m_clients = AtelierClient::afficher();
        reloadCombos();
        const int i = m_dvClient->findData(id);
        if (i >= 0) m_dvClient->setCurrentIndex(i);
    });
    grid->addWidget(OrderUi::fieldLabel(QStringLiteral("Modèle")), 1, 0);
    grid->addWidget(m_dvModele, 1, 1, 1, 2);
    grid->addWidget(OrderUi::fieldLabel(QStringLiteral("Heures de travail")), 2, 0);
    grid->addWidget(m_dvHeures, 2, 1, 1, 2);
    grid->addWidget(OrderUi::fieldLabel(QStringLiteral("Taux horaire")), 3, 0);
    grid->addWidget(m_dvTaux, 3, 1, 1, 2);
    grid->addWidget(OrderUi::fieldLabel(QStringLiteral("Remise VIP")), 4, 0);
    grid->addWidget(m_dvRemise, 4, 1, 1, 2);
    grid->setColumnStretch(1, 1);
    static_cast<QVBoxLayout *>(body)->addLayout(grid);

    left->addWidget(OrderUi::makeCard(QStringLiteral("Matières utilisées"), &body), 1);
    auto *row = new QHBoxLayout;
    row->setSpacing(10);
    m_dvMatiere = new QComboBox;
    m_dvQte = new QDoubleSpinBox;
    m_dvQte->setRange(0.1, 10000);
    m_dvQte->setDecimals(1);
    m_dvQte->setValue(2);
    auto *addLine = new QPushButton(QStringLiteral("Ajouter"));
    addLine->setProperty("primary", true);
    auto *delLine = new QPushButton(QStringLiteral("Retirer"));
    delLine->setProperty("danger", true);
    addLine->setCursor(Qt::PointingHandCursor);
    delLine->setCursor(Qt::PointingHandCursor);
    connect(addLine, &QPushButton::clicked, this, &OrdersPage::addDevisLine);
    connect(delLine, &QPushButton::clicked, this, &OrdersPage::removeDevisLine);
    row->addWidget(m_dvMatiere, 1);
    row->addWidget(OrderUi::fieldLabel(QStringLiteral("Qté")));
    row->addWidget(m_dvQte);
    row->addWidget(addLine);
    row->addWidget(delLine);
    static_cast<QVBoxLayout *>(body)->addLayout(row);
    m_dvTable = new QTableWidget;
    OrderUi::setupTable(m_dvTable, {QStringLiteral("Matière"), QStringLiteral("Quantité"), QStringLiteral("Prix unitaire"), QStringLiteral("Total")});
    m_dvTable->setMinimumHeight(220);
    body->addWidget(m_dvTable);

    right->addWidget(OrderUi::makeCard(QStringLiteral("Récapitulatif"), &body));
    auto *sum = new QGridLayout;
    sum->setHorizontalSpacing(16);
    sum->setVerticalSpacing(10);
    auto addRow = [&](int r, const QString &label, QLabel **val) {
        auto *l = OrderUi::fieldLabel(label);
        *val = new QLabel(QStringLiteral("0"));
        (*val)->setObjectName(QStringLiteral("sumValue"));
        (*val)->setAlignment(Qt::AlignRight | Qt::AlignVCenter);
        sum->addWidget(l, r, 0);
        sum->addWidget(*val, r, 1);
    };
    addRow(0, QStringLiteral("Matières"), &m_dvMat);
    addRow(1, QStringLiteral("Main-d'œuvre"), &m_dvMO);
    addRow(2, QStringLiteral("Sous-total"), &m_dvSub);
    addRow(3, QStringLiteral("Remise VIP"), &m_dvRem);
    auto *rule = new QFrame;
    rule->setProperty("rule", true);
    rule->setFixedHeight(1);
    sum->addWidget(rule, 4, 0, 1, 2);
    auto *tl = new QLabel(QStringLiteral("Total net"));
    tl->setObjectName(QStringLiteral("totalLabel"));
    m_dvTotal = new QLabel(QStringLiteral("0"));
    m_dvTotal->setObjectName(QStringLiteral("totalValue"));
    m_dvTotal->setAlignment(Qt::AlignRight | Qt::AlignVCenter);
    sum->addWidget(tl, 5, 0);
    sum->addWidget(m_dvTotal, 5, 1);
    sum->setColumnStretch(0, 1);
    static_cast<QVBoxLayout *>(body)->addLayout(sum);

    auto *pdf = new QPushButton(QStringLiteral("Exporter le devis en PDF"));
    pdf->setProperty("primary", true);
    auto *create = new QPushButton(QStringLiteral("Créer la commande"));
    pdf->setCursor(Qt::PointingHandCursor);
    create->setCursor(Qt::PointingHandCursor);
    connect(pdf, &QPushButton::clicked, this, &OrdersPage::exportDevisPdf);
    connect(create, &QPushButton::clicked, this, &OrdersPage::createCommandeFromDevis);

    m_dvLivraison = OrderUi::fieldLabel(QString());
    body->addWidget(m_dvLivraison);

    body->addWidget(pdf);
    body->addWidget(create);
    right->addStretch(1);

    cols->addLayout(left, 3);
    cols->addLayout(right, 2);
    v->addLayout(cols, 1);

    connect(m_dvClient, &QComboBox::currentIndexChanged, this, &OrdersPage::onDevisClientChanged);
    connect(m_dvHeures, &QDoubleSpinBox::valueChanged, this, &OrdersPage::updateDevis);
    connect(m_dvTaux, &QDoubleSpinBox::valueChanged, this, &OrdersPage::updateDevis);
    connect(m_dvRemise, &QDoubleSpinBox::valueChanged, this, &OrdersPage::updateDevis);
    return scroll;
}
