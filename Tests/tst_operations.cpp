#include "suite.h"
#include "operations.h"
#include <QTest>
#include <QThread>
#include <atomic>
#include <stdexcept>

namespace {
Appelant employe()
{
    Appelant a;
    a.compte = 7;
    a.employe = 3;
    return a;
}
Appelant administrateur()
{
    Appelant a;
    a.compte = 1;
    a.admin = true;
    return a;
}
}

class TestOperations : public QObject {
    Q_OBJECT
    int appels = 0;
    Operations::Fonction compter(const Resultat &resultat = Resultat::reussi())
    {
        return [this, resultat](const Appelant &, const QJsonObject &) {
            ++appels;
            return resultat;
        };
    }

private slots:
    void init()
    {
        appels = 0;
    }

    void employeRefuseSurOperationAdmin()
    {
        Operations ops;
        ops.ajouter("employes.liste", Acces::Admin, false, compter());
        QCOMPARE(ops.executer("employes.liste", employe(), {}, {}).erreur, Erreur::Interdit);
        QCOMPARE(appels, 0);
        QCOMPARE(ops.executer("employes.liste", administrateur(), {}, {}).erreur, Erreur::Aucune);
        QCOMPARE(appels, 1);
    }

    void anonymeRefuse()
    {
        Operations ops;
        ops.ajouter("notifications.liste", Acces::Connecte, false, compter());
        ops.ajouter("serveur.etat", Acces::Public, false, compter());
        QCOMPARE(ops.executer("notifications.liste", Appelant(), {}, {}).erreur, Erreur::NonConnecte);
        QCOMPARE(appels, 0);
        QCOMPARE(ops.executer("serveur.etat", Appelant(), {}, {}).erreur, Erreur::Aucune);
    }

    void adminSansFicheRefuseSurOperationEmploye()
    {
        Operations ops;
        ops.ajouter("taches.deposer", Acces::Employe, false, compter());
        QCOMPARE(ops.executer("taches.deposer", administrateur(), {}, {}).erreur, Erreur::Interdit);
        QCOMPARE(ops.executer("taches.deposer", employe(), {}, {}).erreur, Erreur::Aucune);
    }

    void operationInconnue()
    {
        Operations ops;
        QCOMPARE(ops.executer("tables.vider", administrateur(), {}, {}).erreur, Erreur::Introuvable);
    }

    void motDePasseTemporaireBloque()
    {
        Operations ops;
        ops.ajouter("employes.liste", Acces::Admin, false, compter());
        ops.ajouter("connexion.changer", Acces::Connecte, false, compter());
        ops.ajouter("connexion.fin", Acces::Connecte, false, compter());
        Appelant a = administrateur();
        a.motDePasseTemporaire = true;
        QCOMPARE(ops.executer("employes.liste", a, {}, {}).erreur, Erreur::Interdit);
        QCOMPARE(ops.executer("connexion.changer", a, {}, {}).erreur, Erreur::Aucune);
        QCOMPARE(ops.executer("connexion.fin", a, {}, {}).erreur, Erreur::Aucune);
    }

    void echecAnnule()
    {
        Operations ops;
        QStringList suite;
        ops.debut = [&] { suite << "debut"; return true; };
        ops.valider = [&] { suite << "valider"; return true; };
        ops.annuler = [&] { suite << "annuler"; };
        ops.ajouter("clients.ajouter", Acces::Admin, true, compter(Resultat::refus(Erreur::Invalide, "Nom vide")));
        ops.ajouter("clients.modifier", Acces::Admin, true, compter());
        QCOMPARE(ops.executer("clients.ajouter", administrateur(), {}, "r1").message, QString("Nom vide"));
        QCOMPARE(suite, QStringList({"debut", "annuler"}));
        suite.clear();
        QVERIFY(ops.executer("clients.modifier", administrateur(), {}, "r2").ok());
        QCOMPARE(suite, QStringList({"debut", "valider"}));
    }

    void validationRatee()
    {
        Operations ops;
        int annulations = 0;
        ops.debut = [] { return true; };
        ops.valider = [] { return false; };
        ops.annuler = [&] { ++annulations; };
        ops.ajouter("clients.ajouter", Acces::Admin, true, compter(Resultat::reussi({}, {"clients"})));
        const Resultat r = ops.executer("clients.ajouter", administrateur(), {}, "r1");
        QCOMPARE(r.erreur, Erreur::Base);
        QVERIFY(r.sujets.isEmpty());
        QCOMPARE(annulations, 1);
    }

