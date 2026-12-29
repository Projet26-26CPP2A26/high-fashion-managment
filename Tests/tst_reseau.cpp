#include "suite.h"
#include "api.h"
#include "serveurdetest.h"
#include <QDir>
#include <QElapsedTimer>
#include <QFileInfo>
#include <QSignalSpy>
#include <QTemporaryDir>
#include <QTest>
#include <stdexcept>

class TestReseau : public QObject {
    Q_OBJECT
private slots:
    void initTestCase()
    {
        QVERIFY2(QFile::exists(QStringLiteral("test.pfx")), "Certificat de test absent : lancez Tests/run.ps1");
        QCOMPARE(QSslSocket::activeBackend(), QStringLiteral("schannel"));
    }

    void appelSimple()
    {
        ServeurDeTest hote;
        hote.operations.ajouter("echo", Acces::Public, false, [](const Appelant &, const QJsonObject &args) {
            return Resultat::reussi(args);
        });
        hote.operations.ajouter("refus", Acces::Public, false, [](const Appelant &, const QJsonObject &) {
            return Resultat::refus(Erreur::Conflit, QStringLiteral("Déjà traité."));
        });
        QVERIFY(hote.demarrer());
        Api api;
        api.configurer(hote.config());
        const Reponse r = api.appeler("echo", {{"a", QStringLiteral("é ' \" ñ")}});
        QVERIFY2(r.ok, qPrintable(r.message));
        QCOMPARE(r.donnees.toObject().value("a").toString(), QStringLiteral("é ' \" ñ"));
        const Reponse refus = api.appeler("refus");
        QVERIFY(!refus.ok);
        QCOMPARE(refus.erreur, Erreur::Conflit);
        QCOMPARE(refus.message, QStringLiteral("Déjà traité."));
    }

    void mauvaiseEmpreinteRefusee()
    {
        ServeurDeTest hote;
        std::atomic_int appels{0};
        hote.operations.ajouter("echo", Acces::Public, false, [&](const Appelant &, const QJsonObject &) {
            ++appels;
            return Resultat::reussi();
        });
        QVERIFY(hote.demarrer());
        ClientConfig config = hote.config();
        config.empreinte[0] = char(config.empreinte[0] ^ 1);
        Api api;
        api.configurer(config);
        const Reponse r = api.appeler("echo", {{"secret", "x"}});
        QVERIFY(!r.ok);
        QVERIFY2(r.message.contains("certificat"), qPrintable(r.message));
        QCOMPARE(appels.load(), 0);
    }

    void mauvaiseEmpreinteSansJeton()
    {
        ServeurDeTest hote;
        std::atomic_int jetons{0};
        hote.identifier = [&](const QByteArray &) {
            ++jetons;
            return Appelant();
        };
        QVERIFY(hote.demarrer());
        ClientConfig config = hote.config();
        config.empreinte = QByteArray(32, 'x');
        Api api;
        api.configurer(config);
        QSignalSpy lien(&api, &Api::lien);
        api.ouvrirSession("employe3");
        QTRY_VERIFY_WITH_TIMEOUT(!lien.isEmpty(), 10000);
        QTest::qWait(3000);
        QVERIFY(!api.enLigne());
        QCOMPARE(jetons.load(), 0);
    }

    void appelEnArrierePlan()
    {
        ServeurDeTest hote;
        hote.operations.ajouter("echo", Acces::Public, false, [](const Appelant &, const QJsonObject &args) {
            return Resultat::reussi(args.value("n"));
        });
        QVERIFY(hote.demarrer());
        Api api;
        api.configurer(hote.config());
        QList<int> recus;
        QObject ecran;
        auto ferme = std::make_unique<QObject>();
        api.appelerAsync("echo", {{"n", 1}}, &ecran, [&](const Reponse &r) { recus << r.donnees.toInt(); });
        api.appelerAsync("echo", {{"n", 2}}, ferme.get(), [&](const Reponse &r) { recus << r.donnees.toInt(); });
        ferme.reset();
        QVERIFY(recus.isEmpty());
        QTRY_COMPARE_WITH_TIMEOUT(recus, QList<int>{1}, 5000);
        QTest::qWait(300);
        QCOMPARE(recus, QList<int>{1});
    }

