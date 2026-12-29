#pragma once
#include <QDialog>
#include <QJsonArray>

class QLabel;
class QLineEdit;
class QListWidget;
class QPushButton;
class SecretLabel;

class AdministrateursDialog : public QDialog {
public:
    explicit AdministrateursDialog(QWidget *parent);

private:
    void relire();
    void choisir();
    void executer(const QString &operation, const QJsonObject &args);

    QJsonArray m_comptes;
    QListWidget *m_liste;
    QLineEdit *m_identifiant;
    QLabel *m_erreur;
    SecretLabel *m_motDePasse;
    QPushButton *m_ajouter, *m_reinitialiser, *m_activer;
};
