#include "suite.h"
#include "basedetest.h"
#include "comptes.h"
#include "serveurdetest.h"
#include <QJsonArray>

class TestComptes : public QObject {
    Q_OBJECT
    std::unique_ptr<Comptes> comptes;
    std::unique_ptr<Operations> ops;
    QDateTime maintenant;
    QList<QPair<int, QString>> coupures;
    const QString secret = QStringLiteral("Étoffe & soie 27");
    int requete = 0;

    Resultat faire(const QString &op, const Appelant &a, const QJsonObject &args = {})
    {
        return ops->executer(op, a, args, QStringLiteral("t%1").arg(++requete));
    }
    Resultat entrer(const QString &identifiant, const QString &motDePasse)
    {
        return faire("connexion.motdepasse", {}, {{"identifiant", identifiant}, {"motdepasse", motDePasse}});
    }
    static QByteArray jeton(const Resultat &r)
    {
        return r.donnees.toObject().value("jeton").toString().toLatin1();
    }
    Appelant admin()
    {
        return comptes->identifier(jeton(entrer("patronne", secret)));
    }
    int premierEmploye()
    {
        QSqlQuery q = Base::executer("SELECT MIN(id) FROM employees");
        q.next();
        return q.value(0).toInt();
    }

private slots:
    void initTestCase()
    {
        OUVRIR_BASE()
    }

    void init()
    {
        for (const char *table : {"comptes", "postes", "employee_badges", "parametres"}) {
            Base::executer(QStringLiteral("DELETE FROM ") + table);
        }
        maintenant = QDateTime(QDate(2027, 1, 4), QTime(8, 0));
        coupures.clear();
        ops = std::make_unique<Operations>();
        ops->debut = Base::debut;
        ops->valider = Base::valider;
        ops->annuler = Base::annuler;
        comptes = std::make_unique<Comptes>();
        comptes->heure = [this] { return maintenant; };
        comptes->couper = [this](int compte, int, const QString &raison) { coupures.append({compte, raison}); };
        comptes->enregistrer(*ops);
        const Resultat r = comptes->creerAdmin("Patronne", secret)()();
        QVERIFY2(r.ok(), qPrintable(r.message));
    }

    void cleanupTestCase()
    {
        if (ops) {
            Base::executer("DELETE FROM comptes");
        }
        Base::fermer();
    }

    void connexionReussie()
    {
        const Resultat r = entrer(" PATRONNE ", secret);
        QVERIFY2(r.ok(), qPrintable(r.message));
        QCOMPARE(r.donnees.toObject().value("role").toString(), QString("ADMIN"));
        const Appelant a = comptes->identifier(jeton(r));
        QVERIFY(a.compte > 0);
        QVERIFY(a.admin);
        QVERIFY(!a.motDePasseTemporaire);
        QCOMPARE(comptes->identifier("faux").compte, 0);
        QCOMPARE(comptes->identifier("").compte, 0);
    }

    void cinqEchecsVerrouillent()
    {
        for (int i = 0; i < 5; ++i) {
            QCOMPARE(entrer("patronne", "mauvais").erreur, Erreur::NonConnecte);
        }
        QCOMPARE(entrer("patronne", secret).erreur, Erreur::Verrouille);
        maintenant = maintenant.addSecs(299);
        QCOMPARE(entrer("patronne", secret).erreur, Erreur::Verrouille);
        maintenant = maintenant.addSecs(2);
        QVERIFY(entrer("patronne", secret).ok());
    }

    void echecsSimultanes()
    {
        QList<Operations::Suite> fins;
        for (int i = 0; i < 5; ++i) {
            fins << comptes->connecter("patronne", "mauvais", {})();
        }
        const Operations::Suite bonne = comptes->connecter("patronne", secret, {})();
        for (const Operations::Suite &fin : fins) {
            QVERIFY(!fin().ok());
        }
        QCOMPARE(bonne().erreur, Erreur::Verrouille);
    }

    void memeMessage()
    {
        for (int i = 0; i < 6; ++i) {
            const Resultat inconnu = entrer("personne", "mauvais"), faux = entrer("patronne", "mauvais");
            QCOMPARE(inconnu.erreur, faux.erreur);
            QCOMPARE(inconnu.message, faux.message);
        }
    }

