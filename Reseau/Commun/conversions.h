#pragma once
#include "client.h"
#include "employee.h"
#include "material.h"
#include "productionstore.h"
#include <QJsonArray>
#include <QJsonObject>
#include <QVector>

// Traduction des fiches entre les postes et le serveur.
QJsonObject versJson(const Employee &e);
Employee employeDe(const QJsonObject &o);
QJsonObject versJson(const Client &c);
Client clientDe(const QJsonObject &o);
QJsonObject versJson(const Material &m);
Material matiereDe(const QJsonObject &o);
QJsonObject versJson(const Task &t);
Task tacheDe(const QJsonObject &o);

template <typename Liste>
QJsonArray listeJson(const Liste &liste)
{
    QJsonArray sortie;
    for (const auto &fiche : liste) {
        sortie.append(versJson(fiche));
    }
    return sortie;
}

template <typename Fiche>
QVector<Fiche> listeDe(const QJsonValue &valeur, Fiche (*lire)(const QJsonObject &))
{
    QVector<Fiche> sortie;
    const QJsonArray liste = valeur.toArray();
    sortie.reserve(liste.size());
    for (const QJsonValue &v : liste) {
        sortie.append(lire(v.toObject()));
    }
    return sortie;
}
