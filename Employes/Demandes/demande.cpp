#include "demande.h"
#include "appels.h"

namespace {
QVector<Demande> lire(const QString &operation, QString *erreur)
{
    QVector<Demande> liste;
    const QJsonArray lignes = Appels::liste(operation, {"demandes", "employes"}, erreur);
    for (const QJsonValue &v : lignes) {
        Demande d;
        d.id = v["id"].toInt();
        d.nom = v["nom"].toString();
        d.type = v["type"].toString();
        d.motif = v["motif"].toString();
        d.etat = v["etat"].toString();
        d.reponse = v["reponse"].toString();
        d.du = QDate::fromString(v["du"].toString(), Qt::ISODate);
        d.au = QDate::fromString(v["au"].toString(), Qt::ISODate);
        d.creee = QDateTime::fromString(v["creee"].toString(), Qt::ISODate);
        liste.append(d);
    }
    return liste;
}
}

QVector<Demande> Demande::miennes(QString *erreur)
{
    return lire("demandes.miennes", erreur);
}

QVector<Demande> Demande::toutes(QString *erreur)
{
    return lire("demandes.liste", erreur);
}

QString Demande::objet() const
{
    const QString debut = du.toString("dd/MM/yyyy");
    if (type == QLatin1String("CONGE")) {
        return du == au ? QStringLiteral("Congé le %1").arg(debut)
                        : QStringLiteral("Congé du %1 au %2").arg(debut, au.toString("dd/MM/yyyy"));
    }
    return type == QLatin1String("HEURES") ? QStringLiteral("Correction des heures du %1").arg(debut)
                                           : QStringLiteral("Nouvelle tâche");
}

QString Demande::statut() const
{
    return enAttente()                      ? QStringLiteral("En attente")
        : etat == QLatin1String("ACCEPTEE") ? QStringLiteral("Acceptée")
                                            : QStringLiteral("Refusée");
}

QColor Demande::couleur() const
{
    return QColor(enAttente() ? "#e6c27a" : etat == QLatin1String("ACCEPTEE") ? "#7fc08a" : "#d98b8b");
}
