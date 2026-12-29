#include "appels.h"
#include "order.h"
#include <QHash>

namespace {
QJsonObject versJson(const AtelierOrder &c)
{
    return {{"id", c.id()}, {"date", c.date().toString(Qt::ISODate)}, {"client", c.clientId()}, {"modele", c.modele()},
        {"montant", c.montant()}, {"acompte", c.acompte()}, {"livraison", c.livraison().toString(Qt::ISODate)},
        {"statut", c.statut()}, {"version", c.version()}};
}
}

bool AtelierOrder::ajouter()
{
    QJsonObject retour;
    if (!Appels::faire("commandes.ajouter", versJson(*this), &s_erreur, &retour)) {
        return false;
    }
    m_id = retour.value("id").toInt();
    return true;
}

bool AtelierOrder::creerDepuisDevis(const QVector<QuoteLine> &lignes, QStringList *bas)
{
    QJsonArray matieres;
    for (const QuoteLine &l : lignes) {
        matieres.append(QJsonObject{{"matiere", l.matiereId()}, {"quantite", l.qte()}});
    }
    QJsonObject retour;
    if (!Appels::faire(
            "commandes.creerDepuisDevis", {{"commande", versJson(*this)}, {"lignes", matieres}}, &s_erreur, &retour)) {
        return false;
    }
    m_id = retour.value("id").toInt();
    const QJsonArray alertes = retour.value("bas").toArray();
    for (const QJsonValue &v : alertes) {
        bas->append(v.toString());
    }
    return true;
}

bool AtelierOrder::modifier() const
{
    return Appels::faire("commandes.modifier", versJson(*this), &s_erreur);
}

bool AtelierOrder::supprimer(int id)
{
    return Appels::faire("commandes.supprimer", {{"id", id}}, &s_erreur);
}

QVector<AtelierOrder> AtelierOrder::afficher()
{
    QVector<AtelierOrder> list;
    const QJsonArray commandes = Appels::liste("commandes.liste", {"commandes"}, &s_erreur);
    list.reserve(commandes.size());
    for (const QJsonValue &v : commandes) {
        AtelierOrder c(v["id"].toInt(), QDate::fromString(v["date"].toString(), Qt::ISODate), v["client"].toInt(),
            v["modele"].toString(), v["montant"].toDouble(), v["acompte"].toDouble(),
            QDate::fromString(v["livraison"].toString(), Qt::ISODate), v["statut"].toString());
        c.setVersion(v["version"].toInt());
        list << c;
    }
    return list;
}

QVector<AtelierClient> AtelierClient::afficher()
{
    QVector<AtelierClient> list;
    const QJsonArray clients = Appels::liste("clients.liste", {"clients"}, &s_erreur);
    for (const QJsonValue &v : clients) {
        list << AtelierClient(v["id"].toInt(), v["nom"].toString(),
            v["categorie"].toString().compare(QLatin1String("VIP"), Qt::CaseInsensitive) == 0);
    }
    return list;
}

QSet<int> AtelierClient::clientsVipAuto()
{
    QHash<int, QPair<double, int>> achats;
    for (const AtelierOrder &c : AtelierOrder::afficher()) {
        QPair<double, int> &total = achats[c.clientId()];
        total.first += c.montant();
        ++total.second;
    }
    QSet<int> vip;
    for (auto it = achats.cbegin(); it != achats.cend(); ++it) {
        if (it->first >= SeuilMontant || it->second >= SeuilNombre) {
            vip.insert(it.key());
        }
    }
    return vip;
}

double AtelierClient::cumul(int clientId)
{
    double total = 0;
    for (const AtelierOrder &c : AtelierOrder::afficher()) {
        if (c.clientId() == clientId) {
            total += c.montant();
        }
    }
    return total;
}

int AtelierClient::creer(const QString &nom, const QString &mail)
{
    QJsonObject retour;
    return Appels::faire("clients.creerRapide", {{"nom", nom}, {"mail", mail}}, &s_erreur, &retour)
        ? retour.value("id").toInt()
        : -1;
}

QVector<AtelierMaterial> AtelierMaterial::afficher()
{
    QVector<AtelierMaterial> list;
    const QJsonArray matieres = Appels::liste("matieres.liste", {"matieres"});
    for (const QJsonValue &v : matieres) {
        AtelierMaterial m;
        m.setId(v["id"].toInt());
        m.setNom(v["nom"].toString());
        m.setType(v["type"].toString());
        m.setCouleur(v["couleur"].toString());
        m.setQuantite(v["quantite"].toDouble());
        m.setSeuil(v["seuil"].toDouble());
        m.setPrix(v["prix"].toDouble());
        m.setFournisseur(v["fournisseur"].toString());
        m.setLot(v["lot"].toString());
        list << m;
    }
    return list;
}
