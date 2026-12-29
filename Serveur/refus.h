#pragma once
#include "protocole.h"
#include <exception>

// Refus normal d'une opération (donnée invalide, conflit…), à distinguer d'une panne.
class Refus : public std::exception {
public:
    Erreur erreur;
    QString message;

    Refus(Erreur e, const QString &texte)
        : erreur(e)
        , message(texte)
    {
    }
    const char *what() const noexcept override
    {
        return "refus";
    }
    static Refus conflit()
    {
        return {Erreur::Conflit,
            QStringLiteral("Cette fiche a été modifiée par un autre poste. Rechargez-la avant d'enregistrer.")};
    }
};
