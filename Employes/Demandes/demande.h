#pragma once
#include <QColor>
#include <QDate>
#include <QJsonObject>
#include <QVector>

class Demande {
public:
    int id = 0;
    QString nom, type, motif, etat, reponse;
    QDate du, au;
    QDateTime creee;

    static QVector<Demande> miennes(QString *erreur);
    static QVector<Demande> toutes(QString *erreur);
    bool enAttente() const
    {
        return etat == QLatin1String("ATTENTE");
    }
    QString objet() const;
    QString statut() const;
    QColor couleur() const;
};
