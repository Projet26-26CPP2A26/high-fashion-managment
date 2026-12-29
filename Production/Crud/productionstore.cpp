#include "productionstore.h"
#include <algorithm>

QString Person::initials() const
{
    const QStringList parts = name.split(QLatin1Char(' '), Qt::SkipEmptyParts);
    QString s;
    for (int i = 0; i < parts.size() && i < 2; ++i)
        s += parts[i].left(1).toUpper();
    return s.isEmpty() ? QStringLiteral("–") : s;
}

int Task::expected(const QDate &today) const
{
    if (!start.isValid() || !end.isValid() || today < start)
        return 0;
    const int days = start.daysTo(end) + 1, elapsed = start.daysTo(today) + 1;
    return std::min(100, elapsed * 100 / std::max(1, days));
}

int Task::gap(const QDate &today) const
{
    return done() ? 0 : std::max(0, expected(today) - progress);
}

QStringList TaskStore::steps()
{
    return {"Patronage", "Couture haute précision", "Broderie main", "Drapé et moulage",
            "Finitions", "Contrôle qualité",        "Essayage"};
}

QString TaskStore::validate(const Task &t)
{
    if (t.step.trimmed().isEmpty() || t.step.size() > 100)
        return QStringLiteral("L'étape est obligatoire.");
    if (t.order < 1)
        return QStringLiteral("L'identifiant de commande doit être positif.");
    if (!t.start.isValid() || !t.end.isValid() || t.end < t.start)
        return QStringLiteral("La date de fin prévue doit être après la date de début.");
    if (t.progress < 0 || t.progress > 100)
        return QStringLiteral("L'avancement doit être compris entre 0 et 100 %.");
    if (!priorities().contains(t.priority))
        return QStringLiteral("Priorité invalide.");
    return QString();
}
