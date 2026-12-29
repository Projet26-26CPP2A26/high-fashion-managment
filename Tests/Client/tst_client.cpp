#include "activitystore.h"
#include "api.h"
#include "appels.h"
#include "badgeservice.h"
#include "charge.h"
#include "client.h"
#include "conversions.h"
#include "demande.h"
#include "employeerepository.h"
#include "materialrepository.h"
#include "productionstore.h"
#include "releveenv.h"
#include "vraiserveur.h"
#include <QElapsedTimer>
#include <QJsonDocument>
#include <QSettings>
#include <QSignalSpy>
#include <QSslSocket>
#include <QTemporaryDir>
#include <QTest>

namespace {
const QString kDomaine = QStringLiteral("@client.essai.test");

QByteArray image(const QString &operation)
{
    const Reponse r = Api::instance().appeler(operation);
    return r.ok ? QJsonDocument(r.donnees.isArray() ? QJsonObject{{"liste", r.donnees}} : r.donnees.toObject()).toJson()
                : r.message.toUtf8();
}
}

// L'administrateur utilise l'Api de l'application ; l'employé a la sienne, comme sur un autre PC.
class TestClient : public QObject {
    Q_OBJECT
    VraiServeur serveur;
    EmployeeRepository equipe;
    Employee clara;
    QString identifiant, secret = QStringLiteral("Clara-local-2026");
    QByteArray jetonAdmin;

    Employee creerEmploye(const QString &nom, const QString &specialite = QStringLiteral("Broderie main"))
    {
        Employee e;
        e.setName(nom);
        e.setEmail(QString::number(QDateTime::currentMSecsSinceEpoch()) + kDomaine);
        e.setPosition(EmployeeRepository::positions().first());
        e.setSpecialty(specialite);
        e.setHired(QDate(2021, 3, 1));
        return equipe.addEmployee(e) ? e : Employee();
    }
    // Compte prêt à l'emploi : le mot de passe temporaire est déjà remplacé.
    QString creerCompte(int employe, const QString &login)
    {
        QJsonObject compte;
        QString erreur;
        if (!Appels::faire("comptes.creer", {{"employe", employe}, {"identifiant", login}, {"role", "EMPLOYE"}}, &erreur, &compte)) {
            return erreur;
        }
        Api api;
        api.configurer(serveur.config());
        const Reponse r = connecter(api, login, compte.value("motdepasse").toString());
        if (!r.ok || !r.donnees["temporaire"].toBool()) {
            return r.message + " / connexion temporaire";
        }
        if (api.appeler("taches.miennes").erreur != Erreur::Interdit) {
            return "mot de passe temporaire trop permissif";
        }
        return api.appeler("connexion.changer", {{"ancien", compte.value("motdepasse")}, {"nouveau", secret}}).message;
    }
    static Reponse connecter(Api &api, const QString &login, const QString &motDePasse)
    {
        const Reponse r =
            api.appeler("connexion.motdepasse", {{"identifiant", login}, {"motdepasse", motDePasse}, {"poste", "ESSAI"}});
        if (r.ok) {
            api.ouvrirSession(r.donnees["jeton"].toString().toLatin1());
        }
        return r;
    }

private slots:
    void initTestCase()
    {
        const QString manque = serveur.preparer();
        if (!manque.isEmpty()) {
            QSKIP(qPrintable(manque));
        }
        QVERIFY(serveur.demarrer());
        Api &api = Api::instance();
        api.configurer(serveur.config());
        const Reponse r = connecter(api, VraiServeur::Admin, VraiServeur::Secret);
        QVERIFY2(r.ok, qPrintable(r.message));
        jetonAdmin = r.donnees["jeton"].toString().toLatin1();
        QTRY_VERIFY(api.enLigne());
        for (const Employee &e : equipe.loadEmployees()) {
            if (e.email().endsWith(kDomaine)) {
                equipe.deleteEmployee(e.id());
            }
        }
        clara = creerEmploye(QStringLiteral("Clara d'Arc-Ñuñez"));
        QVERIFY2(clara.id(), qPrintable(equipe.error()));
        identifiant = "essai.clara";
        QCOMPARE(creerCompte(clara.id(), identifiant), QString());
    }
    void cleanupTestCase()
    {
        for (const Employee &e : equipe.loadEmployees()) {
            if (e.email().endsWith(kDomaine)) {
                equipe.deleteEmployee(e.id());
            }
        }
    }

