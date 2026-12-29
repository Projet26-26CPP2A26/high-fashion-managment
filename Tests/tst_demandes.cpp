#include "suite.h"
#include "activite.h"
#include "api.h"
#include "basedetest.h"
#include "comptes.h"
#include "notifications.h"
#include "registre.h"
#include "serveurdetest.h"
#include <QJsonArray>
#include <QSignalSpy>
#include <memory>

namespace {
const char *kDomaine = "%@demandes.test";
}

class TestDemandes : public QObject {
    Q_OBJECT
    std::unique_ptr<Operations> ops;
    std::unique_ptr<Activite> activite;
    std::unique_ptr<Comptes> comptes;
    int requete = 0, employe = 0, compteEmploye = 0, admin1 = 0, admin2 = 0;

    static int compte(const QString &identifiant, const QString &role, int employe = 0)
    {
        const int id = Base::suivant(QStringLiteral("comptes"));
        Base::executer("INSERT INTO comptes(id, identifiant, role, employee_id, sel, hache, iterations, temporaire) "
                       "VALUES(?, ?, ?, ?, '00', '00', 1, 0)",
            {id, identifiant, role, employe ? QVariant(employe) : QVariant(QMetaType::fromType<int>())});
        return id;
    }
    Appelant patron(int compte = 0) const
    {
        Appelant a;
        a.compte = compte ? compte : admin1;
        a.admin = true;
        a.connexion = a.compte;
        return a;
    }
    Appelant personne() const
    {
        Appelant a;
        a.compte = compteEmploye;
        a.employe = employe;
        a.connexion = compteEmploye;
        return a;
    }
    Resultat faire(const QString &op, const Appelant &a, const QJsonObject &args = {})
    {
        return ops->executer(op, a, args, QStringLiteral("d%1").arg(++requete));
    }
    QJsonArray avis(const Appelant &a)
    {
        return faire("notifications.liste", a).donnees.toArray();
    }
    static QJsonObject conge(int de = 3, int a = 6)
    {
        const QDate jour = QDate::currentDate();
        return {{"type", "CONGE"}, {"du", jour.addDays(de).toString(Qt::ISODate)},
            {"au", jour.addDays(a).toString(Qt::ISODate)}, {"motif", "Mariage de ma sœur"}};
    }
    int demander(const QJsonObject &args = conge())
    {
        return faire("demandes.creer", personne(), args).donnees.toObject().value("id").toInt();
    }
    static void nettoyer()
    {
        Base::executer("DELETE FROM employees WHERE email LIKE ?", {kDomaine});
        Base::executer("DELETE FROM comptes WHERE identifiant LIKE 'demandes.%'");
    }
    void preparer(Operations &o)
    {
        o.debut = Base::debut;
        o.valider = Base::valider;
        o.annuler = Base::annuler;
        activite = std::make_unique<Activite>();
        activite->enregistrer(o);
        comptes = std::make_unique<Comptes>();
        comptes->enregistrer(o);
        Registre::employes(o, *comptes);
        Registre::demandes(o);
    }

private slots:
    void initTestCase()
    {
        OUVRIR_BASE()
    }
    void init()
    {
        nettoyer();
        employe = Base::suivant(QStringLiteral("employees"));
        Base::executer("INSERT INTO employees(id, name, email, position, specialty, hired, available, base_load) "
                       "VALUES(?, 'Clara Demande', 'clara@demandes.test', 'Brodeur', 'Broderie main', ?, 1, 10)",
            {employe, QDate(2020, 1, 6)});
        admin1 = compte("demandes.admin1", "ADMIN");
        admin2 = compte("demandes.admin2", "ADMIN");
        compteEmploye = compte("demandes.clara", "EMPLOYE", employe);
        ops = std::make_unique<Operations>();
        preparer(*ops);
    }
    void cleanupTestCase()
    {
        if (ops) {
            nettoyer();
        }
        Base::fermer();
    }

