#include "atelierassistant.h"

class AtelierSchema {
public:
    static QJsonObject words(const QString &description)
    {
        return QJsonObject{{"type", "string"}, {"description", description}};
    }

    static QJsonObject number(const QString &description)
    {
        return QJsonObject{{"type", "number"}, {"description", description}};
    }

    static QJsonObject tool(
        const QString &name, const QString &description, const QJsonObject &properties, const QJsonArray &required)
    {
        return QJsonObject{{"name", name}, {"description", description},
            {"parameters", QJsonObject{{"type", "object"}, {"properties", properties}, {"required", required}}}};
    }

    static QJsonObject client()
    {
        return QJsonObject{{"nom", words("Nom complet")}, {"mail", words("Adresse e-mail")},
            {"telephone", words("Téléphone, 8 à 12 chiffres")}, {"naissance", words("Date de naissance AAAA-MM-JJ")},
            {"categorie", words("Optionnel : Standard ou VIP")}};
    }

    static QJsonObject order()
    {
        return QJsonObject{{"client", words(Client)}, {"modele", words("Modèle commandé")},
            {"montant", number("Montant en DT")}, {"acompte", number("Acompte versé en DT")},
            {"livraison", words("Date de livraison AAAA-MM-JJ")},
            {"statut", words("En attente, En cours, Terminée ou Livrée")}};
    }

    static QJsonObject material()
    {
        return QJsonObject{{"nom", words("Nom de la matière")}, {"type", words("Tissu, Dentelle, Fil, Mercerie, Perles…")},
            {"couleur", words("Couleur")}, {"quantite", number("Quantité en stock")}, {"seuil", number("Seuil minimal")},
            {"unite", words("m, pièce, bobine ou kg")}, {"prix", number("Prix par unité en DT")},
            {"fournisseur", words("Fournisseur")}, {"lot", words("Optionnel : identifiant du lot")}};
    }

    static QJsonObject task()
    {
        return QJsonObject{{"commande", words(Order)}, {"etape", words("Étape de production")},
            {"employe", words("Nom ou id de l'employé, « aucun » pour le retirer")},
            {"debut", words("Date de début AAAA-MM-JJ")}, {"fin", words("Date de fin prévue AAAA-MM-JJ")},
            {"priorite", words("Haute, Moyenne ou Basse")}, {"avancement", number("Avancement de 0 à 100")}};
    }

    static QJsonObject with(QJsonObject fields, const QString &key, const QString &description)
    {
        fields.insert(key, words(description));
        return fields;
    }

    static inline const QString Client = QStringLiteral("Nom ou id du client");
    static inline const QString Order = QStringLiteral("Référence de la commande, exemple CMD-0009");
    static inline const QString Material = QStringLiteral("Nom, id ou lot de la matière");
    static inline const QString Task = QStringLiteral("Référence de la tâche de production, exemple TSK-0003");
};

QJsonArray AtelierAssistant::tools()
{
    using S = AtelierSchema;
    QJsonObject changedClient = S::with(S::client(), "client", S::Client);
    QJsonObject changedMaterial = S::with(S::material(), "matiere", S::Material);
    changedMaterial.remove("unite");
    return QJsonArray{
        S::tool("ajouter_client", "Ajoute un client.", S::client(), QJsonArray{"nom", "mail", "telephone", "naissance"}),
        S::tool("modifier_client", "Modifie un client (seulement les champs donnés).", changedClient, QJsonArray{"client"}),
        S::tool("supprimer_client", "Supprime un client.", QJsonObject{{"client", S::words(S::Client)}}, QJsonArray{"client"}),
        S::tool("ajouter_mesures", "Enregistre une nouvelle prise de mesures en cm. Une mesure absente garde sa dernière valeur.",
            QJsonObject{{"client", S::words(S::Client)}, {"poitrine", S::number("cm")}, {"taille", S::number("cm")},
                {"hanches", S::number("cm")}, {"epaules", S::number("cm")}, {"manche", S::number("cm")},
                {"hauteur", S::number("cm")}},
            QJsonArray{"client"}),
        S::tool("ajouter_commande", "Crée une commande client. Sans livraison, une date est proposée selon la charge.", S::order(),
            QJsonArray{"client", "modele", "montant"}),
        S::tool("modifier_commande", "Modifie une commande ou change son statut (seulement les champs donnés).",
            S::with(S::order(), "commande", S::Order), QJsonArray{"commande"}),
        S::tool("supprimer_commande", "Supprime une commande.", QJsonObject{{"commande", S::words(S::Order)}},
            QJsonArray{"commande"}),
        S::tool("ajouter_matiere", "Ajoute une matière première au stock.", S::material(),
            QJsonArray{"nom", "type", "couleur", "quantite", "seuil", "unite", "prix", "fournisseur"}),
        S::tool("modifier_matiere", "Modifie la fiche d'une matière (seulement les champs donnés).", changedMaterial,
            QJsonArray{"matiere"}),
        S::tool("supprimer_matiere", "Supprime une matière.", QJsonObject{{"matiere", S::words(S::Material)}},
            QJsonArray{"matiere"}),
        S::tool("mouvement_stock", "Ajoute une quantité reçue ou retire une quantité consommée du stock.",
            QJsonObject{{"matiere", S::words(S::Material)}, {"sens", S::words("entree ou sortie")},
                {"quantite", S::number("Quantité, toujours positive")}},
            QJsonArray{"matiere", "sens", "quantite"}),
        S::tool("ajouter_production", "Crée une tâche de production liée à une commande.", S::task(),
            QJsonArray{"commande", "etape", "fin"}),
        S::tool("modifier_production", "Modifie une tâche de production ou son avancement (seulement les champs donnés).",
            S::with(S::task(), "tache", S::Task), QJsonArray{"tache"}),
        S::tool("supprimer_production", "Supprime une tâche de production.", QJsonObject{{"tache", S::words(S::Task)}},
            QJsonArray{"tache"})};
}

bool AtelierAssistant::handles(const QString &name)
{
    for (const QJsonValue &tool : tools()) {
        if (tool.toObject().value("name").toString() == name) {
            return true;
        }
    }
    return false;
}