    void demandeIllisible()
    {
        ServeurDeTest hote;
        std::atomic_int appels{0};
        hote.operations.ajouter("echo", Acces::Public, false, [&](const Appelant &, const QJsonObject &) {
            ++appels;
            return Resultat::reussi();
        });
        QVERIFY(hote.demarrer());
        const auto envoyer = [&](const QByteArray &corps) {
            QSslSocket prise;
            prise.setPeerVerifyMode(QSslSocket::VerifyNone);
            prise.connectToHostEncrypted("127.0.0.1", hote.config().https);
            if (!prise.waitForEncrypted(5000)) {
                return QByteArray("pas de connexion");
            }
            prise.write("POST /api/echo HTTP/1.1\r\nHost: x\r\nContent-Type: application/json\r\nContent-Length: "
                + QByteArray::number(corps.size()) + "\r\n\r\n" + corps);
            QByteArray recu;
            while (!recu.contains("}") && prise.waitForReadyRead(3000)) {
                recu += prise.readAll();
            }
            return recu;
        };
        for (const QByteArray &corps : {QByteArray("{pas du json"), QByteArray("[1,2]")}) {
            const QByteArray recu = envoyer(corps);
            QVERIFY2(recu.startsWith("HTTP/1.1 400"), recu.constData());
            QVERIFY2(recu.contains("\"erreur\":\"invalide\""), recu.constData());
        }
        QCOMPARE(appels.load(), 0);
        QVERIFY(envoyer("{}").startsWith("HTTP/1.1 200"));
        QCOMPARE(appels.load(), 1);
    }

    void lectureEnMemoire()
    {
        ServeurDeTest hote;
        std::atomic_int appels{0};
        hote.operations.ajouter("clients.liste", Acces::Admin, false, [&](const Appelant &, const QJsonObject &) {
            return Resultat::reussi(++appels);
        });
        QVERIFY(hote.demarrer());
        Api api;
        api.configurer(hote.config());
        QSignalSpy lien(&api, &Api::lien), change(&api, &Api::change);
        api.ouvrirSession("admin");
        QTRY_VERIFY_WITH_TIMEOUT(api.enLigne(), 5000);
        QTRY_VERIFY(!change.isEmpty());
        change.clear();
        QCOMPARE(api.lire("clients.liste", {}, {"clients"}).donnees.toInt(), 1);
        QCOMPARE(api.lire("clients.liste", {}, {"clients"}).donnees.toInt(), 1);
        hote.dansLeFil([&] { hote.serveur->diffuser(Resultat::reussi({}, {"matieres"})); });
        QTRY_COMPARE(change.size(), 1);
        QCOMPARE(api.lire("clients.liste", {}, {"clients"}).donnees.toInt(), 1);
        hote.dansLeFil([&] { hote.serveur->diffuser(Resultat::reussi({}, {"clients"})); });
        QTRY_COMPARE(change.size(), 2);
        QCOMPARE(change.last().first().value<QSet<QString>>(), QSet<QString>{"clients"});
        QCOMPARE(api.lire("clients.liste", {}, {"clients"}).donnees.toInt(), 2);
    }

    void ecriturePuisLecture()
    {
        ServeurDeTest hote;
        std::atomic_int valeur{1};
        hote.operations.ajouter("clients.liste", Acces::Admin, false, [&](const Appelant &, const QJsonObject &) {
            return Resultat::reussi(valeur.load());
        });
        hote.operations.ajouter("clients.ajouter", Acces::Admin, true, [&](const Appelant &, const QJsonObject &) {
            ++valeur;
            return Resultat::reussi({}, {"clients"});
        });
        QVERIFY(hote.demarrer());
        Api api;
        api.configurer(hote.config());
        api.ouvrirSession("admin");
        QTRY_VERIFY_WITH_TIMEOUT(api.enLigne(), 5000);
        QCOMPARE(api.lire("clients.liste", {}, {"clients"}).donnees.toInt(), 1);
        QVERIFY(api.appeler("clients.ajouter").ok);
        QCOMPARE(api.lire("clients.liste", {}, {"clients"}).donnees.toInt(), 2);
    }

