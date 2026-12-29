#pragma once
#include "operations.h"
#include "presence.h"
#include <QElapsedTimer>
#include <QHostAddress>
#include <QFuture>
#include <QObject>
#include <QSslCertificate>
#include <QSslKey>
#include <memory>

class QHttpServer;
class QHttpServerRequest;
class QHttpServerResponse;
class QTimer;
class QWebSocket;
class QWebSocketServer;

class Serveur : public QObject {
    Q_OBJECT
public:
    static constexpr int IntervallePing = 10000, DelaiMort = 25000;
    static constexpr int FermetureSession = 4401;

    explicit Serveur(Operations &operations, QObject *parent = nullptr);
    ~Serveur() override;

    bool demarrer(const QSslCertificate &certificat, const QSslKey &cle, quint16 https, quint16 wss,
        const QHostAddress &adresse = QHostAddress::Any);
    void arreter();
    QString erreur() const
    {
        return m_erreur;
    }
    quint16 portHttps() const
    {
        return m_portHttps;
    }
    quint16 portWss() const;
    Presence &presence()
    {
        return m_presence;
    }

    // Annonce à tous les postes concernés ce qui vient de changer.
    void diffuser(const Resultat &resultat);
    void notifier(int compte, const QJsonObject &notification);
    void couper(int compte, const QString &raison, int sauf = 0);
    QSet<int> connexions() const;

    std::function<Appelant(const QByteArray &jeton)> identifier;
    std::function<bool()> disponible;

private:
    class Connexion {
    public:
        QWebSocket *prise = nullptr;
        Appelant appelant;
        int compteur = 0;
        QElapsedTimer vue;
    };
    QFuture<QHttpServerResponse> repondre(const QString &operation, const QHttpServerRequest &requete);
    Appelant reconnaitre(const QByteArray &entete) const;
    void accueillir();
    void oublier(QWebSocket *prise);
    void envoyer(Connexion &connexion, QJsonObject message);
    void surveiller();

    Operations &m_operations;
    Presence m_presence;
    std::unique_ptr<QHttpServer> m_http;
    std::unique_ptr<QWebSocketServer> m_ws;
    QHash<QWebSocket *, Connexion> m_connexions;
    QTimer *m_ping;
    quint16 m_portHttps = 0;
    QString m_erreur;
};
