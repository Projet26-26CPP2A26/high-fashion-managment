#ifndef ARDUINO_H
#define ARDUINO_H

#include <QObject>
#include <QSerialPort>

// Demi-scénario OUTPUT : Qt -> Arduino  (« Tableau d'alerte retouches »)
//
//  Oracle (table mesures) --> Qt calcule l'évolution morphologique du client
//  Qt --"A|2|Amira T.|Poitrine -4.0cm\n"--> Arduino : écran LCD + drapeau (servo) + buzzer
//
// Format du message : A|niveau|ligne1|ligne2
//   niveau : 0 = aucune retouche, 1 = légère, 2 = importante
class ArduinoBridge : public QObject
{
    Q_OBJECT
public:
    explicit ArduinoBridge(QObject *parent = nullptr);
    bool isConnected() const { return m_serial.isOpen(); }

    // lit l'historique du client dans Oracle, calcule la retouche et l'envoie à l'Arduino
    bool envoyerAlerte(int clientId, const QString &nomClient);

private:
    QSerialPort m_serial;
};

#endif // ARDUINO_H
