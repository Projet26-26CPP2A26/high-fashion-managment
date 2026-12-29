#pragma once
#include "horloge.h"
#include <QColor>
#include <QDate>
#include <QSet>
#include <QString>
#include <QStringList>
#include <QVector>

class AtelierClient {
public:
    static constexpr double RemiseVip = 10.0;
    static constexpr double SeuilMontant = 5000.0;
    static constexpr int SeuilNombre = 5;

    AtelierClient() = default;
    AtelierClient(int id, const QString &nom, bool vip = false)
        : m_id(id), m_nom(nom), m_vip(vip) {}

    int id() const { return m_id; }
    QString nom() const { return m_nom; }
    bool vip() const { return m_vip; }

    void setId(int id) { m_id = id; }
    void setNom(const QString &nom) { m_nom = nom; }
    void setVip(bool vip) { m_vip = vip; }

    static QVector<AtelierClient> afficher();
    static QSet<int> clientsVipAuto();
    static double cumul(int clientId);

    static int creer(const QString &nom, const QString &mail = QString());
    static QString derniereErreur() { return s_erreur; }

private:
    int m_id = 0;
    QString m_nom;
    bool m_vip = false;
    static QString s_erreur;
};

class QuoteLine;

class AtelierOrder {
public:
    static constexpr double TauxHoraire = 35.0;
    static constexpr double CapaciteJour = 24.0;
    static QStringList statuts();

    AtelierOrder() = default;
    AtelierOrder(int id, const QDate &date, int clientId, const QString &modele,
                 double montant, double acompte, const QDate &livraison, const QString &statut)
        : m_id(id), m_date(date), m_clientId(clientId), m_modele(modele),
        m_montant(montant), m_acompte(acompte), m_livraison(livraison), m_statut(statut) {}

    int id() const { return m_id; }
    QDate date() const { return m_date; }
    int clientId() const { return m_clientId; }
    QString modele() const { return m_modele; }
    double montant() const { return m_montant; }
    double acompte() const { return m_acompte; }
    QDate livraison() const { return m_livraison; }
    QString statut() const { return m_statut; }
    int version() const { return m_version; }

    void setId(int id) { m_id = id; }
    void setDate(const QDate &d) { m_date = d; }
    void setClientId(int id) { m_clientId = id; }
    void setModele(const QString &m) { m_modele = m; }
    void setMontant(double m) { m_montant = m; }
    void setAcompte(double a) { m_acompte = a; }
    void setLivraison(const QDate &d) { m_livraison = d; }
    void setStatut(const QString &s) { m_statut = s; }
    void setVersion(int v) { m_version = v; }

    bool ajouter();
    bool creerDepuisDevis(const QVector<QuoteLine> &lignes, QStringList *bas);
    bool modifier() const;
    static bool supprimer(int id);
    static QVector<AtelierOrder> afficher();
    static QString derniereErreur() { return s_erreur; }

    bool enRetard() const;
    static int compterRetards();
    static int livrerPlusUrgente();

    int joursRestants() const;
    double heuresEstimees() const;
    static QSet<int> surcharges(const QVector<AtelierOrder> &cmds);

    static QDate dateLivraisonSuggeree(double heuresDevis);

private:
    int m_id = 0;
    QDate m_date = Horloge::aujourdhui();
    int m_clientId = 0;
    QString m_modele;
    double m_montant = 0;
    double m_acompte = 0;
    QDate m_livraison = Horloge::aujourdhui().addDays(14);
    QString m_statut = QStringLiteral("En attente");
    int m_version = 0;

    static QString s_erreur;
};

class AtelierMaterial {
public:
    AtelierMaterial() = default;

    static QVector<AtelierMaterial> afficher();

    int id() const { return m_id; }
    QString nom() const { return m_nom; }
    QString type() const { return m_type; }
    QString couleur() const { return m_couleur; }
    double quantite() const { return m_quantite; }
    double seuil() const { return m_seuil; }
    double prix() const { return m_prix; }
    QString fournisseur() const { return m_fournisseur; }
    QString lot() const { return m_lot; }

    void setId(int id) { m_id = id; }
    void setNom(const QString &n) { m_nom = n; }
    void setType(const QString &t) { m_type = t; }
    void setCouleur(const QString &c) { m_couleur = c; }
    void setQuantite(double q) { m_quantite = q; }
    void setSeuil(double s) { m_seuil = s; }
    void setPrix(double p) { m_prix = p; }
    void setFournisseur(const QString &f) { m_fournisseur = f; }
    void setLot(const QString &l) { m_lot = l; }

private:
    int m_id = 0;
    QString m_nom;
    QString m_type;
    QString m_couleur;
    double m_quantite = 0;
    double m_seuil = 0;
    double m_prix = 0;
    QString m_fournisseur;
    QString m_lot;
};

class QuoteLine {
public:
    QuoteLine() = default;
    QuoteLine(int matiereId, const QString &nom, double qte, double prix)
        : m_matiereId(matiereId), m_nom(nom), m_qte(qte), m_prix(prix) {}

    int matiereId() const { return m_matiereId; }
    QString nom() const { return m_nom; }
    double qte() const { return m_qte; }
    double prix() const { return m_prix; }

    void setMatiereId(int id) { m_matiereId = id; }
    void setNom(const QString &n) { m_nom = n; }
    void setQte(double q) { m_qte = q; }
    void setPrix(double p) { m_prix = p; }

private:
    int m_matiereId = 0;
    QString m_nom;
    double m_qte = 0;
    double m_prix = 0;
};

class Suivi {
public:
    Suivi(const QString &texte, const QColor &couleur, int niveau)
        : m_texte(texte), m_couleur(couleur), m_niveau(niveau) {}
    static Suivi pour(const AtelierOrder &c, bool surcharge = false);
    static Suivi base(const AtelierOrder &c);
    QString texte() const { return m_texte; }
    QColor couleur() const { return m_couleur; }
    int niveau() const { return m_niveau; }
private:
    QString m_texte;
    QColor m_couleur;
    int m_niveau;
};
