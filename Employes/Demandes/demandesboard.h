#pragma once
#include "demande.h"
#include <QWidget>

class QComboBox;
class QLabel;
class QLineEdit;
class QPushButton;
class QTableWidget;

// Demandes des employés, côté responsable RH : lire, accepter ou refuser.
class DemandesBoard : public QWidget {
    Q_OBJECT
public:
    explicit DemandesBoard(QWidget *parent = nullptr);

signals:
    void compte(int enAttente);

public slots:
    void relire();

private:
    void choisir();
    void decider(bool accepte);

    QVector<Demande> m_demandes;
    QComboBox *m_filtre;
    QTableWidget *m_table;
    QLabel *m_detail;
    QLineEdit *m_reponse;
    QPushButton *m_accepter, *m_refuser;
};
