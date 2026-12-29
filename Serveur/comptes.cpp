#include "comptes.h"
#include "base.h"
#include <QCryptographicHash>
#include <QJsonArray>
#include <QJsonDocument>
#include <QRandomGenerator>
#include <QRegularExpression>

namespace {
const QString kBadge = QStringLiteral("BADGE:"), kLigne = QStringLiteral("LIGNE:");
const char *kRefus = "Identifiant ou mot de passe incorrect.";

QString normaliser(const QString &identifiant)
{
    return identifiant.trimmed().toLower().left(60);
}

Resultat introuvable()
{
    return Resultat::refus(Erreur::Introuvable, QStringLiteral("Ce compte n'existe plus."));
}
}

QString Comptes::hacher(const QByteArray &secret)
{
    return QString::fromLatin1(QCryptographicHash::hash(secret, QCryptographicHash::Sha256).toHex());
}

Comptes::Fiche Comptes::lire(const QString &condition, const QVariant &valeur)
{
    Fiche f;
    QSqlQuery q = Base::executer(
        QStringLiteral("SELECT id, employee_id, identifiant, role, temporaire, actif, sel, hache, iterations "
                       "FROM comptes WHERE ")
            + condition,
        {valeur});
    if (q.next()) {
        f.id = q.value(0).toInt();
        f.employe = q.value(1).toInt();
        f.identifiant = q.value(2).toString();
        f.admin = q.value(3).toString() == QLatin1String("ADMIN");
        f.temporaire = q.value(4).toInt() == 1;
        f.actif = q.value(5).toInt() == 1;
        f.empreinte.sel = QByteArray::fromHex(q.value(6).toByteArray());
        f.empreinte.hache = QByteArray::fromHex(q.value(7).toByteArray());
        f.empreinte.iterations = q.value(8).toInt();
    }
    return f;
}

bool Comptes::verrouille(const QString &identifiant)
{
    const QDateTime limite = heure().addSecs(-VerrouSecondes);
    m_essais.removeIf([&limite](const std::pair<const QString &, Essais &> &e) {
        return e.second.dernier < limite;
    });
    return m_essais.value(identifiant).echecs >= EssaisMax;
}

void Comptes::noterEchec(const QString &identifiant)
{
    Essais &e = m_essais[identifiant];
    if (e.echecs < EssaisMax) {
        ++e.echecs;
        e.dernier = heure();
    }
}

Operations::Travail Comptes::connecter(const QString &saisi, const QString &motDePasse, const QString &poste)
{
    const QString identifiant = normaliser(saisi);
    Fiche fiche = lire(QStringLiteral("identifiant = ?"), identifiant);
    if (!fiche.id) {
        // Même durée de calcul que pour un compte existant.
        fiche.empreinte.sel = QByteArray(MotDePasse::TailleSel, 'x');
        fiche.empreinte.hache = QByteArray(MotDePasse::TailleHache, 'x');
        fiche.empreinte.iterations = MotDePasse::Iterations;
    }
    return [this, identifiant, fiche, poste, motDePasse = motDePasse.left(200)] {
        const bool juste = MotDePasse::verifier(motDePasse, fiche.empreinte);
        return [this, identifiant, id = fiche.id, hache = fiche.empreinte.hache, poste, juste]() -> Resultat {
            if (verrouille(identifiant)) {
                return Resultat::refus(
                    Erreur::Verrouille, QStringLiteral("Trop d'essais. Réessayez dans quelques minutes."));
            }
            const Fiche actuelle = id && juste ? lire(QStringLiteral("id = ?"), id) : Fiche();
            if (!actuelle.actif || actuelle.empreinte.hache != hache) {
                noterEchec(identifiant);
                if (refusee) {
                    // Un nom inconnu n'est pas recopié : ce peut être un mot de passe tapé dans la mauvaise case.
                    refusee(QStringLiteral("Connexion refusée"), QStringLiteral("LIGNE"),
                        id ? identifiant : QStringLiteral("Identifiant inconnu"));
                }
                return Resultat::refus(Erreur::NonConnecte, QString::fromLatin1(kRefus));
            }
            m_essais.remove(identifiant);
            return ouvrir(actuelle, poste, false);
        };
    };
}

