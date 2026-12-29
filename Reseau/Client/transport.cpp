#include "transport.h"
#include <QCryptographicHash>
#include <QJsonArray>
#include <QJsonDocument>
#include <QNetworkAccessManager>
#include <QNetworkProxy>
#include <QNetworkReply>
#include <QSslSocket>
#include <QWebSocket>

namespace {
constexpr int kPing = 10000, kMort = 25000;
constexpr int kLent = 1500, kSansReponse = 3000, kGros = 500000;
constexpr int kFermetureSession = 4401;

Reponse echec(const QString &message)
{
    Reponse r;
    r.message = message;
    return r;
}

Reponse lireReponse(const QByteArray &corps)
{
    const QJsonObject objet = QJsonDocument::fromJson(corps).object();
    if (!objet.value("ok").isBool()) {
        return echec(QStringLiteral("Le serveur AUREA ne répond pas."));
    }
    Reponse r;
    r.ok = objet.value("ok").toBool();
    r.erreur = r.ok ? Erreur::Aucune : Protocole::erreurDe(objet.value("erreur").toString());
    r.message = objet.value("message").toString();
    r.donnees = objet.value("donnees");
    r.deja = objet.value("deja").toBool();
    const QJsonArray sujets = objet.value("sujets").toArray();
    for (const QJsonValue &sujet : sujets) {
        r.sujets << sujet.toString();
    }
    return r;
}
}

Transport::Transport()
    : m_veille(this)
    , m_retour(this)
{
    m_veille.setInterval(1000);
    m_retour.setSingleShot(true);
    connect(&m_veille, &QTimer::timeout, this, &Transport::veiller);
    connect(&m_retour, &QTimer::timeout, this, &Transport::brancher);
}

void Transport::configurer(const ClientConfig &config)
{
    fermer();
    m_config = config;
    // Aucune autorité n'est acceptée : seule l'empreinte enregistrée ouvre la connexion.
    m_tls = QSslConfiguration::defaultConfiguration();
    m_tls.setCaCertificates({});
    m_tls.setProtocol(QSsl::TlsV1_2OrLater);
    m_cours.clear();
    delete m_reseau;
    m_reseau = new QNetworkAccessManager(this);
    m_reseau->setProxy(QNetworkProxy::NoProxy);
    connect(m_reseau, &QNetworkAccessManager::sslErrors, this, [this](QNetworkReply *reply, const QList<QSslError> &e) {
        if (reconnu(reply->sslConfiguration().peerCertificate())) {
            reply->ignoreSslErrors(e);
        } else {
            reply->setProperty("certificat", true);
        }
    });
    connect(m_reseau, &QNetworkAccessManager::encrypted, this, [this](QNetworkReply *reply) {
        if (!reconnu(reply->sslConfiguration().peerCertificate())) {
            reply->setProperty("certificat", true);
            reply->abort();
        }
    });
}

bool Transport::reconnu(const QSslCertificate &certificat) const
{
    return !certificat.isNull() && certificat.digest(QCryptographicHash::Sha256) == m_config.empreinte;
}

void Transport::demander(
    const QString &operation, const QJsonObject &args, const QString &requete, const Suite &suite)
{
    if (!m_reseau) {
        suite(echec(QStringLiteral("AUREA n'est pas encore relié à un serveur.")));
        return;
    }
    QUrl url;
    url.setScheme(QStringLiteral("https"));
    url.setHost(m_config.serveur);
    url.setPort(m_config.https);
    url.setPath(QStringLiteral("/api/") + operation);
    QNetworkRequest demande(url);
    demande.setSslConfiguration(m_tls);
    demande.setTransferTimeout(Api::DelaiAppel);
    demande.setAttribute(QNetworkRequest::Http2AllowedAttribute, false);
    demande.setHeader(QNetworkRequest::ContentTypeHeader, QByteArray("application/json"));
    if (!m_jeton.isEmpty()) {
        demande.setRawHeader("Authorization", "Bearer " + m_jeton);
    }
    if (!requete.isEmpty()) {
        demande.setRawHeader("X-Requete", requete.toLatin1());
    }
    envoyer(demande, QJsonDocument(args).toJson(QJsonDocument::Compact), false, suite);
}

