#include "clientspage.h"
#include "UiAnimations.h"
#include "client.h"
#include "dialogskin.h"
#include "polish.h"
#include "pdfexport.h"
#include "ui_clientspage.h"

#include <QDate>
#include <QDesktopServices>
#include <QDialog>
#include <QFileDialog>
#include <QHeaderView>
#include <QLocale>
#include <QSignalBlocker>
#include <QTableWidget>
#include <QUrl>
#include <QUrlQuery>
#include <QVBoxLayout>
#include <QtCharts/QBarCategoryAxis>
#include <QtCharts/QBarSeries>
#include <QtCharts/QBarSet>
#include <QtCharts/QChart>
#include <QtCharts/QChartView>
#include <QtCharts/QPieSeries>
#include <QtCharts/QPieSlice>
#include <QtCharts/QValueAxis>

const QColor ClientsPage::Gold("#e8d5a0");
const QColor ClientsPage::Grey("#55555d");
const QColor ClientsPage::Text("#d9d5cb");

QString ClientsPage::fr(const QString &iso)
{
    const QDate d = QDate::fromString(iso, Qt::ISODate);
    return d.isValid() ? d.toString("dd/MM/yyyy") : iso;
}

void ClientsPage::fillRow(QTableWidget *t, int row, int id, const QStringList &values)
{
    for (int c = 0; c < values.size(); ++c) {
        auto *it = new QTableWidgetItem(values[c]);
        if (c == 0)
            it->setData(Qt::UserRole, id);
        t->setItem(row, c, it);
    }
}

void ClientsPage::setupTable(QTableWidget *t, const QStringList &headers)
{
    t->setColumnCount(headers.size());
    t->setHorizontalHeaderLabels(headers);
    t->setSelectionBehavior(QAbstractItemView::SelectRows);
    t->setSelectionMode(QAbstractItemView::SingleSelection);
    t->setEditTriggers(QAbstractItemView::NoEditTriggers);
    t->verticalHeader()->setVisible(false);
    t->verticalHeader()->setDefaultSectionSize(42);
    t->horizontalHeader()->setSectionResizeMode(QHeaderView::Stretch);
    t->horizontalHeader()->setDefaultAlignment(Qt::AlignLeft | Qt::AlignVCenter);
    t->setShowGrid(false);
}

ClientsPage::ClientsPage(QWidget *parent)
    : ModulePage(
          {
              Section("Clients", "Clients", "Fiches, coordonnées et catégories de l'atelier.", Icons::People),
              Section("Ajouter", "Fiche client", "Créez ou modifiez la fiche d'un client.", Icons::AddPerson),
              Section("Mensurations", "Fiche de mensurations", "Mesures, taille recommandée et rappel d'essayage.", Icons::Ruler),
              Section("Fidélité && VIP", "Fidélité & VIP", "Score, classement et relance des clients inactifs.", Icons::Star),
              Section("Statistiques", "Statistiques", "Répartition des clients et meilleurs scores.", Icons::Chart),
          },
          parent)
    , ui(new Ui::ClientsPage)
{
    ui->setupUi(this);
    setupIcons();
    setupTables();
    setupCombos();
    ui->dtEssayage->setDateTime(QDateTime::currentDateTime().addDays(2));
    ui->deNaissance->setDate(QDate(2000, 1, 1));
    connect(ui->lineSearch, &QLineEdit::textChanged, this, &ClientsPage::refreshClients);
    connect(ui->comboFiltre, &QComboBox::currentIndexChanged, this, &ClientsPage::refreshClients);
    connect(ui->comboTri, &QComboBox::currentIndexChanged, this, &ClientsPage::refreshClients);
    connect(ui->comboClientMes, &QComboBox::currentIndexChanged, this, &ClientsPage::refreshMesures);
    connect(ui->tableClients, &QTableWidget::cellDoubleClicked, this, &ClientsPage::on_btnModifier_clicked);
    TablePolish::apply(this);
    showPage(0);
}