    void jetonJamaisStocke()
    {
        const QByteArray j = jeton(entrer("patronne", secret));
        QVERIFY(j.size() >= 43);
        QCOMPARE(BaseDeTest::compter("connexions"), 1);
        QCOMPARE(BaseDeTest::compter("connexions", "jeton = ?", {QString::fromLatin1(j)}), 0);
        QCOMPARE(BaseDeTest::compter("requetes_traitees", "reponse LIKE ?", {"%" + QString::fromLatin1(j) + "%"}), 0);
    }

    void sessionExpiree()
    {
        const QByteArray j = jeton(entrer("patronne", secret));
        maintenant = maintenant.addSecs(29 * 60);
        QVERIFY(comptes->identifier(j).compte);
        maintenant = maintenant.addSecs(31 * 60);
        QCOMPARE(comptes->identifier(j).compte, 0);

        const Appelant a = admin();
        const QByteArray k = jeton(entrer("patronne", secret));
        const int connexion = comptes->identifier(k).connexion;
        for (int i = 0; i < 12 * 3 - 1; ++i) {
            maintenant = maintenant.addSecs(20 * 60);
            comptes->toucher({connexion});
        }
        QVERIFY(comptes->identifier(k).compte);
        maintenant = maintenant.addSecs(21 * 60);
        comptes->toucher({connexion});
        QCOMPARE(comptes->identifier(k).compte, 0);
        Q_UNUSED(a)
    }

    void motDePasseTemporaire()
    {
        const Resultat cree = faire("comptes.creer", admin(),
            {{"employe", premierEmploye()}, {"identifiant", "sarah"}, {"role", "EMPLOYE"}});
        QVERIFY2(cree.ok(), qPrintable(cree.message));
        const QString temporaire = cree.donnees.toObject().value("motdepasse").toString();
        const Resultat r = entrer("sarah", temporaire);
        QVERIFY(r.ok());
        QVERIFY(r.donnees.toObject().value("temporaire").toBool());
        const Appelant a = comptes->identifier(jeton(r));
        QCOMPARE(a.employe, premierEmploye());
        QVERIFY(!a.admin);
        ops->ajouter("profil.lire", Acces::Connecte, false, [](const Appelant &, const QJsonObject &) {
            return Resultat::reussi();
        });
        QCOMPARE(faire("profil.lire", a).erreur, Erreur::Interdit);
        QCOMPARE(faire("connexion.changer", a, {{"ancien", "faux"}, {"nouveau", "Nouveau secret"}}).erreur,
            Erreur::Invalide);
        QCOMPARE(faire("connexion.changer", a, {{"ancien", temporaire}, {"nouveau", "court"}}).erreur, Erreur::Invalide);
        QCOMPARE(faire("connexion.changer", a, {{"ancien", temporaire}, {"nouveau", temporaire}}).erreur,
            Erreur::Invalide);
        QVERIFY(faire("connexion.changer", a, {{"ancien", temporaire}, {"nouveau", "Nouveau secret"}}).ok());
        const Appelant apres = comptes->identifier(jeton(r));
        QVERIFY(!apres.motDePasseTemporaire);
        QVERIFY(faire("profil.lire", apres).ok());
        QCOMPARE(entrer("sarah", temporaire).erreur, Erreur::NonConnecte);
        QVERIFY(entrer("sarah", "Nouveau secret").ok());
    }

    void compteDesactive()
    {
        const Appelant a = admin();
        const QJsonObject cree =
            faire("comptes.creer", a, {{"employe", premierEmploye()}, {"identifiant", "sarah"}, {"role", "EMPLOYE"}})
                .donnees.toObject();
        const QString mdp = cree.value("motdepasse").toString();
        const int compte = cree.value("compte").toInt();
        const QByteArray j = jeton(entrer("sarah", mdp));
        QVERIFY(comptes->identifier(j).compte);
        QVERIFY(faire("comptes.activer", a, {{"compte", compte}, {"actif", false}}).ok());
        QCOMPARE(comptes->identifier(j).compte, 0);
        QCOMPARE(coupures.size(), 1);
        QCOMPARE(coupures.first().first, compte);
        QCOMPARE(coupures.first().second, QStringLiteral("Votre compte a été désactivé."));
        QCOMPARE(entrer("sarah", mdp).erreur, Erreur::NonConnecte);
        QVERIFY(faire("comptes.activer", a, {{"compte", compte}, {"actif", true}}).ok());
        QVERIFY(entrer("sarah", mdp).ok());
    }

