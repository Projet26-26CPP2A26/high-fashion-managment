#include "evolutiondialog.h"
#include "clientspage.h"
#include "polish.h"
#include <QDate>
#include <QHeaderView>
#include <QLabel>
#include <QPushButton>
#include <QTableWidget>
#include <QVBoxLayout>
#include <QtCharts/QBarCategoryAxis>
#include <QtCharts/QChart>
#include <QtCharts/QChartView>
#include <QtCharts/QLineSeries>
#include <QtCharts/QValueAxis>

EvolutionDialog::EvolutionDialog(QWidget *parent, int clientId, const QString &nom, const Client::Evolution &evolution)
    : QDialog(parent)
{
    static const QStringList niveaux = { "Aucune retouche nécessaire", "Retouche légère", "Retouche importante" };
    static const QStringList couleurs = { "#7fc18a", "#e0b060", "#e58a8a" };

    setWindowTitle("Évolution morphologique · " + nom);
    setMinimumSize(1000, 470);
    auto *titre = new QLabel("Évolution de " + nom);
    titre->setProperty("section", true);
    auto *verdict = new QLabel("<b style='color:" + couleurs[evolution.niveau] + ";'>" + niveaux[evolution.niveau]
                               + "</b><br>" + evolution.conseil);
    verdict->setWordWrap(true);
    auto *fermer = new QPushButton("Fermer");
    fermer->setProperty("primary", true);
    connect(fermer, &QPushButton::clicked, this, &QDialog::accept);

    auto *page = new QVBoxLayout(this);
    page->setContentsMargins(28, 24, 28, 24);
    page->setSpacing(14);
    page->addWidget(titre);
    page->addWidget(verdict);
    auto *contenu = new QHBoxLayout;
    contenu->setSpacing(18);
    QTableWidget *table = tableau(evolution);
    contenu->addWidget(table);
    contenu->addWidget(courbe(clientId), 1);
    page->addLayout(contenu, 1);
    page->addWidget(fermer, 0, Qt::AlignRight);
    TablePolish::apply(this);
    table->verticalHeader()->setDefaultSectionSize(38);
}

QTableWidget *EvolutionDialog::tableau(const Client::Evolution &evolution) const
{
    auto *t = new QTableWidget;
    ClientsPage::setupTable(t, { "Mesure", ClientsPage::fr(evolution.avant.date), ClientsPage::fr(evolution.apres.date),
                                 "Écart", "Retouche à faire" });
    const QStringList noms = Client::nomsMesures();
    const QList<double> avant = evolution.avant.valeurs(), apres = evolution.apres.valeurs();
    t->setRowCount(noms.size());
    for (int i = 0; i < noms.size(); ++i) {
        const double ecart = evolution.ecarts[i];
        const QString retouche = evolution.retouches[i];
        ClientsPage::fillRow(t, i, i, { noms[i], ClientsPage::cm(avant[i]), ClientsPage::cm(apres[i]),
                                        (ecart > 0 ? "+" : "") + ClientsPage::cm(ecart),
                                        retouche.isEmpty() ? QString("—") : retouche });
        if (!retouche.isEmpty())
            for (int colonne : { 3, 4 })
                t->item(i, colonne)->setForeground(QColor("#e58a8a"));
    }
    t->horizontalHeader()->setSectionResizeMode(QHeaderView::Interactive);
    const QList<int> largeurs = { 86, 96, 96, 78, 188 };
    for (int i = 0; i < largeurs.size(); ++i)
        t->setColumnWidth(i, largeurs[i]);
    t->setFixedWidth(548);
    return t;
}

QChartView *EvolutionDialog::courbe(int clientId) const
{
    const QList<Client::Mesure> historique = Client::mesures(clientId);
    const QStringList noms = Client::nomsMesures();
    const QList<QColor> couleurs = { ClientsPage::Gold, QColor("#9aa5b1"), QColor("#c97b63") };
    QStringList dates;
    QList<QLineSeries *> lignes;
    double bas = 300, haut = 0;
    for (int i = 0; i < couleurs.size(); ++i) {
        auto *ligne = new QLineSeries;
        ligne->setName(noms[i]);
        ligne->setPen(QPen(couleurs[i], 3));
        ligne->setPointsVisible(true);
        lignes << ligne;
    }
    for (int i = historique.size() - 1; i >= 0; --i) {
        for (int j = 0; j < lignes.size(); ++j) {
            const double valeur = historique[i].valeurs()[j];
            lignes[j]->append(dates.size(), valeur);
            bas = qMin(bas, valeur);
            haut = qMax(haut, valeur);
        }
        QString jour = QDate::fromString(historique[i].date, Qt::ISODate).toString("dd/MM/yy");
        while (dates.contains(jour))
            jour += " ";
        dates << jour;
    }

    auto *axeX = new QBarCategoryAxis;
    axeX->append(dates);
    axeX->setLabelsColor(ClientsPage::Text);
    axeX->setGridLineVisible(false);
    axeX->setLinePenColor(ClientsPage::Grey);
    auto *axeY = new QValueAxis;
    axeY->setRange(bas - 5, haut + 5);
    axeY->setLabelFormat("%d");
    axeY->setLabelsColor(ClientsPage::Text);
    axeY->setGridLineColor(QColor("#323236"));
    axeY->setLineVisible(false);

    auto *graphique = new QChart;
    ClientsPage::styleChart(graphique, "Historique des mensurations (cm)");
    graphique->addAxis(axeX, Qt::AlignBottom);
    graphique->addAxis(axeY, Qt::AlignLeft);
    for (QLineSeries *ligne : lignes) {
        graphique->addSeries(ligne);
        ligne->attachAxis(axeX);
        ligne->attachAxis(axeY);
    }
    axeY->applyNiceNumbers();
    auto *vue = new QChartView(graphique);
    vue->setRenderHint(QPainter::Antialiasing);
    vue->setStyleSheet("background: transparent; border: none;");
    return vue;
}
