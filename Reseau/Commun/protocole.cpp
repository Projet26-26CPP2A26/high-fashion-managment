#include "protocole.h"

namespace {
class Ligne {
public:
    Erreur erreur;
    const char *code;
    int http;
};
const Ligne kErreurs[] = {
    {Erreur::Aucune, "aucune", 200},
    {Erreur::Invalide, "invalide", 400},
    {Erreur::NonConnecte, "non_connecte", 401},
    {Erreur::Interdit, "interdit", 403},
    {Erreur::Introuvable, "introuvable", 404},
    {Erreur::Conflit, "conflit", 409},
    {Erreur::Verrouille, "verrouille", 429},
    {Erreur::Base, "base", 503},
    {Erreur::HorsLigne, "hors_ligne", 503},
};
}

QString Protocole::code(Erreur erreur)
{
    return QString::fromLatin1(kErreurs[int(erreur)].code);
}

Erreur Protocole::erreurDe(const QString &code)
{
    for (const Ligne &ligne : kErreurs) {
        if (code == QLatin1String(ligne.code)) {
            return ligne.erreur;
        }
    }
    return Erreur::Base;
}

int Protocole::http(Erreur erreur)
{
    return kErreurs[int(erreur)].http;
}

QStringList Protocole::sujets()
{
    return {QStringLiteral("employes"), QStringLiteral("pointages"), QStringLiteral("taches"),
        QStringLiteral("seances"), QStringLiteral("journal"), QStringLiteral("badges"), QStringLiteral("clients"),
        QStringLiteral("commandes"), QStringLiteral("matieres"), QStringLiteral("production"),
        QStringLiteral("environnement"), QStringLiteral("demandes"), QStringLiteral("notifications"),
        QStringLiteral("comptes"), QStringLiteral("postes"), QStringLiteral("parametres")};
}