    void absentNestPasEnPanne()
    {
        WorkSession absent;
        absent.state = QStringLiteral("Non connecté");
        QCOMPARE(absent.status(), QStringLiteral("Non connecté"));
        WorkSession coupe;
        coupe.id = 1;
        coupe.state = QStringLiteral("Actif");
        QCOMPARE(coupe.status(), QStringLiteral("PC hors ligne"));
    }

    void employePartage()
    {
        Api autre;
        autre.configurer(serveur.config());
        QVERIFY(connecter(autre, identifiant, secret).ok);
        QTRY_VERIFY(autre.enLigne());
        QCOMPARE(autre.lire("profil.lire", {}, {"employes"}).donnees["nom"].toString(), clara.name());
        QSignalSpy vu(&autre, &Api::change);
        Employee e = equipe.findEmployee(clara.id());
        const Employee ancienne = e;
        e.setBaseLoad(35);
        QVERIFY2(equipe.updateEmployee(e), qPrintable(equipe.error()));
        QTRY_VERIFY(vu.count() > 0);
        QCOMPARE(employeDe(autre.lire("profil.lire", {}, {"employes"}).donnees.toObject()).baseLoad(), 35);
        QVERIFY(!equipe.updateEmployee(ancienne));
        QVERIFY2(equipe.error().contains(QStringLiteral("modifiée par un autre poste")), qPrintable(equipe.error()));
        QVERIFY(autre.appeler("employes.liste").erreur == Erreur::Interdit);
        QVERIFY(autre.appeler("matieres.liste").erreur == Erreur::Interdit);
    }

    void journeeDeTravail()
    {
        // L'application devient le poste de l'employé, puis redevient celui du responsable.
        QVERIFY(equipe.assign(clara.id(), QStringLiteral("Col brodé"), clara.specialty(), 0, 90));
        Api &api = Api::instance();
        QVERIFY(connecter(api, identifiant, secret).ok);
        QTRY_VERIFY(api.enLigne());
        ActivityStore poste;
        WorkSession seance;
        seance.name = clara.reference();
        DayStart jour;
        QVERIFY2(poste.start(seance, &jour), qPrintable(poste.error()));
        QVERIFY(seance.id > 0);
        const QVector<WorkTask> taches = poste.myTasks();
        const auto t = std::find_if(taches.begin(), taches.end(), [](const WorkTask &x) {
            return x.title == QStringLiteral("Col brodé");
        });
        QVERIFY(t != taches.end());
        QCOMPARE(t->planned, 90 * 60);
        QVERIFY2(poste.startTask(t->id), qPrintable(poste.error()));
        QVERIFY2(poste.setSteps(t->id, (1 << t->steps.size()) - 1), qPrintable(poste.error()));
        QTemporaryDir dossier;
        QFile piece(dossier.filePath(QStringLiteral("modèle été.txt")));
        QVERIFY(piece.open(QIODevice::WriteOnly));
        piece.write("fil d'or");
        piece.close();
        QVERIFY2(poste.submit(*t, QStringLiteral("Terminé"), piece.fileName()), qPrintable(poste.error()));
        QString erreur;
        QVERIFY2(Appels::faire("demandes.creer",
                     {{"type", "CONGE"}, {"du", "2027-02-01"}, {"au", "2027-02-03"}, {"motif", "Repos"}}, &erreur),
            qPrintable(erreur));
        QCOMPARE(Demande::miennes(&erreur).size(), 1);

        api.ouvrirSession(jetonAdmin);
        QTRY_VERIFY(api.enLigne());
        ActivityStore bureau;
        const QVector<WorkTask> depots = bureau.pendingReviews();
        const auto d = std::find_if(depots.begin(), depots.end(), [&](const WorkTask &x) {
            return x.id == t->id;
        });
        QVERIFY(d != depots.end());
        QString nom;
        QByteArray contenu;
        QVERIFY2(bureau.readFile(d->attachment, &nom, &contenu), qPrintable(bureau.error()));
        QCOMPARE(nom, QStringLiteral("modèle été.txt"));
        QCOMPARE(contenu, QByteArray("fil d'or"));
        QVERIFY2(bureau.review(d->id, true, 5, QStringLiteral("Bravo")), qPrintable(bureau.error()));
        const QVector<WorkSession> seances = bureau.sessions(Horloge::aujourdhui());
        QVERIFY(std::any_of(seances.begin(), seances.end(), [&](const WorkSession &s) {
            return s.name == clara.reference() && !s.online;
        }));
        const QVector<Demande> demandes = Demande::toutes(&erreur);
        QVERIFY(demandes.size() >= 1 && demandes.first().enAttente());
        QVERIFY(Appels::faire("demandes.decider", {{"id", demandes.first().id}, {"accepte", true}, {"reponse", ""}}));
    }

