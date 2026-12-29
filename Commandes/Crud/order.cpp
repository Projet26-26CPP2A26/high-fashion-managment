#include "order.h"
#include "client.h"
#include "orderui.h"
#include <QSqlDatabase>
#include <QSqlError>
#include <QSqlQuery>
#include <algorithm>
#include <cmath>

QString AtelierOrder::s_erreur;
QString AtelierClient::s_erreur;

QStringList AtelierOrder::statuts()
{
    return {QStringLiteral("En attente"), QStringLiteral("En cours"), QStringLiteral("Terminée"), QStringLiteral("Livrée")};
}

int AtelierOrder::clientDe(int id)
{
    QSqlQuery q;
    q.prepare(QStringLiteral("SELECT client_id FROM commandes WHERE id = ?"));
    q.addBindValue(id);
    return q.exec() && q.next() ? q.value(0).toInt() : 0;
}

bool AtelierOrder::ajouter()
{
    QSqlQuery q;
    q.prepare(QStringLiteral("INSERT INTO commandes (date_commande, client_id, modele, montant, acompte, date_livraison, statut) "
                             "VALUES (TO_DATE(?, 'YYYY-MM-DD'), ?, ?, ?, ?, TO_DATE(?, 'YYYY-MM-DD'), ?)"));
    q.addBindValue(m_date.toString(Qt::ISODate));
    q.addBindValue(m_clientId);
    q.addBindValue(m_modele);
    q.addBindValue(m_montant);
    q.addBindValue(m_acompte);
    q.addBindValue(m_livraison.toString(Qt::ISODate));
    q.addBindValue(m_statut);
    if (!q.exec()) {
        s_erreur = q.lastError().text();
        return false;
    }
    QSqlQuery cle;
    if (cle.exec(QStringLiteral("SELECT seq_commandes.CURRVAL FROM dual")) && cle.next())
        m_id = cle.value(0).toInt();
    Client::recalculerScore(m_clientId);
    return true;
}

bool AtelierOrder::modifier() const
{
    const int ancien = clientDe(m_id);
    QSqlQuery q;
    q.prepare(QStringLiteral("UPDATE commandes SET date_commande=TO_DATE(?, 'YYYY-MM-DD'), client_id=?, modele=?, "
                             "montant=?, acompte=?, date_livraison=TO_DATE(?, 'YYYY-MM-DD'), statut=? WHERE id=?"));
    q.addBindValue(m_date.toString(Qt::ISODate));
    q.addBindValue(m_clientId);
    q.addBindValue(m_modele);
    q.addBindValue(m_montant);
    q.addBindValue(m_acompte);
    q.addBindValue(m_livraison.toString(Qt::ISODate));
    q.addBindValue(m_statut);
    q.addBindValue(m_id);
    if (!q.exec()) {
        s_erreur = q.lastError().text();
        return false;
    }
    if (ancien != m_clientId)
        Client::recalculerScore(ancien);
    Client::recalculerScore(m_clientId);
    return true;
}

bool AtelierOrder::supprimer(int id)
{
    const int client = clientDe(id);
    QSqlQuery q;
    q.prepare(QStringLiteral("DELETE FROM commandes WHERE id = ?"));
    q.addBindValue(id);
    if (!q.exec()) {
        s_erreur = q.lastError().text();
        return false;
    }
    Client::recalculerScore(client);
    return true;
}

QVector<AtelierOrder> AtelierOrder::afficher()
{
    QVector<AtelierOrder> list;
    QSqlQuery q;
    if (!q.exec(QStringLiteral("SELECT id, TO_CHAR(date_commande, 'YYYY-MM-DD'), client_id, modele, montant, acompte, "
                               "TO_CHAR(date_livraison, 'YYYY-MM-DD'), statut FROM commandes ORDER BY id"))) {
        s_erreur = q.lastError().text();
        return list;
    }
    while (q.next())
        list << AtelierOrder(q.value(0).toInt(),
                             QDate::fromString(q.value(1).toString(), Qt::ISODate),
                             q.value(2).toInt(), q.value(3).toString(),
                             q.value(4).toDouble(), q.value(5).toDouble(),
                             QDate::fromString(q.value(6).toString(), Qt::ISODate),
                             q.value(7).toString());
    return list;
}

