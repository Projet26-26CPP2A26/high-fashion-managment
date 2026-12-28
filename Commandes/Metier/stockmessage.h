#pragma once
#include <QByteArray>
#include <QString>

class StockMessage
{
public:
    static StockMessage pourCommande(int idCommande);

    QString ligne1() const { return m_ligne1; }
    QString ligne2() const { return m_ligne2; }
    int etat() const { return m_etat; }

    QByteArray enLigne() const;

private:
    StockMessage(const QString &l1, const QString &l2, int etat);

    static QString nettoyer(const QString &texte);

    QString m_ligne1;
    QString m_ligne2;
    int m_etat;
};
