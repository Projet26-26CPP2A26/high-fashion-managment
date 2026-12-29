#include "appels.h"
#include "releveenv.h"

bool ReleveEnv::ajouter() const
{
    return Appels::faire("environnement.ajouter",
        {{"temperature", m_temperature}, {"humidite", m_humidite}, {"lumiere", m_lumiere}});
}

QVector<ReleveEnv> ReleveEnv::afficher(int n, QStringList *heures)
{
    QVector<ReleveEnv> list;
    if (heures) {
        heures->clear();
    }
    const QJsonArray releves = Appels::liste("environnement.liste", {"environnement"}, nullptr, {{"n", n}});
    for (const QJsonValue &v : releves) {
        list << ReleveEnv(v["temperature"].toDouble(), v["humidite"].toDouble(), v["lumiere"].toInt());
        if (heures) {
            heures->append(v["heure"].toString());
        }
    }
    return list;
}