ClientsPage::~ClientsPage()
{
    delete ui;
}

void ClientsPage::setupIcons()
{
    const QColor gold("#e2cf9f");
    ui->lineSearch->addAction(QIcon(Icons::pixmap(Icons::Search, QColor("#8f8c86"), 16)), QLineEdit::LeadingPosition);
    ui->iconTotal->setPixmap(Icons::pixmap(Icons::People, gold, 18));
    ui->iconVip->setPixmap(Icons::pixmap(Icons::Star, gold, 18));
    ui->iconInactifs->setPixmap(Icons::pixmap(Icons::Clock, gold, 18));
    ui->iconScore->setPixmap(Icons::pixmap(Icons::Chart, gold, 18));
}

void ClientsPage::setupTables()
{
    setupTable(ui->tableClients, { "ID", "Nom", "Mail", "Téléphone", "Naissance", "Mensuration", "Catégorie", "Score" });
    ui->tableClients->horizontalHeader()->setSectionResizeMode(QHeaderView::Interactive);
    const QList<int> widths = { 92, 190, 210, 120, 100, 150, 100, 70 };
    for (int i = 0; i < widths.size(); ++i)
        ui->tableClients->setColumnWidth(i, widths[i]);
    setupTable(ui->tableMesures, { "Date", "Poitrine", "Taille", "Hanches", "Épaules", "Manche", "Hauteur" });
    setupTable(ui->tableFidelite, { "Client", "Commandes", "Montant total", "Score", "Niveau", "Catégorie" });
}

void ClientsPage::setupCombos()
{
    ui->comboFiltre->addItems({ "Toutes les catégories", "Standard", "VIP" });
    ui->comboTri->addItems({ "Nom : A → Z", "Nom : Z → A", "Score fidélité ↓", "Date de naissance", "ID" });
    ui->comboCategorie->addItems({ "Standard", "VIP" });
}

void ClientsPage::reloadClientCombos()
{
    const QList<QPair<int, QString>> clients = Client::listeClients();
    for (QComboBox *cb : { ui->comboClientMes, ui->comboClientCmd }) {
        QSignalBlocker block(cb);
        const int cur = cb->currentData().toInt();
        cb->clear();
        for (const auto &c : clients)
            cb->addItem(c.second, c.first);
        const int idx = cb->findData(cur);
        cb->setCurrentIndex(idx < 0 ? 0 : idx);
    }
}

void ClientsPage::openSection(int index)
{
    if (index == 1)
        startAdd();
    showPage(index);
}

void ClientsPage::search(const QString &text)
{
    ui->lineSearch->setText(text);
    if (!text.isEmpty() && current() != 0)
        showPage(0);
}

QString ClientsPage::searchHint() const
{
    return "Rechercher un client…";
}

QString ClientsPage::help() const
{
    return "Clients : ajouter, modifier (double-clic), supprimer, rechercher, filtrer, trier et exporter en PDF.\n\n"
           "Mensurations : enregistrez les mesures, consultez l'historique et obtenez la taille recommandée. "
           "Le rappel d'essayage s'ouvre dans votre messagerie.\n\n"
           "Fidélité : le score suit les commandes. À partir de 100 points, le client devient VIP. "
           "Les clients sans commande depuis 6 mois peuvent être relancés.";
}

void ClientsPage::setActive(bool active)
{
    if (active && current() != 1)
        showPage(current());
}

void ClientsPage::showPage(int index)
{
    Fx::switchPage(ui->stackedWidget, index);
    announce(index);
    switch (index) {
    case 0: refreshClients();  break;
    case 2: refreshMesures();  break;
    case 3: refreshFidelite(); break;
    case 4: buildCharts();     break;
    default: break;
    }
}

