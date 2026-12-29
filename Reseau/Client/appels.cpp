#include "appels.h"
#include "api.h"

namespace {
QJsonValue demander(const QString &operation, const QStringList &sujets, QString *erreur, const QJsonObject &args)
{
    const Reponse r = Api::instance().lire(operation, args, sujets);
    if (erreur) {
        *erreur = r.ok ? QString() : r.message;
    }
    return r.ok ? r.donnees : QJsonValue();
}
}

QJsonArray Appels::liste(const QString &operation, const QStringList &sujets, QString *erreur, const QJsonObject &args)
{
    return demander(operation, sujets, erreur, args).toArray();
}

QJsonObject Appels::lire(const QString &operation, const QStringList &sujets, QString *erreur, const QJsonObject &args)
{
    return demander(operation, sujets, erreur, args).toObject();
}

bool Appels::faire(const QString &operation, const QJsonObject &args, QString *erreur, QJsonObject *donnees)
{
    const Reponse r = Api::instance().appeler(operation, args);
    if (erreur) {
        *erreur = r.ok ? QString() : r.message;
    }
    if (donnees) {
        *donnees = r.donnees.toObject();
    }
    return r.ok;
}
