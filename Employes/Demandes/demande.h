#pragma once
#include <QColor>
#include <QDate>
#include <QJsonObject>
#include <QVector>

// Demande d'un employé au responsable RH, telle que le serveur l'envoie.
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
