#include "suite.h"
#include "activite.h"
#include "api.h"
#include "basedetest.h"
#include "comptes.h"
#include "conversions.h"
#include "registre.h"
#include "serveurdetest.h"
#include <QJsonArray>
#include <QSignalSpy>
#include <memory>

namespace {
const char *kDomaine = "%@activite.test";

Appelant responsable(int connexion = 1)
{
    Appelant a;
    a.compte = 1;
    a.admin = true;
    a.connexion = connexion;
    return a;
}
Appelant employe(int id, int connexion = 0)
{
    Appelant a;
    a.compte = 100000 + id;
    a.employe = id;
    a.connexion = connexion ? connexion : 500 + id;
    return a;
}

int creerEmploye(const QString &nom)
{
    const int id = Base::suivant(QStringLiteral("employees"));
    Base::executer(QStringLiteral("INSERT INTO employees(id, name, email, position, specialty, hired, available, "
                                  "base_load) VALUES(?, ?, ?, 'Brodeur', 'Broderie main', ?, 1, 10)"),
        {id, nom, nom.toLower() + "@activite.test", QDate(2020, 1, 6)});
    return id;
}
void nettoyer()
{
    Base::executer("DELETE FROM badge_scans WHERE employee_id IN (SELECT id FROM employees WHERE email LIKE ?)",
        {kDomaine});
    Base::executer("DELETE FROM passages WHERE employee_id IN (SELECT id FROM employees WHERE email LIKE ?)", {kDomaine});
    Base::executer("DELETE FROM journal WHERE employee_id IN (SELECT id FROM employees WHERE email LIKE ?)", {kDomaine});
    Base::executer("DELETE FROM employees WHERE email LIKE ?", {kDomaine});
}
QByteArray pdf(int taille)
{
    QByteArray octets = "%PDF-1.7\n";
    octets.resize(taille);
    for (int i = 9; i < taille; ++i) {
        octets[i] = char((i * 31) ^ (i >> 8));
    }
    return octets;
}
}

class TestActivite : public QObject {
    Q_OBJECT
    std::unique_ptr<Operations> ops;
    std::unique_ptr<Activite> activite;
    QSet<int> branches;
    QDateTime horloge;
    int requete = 0, anna = 0, brice = 0;

    Resultat faire(const QString &op, const Appelant &a, const QJsonObject &args = {})
    {
        return ops->executer(op, a, args, QStringLiteral("a%1").arg(++requete));
    }
    QJsonObject ouvrir(const Appelant &a)
    {
        branches.insert(a.connexion);
        const Resultat r = faire("seances.ouvrir", a);
        return r.ok() ? r.donnees.toObject() : QJsonObject();
    }
    QJsonObject seance(int employe)
    {
        const QJsonArray liste =
            faire("seances.liste", responsable(), {{"jour", horloge.date().toString(Qt::ISODate)}}).donnees.toArray();
        for (const QJsonValue &v : liste) {
            if (v.toObject().value("employe").toInt() == employe) {
                return v.toObject();
            }
        }
        return {};
    }
    int nouvelleTache(int employe, const QString &titre = QStringLiteral("Broder le col"))
    {
        const Resultat r = faire("affectations.ajouter", responsable(),
            {{"employe", employe}, {"titre", titre}, {"specialite", "Broderie main"}, {"heures", 2}});
        return r.donnees.toObject().value("id").toInt();
    }
    Resultat deposer(int employe, int tache, const QString &nom = {}, const QByteArray &contenu = {})
    {
        faire("taches.etapes", ::employe(employe), {{"id", tache}, {"faites", 7}});
        return faire("taches.deposer", ::employe(employe),
            {{"id", tache}, {"note", "Terminé, fil de soie écru."}, {"passe", 1200}, {"nom", nom},
                {"contenu", QString::fromLatin1(contenu.toBase64())}});
    }

private slots:
    void initTestCase()
    {
        OUVRIR_BASE()
    }
    void init()
    {
        nettoyer();
        anna = creerEmploye("Anna");
        brice = creerEmploye("Brice");
        branches.clear();
        horloge = QDateTime(QDate::currentDate(), QTime(9, 0));
        ops = std::make_unique<Operations>();
        ops->debut = Base::debut;
        ops->valider = Base::valider;
        ops->annuler = Base::annuler;
        activite = std::make_unique<Activite>();
        activite->heure = [this] { return horloge; };
        activite->connexions = [this] { return branches; };
        activite->enregistrer(*ops);
    }
    void cleanupTestCase()
    {
        if (ops) {
            nettoyer();
        }
        Base::fermer();
    }

