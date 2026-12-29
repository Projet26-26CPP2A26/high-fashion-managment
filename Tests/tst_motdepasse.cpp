#include "suite.h"
#include "motdepasse.h"
#include <QPasswordDigestor>
#include <QSet>
#include <QTest>

class TestMotDePasse : public QObject {
    Q_OBJECT
private slots:
    void empreinteUnique()
    {
        const QString texte = QStringLiteral("Atelier été 2027");
        const MotDePasse::Empreinte a = MotDePasse::creer(texte), b = MotDePasse::creer(texte);
        QCOMPARE(a.sel.size(), 16);
        QCOMPARE(a.hache.size(), 32);
        QCOMPARE(a.iterations, 600000);
        QVERIFY(a.sel != b.sel);
        QVERIFY(a.hache != b.hache);
        QVERIFY(MotDePasse::verifier(texte, a));
        QVERIFY(MotDePasse::verifier(texte, b));
        QVERIFY(!MotDePasse::verifier(QStringLiteral("Atelier ete 2027"), a));
        QVERIFY(!MotDePasse::verifier(QString(), a));
    }

    void ancienNombreDIterationsAccepte()
    {
        MotDePasse::Empreinte e;
        e.sel = "0123456789abcdef";
        e.iterations = 1000;
        e.hache = QPasswordDigestor::deriveKeyPbkdf2(QCryptographicHash::Sha256, "secret", e.sel, 1000, 32);
        QVERIFY(MotDePasse::verifier(QStringLiteral("secret"), e));
    }

    void empreinteVideRefusee()
    {
        QVERIFY(!MotDePasse::verifier(QString(), {}));
        QVERIFY(!MotDePasse::verifier(QStringLiteral("x"), {}));
    }

    void accentsComposes()
    {
        const MotDePasse::Empreinte e = MotDePasse::creer(QStringLiteral("caf\u00e9 du matin"));
        QVERIFY(MotDePasse::verifier(QStringLiteral("cafe\u0301 du matin"), e));
    }

    void regles()
    {
        const QString id = QStringLiteral("nadia.benali");
        QVERIFY(!MotDePasse::refus(QStringLiteral("neufcarac"), id).isEmpty());
        QVERIFY(!MotDePasse::refus(QStringLiteral("          "), id).isEmpty());
        QVERIFY(!MotDePasse::refus(QStringLiteral("Nadia.Benali"), id).isEmpty());
        QVERIFY(!MotDePasse::refus(QString(129, QLatin1Char('a')), id).isEmpty());
        QCOMPARE(MotDePasse::refus(QStringLiteral("dix caract"), id), QString());
    }

    void temporaireValide()
    {
        QSet<QString> vus;
        for (int i = 0; i < 200; ++i) {
            const QString t = MotDePasse::temporaire();
            QCOMPARE(t.size(), 14);
            QCOMPARE(MotDePasse::refus(t, QStringLiteral("nadia")), QString());
            for (const QChar c : t) {
                QVERIFY2(!QStringLiteral("0O1lI").contains(c), qPrintable(t));
            }
            vus.insert(t);
        }
        QCOMPARE(vus.size(), 200);
    }
};

SUITE(TestMotDePasse)
#include "tst_motdepasse.moc"
