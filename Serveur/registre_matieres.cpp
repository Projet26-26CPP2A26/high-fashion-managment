#include "base.h"
#include "conversions.h"
#include "materialrepository.h"
#include "refus.h"
#include "registre.h"
#include <cmath>

namespace {
const QSet<QString> kSujet{QStringLiteral("matieres")};

double arrondi(double v)
{
    return std::round(v * 100.0) / 100.0;
}

Refus disparue()
{
    return {Erreur::Introuvable, QStringLiteral("Cette matière n’existe plus.")};
}

void verifier(const Material &m)
{
    const QString probleme = MaterialRepository::validate(m);
    if (!probleme.isEmpty()) {
        throw Refus(Erreur::Invalide, probleme);
    }
    if (Base::executer(QStringLiteral("SELECT 1 FROM materials WHERE UPPER(lot) = UPPER(?) AND id <> ?"),
            {m.lot().trimmed(), m.id()})
            .next()) {
        throw Refus(Erreur::Conflit, QStringLiteral("Cet identifiant de lot existe déjà. Choisissez un lot unique."));
    }
}
}

void Registre::matieres(Operations &ops)
{
    ops.ajouter("matieres.liste", Acces::Admin, false, [](const Appelant &, const QJsonObject &) {
        QVector<Material> liste;
        QSqlQuery q = Base::executer(QStringLiteral("SELECT id, name, type, color, quantity, minimum, unit, price, "
                                                    "supplier, lot, version FROM materials ORDER BY UPPER(name), id"));
        while (q.next()) {
            Material m;
            m.setId(q.value(0).toInt());
            m.setName(q.value(1).toString());
            m.setType(q.value(2).toString());
            m.setColor(q.value(3).toString());
            m.setQuantity(q.value(4).toDouble());
            m.setMinimum(q.value(5).toDouble());
            m.setUnit(q.value(6).toString());
            m.setPrice(q.value(7).toDouble());
            m.setSupplier(q.value(8).toString());
            m.setLot(q.value(9).toString());
            m.setVersion(q.value(10).toInt());
            liste.append(m);
        }
        return Resultat::reussi(listeJson(liste));
    });
    ops.ajouter("matieres.ajouter", Acces::Admin, true, [](const Appelant &, const QJsonObject &o) {
        Material m = matiereDe(o);
        m.setId(0);
        verifier(m);
        const int id = Base::suivant(QStringLiteral("materials"));
        Base::executer(QStringLiteral("INSERT INTO materials(id, name, type, color, quantity, minimum, unit, price, "
                                      "supplier, lot) VALUES(?, ?, ?, ?, ?, ?, ?, ?, ?, ?)"),
            {id, m.name().trimmed(), m.type(), m.color().trimmed(), arrondi(m.quantity()), arrondi(m.minimum()),
                m.unit(), arrondi(m.price()), m.supplier().trimmed(), m.lot().trimmed()});
        return Resultat::reussi(QJsonObject{{"id", id}}, kSujet);
    });
    ops.ajouter("matieres.modifier", Acces::Admin, true, [](const Appelant &, const QJsonObject &o) {
        const Material m = matiereDe(o);
        QSqlQuery q = Base::executer(QStringLiteral("SELECT unit FROM materials WHERE id = ?"), {m.id()});
        if (!q.next()) {
            throw disparue();
        }
        const QString unite = q.value(0).toString();
        verifier(m);
        if (unite != m.unit()) {
            throw Refus(Erreur::Invalide,
                QStringLiteral("L’unité d’un lot enregistré ne peut pas être changée. Créez un nouveau lot."));
        }
        if (Base::executer(QStringLiteral("UPDATE materials SET name = ?, type = ?, color = ?, quantity = ?, minimum = ?, "
                                          "price = ?, supplier = ?, lot = ?, version = version + 1 "
                                          "WHERE id = ? AND version = ?"),
                {m.name().trimmed(), m.type(), m.color().trimmed(), arrondi(m.quantity()), arrondi(m.minimum()),
                    arrondi(m.price()), m.supplier().trimmed(), m.lot().trimmed(), m.id(), m.version()})
                .numRowsAffected()
            != 1) {
            throw Refus::conflit();
        }
        return Resultat::reussi({}, kSujet);
    });
    ops.ajouter("matieres.supprimer", Acces::Admin, true, [](const Appelant &, const QJsonObject &o) {
        if (Base::executer(QStringLiteral("DELETE FROM materials WHERE id = ?"), {o.value("id").toInt()}).numRowsAffected() != 1) {
            throw disparue();
        }
        return Resultat::reussi({}, kSujet + QSet<QString>{QStringLiteral("commandes")});
    });
    ops.ajouter("matieres.mouvement", Acces::Admin, true, [](const Appelant &, const QJsonObject &o) {
        const int id = o.value("id").toInt();
        const double delta = arrondi(o.value("delta").toDouble());
        if (!std::isfinite(delta) || std::abs(delta) < 0.005 || std::abs(delta) > 9999999.99) {
            throw Refus(Erreur::Invalide, QStringLiteral("Indiquez une quantité positive."));
        }
        QSqlQuery q = Base::executer(QStringLiteral("SELECT unit, quantity FROM materials WHERE id = ?"), {id});
        if (!q.next()) {
            throw Refus(Erreur::Introuvable, QStringLiteral("Ce lot n’existe plus."));
        }
        const QString unite = q.value(0).toString();
        if ((unite == QStringLiteral("pièce") || unite == QStringLiteral("bobine")) && delta != std::round(delta)) {
            throw Refus(Erreur::Invalide,
                QStringLiteral("Les pièces et les bobines doivent avoir des quantités et des seuils entiers."));
        }
        if (q.value(1).toDouble() + delta > 9999999.99) {
            throw Refus(Erreur::Invalide, QStringLiteral("Quantité, seuil et prix doivent être compris entre 0 et 9 999 999,99."));
        }
        if (Base::executer(QStringLiteral("UPDATE materials SET quantity = quantity + ?, version = version + 1 "
                                          "WHERE id = ? AND quantity + ? >= 0"),
                {delta, id, delta})
                .numRowsAffected()
            != 1) {
            throw Refus(Erreur::Conflit, QStringLiteral("Stock insuffisant pour cette sortie."));
        }
        return Resultat::reussi({}, kSujet);
    });
}
