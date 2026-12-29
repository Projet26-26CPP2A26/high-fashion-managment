#include "serveur.h"
#include <QHttpServer>
#include <QJsonArray>
#include <QJsonDocument>
#include <QLoggingCategory>
#include <QPromise>
#include <QSslConfiguration>
#include <QTimer>
#include <QWebSocket>
#include <QWebSocketServer>

Q_LOGGING_CATEGORY(journalServeur, "aurea.serveur")

namespace {
constexpr qsizetype kCorpsMax = 16 * 1024 * 1024;

QHttpServerResponse json(const QJsonObject &corps, Erreur erreur)
{
    return QHttpServerResponse("application/json", QJsonDocument(corps).toJson(QJsonDocument::Compact),
        QHttpServerResponse::StatusCode(Protocole::http(erreur)));
}

QJsonObject enJson(const Resultat &r)
{
    if (!r.ok()) {
        return {{"ok", false}, {"erreur", Protocole::code(r.erreur)}, {"message", r.message}};
    }
    QJsonObject corps{{"ok", true}, {"donnees", r.donnees}};
    if (!r.sujets.isEmpty()) {
        corps.insert("sujets", QJsonArray::fromStringList(r.sujets.values()));
    }
    if (r.deja) {
        corps.insert("deja", true);
    }
    return corps;
}
}

Serveur::Serveur(Operations &operations, QObject *parent)
    : QObject(parent)
    , m_operations(operations)
    , m_ping(new QTimer(this))
{
    m_ping->setInterval(IntervallePing / 2);
    connect(m_ping, &QTimer::timeout, this, &Serveur::surveiller);
}

Serveur::~Serveur()
{
    arreter();
}

quint16 Serveur::portWss() const
{
    return m_ws ? m_ws->serverPort() : 0;
}

bool Serveur::demarrer(const QSslCertificate &certificat, const QSslKey &cle, quint16 https, quint16 wss,
    const QHostAddress &adresse)
{
    arreter();
    m_erreur.clear();
    if (certificat.isNull() || cle.isNull()) {
        m_erreur = QStringLiteral("Le certificat du serveur est absent ou illisible.");
        return false;
    }
    QSslConfiguration tls = QSslConfiguration::defaultConfiguration();
    tls.setLocalCertificate(certificat);
    tls.setPrivateKey(cle);
    tls.setPeerVerifyMode(QSslSocket::VerifyNone);
    tls.setProtocol(QSsl::TlsV1_2OrLater);

    m_http = std::make_unique<QHttpServer>();
    m_http->sslSetup(tls);
    m_http->route("/api/<arg>", QHttpServerRequest::Method::Post,
        [this](const QString &operation, const QHttpServerRequest &requete) {
            return repondre(operation, requete);
        });
    m_portHttps = m_http->listen(adresse, https);
    if (!m_portHttps) {
        m_erreur = QStringLiteral("Le port %1 est déjà utilisé.").arg(https);
        arreter();
        return false;
    }

    m_ws = std::make_unique<QWebSocketServer>(QStringLiteral("AUREA"), QWebSocketServer::SecureMode);
    m_ws->setSslConfiguration(tls);
    connect(m_ws.get(), &QWebSocketServer::newConnection, this, &Serveur::accueillir);
    if (!m_ws->listen(adresse, wss)) {
        m_erreur = QStringLiteral("Le port %1 est déjà utilisé.").arg(wss);
        arreter();
        return false;
    }
    m_ping->start();
    return true;
}

void Serveur::arreter()
{
    m_ping->stop();
    const QList<QWebSocket *> prises = m_connexions.keys();
    for (QWebSocket *prise : prises) {
        prise->disconnect(this);
        oublier(prise);
        prise->abort();
        delete prise;
    }
    m_ws.reset();
    m_http.reset();
    m_portHttps = 0;
}

Appelant Serveur::reconnaitre(const QByteArray &entete) const
{
    const QByteArray prefixe = "Bearer ";
    if (!identifier || !entete.startsWith(prefixe)) {
        return {};
    }
    return identifier(entete.mid(prefixe.size()));
}

QFuture<QHttpServerResponse> Serveur::repondre(const QString &operation, const QHttpServerRequest &requete)
{
    const auto refuser = [](Erreur erreur, const QString &message) {
        return QtFuture::makeReadyFuture(json(enJson(Resultat::refus(erreur, message)), erreur));
    };
    if (requete.body().size() > kCorpsMax) {
        return refuser(Erreur::Invalide, QStringLiteral("La demande est trop volumineuse."));
    }
    QJsonObject args;
    if (!requete.body().isEmpty()) {
        QJsonParseError lecture;
        const QJsonDocument document = QJsonDocument::fromJson(requete.body(), &lecture);
        if (lecture.error != QJsonParseError::NoError || !document.isObject()) {
            return refuser(Erreur::Invalide, QStringLiteral("La demande est illisible."));
        }
        args = document.object();
    }
    const bool sansBase = operation == QLatin1String("serveur.etat");
    if (!sansBase && disponible && !disponible()) {
        return refuser(Erreur::Base, QStringLiteral("La base de données est momentanément indisponible."));
    }
    const QString id = QString::fromLatin1(requete.value("X-Requete").left(64));
    Appelant appelant;
    try {
        if (!sansBase) {
            appelant = reconnaitre(requete.value("Authorization"));
        }
    } catch (const std::exception &e) {
        qCCritical(journalServeur).noquote() << QString::fromUtf8(e.what());
        return refuser(Erreur::Base, QStringLiteral("La base de données est momentanément indisponible."));
    }
    const auto promesse = std::make_shared<QPromise<QHttpServerResponse>>();
    promesse->start();
    m_operations.executerAsync(operation, appelant, args, id, this, [=, this](const Resultat &r) {
        if (!r.ok()) {
            qCInfo(journalServeur) << operation << "compte" << appelant.compte << Protocole::code(r.erreur);
        } else if (!r.sujets.isEmpty()) {
            diffuser(r);
        }
        promesse->addResult(json(enJson(r), r.erreur));
        promesse->finish();
    });
    return promesse->future();
}

