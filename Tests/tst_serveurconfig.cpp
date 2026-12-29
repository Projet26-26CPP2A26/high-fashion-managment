#include "suite.h"
#include "serveurconfig.h"
#include <QFile>
#include <QTemporaryDir>
#include <QTest>

class TestServeurConfig : public QObject {
    Q_OBJECT
    QTemporaryDir dossier;
    QString ecrire(const QByteArray &texte)
    {
        const QString chemin = dossier.filePath("serveur.local.ini");
        QFile f(chemin);
        if (f.open(QIODevice::WriteOnly)) {
            f.write(texte);
        }
        return chemin;
    }

private slots:
    void initTestCase()
    {
        QVERIFY(QFile::copy("test.pfx", dossier.filePath("aurea.pfx")));
    }

    void fichierAbsent()
    {
        const ServeurConfig c = ServeurConfig::lire(dossier.filePath("rien.ini"));
        QVERIFY(!c.valide());
    }

    void certificatRelatifAuFichier()
    {
        const ServeurConfig c = ServeurConfig::lire(
            ecrire("[serveur]\nhttps=9443\ncertificat=aurea.pfx\ncertificat_motdepasse=certificat-de-test\n"));
        QVERIFY2(c.valide(), qPrintable(c.erreur));
        QCOMPARE(c.https, quint16(9443));
        QCOMPARE(c.wss, quint16(8444));
        QVERIFY(!c.certificat.isNull());
        QVERIFY(!c.cle.isNull());
        QCOMPARE(c.empreinte().size(), 64);
        QCOMPARE(c.adresse, QHostAddress(QHostAddress::Any));
    }

    void adresseChoisie()
    {
        const QByteArray fin = "certificat=aurea.pfx\ncertificat_motdepasse=certificat-de-test\n";
        QCOMPARE(ServeurConfig::lire(ecrire("[serveur]\nadresse=127.0.0.1\n" + fin)).adresse,
            QHostAddress(QHostAddress::LocalHost));
        QVERIFY(!ServeurConfig::lire(ecrire("[serveur]\nadresse=bureau\n" + fin)).valide());
    }

    void mauvaisMotDePasse()
    {
        const ServeurConfig c =
            ServeurConfig::lire(ecrire("[serveur]\ncertificat=aurea.pfx\ncertificat_motdepasse=faux\n"));
        QVERIFY(!c.valide());
        QVERIFY(!c.erreur.contains("faux"));
    }

    void portsIdentiques()
    {
        const ServeurConfig c = ServeurConfig::lire(ecrire("[serveur]\nhttps=9443\nwss=9443\ncertificat=aurea.pfx\n"
                                                           "certificat_motdepasse=certificat-de-test\n"));
        QVERIFY(!c.valide());
    }
};

SUITE(TestServeurConfig)
#include "tst_serveurconfig.moc"
