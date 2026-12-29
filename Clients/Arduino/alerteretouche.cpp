#include "alerteretouche.h"
#include "client.h"

QString AlerteRetouche::pourLcd(const QString &texte)
{
    QString propre;
    for (const QChar c : texte.normalized(QString::NormalizationForm_D))
        if (c.unicode() >= 32 && c.unicode() < 127 && c != QLatin1Char('|'))
            propre += c;
    return propre.trimmed().left(16);
}

QByteArray AlerteRetouche::message(int clientId, const QString &nom)
{
    Client::Evolution e;
    QString detail = "Pas d'historique";
    if (Client::evolutionClient(clientId, e)) {
        const double ecart = e.ecarts[e.principale];
        detail = e.niveau == 0 ? QString("Aucune retouche")
                               : QString("%1 %2%3cm").arg(Client::nomsMesures()[e.principale],
                                                          ecart > 0 ? "+" : "", QString::number(ecart, 'f', 1));
    }
    return QString("A|%1|%2|%3\n").arg(e.niveau).arg(pourLcd(nom), pourLcd(detail)).toLatin1();
}