void Transport::envoyer(const QNetworkRequest &requete, const QByteArray &corps, bool reprise, const Suite &suite)
{
    QNetworkReply *reply = m_reseau->post(requete, corps);
    Cours &cours = m_cours[reply];
    cours.depuis.start();
    cours.gros = corps.size() > kGros;
    connect(reply, &QNetworkReply::finished, this, [this, reply, requete, corps, reprise, suite] {
        m_cours.remove(reply);
        reply->deleteLater();
        if (reply->property("certificat").toBool()) {
            suite(echec(QStringLiteral("Le certificat du serveur ne correspond pas à celui enregistré sur ce poste.")));
            return;
        }
        Reponse r = lireReponse(reply->readAll());
        if (r.erreur == Erreur::HorsLigne && !reprise && requete.hasRawHeader("X-Requete") && m_etat != Coupe) {
            envoyer(requete, corps, true, suite);
            return;
        }
        r.reprise = reprise;
        suite(r);
    });
}

void Transport::ouvrir(const QByteArray &jeton, int session)
{
    fermer();
    m_jeton = jeton;
    m_session = session;
    brancher();
}

void Transport::fermer()
{
    m_jeton.clear();
    m_retour.stop();
    debrancher();
    m_essais = 0;
    m_etat = Inconnu;
}

void Transport::debrancher()
{
    m_veille.stop();
    if (m_prise) {
        m_prise->disconnect(this);
        m_prise->close();
        m_prise->deleteLater();
        m_prise = nullptr;
    }
}

void Transport::brancher()
{
    debrancher();
    m_prise = new QWebSocket(QString(), QWebSocketProtocol::VersionLatest, this);
    m_prise->setProxy(QNetworkProxy::NoProxy);
    m_prise->setSslConfiguration(m_tls);
    connect(m_prise, &QWebSocket::sslErrors, this, [this](const QList<QSslError> &e) {
        const auto *socket = m_prise->findChild<QSslSocket *>();
        if (socket && reconnu(socket->peerCertificate())) {
            m_prise->ignoreSslErrors(e);
        }
    });
    connect(m_prise, &QWebSocket::pong, this, [this] {
        m_doute.invalidate();
        m_vue.restart();
    });
    connect(m_prise, &QWebSocket::textMessageReceived, this, [this](const QString &texte) {
        m_doute.invalidate();
        m_vue.restart();
        const QJsonObject objet = QJsonDocument::fromJson(texte.toUtf8()).object();
        if (objet.contains("bienvenue")) {
            m_essais = 0;
            m_ping.start();
            m_etat = EnLigne;
        }
        emit message(m_session, objet);
    });
    connect(m_prise, &QWebSocket::disconnected, this, [this] {
        if (int(m_prise->closeCode()) == kFermetureSession) {
            const QString raison = m_prise->closeReason();
            fermer();
            emit refuse(m_session, raison);
        } else {
            perdre();
        }
    });
    connect(m_prise, &QWebSocket::errorOccurred, this, &Transport::perdre);
    QUrl url;
    url.setScheme(QStringLiteral("wss"));
    url.setHost(m_config.serveur);
    url.setPort(m_config.wss);
    QNetworkRequest demande(url);
    demande.setRawHeader("Authorization", "Bearer " + m_jeton);
    m_vue.start();
    m_doute.invalidate();
    m_veille.start();
    m_prise->open(demande);
}

void Transport::perdre()
{
    if (!m_prise) {
        return;
    }
    static const int delais[] = {1000, 2000, 4000, 8000, 15000};
    debrancher();
    m_retour.start(delais[qMin(m_essais++, 4)]);
    if (m_etat.exchange(Coupe) != Coupe) {
        emit coupe(m_session);
    }
    // Rien n'arrivera plus par ce réseau : les écrans qui attendent sont prévenus tout de suite.
    const QList<QNetworkReply *> enCours = m_cours.keys();
    for (QNetworkReply *reply : enCours) {
        reply->abort();
    }
}

void Transport::veiller()
{
    if (m_vue.hasExpired(m_etat == EnLigne ? kMort : Api::DelaiAppel)
        || (m_doute.isValid() && m_doute.hasExpired(kSansReponse))) {
        perdre();
        return;
    }
    if (m_etat != EnLigne) {
        return;
    }
    // Une demande tarde : la prise est interrogée aussitôt, sauf si un gros fichier occupe le réseau.
    bool lente = false, gros = false;
    for (const Cours &c : std::as_const(m_cours)) {
        lente = lente || c.depuis.hasExpired(kLent);
        gros = gros || c.gros;
    }
    if (gros) {
        m_doute.invalidate();
    } else if (lente && !m_doute.isValid()) {
        m_doute.start();
        m_prise->ping();
        return;
    }
    if (m_ping.hasExpired(kPing)) {
        m_ping.restart();
        m_prise->ping();
    }
}