int ClientsPage::currentId(QTableWidget *t) const
{
    const int r = t->currentRow();
    return (r < 0 || !t->item(r, 0)) ? -1 : t->item(r, 0)->data(Qt::UserRole).toInt();
}

void ClientsPage::refreshClients()
{
    const QString categorie = ui->comboFiltre->currentIndex() > 0 ? ui->comboFiltre->currentText() : QString();
    const QList<Client> liste = Client::afficher(ui->lineSearch->text().trimmed(),
                                                 categorie,
                                                 qMax(0, ui->comboTri->currentIndex()));

    QTableWidget *t = ui->tableClients;
    t->setRowCount(0);
    for (const Client &c : liste) {
        const int r = t->rowCount();
        t->insertRow(r);
        fillRow(t, r, c.getID(),
                { QString::number(c.getID()), c.getNom(), c.getMail(), c.getTel(),
                  fr(c.getNaissance()), c.getMensuration(), c.getCategorie(), QString::number(c.getScore()) });
        if (c.getCategorie() == "VIP")
            t->item(r, 6)->setForeground(Gold);
    }
    ui->lblCount->setText(QString("%1 client(s) affiché(s)").arg(t->rowCount()));

    const Client::Stats s = Client::statistiques();
    ui->kpiTotal->setText(QString::number(s.total));
    ui->kpiVip->setText(QString::number(s.vip));
    ui->kpiInactifs->setText(QString::number(s.inactifs));
    ui->kpiScore->setText(QString::number(s.scoreMoyen, 'f', 0));

    reloadClientCombos();
}

void ClientsPage::startAdd()
{
    m_editId = -1;
    ui->lblFormTitle->setText("Ajouter un client");
    ui->labelId->setText("Automatique");
    ui->leNom->clear();
    ui->leMail->clear();
    ui->leTel->clear();
    ui->leMensuration->clear();
    ui->deNaissance->setDate(QDate(2000, 1, 1));
    ui->comboCategorie->setCurrentIndex(0);
}

bool ClientsPage::startEdit(int id)
{
    Client c;
    if (!Client::charger(id, c)) {
        DialogSkin::warn(this, "Erreur",
                              "Impossible de charger le client " + QString::number(id)
                              + "\n" + Client::derniereErreur());
        return false;
    }

    m_editId = id;
    ui->lblFormTitle->setText("Modifier le client");
    ui->labelId->setText(QString::number(id));
    ui->leNom->setText(c.getNom());
    ui->leMail->setText(c.getMail());
    ui->leTel->setText(c.getTel());
    ui->deNaissance->setDate(QDate::fromString(c.getNaissance(), Qt::ISODate));
    ui->leMensuration->setText(c.getMensuration());
    ui->comboCategorie->setCurrentText(c.getCategorie());
    return true;
}

void ClientsPage::on_btnNouveau_clicked()
{
    startAdd();
    showPage(1);
}

void ClientsPage::on_btnModifier_clicked()
{
    const int id = currentId(ui->tableClients);
    if (id <= 0) {
        DialogSkin::info(this, "AUREA", "Sélectionnez d'abord un client dans la liste.");
        return;
    }
    if (startEdit(id))
        showPage(1);
}

void ClientsPage::on_btnAnnuler_clicked()
{
    showPage(0);
}

void ClientsPage::on_btnEnregistrer_clicked()
{
    Client c(m_editId,
             ui->leNom->text().trimmed(),
             ui->leMail->text().trimmed(),
             ui->leTel->text().trimmed(),
             ui->deNaissance->date().toString(Qt::ISODate),
             ui->leMensuration->text().trimmed(),
             ui->comboCategorie->currentText());

    QString erreur;
    if (!c.valider(erreur)) {
        DialogSkin::warn(this, "Contrôle de saisie", erreur);
        return;
    }

    const bool ok = (m_editId < 0) ? c.ajouter() : c.modifier();
    if (!ok) {
        DialogSkin::warn(this, "Erreur base de données", Client::derniereErreur());
        return;
    }

    Fx::toast(this, m_editId < 0 ? "Client ajouté avec succès." : "Client modifié avec succès.");
    m_editId = -1;
    showPage(0);
}

