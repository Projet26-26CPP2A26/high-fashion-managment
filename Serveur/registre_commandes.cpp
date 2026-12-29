#include "base.h"
#include "refus.h"
#include "registre.h"
#include "scores.h"
#include <QJsonArray>
#include <algorithm>
#include <cmath>

namespace {
const QSet<QString> kSujets{QStringLiteral("commandes"), QStringLiteral("clients")};

double arrondi(double v)
{
    return std::round(v * 100.0) / 100.0;
}

class Commande {
public:
    int id = 0, client = 0, version = 0;
    QString modele, statut;
    double montant = 0, acompte = 0;
    QDate date, livraison;

    explicit Commande(const QJsonObject &o)
        : id(o.value("id").toInt())
        , client(o.value("client").toInt())
        , version(o.value("version").toInt())
        , modele(o.value("modele").toString().trimmed())
        , statut(o.value("statut").toString())
        , montant(arrondi(o.value("montant").toDouble()))
        , acompte(arrondi(o.value("acompte").toDouble()))
        , date(QDate::fromString(o.value("date").toString(), Qt::ISODate))
        , livraison(QDate::fromString(o.value("livraison").toString(), Qt::ISODate))
    {
        static const QStringList statuts{QStringLiteral("En attente"), QStringLiteral("En cours"),
            QStringLiteral("Terminée"), QStringLiteral("Livrée")};
        QString probleme;
        if (modele.isEmpty() || modele.size() > 120) {
            probleme = QStringLiteral("Le modèle est obligatoire (120 caractères au plus).");
        } else if (!std::isfinite(montant) || montant < 0 || montant > 9999999999.0 || acompte < 0 || acompte > montant) {
            probleme = QStringLiteral("L'acompte doit être compris entre 0 et le montant de la commande.");
        } else if (!date.isValid() || !livraison.isValid()) {
            probleme = QStringLiteral("Les dates de la commande sont obligatoires.");
        } else if (!statuts.contains(statut)) {
            probleme = QStringLiteral("Statut de commande invalide.");
        }
        if (!probleme.isEmpty()) {
            throw Refus(Erreur::Invalide, probleme);
        }
        if (!Base::executer(QStringLiteral("SELECT 1 FROM clients WHERE id = ?"), {client}).next()) {
            throw Refus(Erreur::Introuvable, QStringLiteral("Ce client n'existe plus."));
        }
    }

    bool inserer()
    {
        id = Base::suivant(QStringLiteral("commandes"));
        Base::executer(QStringLiteral("INSERT INTO commandes(id, date_commande, client_id, modele, montant, acompte, "
                                      "date_livraison, statut) VALUES(?, ?, ?, ?, ?, ?, ?, ?)"),
            {id, date, client, modele, montant, acompte, livraison, statut});
        return Scores::recalculer(client);
    }
};

int clientDe(int commande)
{
    QSqlQuery q = Base::executer(QStringLiteral("SELECT client_id FROM commandes WHERE id = ?"), {commande});
    if (!q.next()) {
        throw Refus(Erreur::Introuvable, QStringLiteral("Cette commande n'existe plus."));
    }
    return q.value(0).toInt();
}
}

