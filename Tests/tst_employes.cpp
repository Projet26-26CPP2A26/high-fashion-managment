#include "suite.h"
#include "basedetest.h"
#include "comptes.h"
#include "conversions.h"
#include "registre.h"
#include <QJsonArray>
#include <memory>

class TestEmployes : public QObject {
    Q_OBJECT
    std::unique_ptr<Comptes> comptes;
    std::unique_ptr<Operations> ops;
    QList<QPair<int, QString>> coupures;
    int requete = 0;

    static Appelant admin()
    {
        Appelant a;
        a.compte = 1;
        a.admin = true;
        return a;
    }
    static Appelant employe(int id)
    {
        Appelant a;
        a.compte = 100 + id;
        a.employe = id;
        return a;
    }
    Resultat faire(const QString &op, const Appelant &a, const QJsonObject &args = {})
    {
        return ops->executer(op, a, args, QStringLiteral("e%1").arg(++requete));
    }
    static Employee modele()
    {
        Employee e;
        e.setName(QStringLiteral("Élodie d'Arc-Nuñez"));
        e.setEmail(QStringLiteral("elodie.essai@aurea.test"));
        e.setPosition(QStringLiteral("Modéliste"));
        e.setSpecialty(QStringLiteral("Drapé et moulage"));
        e.setHired(QDate(2024, 2, 29));
        e.setBaseLoad(35);
        return e;
    }
    Employee ajouter()
    {
        const Resultat r = faire("employes.ajouter", admin(), versJson(modele()));
        return r.ok() ? employeDe(r.donnees.toObject()) : Employee();
    }
    Employee relire(int id)
    {
        const QJsonArray liste = faire("employes.liste", admin()).donnees.toArray();
        for (const QJsonValue &v : liste) {
            if (employeDe(v.toObject()).id() == id) {
                return employeDe(v.toObject());
            }
        }
        return {};
    }

private slots:
    void initTestCase()
    {
        OUVRIR_BASE()
    }
    void init()
    {
        Base::executer("DELETE FROM comptes");
        Base::executer("DELETE FROM employees WHERE email LIKE '%@aurea.test'");
        coupures.clear();
        ops = std::make_unique<Operations>();
        ops->debut = Base::debut;
        ops->valider = Base::valider;
        ops->annuler = Base::annuler;
        comptes = std::make_unique<Comptes>();
        comptes->couper = [this](int compte, int, const QString &raison) { coupures.append({compte, raison}); };
        Registre::employes(*ops, *comptes);
    }
    void cleanupTestCase()
    {
        if (ops) {
            Base::executer("DELETE FROM comptes");
            Base::executer("DELETE FROM employees WHERE email LIKE '%@aurea.test'");
        }
        Base::fermer();
    }

    void allerRetourTexte()
    {
        const Employee cree = ajouter();
        QVERIFY(cree.id() > 0);
        const Employee lu = relire(cree.id());
        QCOMPARE(lu.name(), QStringLiteral("Élodie d'Arc-Nuñez"));
        QCOMPARE(lu.position(), QStringLiteral("Modéliste"));
        QCOMPARE(lu.hired(), QDate(2024, 2, 29));
        QCOMPARE(lu.baseLoad(), 35);
        QCOMPARE(lu.load(), 35);
        QCOMPARE(lu.version(), 1);
        QVERIFY(lu.available());
    }

    void modificationSimultanee()
    {
        Employee a = ajouter(), b = a;
        a.setPosition(QStringLiteral("Couturier"));
        b.setPosition(QStringLiteral("Brodeur"));
        const Resultat premier = faire("employes.modifier", admin(), versJson(a));
        QVERIFY2(premier.ok(), qPrintable(premier.message));
        QVERIFY(premier.sujets.contains("employes"));
        QVERIFY(premier.employes.contains(a.id()));
        const Resultat second = faire("employes.modifier", admin(), versJson(b));
        QCOMPARE(second.erreur, Erreur::Conflit);
        QCOMPARE(second.message,
            QStringLiteral("Cette fiche a été modifiée par un autre poste. Rechargez-la avant d'enregistrer."));
        QCOMPARE(relire(a.id()).position(), QStringLiteral("Couturier"));
        QCOMPARE(relire(a.id()).version(), 2);
    }

    void modifierDisparu()
    {
        const Employee e = ajouter();
        QVERIFY(faire("employes.supprimer", admin(), {{"id", e.id()}}).ok());
        QCOMPARE(faire("employes.modifier", admin(), versJson(e)).erreur, Erreur::Introuvable);
        QCOMPARE(faire("employes.supprimer", admin(), {{"id", e.id()}}).erreur, Erreur::Introuvable);
    }

    void employeNeListePas()
    {
        const Employee e = ajouter();
        for (const QString &nom : ops->noms()) {
            if (nom.startsWith("employes.")) {
                QCOMPARE(faire(nom, employe(e.id())).erreur, Erreur::Interdit);
            }
        }
        const Resultat r = faire("profil.lire", employe(e.id()), {{"id", 1}});
        QCOMPARE(employeDe(r.donnees.toObject()).id(), e.id());
    }

    void suppressionConnecte()
    {
        const Employee e = ajouter();
        const Resultat compte = comptes->creer(e.id(), "elodie", "EMPLOYE")()();
        QVERIFY2(compte.ok(), qPrintable(compte.message));
        QVERIFY(faire("employes.supprimer", admin(), {{"id", e.id()}}).ok());
        QCOMPARE(coupures.size(), 1);
        QCOMPARE(coupures[0].first, compte.donnees.toObject().value("compte").toInt());
        QCOMPARE(coupures[0].second, QStringLiteral("Votre fiche a été supprimée par l'administrateur."));
        QCOMPARE(BaseDeTest::compter("comptes"), 0);
    }

    void validationServeur()
    {
        QJsonObject faux = versJson(modele());
        faux["email"] = "pas une adresse";
        QCOMPARE(faire("employes.ajouter", admin(), faux).erreur, Erreur::Invalide);
        QCOMPARE(faire("employes.ajouter", admin(), {}).erreur, Erreur::Invalide);
        const Employee e = ajouter();
        QVERIFY(e.id());
        const Resultat double_ = faire("employes.ajouter", admin(), versJson(modele()));
        QCOMPARE(double_.erreur, Erreur::Conflit);
        QCOMPARE(double_.message, QStringLiteral("Cette adresse e-mail est déjà utilisée."));
    }
};

SUITE(TestEmployes)
#include "tst_employes.moc"
