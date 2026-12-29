#include "order.h"
#include "orderui.h"
#include <algorithm>
#include <cmath>

QString AtelierOrder::s_erreur;
QString AtelierClient::s_erreur;

QStringList AtelierOrder::statuts()
{
    return {QStringLiteral("En attente"), QStringLiteral("En cours"), QStringLiteral("Terminée"), QStringLiteral("Livrée")};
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
    return Horloge::aujourdhui().daysTo(m_livraison);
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

    QDate d = Horloge::aujourdhui();
    while (ouvres > 0) {
        d = d.addDays(1);
        if (d.dayOfWeek() <= 5) --ouvres;
    }
    return d;
}

Suivi Suivi::base(const AtelierOrder &c)
{
    const int jours = Horloge::aujourdhui().daysTo(c.livraison());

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
