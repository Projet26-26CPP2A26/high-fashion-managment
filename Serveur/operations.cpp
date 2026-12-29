#include "operations.h"
#include "refus.h"
#include <QLoggingCategory>
#include <QThreadPool>
#include <QtConcurrent>
#include <exception>

Q_LOGGING_CATEGORY(journalOperations, "aurea.operations")

Resultat Resultat::reussi(const QJsonValue &donnees, const QSet<QString> &sujets, const QSet<int> &employes)
{
    Resultat r;
    r.donnees = donnees;
    r.sujets = sujets;
    r.employes = employes;
    return r;
}

Resultat Resultat::refus(Erreur erreur, const QString &message)
{
    Resultat r;
    r.erreur = erreur;
    r.message = message;
    return r;
}

void Operations::ajouter(const QString &nom, Acces acces, bool ecriture, Fonction fonction)
{
    Q_ASSERT_X(!m_entrees.contains(nom), "Operations::ajouter", qPrintable(nom));
    Entree entree;
    entree.acces = acces;
    entree.ecriture = ecriture;
    entree.fonction = std::move(fonction);
    m_entrees.insert(nom, entree);
}

void Operations::ajouterLente(const QString &nom, Acces acces, bool ecriture, Preparation preparation)
{
    ajouter(nom, acces, ecriture, {});
    m_entrees[nom].preparation = std::move(preparation);
}

QStringList Operations::noms() const
{
    QStringList liste = m_entrees.keys();
    liste.sort();
    return liste;
}

Acces Operations::acces(const QString &nom) const
{
    return m_entrees.value(nom).acces;
}

Resultat Operations::controler(const Entree &entree, const QString &nom, const Appelant &appelant)
{
    if (entree.acces == Acces::Public) {
        return {};
    }
    if (!appelant.compte) {
        return Resultat::refus(Erreur::NonConnecte, QStringLiteral("Votre session a expiré. Reconnectez-vous."));
    }
    if (appelant.motDePasseTemporaire && nom != QLatin1String("connexion.changer")
        && nom != QLatin1String("connexion.fin")) {
        return Resultat::refus(Erreur::Interdit, QStringLiteral("Changez d'abord votre mot de passe temporaire."));
    }
    const bool permis = entree.acces == Acces::Connecte || (entree.acces == Acces::Admin && appelant.admin)
        || (entree.acces == Acces::Employe && appelant.employe > 0);
    return permis ? Resultat()
                  : Resultat::refus(Erreur::Interdit, QStringLiteral("Votre compte ne permet pas cette opération."));
}

Resultat Operations::proteger(const QString &nom, const Suite &suite)
{
    try {
        return suite();
    } catch (const Refus &refus) {
        return Resultat::refus(refus.erreur, refus.message);
    } catch (const std::exception &e) {
        qCCritical(journalOperations).noquote() << nom << QString::fromUtf8(e.what());
        return Resultat::refus(Erreur::Base, QStringLiteral("La base de données est momentanément indisponible."));
    }
}

bool Operations::commencer(
    const QString &nom, const Appelant &appelant, const QString &requete, Resultat *resultat) const
{
    const auto entree = m_entrees.constFind(nom);
    if (entree == m_entrees.constEnd()) {
        *resultat = Resultat::refus(Erreur::Introuvable, QStringLiteral("Opération inconnue."));
        return false;
    }
    *resultat = controler(*entree, nom, appelant);
    if (!resultat->ok() || !entree->ecriture) {
        return resultat->ok();
    }
    if (requete.isEmpty()) {
        *resultat = Resultat::refus(Erreur::Invalide, QStringLiteral("Identifiant de requête manquant."));
        return false;
    }
    bool deja = false;
    const Resultat ancien = proteger(nom, [&] {
        Resultat r;
        deja = dejaFaite && dejaFaite(appelant, requete, &r);
        return r;
    });
    if (deja || !ancien.ok()) {
        *resultat = ancien;
        resultat->deja = deja;
        resultat->sujets.clear();
        resultat->employes.clear();
        resultat->avis.clear();
        return false;
    }
    return true;
}

Resultat Operations::terminer(
    const QString &nom, const Appelant &appelant, const QString &requete, const Suite &suite)
{
    if (!m_entrees.value(nom).ecriture) {
        return proteger(nom, suite);
    }
    const Resultat panne =
        Resultat::refus(Erreur::Base, QStringLiteral("La base de données est momentanément indisponible."));
    if (debut && !debut()) {
        return panne;
    }
    const Resultat r = proteger(nom, [&] {
        const Resultat fait = suite();
        return fait.ok() && retenir && !retenir(appelant, requete, fait) ? panne : fait;
    });
    if (!r.ok()) {
        if (annuler) {
            annuler();
        }
        return r;
    }
    if (valider && !valider()) {
        if (annuler) {
            annuler();
        }
        return panne;
    }
    if (r.apres) {
        r.apres();
    }
    return r;
}

Resultat Operations::executer(
    const QString &nom, const Appelant &appelant, const QJsonObject &args, const QString &requete)
{
    Resultat r;
    if (!commencer(nom, appelant, requete, &r)) {
        return r;
    }
    const Entree entree = m_entrees.value(nom);
    return terminer(nom, appelant, requete, [&] {
        return entree.preparation ? entree.preparation(appelant, args)()() : entree.fonction(appelant, args);
    });
}

void Operations::executerAsync(const QString &nom, const Appelant &appelant, const QJsonObject &args,
    const QString &requete, QObject *contexte, std::function<void(const Resultat &)> fin)
{
    const Preparation preparation = m_entrees.value(nom).preparation;
    if (!preparation) {
        fin(executer(nom, appelant, args, requete));
        return;
    }
    Resultat r;
    if (!commencer(nom, appelant, requete, &r)) {
        fin(r);
        return;
    }
    if (m_calculs >= CalculsMax) {
        fin(Resultat::refus(
            Erreur::Verrouille, QStringLiteral("Trop de connexions en même temps. Réessayez dans un instant.")));
        return;
    }
    Travail travail;
    r = proteger(nom, [&] {
        travail = preparation(appelant, args);
        return Resultat();
    });
    if (!r.ok()) {
        fin(r);
        return;
    }
    ++m_calculs;
    static QThreadPool calculs;
    calculs.setMaxThreadCount(2);
    QtConcurrent::run(&calculs, travail).then(contexte, [this, nom, appelant, requete, fin](const Suite &suite) {
        --m_calculs;
        Resultat autre;
        fin(commencer(nom, appelant, requete, &autre) ? terminer(nom, appelant, requete, suite) : autre);
    });
}
