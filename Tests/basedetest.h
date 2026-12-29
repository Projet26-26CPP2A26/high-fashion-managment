#pragma once
#include "base.h"
#include <QCoreApplication>
#include <QDir>
#include <QTest>

// N'ouvre que la base réservée aux essais, jamais la vraie.
namespace BaseDeTest {
inline QString fichier()
{
    QDir dossier(QCoreApplication::applicationDirPath());
    do {
        if (dossier.exists("serveur.test.ini")) {
            return dossier.filePath("serveur.test.ini");
        }
    } while (dossier.cdUp());
    return {};
}

inline QString ouvrir()
{
    if (fichier().isEmpty()) {
        return QStringLiteral("serveur.test.ini absent : lancez Database/create.ps1 -Test");
    }
    const ReglagesBase reglages = ReglagesBase::lire(fichier());
    if (reglages.utilisateur != QStringLiteral("integration_test")) {
        return QStringLiteral("les essais refusent toute autre base que integration_test");
    }
    Base::configurer(reglages);
    return Base::prete() ? QString() : Base::erreur();
}

inline int compter(const QString &table, const QString &condition = QStringLiteral("1=1"),
    const QVariantList &valeurs = {})
{
    QSqlQuery q = Base::executer("SELECT COUNT(*) FROM " + table + " WHERE " + condition, valeurs);
    return q.next() ? q.value(0).toInt() : -1;
}
}

#define OUVRIR_BASE()                                                                                                  \
    {                                                                                                                  \
        const QString probleme = BaseDeTest::ouvrir();                                                                 \
        if (!probleme.isEmpty()) {                                                                                     \
            QSKIP(qPrintable(probleme));                                                                               \
        }                                                                                                              \
    }