    void demandeNotifieAdmin()
    {
        const Resultat r = faire("demandes.creer", personne(), conge());
        QVERIFY2(r.ok(), qPrintable(r.message));
        QCOMPARE(r.avis.size(), BaseDeTest::compter("comptes", "role = 'ADMIN' AND actif = 1"));
        for (const int admin : {admin1, admin2}) {
            const QJsonArray liste = avis(patron(admin));
            QCOMPARE(liste.size(), 1);
            QCOMPARE(liste.first().toObject().value("lue").toBool(true), false);
            QVERIFY(liste.first().toObject().value("texte").toString().contains("Clara Demande"));
        }
        QVERIFY(avis(personne()).isEmpty());
        QVERIFY(faire("notifications.lues", patron()).ok());
        QCOMPARE(avis(patron()).first().toObject().value("lue").toBool(), true);
        QCOMPARE(avis(patron(admin2)).first().toObject().value("lue").toBool(true), false);
    }

    void decisionUnique()
    {
        const int id = demander();
        QVERIFY(id > 0);
        QVERIFY(faire("demandes.decider", patron(), {{"id", id}, {"accepte", true}}).ok());
        QCOMPARE(faire("demandes.decider", patron(admin2), {{"id", id}, {"accepte", false}, {"reponse", "Non"}}).erreur,
            Erreur::Conflit);
        QCOMPARE(faire("demandes.miennes", personne()).donnees.toArray().first().toObject().value("etat").toString(),
            QStringLiteral("ACCEPTEE"));
        QCOMPARE(faire("demandes.decider", patron(), {{"id", 999999999}, {"accepte", true}}).erreur, Erreur::Introuvable);
    }

    void reponseVueParEmploye()
    {
        const int id = demander();
        QCOMPARE(faire("demandes.decider", patron(), {{"id", id}, {"accepte", false}}).erreur, Erreur::Invalide);
        const Resultat r =
            faire("demandes.decider", patron(), {{"id", id}, {"accepte", false}, {"reponse", "Collection à livrer"}});
        QVERIFY2(r.ok(), qPrintable(r.message));
        QCOMPARE(r.avis.size(), 1);
        QCOMPARE(r.avis.first().first, compteEmploye);
        QVERIFY(avis(personne()).first().toObject().value("texte").toString().contains("Collection à livrer"));
        QCOMPARE(faire("demandes.miennes", personne()).donnees.toArray().first().toObject().value("reponse").toString(),
            QStringLiteral("Collection à livrer"));
    }

    void congeInverse()
    {
        QCOMPARE(faire("demandes.creer", personne(), conge(6, 3)).erreur, Erreur::Invalide);
        QJsonObject sansDate = conge();
        sansDate.remove("du");
        QCOMPARE(faire("demandes.creer", personne(), sansDate).erreur, Erreur::Invalide);
        QCOMPARE(faire("demandes.creer", personne(), {{"type", "AUGMENTATION"}}).erreur, Erreur::Invalide);
        QJsonObject futur = conge(2, 2);
        futur.insert("type", "HEURES");
        QCOMPARE(faire("demandes.creer", personne(), futur).erreur, Erreur::Invalide);
        QCOMPARE(BaseDeTest::compter("demandes", "employee_id = ?", {employe}), 0);
    }

    void pasDeDoublon()
    {
        const Resultat un = ops->executer("demandes.creer", personne(), conge(), "rejeu");
        const Resultat deux = ops->executer("demandes.creer", personne(), conge(), "rejeu");
        QVERIFY(un.ok() && deux.ok());
        QCOMPARE(deux.donnees, un.donnees);
        QVERIFY(deux.avis.isEmpty());
        QCOMPARE(BaseDeTest::compter("demandes", "employee_id = ?", {employe}), 1);
        QCOMPARE(avis(patron()).size(), 1);
        QVERIFY(demander({{"type", "TACHE"}}) > 0);
        QCOMPARE(faire("demandes.creer", personne(), {{"type", "TACHE"}}).erreur, Erreur::Conflit);
    }

