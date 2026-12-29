#include "materialrepository.h"
#include <QStringList>
#include <cmath>

QString MaterialRepository::error() const
{
    return m_error;
}

bool MaterialRepository::fail(const QString &message)
{
    m_error = message;
    return false;
}

QString MaterialRepository::validate(const Material &m)
{
    if (m.name().trimmed().isEmpty() || m.type().trimmed().isEmpty() || m.color().trimmed().isEmpty() ||
        m.supplier().trimmed().isEmpty() || m.lot().trimmed().isEmpty())
        return "Renseignez le nom, le type, la couleur, le fournisseur et le lot.";
    if (m.name().size() > 120 || m.supplier().size() > 120 || m.color().size() > 60 || m.lot().size() > 80)
        return "Nom et fournisseur : 120 caractères maximum ; couleur : 60 ; lot : 80.";
    if (!std::isfinite(m.quantity()) || !std::isfinite(m.minimum()) || !std::isfinite(m.price()) || m.quantity() < 0 ||
        m.minimum() < 0 || m.price() < 0 || m.quantity() > 9999999.99 || m.minimum() > 9999999.99 ||
        m.price() > 9999999.99)
        return "Quantité, seuil et prix doivent être compris entre 0 et 9 999 999,99.";
    const QStringList units = {"m", "pièce", "bobine", "kg"};
    if (!units.contains(m.unit()))
        return "Choisissez une unité valide.";
    if (m.unit() == "pièce" || m.unit() == "bobine") {
        if (std::abs(m.quantity() - std::round(m.quantity())) > 0.00001 ||
            std::abs(m.minimum() - std::round(m.minimum())) > 0.00001)
            return "Les pièces et les bobines doivent avoir des quantités et des seuils entiers.";
    }
    const QString lot = m.lot();
    for (const QChar c : lot) {
        if (c.isSpace() || c == ':' || !c.isPrint())
            return "Le lot ne doit contenir ni espace, ni deux-points, ni caractère de contrôle.";
    }
    return QString();
}
