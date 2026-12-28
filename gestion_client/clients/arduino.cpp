#include "arduino.h"
#include "client.h"

#include <QDebug>
#include <QSerialPortInfo>

// L'écran LCD n'affiche ni accents ni « | » : on nettoie et on coupe à 16 caractères.
static QString pourLcd(const QString &texte)
{
    const QString d = texte.normalized(QString::NormalizationForm_D);
    QString r;
    for (const QChar c : d)
        if (c.category() != QChar::Mark_NonSpacing && c != QLatin1Char('|'))
            r += c;
    return r.trimmed().left(16);
}

ArduinoBridge::ArduinoBridge(QObject *parent) : QObject(parent)
{
    // Cherche automatiquement le port de l'Arduino (pas besoin de connaître COM3 / COM5...)
    QString portName;
    for (const QSerialPortInfo &info : QSerialPortInfo::availablePorts()) {
        const QString d = info.description() + " " + info.manufacturer();
        if (d.contains("Arduino", Qt::CaseInsensitive) || d.contains("CH340", Qt::CaseInsensitive)
            || d.contains("USB Serial", Qt::CaseInsensitive)) {
            portName = info.portName();
            break;
        }
    }
    if (portName.isEmpty()) {
        qDebug() << "Arduino : aucun port trouvé (branche la carte puis relance l'application).";
        return;
    }

    m_serial.setPortName(portName);
    m_serial.setBaudRate(QSerialPort::Baud9600);   // doit être égal à Serial.begin(9600) côté Arduino
    if (m_serial.open(QIODevice::WriteOnly))
        qDebug() << "Arduino connecté sur" << portName;
    else
        qDebug() << "Arduino : impossible d'ouvrir" << portName << m_serial.errorString()
                 << "(le Moniteur Série de l'IDE Arduino est peut-être ouvert ?)";
}

bool ArduinoBridge::envoyerAlerte(int clientId, const QString &nomClient)
{
    int niveau = 0;
    QString ligne2;

    Client::Evolution e;
    if (!Client::evolutionClient(clientId, e)) {          // lecture dans Oracle (table mesures)
        ligne2 = "Pas d'historique";
    } else if (!e.retoucheNecessaire) {
        ligne2 = "Aucune retouche";
    } else {
        niveau = e.ecartMax >= 4 ? 2 : 1;

        // on affiche la mesure qui a le plus bougé
        static const QStringList noms = { "Poitrine", "Taille", "Hanches", "Epaules", "Manche", "Hauteur" };
        const double a[] = { e.avant.poitrine, e.avant.taille, e.avant.hanches,
                             e.avant.epaules, e.avant.manche, e.avant.hauteur };
        const double b[] = { e.apres.poitrine, e.apres.taille, e.apres.hanches,
                             e.apres.epaules, e.apres.manche, e.apres.hauteur };
        int imax = 0;
        for (int i = 1; i < 6; ++i)
            if (qAbs(b[i] - a[i]) > qAbs(b[imax] - a[imax]))
                imax = i;
        const double d = b[imax] - a[imax];
        ligne2 = QString("%1 %2%3cm").arg(noms[imax], QString(d > 0 ? "+" : "-"),
                                          QString::number(qAbs(d), 'f', 1));
    }

    const QString msg = QString("A|%1|%2|%3\n").arg(niveau).arg(pourLcd(nomClient), pourLcd(ligne2));
    qDebug() << "Qt -> Arduino :" << msg.trimmed();

    if (!m_serial.isOpen())
        return false;
    m_serial.write(msg.toUtf8());
    return m_serial.waitForBytesWritten(1000);
}