    void evenementFiltre()
    {
        ServeurDeTest hote;
        QVERIFY(hote.demarrer());
        Api trois, quatre, admin;
        QList<QSignalSpy *> espions;
        for (Api *api : {&trois, &quatre, &admin}) {
            api->configurer(hote.config());
            espions << new QSignalSpy(api, &Api::change);
        }
        trois.ouvrirSession("employe3");
        quatre.ouvrirSession("employe4");
        admin.ouvrirSession("admin");
        for (int i = 0; i < 3; ++i) {
            QTRY_COMPARE_WITH_TIMEOUT(espions[i]->size(), 1, 5000);
        }
        hote.dansLeFil([&] {
            hote.serveur->diffuser(Resultat::reussi({}, {"taches"}, {3}));
            hote.serveur->diffuser(Resultat::reussi({}, {"clients"}));
            hote.serveur->diffuser(Resultat::reussi({}, {"notifications"}, {4}));
        });
        QTRY_COMPARE(espions[2]->size(), 4);
        QTRY_COMPARE(espions[0]->size(), 2);
        QTRY_COMPARE(espions[1]->size(), 2);
        QCOMPARE(espions[0]->last().first().value<QSet<QString>>(), QSet<QString>{"taches"});
        QCOMPARE(espions[1]->last().first().value<QSet<QString>>(), QSet<QString>{"notifications"});
        qDeleteAll(espions);
    }

    void notificationPourUnCompte()
    {
        ServeurDeTest hote;
        QVERIFY(hote.demarrer());
        Api trois, admin;
        trois.configurer(hote.config());
        admin.configurer(hote.config());
        QSignalSpy pourTrois(&trois, &Api::notification), pourAdmin(&admin, &Api::notification);
        trois.ouvrirSession("employe3");
        admin.ouvrirSession("admin");
        QTRY_VERIFY_WITH_TIMEOUT(trois.enLigne() && admin.enLigne(), 5000);
        hote.dansLeFil([&] { hote.serveur->notifier(103, {{"titre", QStringLiteral("Dépôt validé")}}); });
        QTRY_COMPARE(pourTrois.size(), 1);
        QCOMPARE(pourTrois.first().first().toJsonObject().value("titre").toString(), QStringLiteral("Dépôt validé"));
        QTest::qWait(150);
        QCOMPARE(pourAdmin.size(), 0);
    }

    void coupureEtRetour()
    {
        ServeurDeTest hote;
        hote.operations.ajouter("clients.liste", Acces::Admin, false, [](const Appelant &, const QJsonObject &) {
            return Resultat::reussi(1);
        });
        QVERIFY(hote.demarrer());
        Api api;
        api.configurer(hote.config());
        QSignalSpy lien(&api, &Api::lien), change(&api, &Api::change);
        api.ouvrirSession("admin");
        QTRY_VERIFY_WITH_TIMEOUT(api.enLigne(), 5000);
        hote.arreter();
        QTRY_VERIFY_WITH_TIMEOUT(!lien.isEmpty() && !lien.last().first().toBool(), 25000);
        QElapsedTimer duree;
        duree.start();
        const Reponse r = api.appeler("clients.liste");
        QCOMPARE(r.erreur, Erreur::HorsLigne);
        QVERIFY2(duree.elapsed() < 100, qPrintable(QString::number(duree.elapsed())));
        change.clear();
        QVERIFY(hote.demarrer());
        QTRY_VERIFY_WITH_TIMEOUT(api.enLigne(), 20000);
        QTRY_VERIFY(!change.isEmpty());
        QCOMPARE(change.first().first().value<QSet<QString>>().size(), Protocole::sujets().size());
        QVERIFY(api.appeler("clients.liste").ok);
    }

    void cableDebranche()
    {
        ServeurDeTest hote;
        QVERIFY(hote.demarrer());
        ClientConfig config = hote.config();
        Relais cable(hote, config.wss);
        config.wss = cable.port;
        Api api;
        api.configurer(config);
        QSignalSpy lien(&api, &Api::lien);
        api.ouvrirSession("employe3");
        QTRY_VERIFY_WITH_TIMEOUT(api.enLigne(), 5000);
        const auto presents = [&] {
            QSet<int> liste;
            hote.dansLeFil([&] { liste = hote.serveur->presence().employes(); });
            return liste;
        };
        QCOMPARE(presents(), QSet<int>{3});
        cable.debranche = true;
        QTRY_VERIFY_WITH_TIMEOUT(presents().isEmpty(), 40000);
        QTRY_VERIFY_WITH_TIMEOUT(!api.enLigne(), 10000);
        QTRY_VERIFY(!lien.last().first().toBool());
        cable.debranche = false;
        QTRY_VERIFY_WITH_TIMEOUT(api.enLigne(), 20000);
        QCOMPARE(presents(), QSet<int>{3});
    }

