#pragma once
#include <QJsonArray>
#include <QJsonObject>
#include <QStringList>

namespace Appels {
QJsonArray liste(const QString &operation, const QStringList &sujets, QString *erreur = nullptr, const QJsonObject &args = {});
QJsonObject lire(const QString &operation, const QStringList &sujets, QString *erreur = nullptr, const QJsonObject &args = {});
bool faire(const QString &operation, const QJsonObject &args, QString *erreur = nullptr, QJsonObject *donnees = nullptr);
}
