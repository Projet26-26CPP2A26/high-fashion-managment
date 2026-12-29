#include "orderdialog.h"
#include "dialogskin.h"
#include <QComboBox>
#include <QDateEdit>
#include <QDialog>
#include <QDialogButtonBox>
#include <QDoubleSpinBox>
#include <QFormLayout>
#include <QInputDialog>
#include <QLabel>
#include <QLineEdit>
#include <QPushButton>
#include <QRegularExpression>
#include <QVBoxLayout>

int OrderDialog::nouveauClient(QWidget *parent, const QVector<AtelierClient> &existants, QString *nomOut)
{
    bool ok = false;
    const QString nom = QInputDialog::getText(parent, QStringLiteral("Nouveau client"),
                                              QStringLiteral("Nom complet du client :"),
                                              QLineEdit::Normal, QString(), &ok).trimmed();
    if (!ok) return -1;
    if (nom.length() < 2 || !nom.contains(QRegularExpression(QStringLiteral("\\p{L}")))) {
        DialogSkin::warn(parent, QStringLiteral("AUREA"),
                             QStringLiteral("Le nom doit contenir au moins 2 caractères, dont des lettres."));
        return -1;
    }
    for (const AtelierClient &cl : existants)
        if (cl.nom().compare(nom, Qt::CaseInsensitive) == 0) {
            if (nomOut) *nomOut = cl.nom();
            return cl.id();
        }
    bool okMail = false;
    const QString mail = QInputDialog::getText(parent, QStringLiteral("Nouveau client"),
                                               QStringLiteral("Adresse e-mail (facultatif) :"),
                                               QLineEdit::Normal, QString(), &okMail).trimmed();
    if (!okMail) return -1;
    if (!mail.isEmpty() && (!mail.contains('@') || !mail.contains('.'))) {
        DialogSkin::warn(parent, QStringLiteral("AUREA"), QStringLiteral("Adresse e-mail invalide."));
        return -1;
    }
    const int id = AtelierClient::creer(nom, mail);
    if (id < 0) {
        DialogSkin::warn(parent, QStringLiteral("AUREA"),
                             QStringLiteral("Impossible d'ajouter le client :\n") + AtelierClient::derniereErreur());
        return -1;
    }
    if (nomOut) *nomOut = nom;
    return id;
}

