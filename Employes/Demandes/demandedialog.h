#pragma once
#include <QDialog>

class QComboBox;
class QDateEdit;
class QLabel;
class QListWidget;
class QPlainTextEdit;
class QPushButton;

// Les demandes de l'employé : en envoyer une, suivre les réponses.
class DemandeDialog : public QDialog {
public:
    explicit DemandeDialog(QWidget *parent = nullptr);

private:
    void adapter();
    void envoyer();
    void relire();

    QComboBox *m_type;
    QDateEdit *m_du, *m_au;
    QLabel *m_nomDu, *m_nomAu, *m_message;
    QPlainTextEdit *m_motif;
    QPushButton *m_envoyer;
    QListWidget *m_liste;
};
