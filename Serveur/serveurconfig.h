#pragma once
#include <QHostAddress>
#include <QSslCertificate>
#include <QSslKey>
#include <QString>

class ServeurConfig {
public:
    QHostAddress adresse = QHostAddress(QHostAddress::Any);
    quint16 https = 8443, wss = 8444;
    QSslCertificate certificat;
    QSslKey cle;
    QString erreur;

    bool valide() const
    {
        return erreur.isEmpty();
    }
    QByteArray empreinte() const;
    static ServeurConfig lire(const QString &fichier);
};
