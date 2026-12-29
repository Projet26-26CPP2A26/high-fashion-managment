#pragma once
#include "api.h"
#include <QElapsedTimer>
#include <QNetworkRequest>
#include <QSslConfiguration>
#include <QTimer>

class QNetworkAccessManager;
class QNetworkReply;
class QWebSocket;

// Vit dans le fil réseau : aucune méthode, sauf etat(), n'est appelée depuis les écrans.
class Transport : public QObject {
    Q_OBJECT
public:
    enum Etat { Inconnu, EnLigne, Coupe };
    using Suite = std::function<void(const Reponse &)>;

    Transport();
    Etat etat() const
    {
        return m_etat;
    }

    void configurer(const ClientConfig &config);
    void ouvrir(const QByteArray &jeton, int session);
    void fermer();
    void demander(const QString &operation, const QJsonObject &args, const QString &requete, const Suite &suite);

signals:
    void message(int session, const QJsonObject &message);
    void coupe(int session);
    void refuse(int session, const QString &raison);

private:
    void envoyer(const QNetworkRequest &requete, const QByteArray &corps, bool reprise, const Suite &suite);
    void brancher();
    void debrancher();
    void perdre();
    void veiller();
    bool reconnu(const QSslCertificate &certificat) const;

    ClientConfig m_config;
    QSslConfiguration m_tls;
    QByteArray m_jeton;
    QNetworkAccessManager *m_reseau = nullptr;
    QWebSocket *m_prise = nullptr;
    QTimer m_veille, m_retour;
    QElapsedTimer m_vue, m_ping;
    // Demandes en cours ; m_doute mesure le temps depuis lequel une vérification de la prise attend sa réponse.
    class Cours {
    public:
        QElapsedTimer depuis;
        bool gros = false;
    };
    QHash<QNetworkReply *, Cours> m_cours;
    QElapsedTimer m_doute;
    int m_essais = 0, m_session = 0;
    std::atomic<Etat> m_etat{Inconnu};
};
