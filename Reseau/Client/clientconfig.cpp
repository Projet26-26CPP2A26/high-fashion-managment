#include "clientconfig.h"
#include <QDir>
#include <QFileInfo>
#include <QSettings>

QString ClientConfig::chercher(const QString &dossier)
{
    const QString nom = QStringLiteral("aurea.client.ini");
    QDir courant(dossier);
    do {
        if (courant.exists(nom)) {
            return courant.filePath(nom);
        }
    } while (courant.cdUp());
    return {};
}

ClientConfig ClientConfig::lire(const QString &fichier)
{
    ClientConfig config;
    if (fichier.isEmpty() || !QFileInfo::exists(fichier)) {
        config.erreur = QStringLiteral("Le fichier aurea.client.ini est introuvable à côté d'AUREA.");
        return config;
    }
    const QSettings ini(fichier, QSettings::IniFormat);
    const auto port = [&ini](const char *cle, quint16 defaut) {
        return quint16(qBound(0, ini.value(QLatin1String(cle), defaut).toInt(), 65535));
    };
    config.serveur = ini.value(QStringLiteral("serveur/adresse")).toString().trimmed();
    config.https = port("serveur/https", config.https);
    config.wss = port("serveur/wss", config.wss);
    config.empreinte = QByteArray::fromHex(ini.value(QStringLiteral("serveur/empreinte")).toByteArray());
    if (config.serveur.isEmpty() || !config.https || !config.wss) {
        config.erreur = QStringLiteral("L'adresse du serveur est absente ou incorrecte dans aurea.client.ini.");
    } else if (config.empreinte.size() != 32) {
        config.erreur = QStringLiteral("L'empreinte du serveur est absente ou incorrecte dans aurea.client.ini.");
    }
    return config;
}
