#pragma once
#include <QSqlQuery>
#include <QVariantList>
#include <stdexcept>

class ErreurBase : public std::runtime_error {
public:
    using std::runtime_error::runtime_error;
};

class ReglagesBase {
public:
    QString hote = QStringLiteral("localhost"), service = QStringLiteral("XEPDB1"), utilisateur, motDePasse, pilote;
    int port = 1521;

    static ReglagesBase lire(const QString &fichier);
};

// Connexion unique du serveur à Oracle. À n'utiliser que dans le fil du serveur.
namespace Base {
void configurer(const ReglagesBase &reglages);
bool prete();
QString erreur();
void fermer();

QSqlQuery executer(const QString &sql, const QVariantList &valeurs = {});
int suivant(const QString &table);
bool debut();
bool valider();
void annuler();
}