Resultat Comptes::ouvrir(const Fiche &fiche, const QString &poste, bool badge)
{
    const QDateTime maintenant = heure();
    QByteArray octets(32, Qt::Uninitialized);
    for (char &octet : octets) {
        octet = char(QRandomGenerator::system()->bounded(256));
    }
    const QByteArray jeton = octets.toBase64(QByteArray::Base64UrlEncoding | QByteArray::OmitTrailingEquals);
    Base::executer(QStringLiteral("DELETE FROM connexions WHERE expire < ? OR vue < ?"),
        {maintenant, maintenant.addSecs(-DureeInactive)});
    Base::executer(QStringLiteral("DELETE FROM requetes_traitees WHERE faite_le < ?"), {maintenant.addDays(-1)});
    Base::executer(QStringLiteral("INSERT INTO connexions(id, jeton, compte_id, poste, ouverte, vue, expire) "
                                  "VALUES(?, ?, ?, ?, ?, ?, ?)"),
        {Base::suivant(QStringLiteral("connexions")), hacher(jeton), fiche.id, (badge ? kBadge : kLigne) + poste.left(110), maintenant, maintenant,
            maintenant.addSecs(DureeSession)});
    QJsonObject donnees{{"jeton", QString::fromLatin1(jeton)}, {"compte", fiche.id},
        {"identifiant", fiche.identifiant}, {"role", fiche.admin ? "ADMIN" : "EMPLOYE"}, {"employe", fiche.employe},
        {"temporaire", fiche.temporaire}};
    if (fiche.employe) {
        QSqlQuery q = Base::executer(QStringLiteral("SELECT name FROM employees WHERE id = ?"), {fiche.employe});
        donnees.insert("nom", q.next() ? q.value(0).toString() : QString());
    }
    Resultat r = Resultat::reussi(donnees);
    r.secret = true;
    return r;
}

Resultat Comptes::connecterBadge(const QString &uid, const QString &clePoste)
{
    QSqlQuery poste = Base::executer(
        QStringLiteral("SELECT nom FROM postes WHERE cle = ?"), {hacher(clePoste.toUtf8())});
    if (clePoste.isEmpty() || !poste.next()) {
        return Resultat::refus(Erreur::Interdit,
            QStringLiteral("Ce poste n'est pas autorisé pour la connexion par badge. Demandez à l'administrateur."));
    }
    const QString nom = poste.value(0).toString();
    const QString badge = uid.trimmed().toUpper();
    Fiche fiche = lire(QStringLiteral("employee_id = (SELECT employee_id FROM employee_badges WHERE uid_badge = ?)"),
        badge);
    if (!fiche.id) {
        QSqlQuery admin = Base::executer(QStringLiteral("SELECT c.valeur FROM parametres b, parametres c "
                                                        "WHERE b.nom = 'admin_badge' AND b.valeur = ? "
                                                        "AND c.nom = 'admin_badge_compte'"),
            {badge});
        if (admin.next()) {
            fiche = lire(QStringLiteral("role = 'ADMIN' AND id = ?"), admin.value(0).toInt());
        }
    }
    if (!fiche.actif) {
        if (refusee) {
            refusee(QStringLiteral("Badge refusé à la connexion"), QStringLiteral("BADGE"), badge.left(20));
        }
        return Resultat::refus(
            Erreur::NonConnecte, QStringLiteral("Ce badge n'est relié à aucun compte actif."));
    }
    return ouvrir(fiche, nom, true);
}

Appelant Comptes::identifier(const QByteArray &jeton)
{
    Appelant a;
    if (jeton.isEmpty()) {
        return a;
    }
    QSqlQuery q = Base::executer(
        QStringLiteral("SELECT x.id, x.poste, x.vue, x.expire, c.id, c.employee_id, c.role, c.temporaire "
                       "FROM connexions x JOIN comptes c ON c.id = x.compte_id WHERE x.jeton = ? AND c.actif = 1"),
        {hacher(jeton)});
    if (!q.next()) {
        return a;
    }
    const QDateTime maintenant = heure(), vue = q.value(2).toDateTime(), expire = q.value(3).toDateTime();
    if (maintenant >= expire || vue.secsTo(maintenant) > DureeInactive) {
        return a;
    }
    a.connexion = q.value(0).toInt();
    a.badge = q.value(1).toString().startsWith(kBadge);
    a.poste = q.value(1).toString().section(':', 1);
    a.expire = expire;
    a.compte = q.value(4).toInt();
    a.employe = q.value(5).toInt();
    a.admin = q.value(6).toString() == QLatin1String("ADMIN");
    a.motDePasseTemporaire = q.value(7).toInt() == 1;
    q.finish();
    if (vue.secsTo(maintenant) >= 60) {
        toucher({a.connexion});
    }
    return a;
}

