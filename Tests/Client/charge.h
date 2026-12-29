#pragma once
#include <QStringList>

// Un poste employé simulé dans son propre processus : adresse, ports, empreinte, compte, nombre d'opérations.
namespace Charge {
int poste(const QStringList &reglages);
}
