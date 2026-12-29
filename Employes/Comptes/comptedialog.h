#pragma once
#include <QDialog>
#include <QJsonObject>
#include <QLabel>

class Employee;
class QLineEdit;
class QPushButton;

// Mot de passe temporaire, montré une seule fois.
class SecretLabel : public QLabel {
public:
    SecretLabel();
    void montrer(const QString &secret);
};

// Compte d'accès d'un employé : création, mot de passe temporaire, blocage.
class CompteDialog : public QDialog {
public:
    CompteDialog(const Employee &employe, QWidget *parent);

private:
    void relire();
    void executer(const QString &operation, const QJsonObject &args);

    int m_employe;
    QJsonObject m_compte;
    QLineEdit *m_identifiant;
    QLabel *m_etat, *m_erreur;
    SecretLabel *m_motDePasse;
    QPushButton *m_creer, *m_reinitialiser, *m_activer;
};
