#include "appels.h"
#include "stockmessage.h"
#include <QSet>

StockMessage StockMessage::pourCommande(int idCommande)
{
    const QString cmd = QStringLiteral("Cmd %1").arg(idCommande);
    QString erreur, erreurStock;
    const QJsonArray lignes = Appels::liste("commandes.matieres", {"commandes"}, &erreur);
    const QJsonArray stock = Appels::liste("matieres.liste", {"matieres"}, &erreurStock);
    if (!erreur.isEmpty() || !erreurStock.isEmpty()) {
        return StockMessage(QStringLiteral("Serveur"), QStringLiteral("indisponible"), 2);
    }

    QSet<int> besoins;
    for (const QJsonValue &v : lignes) {
        if (v["commande"].toInt() == idCommande) {
            besoins.insert(v["matiere"].toInt());
        }
    }
    bool aucuneMatiere = true, rupture = false;
    QString nomBas;
    double stockBas = 0;
    for (const QJsonValue &v : stock) {
        if (!besoins.contains(v["id"].toInt())) {
            continue;
        }
        aucuneMatiere = false;
        const double quantite = v["quantite"].toDouble();
        if (quantite <= 0) {
            rupture = true;
        } else if (quantite < v["seuil"].toDouble() && nomBas.isEmpty()) {
            nomBas = v["nom"].toString();
            stockBas = quantite;
        }
    }

    if (aucuneMatiere) {
        return StockMessage(cmd, QStringLiteral("Aucune matiere"), 0);
    }
    if (rupture) {
        return StockMessage(cmd, QStringLiteral("Rupture de stock"), 2);
    }
    if (!nomBas.isEmpty()) {
        return StockMessage(
            nomBas + QLatin1Char(' ') + QString::number(stockBas), QStringLiteral("Stock bas"), 2);
    }
    return StockMessage(cmd, QStringLiteral("Validee"), 1);
}