    void premiereSeance()
    {
        const QJsonObject s = ouvrir(employe(anna));
        QVERIFY(s.value("id").toInt() > 0);
        QCOMPARE(s.value("avant").toInt(), 0);
        QVERIFY(faire("taches.miennes", employe(anna)).donnees.toObject().value("taches").toArray().size() > 0);
        QCOMPARE(BaseDeTest::compter("pointages", "employee_id = ? AND arrivee = '09:00' AND depart IS NULL", {anna}), 1);
        QCOMPARE(BaseDeTest::compter("passages", "employee_id = ? AND genre = 'ARRIVEE'", {anna}), 1);
    }

    void tacheDAutrui()
    {
        const int tache = nouvelleTache(anna);
        QVERIFY(faire("taches.demarrer", employe(anna), {{"id", tache}}).ok());
        QCOMPARE(deposer(brice, tache).erreur, Erreur::Introuvable);
        QCOMPARE(faire("taches.demarrer", employe(brice), {{"id", tache}}).erreur, Erreur::Introuvable);
        QCOMPARE(faire("taches.etapes", employe(brice), {{"id", tache}, {"faites", 1}}).erreur, Erreur::Introuvable);
        QCOMPARE(faire("seances.enregistrer", employe(brice), {{"id", ouvrir(employe(anna)).value("id")}}).erreur,
            Erreur::Introuvable);
        QCOMPARE(BaseDeTest::compter("taches_employe", "id = ? AND etat = 1", {tache}), 1);
    }

    void deuxAdminsUneRevue()
    {
        const int tache = nouvelleTache(anna);
        faire("taches.demarrer", employe(anna), {{"id", tache}});
        const Resultat depot = deposer(anna, tache);
        QVERIFY2(depot.ok(), qPrintable(depot.message));
        QVERIFY(depot.sujets.contains("taches"));
        const QJsonObject avis{{"id", tache}, {"accepte", true}, {"note", 5}, {"retour", "Très net"}};
        const Resultat premier = faire("taches.revoir", responsable(1), avis);
        QVERIFY2(premier.ok(), qPrintable(premier.message));
        QVERIFY(premier.employes.contains(anna));
        const Resultat second = faire("taches.revoir", responsable(2), avis);
        QCOMPARE(second.erreur, Erreur::Conflit);
        QCOMPARE(second.message, QStringLiteral("Ce dépôt a déjà été traité."));
    }

    void correctionSansMotif()
    {
        const int tache = nouvelleTache(anna);
        faire("taches.demarrer", employe(anna), {{"id", tache}});
        QVERIFY(deposer(anna, tache).ok());
        QCOMPARE(faire("taches.revoir", responsable(), {{"id", tache}, {"accepte", false}}).erreur, Erreur::Invalide);
    }

    void coupureDixMinutes()
    {
        const Appelant a = employe(anna);
        const int id = ouvrir(a).value("id").toInt();
        faire("seances.enregistrer", a, {{"id", id}, {"etat", "Actif"}, {"travail", 15}});
        branches.remove(a.connexion);
        horloge = horloge.addSecs(600);
        QVERIFY(!seance(anna).value("enLigne").toBool());
        branches.insert(a.connexion);
        const Resultat r = faire("seances.enregistrer", a, {{"id", id}, {"etat", "Actif"}, {"travail", 600}});
        QVERIFY2(r.ok(), qPrintable(r.message));
        QCOMPARE(seance(anna).value("travail").toInt(), 600);
        QVERIFY(seance(anna).value("enLigne").toBool());
        QCOMPARE(BaseDeTest::compter("seances_travail", "employee_id = ?", {anna}), 1);
        // Un envoi en retard ne fait jamais reculer le total.
        faire("seances.enregistrer", a, {{"id", id}, {"etat", "Actif"}, {"travail", 300}});
        QCOMPARE(seance(anna).value("travail").toInt(), 600);
    }

