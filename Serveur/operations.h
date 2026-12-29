#pragma once
#include "protocole.h"
#include <QDateTime>
#include <QHash>
#include <QJsonObject>
#include <QJsonValue>
#include <QSet>
#include <functional>

enum class Acces { Public, Connecte, Employe, Admin };

class Appelant {
public:
    int compte = 0;
    int employe = 0;
    int connexion = 0;
    bool admin = false;
    bool motDePasseTemporaire = false;
    bool badge = false;
    QString poste;
    QDateTime expire;
};

class Resultat {
public:
    QJsonValue donnees;
    Erreur erreur = Erreur::Aucune;
    QString message;
    QSet<QString> sujets;
    QSet<int> employes;
    // Notifications déjà enregistrées, à montrer tout de suite : compte → contenu.
    QList<QPair<int, QJsonObject>> avis;
    bool secret = false;
    bool deja = false;
    std::function<void()> apres;

    bool ok() const
    {
        return erreur == Erreur::Aucune;
    }
    static Resultat reussi(const QJsonValue &donnees = {}, const QSet<QString> &sujets = {},
        const QSet<int> &employes = {});
    static Resultat refus(Erreur erreur, const QString &message);
};

class Operations {
public:
    static constexpr int CalculsMax = 32;
    using Fonction = std::function<Resultat(const Appelant &, const QJsonObject &)>;

    // Calcul long : préparé dans le fil principal, calculé à part, terminé dans le fil principal.
    using Suite = std::function<Resultat()>;
    using Travail = std::function<Suite()>;
    using Preparation = std::function<Travail(const Appelant &, const QJsonObject &)>;

    void ajouter(const QString &nom, Acces acces, bool ecriture, Fonction fonction);
    void ajouterLente(const QString &nom, Acces acces, bool ecriture, Preparation preparation);
    Resultat executer(const QString &nom, const Appelant &appelant, const QJsonObject &args, const QString &requete);
    void executerAsync(const QString &nom, const Appelant &appelant, const QJsonObject &args, const QString &requete,
        QObject *contexte, std::function<void(const Resultat &)> fin);
    QStringList noms() const;
    Acces acces(const QString &nom) const;

    std::function<bool()> debut, valider;
    std::function<void()> annuler;
    std::function<bool(const Appelant &, const QString &requete, Resultat *)> dejaFaite;
    std::function<bool(const Appelant &, const QString &requete, const Resultat &)> retenir;

private:
    class Entree {
    public:
        Acces acces = Acces::Admin;
        bool ecriture = false;
        Fonction fonction;
        Preparation preparation;
    };
    static Resultat controler(const Entree &entree, const QString &nom, const Appelant &appelant);
    static Resultat proteger(const QString &nom, const Suite &suite);
    bool commencer(const QString &nom, const Appelant &appelant, const QString &requete, Resultat *resultat) const;
    Resultat terminer(const QString &nom, const Appelant &appelant, const QString &requete, const Suite &suite);
    QHash<QString, Entree> m_entrees;
    int m_calculs = 0;
};