    void dernierAdminProtege()
    {
        const Appelant a = admin();
        QCOMPARE(faire("comptes.activer", a, {{"compte", a.compte}, {"actif", false}}).erreur, Erreur::Invalide);
        QVERIFY(comptes->identifier(jeton(entrer("patronne", secret))).compte);
    }

    // Mot de passe d'un administrateur oublié : remplacé depuis le PC serveur.
    void motDePasseRemplaceSurLeServeur()
    {
        const Resultat avant = entrer("patronne", secret);
        QVERIFY(avant.ok());
        QCOMPARE(comptes->remplacer("patronne", "court")()().erreur, Erreur::Invalide);
        QCOMPARE(comptes->remplacer("inconnue", "Nouveau-secret-2026")()().erreur, Erreur::Introuvable);
        const Resultat r = comptes->remplacer(" Patronne ", "Nouveau-secret-2026")()();
        QVERIFY2(r.ok(), qPrintable(r.message));
        QCOMPARE(comptes->identifier(jeton(avant)).compte, 0);
        QVERIFY(!entrer("patronne", secret).ok());
        QVERIFY(entrer("patronne", "Nouveau-secret-2026").ok());
    }

    void sonPropreCompte()
    {
        const Appelant a = comptes->identifier(jeton(entrer("patronne", secret)));
        QVERIFY(ops->executer("comptes.creer", a, {{"employe", 0}, {"identifiant", "adjointe"}, {"role", "ADMIN"}}, "moi1").ok());
        int moi = 0;
        const QJsonArray liste = ops->executer("comptes.liste", a, {}, {}).donnees.toArray();
        for (const QJsonValue &v : liste) {
            if (v["moi"].toBool()) {
                QCOMPARE(v["identifiant"].toString(), QStringLiteral("patronne"));
                ++moi;
            }
        }
        QCOMPARE(moi, 1);
        QCOMPARE(ops->executer("comptes.reinitialiser", a, {{"compte", a.compte}}, "moi2").erreur, Erreur::Invalide);
        QVERIFY(entrer("patronne", secret).ok());
    }

    void creationRefusee()
    {
        const Appelant a = admin();
        const int e = premierEmploye();
        const auto creer = [&](int employe, const QString &identifiant, const QString &role) {
            return faire("comptes.creer", a, {{"employe", employe}, {"identifiant", identifiant}, {"role", role}});
        };
        QCOMPARE(creer(e, "a b", "EMPLOYE").erreur, Erreur::Invalide);
        QCOMPARE(creer(e, "sarah", "CHEF").erreur, Erreur::Invalide);
        QCOMPARE(creer(0, "sarah", "EMPLOYE").erreur, Erreur::Invalide);
        QCOMPARE(creer(999999, "sarah", "EMPLOYE").erreur, Erreur::Introuvable);
        QCOMPARE(creer(e, "PATRONNE", "EMPLOYE").erreur, Erreur::Conflit);
        QVERIFY(creer(e, "sarah", "EMPLOYE").ok());
        QCOMPARE(creer(e, "sarah2", "EMPLOYE").erreur, Erreur::Conflit);
        const Appelant employe = comptes->identifier(jeton(entrer("sarah", "x")));
        QCOMPARE(employe.compte, 0);
    }

    void secretJamaisRepete()
    {
        const Appelant a = admin();
        const QJsonObject args{{"employe", premierEmploye()}, {"identifiant", "sarah"}, {"role", "EMPLOYE"}};
        const Resultat un = ops->executer("comptes.creer", a, args, "meme");
        const Resultat deux = ops->executer("comptes.creer", a, args, "meme");
        QVERIFY(un.ok());
        QVERIFY2(deux.ok(), qPrintable(deux.message));
        QVERIFY(deux.donnees.isNull());
        QCOMPARE(BaseDeTest::compter("comptes"), 2);
        const QString mdp = un.donnees.toObject().value("motdepasse").toString();
        QCOMPARE(BaseDeTest::compter("requetes_traitees", "reponse LIKE ?", {"%" + mdp + "%"}), 0);
    }