void ClientsPage::on_btnSupprimer_clicked()
{
    const int id = currentId(ui->tableClients);
    if (id <= 0) {
        DialogSkin::info(this, "AUREA", "Sélectionnez d'abord un client dans la liste.");
        return;
    }
    const QString nom = ui->tableClients->item(ui->tableClients->currentRow(), 1)->text();
    if (!DialogSkin::ask(this, "Supprimer", "Supprimer définitivement « " + nom + " » et tout son historique ?", "Supprimer", "Annuler"))
        return;

    if (!Client::supprimer(id)) {
        DialogSkin::warn(this, "Erreur base de données", Client::derniereErreur());
        return;
    }
    refreshClients();
}

void ClientsPage::on_btnVoirMesures_clicked()
{
    const int id = currentId(ui->tableClients);
    if (id <= 0) {
        DialogSkin::info(this, "AUREA", "Sélectionnez d'abord un client dans la liste.");
        return;
    }
    {
        QSignalBlocker b(ui->comboClientMes);
        ui->comboClientMes->setCurrentIndex(ui->comboClientMes->findData(id));
    }
    showPage(2);
}

void ClientsPage::on_btnExportPdf_clicked()
{
    const QString path = QFileDialog::getSaveFileName(this, "Exporter en PDF", "clients_AUREA.pdf", "PDF (*.pdf)");
    if (path.isEmpty()) return;

    QString html = "<h1 style='color:#8a6d2b;'>AUREA — Liste des clients</h1>"
                   "<p>Édité le " + QDate::currentDate().toString("dd/MM/yyyy") + "</p>"
                   "<table border='1' cellspacing='0' cellpadding='5' width='100%'><tr style='background:#e8d5a0;'>";
    QTableWidget *t = ui->tableClients;
    for (int c = 0; c < t->columnCount(); ++c)
        html += "<th>" + t->horizontalHeaderItem(c)->text() + "</th>";
    html += "</tr>";
    for (int r = 0; r < t->rowCount(); ++r) {
        html += "<tr>";
        for (int c = 0; c < t->columnCount(); ++c)
            html += "<td>" + t->item(r, c)->text().toHtmlEscaped() + "</td>";
        html += "</tr>";
    }
    html += "</table>";

    QString error;
    if (!Reports::writePdf(path, html, &error, true)) {
        DialogSkin::warn(this, "AUREA", error);
        return;
    }
    Fx::toast(this, "PDF exporté avec succès.");
}

void ClientsPage::openMail(const QString &to, const QString &subject, const QString &body)
{
    QUrl url;
    url.setScheme("mailto");
    url.setPath(to);
    QUrlQuery q;
    q.addQueryItem("subject", subject);
    q.addQueryItem("body", body);
    url.setQuery(q);
    if (!QDesktopServices::openUrl(url))
        DialogSkin::warn(this, "Mail", "Aucune application de messagerie trouvée.\n\nDestinataire : " + to);
}

void ClientsPage::refreshMesures()
{
    const int id = ui->comboClientMes->currentData().toInt();
    QTableWidget *t = ui->tableMesures;
    t->setRowCount(0);

    bool first = true;
    for (const Client::Mesure &m : Client::mesures(id)) {
        const int r = t->rowCount();
        t->insertRow(r);
        QStringList v = { fr(m.date) };
        for (double val : { m.poitrine, m.taille, m.hanches, m.epaules, m.manche, m.hauteur })
            v << QString::number(val, 'f', 1) + " cm";
        fillRow(t, r, id, v);
        if (first) {
            ui->sbPoitrine->setValue(m.poitrine);
            ui->sbTaille->setValue(m.taille);
            ui->sbHanches->setValue(m.hanches);
            ui->sbEpaules->setValue(m.epaules);
            ui->sbManche->setValue(m.manche);
            ui->sbHauteur->setValue(m.hauteur);
            first = false;
        }
    }
}