void Comptes::toucher(const QSet<int> &connexions)
{
    const QDateTime maintenant = heure();
    for (const int id : connexions) {
        Base::executer(QStringLiteral("UPDATE connexions SET vue = ? WHERE id = ?"), {maintenant, id});
    }
}

std::function<void()> Comptes::coupure(int compte, int sauf, const QString &raison) const
{
    return [this, compte, sauf, raison] {
        if (couper) {
            couper(compte, sauf, raison);
        }
    };
}

Resultat Comptes::fermer(const Appelant &appelant)
{
    Base::executer(QStringLiteral("DELETE FROM connexions WHERE id = ?"), {appelant.connexion});
    return Resultat::reussi();
}

Operations::Travail Comptes::changer(const Appelant &appelant, const QString &ancien, const QString &nouveau)
{
    const Fiche fiche = lire(QStringLiteral("id = ?"), appelant.compte);
    QString refus = MotDePasse::refus(nouveau, fiche.identifiant);
    if (refus.isEmpty() && ancien == nouveau) {
        refus = QStringLiteral("Le nouveau mot de passe doit être différent de l'ancien.");
    }
    return [this, appelant, fiche, ancien = ancien.left(200), nouveau, refus]() -> Operations::Suite {
        if (!refus.isEmpty()) {
            return [refus] {
                return Resultat::refus(Erreur::Invalide, refus);
            };
        }
        const bool juste = MotDePasse::verifier(ancien, fiche.empreinte);
        const MotDePasse::Empreinte e = juste ? MotDePasse::creer(nouveau) : MotDePasse::Empreinte();
        return [this, appelant, identifiant = fiche.identifiant, juste, e]() -> Resultat {
            if (verrouille(identifiant)) {
                return Resultat::refus(
                    Erreur::Verrouille, QStringLiteral("Trop d'essais. Réessayez dans quelques minutes."));
            }
            if (!juste) {
                noterEchec(identifiant);
                return Resultat::refus(Erreur::Invalide, QStringLiteral("L'ancien mot de passe est incorrect."));
            }
            Base::executer(
                QStringLiteral("UPDATE comptes SET sel = ?, hache = ?, iterations = ?, temporaire = 0 WHERE id = ?"),
                {QString::fromLatin1(e.sel.toHex()), QString::fromLatin1(e.hache.toHex()), e.iterations,
                    appelant.compte});
            Base::executer(QStringLiteral("DELETE FROM connexions WHERE compte_id = ? AND id <> ?"),
                {appelant.compte, appelant.connexion});
            Resultat r = Resultat::reussi({}, {QStringLiteral("comptes")});
            r.apres = coupure(appelant.compte, appelant.connexion,
                QStringLiteral("Votre mot de passe a été changé sur un autre poste."));
            return r;
        };
    };
}

Resultat Comptes::inserer(int employe, const QString &identifiant, bool admin,
    const MotDePasse::Empreinte &e, const QString &temporaire)
{
    if (employe) {
        QSqlQuery q = Base::executer(QStringLiteral("SELECT 1 FROM employees WHERE id = ?"), {employe});
        if (!q.next()) {
            return Resultat::refus(Erreur::Introuvable, QStringLiteral("Cet employé n'existe plus."));
        }
        if (lire(QStringLiteral("employee_id = ?"), employe).id) {
            return Resultat::refus(Erreur::Conflit, QStringLiteral("Cet employé a déjà un compte d'accès."));
        }
    }
    if (lire(QStringLiteral("identifiant = ?"), identifiant).id) {
        return Resultat::refus(Erreur::Conflit, QStringLiteral("Cet identifiant est déjà utilisé."));
    }
    const int id = Base::suivant(QStringLiteral("comptes"));
    Base::executer(QStringLiteral("INSERT INTO comptes(id, identifiant, role, employee_id, sel, hache, iterations, "
                                  "temporaire, actif, cree_le) VALUES(?, ?, ?, ?, ?, ?, ?, ?, 1, ?)"),
        {id, identifiant, admin ? "ADMIN" : "EMPLOYE", employe ? QVariant(employe) : QVariant(QMetaType(QMetaType::Int)),
            QString::fromLatin1(e.sel.toHex()), QString::fromLatin1(e.hache.toHex()), e.iterations,
            temporaire.isEmpty() ? 0 : 1, heure()});
    Resultat r = Resultat::reussi(QJsonObject{{"compte", id}, {"identifiant", identifiant}, {"motdepasse", temporaire}},
        {QStringLiteral("comptes")});
    r.secret = true;
    return r;
}

