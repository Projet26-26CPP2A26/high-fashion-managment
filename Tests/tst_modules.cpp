#include "suite.h"
#include "basedetest.h"
#include "conversions.h"
#include "registre.h"
#include <QJsonArray>
#include <memory>

class TestModules : public QObject {
    Q_OBJECT
    std::unique_ptr<Operations> ops;
    int requete = 0, client = 0;

    static Appelant admin(int connexion = 1)
    {
        Appelant a;
        a.compte = 1;
        a.admin = true;
        a.connexion = connexion;
        return a;
    }
    Resultat faire(const QString &op, const QJsonObject &args = {}, const Appelant &a = admin())
    {
        return ops->executer(op, a, args, QStringLiteral("m%1").arg(++requete));
    }
    static QJsonObject trouver(const Resultat &r, int id)
    {
        const QJsonArray liste = r.donnees.toArray();
        for (const QJsonValue &v : liste) {
            if (v.toObject().value("id").toInt() == id) {
                return v.toObject();
            }
        }
        return {};
    }
    static QJsonObject ficheClient(const QString &nom = QStringLiteral("Zoé Lefèvre"))
    {
        return {{"nom", nom}, {"mail", nom.toLower().remove(' ').remove("é").remove("è") + "@modules.test"},
            {"tel", "0612345678"}, {"naissance", "1990-05-12"}, {"mensuration", ""}, {"categorie", "Standard"}};
    }
    int matiere(double quantite, const QString &lot, double seuil = 1)
    {
        const Resultat r = faire("matieres.ajouter",
            {{"nom", "Soie d'essai"}, {"type", "Soie"}, {"couleur", "Écru"}, {"quantite", quantite}, {"seuil", seuil},
                {"unite", "m"}, {"prix", 42.5}, {"fournisseur", "Maison Test"}, {"lot", "ESSAI-" + lot}});
        return r.donnees.toObject().value("id").toInt();
    }
    double stock(int id)
    {
        return trouver(faire("matieres.liste"), id).value("quantite").toDouble();
    }
    QJsonObject ficheCommande(double montant = 1200) const
    {
        return {{"client", client}, {"modele", "Robe d'essai"}, {"montant", montant}, {"acompte", 100},
            {"date", QDate::currentDate().toString(Qt::ISODate)},
            {"livraison", QDate::currentDate().addDays(20).toString(Qt::ISODate)}, {"statut", "En attente"}};
    }
    static void nettoyer()
    {
        Base::executer("DELETE FROM clients WHERE mail LIKE '%@modules.test'");
        Base::executer("DELETE FROM materials WHERE lot LIKE 'ESSAI-%'");
    }

private slots:
    void initTestCase()
    {
        OUVRIR_BASE()
    }
    void init()
    {
        nettoyer();
        ops = std::make_unique<Operations>();
        ops->debut = Base::debut;
        ops->valider = Base::valider;
        ops->annuler = Base::annuler;
        Registre::clients(*ops);
        Registre::commandes(*ops);
        Registre::matieres(*ops);
        Registre::production(*ops);
        const Resultat r = faire("clients.ajouter", ficheClient());
        QVERIFY2(r.ok(), qPrintable(r.message));
        client = r.donnees.toObject().value("id").toInt();
    }
    void cleanupTestCase()
    {
        if (ops) {
            nettoyer();
        }
        Base::fermer();
    }

    void deuxSortiesSimultanees()
    {
        const int id = matiere(10, "A");
        QVERIFY(id > 0);
        const Resultat un = faire("matieres.mouvement", {{"id", id}, {"delta", -6}}, admin(1));
        const Resultat deux = faire("matieres.mouvement", {{"id", id}, {"delta", -6}}, admin(2));
        QVERIFY2(un.ok(), qPrintable(un.message));
        QCOMPARE(deux.erreur, Erreur::Conflit);
        QCOMPARE(deux.message, QStringLiteral("Stock insuffisant pour cette sortie."));
        QCOMPARE(stock(id), 4.0);
    }

    void ficheMatierePerimee()
    {
        const int id = matiere(10, "B");
        QJsonObject fiche = trouver(faire("matieres.liste"), id);
        QVERIFY(faire("matieres.mouvement", {{"id", id}, {"delta", -3}}).ok());
        fiche.insert("prix", 50);
        QCOMPARE(faire("matieres.modifier", fiche).erreur, Erreur::Conflit);
        QCOMPARE(stock(id), 7.0);
    }

    void devisToutOuRien()
    {
        const int assez = matiere(10, "C"), court = matiere(2, "D");
        const int avant = BaseDeTest::compter("commandes");
        const Resultat refus = faire("commandes.creerDepuisDevis",
            {{"commande", ficheCommande()},
                {"lignes", QJsonArray{QJsonObject{{"matiere", assez}, {"quantite", 4}},
                               QJsonObject{{"matiere", court}, {"quantite", 5}}}}});
        QCOMPARE(refus.erreur, Erreur::Conflit);
        QVERIFY(refus.message.contains("Soie d'essai"));
        QCOMPARE(BaseDeTest::compter("commandes"), avant);
        QCOMPARE(BaseDeTest::compter("commande_matieres", "matiere_id IN (?, ?)", {assez, court}), 0);
        QCOMPARE(stock(assez), 10.0);
        const Resultat ok = faire("commandes.creerDepuisDevis",
            {{"commande", ficheCommande()},
                {"lignes", QJsonArray{QJsonObject{{"matiere", assez}, {"quantite", 9.5}}}}});
        QVERIFY2(ok.ok(), qPrintable(ok.message));
        QCOMPARE(stock(assez), 0.5);
        QCOMPARE(ok.donnees.toObject().value("bas").toArray().size(), 1);
    }