    void totalImpossible()
    {
        const Appelant a = employe(anna);
        const int id = ouvrir(a).value("id").toInt();
        horloge = horloge.addSecs(60);
        faire("seances.enregistrer", a, {{"id", id}, {"etat", "Actif"}, {"travail", 90000}});
        QVERIFY(seance(anna).value("travail").toInt() <= 180);
    }

    void horlogeDecalee()
    {
        const Appelant a = employe(anna);
        branches.insert(a.connexion);
        const Resultat r =
            faire("seances.ouvrir", a, {{"debut", horloge.addSecs(3600).toString(Qt::ISODate)}});
        QVERIFY(r.ok());
        const QJsonObject s = seance(anna);
        QCOMPARE(QDateTime::fromString(s.value("debut").toString(), Qt::ISODate), horloge);
        QVERIFY(s.value("enLigne").toBool());
    }

    // Coupure plus longue que la connexion : le poste rend ses heures à la réouverture.
    void repriseApresCoupureLongue()
    {
        const Appelant a = employe(anna, 710);
        const int id = ouvrir(a).value("id").toInt();
        horloge = horloge.addSecs(3600);
        branches.clear();
        const QJsonObject reprise{{"id", id}, {"travail", 3500}, {"pause", 60},
            {"vue", horloge.addSecs(-30).toString(Qt::ISODate)}};
        const Resultat r = faire("seances.ouvrir", employe(anna, 711), {{"reprise", reprise}});
        QVERIFY2(r.ok(), qPrintable(r.message));
        QCOMPARE(r.donnees.toObject().value("travailAvant").toInt(), 3500);
        QCOMPARE(BaseDeTest::compter("seances_travail", "id = ? AND fin IS NOT NULL", {id}), 1);
        // Les heures d'un collègue ne se modifient pas ainsi.
        faire("seances.ouvrir", employe(brice), {{"reprise", QJsonObject{{"id", id}, {"travail", 3600}}}});
        QCOMPARE(BaseDeTest::compter("seances_travail", "id = ? AND travail = 3500", {id}), 1);
    }

    void deuxiemePoste()
    {
        const Appelant bureau = employe(anna, 701), maison = employe(anna, 702);
        const int id = ouvrir(bureau).value("id").toInt();
        QVERIFY(id > 0);
        branches.insert(maison.connexion);
        const Resultat refus = faire("seances.ouvrir", maison);
        QCOMPARE(refus.erreur, Erreur::Conflit);
        QCOMPARE(refus.message, QStringLiteral("Votre journée est déjà ouverte sur un autre poste."));
        // Le premier poste disparaît : le second prend la suite, l'ancienne séance est close.
        branches.remove(bureau.connexion);
        horloge = horloge.addSecs(300);
        QVERIFY(faire("seances.ouvrir", maison).ok());
        QCOMPARE(BaseDeTest::compter("seances_travail", "employee_id = ? AND fin IS NULL", {anna}), 1);
        branches.insert(bureau.connexion);
        horloge = horloge.addSecs(600);
        const Resultat retour = faire("seances.enregistrer", bureau, {{"id", id}, {"etat", "Actif"}, {"travail", 5000}});
        QVERIFY(retour.ok());
        QVERIFY(retour.donnees.toObject().value("terminee").toBool());
        // Les heures du premier poste comptent, mais pas au-delà du début de la nouvelle séance.
        QCOMPARE(BaseDeTest::compter("seances_travail", "id = ? AND travail = 300", {id}), 1);
        QCOMPARE(BaseDeTest::compter("seances_travail", "employee_id = ? AND fin IS NULL", {anna}), 1);
    }

