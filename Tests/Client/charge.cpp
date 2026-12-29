#include "charge.h"
#include "api.h"
#include "appels.h"
#include "horloge.h"
#include <QCoreApplication>
#include <QElapsedTimer>
#include <QEventLoop>
#include <QJsonDocument>
#include <QThread>
#include <cstdio>

int Charge::poste(const QStringList &reglages)
{
    ClientConfig config;
    config.serveur = reglages.value(0);
    config.https = reglages.value(1).toUShort();
    config.wss = reglages.value(2).toUShort();
    config.empreinte = QByteArray::fromHex(reglages.value(3).toLatin1());
    const int operations = reglages.value(6).toInt();
    Api &api = Api::instance();
    QStringList erreurs;
    int avis = 0, creees = 0;
    QSet<int> uniques;
    QObject::connect(&api, &Api::notification, &api, [&](const QJsonObject &n) {
        ++avis;
        uniques.insert(n.value("id").toInt());
    });
    const auto attendre = [](const std::function<bool()> &condition, int ms) {
        QElapsedTimer duree;
        duree.start();
        while (!condition() && duree.elapsed() < ms) {
            QCoreApplication::processEvents(QEventLoop::AllEvents, 50);
            QThread::msleep(5);
        }
        return condition();
    };
    api.configurer(config);
    QJsonObject session;
    QString erreur;
    if (!Appels::faire("connexion.motdepasse",
            {{"identifiant", reglages.value(4)}, {"motdepasse", reglages.value(5)}, {"poste", "CHARGE"}}, &erreur, &session)) {
        erreurs << erreur;
    } else {
        api.ouvrirSession(session.value("jeton").toString().toLatin1());
        attendre([&] { return api.enLigne(); }, 20000);
        QJsonObject seance;
        if (!Appels::faire("seances.ouvrir", {}, &erreur, &seance)) {
            erreurs << erreur;
        }
        for (int i = 0; i < operations; ++i) {
            const bool demande = i % 2 == 0;
            const bool ok = demande
                ? Appels::faire("demandes.creer",
                    {{"type", "HEURES"}, {"du", Horloge::aujourdhui().addDays(-1 - i).toString(Qt::ISODate)},
                        {"motif", QStringLiteral("charge %1").arg(i)}},
                    &erreur)
                : Appels::faire("seances.enregistrer",
                    {{"id", seance.value("id")}, {"etat", "Actif"}, {"travail", i / 10}, {"pause", 0}, {"inactif", 0},
                        {"horsPoste", 0}},
                    &erreur);
            creees += ok && demande;
            if (!ok) {
                erreurs << erreur;
            }
            QCoreApplication::processEvents();
        }
    }
    int acceptees = 0, refusees = 0;
    const auto toutDecide = [&] {
        acceptees = refusees = 0;
        const QJsonArray liste = Appels::liste("demandes.miennes", {"demandes"});
        for (const QJsonValue &d : liste) {
            acceptees += d["etat"].toString() == QLatin1String("ACCEPTEE");
            refusees += d["etat"].toString() == QLatin1String("REFUSEE");
        }
        return acceptees + refusees == creees && avis >= creees;
    };
    attendre(toutDecide, 200000);
    // Un avis en double arriverait dans la foulée.
    attendre([] { return false; }, 500);
    erreurs.removeDuplicates();
    const QByteArray bilan = QJsonDocument(QJsonObject{{"creees", creees}, {"erreurs", erreurs.join(" | ")}, {"avis", avis},
                                               {"avisUniques", uniques.size()}, {"acceptees", acceptees}, {"refusees", refusees}})
                                 .toJson(QJsonDocument::Compact);
    std::puts(bilan.constData());
    api.fermerSession();
    return 0;
}
