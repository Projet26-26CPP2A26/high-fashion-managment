#include "stockmessage.h"

#include <QDebug>
#include <QSqlError>
#include <QSqlQuery>
#include <QSqlDatabase>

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

    // Pour chaque matiere de la commande : stock, minimum et besoin total
    QSqlQuery q(QSqlDatabase::database(QStringLiteral("oracle"), false));
    q.prepare(QStringLiteral(
        "SELECT m.name, m.quantity, m.minimum, SUM(n.quantite) AS besoin "
        "FROM necessite n "
        "JOIN production p ON p.id = n.id_production "
        "JOIN materials m ON m.id = n.id_matiere "
        "WHERE p.id_commande = :id "
        "GROUP BY m.id, m.name, m.quantity, m.minimum"));
    q.bindValue(QStringLiteral(":id"), idCommande);

    if (!q.exec()) {
        qDebug() << "StockMessage : erreur SQL" << q.lastError().text();
        return StockMessage(QStringLiteral("Base de donnees"),
                            QStringLiteral("indisponible"), 2);
    }

    bool aucuneMatiere = true;
    bool insuffisant = false;
    QString nomBas;          // premiere matiere qui passera sous le minimum
    double stockBas = 0;

    while (q.next()) {
        aucuneMatiere = false;
        const QString nom = q.value(0).toString();
        const double stock = q.value(1).toDouble();
        const double minimum = q.value(2).toDouble();
        const double besoin = q.value(3).toDouble();

        if (besoin > stock) {
            insuffisant = true;
        } else if (stock - besoin < minimum && nomBas.isEmpty()) {
            nomBas = nom;
            stockBas = stock;
        }
    }

    if (aucuneMatiere) {
        return StockMessage(cmd, QStringLiteral("Aucune matiere"), 0);
    }
    if (insuffisant) {
        return StockMessage(cmd, QStringLiteral("Stock insuffisant"), 2);
    }
    if (!nomBas.isEmpty()) {
        return StockMessage(nomBas + QLatin1Char(' ') + QString::number(stockBas),
                            QStringLiteral("Stock bas"), 2);
    }
    return StockMessage(cmd, QStringLiteral("Validee"), 1);
}
