#include "appels.h"
#include "badgeservice.h"

namespace {
QJsonObject lireBadges(QString *erreur = nullptr)
{
    return Appels::lire("badges.liste", {"badges", "employes"}, erreur);
}
}

QString BadgeService::admin()
{
    return lireBadges().value("administrateur").toString();
}

bool BadgeService::ready()
{
    lireBadges(&m_error);
    return m_error.isEmpty();
}

QString BadgeService::receive(const QString &line)
{
    const QString text = line.trimmed();
    if (!text.startsWith("BADGE:")) {
        return QString();
    }
    m_lastUid = normalize(text.mid(6).section(';', 0, 0));
    QJsonObject r;
    if (!Appels::faire("badges.scanner", {{"uid", m_lastUid}}, &m_error, &r)) {
        return QStringLiteral("ERR");
    }
    if (const int id = r.value("employe").toInt()) {
        emit scanned(id, r.value("arrivee").toBool());
    }
    emit changed();
    return r.value("reponse").toString();
}

int BadgeService::employeeOf(const QString &uid)
{
    const QJsonArray liste = lireBadges(&m_error).value("badges").toArray();
    for (const QJsonValue &v : liste) {
        if (v["uid"].toString() == uid) {
            return v["employe"].toInt();
        }
    }
    return 0;
}

QString BadgeService::badgeOf(int employeeId)
{
    const QJsonArray liste = lireBadges(&m_error).value("badges").toArray();
    for (const QJsonValue &v : liste) {
        if (v["employe"].toInt() == employeeId) {
            return v["uid"].toString();
        }
    }
    return QString();
}

QHash<int, bool> BadgeService::holders()
{
    QHash<int, bool> titulaires;
    const QJsonArray liste = lireBadges(&m_error).value("badges").toArray();
    for (const QJsonValue &v : liste) {
        titulaires.insert(v["employe"].toInt(), v["dedans"].toBool());
    }
    return titulaires;
}

bool BadgeService::assign(const QString &text, int employeeId)
{
    const bool ok = Appels::faire("badges.associer", {{"uid", text}, {"employe", employeeId}}, &m_error);
    if (ok) {
        emit changed();
    }
    return ok;
}

bool BadgeService::release(int employeeId)
{
    const bool ok = Appels::faire("badges.retirer", {{"employe", employeeId}}, &m_error);
    if (ok) {
        emit changed();
    }
    return ok;
}

bool BadgeService::assignAdmin(const QString &uid)
{
    const bool ok = Appels::faire("badges.administrateur", {{"uid", uid}}, &m_error);
    if (ok) {
        emit changed();
    }
    return ok;
}
