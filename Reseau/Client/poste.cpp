#include "poste.h"
#include "appels.h"
#include <QRandomGenerator>
#include <QSettings>
#include <QSysInfo>

namespace {
const QString kCle = QStringLiteral("poste/cle");
}

QString Poste::nom()
{
    return QSysInfo::machineHostName();
}

QString Poste::cle()
{
    return QSettings().value(kCle).toString();
}

bool Poste::autorise()
{
    return !cle().isEmpty();
}

bool Poste::autoriser(QString *erreur)
{
    QByteArray octets(32, Qt::Uninitialized);
    for (char &octet : octets) {
        octet = char(QRandomGenerator::system()->bounded(256));
    }
    const QString nouvelle = QString::fromLatin1(octets.toHex());
    if (!Appels::faire("postes.approuver", {{"nom", nom()}, {"cle", nouvelle}}, erreur)) {
        return false;
    }
    QSettings().setValue(kCle, nouvelle);
    return true;
}

void Poste::oublier()
{
    QSettings().remove(kCle);
}
