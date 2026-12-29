#pragma once
#include "operations.h"

namespace Notifications {
void creer(Resultat &resultat, int compte, const QString &titre, const QString &texte, const QString &sujet);
void administrateurs(Resultat &resultat, const QString &titre, const QString &texte, const QString &sujet);
void employe(Resultat &resultat, int employe, const QString &titre, const QString &texte, const QString &sujet);
}
