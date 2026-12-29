#include "motdepassedialog.h"
#include "api.h"
#include "dialogskin.h"
#include "UiAnimations.h"
#include <QDialogButtonBox>
#include <QFormLayout>
#include <QLabel>
#include <QLineEdit>
#include <QPushButton>
#include <QVBoxLayout>

MotDePasseDialog::MotDePasseDialog(const QString &ancien, QWidget *parent, bool temporaire)
    : QDialog(parent)
    , m_ancien(ancien)
{
    setWindowTitle(temporaire ? QStringLiteral("Choisissez votre mot de passe") : QStringLiteral("Changer mon mot de passe"));
    setMinimumWidth(460);
    auto *boite = new QVBoxLayout(this);
    boite->setSpacing(14);
    auto *titre = new QLabel(windowTitle());
    titre->setProperty("section", true);
    boite->addWidget(titre);
    auto *texte = new QLabel(temporaire
            ? QStringLiteral("Votre mot de passe actuel est temporaire. Choisissez le vôtre : lui seul fonctionnera ensuite.")
            : QStringLiteral("10 caractères au moins. Vos sessions ouvertes sur d'autres PC seront fermées."));
    texte->setWordWrap(true);
    boite->addWidget(texte);
    auto *formulaire = new QFormLayout;
    formulaire->setVerticalSpacing(12);
    const auto champ = [formulaire](const QString &nom) {
        auto *ligne = new QLineEdit;
        ligne->setEchoMode(QLineEdit::Password);
        ligne->setMaxLength(128);
        formulaire->addRow(nom, ligne);
        return ligne;
    };
    if (ancien.isEmpty()) {
        m_actuel = champ(temporaire ? QStringLiteral("Mot de passe temporaire") : QStringLiteral("Mot de passe actuel"));
    }
    m_nouveau = champ(QStringLiteral("Nouveau mot de passe"));
    m_encore = champ(QStringLiteral("Encore une fois"));
    boite->addLayout(formulaire);
    m_erreur = new QLabel;
    m_erreur->setWordWrap(true);
    m_erreur->setStyleSheet("color:#f0b9bb");
    boite->addWidget(m_erreur);
    auto *boutons = new QDialogButtonBox(QDialogButtonBox::Save | QDialogButtonBox::Cancel);
    m_valider = boutons->button(QDialogButtonBox::Save);
    m_valider->setText(QStringLiteral("Enregistrer"));
    m_valider->setProperty("primary", true);
    boutons->button(QDialogButtonBox::Cancel)->setText(QStringLiteral("Annuler"));
    boite->addWidget(boutons);
    connect(boutons, &QDialogButtonBox::rejected, this, &QDialog::reject);
    connect(boutons, &QDialogButtonBox::accepted, this, &MotDePasseDialog::enregistrer);
}

void MotDePasseDialog::changer(QWidget *parent)
{
    MotDePasseDialog dialog(QString(), parent, false);
    if (DialogSkin::run(dialog) == QDialog::Accepted) {
        Fx::toast(parent->window(), QStringLiteral("Mot de passe changé"));
    }
}

void MotDePasseDialog::enregistrer()
{
    if (m_nouveau->text() != m_encore->text()) {
        m_erreur->setText(QStringLiteral("Les deux saisies sont différentes."));
        DialogSkin::refit(*this);
        return;
    }
    m_valider->setEnabled(false);
    const QString ancien = m_actuel ? m_actuel->text() : m_ancien;
    Api::instance().appelerAsync("connexion.changer", {{"ancien", ancien}, {"nouveau", m_nouveau->text()}}, this,
        [this](const Reponse &r) {
            m_valider->setEnabled(true);
            if (r.ok) {
                accept();
            } else {
                m_erreur->setText(r.message);
                DialogSkin::refit(*this);
            }
        });
}