bool AtelierOrder::enRetard() const
{
    return Suivi::base(*this).niveau() == 2;
}

int AtelierOrder::compterRetards()
{
    int n = 0;
    for (const AtelierOrder &c : afficher())
        if (c.enRetard()) ++n;
    return n;
}

int AtelierOrder::livrerPlusUrgente()
{
    AtelierOrder cible;
    bool trouve = false;
    for (const AtelierOrder &c : afficher()) {
        if (!c.enRetard()) continue;
        if (!trouve || c.livraison() < cible.livraison()) {
            cible = c;
            trouve = true;
        }
    }
    if (!trouve) return -1;
    cible.setStatut(QStringLiteral("Livrée"));
    return cible.modifier() ? cible.id() : -1;
}

int AtelierOrder::joursRestants() const
{
    return QDate::currentDate().daysTo(m_livraison);
}

double AtelierOrder::heuresEstimees() const
{
    return (m_montant * 0.5) / TauxHoraire;
}

QSet<int> AtelierOrder::surcharges(const QVector<AtelierOrder> &cmds)
{
    QVector<AtelierOrder> ouvertes;
    for (const AtelierOrder &c : cmds)
        if (c.statut() != QStringLiteral("Livrée") && c.statut() != QStringLiteral("Terminée"))
            ouvertes << c;
    std::sort(ouvertes.begin(), ouvertes.end(),
              [](const AtelierOrder &a, const AtelierOrder &b) { return a.livraison() < b.livraison(); });

    QSet<int> risque;
    double charge = 0;
    for (const AtelierOrder &c : ouvertes) {
        charge += c.heuresEstimees() * (c.statut() == QLatin1String("En cours") ? 0.5 : 1.0);
        const int jours = std::max(0, c.joursRestants());
        if (charge > jours * CapaciteJour) risque.insert(c.id());
    }
    return risque;
}

QDate AtelierOrder::dateLivraisonSuggeree(double heuresDevis)
{
    double charge = 0;
    for (const AtelierOrder &c : afficher())
        if (c.statut() != QStringLiteral("Livrée") && c.statut() != QStringLiteral("Terminée"))
            charge += c.heuresEstimees() * (c.statut() == QLatin1String("En cours") ? 0.5 : 1.0);

    int ouvres = std::max(int(std::ceil(heuresDevis / 6.0)),
                          int(std::ceil((charge + heuresDevis) / CapaciteJour)));
    ouvres = std::max(ouvres, 3);

    QDate d = QDate::currentDate();
    while (ouvres > 0) {
        d = d.addDays(1);
        if (d.dayOfWeek() <= 5) --ouvres;
    }
    return d;
}

Suivi Suivi::base(const AtelierOrder &c)
{
    const int jours = QDate::currentDate().daysTo(c.livraison());

    if (c.statut() == QStringLiteral("Livrée")) return {QStringLiteral("Livrée"), OrderUi::Vert, 0};
    if (c.statut() == QStringLiteral("Terminée")) return {QStringLiteral("Prête à livrer"), OrderUi::Vert, 0};
    if (jours < 0) return {QStringLiteral("Retard de %1 j").arg(-jours), OrderUi::Rouge, 2};

    if (c.statut() == QLatin1String("En attente")) {
        if (jours <= 3) return {QStringLiteral("Critique · J-%1").arg(jours), OrderUi::Rouge, 2};
        if (jours <= 7) return {QStringLiteral("À risque · J-%1").arg(jours), OrderUi::Orange, 1};
        return {QStringLiteral("À temps"), OrderUi::Vert, 0};
    }
    if (jours <= 2) return {QStringLiteral("À risque · J-%1").arg(jours), OrderUi::Orange, 1};
    return {QStringLiteral("À temps"), OrderUi::Vert, 0};
}

Suivi Suivi::pour(const AtelierOrder &c, bool surcharge)
{
    Suivi s = base(c);
    if (s.niveau() == 0 && surcharge && c.statut() != QStringLiteral("Livrée")
        && c.statut() != QStringLiteral("Terminée"))
        return {QStringLiteral("Surcharge atelier"), OrderUi::Orange, 1};
    return s;
}

