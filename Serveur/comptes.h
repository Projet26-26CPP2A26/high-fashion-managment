#pragma once
#include "motdepasse.h"
#include "operations.h"
#include <QHash>

class Comptes {
public:
    static constexpr int EssaisMax = 5, VerrouSecondes = 300;
    static constexpr int DureeSession = 12 * 3600, DureeInactive = 30 * 60;

    Operations::Travail connecter(const QString &identifiant, const QString &motDePasse, const QString &poste);
    Resultat connecterBadge(const QString &uid, const QString &clePoste);
    Appelant identifier(const QByteArray &jeton);
    void toucher(const QSet<int> &connexions);
    Resultat fermer(const Appelant &appelant);
    Operations::Travail changer(const Appelant &appelant, const QString &ancien, const QString &nouveau);

    Operations::Travail creer(int employe, const QString &identifiant, const QString &role);
    Operations::Travail creerAdmin(const QString &identifiant, const QString &motDePasse);
    Operations::Travail remplacer(const QString &identifiant, const QString &motDePasse);
    Operations::Travail reinitialiser(const Appelant &appelant, int compte);
    Resultat activer(const Appelant &appelant, int compte, bool actif);
    Resultat liste(const Appelant &appelant);
    Resultat approuverPoste(const QString &nom, const QString &cle);
    Resultat postes();
    Resultat retirerPoste(int poste);

    void enregistrer(Operations &operations);

    std::function<QDateTime()> heure = [] {
        return QDateTime::currentDateTime();
    };
    std::function<void(const QString &libelle, const QString &via, const QString &detail)> refusee;
    std::function<void(int compte, int sauf, const QString &raison)> couper;

private:
    class Fiche {
    public:
        int id = 0, employe = 0;
        QString identifiant;
        bool admin = false, temporaire = false, actif = false;
        MotDePasse::Empreinte empreinte;
    };
    class Essais {
    public:
        int echecs = 0;
        QDateTime dernier;
    };
    static Fiche lire(const QString &condition, const QVariant &valeur);
    static QString hacher(const QByteArray &secret);
    Resultat ouvrir(const Fiche &fiche, const QString &poste, bool badge);
    Resultat inserer(int employe, const QString &identifiant, bool admin, const MotDePasse::Empreinte &empreinte,
        const QString &temporaire);
    bool verrouille(const QString &identifiant);
    void noterEchec(const QString &identifiant);
    std::function<void()> coupure(int compte, int sauf, const QString &raison) const;

    QHash<QString, Essais> m_essais;
};