    void reponsePerdue()
    {
        ServeurDeTest hote;
        std::atomic_int appels{0};
        QHash<QString, Resultat> faites;
        Relais *cable = nullptr;
        hote.operations.dejaFaite = [&](const Appelant &, const QString &id, Resultat *r) {
            const bool deja = faites.contains(id);
            *r = faites.value(id);
            return deja;
        };
        hote.operations.retenir = [&](const Appelant &, const QString &id, const Resultat &r) {
            faites.insert(id, r);
            return true;
        };
        hote.operations.ajouter("clients.ajouter", Acces::Admin, true, [&](const Appelant &, const QJsonObject &) {
            cable->perdreLaReponse = true;
            return Resultat::reussi(++appels, {"clients"});
        });
        QVERIFY(hote.demarrer());
        ClientConfig config = hote.config();
        Relais relais(hote, config.https);
        cable = &relais;
        config.https = relais.port;
        Api api;
        api.configurer(config);
        api.ouvrirSession("admin");
        QTRY_VERIFY_WITH_TIMEOUT(api.enLigne(), 5000);
        const Reponse r = api.appeler("clients.ajouter", {{"nom", "Nadia"}});
        QVERIFY2(r.ok, qPrintable(r.message));
        QCOMPARE(relais.pertes.load(), 1);
        QCOMPARE(appels.load(), 1);
        QCOMPARE(r.donnees.toInt(), 1);
    }

    // Les deux réponses se perdent : l'écran annonce une coupure, puis la personne clique à nouveau.
    void secondClicApresReponsePerdue()
    {
        ServeurDeTest hote;
        std::atomic_int appels{0};
        std::atomic_bool perdre{true};
        QHash<QString, Resultat> faites;
        Relais *cable = nullptr;
        hote.operations.dejaFaite = [&](const Appelant &, const QString &id, Resultat *r) {
            const bool deja = faites.contains(id);
            *r = faites.value(id);
            cable->perdreLaReponse = deja && perdre;
            return deja;
        };
        hote.operations.retenir = [&](const Appelant &, const QString &id, const Resultat &r) {
            faites.insert(id, r);
            return true;
        };
        hote.operations.ajouter("matieres.mouvement", Acces::Admin, true, [&](const Appelant &, const QJsonObject &) {
            cable->perdreLaReponse = perdre.load();
            return Resultat::reussi(++appels, {"matieres"});
        });
        QVERIFY(hote.demarrer());
        ClientConfig config = hote.config();
        Relais relais(hote, config.https);
        cable = &relais;
        config.https = relais.port;
        Api api;
        api.configurer(config);
        api.ouvrirSession("admin");
        QTRY_VERIFY_WITH_TIMEOUT(api.enLigne(), 5000);
        QSignalSpy dejaFait(&api, &Api::dejaEnregistre);
        const QJsonObject args{{"id", 4}, {"quantite", 10}};
        QCOMPARE(api.appeler("matieres.mouvement", args).erreur, Erreur::HorsLigne);
        perdre = false;
        relais.perdreLaReponse = false;
        QTRY_VERIFY_WITH_TIMEOUT(api.enLigne(), 20000);
        const Reponse r = api.appeler("matieres.mouvement", args);
        QVERIFY2(r.ok, qPrintable(r.message));
        QCOMPARE(appels.load(), 1);
        QCOMPARE(dejaFait.size(), 1);
        // Une fois la réponse reçue, le même mouvement demandé encore est bien un nouveau mouvement.
        QVERIFY(api.appeler("matieres.mouvement", args).ok);
        QCOMPARE(appels.load(), 2);
        QCOMPARE(dejaFait.size(), 1);
    }

    // Le réseau se tait sans se fermer : la coupure est reconnue vite, sans figer l'écran longtemps.
    void reseauMuet()
    {
        ServeurDeTest hote;
        hote.operations.ajouter("clients.liste", Acces::Admin, false, [](const Appelant &, const QJsonObject &) {
            return Resultat::reussi(1);
        });
        QVERIFY(hote.demarrer());
        ClientConfig config = hote.config();
        Relais web(hote, config.https), prise(hote, config.wss);
        config.https = web.port;
        config.wss = prise.port;
        Api api;
        api.configurer(config);
        api.ouvrirSession("admin");
        QTRY_VERIFY_WITH_TIMEOUT(api.enLigne(), 5000);
        QVERIFY(api.appeler("clients.liste").ok);
        web.debranche = true;
        prise.debranche = true;
        QElapsedTimer duree;
        duree.start();
        QCOMPARE(api.appeler("clients.liste").erreur, Erreur::HorsLigne);
        QVERIFY2(duree.elapsed() < 8000, qPrintable(QString::number(duree.elapsed())));
        duree.restart();
        QCOMPARE(api.appeler("clients.liste").erreur, Erreur::HorsLigne);
        QVERIFY2(duree.elapsed() < 100, qPrintable(QString::number(duree.elapsed())));
        web.debranche = false;
        prise.debranche = false;
        QTRY_VERIFY_WITH_TIMEOUT(api.enLigne(), 25000);
        QVERIFY(api.appeler("clients.liste").ok);
    }

