#pragma once
#include "operations.h"

class Comptes;

// Chaque module déclare ici les opérations que les postes peuvent demander.
namespace Registre {
void employes(Operations &operations, Comptes &comptes);
void clients(Operations &operations);
void commandes(Operations &operations);
void matieres(Operations &operations);
void production(Operations &operations);
void demandes(Operations &operations);
}
