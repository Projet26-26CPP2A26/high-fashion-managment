#include "activite.h"
#include "base.h"
#include "employee.h"
#include "refus.h"
#include <QJsonArray>
#include <algorithm>

namespace {
QString qui(int employe, const QString &autre)
{
    if (!employe) {
        return autre;
    }
    Employee e;
    e.setId(employe);
    return e.reference();
}
QVariant numero(int employe)
{
    return employe ? QVariant(employe) : QVariant(QMetaType::fromType<int>());
}
}

void Activite::enregistrer(Operations &ops)
{
    enregistrerSeances(ops);
    enregistrerTaches(ops);
    enregistrerBadges(ops);
    enregistrerJournal(ops);
}

void Activite::enregistrerJournal(Operations &ops)
{
    ops.ajouter("journal.noter", Acces::Employe, true, [this](const Appelant &a, const QJsonObject &o) {
        const QString texte = o.value("texte").toString().trimmed().left(500);
        if (texte.isEmpty()) {
            throw Refus(Erreur::Invalide, QStringLiteral("Le texte est vide."));
        }
        noter(a.employe, {}, texte, heure());
        return Resultat::reussi({}, {QStringLiteral("journal")});
    });
    ops.ajouter("journal.ajouter", Acces::Admin, true, [this](const Appelant &, const QJsonObject &o) {
        const QString texte = o.value("texte").toString().trimmed().left(500);
        if (texte.isEmpty()) {
            throw Refus(Erreur::Invalide, QStringLiteral("Le texte est vide."));
        }
        noter(o.value("employe").toInt(), QStringLiteral("ADMIN"), texte, heure());
        return Resultat::reussi({}, {QStringLiteral("journal")});
    });
    ops.ajouter("journal.liste", Acces::Admin, false, [this](const Appelant &, const QJsonObject &o) {
        return journal(o);
    });
    ops.ajouter("journal.compter", Acces::Admin, false, [](const Appelant &, const QJsonObject &o) {
        const QDate jour = QDate::fromString(o.value("jour").toString(), Qt::ISODate);
        const int employe = o.value("employe").toInt();
        QString sql = QStringLiteral("SELECT COUNT(*) FROM journal WHERE texte = ? AND ");
        QVariantList valeurs{o.value("texte").toString()};
        sql += employe ? QStringLiteral("employee_id = ?") : QStringLiteral("qui = ?");
        valeurs << (employe ? QVariant(employe) : QVariant(QStringLiteral("ADMIN")));
        if (jour.isValid()) {
            sql += QStringLiteral(" AND le >= ? AND le < ?");
            valeurs << QDateTime(jour, QTime(0, 0)) << QDateTime(jour.addDays(1), QTime(0, 0));
        }
        QSqlQuery q = Base::executer(sql, valeurs);
        return Resultat::reussi(q.next() ? q.value(0).toInt() : 0);
    });
    ops.ajouter("journal.passages", Acces::Admin, false, [this](const Appelant &, const QJsonObject &o) {
        return passages(o);
    });
}

void Activite::noter(int employe, const QString &auteur, const QString &texte, const QDateTime &le)
{
    Base::executer(QStringLiteral("INSERT INTO journal(id, le, employee_id, qui, texte) VALUES(?, ?, ?, ?, ?)"),
        {Base::suivant(QStringLiteral("journal")), le, numero(employe), auteur, texte.left(1000)});
}

void Activite::passage(int employe, const QString &libelle, const QString &via, const QString &genre,
    const QString &detail, const QDateTime &le)
{
    Base::executer(QStringLiteral("INSERT INTO passages(id, le, employee_id, libelle, via, genre, detail) "
                                  "VALUES(?, ?, ?, ?, ?, ?, ?)"),
        {Base::suivant(QStringLiteral("passages")), le.isValid() ? le : heure(), numero(employe), libelle.left(200), via, genre,
            detail.left(400)});
}

Resultat Activite::refuser(const QString &libelle, const QString &via, const QString &detail)
{
    passage(0, libelle, via, QStringLiteral("REFUSE"), detail);
    return Resultat::reussi({}, {QStringLiteral("journal")});
}

Resultat Activite::journal(const QJsonObject &args)
{
    const QDate demande = QDate::fromString(args.value("jour").toString(), Qt::ISODate);
    const QDate jour = demande.isValid() ? demande : heure().date();
    QVariantList valeurs{QDateTime(jour, QTime(0, 0)), QDateTime(jour.addDays(1), QTime(0, 0))};
    QString filtre;
    if (const int employe = args.value("employe").toInt()) {
        filtre = QStringLiteral("AND employee_id = ? ");
        valeurs << employe;
    }
    QJsonArray liste;
    QSqlQuery q = Base::executer(QStringLiteral("SELECT le, employee_id, qui, texte FROM journal "
                                                "WHERE le >= ? AND le < ? ")
            + filtre + QStringLiteral("ORDER BY le DESC, id DESC"),
        valeurs);
    while (liste.size() < 100 && q.next()) {
        liste.append(QJsonObject{{"le", q.value(0).toDateTime().toString(Qt::ISODate)},
            {"qui", qui(q.value(1).toInt(), q.value(2).toString())}, {"texte", q.value(3).toString()}});
    }
    return Resultat::reussi(liste);
}

Resultat Activite::passages(const QJsonObject &args)
{
    const QString via = args.value("via").toString(), filtre = args.value("filtre").toString();
    QString sql = QStringLiteral("SELECT id, le, employee_id, qui, libelle, via, genre, detail FROM passages WHERE 1 = 1 ");
    QVariantList valeurs;
    if (!via.isEmpty()) {
        sql += QStringLiteral("AND via = ? ");
        valeurs << via;
    }
    if (filtre == QLatin1String("refus")) {
        sql += QStringLiteral("AND genre = 'REFUSE' ");
    } else if (filtre == QLatin1String("passages")) {
        sql += QStringLiteral("AND genre <> 'REFUSE' ");
    }
    const int limite = std::clamp(args.value("limite").toInt(60), 1, 3000);
    QJsonArray liste;
    QSqlQuery q = Base::executer(sql + QStringLiteral("ORDER BY le DESC, id DESC"), valeurs);
    while (liste.size() < limite && q.next()) {
        liste.append(QJsonObject{{"id", q.value(0).toInt()}, {"le", q.value(1).toDateTime().toString(Qt::ISODate)},
            {"qui", qui(q.value(2).toInt(), q.value(3).toString())}, {"libelle", q.value(4).toString()},
            {"via", q.value(5).toString()}, {"genre", q.value(6).toString()}, {"detail", q.value(7).toString()}});
    }
    return Resultat::reussi(liste);
}