    void presenceReelle()
    {
        ServeurDeTest hote;
        QVERIFY(hote.demarrer());
        const auto presents = [&] {
            QSet<int> liste;
            hote.dansLeFil([&] { liste = hote.serveur->presence().employes(); });
            return liste;
        };
        QVERIFY(presents().isEmpty());
        Api premier, second;
        premier.configurer(hote.config());
        second.configurer(hote.config());
        premier.ouvrirSession("employe3");
        second.ouvrirSession("employe3");
        QTRY_VERIFY_WITH_TIMEOUT(premier.enLigne() && second.enLigne(), 5000);
        QCOMPARE(presents(), QSet<int>{3});
        premier.fermerSession();
        QTest::qWait(300);
        QCOMPARE(presents(), QSet<int>{3});
        second.fermerSession();
        QTRY_VERIFY(presents().isEmpty());
    }

    void jetonRefuse()
    {
        ServeurDeTest hote;
        QVERIFY(hote.demarrer());
        Api api;
        api.configurer(hote.config());
        QSignalSpy fin(&api, &Api::sessionFinie);
        api.ouvrirSession("inconnu");
        QTRY_COMPARE_WITH_TIMEOUT(fin.size(), 1, 5000);
        QVERIFY(!api.enLigne());
    }

    void coupureParLeServeur()
    {
        ServeurDeTest hote;
        QVERIFY(hote.demarrer());
        Api api;
        api.configurer(hote.config());
        QSignalSpy fin(&api, &Api::sessionFinie);
        api.ouvrirSession("employe3");
        QTRY_VERIFY_WITH_TIMEOUT(api.enLigne(), 5000);
        hote.dansLeFil([&] { hote.serveur->couper(103, QStringLiteral("Votre compte a été désactivé.")); });
        QTRY_COMPARE(fin.size(), 1);
        QCOMPARE(fin.first().first().toString(), QStringLiteral("Votre compte a été désactivé."));
        QTest::qWait(1500);
        QCOMPARE(fin.size(), 1);
        QVERIFY(!api.enLigne());
    }

    void baseIndisponible()
    {
        ServeurDeTest hote;
        std::atomic_bool base{true};
        std::atomic_int appels{0};
        hote.operations.ajouter("clients.liste", Acces::Admin, false, [&](const Appelant &, const QJsonObject &) {
            return Resultat::reussi(++appels);
        });
        hote.operations.ajouter("serveur.etat", Acces::Public, false, [](const Appelant &, const QJsonObject &) {
            return Resultat::reussi();
        });
        QVERIFY(hote.demarrer());
        hote.dansLeFil([&] {
            hote.serveur->disponible = [&] { return base.load(); };
            hote.serveur->identifier = [&](const QByteArray &j) {
                return base ? hote.identifier(j) : throw std::runtime_error("base");
            };
        });
        Api api;
        api.configurer(hote.config());
        QSignalSpy fin(&api, &Api::sessionFinie);
        api.ouvrirSession("admin");
        QTRY_VERIFY_WITH_TIMEOUT(api.enLigne(), 5000);
        base = false;
        QCOMPARE(api.appeler("clients.liste").erreur, Erreur::Base);
        QVERIFY(api.appeler("serveur.etat").ok);
        QCOMPARE(appels.load(), 0);
        Api second;
        second.configurer(hote.config());
        QSignalSpy finSecond(&second, &Api::sessionFinie);
        second.ouvrirSession("admin");
        QTest::qWait(1500);
        QVERIFY(!second.enLigne());
        base = true;
        QTRY_VERIFY_WITH_TIMEOUT(second.enLigne(), 10000);
        QVERIFY(api.appeler("clients.liste").ok);
        QCOMPARE(fin.size() + finSecond.size(), 0);
    }

