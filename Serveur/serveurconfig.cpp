#include "serveurconfig.h"
#include <QCryptographicHash>
#include <QDir>
#include <QFile>
#include <QFileInfo>
#include <QSettings>

QByteArray ServeurConfig::empreinte() const
{
    return certificat.digest(QCryptographicHash::Sha256).toHex();
}

ServeurConfig ServeurConfig::lire(const QString &fichier)
{
    ServeurConfig config;
    if (!QFileInfo::exists(fichier)) {
        config.erreur = QStringLiteral("Le fichier serveur.local.ini est introuvable.");
        return config;
    }
    const QSettings ini(fichier, QSettings::IniFormat);
    const auto port = [&ini](const char *cle, quint16 defaut) {
        return quint16(qBound(0, ini.value(QLatin1String(cle), defaut).toInt(), 65535));
    };
    config.https = port("serveur/https", config.https);
    config.wss = port("serveur/wss", config.wss);
    if (!config.https || !config.wss || config.https == config.wss) {
        config.erreur = QStringLiteral("Les deux ports du serveur doivent être différents et compris entre 1 et 65535.");
        return config;
    }
    const QString adresse = ini.value(QStringLiteral("serveur/adresse")).toString().trimmed();
    if (!adresse.isEmpty() && !config.adresse.setAddress(adresse)) {
        config.erreur = QStringLiteral("L'adresse d'écoute du serveur est incorrecte.");
        return config;
    }
    const QString nom = ini.value(QStringLiteral("serveur/certificat"), QStringLiteral("aurea.pfx")).toString();
    QFile pfx(QFileInfo(fichier).dir().filePath(nom));
    if (!pfx.open(QIODevice::ReadOnly)) {
        config.erreur = QStringLiteral("Le certificat %1 est introuvable.").arg(nom);
        return config;
    }
    const QByteArray motDePasse = ini.value(QStringLiteral("serveur/certificat_motdepasse")).toString().toUtf8();
    if (!QSslCertificate::importPkcs12(&pfx, &config.cle, &config.certificat, nullptr, motDePasse)) {
        config.erreur = QStringLiteral("Le certificat %1 est illisible ou son mot de passe est incorrect.").arg(nom);
    }
    return config;
}
