#include "base.h"
#include "conversions.h"
#include "refus.h"
#include "registre.h"
#include "scores.h"

namespace {
const QSet<QString> kSujet{QStringLiteral("clients")};

Refus disparu()
{
    return {Erreur::Introuvable, QStringLiteral("Ce client n'existe plus.")};
}

void verifier(const Client &c)
{
    QString erreur;
    if (!c.valider(erreur)) {
        throw Refus(Erreur::Invalide, erreur);
    }
    if (Base::executer(QStringLiteral("SELECT 1 FROM clients WHERE UPPER(mail) = UPPER(?) AND id <> ?"),
            {c.getMail(), c.getID()})
            .next()) {
        throw Refus(Erreur::Conflit, QStringLiteral("Cette adresse mail est déjà utilisée par un autre client."));
    }
}

void actualiserResume(int client)
{
    QSqlQuery q = Base::executer(QStringLiteral("SELECT poitrine, taille, hanches FROM mesures WHERE client_id = ? "
                                                "ORDER BY date_mesure DESC, id DESC"),
        {client});
    const QString resume = q.next() ? QStringLiteral("P%1 / T%2 / H%3")
                                          .arg(q.value(0).toDouble(), 0, 'f', 0)
                                          .arg(q.value(1).toDouble(), 0, 'f', 0)
                                          .arg(q.value(2).toDouble(), 0, 'f', 0)
                                    : QStringLiteral("Aucune mesure");
    if (Base::executer(QStringLiteral("UPDATE clients SET mensuration = ?, version = version + 1 WHERE id = ?"),
            {resume, client})
            .numRowsAffected()
        != 1) {
        throw disparu();
    }
}

int clientDeMesure(int mesure)
{
    QSqlQuery q = Base::executer(QStringLiteral("SELECT client_id FROM mesures WHERE id = ?"), {mesure});
    if (!q.next()) {
        throw Refus(Erreur::Introuvable, QStringLiteral("Prise de mesures introuvable."));
    }
    return q.value(0).toInt();
}

QVariantList valeurs(const QJsonObject &o)
{
    QVariantList liste;
    for (const char *nom : {"poitrine", "taille", "hanches", "epaules", "manche", "hauteur"}) {
        const double valeur = o.value(QLatin1String(nom)).toDouble();
        if (valeur < 0 || valeur > 300) {
            throw Refus(Erreur::Invalide, QStringLiteral("Une mesure est hors limites (0 à 300 cm)."));
        }
        liste << valeur;
    }
    return liste;
}
}

bool Scores::recalculer(int client)
{
    QSqlQuery q = Base::executer(
        QStringLiteral("SELECT NVL(SUM(montant), 0), NVL(SUM(CASE WHEN date_commande >= ? THEN 1 ELSE 0 END), 0) "
                       "FROM commandes WHERE client_id = ?"),
        {QDate::currentDate().addYears(-1), client});
    q.next();
    const int score = int(q.value(0).toDouble() / 100.0) + 10 * q.value(1).toInt();
    Base::executer(QStringLiteral("UPDATE clients SET score = ? WHERE id = ?"), {score, client});
    return score >= Client::SEUIL_VIP
        && Base::executer(QStringLiteral("UPDATE clients SET categorie = 'VIP', version = version + 1 "
                                         "WHERE id = ? AND categorie <> 'VIP'"),
               {client})
               .numRowsAffected()
        > 0;
}

