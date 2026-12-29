#include "client.h"
#include "horloge.h"
#include <QRegularExpression>

Client::Client(int id, const QString &nom, const QString &mail, const QString &tel,
               const QString &naissance, const QString &mensuration, const QString &categorie)
    : id(id), nom(nom), mail(mail), tel(tel), naissance(naissance),
      mensuration(mensuration), categorie(categorie)
{
}

bool Client::valider(QString &erreur) const
{
    static const QRegularExpression rxMail(R"(^[\w.+-]+@[\w-]+\.[\w.-]+$)");
    static const QRegularExpression rxTel(R"(^\+?\d{8,12}$)");

    if (nom.trimmed().isEmpty())      { erreur = "Le nom est obligatoire."; return false; }
    if (nom.size() > 100)             { erreur = "Le nom est trop long (100 caractères maximum)."; return false; }
    if (!rxMail.match(mail).hasMatch()) { erreur = "Adresse mail invalide."; return false; }
    if (!rxTel.match(tel).hasMatch())   { erreur = "Téléphone invalide (8 à 12 chiffres)."; return false; }

    const QDate d = QDate::fromString(naissance, Qt::ISODate);
    if (!d.isValid() || d >= Horloge::aujourdhui()) {
        erreur = "La date de naissance doit être une date valide dans le passé.";
        return false;
    }
    if (mensuration.size() > 100)     { erreur = "Le résumé des mensurations est trop long."; return false; }
    if (categorie != "Standard" && categorie != "VIP") {
        erreur = "Catégorie invalide.";
        return false;
    }
    return true;
}

QStringList Client::nomsMesures()
{
    return { "Poitrine", "Taille", "Hanches", "Épaules", "Manche", "Hauteur" };
}
