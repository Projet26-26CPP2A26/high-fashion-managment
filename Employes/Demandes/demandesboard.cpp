#include "demandesboard.h"
#include "UiAnimations.h"
#include "api.h"
#include "dialogskin.h"
#include "uihelpers.h"
#include <QLineEdit>

DemandesBoard::DemandesBoard(QWidget *parent)
    : QWidget(parent)
{
    auto *boite = new QVBoxLayout(this);
    boite->setContentsMargins(0, 0, 0, 0);
    boite->setSpacing(14);
    m_filtre = new QComboBox;
    m_filtre->addItems({QStringLiteral("À traiter"), QStringLiteral("Toutes les demandes")});
    m_filtre->setMinimumWidth(220);
    boite->addWidget(m_filtre, 0, Qt::AlignLeft);
    m_table = new QTableWidget(0, 6);
    m_table->setHorizontalHeaderLabels({QStringLiteral("Employé"), QStringLiteral("Demande"), QStringLiteral("Motif"),
        QStringLiteral("Envoyée"), QStringLiteral("État"), QStringLiteral("Réponse")});
    UiHelpers::setupTable(m_table, {170, 230, 260, 140, 100, 220});
    m_table->setSelectionBehavior(QAbstractItemView::SelectRows);
    m_table->setSelectionMode(QAbstractItemView::SingleSelection);
    m_table->setEditTriggers(QAbstractItemView::NoEditTriggers);
    boite->addWidget(m_table, 1);

    auto *carte = new QFrame;
    carte->setProperty("card", true);
    auto *fond = new QVBoxLayout(carte);
    // À droite, la place du bouton de l'assistant.
    fond->setContentsMargins(18, 14, 96, 14);
    fond->setSpacing(10);
    m_detail = new QLabel;
    m_detail->setTextFormat(Qt::PlainText);
    m_detail->setWordWrap(true);
    fond->addWidget(m_detail);
    m_reponse = new QLineEdit;
    m_reponse->setMaxLength(500);
    m_reponse->setPlaceholderText(QStringLiteral("Réponse à l'employé (obligatoire pour refuser)"));
    m_refuser = new QPushButton(QStringLiteral("Refuser"));
    m_refuser->setProperty("danger", true);
    m_accepter = new QPushButton(QStringLiteral("Accepter"));
    m_accepter->setProperty("primary", true);
    auto *ligne = new QHBoxLayout;
    ligne->setSpacing(10);
    ligne->addWidget(m_reponse, 1);
    ligne->addWidget(m_refuser);
    ligne->addWidget(m_accepter);
    fond->addLayout(ligne);
    boite->addWidget(carte);

    connect(m_filtre, &QComboBox::currentIndexChanged, this, &DemandesBoard::relire);
    connect(m_table, &QTableWidget::itemSelectionChanged, this, &DemandesBoard::choisir);
    connect(m_accepter, &QPushButton::clicked, this, [this] {
        decider(true);
    });
    connect(m_refuser, &QPushButton::clicked, this, [this] {
        decider(false);
    });
    connect(&Api::instance(), &Api::change, this, [this](const QSet<QString> &sujets) {
        if (sujets.contains("demandes") || sujets.contains("employes")) {
            relire();
        }
    });
}

void DemandesBoard::relire()
{
    QString erreur;
    const QVector<Demande> demandes = Demande::toutes(&erreur);
    if (!erreur.isEmpty()) {
        m_detail->setText(erreur);
        return;
    }
    const QList<QTableWidgetItem *> choix = m_table->selectedItems();
    const int garde = choix.isEmpty() ? 0 : m_table->item(choix.first()->row(), 0)->data(Qt::UserRole).toInt();
    m_demandes = demandes;
    int enAttente = 0;
    {
        const QSignalBlocker silence(m_table);
        m_table->setRowCount(0);
        for (const Demande &d : m_demandes) {
            enAttente += d.enAttente();
            if (m_filtre->currentIndex() == 0 && !d.enAttente()) {
                continue;
            }
            UiHelpers::addRow(m_table,
                {d.nom, d.objet(), d.motif, d.creee.toString("dd/MM/yyyy HH:mm"), d.statut(), d.reponse}, d.id);
            const int ligne = m_table->rowCount() - 1;
            m_table->item(ligne, 4)->setForeground(d.couleur());
            if (d.id == garde) {
                m_table->selectRow(ligne);
            }
        }
    }
    choisir();
    emit compte(enAttente);
}

void DemandesBoard::choisir()
{
    const QList<QTableWidgetItem *> choix = m_table->selectedItems();
    const int id = choix.isEmpty() ? 0 : m_table->item(choix.first()->row(), 0)->data(Qt::UserRole).toInt();
    QString texte = m_table->rowCount() ? QStringLiteral("Sélectionnez une demande pour y répondre.")
                                        : QStringLiteral("Aucune demande à traiter.");
    bool ouverte = false;
    for (const Demande &d : std::as_const(m_demandes)) {
        if (d.id == id) {
            texte = d.nom + QStringLiteral(" · ") + d.objet();
            if (!d.motif.isEmpty()) {
                texte += '\n' + d.motif;
            }
            ouverte = d.enAttente();
        }
    }
    m_detail->setText(texte);
    for (QWidget *w : QList<QWidget *>{m_reponse, m_accepter, m_refuser}) {
        w->setEnabled(ouverte);
    }
}

void DemandesBoard::decider(bool accepte)
{
    const QString reponse = m_reponse->text().trimmed();
    if (!accepte && reponse.isEmpty()) {
        m_reponse->setFocus();
        Fx::shake(m_reponse);
        return;
    }
    const QList<QTableWidgetItem *> choix = m_table->selectedItems();
    if (choix.isEmpty()) {
        return;
    }
    const int id = m_table->item(choix.first()->row(), 0)->data(Qt::UserRole).toInt();
    const Reponse r = Api::instance().appeler("demandes.decider", {{"id", id}, {"accepte", accepte}, {"reponse", reponse}});
    if (!r.ok) {
        DialogSkin::warn(this, QStringLiteral("AUREA"), r.message);
    } else {
        m_reponse->clear();
        Fx::toast(this, accepte ? QStringLiteral("Demande acceptée.") : QStringLiteral("Demande refusée."));
    }
    relire();
}