Operations::Travail Comptes::creer(int employe, const QString &saisi, const QString &role)
{
    static const QRegularExpression forme(QStringLiteral("^[a-z0-9][a-z0-9._-]{2,59}$"));
    const QString identifiant = saisi.trimmed().toLower();
    QString refus;
    if (!forme.match(identifiant).hasMatch()) {
        refus = QStringLiteral(
            "L'identifiant doit contenir 3 à 60 lettres sans accent, chiffres, points, tirets ou soulignés.");
    } else if (role != QLatin1String("ADMIN") && role != QLatin1String("EMPLOYE")) {
        refus = QStringLiteral("Le rôle demandé n'existe pas.");
    } else if (employe <= 0 && role == QLatin1String("EMPLOYE")) {
        refus = QStringLiteral("Choisissez l'employé auquel relier ce compte.");
    }
    return [=, this]() -> Operations::Suite {
        if (!refus.isEmpty()) {
            return [refus] {
                return Resultat::refus(Erreur::Invalide, refus);
            };
        }
        const QString temporaire = MotDePasse::temporaire();
        const MotDePasse::Empreinte e = MotDePasse::creer(temporaire);
        return [=, this] {
            return inserer(qMax(0, employe), identifiant, role == QLatin1String("ADMIN"), e, temporaire);
        };
    };
}

Operations::Travail Comptes::creerAdmin(const QString &saisi, const QString &motDePasse)
{
    const QString identifiant = saisi.trimmed().toLower();
    const QString refus = MotDePasse::refus(motDePasse, identifiant);
    return [=, this]() -> Operations::Suite {
        if (!refus.isEmpty()) {
            return [refus] {
                return Resultat::refus(Erreur::Invalide, refus);
            };
        }
        const MotDePasse::Empreinte e = MotDePasse::creer(motDePasse);
        return [=, this] {
            return inserer(0, identifiant, true, e, {});
        };
    };
}

Operations::Travail Comptes::remplacer(const QString &saisi, const QString &motDePasse)
{
    const QString identifiant = normaliser(saisi);
    const QString refus = MotDePasse::refus(motDePasse, identifiant);
    return [=, this]() -> Operations::Suite {
        const MotDePasse::Empreinte e = refus.isEmpty() ? MotDePasse::creer(motDePasse) : MotDePasse::Empreinte();
        return [=, this]() -> Resultat {
            if (!refus.isEmpty()) {
                return Resultat::refus(Erreur::Invalide, refus);
            }
            const Fiche fiche = lire(QStringLiteral("identifiant = ?"), identifiant);
            if (!fiche.id) {
                return introuvable();
            }
            Base::executer(QStringLiteral("UPDATE comptes SET sel = ?, hache = ?, iterations = ?, temporaire = 0, "
                                          "actif = 1 WHERE id = ?"),
                {QString::fromLatin1(e.sel.toHex()), QString::fromLatin1(e.hache.toHex()), e.iterations, fiche.id});
            Base::executer(QStringLiteral("DELETE FROM connexions WHERE compte_id = ?"), {fiche.id});
            m_essais.remove(identifiant);
            return Resultat::reussi();
        };
    };
}