    // La journée se termine pendant une coupure : tout est rendu à la connexion suivante.
    void finHorsLigne()
    {
        const Employee lea = creerEmploye(QStringLiteral("Léa Coupure"));
        QCOMPARE(creerCompte(lea.id(), "lea.coupure"), QString());
        Api &api = Api::instance();
        QVERIFY(connecter(api, "lea.coupure", secret).ok);
        QTRY_VERIFY(api.enLigne());
        ActivityStore poste;
        WorkSession seance;
        seance.name = lea.reference();
        DayStart jour;
        QVERIFY2(poste.start(seance, &jour), qPrintable(poste.error()));
        seance.work = 90;
        QJsonObject message = ActivityStore::totals(seance);
        message.insert("motif", QStringLiteral("Fin de journée"));
        ActivityStore::keepForLater(seance, message);
        const int premiere = seance.id;
        QVERIFY2(poste.start(seance, &jour), qPrintable(poste.error()));
        QCOMPARE(jour.work, 90);
        api.ouvrirSession(jetonAdmin);
        QTRY_VERIFY(api.enLigne());
        const QVector<WorkSession> seances = ActivityStore().sessions(Horloge::aujourdhui());
        QVERIFY(std::any_of(seances.begin(), seances.end(), [&](const WorkSession &s) {
            return s.id == premiere && s.endReason == QStringLiteral("Fin de journée");
        }));
    }

    void badges()
    {
        BadgeService badges;
        QVERIFY2(badges.assign("DE AD BE 01", clara.id()), qPrintable(badges.error()));
        QCOMPARE(badges.badgeOf(clara.id()), BadgeService::normalize("DE AD BE 01"));
        QVERIFY(badges.holders().contains(clara.id()));
        // Clara vient d'ouvrir sa journée : deux passages en moins de cinq secondes n'en font qu'un.
        QTest::qWait(5500);
        const QString depart = badges.receive("BADGE:DEADBE01");
        QVERIFY2(depart.startsWith("OUT;"), qPrintable(depart));
        QVERIFY(badges.receive("BADGE:DEADBE01").startsWith("WAIT;"));
        QCOMPARE(badges.receive("BADGE:00000001"), QStringLiteral("NO;Badge inconnu"));
        QVERIFY(badges.release(clara.id()));
        QVERIFY(badges.badgeOf(clara.id()).isEmpty());
    }

