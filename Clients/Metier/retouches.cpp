#include "client.h"
#include <QDate>
#include <QSqlQuery>

int Client::clientDeMesure(int mesureId)
{
    QSqlQuery q;
    q.prepare("SELECT client_id FROM mesures WHERE id = :id");
    q.bindValue(":id", mesureId);
    if (!executer(q))
        return -1;
    if (!q.next()) {
        erreurSql = "Prise de mesures introuvable.";
        return -1;
    }
    return q.value(0).toInt();
}

bool Client::actualiserResume(int clientId)
{
    const QList<Mesure> liste = mesures(clientId);
    QString resume = "Aucune mesure";
    if (!liste.isEmpty())
        resume = QString("P%1 / T%2 / H%3")
                     .arg(liste[0].poitrine, 0, 'f', 0)
                     .arg(liste[0].taille, 0, 'f', 0)
                     .arg(liste[0].hanches, 0, 'f', 0);
    QSqlQuery q;
    q.prepare("UPDATE clients SET mensuration = :resume WHERE id = :id");
    q.bindValue(":resume", resume);
    q.bindValue(":id", clientId);
    return executer(q);
}

bool Client::modifierMesure(const Mesure &m)
{
    const QDate date = QDate::fromString(m.date.left(10), Qt::ISODate);
    if (!date.isValid() || date > QDate::currentDate()) {
        erreurSql = "La date doit être valide et ne pas être dans le futur.";
        return false;
    }
    const int clientId = clientDeMesure(m.id);
    if (clientId < 0)
        return false;

    QSqlQuery q;
    q.prepare("UPDATE mesures SET date_mesure = :jour, poitrine = :poitrine, taille = :taille, hanches = :hanches, "
              "epaules = :epaules, manche = :manche, hauteur = :hauteur WHERE id = :id");
    q.bindValue(":jour", date.toString(Qt::ISODate));
    q.bindValue(":poitrine", m.poitrine);
    q.bindValue(":taille", m.taille);
    q.bindValue(":hanches", m.hanches);
    q.bindValue(":epaules", m.epaules);
    q.bindValue(":manche", m.manche);
    q.bindValue(":hauteur", m.hauteur);
    q.bindValue(":id", m.id);
    return executer(q) && actualiserResume(clientId);
}

bool Client::supprimerMesure(int mesureId)
{
    const int clientId = clientDeMesure(mesureId);
    if (clientId < 0)
        return false;
    QSqlQuery q;
    q.prepare("DELETE FROM mesures WHERE id = :id");
    q.bindValue(":id", mesureId);
    return executer(q) && actualiserResume(clientId);
}

QStringList Client::nomsMesures()
{
    return { "Poitrine", "Taille", "Hanches", "Épaules", "Manche", "Hauteur" };
}

void Client::analyser(Evolution &e)
{
    static const QStringList plus = { "Élargir la poitrine", "Élargir la taille", "Élargir les hanches",
                                      "Élargir les épaules", "Rallonger les manches", "Rallonger la longueur" };
    static const QStringList moins = { "Reprendre la poitrine", "Reprendre la taille", "Reprendre les hanches",
                                       "Reprendre les épaules", "Raccourcir les manches", "Raccourcir la longueur" };
    const QList<double> avant = e.avant.valeurs(), apres = e.apres.valeurs();
    QStringList travail;
    for (int i = 0; i < avant.size(); ++i) {
        const double ecart = apres[i] - avant[i];
        e.ecarts << ecart;
        if (qAbs(ecart) > qAbs(e.ecarts[e.principale]))
            e.principale = i;
        const bool aFaire = qAbs(ecart) >= SEUIL_RETOUCHE;
        e.retouches << (aFaire ? (ecart > 0 ? plus[i] : moins[i]) : QString());
        if (aFaire)
            travail << e.retouches.last().toLower();
    }
    if (travail.isEmpty()) {
        e.conseil = "Les mesures ont peu changé : les vêtements existants vont toujours.";
        return;
    }
    e.niveau = qAbs(e.ecarts[e.principale]) >= SEUIL_IMPORTANT ? 2 : 1;
    e.conseil = "À faire : " + travail.join(", ") + ".";
}

bool Client::evolutionClient(int clientId, Evolution &resultat)
{
    const QList<Mesure> liste = mesures(clientId);
    if (liste.size() < 2)
        return false;
    resultat = Evolution();
    resultat.apres = liste[0];
    resultat.avant = liste[1];
    analyser(resultat);
    return true;
}

int Client::nombreRetouches()
{
    int total = 0;
    QSqlQuery q;
    q.prepare("SELECT client_id FROM mesures GROUP BY client_id HAVING COUNT(*) > 1");
    if (!executer(q))
        return 0;
    QList<int> clients;
    while (q.next())
        clients << q.value(0).toInt();
    for (int id : clients) {
        Evolution e;
        if (evolutionClient(id, e) && e.niveau > 0)
            ++total;
    }
    return total;
}
