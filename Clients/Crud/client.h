#pragma once
#include <QList>
#include <QPair>
#include <QString>
#include <QStringList>

class QSqlQuery;

class Client
{
public:
    static constexpr int SEUIL_VIP = 100;
    static constexpr double SEUIL_RETOUCHE = 2;
    static constexpr double SEUIL_IMPORTANT = 4;

    class Mesure {
    public:
        int id = 0;
        QString date;
        double poitrine = 0, taille = 0, hanches = 0;
        double epaules = 0, manche = 0, hauteur = 0;
        QList<double> valeurs() const { return { poitrine, taille, hanches, epaules, manche, hauteur }; }
    };
    class LigneFidelite {
    public:
        int id = 0;
        QString nom;
        int nbCommandes = 0;
        double montant = 0;
        int score = 0;
        QString categorie;
    };
    class Stats {
    public:
        int total = 0;
        int vip = 0;
        int retouches = 0;
        double scoreMoyen = 0;
    };
    class Evolution {
    public:
        Mesure avant, apres;
        QList<double> ecarts;
        QStringList retouches;
        QString conseil;
        int principale = 0;
        int niveau = 0;
    };

    Client() {}
    Client(int id, const QString &nom, const QString &mail, const QString &tel,
           const QString &naissance, const QString &mensuration,
           const QString &categorie = QStringLiteral("Standard"));

    int getID() const                { return id; }
    QString getNom() const           { return nom; }
    QString getMail() const          { return mail; }
    QString getTel() const           { return tel; }
    QString getNaissance() const     { return naissance; }
    QString getMensuration() const   { return mensuration; }
    QString getCategorie() const     { return categorie; }
    int getScore() const             { return score; }

    void setID(int v)                       { id = v; }
    void setNom(const QString &v)           { nom = v; }
    void setMail(const QString &v)          { mail = v; }
    void setTel(const QString &v)           { tel = v; }
    void setNaissance(const QString &v)     { naissance = v; }
    void setMensuration(const QString &v)   { mensuration = v; }
    void setCategorie(const QString &v)     { categorie = v; }
    void setScore(int v)                    { score = v; }

    bool valider(QString &erreur) const;

    bool ajouter();
    static QList<Client> afficher(const QString &recherche = QString(),
                                  const QString &categorie = QString(),
                                  int tri = 0);
    bool modifier();
    static bool supprimer(int id);

    static bool charger(int id, Client &resultat);

    static Stats statistiques();
    static QList<QPair<int, QString>> listeClients();

    static QList<Mesure> mesures(int clientId);
    static bool ajouterMesure(int clientId, const Mesure &m);
    static bool modifierMesure(const Mesure &m);
    static bool supprimerMesure(int mesureId);
    static QStringList nomsMesures();

    static bool ajouterCommande(int clientId, double montant, bool *devientVip = nullptr);
    static bool recalculerScore(int clientId);
    static QList<LigneFidelite> classementFidelite();

    static QList<QPair<QString, int>> repartitionCategories();
    static QList<QPair<QString, int>> topScores(int n);

    static QString tailleRecommandee(int clientId, QString *detail = nullptr);
    static bool evolutionClient(int clientId, Evolution &resultat);
    static int nombreRetouches();

    static QString derniereErreur()
    {
        return erreurSql;
    }

private:
    static bool executer(QSqlQuery &q);
    static QString traduire(const QString &texte);
    static int indice(double valeur, const QList<double> &seuils);
    static int clientDeMesure(int mesureId);
    static bool actualiserResume(int clientId);
    static void analyser(Evolution &e);

    static QString erreurSql;
    int id = -1;
    QString nom, mail, tel, naissance, mensuration;
    QString categorie = QStringLiteral("Standard");
    int score = 0;
};