void ClientsPage::on_btnAjouterMesure_clicked()
{
    if (ui->comboClientMes->count() == 0) return;
    const int id = ui->comboClientMes->currentData().toInt();

    Client::Mesure m;
    m.poitrine = ui->sbPoitrine->value();
    m.taille = ui->sbTaille->value();
    m.hanches = ui->sbHanches->value();
    m.epaules = ui->sbEpaules->value();
    m.manche = ui->sbManche->value();
    m.hauteur = ui->sbHauteur->value();

    if (!Client::ajouterMesure(id, m)) {
        DialogSkin::warn(this, "Erreur", Client::derniereErreur());
        return;
    }

    refreshMesures();
    Fx::toast(this, "Mesures enregistrées dans l'historique.");
}

void ClientsPage::on_btnTaille_clicked()
{
    if (ui->comboClientMes->count() == 0) return;
    QString detail;
    const QString t = Client::tailleRecommandee(ui->comboClientMes->currentData().toInt(), &detail);
    if (t.isEmpty()) {
        DialogSkin::info(this, "AUREA", detail);
        return;
    }
    DialogSkin::info(this, "Taille recommandée",
                             ui->comboClientMes->currentText() + " : taille " + t + "\n\n" + detail);
}

void ClientsPage::on_btnRappel_clicked()
{
    const int id = ui->comboClientMes->currentData().toInt();
    Client c;
    if (!Client::charger(id, c)) return;

    const QString when = QLocale(QLocale::French).toString(ui->dtEssayage->dateTime(), "dddd d MMMM yyyy 'à' HH:mm");
    openMail(c.getMail(),
             "AUREA — Rappel de votre essayage",
             "Bonjour " + c.getNom() + ",\n\n"
             "Nous vous rappelons votre rendez-vous d'essayage à l'atelier AUREA :\n\n  " + when +
             "\n\nN'hésitez pas à nous contacter pour toute modification.\n\nÀ très bientôt,\nL'équipe AUREA");
}

void ClientsPage::on_btnAjouterCommande_clicked()
{
    if (ui->comboClientCmd->count() == 0) return;
    const int id = ui->comboClientCmd->currentData().toInt();
    if (ui->sbMontant->value() <= 0) {
        DialogSkin::warn(this, "Contrôle de saisie", "Le montant doit être supérieur à 0.");
        return;
    }

    bool nowVip = false;
    if (!Client::ajouterCommande(id, ui->sbMontant->value(), &nowVip)) {
        DialogSkin::warn(this, "Erreur", Client::derniereErreur());
        return;
    }

    refreshFidelite();
    refreshClients();
    if (nowVip)
        DialogSkin::info(this, "Statut VIP",
                                 ui->comboClientCmd->currentText() + " vient de devenir client VIP !");
}

void ClientsPage::refreshFidelite()
{
    QTableWidget *t = ui->tableFidelite;
    t->setRowCount(0);
    for (const Client::LigneFidelite &l : Client::classementFidelite()) {
        const QString level = l.score >= Client::SEUIL_VIP ? "Or" : (l.score >= 50 ? "Argent" : "Bronze");
        const int r = t->rowCount();
        t->insertRow(r);
        fillRow(t, r, l.id,
                { l.nom, QString::number(l.nbCommandes),
                  QString::number(l.montant, 'f', 2) + " DT",
                  QString::number(l.score), level, l.categorie });
        if (l.categorie == "VIP") t->item(r, 5)->setForeground(Gold);
    }
}