    void ecritureSansRequeteRefusee()
    {
        Operations ops;
        ops.ajouter("clients.ajouter", Acces::Admin, true, compter());
        QCOMPARE(ops.executer("clients.ajouter", administrateur(), {}, {}).erreur, Erreur::Invalide);
        QCOMPARE(appels, 0);
    }

    void memeRequeteUneFois()
    {
        Operations ops;
        QHash<QString, Resultat> faites;
        ops.dejaFaite = [&](const Appelant &a, const QString &id, Resultat *r) {
            const QString cle = QString::number(a.compte) + id;
            if (!faites.contains(cle)) {
                return false;
            }
            *r = faites.value(cle);
            return true;
        };
        ops.retenir = [&](const Appelant &a, const QString &id, const Resultat &r) {
            faites.insert(QString::number(a.compte) + id, r);
            return true;
        };
        ops.ajouter("clients.ajouter", Acces::Admin, true, [this](const Appelant &, const QJsonObject &) {
            return Resultat::reussi(++appels, {"clients"});
        });
        const Resultat premier = ops.executer("clients.ajouter", administrateur(), {}, "r1");
        const Resultat second = ops.executer("clients.ajouter", administrateur(), {}, "r1");
        QCOMPARE(appels, 1);
        QCOMPARE(second.donnees, premier.donnees);
        QVERIFY(second.sujets.isEmpty());
    }

    void lenteCalculeeAPart()
    {
        Operations ops;
        QStringList suite;
        QThread *calcul = nullptr, *fin = nullptr;
        ops.debut = [&] { suite << "debut"; return true; };
        ops.valider = [&] { suite << "valider"; return true; };
        ops.ajouterLente("comptes.creer", Acces::Admin, true, [&](const Appelant &, const QJsonObject &) {
            suite << "preparer";
            return Operations::Travail([&] {
                calcul = QThread::currentThread();
                return Operations::Suite([&] {
                    fin = QThread::currentThread();
                    suite << "finir";
                    return Resultat::reussi(5);
                });
            });
        });
        Resultat recu = Resultat::refus(Erreur::Base, {});
        ops.executerAsync("comptes.creer", administrateur(), {}, "r1", this, [&](const Resultat &r) { recu = r; });
        QVERIFY(!recu.ok());
        QTRY_VERIFY(recu.ok());
        QCOMPARE(recu.donnees.toInt(), 5);
        QVERIFY(calcul && calcul != QThread::currentThread());
        QCOMPARE(fin, QThread::currentThread());
        QCOMPARE(suite, QStringList({"preparer", "debut", "finir", "valider"}));
        ops.executerAsync("comptes.creer", employe(), {}, "r2", this, [&](const Resultat &r) { recu = r; });
        QCOMPARE(recu.erreur, Erreur::Interdit);
        QCOMPARE(suite.size(), 4);
    }

    void apresSeulementSiValide()
    {
        Operations ops;
        int effets = 0;
        bool base = false;
        ops.valider = [&] { return base; };
        ops.ajouter("comptes.activer", Acces::Admin, true, [&](const Appelant &, const QJsonObject &) {
            Resultat r = Resultat::reussi();
            r.apres = [&] { ++effets; };
            return r;
        });
        QVERIFY(!ops.executer("comptes.activer", administrateur(), {}, "r1").ok());
        QCOMPARE(effets, 0);
        base = true;
        QVERIFY(ops.executer("comptes.activer", administrateur(), {}, "r2").ok());
        QCOMPARE(effets, 1);
    }

    void exceptionAnnule()
    {
        Operations ops;
        int annulations = 0;
        ops.annuler = [&] { ++annulations; };
        ops.ajouter("clients.ajouter", Acces::Admin, true, [](const Appelant &, const QJsonObject &) -> Resultat {
            throw std::runtime_error("ORA-00942 secret");
        });
        const Resultat r = ops.executer("clients.ajouter", administrateur(), {}, "r1");
        QCOMPARE(r.erreur, Erreur::Base);
        QVERIFY(!r.message.contains("ORA"));
        QCOMPARE(annulations, 1);
    }

    void codesAllerRetour()
    {
        for (int i = 0; i <= int(Erreur::HorsLigne); ++i) {
            QCOMPARE(Protocole::erreurDe(Protocole::code(Erreur(i))), Erreur(i));
        }
        QCOMPARE(Protocole::http(Erreur::Conflit), 409);
        QCOMPARE(Protocole::http(Erreur::Verrouille), 429);
        QCOMPARE(Protocole::erreurDe("inconnu"), Erreur::Base);
    }
};

SUITE(TestOperations)
#include "tst_operations.moc"