void Registre::commandes(Operations &ops)
{
    ops.ajouter("commandes.liste", Acces::Admin, false, [](const Appelant &, const QJsonObject &) {
        QJsonArray liste;
        QSqlQuery q = Base::executer(QStringLiteral("SELECT id, date_commande, client_id, modele, montant, acompte, "
                                                    "date_livraison, statut, version FROM commandes ORDER BY id"));
        while (q.next()) {
            liste.append(QJsonObject{{"id", q.value(0).toInt()}, {"date", q.value(1).toDate().toString(Qt::ISODate)},
                {"client", q.value(2).toInt()}, {"modele", q.value(3).toString()}, {"montant", q.value(4).toDouble()},
                {"acompte", q.value(5).toDouble()}, {"livraison", q.value(6).toDate().toString(Qt::ISODate)},
                {"statut", q.value(7).toString()}, {"version", q.value(8).toInt()}});
        }
        return Resultat::reussi(liste);
    });
    ops.ajouter("commandes.matieres", Acces::Admin, false, [](const Appelant &, const QJsonObject &) {
        QJsonArray liste;
        QSqlQuery q = Base::executer(
            QStringLiteral("SELECT commande_id, matiere_id, SUM(quantite) FROM commande_matieres GROUP BY commande_id, matiere_id"));
        while (q.next()) {
            liste.append(QJsonObject{{"commande", q.value(0).toInt()}, {"matiere", q.value(1).toInt()},
                {"quantite", q.value(2).toDouble()}});
        }
        return Resultat::reussi(liste);
    });
    ops.ajouter("commandes.ajouter", Acces::Admin, true, [](const Appelant &, const QJsonObject &o) {
        Commande c(o);
        const bool vip = c.inserer();
        return Resultat::reussi(QJsonObject{{"id", c.id}, {"devientVip", vip}}, kSujets);
    });
    ops.ajouter("commandes.modifier", Acces::Admin, true, [](const Appelant &, const QJsonObject &o) {
        const int ancien = clientDe(o.value("id").toInt());
        const Commande c(o);
        if (Base::executer(QStringLiteral("UPDATE commandes SET date_commande = ?, client_id = ?, modele = ?, montant = ?, "
                                          "acompte = ?, date_livraison = ?, statut = ?, version = version + 1 "
                                          "WHERE id = ? AND version = ?"),
                {c.date, c.client, c.modele, c.montant, c.acompte, c.livraison, c.statut, c.id, c.version})
                .numRowsAffected()
            != 1) {
            throw Refus::conflit();
        }
        if (ancien != c.client) {
            Scores::recalculer(ancien);
        }
        Scores::recalculer(c.client);
        return Resultat::reussi({}, kSujets);
    });
    ops.ajouter("commandes.supprimer", Acces::Admin, true, [](const Appelant &, const QJsonObject &o) {
        const int id = o.value("id").toInt(), client = clientDe(id);
        Base::executer(QStringLiteral("DELETE FROM commandes WHERE id = ?"), {id});
        Scores::recalculer(client);
        return Resultat::reussi({}, kSujets + QSet<QString>{QStringLiteral("production")});
    });
    // Commande, matières et stock dans une seule transaction : tout est enregistré, ou rien.
    ops.ajouter("commandes.creerDepuisDevis", Acces::Admin, true, [](const Appelant &, const QJsonObject &o) {
        Commande c(o.value("commande").toObject());
        const bool vip = c.inserer();
        QStringList manque;
        QJsonArray bas;
        const QJsonArray lignes = o.value("lignes").toArray();
        for (const QJsonValue &v : lignes) {
            const int matiere = v.toObject().value("matiere").toInt();
            const double quantite = arrondi(v.toObject().value("quantite").toDouble());
            if (!std::isfinite(quantite) || quantite <= 0 || quantite > 9999999.99) {
                throw Refus(Erreur::Invalide, QStringLiteral("Une quantité du devis n'est pas valide."));
            }
            const bool pris = Base::executer(QStringLiteral("UPDATE materials SET quantity = quantity - ?, "
                                                            "version = version + 1 WHERE id = ? AND quantity >= ?"),
                                  {quantite, matiere, quantite})
                                  .numRowsAffected()
                == 1;
            QSqlQuery q = Base::executer(
                QStringLiteral("SELECT name, quantity, minimum FROM materials WHERE id = ?"), {matiere});
            if (!q.next()) {
                throw Refus(Erreur::Introuvable, QStringLiteral("Une matière du devis n'existe plus."));
            }
            const QString nom = q.value(0).toString();
            const double reste = q.value(1).toDouble(), seuil = q.value(2).toDouble();
            if (!pris) {
                manque << QStringLiteral("%1 : %2 demandé, %3 en stock").arg(nom).arg(quantite).arg(reste);
                continue;
            }
            Base::executer(QStringLiteral("INSERT INTO commande_matieres(id, commande_id, matiere_id, quantite) "
                                          "VALUES(?, ?, ?, ?)"),
                {Base::suivant(QStringLiteral("commande_matieres")), c.id, matiere, quantite});
            if (reste <= seuil) {
                bas.append(QStringLiteral("%1 : reste %2 (seuil %3)").arg(nom).arg(reste).arg(seuil));
            }
        }
        if (!manque.isEmpty()) {
            throw Refus(Erreur::Conflit, QStringLiteral("Stock insuffisant.\n") + manque.join('\n'));
        }
        return Resultat::reussi(QJsonObject{{"id", c.id}, {"devientVip", vip}, {"bas", bas}},
            kSujets + QSet<QString>{QStringLiteral("matieres")});
    });

    ops.ajouter("environnement.ajouter", Acces::Admin, true, [](const Appelant &, const QJsonObject &o) {
        const double t = o.value("temperature").toDouble(), h = o.value("humidite").toDouble();
        const int l = o.value("lumiere").toInt();
        if (t < -40 || t > 80 || h < 0 || h > 100 || l < 0 || l > 99999) {
            throw Refus(Erreur::Invalide, QStringLiteral("Relevé hors limites."));
        }
        Base::executer(QStringLiteral("INSERT INTO releves_env(id, temperature, humidite, lumiere, date_releve) "
                                      "VALUES(?, ?, ?, ?, ?)"),
            {Base::suivant(QStringLiteral("releves_env")), t, h, l, QDateTime::currentDateTime()});
        return Resultat::reussi({}, {QStringLiteral("environnement")});
    });
    ops.ajouter("environnement.liste", Acces::Admin, false, [](const Appelant &, const QJsonObject &o) {
        QJsonArray liste;
        QSqlQuery q = Base::executer(
            QStringLiteral("SELECT temperature, humidite, lumiere, date_releve FROM "
                           "(SELECT * FROM releves_env ORDER BY id DESC) WHERE ROWNUM <= ? ORDER BY id"),
            {std::clamp(o.value("n").toInt(12), 1, 500)});
        while (q.next()) {
            liste.append(QJsonObject{{"temperature", q.value(0).toDouble()}, {"humidite", q.value(1).toDouble()},
                {"lumiere", q.value(2).toInt()}, {"heure", q.value(3).toDateTime().toString(QStringLiteral("HH:mm"))}});
        }
        return Resultat::reussi(liste);
    });
}