    void matieresClientsProduction()
    {
        MaterialRepository stock;
        Material soie;
        soie.setName(QStringLiteral("Soie d'essai"));
        soie.setType("Tissu");
        soie.setColor("Ivoire");
        soie.setUnit("m");
        soie.setSupplier("Lyon");
        soie.setLot("LOT-ESSAI-CLIENT");
        soie.setQuantity(10);
        soie.setMinimum(2);
        soie.setPrice(40);
        const Material reste = stock.findLot("LOT-ESSAI-CLIENT");
        if (reste.id()) {
            QVERIFY(stock.deleteMaterial(reste.id()));
        }
        QVERIFY2(stock.addMaterial(soie), qPrintable(stock.error()));
        QVERIFY2(stock.changeQuantity(soie.id(), -2.5), qPrintable(stock.error()));
        QCOMPARE(stock.findMaterial(soie.id()).quantity(), 7.5);
        QVERIFY(!stock.changeQuantity(soie.id(), -100));
        QCOMPARE(stock.findMaterial(soie.id()).quantity(), 7.5);
        QVERIFY(stock.deleteMaterial(soie.id()));

        Client c(-1, QStringLiteral("Élodie Essai"), "elodie" + kDomaine, "20123456", "1990-04-02", "");
        QVERIFY2(c.ajouter(), qPrintable(Client::derniereErreur()));
        const QList<Client> trouves = Client::afficher(QStringLiteral("Élodie Essai"));
        QCOMPARE(trouves.size(), 1);
        const int id = trouves.first().getID();
        Client::Mesure m;
        m.date = "2026-12-01";
        m.poitrine = 90;
        m.taille = 70;
        m.hanches = 95;
        m.epaules = 40;
        m.manche = 60;
        m.hauteur = 170;
        QVERIFY2(Client::ajouterMesure(id, m), qPrintable(Client::derniereErreur()));
        const QList<Client::Mesure> mesures = Client::mesures(id);
        QCOMPARE(mesures.size(), 1);
        QCOMPARE(mesures.first().valeurs(), m.valeurs());
        Client lu;
        QVERIFY(Client::charger(id, lu));
        lu.setTel("20999999");
        QVERIFY2(lu.modifier(), qPrintable(Client::derniereErreur()));
        QVERIFY(!lu.modifier());

        TaskStore production;
        QVERIFY2(production.init(), qPrintable(production.error()));
        QVERIFY(!production.people().isEmpty());
        QVERIFY(Client::supprimer(id));
        QVERIFY(Client::afficher(QStringLiteral("Élodie Essai")).isEmpty());

        QVERIFY(ReleveEnv(21.5, 50, 300).ajouter());
        const QVector<ReleveEnv> releves = ReleveEnv::afficher(1);
        QCOMPARE(releves.size(), 1);
        QCOMPARE(releves.first().temperature(), 21.5);
    }

    void redemarrageDuServeur()
    {
        Api &api = Api::instance();
        const QStringList listes{"employes.liste", "clients.liste", "commandes.liste", "matieres.liste", "production.liste",
            "demandes.liste", "taches.toutes", "notifications.liste"};
        QList<QByteArray> avant;
        for (const QString &l : listes) {
            avant << image(l);
        }
        QSignalSpy lien(&api, &Api::lien);
        serveur.arreter();
        QTRY_VERIFY_WITH_TIMEOUT(!api.enLigne(), 20000);
        QElapsedTimer duree;
        duree.start();
        QVERIFY(api.appeler("employes.liste").erreur == Erreur::HorsLigne);
        QVERIFY(duree.elapsed() < 500);
        QVERIFY(serveur.demarrer());
        QTRY_VERIFY_WITH_TIMEOUT(api.enLigne(), 30000);
        QTRY_VERIFY(!lien.isEmpty() && lien.last().first().toBool());
        for (int i = 0; i < listes.size(); ++i) {
            QCOMPARE(image(listes[i]), avant[i]);
        }
    }

