#pragma once
#include "operations.h"
#include <QHash>

class Employee;

// Séances de travail, tâches, dépôts, pointages, badges et journal de l'équipe.
class Activite {
public:
    static constexpr int TailleMax = 10 * 1024 * 1024;

    void enregistrer(Operations &operations);
    Resultat refuser(const QString &libelle, const QString &via, const QString &detail);

    std::function<QDateTime()> heure = [] {
        return QDateTime::currentDateTime();
    };
    // Connexions réellement ouvertes en ce moment, données par le serveur.
    std::function<QSet<int>()> connexions = [] {
        return QSet<int>();
    };

private:
    void enregistrerSeances(Operations &ops);
    void enregistrerTaches(Operations &ops);
    void enregistrerBadges(Operations &ops);
    void enregistrerJournal(Operations &ops);

    Resultat ouvrir(const Appelant &appelant, const QJsonObject &args);
    Resultat sauver(const Appelant &appelant, const QJsonObject &args, bool fermer);
    Resultat seances(const QDate &jour);
    Resultat semaine(int employe, int jours);
    void rattraper(int employe, const QJsonObject &args);
    void cumuler(int seance, int plafond, const QJsonObject &args);
    bool avancerTache(int employe, int plafond, const QJsonObject &args);
    void clore(int seance, int employe, const QDateTime &fin, const QString &motif);
    bool noterRetard(int employe, const QDateTime &debut, const QJsonArray &notes);
    void premieresTaches(const Employee &employe);

    Resultat taches(const QString &condition, const QVariantList &valeurs, const QString &ordre);
    Resultat miennes(int employe);
    Resultat demarrer(int employe, int tache);
    Resultat deposer(int employe, const QJsonObject &args);
    Resultat revoir(const QJsonObject &args);
    Resultat affecter(const QJsonObject &args);
    Resultat affectations();
    Resultat terminer(int tache);
    Resultat lireFichier(const Appelant &appelant, int depot);

    Resultat pointages();
    Resultat corriger(const QJsonObject &args);
    bool passer(int employe, bool arrivee, const QString &uid);
    void pointer(int employe, bool arrivee, const QString &origine, const QDateTime &le);
    void partir(int employe, const QDateTime &le, const QDateTime &seanceSuivante);
    void majPointage(int employe, const QDate &jour);
    bool present(int employe, int *secondes = nullptr);
    int travailBadge(int employe);
    QString scanner(int employe, const QString &uid, bool *arrivee);
    Resultat scan(const QString &uid);
    Resultat badges();
    Resultat associer(const QString &uid, int employe);

    void noter(int employe, const QString &qui, const QString &texte, const QDateTime &le);
    void passage(int employe, const QString &libelle, const QString &via, const QString &genre, const QString &detail,
        const QDateTime &le = {});
    Resultat journal(const QJsonObject &args);
    Resultat passages(const QJsonObject &args);

    // Poste qui tient chaque séance ouverte : séance → connexion.
    QHash<int, int> m_tenues;
};
