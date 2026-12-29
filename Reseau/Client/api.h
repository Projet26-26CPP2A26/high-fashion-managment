#pragma once
#include "clientconfig.h"
#include "protocole.h"
#include <QDateTime>
#include <QHash>
#include <QJsonObject>
#include <QJsonValue>
#include <QObject>
#include <QSet>
#include <QThread>
#include <atomic>
#include <functional>

class Transport;

class Reponse {
public:
    bool ok = false;
    Erreur erreur = Erreur::HorsLigne;
    QString message;
    QJsonValue donnees;
    QStringList sujets;
    bool reprise = false;
    // Le serveur avait déjà fait cet enregistrement.
    bool deja = false;
};

class Api : public QObject {
    Q_OBJECT
public:
    static constexpr int DelaiAppel = 8000;

    explicit Api(QObject *parent = nullptr);
    ~Api() override;
    static Api &instance();

    void configurer(const ClientConfig &config);
    void ouvrirSession(const QByteArray &jeton);
    void fermerSession();
    bool enLigne() const;

    Reponse appeler(const QString &operation, const QJsonObject &args = {});
    Reponse lire(const QString &operation, const QJsonObject &args, const QStringList &sujets);
    void appelerAsync(const QString &operation, const QJsonObject &args, QObject *contexte,
        std::function<void(const Reponse &)> suite);

signals:
    void change(const QSet<QString> &sujets);
    void lien(bool enLigne);
    void sessionFinie(const QString &raison);
    void dejaEnregistre();
    void notification(const QJsonObject &notification);

private:
    class Souvenir {
    public:
        QJsonValue donnees;
        QStringList sujets;
    };
    // Enregistrement resté sans réponse : le serveur l'a peut-être fait.
    class Doute {
    public:
        QString requete;
        QDateTime le;
    };
    Reponse envoyer(const QString &operation, const QJsonObject &args, const QString &requete);
    QString numeroter(const QString &operation, const QJsonObject &args, bool *deja);
    void douter(const QString &operation, const QJsonObject &args, const QString &requete, const Reponse &reponse,
        bool deja);
    void traiter(const QString &operation, const Reponse &reponse);
    void oublier(const QSet<QString> &sujets);
    void toutOublier();
    void recevoir(int session, const QJsonObject &message);
    void finir(int session, const QString &raison);

    QThread m_fil;
    Transport *m_transport;
    QHash<QString, Souvenir> m_memoire;
    QHash<QString, Doute> m_doutes;
    int m_numero = 0;
    int m_attendu = 0;
    bool m_session = false;
};
