#include "appels.h"
#include "conversions.h"
#include "materialrepository.h"

QVector<Material> MaterialRepository::loadMaterials()
{
    return listeDe<Material>(Appels::liste("matieres.liste", {"matieres"}, &m_error), matiereDe);
}

Material MaterialRepository::findMaterial(int id)
{
    for (const Material &m : loadMaterials()) {
        if (m.id() == id) {
            return m;
        }
    }
    return Material();
}

Material MaterialRepository::findLot(const QString &lot)
{
    for (const Material &m : loadMaterials()) {
        if (m.lot().compare(lot.trimmed(), Qt::CaseInsensitive) == 0) {
            return m;
        }
    }
    return Material();
}

bool MaterialRepository::addMaterial(Material &material)
{
    const QString problem = validate(material);
    if (!problem.isEmpty()) {
        return fail(problem);
    }
    QJsonObject retour;
    if (!Appels::faire("matieres.ajouter", versJson(material), &m_error, &retour)) {
        return false;
    }
    material.setId(retour.value("id").toInt());
    return true;
}

bool MaterialRepository::updateMaterial(const Material &material)
{
    const QString problem = validate(material);
    if (!problem.isEmpty()) {
        return fail(problem);
    }
    return Appels::faire("matieres.modifier", versJson(material), &m_error);
}

bool MaterialRepository::deleteMaterial(int id)
{
    return Appels::faire("matieres.supprimer", {{"id", id}}, &m_error);
}

bool MaterialRepository::changeQuantity(int id, double delta)
{
    return Appels::faire("matieres.mouvement", {{"id", id}, {"delta", delta}}, &m_error);
}
