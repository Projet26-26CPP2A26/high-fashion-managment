#include "horloge.h"
#include "mesuredialog.h"
#include <QDateEdit>
#include <QDialogButtonBox>
#include <QDoubleSpinBox>
#include <QFormLayout>
#include <QLabel>
#include <QPushButton>
#include <QVBoxLayout>

MesureDialog::MesureDialog(QWidget *parent, const Client::Mesure &m) : QDialog(parent), mesure(m)
{
    setWindowTitle("Modifier la prise de mesures");
    setMinimumWidth(420);
    auto *titre = new QLabel(windowTitle());
    titre->setProperty("section", true);
    date = new QDateEdit(QDate::fromString(m.date.left(10), Qt::ISODate));
    date->setCalendarPopup(true);
    date->setDisplayFormat("dd/MM/yyyy");
    date->setMaximumDate(Horloge::aujourdhui());

    auto *form = new QFormLayout;
    form->setVerticalSpacing(12);
    form->addRow("Date", date);
    const QStringList noms = Client::nomsMesures();
    const QList<double> valeurs = m.valeurs();
    for (int i = 0; i < noms.size(); ++i) {
        auto *champ = new QDoubleSpinBox;
        champ->setRange(0, 300);
        champ->setDecimals(1);
        champ->setSuffix(" cm");
        champ->setButtonSymbols(QAbstractSpinBox::NoButtons);
        champ->setValue(valeurs[i]);
        champs << champ;
        form->addRow(noms[i], champ);
    }

    auto *boutons = new QDialogButtonBox(QDialogButtonBox::Ok | QDialogButtonBox::Cancel);
    boutons->button(QDialogButtonBox::Ok)->setText("Enregistrer");
    boutons->button(QDialogButtonBox::Ok)->setProperty("primary", true);
    boutons->button(QDialogButtonBox::Cancel)->setText("Annuler");
    connect(boutons, &QDialogButtonBox::accepted, this, &QDialog::accept);
    connect(boutons, &QDialogButtonBox::rejected, this, &QDialog::reject);

    auto *page = new QVBoxLayout(this);
    page->setContentsMargins(28, 24, 28, 24);
    page->setSpacing(18);
    page->addWidget(titre);
    page->addLayout(form);
    page->addWidget(boutons);
}

Client::Mesure MesureDialog::resultat() const
{
    Client::Mesure m = mesure;
    m.date = date->date().toString(Qt::ISODate);
    m.poitrine = champs[0]->value();
    m.taille = champs[1]->value();
    m.hanches = champs[2]->value();
    m.epaules = champs[3]->value();
    m.manche = champs[4]->value();
    m.hauteur = champs[5]->value();
    return m;
}
