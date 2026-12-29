#include "activitystore.h"

QString clockText(int s)
{
    s = qMax(0, s);
    return QStringLiteral("%1:%2:%3")
        .arg(s / 3600, 2, 10, QChar('0'))
        .arg(s / 60 % 60, 2, 10, QChar('0'))
        .arg(s % 60, 2, 10, QChar('0'));
}

QString WorkSession::status() const
{
    if (ended()) {
        return QStringLiteral("Terminé");
    }
    return lost() || state == QStringLiteral("PC coupé") ? QStringLiteral("PC hors ligne") : state;
}

int ActivityStore::idOf(const QString &reference)
{
    return reference.startsWith(QStringLiteral("EMP-")) ? reference.mid(4).toInt() : 0;
}

QString ActivityStore::referenceOf(int employeeId)
{
    return QStringLiteral("EMP-%1").arg(employeeId, 3, 10, QChar('0'));
}
