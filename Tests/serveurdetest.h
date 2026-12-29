#pragma once
#include "clientconfig.h"
#include "operations.h"
#include "serveur.h"
#include <QCryptographicHash>
#include <QFile>
#include <QSslCertificate>
#include <QSslKey>
#include <QTcpServer>
#include <QTcpSocket>
#include <QThread>
#include <atomic>
#include <memory>

// Lance un vrai serveur chiffré dans son propre fil, comme sur un autre PC.
class ServeurDeTest {
public:
    Operations operations;
    std::unique_ptr<Serveur> serveur;
    std::function<Appelant(const QByteArray &)> identifier;

    ServeurDeTest()
    {
        QFile fichier(QStringLiteral("test.pfx"));
        if (fichier.open(QIODevice::ReadOnly)) {
            QSslCertificate::importPkcs12(&fichier, &m_cle, &m_certificat, nullptr, "certificat-de-test");
        }
        m_fil.start();
        m_ancre.moveToThread(&m_fil);
        identifier = [](const QByteArray &jeton) {
            Appelant a;
            if (jeton == "admin") {
                a.compte = 1;
                a.admin = true;
                a.connexion = 1;
            } else if (jeton.startsWith("employe")) {
                a.employe = jeton.mid(7).toInt();
                a.compte = 100 + a.employe;
                a.connexion = 100 + a.employe;
            }
            return a;
        };
    }
    ~ServeurDeTest()
    {
        arreter();
        m_fil.quit();
        m_fil.wait();
    }
    void dansLeFil(const std::function<void()> &travail)
    {
        QMetaObject::invokeMethod(&m_ancre, travail, Qt::BlockingQueuedConnection);
    }
    bool demarrer()
    {
        bool ok = false;
        dansLeFil([&] {
            serveur = std::make_unique<Serveur>(operations);
            serveur->identifier = identifier;
            ok = serveur->demarrer(m_certificat, m_cle, m_https, m_wss, QHostAddress::LocalHost);
            m_https = serveur->portHttps();
            m_wss = serveur->portWss();
        });
        return ok;
    }
    void arreter()
    {
        dansLeFil([this] {
            serveur.reset();
        });
    }
    ClientConfig config() const
    {
        ClientConfig c;
        c.serveur = QStringLiteral("127.0.0.1");
        c.https = m_https;
        c.wss = m_wss;
        c.empreinte = m_certificat.digest(QCryptographicHash::Sha256);
        return c;
    }
    QThread *fil()
    {
        return &m_fil;
    }

private:
    QThread m_fil;
    QObject m_ancre;
    QSslCertificate m_certificat;
    QSslKey m_cle;
    quint16 m_https = 0, m_wss = 0;
};

// Relais réseau qui peut perdre une réponse, comme un câble débranché au mauvais moment.
class Relais {
public:
    std::atomic_bool perdreLaReponse{false};
    std::atomic_bool debranche{false};
    std::atomic_int pertes{0};
    quint16 port = 0;

    Relais(ServeurDeTest &hote, quint16 cible)
        : m_hote(hote)
    {
        hote.dansLeFil([&] {
            m_ecoute = std::make_unique<QTcpServer>();
            m_ecoute->listen(QHostAddress::LocalHost, 0);
            port = m_ecoute->serverPort();
            QObject::connect(m_ecoute.get(), &QTcpServer::newConnection, m_ecoute.get(), [this, cible] {
                QTcpSocket *client = m_ecoute->nextPendingConnection();
                auto *serveur = new QTcpSocket(client);
                serveur->connectToHost(QHostAddress(QHostAddress::LocalHost), cible);
                QObject::connect(client, &QTcpSocket::readyRead, serveur, [this, client, serveur] {
                    const QByteArray donnees = client->readAll();
                    if (!debranche) {
                        serveur->write(donnees);
                    }
                });
                QObject::connect(serveur, &QTcpSocket::readyRead, client, [this, client, serveur] {
                    const QByteArray donnees = serveur->readAll();
                    if (debranche) {
                        return;
                    }
                    if (perdreLaReponse.exchange(false)) {
                        ++pertes;
                        client->abort();
                        return;
                    }
                    client->write(donnees);
                });
                QObject::connect(serveur, &QTcpSocket::disconnected, client, &QTcpSocket::disconnectFromHost);
                QObject::connect(client, &QTcpSocket::disconnected, client, [this, client] {
                    if (!debranche) {
                        client->deleteLater();
                    }
                });
            });
        });
    }
    void couper()
    {
        m_hote.dansLeFil([this] {
            const QList<QTcpSocket *> prises = m_ecoute->findChildren<QTcpSocket *>();
            for (QTcpSocket *prise : prises) {
                prise->abort();
            }
        });
    }
    ~Relais()
    {
        m_hote.dansLeFil([this] {
            m_ecoute.reset();
        });
    }

private:
    ServeurDeTest &m_hote;
    std::unique_ptr<QTcpServer> m_ecoute;
};
