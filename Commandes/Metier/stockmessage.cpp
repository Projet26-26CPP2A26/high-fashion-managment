#include "stockmessage.h"

#include <QSqlQuery>

StockMessage::StockMessage(const QString &l1, const QString &l2, int etat)
    : m_ligne1(nettoyer(l1)), m_ligne2(nettoyer(l2)), m_etat(etat)
{
}

QString StockMessage::nettoyer(const QString &texte)
{
    const QString decompose = texte.normalized(QString::NormalizationForm_D);
    QString resultat;
    for (const QChar &c : decompose) {
        if (c == QLatin1Char('|')) {
            resultat += QLatin1Char('-');
        } else if (c.unicode() >= 32 && c.unicode() < 127) {
            resultat += c;
        }
    }
    return resultat.trimmed().left(16);
}

QByteArray StockMessage::enLigne() const
{
    const QString message = m_ligne1 + QLatin1Char('|') + m_ligne2
                          + QLatin1Char('|') + QString::number(m_etat) + QLatin1Char('\n');
    return message.toLatin1();
}

StockMessage StockMessage::pourCommande(int idCommande)
{
    const QString cmd = QStringLiteral("Cmd %1").arg(idCommande);

    QSqlQuery q;
    q.prepare(QStringLiteral(
        "SELECT DISTINCT m.name, m.quantity, m.minimum "
        "FROM commande_matieres n JOIN materials m ON m.id = n.matiere_id "
        "WHERE n.commande_id = :id"));
    q.bindValue(QStringLiteral(":id"), idCommande);

    if (!q.exec()) {
        return StockMessage(QStringLiteral("Base de donnees"),
                            QStringLiteral("indisponible"), 2);
    }

    bool aucuneMatiere = true;
    bool rupture = false;
    QString nomBas;
    double stockBas = 0;

    while (q.next()) {
        aucuneMatiere = false;
        const QString nom = q.value(0).toString();
        const double stock = q.value(1).toDouble();
        const double minimum = q.value(2).toDouble();

        if (stock <= 0) {
            rupture = true;
        } else if (stock < minimum && nomBas.isEmpty()) {
            nomBas = nom;
            stockBas = stock;
        }
    }

    if (aucuneMatiere) {
        return StockMessage(cmd, QStringLiteral("Aucune matiere"), 0);
    }
    if (rupture) {
        return StockMessage(cmd, QStringLiteral("Rupture de stock"), 2);
    }
    if (!nomBas.isEmpty()) {
        return StockMessage(nomBas + QLatin1Char(' ') + QString::number(stockBas),
                            QStringLiteral("Stock bas"), 2);
    }
    return StockMessage(cmd, QStringLiteral("Validee"), 1);
}
