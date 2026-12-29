#pragma once
#include <QString>

// Identité de ce PC auprès du serveur. La clé n'est gardée que si un administrateur a autorisé
// la connexion par badge sur ce poste.
namespace Poste {
QString nom();
QString cle();
bool autorise();
bool autoriser(QString *erreur);
void oublier();
}