void Serveur::accueillir()
{
    while (QWebSocket *prise = m_ws->nextPendingConnection()) {
        Connexion connexion;
        connexion.prise = prise;
        bool base = !disponible || disponible();
        if (base) {
            try {
                connexion.appelant = reconnaitre(prise->request().rawHeader("Authorization"));
            } catch (const std::exception &e) {
                qCCritical(journalServeur).noquote() << QString::fromUtf8(e.what());
                base = false;
            }
        }
        connect(prise, &QWebSocket::disconnected, this, [this, prise] {
            oublier(prise);
            prise->deleteLater();
        });
        if (!base) {
            prise->close(QWebSocketProtocol::CloseCodeGoingAway);
            continue;
        }
        if (!connexion.appelant.compte) {
            prise->close(QWebSocketProtocol::CloseCode(FermetureSession),
                QStringLiteral("Votre session a expiré. Reconnectez-vous."));
            continue;
        }
        connexion.vue.start();
        connect(prise, &QWebSocket::pong, this, [this, prise] {
            const auto it = m_connexions.find(prise);
            if (it != m_connexions.end()) {
                it->vue.restart();
            }
        });
        envoyer(*m_connexions.insert(prise, connexion), {{"bienvenue", true}, {"heure", QDateTime::currentDateTime().toString(Qt::ISODateWithMs)}});
        m_presence.arrivee(connexion.appelant.employe);
    }
}

void Serveur::oublier(QWebSocket *prise)
{
    const auto it = m_connexions.find(prise);
    if (it == m_connexions.end()) {
        return;
    }
    const int employe = it->appelant.employe;
    m_connexions.erase(it);
    m_presence.depart(employe);
}

void Serveur::envoyer(Connexion &connexion, QJsonObject message)
{
    message.insert("n", connexion.compteur++);
    connexion.prise->sendTextMessage(QString::fromUtf8(QJsonDocument(message).toJson(QJsonDocument::Compact)));
}

void Serveur::diffuser(const Resultat &resultat)
{
    const QJsonObject message{{"sujets", QJsonArray::fromStringList(resultat.sujets.values())}};
    for (Connexion &connexion : m_connexions) {
        if (connexion.appelant.admin || resultat.employes.contains(connexion.appelant.employe)) {
            envoyer(connexion, message);
        }
    }
    for (const QPair<int, QJsonObject> &avis : resultat.avis) {
        notifier(avis.first, avis.second);
    }
}

void Serveur::notifier(int compte, const QJsonObject &notification)
{
    for (Connexion &connexion : m_connexions) {
        if (connexion.appelant.compte == compte) {
            envoyer(connexion,
                {{"notification", notification}, {"sujets", QJsonArray{QStringLiteral("notifications")}}});
        }
    }
}

QSet<int> Serveur::connexions() const
{
    QSet<int> liste;
    for (const Connexion &connexion : m_connexions) {
        liste.insert(connexion.appelant.connexion);
    }
    return liste;
}

void Serveur::couper(int compte, const QString &raison, int sauf)
{
    const QList<QWebSocket *> prises = m_connexions.keys();
    for (QWebSocket *prise : prises) {
        const Appelant appelant = m_connexions.value(prise).appelant;
        if (appelant.compte == compte && (!sauf || appelant.connexion != sauf)) {
            oublier(prise);
            prise->close(QWebSocketProtocol::CloseCode(FermetureSession), raison);
        }
    }
}

void Serveur::surveiller()
{
    const QList<QWebSocket *> prises = m_connexions.keys();
    for (QWebSocket *prise : prises) {
        const auto it = m_connexions.constFind(prise);
        if (it == m_connexions.constEnd()) {
            continue;
        }
        if (it->vue.hasExpired(DelaiMort)) {
            oublier(prise);
            prise->abort();
        } else if (it->appelant.expire.isValid() && it->appelant.expire <= QDateTime::currentDateTime()) {
            oublier(prise);
            prise->close(QWebSocketProtocol::CloseCode(FermetureSession),
                QStringLiteral("Votre session a expiré. Reconnectez-vous."));
        } else {
            prise->ping();
        }
    }
}
