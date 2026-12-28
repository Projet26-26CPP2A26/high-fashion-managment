#pragma once
#include <QByteArray>
#include <QString>

class AlerteRetouche {
public:
    static QByteArray message(int clientId, const QString &nom);

private:
    static QString pourLcd(const QString &texte);
};