    void scoreRecalcule()
    {
        const Resultat r = faire("commandes.ajouter", ficheCommande(9500));
        QVERIFY2(r.ok(), qPrintable(r.message));
        QVERIFY(r.sujets.contains("clients") && r.sujets.contains("commandes"));
        QVERIFY(r.donnees.toObject().value("devientVip").toBool());
        const QJsonObject fiche = trouver(faire("clients.liste"), client);
        QCOMPARE(fiche.value("score").toInt(), 105);
        QCOMPARE(fiche.value("categorie").toString(), QStringLiteral("VIP"));
    }

    void conflitCommande()
    {
        const int id = faire("commandes.ajouter", ficheCommande()).donnees.toObject().value("id").toInt();
        QJsonObject a = trouver(faire("commandes.liste"), id), b = a;
        a.insert("statut", "En cours");
        b.insert("modele", "Autre robe");
        QVERIFY(faire("commandes.modifier", a, admin(1)).ok());
        QCOMPARE(faire("commandes.modifier", b, admin(2)).erreur, Erreur::Conflit);
        QCOMPARE(trouver(faire("commandes.liste"), id).value("modele").toString(), QStringLiteral("Robe d'essai"));
    }

    void clientMailUnique()
    {
        QCOMPARE(faire("clients.ajouter", ficheClient()).erreur, Erreur::Conflit);
        QJsonObject invalide = ficheClient("Yann");
        invalide.insert("tel", "abc");
        QCOMPARE(faire("clients.ajouter", invalide).erreur, Erreur::Invalide);
        QVERIFY(faire("clients.supprimer", {{"id", client}}).ok());
        QCOMPARE(faire("clients.supprimer", {{"id", client}}).erreur, Erreur::Introuvable);
    }

    void mesuresEtResume()
    {
        const QJsonObject mesure{{"client", client}, {"poitrine", 90.5}, {"taille", 70}, {"hanches", 95},
            {"epaules", 40}, {"manche", 60}, {"hauteur", 170}};
        QVERIFY(faire("mesures.ajouter", mesure).ok());
        QCOMPARE(trouver(faire("clients.liste"), client).value("mensuration").toString(), QStringLiteral("P91 / T70 / H95"));
        QJsonObject lue;
        const QJsonArray toutes = faire("mesures.liste").donnees.toArray();
        for (const QJsonValue &v : toutes) {
            if (v.toObject().value("client").toInt() == client) {
                lue = v.toObject();
            }
        }
        QCOMPARE(lue.value("poitrine").toDouble(), 90.5);
        QJsonObject future = lue;
        future.insert("date", QDate::currentDate().addDays(2).toString(Qt::ISODate));
        QCOMPARE(faire("mesures.modifier", future).erreur, Erreur::Invalide);
        QVERIFY(faire("mesures.supprimer", {{"id", lue.value("id")}}).ok());
        QCOMPARE(trouver(faire("clients.liste"), client).value("mensuration").toString(), QStringLiteral("Aucune mesure"));
    }

    void tacheDeProduction()
    {
        const int commande = faire("commandes.ajouter", ficheCommande()).donnees.toObject().value("id").toInt();
        const QJsonObject tache{{"commande", commande}, {"etape", "Patronage"}, {"employe", 0},
            {"debut", QDate::currentDate().toString(Qt::ISODate)},
            {"fin", QDate::currentDate().addDays(3).toString(Qt::ISODate)}, {"priorite", "Haute"}, {"avancement", 10}};
        const Resultat r = faire("production.ajouter", tache);
        QVERIFY2(r.ok(), qPrintable(r.message));
        const int id = r.donnees.toObject().value("id").toInt();
        QJsonObject lue = trouver(faire("production.liste"), id);
        QCOMPARE(lue.value("priorite").toString(), QStringLiteral("Haute"));
        lue.insert("avancement", 60);
        QVERIFY(faire("production.modifier", lue).ok());
        QCOMPARE(faire("production.modifier", lue).erreur, Erreur::Conflit);
        lue.insert("fin", "2001-01-01");
        QCOMPARE(faire("production.modifier", lue).erreur, Erreur::Invalide);
        QVERIFY(faire("commandes.supprimer", {{"id", commande}}).ok());
        QVERIFY(trouver(faire("production.liste"), id).isEmpty());
    }

    void releves()
    {
        QVERIFY(faire("environnement.ajouter", {{"temperature", 21.5}, {"humidite", 55}, {"lumiere", 300}}).ok());
        const QJsonArray liste = faire("environnement.liste", {{"n", 5}}).donnees.toArray();
        QVERIFY(liste.size() >= 1 && liste.size() <= 5);
        QCOMPARE(liste.last().toObject().value("temperature").toDouble(), 21.5);
    }

    void employeExclu()
    {
        Appelant a;
        a.compte = 9;
        a.employe = 3;
        QVERIFY(ops->noms().size() > 15);
        for (const QString &nom : ops->noms()) {
            QVERIFY2(faire(nom, {}, a).erreur == Erreur::Interdit, qPrintable(nom));
        }
    }
};

SUITE(TestModules)
#include "tst_modules.moc"