void Registre::clients(Operations &ops)
{
    ops.ajouter("clients.liste", Acces::Admin, false, [](const Appelant &, const QJsonObject &) {
        QVector<Client> liste;
        QSqlQuery q = Base::executer(QStringLiteral("SELECT id, nom, mail, tel, naissance, mensuration, categorie, "
                                                    "score, version FROM clients ORDER BY UPPER(nom), id"));
        while (q.next()) {
            Client c(q.value(0).toInt(), q.value(1).toString(), q.value(2).toString(), q.value(3).toString(),
                q.value(4).toString(), q.value(5).toString(), q.value(6).toString());
            c.setScore(q.value(7).toInt());
            c.setVersion(q.value(8).toInt());
            liste.append(c);
        }
        return Resultat::reussi(listeJson(liste));
    });
    ops.ajouter("clients.ajouter", Acces::Admin, true, [](const Appelant &, const QJsonObject &o) {
        Client c = clientDe(o);
        c.setID(0);
        verifier(c);
        const int id = Base::suivant(QStringLiteral("clients"));
        Base::executer(QStringLiteral("INSERT INTO clients(id, nom, mail, tel, naissance, mensuration, categorie) "
                                      "VALUES(?, ?, ?, ?, ?, ?, ?)"),
            {id, c.getNom(), c.getMail(), c.getTel(), c.getNaissance(), c.getMensuration(), c.getCategorie()});
        return Resultat::reussi(QJsonObject{{"id", id}}, kSujet);
    });
    // Client créé pendant la saisie d'une commande : seul le nom est obligatoire.
    ops.ajouter("clients.creerRapide", Acces::Admin, true, [](const Appelant &, const QJsonObject &o) {
        const QString nom = o.value("nom").toString().trimmed(), mail = o.value("mail").toString().trimmed();
        if (nom.isEmpty() || nom.size() > 100 || mail.size() > 180) {
            throw Refus(Erreur::Invalide, QStringLiteral("Le nom est obligatoire (100 caractères au plus)."));
        }
        if (!mail.isEmpty()
            && Base::executer(QStringLiteral("SELECT 1 FROM clients WHERE UPPER(mail) = UPPER(?)"), {mail}).next()) {
            throw Refus(Erreur::Conflit, QStringLiteral("Cette adresse mail est déjà utilisée par un autre client."));
        }
        const int id = Base::suivant(QStringLiteral("clients"));
        Base::executer(QStringLiteral("INSERT INTO clients(id, nom, mail) VALUES(?, ?, ?)"), {id, nom, mail});
        return Resultat::reussi(QJsonObject{{"id", id}}, kSujet);
    });
    ops.ajouter("clients.modifier", Acces::Admin, true, [](const Appelant &, const QJsonObject &o) {
        const Client c = clientDe(o);
        if (!Base::executer(QStringLiteral("SELECT 1 FROM clients WHERE id = ?"), {c.getID()}).next()) {
            throw disparu();
        }
        verifier(c);
        if (Base::executer(QStringLiteral("UPDATE clients SET nom = ?, mail = ?, tel = ?, naissance = ?, "
                                          "mensuration = ?, categorie = ?, version = version + 1 "
                                          "WHERE id = ? AND version = ?"),
                {c.getNom(), c.getMail(), c.getTel(), c.getNaissance(), c.getMensuration(), c.getCategorie(),
                    c.getID(), c.getVersion()})
                .numRowsAffected()
            != 1) {
            throw Refus::conflit();
        }
        return Resultat::reussi({}, kSujet);
    });
    ops.ajouter("clients.supprimer", Acces::Admin, true, [](const Appelant &, const QJsonObject &o) {
        if (Base::executer(QStringLiteral("DELETE FROM clients WHERE id = ?"), {o.value("id").toInt()}).numRowsAffected() != 1) {
            throw disparu();
        }
        return Resultat::reussi({}, {QStringLiteral("clients"), QStringLiteral("commandes"), QStringLiteral("production")});
    });

    ops.ajouter("mesures.liste", Acces::Admin, false, [](const Appelant &, const QJsonObject &) {
        QJsonArray liste;
        QSqlQuery q = Base::executer(QStringLiteral("SELECT id, client_id, date_mesure, poitrine, taille, hanches, "
                                                    "epaules, manche, hauteur FROM mesures "
                                                    "ORDER BY client_id, date_mesure DESC, id DESC"));
        while (q.next()) {
            liste.append(QJsonObject{{"id", q.value(0).toInt()}, {"client", q.value(1).toInt()},
                {"date", q.value(2).toString()}, {"poitrine", q.value(3).toDouble()}, {"taille", q.value(4).toDouble()},
                {"hanches", q.value(5).toDouble()}, {"epaules", q.value(6).toDouble()}, {"manche", q.value(7).toDouble()},
                {"hauteur", q.value(8).toDouble()}});
        }
        return Resultat::reussi(liste);
    });
    ops.ajouter("mesures.ajouter", Acces::Admin, true, [](const Appelant &, const QJsonObject &o) {
        const int client = o.value("client").toInt();
        if (!Base::executer(QStringLiteral("SELECT 1 FROM clients WHERE id = ?"), {client}).next()) {
            throw disparu();
        }
        Base::executer(QStringLiteral("INSERT INTO mesures(id, client_id, date_mesure, poitrine, taille, hanches, "
                                      "epaules, manche, hauteur) VALUES(?, ?, ?, ?, ?, ?, ?, ?, ?)"),
            QVariantList{Base::suivant(QStringLiteral("mesures")), client, QDate::currentDate().toString(Qt::ISODate)}
                + valeurs(o));
        actualiserResume(client);
        return Resultat::reussi({}, kSujet);
    });
    ops.ajouter("mesures.modifier", Acces::Admin, true, [](const Appelant &, const QJsonObject &o) {
        const QDate date = QDate::fromString(o.value("date").toString().left(10), Qt::ISODate);
        if (!date.isValid() || date > QDate::currentDate()) {
            throw Refus(Erreur::Invalide, QStringLiteral("La date doit être valide et ne pas être dans le futur."));
        }
        const int id = o.value("id").toInt(), client = clientDeMesure(id);
        Base::executer(QStringLiteral("UPDATE mesures SET date_mesure = ?, poitrine = ?, taille = ?, hanches = ?, "
                                      "epaules = ?, manche = ?, hauteur = ? WHERE id = ?"),
            QVariantList{date.toString(Qt::ISODate)} + valeurs(o) + QVariantList{id});
        actualiserResume(client);
        return Resultat::reussi({}, kSujet);
    });
    ops.ajouter("mesures.supprimer", Acces::Admin, true, [](const Appelant &, const QJsonObject &o) {
        const int id = o.value("id").toInt(), client = clientDeMesure(id);
        Base::executer(QStringLiteral("DELETE FROM mesures WHERE id = ?"), {id});
        actualiserResume(client);
        return Resultat::reussi({}, kSujet);
    });
}
