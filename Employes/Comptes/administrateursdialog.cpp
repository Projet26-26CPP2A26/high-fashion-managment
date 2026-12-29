#include "administrateursdialog.h"
#include "api.h"
#include "appels.h"
#include "comptedialog.h"
#include "dialogskin.h"
#include "motdepassedialog.h"
#include <QHBoxLayout>
#include <QLabel>
#include <QLineEdit>
#include <QListWidget>
#include <QPushButton>
#include <QVBoxLayout>

AdministrateursDialog::AdministrateursDialog(QWidget *parent)
    : QDialog(parent)
{
    setWindowTitle(QStringLiteral("Comptes administrateurs"));
    setMinimumWidth(620);
    auto *boite = new QVBoxLayout(this);
    boite->setSpacing(14);
    auto *titre = new QLabel(windowTitle());
    titre->setProperty("section", true);
    auto *mien = new QPushButton(QStringLiteral("Changer mon mot de passe"));
    auto *haut = new QHBoxLayout;
    haut->addWidget(titre);
    haut->addStretch();
    haut->addWidget(mien);
    boite->addLayout(haut);
    m_liste = new QListWidget;
    m_liste->setFixedHeight(150);
    boite->addWidget(m_liste);
    m_reinitialiser = new QPushButton(QStringLiteral("Nouveau mot de passe"));
    m_activer = new QPushButton(QStringLiteral("Désactiver"));
    auto *actions = new QHBoxLayout;
    actions->addWidget(m_reinitialiser);
    actions->addWidget(m_activer);
    actions->addStretch();
    boite->addLayout(actions);
    m_identifiant = new QLineEdit;
    m_identifiant->setMaxLength(60);
    m_identifiant->setPlaceholderText(QStringLiteral("Identifiant du nouvel administrateur"));
    m_ajouter = new QPushButton(QStringLiteral("Ajouter"));
    m_ajouter->setProperty("primary", true);
    auto *ajout = new QHBoxLayout;
    ajout->addWidget(m_identifiant, 1);
    ajout->addWidget(m_ajouter);
    boite->addLayout(ajout);
    m_motDePasse = new SecretLabel;
    boite->addWidget(m_motDePasse);
    m_erreur = new QLabel;
    m_erreur->setWordWrap(true);
    m_erreur->setStyleSheet("color:#f0b9bb");
    boite->addWidget(m_erreur);
    auto *fermer = new QPushButton(QStringLiteral("Fermer"));
    boite->addWidget(fermer, 0, Qt::AlignRight);

    connect(fermer, &QPushButton::clicked, this, &QDialog::accept);
    connect(mien, &QPushButton::clicked, this, [this] {
        MotDePasseDialog::changer(this);
    });
    connect(m_liste, &QListWidget::currentRowChanged, this, &AdministrateursDialog::choisir);
    connect(m_ajouter, &QPushButton::clicked, this, [this] {
        const QString identifiant = m_identifiant->text().trimmed();
        if (!identifiant.isEmpty()
            && DialogSkin::ask(this, windowTitle(),
                QStringLiteral("« %1 » pourra tout voir et tout modifier dans AUREA. Continuer ?").arg(identifiant))) {
            executer("comptes.creer", {{"employe", 0}, {"identifiant", identifiant}, {"role", "ADMIN"}});
        }
    });
    connect(m_reinitialiser, &QPushButton::clicked, this, [this] {
        const QJsonValue compte = m_comptes.at(m_liste->currentRow());
        if (DialogSkin::ask(this, windowTitle(),
                QStringLiteral("L'ancien mot de passe ne fonctionnera plus et la personne sera déconnectée. Continuer ?"))) {
            executer("comptes.reinitialiser", {{"compte", compte["compte"]}});
        }
    });
    connect(m_activer, &QPushButton::clicked, this, [this] {
        const QJsonValue compte = m_comptes.at(m_liste->currentRow());
        executer("comptes.activer", {{"compte", compte["compte"]}, {"actif", !compte["actif"].toBool()}});
    });
    relire();
}

void AdministrateursDialog::relire()
{
    QString erreur;
    const int choisi = m_comptes.at(m_liste->currentRow())["compte"].toInt();
    const QJsonArray tous = Appels::liste("comptes.liste", {"comptes"}, &erreur);
    m_comptes = {};
    m_liste->clear();
    int ligne = 0;
    for (const QJsonValue &v : tous) {
        if (v["role"].toString() != QLatin1String("ADMIN")) {
            continue;
        }
        if (v["compte"].toInt() == choisi) {
            ligne = int(m_comptes.size());
        }
        m_comptes.append(v);
        m_liste->addItem(v["identifiant"].toString()
            + (v["moi"].toBool()               ? QStringLiteral("  ·  vous")
                    : !v["actif"].toBool()     ? QStringLiteral("  ·  désactivé")
                    : v["temporaire"].toBool() ? QStringLiteral("  ·  mot de passe temporaire à changer")
                                               : QString()));
    }
    m_liste->setCurrentRow(ligne);
    m_erreur->setText(erreur);
    choisir();
}

void AdministrateursDialog::choisir()
{
    const QJsonValue compte = m_comptes.at(m_liste->currentRow());
    const bool autre = compte.isObject() && !compte["moi"].toBool(), actif = compte["actif"].toBool();
    m_reinitialiser->setVisible(autre && actif);
    m_activer->setVisible(autre);
    m_activer->setText(actif || !autre ? QStringLiteral("Désactiver") : QStringLiteral("Réactiver"));
}

void AdministrateursDialog::executer(const QString &operation, const QJsonObject &args)
{
    m_motDePasse->hide();
    setEnabled(false);
    Api::instance().appelerAsync(operation, args, this, [this, operation](const Reponse &r) {
        setEnabled(true);
        relire();
        if (!r.ok) {
            m_erreur->setText(r.message);
        } else if (operation != QLatin1String("comptes.activer")) {
            m_identifiant->clear();
            m_motDePasse->montrer(r.donnees["motdepasse"].toString());
        }
        DialogSkin::refit(*this);
    });
}
