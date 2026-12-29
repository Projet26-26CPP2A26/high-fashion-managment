#include "client.h"
#include <QDate>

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
    for (const QPair<int, QString> &client : listeClients()) {
        Evolution e;
        if (evolutionClient(client.first, e) && e.niveau > 0)
            ++total;
    }
    return total;
}

int Client::indice(double valeur, const QList<double> &seuils)
{
    int i = 0;
    while (i < seuils.size() && valeur >= seuils[i])
        ++i;
    return i;
}

QString Client::tailleRecommandee(int clientId, QString *detail)
{
    const QList<Mesure> m = mesures(clientId);
    if (m.isEmpty()) {
        if (detail) *detail = "Aucune mensuration enregistrée pour ce client.";
        return QString();
    }

    static const QStringList tailles = { "XS", "S", "M", "L", "XL", "XXL" };
    const Mesure &d = m.first();
    const int iP = indice(d.poitrine, { 84, 92, 100, 108, 116 });
    const int iT = indice(d.taille,   { 68, 76, 84, 92, 100 });
    const int iH = indice(d.hanches,  { 92, 100, 108, 116, 124 });
    const int best = qMax(iP, qMax(iT, iH));

    if (detail)
        *detail = QString("Poitrine → %1\nTaille → %2\nHanches → %3\n\n(d'après les mesures du %4)")
                      .arg(tailles[iP], tailles[iT], tailles[iH])
                      .arg(QDate::fromString(d.date.left(10), Qt::ISODate).toString("dd/MM/yyyy"));
    return tailles[best];
}