    void sessionExpireeFermee()
    {
        ServeurDeTest hote;
        hote.identifier = [](const QByteArray &) {
            Appelant a;
            a.compte = 103;
            a.employe = 3;
            a.connexion = 9;
            a.expire = QDateTime::currentDateTime().addSecs(2);
            return a;
        };
        QVERIFY(hote.demarrer());
        Api api;
        api.configurer(hote.config());
        QSignalSpy fin(&api, &Api::sessionFinie);
        api.ouvrirSession("x");
        QTRY_VERIFY_WITH_TIMEOUT(api.enLigne(), 5000);
        hote.dansLeFil([&] { QCOMPARE(hote.serveur->connexions(), QSet<int>{9}); });
        QTRY_COMPARE_WITH_TIMEOUT(fin.size(), 1, 12000);
    }

    void coupureSaufUnPoste()
    {
        ServeurDeTest hote;
        hote.identifier = [](const QByteArray &jeton) {
            Appelant a;
            a.compte = 103;
            a.connexion = jeton.toInt();
            return a;
        };
        QVERIFY(hote.demarrer());
        Api garde, coupe;
        garde.configurer(hote.config());
        coupe.configurer(hote.config());
        QSignalSpy finGarde(&garde, &Api::sessionFinie), finCoupe(&coupe, &Api::sessionFinie);
        garde.ouvrirSession("1");
        coupe.ouvrirSession("2");
        QTRY_VERIFY_WITH_TIMEOUT(garde.enLigne() && coupe.enLigne(), 5000);
        hote.dansLeFil([&] { hote.serveur->couper(103, "Changé", 1); });
        QTRY_COMPARE(finCoupe.size(), 1);
        QTest::qWait(200);
        QCOMPARE(finGarde.size(), 0);
        QVERIFY(garde.enLigne());
    }

    void calculLentNeBloquePas()
    {
        ServeurDeTest hote;
        hote.operations.ajouterLente("lente", Acces::Public, false, [](const Appelant &, const QJsonObject &) {
            return Operations::Travail([] {
                QThread::msleep(1500);
                return Operations::Suite([] { return Resultat::reussi(7); });
            });
        });
        hote.operations.ajouter("echo", Acces::Public, false, [](const Appelant &, const QJsonObject &) {
            return Resultat::reussi(1);
        });
        QVERIFY(hote.demarrer());
        Api premier, second;
        premier.configurer(hote.config());
        second.configurer(hote.config());
        QVERIFY(second.appeler("echo").ok);
        int recu = 0;
        premier.appelerAsync("lente", {}, this, [&](const Reponse &r) { recu = r.donnees.toInt(); });
        QTest::qWait(400);
        QElapsedTimer duree;
        duree.start();
        QVERIFY(second.appeler("echo").ok);
        QVERIFY2(duree.elapsed() < 500, qPrintable(QString::number(duree.elapsed())));
        QCOMPARE(recu, 0);
        QTRY_COMPARE(recu, 7);
    }

    void configurationLue()
    {
        QTemporaryDir dossier;
        const QString chemin = dossier.filePath("aurea.client.ini");
        const auto ecrire = [&](const QByteArray &texte) {
            QFile f(chemin);
            QVERIFY(f.open(QIODevice::WriteOnly));
            f.write(texte);
        };
        QVERIFY(!ClientConfig::lire(chemin).valide());
        ecrire("[serveur]\nadresse=192.168.1.20\nhttps=9443\nempreinte=" + QByteArray(64, 'a') + "\n");
        const ClientConfig bonne = ClientConfig::lire(chemin);
        QVERIFY2(bonne.valide(), qPrintable(bonne.erreur));
        QCOMPARE(bonne.serveur, QStringLiteral("192.168.1.20"));
        QCOMPARE(bonne.https, quint16(9443));
        QCOMPARE(bonne.wss, quint16(8444));
        QCOMPARE(bonne.empreinte.size(), 32);
        ecrire("[serveur]\nadresse=192.168.1.20\nempreinte=abc\n");
        QVERIFY(!ClientConfig::lire(chemin).valide());
    }

    void configurationCherchee()
    {
        QTemporaryDir dossier;
        QVERIFY(QDir(dossier.path()).mkpath("build/debug"));
        QVERIFY(ClientConfig::chercher(dossier.filePath("build/debug")).isEmpty());
        QFile f(dossier.filePath("aurea.client.ini"));
        QVERIFY(f.open(QIODevice::WriteOnly));
        f.close();
        QCOMPARE(QFileInfo(ClientConfig::chercher(dossier.filePath("build/debug"))).canonicalFilePath(),
            QFileInfo(f.fileName()).canonicalFilePath());
    }
};

SUITE(TestReseau)
#include "tst_reseau.moc"
