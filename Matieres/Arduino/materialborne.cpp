#include "materialspage.h"
#include "badgelink.h"
#include "bornepage.h"
#include "stockreports.h"
#include "ui_materialspage.h"
#include "materialui.h"
#include <QTimer>
#include <cmath>

void MaterialsPage::connectArduino()
{
    if (A.is_connected() || !BadgeLink::instance().pause(true))
        return;
    arduinoData.clear();
    const int ret = A.connect_arduino();
    if (ret == 0)
        setArduinoState(true, QString("Arduino connecté : ") + A.getarduino_port_name());
    else if (ret == 1)
        setArduinoState(false, QString("Arduino : port occupé (") + A.getarduino_port_name() + ")");
    else {
        setArduinoState(false, QString("Arduino non connecté"));
        A.connect_simulator();
    }
}

void MaterialsPage::readArduino()
{
    arduinoData += A.read_from_arduino();
    int end;
    while ((end = arduinoData.indexOf('\n')) >= 0) {
        const QString message = QString::fromLatin1(arduinoData.left(end)).trimmed();
        arduinoData.remove(0, end + 1);
        if (message.isEmpty())
            continue;
        const QByteArray reply = arduinoAnswer(message);
        A.write_to_arduino(reply);
        borne->exchange(A.getserial()->isOpen() ? QString("USB") : QString("Wokwi"), message, reply);
    }
    if (arduinoData.size() > 100)
        arduinoData.clear();
}

QByteArray MaterialsPage::lcdLine(const QString &text) const
{
    const QString plain = text.normalized(QString::NormalizationForm_D);
    QString result;
    for (const QChar c : plain)
        if (c.unicode() >= 32 && c.unicode() < 127 && c != '|')
            result += c;
    return result.left(16).toLatin1();
}

QByteArray MaterialsPage::arduinoAnswer(const QString &message)
{
    const QString operation = message.left(1);
    const QStringList numbers = message.mid(1).split(':');
    const bool consult = operation == "C";
    if (!consult && operation != "E" && operation != "S")
        return "Message invalide||2\n";
    if (numbers.size() != (consult ? 1 : 2))
        return "Message invalide||2\n";
    bool idOk = false;
    const int id = numbers[0].toInt(&idOk);
    if (!idOk)
        return "Message invalide||2\n";

    Material m = repo.findMaterial(id);
    if (!repo.error().isEmpty())
        return "Serveur absent||2\n";
    if (m.id() == 0)
        return "ID introuvable|" + lcdLine("ID " + QString::number(id)) + "|2\n";

    if (!consult) {
        bool amountOk = false;
        const int amount = numbers[1].toInt(&amountOk);
        if (!amountOk)
            return "Message invalide||2\n";
        if (amount <= 0)
            return lcdLine(m.name()) + "|Quantite nulle|2\n";
        if (operation == "S" && amount > m.quantity())
            return lcdLine(m.name()) + "|" + lcdLine("Maximum: " + QString::number(m.quantity())) + "|2\n";
        if (!repo.changeQuantity(id, operation == "S" ? -amount : amount))
            return lcdLine(m.name()) + "|Operation refusee|2\n";
        m = repo.findMaterial(id);
        refresh();
        notify(QString("Borne Arduino : %1 de %2 %3 · %4")
                   .arg(operation == "S" ? "sortie" : "entrée", StockReports::quantity(amount), m.unit(), m.name()));
    }

    int decimals = 2;
    if (m.quantity() == std::floor(m.quantity()))
        decimals = 0;
    const QString stock = "Stock: " + QString::number(m.quantity(), 'f', decimals) + " " + m.unit();
    return lcdLine(m.name()) + "|" + lcdLine(stock) + "|" + (m.low() ? "1" : "0") + "\n";
}

void MaterialsPage::answerBorne(const QString &message)
{
    borne->receive(message, arduinoAnswer(message));
}

void MaterialsPage::arduinoError(QSerialPort::SerialPortError error)
{
    if (error == QSerialPort::ResourceError)
        QTimer::singleShot(0, this, &MaterialsPage::arduinoUnplugged);
}

void MaterialsPage::arduinoUnplugged()
{
    A.close_arduino();
    connectArduino();
}

void MaterialsPage::simulatorConnected()
{
    arduinoData.clear();
    setArduinoState(true, "Arduino simulé connecté (Wokwi)");
}

void MaterialsPage::simulatorDisconnected()
{
    arduinoData.clear();
    setArduinoState(false, "Arduino non connecté");
}
