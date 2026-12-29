#include "appels.h"
#include "client.h"
#include "conversions.h"
#include "horloge.h"
#include <QHash>
#include <algorithm>

QString Client::erreurSql;

namespace {
QVector<Client> tous(QString *erreur)
{
    return listeDe<Client>(Appels::liste("clients.liste", {"clients"}, erreur), clientDe);
}

Client::Mesure mesureDe(const QJsonObject &o)
{
    Client::Mesure m;
    m.id = o.value("id").toInt();
    m.date = o.value("date").toString();
    m.poitrine = o.value("poitrine").toDouble();
    m.taille = o.value("taille").toDouble();
    m.hanches = o.value("hanches").toDouble();
    m.epaules = o.value("epaules").toDouble();
    m.manche = o.value("manche").toDouble();
    m.hauteur = o.value("hauteur").toDouble();
    return m;
}

QJsonObject mesureVersJson(const Client::Mesure &m)
{
    return {{"id", m.id}, {"date", m.date}, {"poitrine", m.poitrine}, {"taille", m.taille}, {"hanches", m.hanches},
        {"epaules", m.epaules}, {"manche", m.manche}, {"hauteur", m.hauteur}};
}
}

bool Client::ajouter()
{
    QJsonObject retour;
    if (!Appels::faire("clients.ajouter", ::versJson(*this), &erreurSql, &retour)) {
        return false;
    }
    id = retour.value("id").toInt();
    return true;
}

bool Client::modifier()
{
    if (id <= 0) {
        erreurSql = "Aucun client sélectionné pour la modification.";
        return false;
    }
    return Appels::faire("clients.modifier", ::versJson(*this), &erreurSql);
}

bool Client::supprimer(int id)
{
    return Appels::faire("clients.supprimer", {{"id", id}}, &erreurSql);
}

QList<Client> Client::afficher(const QString &recherche, const QString &categorie, int tri)
{
    QList<Client> liste;
    for (const Client &c : tous(&erreurSql)) {
        const bool trouve = recherche.isEmpty() || c.nom.contains(recherche, Qt::CaseInsensitive)
            || c.mail.contains(recherche, Qt::CaseInsensitive) || c.tel.contains(recherche)
            || QString::number(c.id).contains(recherche);
        if (trouve && (categorie.isEmpty() || c.categorie == categorie)) {
            liste << c;
        }
    }
    std::stable_sort(liste.begin(), liste.end(), [tri](const Client &a, const Client &b) {
        switch (tri) {
        case 1:
            return b.nom.compare(a.nom, Qt::CaseInsensitive) < 0;
        case 2:
            return a.score > b.score;
        case 3:
            return a.naissance < b.naissance;
        case 4:
            return a.id < b.id;
        default:
            return a.nom.compare(b.nom, Qt::CaseInsensitive) < 0;
        }
    });
    return liste;
}

bool Client::charger(int id, Client &resultat)
{
    for (const Client &c : tous(&erreurSql)) {
        if (c.id == id) {
            resultat = c;
            return true;
        }
    }
    if (erreurSql.isEmpty()) {
        erreurSql = "Client introuvable.";
    }
    return false;
}

Client::Stats Client::statistiques()
{
    Stats s;
    double scores = 0;
    for (const Client &c : tous(&erreurSql)) {
        ++s.total;
        s.vip += c.categorie == "VIP";
        scores += c.score;
    }
    s.scoreMoyen = s.total ? scores / s.total : 0;
    s.retouches = nombreRetouches();
    return s;
}

QList<QPair<int, QString>> Client::listeClients()
{
    QList<QPair<int, QString>> liste;
    for (const Client &c : afficher()) {
        liste << qMakePair(c.id, c.nom);
    }
    return liste;
}

QList<Client::Mesure> Client::mesures(int clientId)
{
    QList<Mesure> liste;
    const QJsonArray toutes = Appels::liste("mesures.liste", {"clients"}, &erreurSql);
    for (const QJsonValue &v : toutes) {
        if (v["client"].toInt() == clientId) {
            liste << mesureDe(v.toObject());
        }
    }
    return liste;
}

bool Client::ajouterMesure(int clientId, const Mesure &m)
{
    QJsonObject o = mesureVersJson(m);
    o.insert("client", clientId);
    return Appels::faire("mesures.ajouter", o, &erreurSql);
}

bool Client::modifierMesure(const Mesure &m)
{
    return Appels::faire("mesures.modifier", mesureVersJson(m), &erreurSql);
}

bool Client::supprimerMesure(int mesureId)
{
    return Appels::faire("mesures.supprimer", {{"id", mesureId}}, &erreurSql);
}

bool Client::ajouterCommande(int clientId, double montant, bool *devientVip)
{
    const QDate jour = Horloge::aujourdhui();
    QJsonObject retour;
    const bool ok = Appels::faire("commandes.ajouter",
        {{"client", clientId}, {"modele", "Commande client"}, {"montant", montant}, {"acompte", 0},
            {"date", jour.toString(Qt::ISODate)}, {"livraison", jour.addDays(30).toString(Qt::ISODate)},
            {"statut", "En attente"}},
        &erreurSql, &retour);
    if (devientVip) {
        *devientVip = ok && retour.value("devientVip").toBool();
    }
    return ok;
}

QList<Client::LigneFidelite> Client::classementFidelite()
{
    QHash<int, QPair<int, double>> achats;
    const QJsonArray commandes = Appels::liste("commandes.liste", {"commandes"}, &erreurSql);
    for (const QJsonValue &v : commandes) {
        QPair<int, double> &total = achats[v["client"].toInt()];
        ++total.first;
        total.second += v["montant"].toDouble();
    }
    QList<LigneFidelite> liste;
    for (const Client &c : afficher(QString(), QString(), 2)) {
        const QPair<int, double> total = achats.value(c.id);
        LigneFidelite l;
        l.id = c.id;
        l.nom = c.nom;
        l.nbCommandes = total.first;
        l.montant = total.second;
        l.score = c.score;
        l.categorie = c.categorie;
        liste << l;
    }
    return liste;
}

QList<QPair<QString, int>> Client::repartitionCategories()
{
    QMap<QString, int> nombre;
    for (const Client &c : tous(&erreurSql)) {
        ++nombre[c.categorie];
    }
    QList<QPair<QString, int>> liste;
    for (auto it = nombre.cbegin(); it != nombre.cend(); ++it) {
        liste << qMakePair(it.key(), it.value());
    }
    return liste;
}

QList<QPair<QString, int>> Client::topScores(int n)
{
    QList<QPair<QString, int>> liste;
    for (const Client &c : afficher(QString(), QString(), 2).mid(0, n)) {
        liste << qMakePair(c.nom, c.score);
    }
    return liste;
}
