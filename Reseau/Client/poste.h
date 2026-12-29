#pragma once
#include <QString>

namespace Poste {
QString nom();
QString cle();
bool autorise();
bool autoriser(QString *erreur);
void oublier();
}
