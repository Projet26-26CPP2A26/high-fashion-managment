#pragma once
#include <QDialog>

class QLabel;
class QLineEdit;
class QPushButton;

class MotDePasseDialog : public QDialog {
public:
    MotDePasseDialog(const QString &ancien, QWidget *parent, bool temporaire = true);
    static void changer(QWidget *parent);

private:
    void enregistrer();
    QString m_ancien;
    QLineEdit *m_actuel = nullptr, *m_nouveau, *m_encore;
    QLabel *m_erreur;
    QPushButton *m_valider;
};
