#include "suite.h"
#include "activitystore.h"
#include <QTest>

class TestOutils : public QObject {
    Q_OBJECT
private slots:
    void horlogeEnTexte()
    {
        QCOMPARE(clockText(3661), QStringLiteral("01:01:01"));
        QCOMPARE(clockText(-5), QStringLiteral("00:00:00"));
    }
};

SUITE(TestOutils)
#include "tst_outils.moc"
