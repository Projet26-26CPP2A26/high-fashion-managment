#include "base.h"
#include "comptes.h"
#include <QJsonArray>
#include <QJsonDocument>

void Comptes::enregistrer(Operations &ops)
{
    const auto texte = [](const QJsonObject &args, const char *nom) {
        return args.value(QLatin1String(nom)).toString();
    };
    ops.ajouterLente("connexion.motdepasse", Acces::Public, false, [=, this](const Appelant &, const QJsonObject &a) {
        return connecter(texte(a, "identifiant"), texte(a, "motdepasse"), texte(a, "poste"));
    });
    ops.ajouter("connexion.badge", Acces::Public, false, [=, this](const Appelant &, const QJsonObject &a) {
        return connecterBadge(texte(a, "uid"), texte(a, "poste"));
    });
    ops.ajouter("connexion.fin", Acces::Connecte, false, [this](const Appelant &appelant, const QJsonObject &) {
        return fermer(appelant);
    });
    ops.ajouterLente("connexion.changer", Acces::Connecte, true, [=, this](const Appelant &appelant, const QJsonObject &a) {
        return changer(appelant, texte(a, "ancien"), texte(a, "nouveau"));
    });
    ops.ajouterLente("comptes.creer", Acces::Admin, true, [=, this](const Appelant &, const QJsonObject &a) {
        return creer(a.value("employe").toInt(), texte(a, "identifiant"), texte(a, "role"));
    });
    ops.ajouterLente("comptes.reinitialiser", Acces::Admin, true, [this](const Appelant &appelant, const QJsonObject &a) {
        return reinitialiser(appelant, a.value("compte").toInt());
    });
    ops.ajouter("comptes.activer", Acces::Admin, true, [this](const Appelant &appelant, const QJsonObject &a) {
        return activer(appelant, a.value("compte").toInt(), a.value("actif").toBool());
    });
    ops.ajouter("comptes.liste", Acces::Admin, false, [this](const Appelant &appelant, const QJsonObject &) {
        return liste(appelant);
    });
    ops.ajouter("postes.approuver", Acces::Admin, true, [=, this](const Appelant &, const QJsonObject &a) {
        return approuverPoste(texte(a, "nom"), texte(a, "cle"));
    });
    ops.ajouter("postes.liste", Acces::Admin, false, [this](const Appelant &, const QJsonObject &) {
        return postes();
    });
    ops.ajouter("postes.retirer", Acces::Admin, true, [this](const Appelant &, const QJsonObject &a) {
        return retirerPoste(a.value("poste").toInt());
    });

    ops.dejaFaite = [](const Appelant &appelant, const QString &requete, Resultat *resultat) {
        QSqlQuery q = Base::executer(QStringLiteral("SELECT reponse FROM requetes_traitees "
                                                    "WHERE compte_id = ? AND requete = ?"),
            {appelant.compte, requete});
        if (!q.next()) {
            return false;
        }
        const QJsonArray reponse = QJsonDocument::fromJson(q.value(0).toString().toUtf8()).array();
        *resultat = Resultat::reussi(reponse.isEmpty() ? QJsonValue() : reponse.first());
        return true;
    };
    ops.retenir = [this](const Appelant &appelant, const QString &requete, const Resultat &resultat) {
        QString reponse;
        if (!resultat.secret) {
            reponse = QString::fromUtf8(QJsonDocument(QJsonArray{resultat.donnees}).toJson(QJsonDocument::Compact));
        }
        Base::executer(QStringLiteral("INSERT INTO requetes_traitees(compte_id, requete, faite_le, reponse) "
                                      "VALUES(?, ?, ?, ?)"),
            {appelant.compte, requete, heure(), reponse.size() <= 2000 ? reponse : QString()});
        return true;
    };
}
