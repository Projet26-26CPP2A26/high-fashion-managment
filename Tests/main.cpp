#include "suite.h"
#include <QCoreApplication>
#include <QSslSocket>
#include <QTest>
#include <cstdio>
#include <memory>

int main(int argc, char *argv[])
{
    qputenv("QT_FORCE_STDERR_LOGGING", "1");
    QCoreApplication app(argc, argv);
    QSslSocket::setActiveBackend(QStringLiteral("schannel"));
    int echecs = 0, suites = 0;
    for (const Suite::Fabrique &fabrique : Suite::toutes()) {
        const std::unique_ptr<QObject> suite(fabrique());
        // AUREA_SUITE=TestDemandes ne lance que cette partie.
        const QString seule = qEnvironmentVariable("AUREA_SUITE");
        if (!seule.isEmpty() && seule != QLatin1String(suite->metaObject()->className())) {
            continue;
        }
        echecs += QTest::qExec(suite.get(), app.arguments());
        ++suites;
    }
    std::printf("SUITES %d, ECHECS %d\n", suites, echecs);
    return echecs;
}
