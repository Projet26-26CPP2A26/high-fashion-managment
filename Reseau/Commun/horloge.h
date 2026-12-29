#pragma once
#include <QDateTime>

namespace Horloge {
inline qint64 ecart = 0;

inline QDateTime maintenant()
{
    return QDateTime::currentDateTime().addMSecs(ecart);
}
inline QDate aujourdhui()
{
    return maintenant().date();
}
inline void regler(const QDateTime &serveur)
{
    if (serveur.isValid()) {
        const qint64 mesure = QDateTime::currentDateTime().msecsTo(serveur);
        ecart = qAbs(mesure) < 2000 ? 0 : mesure;
    }
}
}
