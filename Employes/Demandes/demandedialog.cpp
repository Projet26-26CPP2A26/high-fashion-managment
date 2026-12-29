#include "demandedialog.h"
#include "api.h"
#include "demande.h"
#include "horloge.h"
#include <QComboBox>
#include <QDateEdit>
#include <QHBoxLayout>
#include <QLabel>
#include <QListWidget>
#include <QPlainTextEdit>
#include <QPushButton>
#include <QVBoxLayout>

DemandeDialog::DemandeDialog(QWidget *parent)
    : QDialog(parent)
{
    setWindowTitle(QStringLiteral("Mes demandes"));
    setMinimumSize(620, 560);
    auto *boite = new QVBoxLayout(this);
    boite->setSpacing(12);
    auto *entete = new QLabel(windowTitle());
    entete->setProperty("section", true);
    boite->addWidget(entete);
    m_type = new QComboBox;
    m_type->addItem(QStringLiteral("Congé"), "CONGE");
    m_type->addItem(QStringLiteral("Correction de mes heures"), "HEURES");
    m_type->addItem(QStringLiteral("Nouvelle tâche"), "TACHE");
    const auto date = [] {
        auto *champ = new QDateEdit(Horloge::aujourdhui());
        champ->setCalendarPopup(true);
        champ->setDisplayFormat("dd/MM/yyyy");
        return champ;
    };
    m_du = date();
    m_au = date();
    m_nomDu = new QLabel;
    m_nomAu = new QLabel(QStringLiteral("au"));
    auto *ligne = new QHBoxLayout;
    ligne->setSpacing(10);
    ligne->addWidget(m_type, 1);
    ligne->addWidget(m_nomDu);
    ligne->addWidget(m_du);
    ligne->addWidget(m_nomAu);
    ligne->addWidget(m_au);
    boite->addLayout(ligne);
    m_motif = new QPlainTextEdit;
    m_motif->setFixedHeight(80);
    boite->addWidget(m_motif);
    m_envoyer = new QPushButton(QStringLiteral("Envoyer la demande"));
    m_envoyer->setProperty("primary", true);
    m_message = new QLabel;
    m_message->setWordWrap(true);
    auto *envoi = new QHBoxLayout;
    envoi->addWidget(m_message, 1);
    envoi->addWidget(m_envoyer);
    boite->addLayout(envoi);
    auto *titre = new QLabel(QStringLiteral("Demandes envoyées"));
    titre->setProperty("section", true);
    boite->addWidget(titre);
    m_liste = new QListWidget;
    m_liste->setWordWrap(true);
    m_liste->setSelectionMode(QAbstractItemView::NoSelection);
    m_liste->setFocusPolicy(Qt::NoFocus);
    boite->addWidget(m_liste, 1);
    auto *fermer = new QPushButton(QStringLiteral("Fermer"));
    boite->addWidget(fermer, 0, Qt::AlignRight);

    connect(fermer, &QPushButton::clicked, this, &QDialog::accept);
    connect(m_envoyer, &QPushButton::clicked, this, &DemandeDialog::envoyer);
    connect(m_type, &QComboBox::currentIndexChanged, this, &DemandeDialog::adapter);
    connect(m_du, &QDateEdit::dateChanged, this, [this](const QDate &jour) {
        if (m_au->date() < jour) {
            m_au->setDate(jour);
        }
    });
    connect(&Api::instance(), &Api::change, this, [this](const QSet<QString> &sujets) {
        if (sujets.contains("demandes")) {
            relire();
        }
    });
    adapter();
    relire();
}

void DemandeDialog::adapter()
{
    const QString type = m_type->currentData().toString();
    const bool conge = type == QLatin1String("CONGE"), tache = type == QLatin1String("TACHE");
    m_nomDu->setText(conge ? QStringLiteral("du") : QStringLiteral("jour"));
    m_nomDu->setVisible(!tache);
    m_du->setVisible(!tache);
    m_nomAu->setVisible(conge);
    m_au->setVisible(conge);
    m_du->setMaximumDate(conge ? Horloge::aujourdhui().addYears(2) : Horloge::aujourdhui());
    m_motif->setPlaceholderText(type == QLatin1String("HEURES")
            ? QStringLiteral("Quelle heure faut-il corriger, et pourquoi ?")
            : QStringLiteral("Précisez votre demande (facultatif)"));
}

void DemandeDialog::envoyer()
{
    const QString type = m_type->currentData().toString();
    QJsonObject args{{"type", type}, {"motif", m_motif->toPlainText().trimmed()}};
    if (type != QLatin1String("TACHE")) {
        args.insert("du", m_du->date().toString(Qt::ISODate));
        args.insert("au", m_au->date().toString(Qt::ISODate));
    }
    m_envoyer->setEnabled(false);
    Api::instance().appelerAsync("demandes.creer", args, this, [this](const Reponse &r) {
        m_envoyer->setEnabled(true);
        m_message->setStyleSheet(r.ok ? "color:#7fc08a" : "color:#f0b9bb");
        m_message->setText(r.ok ? QStringLiteral("Demande envoyée au responsable RH.") : r.message);
        if (r.ok) {
            m_motif->clear();
            relire();
        }
    });
}

void DemandeDialog::relire()
{
    QString erreur;
    const QVector<Demande> demandes = Demande::miennes(&erreur);
    if (!erreur.isEmpty()) {
        return;
    }
    m_liste->clear();
    for (const Demande &d : demandes) {
        QString texte = QStringLiteral("%1 · %2\nEnvoyée le %3")
                            .arg(d.objet(), d.statut(), d.creee.toString("dd/MM/yyyy à HH:mm"));
        if (!d.motif.isEmpty()) {
            texte += QStringLiteral("\nMotif : ") + d.motif;
        }
        if (!d.reponse.isEmpty()) {
            texte += QStringLiteral("\nRéponse : ") + d.reponse;
        }
        auto *item = new QListWidgetItem(texte, m_liste);
        item->setForeground(d.couleur());
    }
    if (demandes.isEmpty()) {
        m_liste->addItem(QStringLiteral("Aucune demande pour le moment."));
    }
}