    void reinitialisation()
    {
        const Appelant a = admin();
        const QJsonObject cree =
            faire("comptes.creer", a, {{"employe", premierEmploye()}, {"identifiant", "sarah"}, {"role", "EMPLOYE"}})
                .donnees.toObject();
        const QByteArray j = jeton(entrer("sarah", cree.value("motdepasse").toString()));
        const Resultat r = faire("comptes.reinitialiser", a, {{"compte", cree.value("compte")}});
        QVERIFY(r.ok());
        QCOMPARE(comptes->identifier(j).compte, 0);
        QVERIFY(entrer("sarah", r.donnees.toObject().value("motdepasse").toString()).ok());
    }

    void badgePosteInconnu()
    {
        const Appelant a = admin();
        const int e = premierEmploye();
        QVERIFY(faire("comptes.creer", a, {{"employe", e}, {"identifiant", "sarah"}, {"role", "EMPLOYE"}}).ok());
        Base::executer("INSERT INTO employee_badges(uid_badge, employee_id) VALUES(?, ?)", {"04A1B2C3", e});
        const auto badge = [&](const QString &uid, const QString &cle) {
            return faire("connexion.badge", {}, {{"uid", uid}, {"poste", cle}});
        };
        const QString cle = QString(43, 'k');
        QCOMPARE(badge("04A1B2C3", cle).erreur, Erreur::Interdit);
        QCOMPARE(badge("04A1B2C3", "").erreur, Erreur::Interdit);
        QVERIFY(faire("postes.approuver", a, {{"nom", "Atelier"}, {"cle", cle}}).ok());
        const Resultat r = badge("04A1B2C3", cle);
        QVERIFY2(r.ok(), qPrintable(r.message));
        QCOMPARE(comptes->identifier(jeton(r)).employe, e);
        QCOMPARE(badge("FFFFFFFF", cle).erreur, Erreur::NonConnecte);
        QCOMPARE(BaseDeTest::compter("postes", "cle = ?", {cle}), 0);
        const int poste = faire("postes.liste", a).donnees.toArray().first().toObject().value("id").toInt();
        QVERIFY(faire("postes.retirer", a, {{"poste", poste}}).ok());
        QCOMPARE(badge("04A1B2C3", cle).erreur, Erreur::Interdit);
    }

    void deconnexion()
    {
        const QByteArray j = jeton(entrer("patronne", secret)), k = jeton(entrer("patronne", secret));
        QVERIFY(faire("connexion.fin", comptes->identifier(j)).ok());
        QCOMPARE(comptes->identifier(j).compte, 0);
        QVERIFY(comptes->identifier(k).compte);
    }

    void oracleAbsentPuisPresent()
    {
        const ReglagesBase bons = ReglagesBase::lire(BaseDeTest::fichier());
        ReglagesBase faux = bons;
        faux.port = 1;
        Base::configurer(faux);
        QVERIFY(!Base::prete());
        QVERIFY(!Base::erreur().isEmpty());
        QCOMPARE(entrer("patronne", secret).erreur, Erreur::Base);
        Base::configurer(bons);
        QVERIFY2(Base::prete(), qPrintable(Base::erreur()));
        QVERIFY(entrer("patronne", secret).ok());
    }

    void oracleCoupePuisRevenu()
    {
        ServeurDeTest fil;
        Relais cable(fil, 1521);
        ReglagesBase reglages = ReglagesBase::lire(BaseDeTest::fichier());
        const ReglagesBase bons = reglages;
        reglages.port = cable.port;
        Base::configurer(reglages);
        QVERIFY2(Base::prete(), qPrintable(Base::erreur()));
        cable.couper();
        QTRY_VERIFY_WITH_TIMEOUT(Base::prete(), 8000);
        QVERIFY(entrer("patronne", secret).ok());
        Base::configurer(bons);
        QVERIFY(Base::prete());
    }
};

SUITE(TestComptes)
#include "tst_comptes.moc"
