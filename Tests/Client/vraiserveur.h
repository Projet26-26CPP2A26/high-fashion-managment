#pragma once
#include "clientconfig.h"
#include <QCoreApplication>
#include <QDir>
#include <QProcess>
#include <QSettings>

// Lance AUREA_Server.exe sur ce PC, avec la base réservée aux essais.
class VraiServeur {
public:
    static constexpr const char *Admin = "essai.client.admin", *Secret = "Essai-local-2026";

    QString preparer()
    {
        const QString base = chercher("serveur.test.ini"), pfx = chercher("build/tests/test.pfx");
        m_programme = chercher("build/serveur/AUREA_Server.exe");
        if (base.isEmpty() || pfx.isEmpty() || m_programme.isEmpty()) {
            return QStringLiteral("Lancez d'abord Database/create.ps1 -Test puis Tests/run.ps1.");
        }
        m_ini = QCoreApplication::applicationDirPath() + "/serveur.essai.ini";
        QFile::remove(m_ini);
        const QSettings source(base, QSettings::IniFormat);
        if (source.value("oracle/utilisateur").toString() != QLatin1String("integration_test")) {
            return QStringLiteral("Les essais refusent toute autre base que integration_test.");
        }
        QSettings ini(m_ini, QSettings::IniFormat);
        for (const QString &cle : source.allKeys()) {
            ini.setValue(cle, source.value(cle));
        }
        ini.setValue("serveur/adresse", "127.0.0.1");
        ini.setValue("serveur/https", 18543);
        ini.setValue("serveur/wss", 18544);
        ini.setValue("serveur/certificat", pfx);
        ini.setValue("serveur/certificat_motdepasse", "certificat-de-test");
        ini.sync();
        QProcess creation;
        creation.start(m_programme, {"--config", m_ini, "--creer-admin", Admin});
        creation.write(QByteArray(Secret) + '\n' + Secret + '\n');
        creation.closeWriteChannel();
        creation.waitForFinished(30000);
        QProcess empreinte;
        empreinte.start(m_programme, {"--config", m_ini, "--empreinte"});
        empreinte.waitForFinished(30000);
        m_config.serveur = "127.0.0.1";
        m_config.https = 18543;
        m_config.wss = 18544;
        m_config.empreinte = QByteArray::fromHex(empreinte.readAllStandardOutput().trimmed());
        return m_config.empreinte.size() == 32 ? QString() : QStringLiteral("Empreinte illisible.");
    }
    bool demarrer()
    {
        m_processus.setProcessChannelMode(QProcess::MergedChannels);
        m_processus.start(m_programme, {"--config", m_ini});
        QByteArray sortie;
        for (int i = 0; i < 60 && m_processus.waitForReadyRead(1000); ++i) {
            sortie += m_processus.readAll();
            if (sortie.contains("AUREA pr")) {
                return true;
            }
        }
        qWarning().noquote() << QString::fromUtf8(sortie);
        return false;
    }
    void arreter()
    {
        m_processus.kill();
        m_processus.waitForFinished(5000);
    }
    ~VraiServeur()
    {
        arreter();
        QFile::remove(m_ini);
    }
    const ClientConfig &config() const
    {
        return m_config;
    }

private:
    static QString chercher(const QString &chemin)
    {
        QDir dossier(QCoreApplication::applicationDirPath());
        do {
            if (dossier.exists(chemin)) {
                return dossier.filePath(chemin);
            }
        } while (dossier.cdUp());
        return {};
    }
    QString m_programme, m_ini;
    ClientConfig m_config;
    QProcess m_processus;
};
