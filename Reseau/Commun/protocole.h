#pragma once
#include <QString>
#include <QStringList>

enum class Erreur { Aucune, Invalide, NonConnecte, Interdit, Introuvable, Conflit, Verrouille, Base, HorsLigne };

namespace Protocole {
QString code(Erreur erreur);
Erreur erreurDe(const QString &code);
int http(Erreur erreur);
QStringList sujets();
}
