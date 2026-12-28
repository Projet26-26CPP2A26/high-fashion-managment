#include "releveenv.h"
#include <QSqlQuery>

int ReleveEnv::niveau() const
{
    if (m_humidite < HumMin - 10 || m_humidite > HumMax + 10
        || m_temperature < TempMin - 5 || m_temperature > TempMax + 5)
        return 2;
    if (m_humidite < HumMin || m_humidite > HumMax
        || m_temperature < TempMin || m_temperature > TempMax
        || lumierePct() > LumMax)
        return 1;
    return 0;
}

QString ReleveEnv::diagnostic() const
{
    QStringList p;
    if (m_humidite > HumMax) p << QStringLiteral("humidité trop élevée (risque de moisissure)");
    if (m_humidite < HumMin) p << QStringLiteral("air trop sec (fibres fragilisées)");
    if (m_temperature > TempMax) p << QStringLiteral("température trop élevée");
    if (m_temperature < TempMin) p << QStringLiteral("température trop basse");
    if (lumierePct() > LumMax) p << QStringLiteral("lumière trop forte (les couleurs passent)");
    if (p.isEmpty()) return QStringLiteral("Conditions idéales pour la soie et la dentelle");
    QString s = p.join(QStringLiteral(" · "));
    s[0] = s[0].toUpper();
    return s;
}

bool ReleveEnv::ajouter() const
{
    QSqlQuery q;
    q.prepare(QStringLiteral("INSERT INTO releves_env (temperature, humidite, lumiere) VALUES (?, ?, ?)"));
    q.addBindValue(m_temperature);
    q.addBindValue(m_humidite);
    q.addBindValue(m_lumiere);
    if (!q.exec()) {
        return false;
    }
    return true;
}

QVector<ReleveEnv> ReleveEnv::afficher(int n, QStringList *heures)
{
    QVector<ReleveEnv> list;
    if (heures) heures->clear();
    QSqlQuery q;
    q.prepare(QStringLiteral("SELECT temperature, humidite, lumiere, TO_CHAR(date_releve, 'HH24:MI') FROM "
                             "(SELECT * FROM releves_env ORDER BY id DESC) WHERE ROWNUM <= ?"));
    q.addBindValue(n);
    if (!q.exec()) {
        return list;
    }
    while (q.next()) {
        list.prepend(ReleveEnv(q.value(0).toDouble(), q.value(1).toDouble(), q.value(2).toInt()));
        if (heures) heures->prepend(q.value(3).toString());
    }
    return list;
}

bool ReleveEnv::depuisLigne(const QString &payload, ReleveEnv &out)
{
    const QStringList p = payload.split(',');
    if (p.size() != 3) return false;
    bool ok1 = false, ok2 = false, ok3 = false;
    const double t = p[0].toDouble(&ok1);
    const double h = p[1].toDouble(&ok2);
    const int l = p[2].toInt(&ok3);
    if (!ok1 || !ok2 || !ok3 || h < 0 || h > 100 || t < -40 || t > 80) return false;
    out = ReleveEnv(t, h, l);
    return true;
}
