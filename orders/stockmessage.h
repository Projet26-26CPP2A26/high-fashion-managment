#ifndef STOCKMESSAGE_H
#define STOCKMESSAGE_H

#include <QByteArray>
#include <QString>

// Construit le message "ligne1|ligne2|etat\n" a envoyer a l'Arduino
// pour une commande, a partir du stock de matieres dans Oracle.
//   etat 1 = commande validee, stock suffisant (3 bips aigus)
//   etat 2 = stock insuffisant ou stock bas    (1 bip grave)
//   etat 0 = information sans bip
class StockMessage
{
public:
    static StockMessage pourCommande(int idCommande);

    QString ligne1() const { return m_ligne1; }
    QString ligne2() const { return m_ligne2; }
    int etat() const { return m_etat; }

    // Message pret a envoyer : ligne1|ligne2|etat\n
    QByteArray enLigne() const;

private:
    StockMessage(const QString &l1, const QString &l2, int etat);

    // Le LCD ne gere pas les accents : on les enleve, on remplace '|',
    // et on limite a 16 caracteres.
    static QString nettoyer(const QString &texte);

    QString m_ligne1;
    QString m_ligne2;
    int m_etat;
};

#endif // STOCKMESSAGE_H