    // Coupure sur un poste, journée reprise sur un autre, puis retour sur le premier.
    void repriseApresUnAutrePoste()
    {
        const Appelant bureau = employe(anna, 701), maison = employe(anna, 702);
        const int id = ouvrir(bureau).value("id").toInt();
        horloge = horloge.addSecs(3000);
        const QString vue = horloge.toString(Qt::ISODate);
        branches.clear();
        horloge = horloge.addSecs(600);
        const int seconde = ouvrir(maison).value("id").toInt();
        QVERIFY(seconde > 0);
        horloge = horloge.addSecs(1800);
        QVERIFY(faire("seances.fermer", maison, {{"id", seconde}, {"travail", 1800}, {"motif", "Fin de journée"}}).ok());
        horloge = horloge.addSecs(60);
        const QJsonObject reprise{{"id", id}, {"travail", 2900}, {"vue", vue}};
        const Resultat r = faire("seances.ouvrir", employe(anna, 703), {{"reprise", reprise}});
        QVERIFY2(r.ok(), qPrintable(r.message));
        QCOMPARE(r.donnees.toObject().value("travailAvant").toInt(), 2900 + 1800);
    }

    // Journée terminée pendant une coupure : le départ, la raison et le travail arrivent à la connexion suivante.
    void finDeJourneePendantUneCoupure()
    {
        const Appelant a = employe(anna, 710);
        const int id = ouvrir(a).value("id").toInt(), tache = nouvelleTache(anna);
        QVERIFY(faire("taches.demarrer", a, {{"id", tache}}).ok());
        horloge = horloge.addSecs(8 * 3600);
        const QString vue = horloge.toString(Qt::ISODate);
        const QDate jour = horloge.date();
        branches.clear();
        horloge = horloge.addSecs(16 * 3600);
        const QJsonObject reprise{{"id", id}, {"travail", 7 * 3600}, {"pause", 3600}, {"vue", vue}, {"tache", tache},
            {"passe", 4000}, {"motif", "Fin de journée"},
            {"notes", QJsonArray{QJsonObject{{"texte", "Début de pause"}, {"le", horloge.addSecs(-20 * 3600).toString(Qt::ISODate)}}}}};
        QVERIFY(faire("seances.ouvrir", employe(anna, 711), {{"reprise", reprise}}).ok());
        QCOMPARE(BaseDeTest::compter("pointages", "employee_id = ? AND jour = ? AND depart = '17:00' AND pause = 60", {anna, jour}), 1);
        QCOMPARE(BaseDeTest::compter("seances_travail", "id = ? AND motif_fin = 'Fin de journée' AND travail = 25200", {id}), 1);
        QCOMPARE(BaseDeTest::compter("taches_employe", "id = ? AND passe = 4000", {tache}), 1);
        QCOMPARE(BaseDeTest::compter("journal", "employee_id = ? AND texte = 'Début de pause'", {anna}), 1);
        // Le nouveau jour commence par une nouvelle arrivée.
        QCOMPARE(BaseDeTest::compter("badge_scans", "employee_id = ? AND sens = 'ARRIVEE'", {anna}), 2);
        QCOMPARE(BaseDeTest::compter("badge_scans", "employee_id = ? AND sens = 'DEPART'", {anna}), 1);
    }

    // Départ hors ligne puis retour le même jour : l'absence n'est pas comptée comme du temps de présence.
    void departHorsLignePuisRetour()
    {
        const int id = ouvrir(employe(anna, 710)).value("id").toInt();
        horloge = horloge.addSecs(3 * 3600);
        const QString vue = horloge.toString(Qt::ISODate);
        branches.clear();
        horloge = horloge.addSecs(2 * 3600);
        QVERIFY(faire("seances.ouvrir", employe(anna, 711),
            {{"reprise", QJsonObject{{"id", id}, {"travail", 10000}, {"vue", vue}, {"motif", "Fin de journée"}}}}).ok());
        QCOMPARE(BaseDeTest::compter("badge_scans", "employee_id = ? AND sens = 'DEPART'", {anna}), 1);
        QCOMPARE(BaseDeTest::compter("badge_scans", "employee_id = ? AND sens = 'ARRIVEE'", {anna}), 2);
        QCOMPARE(BaseDeTest::compter("pointages", "employee_id = ? AND depart IS NULL AND pause = 120", {anna}), 1);
    }

