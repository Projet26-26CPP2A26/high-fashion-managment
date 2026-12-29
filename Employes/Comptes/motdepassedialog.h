#pragma once
#include <QDialog>

class QLabel;
class QLineEdit;
class QPushButton;

// Choix d'un mot de passe personnel, à la place du mot de passe temporaire ou de l'actuel.
class MotDePasseDialog : public QDialog {
public:
    // ancien : mot de passe temporaire déjà saisi ; vide s'il faut le demander.
    MotDePasseDialog(const QString &ancien, QWidget *parent, bool temporaire = true);
    static void changer(QWidget *parent);

private:
    void enregistrer();
    QString m_ancien;
    QLineEdit *m_actuel = nullptr, *m_nouveau, *m_encore;
    QLabel *m_erreur;
    QPushButton *m_valider;
};