QVector<AtelierClient> AtelierClient::afficher()
{
    QVector<AtelierClient> list;
    QSqlQuery q;
    q.exec(QStringLiteral("SELECT id, nom, categorie FROM clients ORDER BY nom"));
    while (q.next()) {
        AtelierClient c;
        c.setId(q.value(0).toInt());
        c.setNom(q.value(1).toString());
        c.setVip(q.value(2).toString().compare(QLatin1String("VIP"), Qt::CaseInsensitive) == 0);
        list << c;
    }
    return list;
}

QSet<int> AtelierClient::clientsVipAuto()
{
    QSet<int> vip;
    QSqlQuery q;
    if (!q.exec(QStringLiteral("SELECT client_id, COALESCE(SUM(montant),0), COUNT(*) "
                               "FROM commandes GROUP BY client_id")))
        return vip;
    while (q.next())
        if (q.value(1).toDouble() >= SeuilMontant || q.value(2).toInt() >= SeuilNombre)
            vip.insert(q.value(0).toInt());
    return vip;
}

double AtelierClient::cumul(int clientId)
{
    QSqlQuery q;
    q.prepare(QStringLiteral("SELECT COALESCE(SUM(montant),0) FROM commandes WHERE client_id = ?"));
    q.addBindValue(clientId);
    return (q.exec() && q.next()) ? q.value(0).toDouble() : 0.0;
}

int AtelierClient::creer(const QString &nom, const QString &mail)
{
    QSqlQuery q;
    q.prepare(QStringLiteral("INSERT INTO clients (nom, mail) VALUES (?, ?)"));
    q.addBindValue(nom);
    q.addBindValue(mail.isEmpty() ? QVariant(QMetaType(QMetaType::QString)) : QVariant(mail));
    if (!q.exec()) {
        s_erreur = q.lastError().text();
        return -1;
    }
    QSqlQuery cle;
    if (cle.exec(QStringLiteral("SELECT seq_clients.CURRVAL FROM dual")) && cle.next())
        return cle.value(0).toInt();
    s_erreur = cle.lastError().text();
    return -1;
}

QVector<AtelierMaterial> AtelierMaterial::afficher()
{
    QVector<AtelierMaterial> list;
    QSqlQuery q;
    q.exec(QStringLiteral("SELECT id, name, type, color, quantity, minimum, price, supplier, lot "
                          "FROM materials ORDER BY name"));
    while (q.next()) {
        AtelierMaterial m;
        m.setId(q.value(0).toInt());
        m.setNom(q.value(1).toString());
        m.setType(q.value(2).toString());
        m.setCouleur(q.value(3).toString());
        m.setQuantite(q.value(4).toDouble());
        m.setSeuil(q.value(5).toDouble());
        m.setPrix(q.value(6).toDouble());
        m.setFournisseur(q.value(7).toString());
        m.setLot(q.value(8).toString());
        list << m;
    }
    return list;
}

AtelierMaterial AtelierMaterial::charger(int id)
{
    for (const AtelierMaterial &m : afficher())
        if (m.id() == id)
            return m;
    return AtelierMaterial();
}

bool AtelierMaterial::consommer(int commandeId, int matiereId, double quantite)
{
    QSqlDatabase base = QSqlDatabase::database();
    base.transaction();
    QSqlQuery stock;
    stock.prepare(QStringLiteral("UPDATE materials SET quantity = quantity - ? WHERE id = ? AND quantity >= ?"));
    stock.addBindValue(quantite);
    stock.addBindValue(matiereId);
    stock.addBindValue(quantite);
    QSqlQuery ligne;
    ligne.prepare(QStringLiteral("INSERT INTO commande_matieres (commande_id, matiere_id, quantite) VALUES (?, ?, ?)"));
    ligne.addBindValue(commandeId);
    ligne.addBindValue(matiereId);
    ligne.addBindValue(quantite);
    if (stock.exec() && stock.numRowsAffected() == 1 && ligne.exec() && base.commit())
        return true;
    base.rollback();
    return false;
}