    void finDeJournee()
    {
        const Appelant a = employe(anna);
        const int id = ouvrir(a).value("id").toInt();
        horloge = horloge.addSecs(4 * 3600);
        const Resultat r = faire("seances.fermer", a,
            {{"id", id}, {"travail", 3 * 3600 + 1800}, {"pause", 1800}, {"motif", "Fin de journée"}});
        QVERIFY2(r.ok(), qPrintable(r.message));
        QCOMPARE(BaseDeTest::compter("pointages", "employee_id = ? AND depart = '13:00' AND pause = 30", {anna}), 1);
        QCOMPARE(BaseDeTest::compter("passages", "employee_id = ? AND genre = 'DEPART'", {anna}), 1);
        QVERIFY(!seance(anna).value("fin").toString().isEmpty());
        QCOMPARE(ouvrir(a).value("travailAvant").toInt(), 3 * 3600 + 1800);
    }

    void pieceJointe()
    {
        const int tache = nouvelleTache(anna), autre = nouvelleTache(anna, "Reprise d'ourlet");
        faire("taches.demarrer", employe(anna), {{"id", tache}});
        const QByteArray original = pdf(9 * 1024 * 1024);
        const Resultat depot = deposer(anna, tache, QStringLiteral("Élévation n°2.pdf"), original);
        QVERIFY2(depot.ok(), qPrintable(depot.message));

        const QJsonArray revues = faire("taches.aRevoir", responsable()).donnees.toArray();
        int fichier = 0;
        for (const QJsonValue &v : revues) {
            if (v.toObject().value("id").toInt() == tache) {
                fichier = v.toObject().value("depot").toInt();
                QCOMPARE(v.toObject().value("fichier").toString(), QStringLiteral("Élévation n°2.pdf"));
            }
        }
        QVERIFY(fichier > 0);
        const Resultat lu = faire("fichiers.lire", responsable(), {{"depot", fichier}});
        QVERIFY(lu.ok());
        QVERIFY(QByteArray::fromBase64(lu.donnees.toObject().value("contenu").toString().toLatin1()) == original);
        QVERIFY(faire("fichiers.lire", employe(anna), {{"depot", fichier}}).ok());
        QCOMPARE(faire("fichiers.lire", employe(brice), {{"depot", fichier}}).erreur, Erreur::Interdit);

        faire("taches.demarrer", employe(anna), {{"id", autre}});
        QCOMPARE(deposer(anna, autre, "gros.pdf", pdf(11 * 1024 * 1024)).erreur, Erreur::Invalide);
        QCOMPARE(deposer(anna, autre, "rapport.pdf", QByteArray("MZ\x90\x00\x03", 5) + QByteArray(500, 'x')).erreur,
            Erreur::Invalide);
        QCOMPARE(deposer(anna, autre, "outil.exe", pdf(500)).erreur, Erreur::Invalide);
        QCOMPARE(deposer(anna, autre, "..\\..\\note.txt", "bonjour").erreur, Erreur::Aucune);
        QCOMPARE(BaseDeTest::compter("depots", "tache_id = ? AND nom = 'note.txt'", {autre}), 1);
    }

    void badgeArriveeDepart()
    {
        QVERIFY(faire("badges.associer", responsable(), {{"uid", "a1 b2-c3 d4"}, {"employe", anna}}).ok());
        const auto scanner = [this] {
            return faire("badges.scanner", responsable(), {{"uid", "A1B2C3D4"}}).donnees.toObject().value("reponse").toString();
        };
        QVERIFY(scanner().startsWith("IN;Anna;09:00"));
        horloge = horloge.addSecs(2);
        QVERIFY(scanner().startsWith("WAIT;"));
        horloge = horloge.addSecs(3600);
        QCOMPARE(scanner(), QStringLiteral("OUT;Anna;1h00"));
        QCOMPARE(BaseDeTest::compter("pointages", "employee_id = ? AND arrivee = '09:00' AND depart = '10:00'", {anna}), 1);
        QCOMPARE(BaseDeTest::compter("passages", "employee_id = ? AND via = 'BADGE'", {anna}), 2);
        QCOMPARE(faire("badges.associer", responsable(), {{"uid", "A1B2C3D4"}, {"employe", brice}}).erreur,
            Erreur::Conflit);
    }

