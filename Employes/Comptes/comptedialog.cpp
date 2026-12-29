#include "comptedialog.h"
#include "api.h"
#include "appels.h"
#include "badgeservice.h"
#include "dialogskin.h"
#include "employee.h"
#include <QFormLayout>
#include <QHBoxLayout>
#include <QLabel>
#include <QLineEdit>
#include <QPushButton>
#include <QRegularExpression>
#include <QVBoxLayout>

namespace {
QString proposer(const QString &nom)
{
    QString identifiant = BadgeService::plain(nom, 60).toLower();
    identifiant.replace(QRegularExpression(QStringLiteral("[^a-z0-9]+")), QStringLiteral("."));
    static const QRegularExpression bords(QStringLiteral("^\\.+|\\.+$"));
    return identifiant.remove(bords);
}
}

SecretLabel::SecretLabel()
{
    setTextFormat(Qt::RichText);
    setWordWrap(true);
    setTextInteractionFlags(Qt::TextSelectableByMouse);
    setStyleSheet("background:#2e2a1f;border:1px solid #c9b27c;border-radius:10px;padding:12px;color:#f7ecd0;");
    hide();
}

void SecretLabel::montrer(const QString &secret)
{
    // Vide : la première réponse du serveur s'est perdue, et il ne garde jamais un mot de passe.
    setText(secret.isEmpty()
            ? QStringLiteral("C'est fait, mais le mot de passe temporaire s'est perdu avec la connexion. Cliquez sur "
                             "« Nouveau mot de passe » pour en obtenir un autre.")
            : QStringLiteral("Mot de passe temporaire : <b style='font-size:14pt'>%1</b><br>Notez-le maintenant : il ne "
                             "sera plus affiché. Il devra être changé à la première connexion.")
                  .arg(secret.toHtmlEscaped()));
    show();
}

CompteDialog::CompteDialog(const Employee &employe, QWidget *parent)
    : QDialog(parent)
    , m_employe(employe.id())
{
    setWindowTitle(QStringLiteral("Compte d'accès"));
    setMinimumWidth(620);
    auto *boite = new QVBoxLayout(this);
    boite->setSpacing(14);
    auto *titre = new QLabel(windowTitle());
    titre->setProperty("section", true);
    boite->addWidget(titre);
    auto *formulaire = new QFormLayout;
    formulaire->setVerticalSpacing(12);
    formulaire->addRow(QStringLiteral("Employé"), new QLabel(employe.name()));
    m_identifiant = new QLineEdit(proposer(employe.name()));
    m_identifiant->setMaxLength(60);
    formulaire->addRow(QStringLiteral("Identifiant"), m_identifiant);
    m_etat = new QLabel;
    formulaire->addRow(QStringLiteral("État"), m_etat);
    boite->addLayout(formulaire);
    m_motDePasse = new SecretLabel;
    boite->addWidget(m_motDePasse);
    m_erreur = new QLabel;
    m_erreur->setWordWrap(true);
    m_erreur->setStyleSheet("color:#f0b9bb");
    boite->addWidget(m_erreur);

    m_creer = new QPushButton(QStringLiteral("Créer le compte"));
    m_creer->setProperty("primary", true);
    m_reinitialiser = new QPushButton(QStringLiteral("Nouveau mot de passe"));
    m_activer = new QPushButton;
    auto *fermer = new QPushButton(QStringLiteral("Fermer"));
    auto *boutons = new QHBoxLayout;
    boutons->addWidget(m_reinitialiser);
    boutons->addWidget(m_activer);
    boutons->addWidget(m_creer);
    boutons->addStretch();
    boutons->addWidget(fermer);
    boite->addLayout(boutons);

    connect(fermer, &QPushButton::clicked, this, &QDialog::accept);
    connect(m_creer, &QPushButton::clicked, this, [this] {
        executer("comptes.creer", {{"employe", m_employe}, {"identifiant", m_identifiant->text()}, {"role", "EMPLOYE"}});
    });
    connect(m_reinitialiser, &QPushButton::clicked, this, [this] {
        if (DialogSkin::ask(this, windowTitle(),
                QStringLiteral("L'ancien mot de passe ne fonctionnera plus et la personne sera déconnectée. Continuer ?"))) {
            executer("comptes.reinitialiser", {{"compte", m_compte.value("compte")}});
        }
    });
    connect(m_activer, &QPushButton::clicked, this, [this] {
        executer("comptes.activer",
            {{"compte", m_compte.value("compte")}, {"actif", !m_compte.value("actif").toBool()}});
    });
    relire();
}

void CompteDialog::relire()
{
    QString erreur;
    const QJsonArray comptes = Appels::liste("comptes.liste", {"comptes"}, &erreur);
    m_compte = {};
    for (const QJsonValue &v : comptes) {
        if (v["employe"].toInt() == m_employe) {
            m_compte = v.toObject();
        }
    }
    const bool existe = !m_compte.isEmpty(), actif = m_compte.value("actif").toBool();
    if (existe) {
        m_identifiant->setText(m_compte.value("identifiant").toString());
    }
    m_identifiant->setReadOnly(existe);
    m_etat->setText(!erreur.isEmpty() ? QStringLiteral("Inconnu")
            : !existe                 ? QStringLiteral("Aucun compte")
            : !actif                  ? QStringLiteral("Désactivé")
            : m_compte.value("temporaire").toBool()
            ? QStringLiteral("Actif, mot de passe temporaire à changer")
            : QStringLiteral("Actif"));
    m_erreur->setText(erreur);
    m_creer->setVisible(!existe && erreur.isEmpty());
    m_reinitialiser->setVisible(existe && actif);
    m_activer->setVisible(existe);
    m_activer->setText(actif ? QStringLiteral("Désactiver") : QStringLiteral("Réactiver"));
}

void CompteDialog::executer(const QString &operation, const QJsonObject &args)
{
    m_motDePasse->hide();
    setEnabled(false);
    Api::instance().appelerAsync(operation, args, this, [this, donneSecret = operation != QLatin1String("comptes.activer")](const Reponse &r) {
        setEnabled(true);
        relire();
        if (!r.ok) {
            m_erreur->setText(r.message);
            DialogSkin::refit(*this);
            return;
        }
        if (donneSecret) {
            m_motDePasse->montrer(r.donnees["motdepasse"].toString());
        }
        DialogSkin::refit(*this);
    });
}