    void activiteNotifie()
    {
        const Resultat r = faire("affectations.ajouter", patron(),
            {{"employe", employe}, {"titre", "Broder le col"}, {"specialite", "Broderie main"}, {"heures", 2}});
        QVERIFY2(r.ok(), qPrintable(r.message));
        QCOMPARE(avis(personne()).size(), 1);
        const int tache = r.donnees.toObject().value("id").toInt();
        QVERIFY(faire("taches.demarrer", personne(), {{"id", tache}}).ok());
        QVERIFY(faire("taches.etapes", personne(), {{"id", tache}, {"faites", 7}}).ok());
        QVERIFY(faire("taches.deposer", personne(), {{"id", tache}, {"note", "Fini"}}).ok());
        QCOMPARE(avis(patron()).size(), 1);
        QVERIFY(faire("taches.revoir", patron(), {{"id", tache}, {"accepte", true}, {"note", 5}}).ok());
        QCOMPARE(avis(personne()).size(), 2);
        QVERIFY(faire("badges.scanner", patron(), {{"uid", "DEAD0099"}}).ok());
        QCOMPARE(avis(patron()).size(), 2);
        Base::executer("DELETE FROM badge_scans WHERE uid_badge = 'DEAD0099'");
        Base::executer("DELETE FROM passages WHERE detail = 'DEAD0099'");
    }

    void refusDeConnexionNote()
    {
        QStringList notes;
        comptes->refusee = [&notes](const QString &libelle, const QString &via, const QString &detail) {
            notes << libelle + '|' + via + '|' + detail;
        };
        faire("connexion.motdepasse", {}, {{"identifiant", "Demandes.Clara"}, {"motdepasse", "faux"}});
        faire("connexion.motdepasse", {}, {{"identifiant", "MonMotDePasse!"}, {"motdepasse", "faux"}});
        QCOMPARE(notes.size(), 2);
        QVERIFY(notes[0].contains("demandes.clara"));
        // Un mot de passe tapé dans la mauvaise case ne doit jamais être écrit dans le journal.
        QVERIFY(!notes[1].contains("motdepasse", Qt::CaseInsensitive));
    }

    void avisEnDirect()
    {
        const int employeDirect = employe, patronDirect = admin1, clara = compteEmploye;
        Base::fermer();
        ServeurDeTest hote;
        QString probleme;
        hote.identifier = [=](const QByteArray &jeton) {
            Appelant a;
            a.compte = jeton == "admin" ? patronDirect : clara;
            a.admin = jeton == "admin";
            a.employe = a.admin ? 0 : employeDirect;
            a.connexion = a.compte;
            return a;
        };
        hote.dansLeFil([&] {
            probleme = BaseDeTest::ouvrir();
            preparer(hote.operations);
        });
        QVERIFY2(probleme.isEmpty(), qPrintable(probleme));
        QVERIFY(hote.demarrer());
        {
            Api patron, brodeuse;
            for (Api *api : {&patron, &brodeuse}) {
                api->configurer(hote.config());
            }
            patron.ouvrirSession("admin");
            brodeuse.ouvrirSession("clara");
            QTRY_VERIFY(patron.enLigne() && brodeuse.enLigne());
            const auto nonLues = [](Api &api) {
                return api.lire("notifications.liste", {}, {"notifications"}).donnees.toArray().size();
            };
            QCOMPARE(nonLues(patron), 0);
            QSignalSpy arrivees(&patron, &Api::notification), reponses(&brodeuse, &Api::notification);
            const Reponse r = brodeuse.appeler("demandes.creer", conge());
            QVERIFY2(r.ok, qPrintable(r.message));
            QTRY_COMPARE_WITH_TIMEOUT(arrivees.size(), 1, 1000);
            QTRY_COMPARE_WITH_TIMEOUT(nonLues(patron), 1, 1000);
            QVERIFY(patron.appeler("demandes.decider", {{"id", r.donnees.toObject().value("id")}, {"accepte", true}}).ok);
            QTRY_COMPARE_WITH_TIMEOUT(reponses.size(), 1, 1000);
            patron.fermerSession();
            patron.ouvrirSession("admin");
            QTRY_VERIFY(patron.enLigne());
            QCOMPARE(nonLues(patron), 1);
        }
        hote.arreter();
        hote.dansLeFil([] { Base::fermer(); });
        QVERIFY(Base::prete());
    }
};

SUITE(TestDemandes)
#include "tst_demandes.moc"
