#include "stockmessage.h"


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
