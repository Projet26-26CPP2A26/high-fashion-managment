#include "api.h"
#include "horloge.h"
#include "transport.h"
#include <QCoreApplication>
#include <QElapsedTimer>
#include <QJsonArray>
#include <QJsonDocument>
#include <QPointer>
#include <QSemaphore>
#include <QUuid>
#include <memory>

namespace {
constexpr int kDouteMinutes = 30;
constexpr int kGrosEnvoi = 500000;

QString cleDe(const QString &operation, const QJsonObject &args)
{
    return operation + QString::fromUtf8(QJsonDocument(args).toJson(QJsonDocument::Compact));
}

Reponse horsLigne()
{
    Reponse r;
    r.message = QStringLiteral("Connexion au serveur perdue. AUREA se reconnecte dès que possible.");
    return r;
}
}

Api::Api(QObject *parent)
    : QObject(parent)
    , m_transport(new Transport)
{
    qRegisterMetaType<QSet<QString>>();
    m_fil.setObjectName(QStringLiteral("Réseau AUREA"));
    m_transport->moveToThread(&m_fil);
    connect(&m_fil, &QThread::finished, m_transport, &QObject::deleteLater);
    connect(m_transport, &Transport::message, this, &Api::recevoir);
    connect(m_transport, &Transport::coupe, this, [this](int session) {
        if (m_session && session == m_numero) {
            emit lien(false);
        }
    });
    connect(m_transport, &Transport::refuse, this, &Api::finir);
    m_fil.start();
}

Api::~Api()
{
    m_fil.quit();
    m_fil.wait();
}

Api &Api::instance()
{
    static Api *api = new Api(QCoreApplication::instance());
    return *api;
}

void Api::configurer(const ClientConfig &config)
{
    fermerSession();
    QMetaObject::invokeMethod(m_transport, [t = m_transport, config] {
        t->configurer(config);
    });
}

void Api::ouvrirSession(const QByteArray &jeton)
{
    toutOublier();
    m_session = true;
    ++m_numero;
    QMetaObject::invokeMethod(
        m_transport,
        [t = m_transport, jeton, session = m_numero] {
            t->ouvrir(jeton, session);
        },
        Qt::BlockingQueuedConnection);
}

void Api::fermerSession()
{
    m_session = false;
    ++m_numero;
    toutOublier();
    m_doutes.clear();
    QMetaObject::invokeMethod(m_transport, &Transport::fermer, Qt::BlockingQueuedConnection);
}

bool Api::enLigne() const
{
    return m_session && m_transport->etat() == Transport::EnLigne;
}

Reponse Api::envoyer(const QString &operation, const QJsonObject &args, const QString &requete)
{
    if (m_session && m_transport->etat() == Transport::Coupe) {
        return horsLigne();
    }
    class Attente {
    public:
        QSemaphore fini;
        Reponse reponse;
    };
    const auto attente = std::make_shared<Attente>();
    QMetaObject::invokeMethod(m_transport, [t = m_transport, operation, args, requete, attente] {
        t->demander(operation, args, requete, [attente](const Reponse &r) {
            attente->reponse = r;
            attente->fini.release();
        });
    });
    constexpr int delai = 2 * DelaiAppel + 2000;
    const qsizetype poids = args.value("contenu").toString().size();
    if (poids < kGrosEnvoi) {
        if (!attente->fini.tryAcquire(1, delai)) {
            return horsLigne();
        }
    } else {
        // Pièce jointe : la fenêtre reste vivante, sans accepter de clic, le temps qu'un Wi-Fi lent l'envoie.
        QElapsedTimer duree;
        duree.start();
        bool fini = false;
        while (!fini && !duree.hasExpired(delai + poids / 50)) {
            QCoreApplication::processEvents(QEventLoop::ExcludeUserInputEvents);
            fini = attente->fini.tryAcquire(1, 20);
        }
        if (!fini) {
            return horsLigne();
        }
    }
    traiter(operation, attente->reponse);
    return attente->reponse;
}

void Api::traiter(const QString &operation, const Reponse &reponse)
{
    if (reponse.reprise) {
        toutOublier();
    } else if (!reponse.sujets.isEmpty()) {
        oublier(QSet<QString>(reponse.sujets.begin(), reponse.sujets.end()));
    }
    if (m_session && reponse.erreur == Erreur::NonConnecte && !operation.startsWith(QLatin1String("connexion."))) {
        QMetaObject::invokeMethod(
            this,
            [this, session = m_numero, raison = reponse.message] {
                finir(session, raison);
            },
            Qt::QueuedConnection);
    }
}

