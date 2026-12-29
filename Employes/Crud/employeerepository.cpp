#include "employeerepository.h"
#include <QRegularExpression>
#include <cmath>

QString EmployeeRepository::error() const
{
    return lastError;
}

bool EmployeeRepository::fail(const QString &message)
{
    lastError = message;
    return false;
}

QStringList EmployeeRepository::positions()
{
    return {"Chef d'atelier", "Modéliste", "Couturier", "Brodeur", "Coupeur", "Finisseur", "Responsable qualité"};
}

QStringList EmployeeRepository::specialties()
{
    return {
        "Couture haute précision", "Broderie main", "Patronage", "Drapé et moulage", "Finitions", "Contrôle qualité"};
}

QString EmployeeRepository::validate(const Employee &e)
{
    if (e.name().trimmed().isEmpty() || e.position().trimmed().isEmpty() || e.specialty().trimmed().isEmpty()) {
        return "Le nom, le poste et la spécialité sont obligatoires.";
    }
    static const QRegularExpression namePattern("^\\p{L}[\\p{L} .'’-]*$");
    if (!namePattern.match(e.name().trimmed()).hasMatch()) {
        return "Le nom ne doit contenir que des lettres, des espaces, des tirets ou des apostrophes.";
    }
    if (e.name().size() > 120 || e.email().size() > 180 || e.position().size() > 100 || e.specialty().size() > 100) {
        return "Un champ dépasse sa longueur maximale.";
    }
    QRegularExpression emailPattern("^[^@\\s]+@[^@\\s]+\\.[^@\\s]{2,}$");
    if (!emailPattern.match(e.email().trimmed()).hasMatch()) {
        return "L'adresse e-mail n'est pas valide.";
    }
    if (!e.hired().isValid() || e.hired() > Horloge::aujourdhui() || e.hired() < QDate(1970, 1, 1)) {
        return "La date d'embauche doit être valide et ne peut pas être future.";
    }
    if (e.baseLoad() < 0 || e.baseLoad() > 100) {
        return "La charge initiale doit être comprise entre 0 et 100 %.";
    }
    return QString();
}

int EmployeeRepository::taskLoad(int hours)
{
    return static_cast<int>(std::ceil(hours * 100.0 / 40.0));
}
