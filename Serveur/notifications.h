#pragma once
#include "operations.h"

// Enregistre une notification dans la même transaction que l'action, et la joint au résultat pour l'envoi en direct.
namespace Notifications {
void creer(Resultat &resultat, int compte, const QString &titre, const QString &texte, const QString &sujet);
void administrateurs(Resultat &resultat, const QString &titre, const QString &texte, const QString &sujet);
void employe(Resultat &resultat, int employe, const QString &titre, const QString &texte, const QString &sujet);
}