bool OrderDialog::ouvrir(QWidget *parent, const QString &title, AtelierOrder &c, const QVector<AtelierClient> &clients)
{
    if (!c.date().isValid()) c.setDate(Horloge::aujourdhui());
    if (!c.livraison().isValid()) c.setLivraison(c.date().addDays(21));

    QDialog dlg(parent);
    dlg.setWindowTitle(title);
    dlg.setMinimumWidth(480);

    auto *client = new QComboBox;
    for (const AtelierClient &cl : clients)
        client->addItem(QStringLiteral("C%1 · %2%3").arg(cl.id(), 3, 10, QChar('0')).arg(cl.nom(), cl.vip() ? QStringLiteral("  ★ VIP") : QString()),
                        cl.id());
    const int ci = client->findData(c.clientId());
    if (ci >= 0) client->setCurrentIndex(ci);

    auto *modele = new QLineEdit(c.modele());
    modele->setPlaceholderText(QStringLiteral("Ex. Robe de soirée drapée"));
    modele->setMaxLength(60);

    auto *montant = new QDoubleSpinBox;
    montant->setRange(0, 1000000);
    montant->setDecimals(2);
    montant->setSuffix(QStringLiteral(" DT"));
    montant->setValue(c.montant());

    auto *acompte = new QDoubleSpinBox;
    acompte->setRange(0, 1000000);
    acompte->setDecimals(2);
    acompte->setSuffix(QStringLiteral(" DT"));
    acompte->setValue(c.acompte());

    auto *date = new QDateEdit(c.date());
    date->setCalendarPopup(true);
    date->setDisplayFormat(QStringLiteral("dd/MM/yyyy"));
    auto *livraison = new QDateEdit(c.livraison());
    livraison->setCalendarPopup(true);
    livraison->setDisplayFormat(QStringLiteral("dd/MM/yyyy"));

    auto *statut = new QComboBox;
    statut->addItems(AtelierOrder::statuts());
    statut->setCurrentText(c.statut());

    auto *error = new QLabel;
    error->setStyleSheet(QStringLiteral("color:#d98b8b;"));
    error->setWordWrap(true);

    auto *form = new QFormLayout;
    form->setVerticalSpacing(12);
    form->setHorizontalSpacing(16);
    auto *newClient = new QPushButton(QStringLiteral("+ Nouveau client"));
    newClient->setCursor(Qt::PointingHandCursor);
    auto *clientRow = new QHBoxLayout;
    clientRow->addWidget(client, 1);
    clientRow->addWidget(newClient);
    form->addRow(QStringLiteral("Client"), clientRow);
    form->addRow(QStringLiteral("Modèle"), modele);
    form->addRow(QStringLiteral("Montant"), montant);
    form->addRow(QStringLiteral("Acompte"), acompte);
    form->addRow(QStringLiteral("Date de commande"), date);
    form->addRow(QStringLiteral("Date de livraison"), livraison);
    form->addRow(QStringLiteral("Statut"), statut);

    auto *box = new QDialogButtonBox(QDialogButtonBox::Ok | QDialogButtonBox::Cancel);
    box->button(QDialogButtonBox::Ok)->setProperty("primary", true);
    box->button(QDialogButtonBox::Ok)->setText(QStringLiteral("Enregistrer"));
    box->button(QDialogButtonBox::Cancel)->setText(QStringLiteral("Annuler"));

    auto *lay = new QVBoxLayout(&dlg);
    lay->setContentsMargins(22, 22, 22, 18);
    lay->setSpacing(14);
    lay->addLayout(form);
    lay->addWidget(error);
    lay->addWidget(box);

    QObject::connect(newClient, &QPushButton::clicked, &dlg, [&]() {
        QString nom;
        const int id = OrderDialog::nouveauClient(&dlg, clients, &nom);
        if (id < 0) return;
        int i = client->findData(id);
        if (i < 0) {
            client->addItem(QStringLiteral("C%1 · %2").arg(id, 3, 10, QChar('0')).arg(nom), id);
            i = client->count() - 1;
        }
        client->setCurrentIndex(i);
        error->clear();
    });
    QObject::connect(box, &QDialogButtonBox::rejected, &dlg, &QDialog::reject);
    QObject::connect(box, &QDialogButtonBox::accepted, &dlg, [&]() {
        const QString m = modele->text().trimmed();

        if (client->currentIndex() < 0) {
            error->setText(QStringLiteral("Choisissez un client."));
            client->setFocus();
            return;
        }
        if (m.isEmpty()) {
            error->setText(QStringLiteral("Le modèle est obligatoire."));
            modele->setFocus();
            return;
        }
        if (m.length() < 3) {
            error->setText(QStringLiteral("Le modèle doit contenir au moins 3 caractères."));
            modele->setFocus();
            return;
        }
        if (!m.contains(QRegularExpression(QStringLiteral("\\p{L}")))) {
            error->setText(QStringLiteral("Le modèle doit contenir des lettres."));
            modele->setFocus();
            return;
        }
        if (montant->value() <= 0) {
            error->setText(QStringLiteral("Le montant doit être supérieur à 0."));
            montant->setFocus();
            return;
        }
        if (acompte->value() < 0 || acompte->value() > montant->value()) {
            error->setText(QStringLiteral("L'acompte doit être compris entre 0 et le montant."));
            acompte->setFocus();
            return;
        }
        if (livraison->date() < date->date()) {
            error->setText(QStringLiteral("La date de livraison doit être après la date de commande."));
            livraison->setFocus();
            return;
        }
        if (statut->currentIndex() < 0) {
            error->setText(QStringLiteral("Choisissez un statut."));
            statut->setFocus();
            return;
        }
        error->clear();
        dlg.accept();
    });

    if (DialogSkin::run(dlg) != QDialog::Accepted) return false;
    c.setClientId(client->currentData().toInt());
    c.setModele(modele->text().trimmed());
    c.setMontant(montant->value());
    c.setAcompte(acompte->value());
    c.setDate(date->date());
    c.setLivraison(livraison->date());
    c.setStatut(statut->currentText());
    return true;
}