    void sixPostesEnMemeTemps()
    {
        constexpr int kPostes = 5, kOperations = 200;
        QStringList logins;
        for (int i = 0; i < kPostes; ++i) {
            const Employee e = creerEmploye(QStringLiteral("Poste %1").arg(QChar('A' + i)));
            QVERIFY2(e.id(), qPrintable(equipe.error()));
            const QString login = QStringLiteral("essai.poste%1").arg(i + 1);
            QCOMPARE(creerCompte(e.id(), login), QString());
            logins << login;
        }
        MaterialRepository stock;
        Material m;
        m.setName("Charge");
        m.setType("Tissu");
        m.setColor("Noir");
        m.setUnit("m");
        m.setSupplier("Essai");
        m.setLot("LOT-ESSAI-CHARGE");
        m.setQuantity(1000);
        m.setPrice(1);
        const Material reste = stock.findLot(m.lot());
        if (reste.id()) {
            stock.deleteMaterial(reste.id());
        }
        QVERIFY2(stock.addMaterial(m), qPrintable(stock.error()));

        QSet<int> avis;
        int recus = 0;
        const auto suivi = connect(&Api::instance(), &Api::notification, this, [&](const QJsonObject &n) {
            avis.insert(n.value("id").toInt());
            ++recus;
        });
        QList<QProcess *> postes;
        for (const QString &login : logins) {
            auto *p = new QProcess(this);
            const ClientConfig &c = serveur.config();
            p->setProcessChannelMode(QProcess::ForwardedErrorChannel);
            p->start(QCoreApplication::applicationFilePath(),
                {"--charge", c.serveur, QString::number(c.https), QString::number(c.wss), c.empreinte.toHex(), login, secret,
                    QString::number(kOperations)});
            postes << p;
        }
        // Le responsable répond aux demandes et bouge le stock pendant que les cinq postes travaillent.
        const int attendues = kPostes * kOperations / 2;
        int decidees = 0, mouvements = 0;
        QHash<QString, int> acceptees, refusees;
        QString erreur;
        QElapsedTimer duree;
        duree.start();
        while (decidees < attendues && duree.elapsed() < 240000) {
            for (const Demande &d : Demande::toutes(&erreur)) {
                if (!d.enAttente() || !d.motif.startsWith("charge")) {
                    continue;
                }
                const bool accepte = d.id % 2;
                QVERIFY2(Appels::faire("demandes.decider",
                             {{"id", d.id}, {"accepte", accepte}, {"reponse", accepte ? "" : "Non"}}, &erreur),
                    qPrintable(erreur));
                ++decidees;
                ++(accepte ? acceptees : refusees)[d.nom];
                if (mouvements < kOperations) {
                    QVERIFY2(stock.changeQuantity(m.id(), -1), qPrintable(stock.error()));
                    ++mouvements;
                }
            }
            QTest::qWait(20);
        }
        QCOMPARE(decidees, attendues);
        QCOMPARE(mouvements, kOperations);
        for (int i = 0; i < kPostes; ++i) {
            QTRY_VERIFY_WITH_TIMEOUT(postes[i]->state() == QProcess::NotRunning, 60000);
            const QJsonObject r = QJsonDocument::fromJson(postes[i]->readAllStandardOutput()).object();
            QCOMPARE(r.value("erreurs").toString(), QString());
            QCOMPARE(r.value("creees").toInt(), kOperations / 2);
            QCOMPARE(r.value("avis").toInt(), kOperations / 2);
            QCOMPARE(r.value("avisUniques").toInt(), kOperations / 2);
            const QString nom = QStringLiteral("Poste %1").arg(QChar('A' + i));
            QCOMPARE(acceptees[nom] + refusees[nom], kOperations / 2);
            QCOMPARE(r.value("acceptees").toInt(), acceptees[nom]);
            QCOMPARE(r.value("refusees").toInt(), refusees[nom]);
        }
        QTRY_COMPARE(recus, attendues);
        QCOMPARE(avis.size(), attendues);
        disconnect(suivi);
        QCOMPARE(stock.findMaterial(m.id()).quantity(), 1000.0 - kOperations);
        QVERIFY(stock.deleteMaterial(m.id()));
        qInfo() << "6 postes," << (kPostes + 1) * kOperations << "opérations et" << decidees << "réponses en"
                << duree.elapsed() / 1000 << "s";
    }

    void ficheSupprimee()
    {
        const Employee e = creerEmploye("Bref Passage");
        QCOMPARE(creerCompte(e.id(), "essai.bref"), QString());
        Api autre;
        autre.configurer(serveur.config());
        QVERIFY(connecter(autre, "essai.bref", secret).ok);
        QTRY_VERIFY(autre.enLigne());
        QSignalSpy fin(&autre, &Api::sessionFinie);
        QVERIFY(equipe.deleteEmployee(e.id()));
        QTRY_COMPARE(fin.count(), 1);
        QVERIFY(fin.first().first().toString().contains(QStringLiteral("supprimée")));
        QVERIFY(!connecter(autre, "essai.bref", secret).ok);
    }
};

int main(int argc, char *argv[])
{
    QCoreApplication app(argc, argv);
    QCoreApplication::setOrganizationName("AUREA_essais");
    QCoreApplication::setApplicationName("Client");
    QSslSocket::setActiveBackend(QStringLiteral("schannel"));
    if (app.arguments().value(1) == QLatin1String("--charge")) {
        return Charge::poste(app.arguments().mid(2));
    }
    qputenv("QT_FORCE_STDERR_LOGGING", "1");
    TestClient essai;
    return QTest::qExec(&essai, argc, argv);
}

#include "tst_client.moc"
