#include "notifications.h"
#include "base.h"

void Notifications::creer(
    Resultat &resultat, int compte, const QString &titre, const QString &texte, const QString &sujet)
{
    const int id = Base::suivant(QStringLiteral("notifications"));
    const QDateTime maintenant = QDateTime::currentDateTime();
    Base::executer(QStringLiteral("INSERT INTO notifications(id, compte_id, titre, texte, sujet, creee_le) "
                                  "VALUES(?, ?, ?, ?, ?, ?)"),
        {id, compte, titre.left(200), texte.left(1000), sujet, maintenant});
    resultat.avis.append({compte,
        QJsonObject{{"id", id}, {"titre", titre.left(200)}, {"texte", texte.left(1000)}, {"sujet", sujet},
            {"le", maintenant.toString(Qt::ISODate)}, {"lue", false}}});
}

void Notifications::administrateurs(
    Resultat &resultat, const QString &titre, const QString &texte, const QString &sujet)
{
    QList<int> comptes;
    QSqlQuery q = Base::executer(QStringLiteral("SELECT id FROM comptes WHERE role = 'ADMIN' AND actif = 1"));
    while (q.next()) {
        comptes.append(q.value(0).toInt());
    }
    for (const int compte : comptes) {
        creer(resultat, compte, titre, texte, sujet);
    }
}

void Notifications::employe(
    Resultat &resultat, int employe, const QString &titre, const QString &texte, const QString &sujet)
{
    QSqlQuery q = Base::executer(QStringLiteral("SELECT id FROM comptes WHERE employee_id = ? AND actif = 1"), {employe});
    if (q.next()) {
        creer(resultat, q.value(0).toInt(), titre, texte, sujet);
    }
}
