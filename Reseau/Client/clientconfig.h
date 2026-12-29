#pragma once
#include <QByteArray>
#include <QString>

class ClientConfig {
public:
    QString serveur;
    quint16 https = 8443, wss = 8444;
    QByteArray empreinte;
    QString erreur;

    bool valide() const
    {
        return erreur.isEmpty();
    }
    static ClientConfig lire(const QString &fichier);
    static QString chercher(const QString &dossier);
};