    void departCorrige()
    {
        horloge = horloge.addDays(-1);
        ouvrir(employe(anna));
        horloge = horloge.addDays(1);
        const QString hier = horloge.date().addDays(-1).toString(Qt::ISODate);
        QCOMPARE(faire("pointages.corriger", responsable(), {{"employe", anna}, {"jour", hier}, {"depart", "08:00"}}).erreur,
            Erreur::Invalide);
        QVERIFY(faire("pointages.corriger", responsable(), {{"employe", anna}, {"jour", hier}, {"depart", "17:30"}}).ok());
        const QJsonArray heures = faire("pointages.liste", responsable()).donnees.toArray();
        bool vu = false;
        for (const QJsonValue &v : heures) {
            const QJsonObject o = v.toObject();
            if (o.value("employe").toInt() == anna && o.value("jour").toString() == hier) {
                vu = o.value("depart").toString() == "17:30";
            }
        }
        QVERIFY(vu);
    }

    void chargeAjoutee()
    {
        nouvelleTache(anna);
        QCOMPARE(BaseDeTest::compter("taches_employe", "employee_id = ? AND charge = 5", {anna}), 1);
        QCOMPARE(faire("affectations.ajouter", responsable(),
                     {{"employe", anna}, {"titre", "Traîne"}, {"specialite", "Broderie main"}, {"heures", 40}})
                     .erreur,
            Erreur::Invalide);
    }

    void employeSansDroits()
    {
        const QStringList permises{"seances.ouvrir", "seances.enregistrer", "seances.fermer", "seances.badge",
            "taches.miennes", "taches.demarrer", "taches.etapes", "taches.deposer", "journal.noter", "fichiers.lire"};
        for (const QString &nom : ops->noms()) {
            if (!permises.contains(nom)) {
                QVERIFY2(faire(nom, employe(anna)).erreur == Erreur::Interdit, qPrintable(nom));
            }
        }
    }

    // Deux vrais clients, un vrai serveur chiffré, la vraie base d'essai.
    void depotVuParAdmin()
    {
        const int tache = nouvelleTache(anna);
        Base::fermer();
        ServeurDeTest hote;
        std::unique_ptr<Activite> suivi;
        QString probleme;
        hote.dansLeFil([&] {
            probleme = BaseDeTest::ouvrir();
            suivi = std::make_unique<Activite>();
            suivi->connexions = [&hote] { return hote.serveur->connexions(); };
            suivi->enregistrer(hote.operations);
        });
        QVERIFY2(probleme.isEmpty(), qPrintable(probleme));
        QVERIFY(hote.demarrer());
        Api patron, brodeuse;
        for (Api *api : {&patron, &brodeuse}) {
            api->configurer(hote.config());
        }
        patron.ouvrirSession("admin");
        brodeuse.ouvrirSession("employe" + QByteArray::number(anna));
        QTRY_VERIFY(patron.enLigne() && brodeuse.enLigne());

        const auto enAttente = [&] {
            const QJsonArray liste = patron.lire("taches.aRevoir", {}, {"taches"}).donnees.toArray();
            return std::any_of(liste.begin(), liste.end(), [&](const QJsonValue &v) {
                return v.toObject().value("id").toInt() == tache;
            });
        };
        QVERIFY(!enAttente());
        QVERIFY(brodeuse.appeler("taches.demarrer", {{"id", tache}}).ok);
        QCOMPARE(brodeuse.appeler("taches.deposer", {{"id", tache}, {"note", "Fini"}}).erreur, Erreur::Invalide);
        QVERIFY(brodeuse.appeler("taches.etapes", {{"id", tache}, {"faites", 7}}).ok);
        QSignalSpy annonces(&patron, &Api::change);
        const Reponse depot = brodeuse.appeler("taches.deposer", {{"id", tache}, {"note", "Fini"}, {"passe", 30}});
        QVERIFY2(depot.ok, qPrintable(depot.message));
        QTRY_VERIFY_WITH_TIMEOUT(enAttente(), 1000);
        QVERIFY(annonces.size() > 0);

        patron.fermerSession();
        brodeuse.fermerSession();
        hote.arreter();
        hote.dansLeFil([&] {
            suivi.reset();
            Base::fermer();
        });
        QVERIFY(Base::prete());
    }
};

SUITE(TestActivite)
#include "tst_activite.moc"