Reponse Api::appeler(const QString &operation, const QJsonObject &args)
{
    bool deja = false;
    const QString requete = numeroter(operation, args, &deja);
    const Reponse r = envoyer(operation, args, requete);
    douter(operation, args, requete, r, deja);
    return r;
}

// Le même enregistrement, redemandé après une réponse perdue, garde son numéro : le serveur ne le fait pas deux fois.
QString Api::numeroter(const QString &operation, const QJsonObject &args, bool *deja)
{
    const QDateTime limite = QDateTime::currentDateTimeUtc().addSecs(-60 * kDouteMinutes);
    m_doutes.removeIf([&limite](const std::pair<const QString &, Doute &> &d) {
        return d.second.le < limite;
    });
    const QString connue = m_doutes.value(cleDe(operation, args)).requete;
    *deja = !connue.isEmpty();
    return *deja ? connue : QUuid::createUuid().toString(QUuid::WithoutBraces);
}

void Api::douter(const QString &operation, const QJsonObject &args, const QString &requete, const Reponse &reponse,
    bool deja)
{
    if (!m_session || operation.startsWith(QLatin1String("connexion."))) {
        return;
    }
    const QString cle = cleDe(operation, args);
    if (reponse.erreur != Erreur::HorsLigne) {
        m_doutes.remove(cle);
    } else if (!m_doutes.contains(cle) && operation != QLatin1String("seances.enregistrer")) {
        m_doutes.insert(cle, {requete, QDateTime::currentDateTimeUtc()});
    }
    if (deja) {
        toutOublier();
        if (reponse.ok && reponse.deja) {
            emit dejaEnregistre();
        }
    }
}

Reponse Api::lire(const QString &operation, const QJsonObject &args, const QStringList &sujets)
{
    const QString cle = cleDe(operation, args);
    const auto connue = m_memoire.constFind(cle);
    if (connue != m_memoire.constEnd()) {
        Reponse r;
        r.ok = true;
        r.erreur = Erreur::Aucune;
        r.donnees = connue->donnees;
        return r;
    }
    const bool suivie = enLigne();
    const Reponse r = envoyer(operation, args, {});
    if (r.ok && suivie) {
        m_memoire.insert(cle, {r.donnees, sujets});
    }
    return r;
}

void Api::appelerAsync(const QString &operation, const QJsonObject &args, QObject *contexte,
    std::function<void(const Reponse &)> suite)
{
    bool deja = false;
    const QString requete = numeroter(operation, args, &deja);
    const auto livrer = [=, this, cible = QPointer<QObject>(contexte), session = m_numero](const Reponse &r) {
        QMetaObject::invokeMethod(
            this,
            [=, this] {
                if (session == m_numero) {
                    douter(operation, args, requete, r, deja);
                }
                traiter(operation, r);
                if (cible) {
                    suite(r);
                }
            },
            Qt::QueuedConnection);
    };
    if (m_session && m_transport->etat() == Transport::Coupe) {
        livrer(horsLigne());
        return;
    }
    QMetaObject::invokeMethod(m_transport, [t = m_transport, operation, args, requete, livrer] {
        t->demander(operation, args, requete, livrer);
    });
}

void Api::oublier(const QSet<QString> &sujets)
{
    m_memoire.removeIf([&sujets](const std::pair<const QString &, Souvenir &> &souvenir) {
        for (const QString &sujet : std::as_const(souvenir.second.sujets)) {
            if (sujets.contains(sujet)) {
                return true;
            }
        }
        return false;
    });
}

void Api::toutOublier()
{
    m_memoire.clear();
}

void Api::recevoir(int session, const QJsonObject &message)
{
    if (!m_session || session != m_numero) {
        return;
    }
    const int numero = message.value("n").toInt(-1);
    const bool debut = message.contains("bienvenue");
    const bool complet = debut || numero == m_attendu;
    m_attendu = numero + 1;
    if (debut) {
        Horloge::regler(QDateTime::fromString(message.value("heure").toString(), Qt::ISODateWithMs));
        emit lien(true);
    }
    if (message.contains("notification")) {
        emit notification(message.value("notification").toObject());
    }
    QSet<QString> sujets;
    if (!complet || debut) {
        const QStringList tous = Protocole::sujets();
        sujets = QSet<QString>(tous.begin(), tous.end());
    } else {
        const QJsonArray liste = message.value("sujets").toArray();
        for (const QJsonValue &sujet : liste) {
            sujets.insert(sujet.toString());
        }
    }
    if (!sujets.isEmpty()) {
        oublier(sujets);
        emit change(sujets);
    }
}

void Api::finir(int session, const QString &raison)
{
    if (m_session && session == m_numero) {
        fermerSession();
        emit sessionFinie(raison);
    }
}
