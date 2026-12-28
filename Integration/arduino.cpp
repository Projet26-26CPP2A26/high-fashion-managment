#include "arduino.h"
#include <QHostAddress>

Arduino::~Arduino()
{
    close_arduino();
}

bool Arduino::isArduinoPort(const QSerialPortInfo &info)
{
    const QList<quint16> vendors = {0x2341, 0x2A03, 0x1A86, 0x0403};
    return info.portName() == QLatin1String("COM20") || vendors.contains(info.vendorIdentifier())
        || info.description().contains(QLatin1String("Arduino"), Qt::CaseInsensitive);
}

int Arduino::connect_arduino()
{
    arduino_port_name.clear();
    const QList<QSerialPortInfo> ports = QSerialPortInfo::availablePorts();
    for (const QSerialPortInfo &info : ports) {
        if (isArduinoPort(info)) {
            arduino_port_name = info.portName();
            break;
        }
    }
    if (arduino_port_name.isEmpty())
        return -1;
    buffer.clear();
    serial.setPortName(arduino_port_name);
    if (!serial.open(QSerialPort::ReadWrite))
        return 1;
    serial.setBaudRate(QSerialPort::Baud9600);
    serial.setDataBits(QSerialPort::Data8);
    serial.setParity(QSerialPort::NoParity);
    serial.setStopBits(QSerialPort::OneStop);
    serial.setFlowControl(QSerialPort::NoFlowControl);
    return 0;
}

int Arduino::close_arduino()
{
    simulator.abort();
    if (!serial.isOpen())
        return 1;
    serial.close();
    return 0;
}

void Arduino::connect_simulator()
{
    if (simulator.state() != QAbstractSocket::UnconnectedState)
        return;
    telnet.clear();
    simulator.connectToHost(QHostAddress(QHostAddress::LocalHost), simulator_port);
}

bool Arduino::is_connected() const
{
    return serial.isOpen() || simulator.state() == QAbstractSocket::ConnectedState;
}

QString Arduino::readLine()
{
    buffer += read_from_arduino();
    const int end = int(buffer.indexOf('\n'));
    if (end < 0)
        return QString();
    const QString line = QString::fromUtf8(buffer.left(end)).trimmed();
    buffer.remove(0, end + 1);
    return line;
}

QByteArray Arduino::read_from_arduino()
{
    if (serial.isOpen())
        return serial.readAll();
    QByteArray data;
    telnet += simulator.readAll();
    int i = 0;
    while (i < telnet.size()) {
        if (uchar(telnet[i]) != 0xFF) {
            data += telnet[i++];
            continue;
        }
        if (i + 1 >= telnet.size())
            break;
        const uchar command = uchar(telnet[i + 1]);
        if (command == 0xFA) {
            const int end = telnet.indexOf(QByteArray("\xFF\xF0", 2), i + 2);
            if (end < 0)
                break;
            i = end + 2;
        } else if (command >= 0xFB && command <= 0xFE) {
            if (i + 2 >= telnet.size())
                break;
            i += 3;
        } else {
            i += 2;
        }
    }
    telnet.remove(0, i);
    if (telnet.size() > 200)
        telnet.clear();
    return data;
}

void Arduino::write_to_arduino(const QByteArray &d)
{
    if (serial.isOpen())
        serial.write(d);
    else if (simulator.state() == QAbstractSocket::ConnectedState)
        simulator.write(d);
}