void ClientsPage::on_btnRelance_clicked()
{
    const QList<Client::ClientInactif> inactifs = Client::clientsInactifs(6);
    if (inactifs.isEmpty()) {
        DialogSkin::info(this, "AUREA", "Aucun client inactif depuis 6 mois.");
        return;
    }

    QDialog dlg(this);
    dlg.setWindowTitle("Clients inactifs (6 mois)");
    dlg.resize(620, 420);
    auto *lay = new QVBoxLayout(&dlg);
    auto *t = new QTableWidget;
    setupTable(t, { "Client", "Mail", "Dernière commande" });
    for (const auto &c : inactifs) {
        const int r = t->rowCount();
        t->insertRow(r);
        fillRow(t, r, c.id, { c.nom, c.mail, c.derniereCommande.isEmpty() ? "Jamais" : fr(c.derniereCommande) });
    }
    auto *btn = new QPushButton("Envoyer un mail de relance au client sélectionné");
    lay->addWidget(t);
    lay->addWidget(btn);

    connect(btn, &QPushButton::clicked, &dlg, [&] {
        const int r = t->currentRow();
        if (r < 0) {
            DialogSkin::info(&dlg, "AUREA", "Sélectionnez un client dans la liste.");
            return;
        }
        openMail(t->item(r, 1)->text(), "AUREA — Vous nous manquez",
                 "Bonjour " + t->item(r, 0)->text() + ",\n\nCela fait un moment que nous ne vous avons pas vu "
                 "à l'atelier AUREA. Une remise vous attend pour votre prochaine commande.\n\nL'équipe AUREA");
    });
    btn->setProperty("primary", true);
    TablePolish::apply(&dlg);
    DialogSkin::run(dlg);
}

void ClientsPage::styleChart(QChart *chart, const QString &title)
{
    chart->setTitle(title);
    chart->setTitleBrush(QBrush(Gold));
    chart->setBackgroundVisible(false);
    chart->legend()->setLabelColor(Text);
    chart->setAnimationOptions(QChart::SeriesAnimations);
}

void ClientsPage::buildCharts()
{
    while (QLayoutItem *it = ui->chartsLayout->takeAt(0)) {
        delete it->widget();
        delete it;
    }

    auto *pie = new QPieSeries;
    for (const auto &p : Client::repartitionCategories()) {
        QPieSlice *s = pie->append(p.first + " (" + QString::number(p.second) + ")", p.second);
        s->setLabelVisible(true);
        s->setLabelColor(Text);
        s->setBrush(p.first == "VIP" ? Gold : Grey);
    }
    auto *chart1 = new QChart;
    chart1->addSeries(pie);
    styleChart(chart1, "Répartition par catégorie");

    auto *set = new QBarSet("Score");
    set->setColor(Gold);
    QStringList names;
    for (const auto &p : Client::topScores(5)) {
        names << p.first.split(' ').first();
        *set << p.second;
    }
    auto *bars = new QBarSeries;
    bars->append(set);
    auto *chart2 = new QChart;
    chart2->addSeries(bars);
    styleChart(chart2, "Top 5 — score de fidélité");

    auto *axisX = new QBarCategoryAxis;
    axisX->append(names);
    axisX->setLabelsColor(Text);
    auto *axisY = new QValueAxis;
    axisY->setLabelFormat("%d");
    axisY->setLabelsColor(Text);
    axisY->setGridLineColor(QColor("#323236"));
    axisX->setGridLineVisible(false);
    axisX->setLinePenColor(Grey);
    axisY->setLineVisible(false);
    chart2->addAxis(axisX, Qt::AlignBottom);
    chart2->addAxis(axisY, Qt::AlignLeft);
    bars->attachAxis(axisX);
    bars->attachAxis(axisY);

    for (QChart *c : { chart1, chart2 }) {
        auto *view = new QChartView(c);
        view->setRenderHint(QPainter::Antialiasing);
        view->setStyleSheet("background: transparent; border: none;");
        ui->chartsLayout->addWidget(view);
    }
}