Operations::Travail Comptes::reinitialiser(const Appelant &appelant, int compte)
{
    return [this, compte, soi = compte == appelant.compte]() -> Operations::Suite {
        if (soi) {
            return [] {
                return Resultat::refus(
                    Erreur::Invalide, QStringLiteral("Pour votre propre compte, utilisez « Changer mon mot de passe »."));
            };
        }
        const QString temporaire = MotDePasse::temporaire();
        const MotDePasse::Empreinte e = MotDePasse::creer(temporaire);
        return [this, compte, temporaire, e]() -> Resultat {
            const Fiche fiche = lire(QStringLiteral("id = ?"), compte);
            if (!fiche.id) {
                return introuvable();
            }
            Base::executer(
                QStringLiteral("UPDATE comptes SET sel = ?, hache = ?, iterations = ?, temporaire = 1 WHERE id = ?"),
                {QString::fromLatin1(e.sel.toHex()), QString::fromLatin1(e.hache.toHex()), e.iterations, compte});
            Base::executer(QStringLiteral("DELETE FROM connexions WHERE compte_id = ?"), {compte});
            m_essais.remove(fiche.identifiant);
            Resultat r = Resultat::reussi(
                QJsonObject{{"compte", compte}, {"identifiant", fiche.identifiant}, {"motdepasse", temporaire}},
                {QStringLiteral("comptes")});
            r.secret = true;
            r.apres = coupure(compte, 0, QStringLiteral("Votre mot de passe a été réinitialisé par l'administrateur."));
            return r;
        };
    };
}

Resultat Comptes::activer(const Appelant &appelant, int compte, bool actif)
{
    const Fiche fiche = lire(QStringLiteral("id = ?"), compte);
    if (!fiche.id) {
        return introuvable();
    }
    if (!actif && compte == appelant.compte) {
        return Resultat::refus(Erreur::Invalide, QStringLiteral("Vous ne pouvez pas désactiver votre propre compte."));
    }
    Base::executer(QStringLiteral("UPDATE comptes SET actif = ? WHERE id = ?"), {actif ? 1 : 0, compte});
    Resultat r = Resultat::reussi({}, {QStringLiteral("comptes")});
    if (!actif) {
        Base::executer(QStringLiteral("DELETE FROM connexions WHERE compte_id = ?"), {compte});
        r.apres = coupure(compte, 0, QStringLiteral("Votre compte a été désactivé."));
    }
    return r;
}

Resultat Comptes::liste(const Appelant &appelant)
{
    QJsonArray lignes;
    QSqlQuery q = Base::executer(QStringLiteral(
        "SELECT id, identifiant, role, employee_id, temporaire, actif FROM comptes ORDER BY identifiant"));
    while (q.next()) {
        lignes.append(QJsonObject{{"compte", q.value(0).toInt()}, {"identifiant", q.value(1).toString()},
            {"role", q.value(2).toString()}, {"employe", q.value(3).toInt()}, {"temporaire", q.value(4).toInt() == 1},
            {"actif", q.value(5).toInt() == 1}, {"moi", q.value(0).toInt() == appelant.compte}});
    }
    return Resultat::reussi(lignes);
}

Resultat Comptes::approuverPoste(const QString &nom, const QString &cle)
{
    if (nom.trimmed().isEmpty() || cle.size() < 32) {
        return Resultat::refus(Erreur::Invalide, QStringLiteral("Le nom ou la clé du poste est incorrect."));
    }
    Base::executer(QStringLiteral("DELETE FROM postes WHERE cle = ?"), {hacher(cle.toUtf8())});
    Base::executer(QStringLiteral("INSERT INTO postes(id, nom, cle, approuve_le) VALUES(?, ?, ?, ?)"),
        {Base::suivant(QStringLiteral("postes")), nom.trimmed().left(120), hacher(cle.toUtf8()), heure()});
    return Resultat::reussi({}, {QStringLiteral("postes")});
}

Resultat Comptes::postes()
{
    QJsonArray lignes;
    QSqlQuery q = Base::executer(QStringLiteral("SELECT id, nom, approuve_le FROM postes ORDER BY nom"));
    while (q.next()) {
        lignes.append(QJsonObject{{"id", q.value(0).toInt()}, {"nom", q.value(1).toString()},
            {"approuve", q.value(2).toDateTime().toUTC().toString(Qt::ISODate)}});
    }
    return Resultat::reussi(lignes);
}

Resultat Comptes::retirerPoste(int poste)
{
    Base::executer(QStringLiteral("DELETE FROM postes WHERE id = ?"), {poste});
    return Resultat::reussi({}, {QStringLiteral("postes")});
}
