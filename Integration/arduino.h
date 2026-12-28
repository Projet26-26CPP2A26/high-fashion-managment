#pragma once
#include <QByteArray>
#include <QSerialPort>
#include <QSerialPortInfo>
#include <QString>
#include <QTcpSocket>

class Arduino {
public:
    ~Arduino();
    int connect_arduino();
    int close_arduino();
    void connect_simulator();
    bool is_connected() const;
    void write_to_arduino(const QByteArray &d);
    QByteArray read_from_arduino();
    QString readLine();
    QString getarduino_port_name() const
    {
        return arduino_port_name;
    }
    QSerialPort *getserial()
    {
        return &serial;
    }
    QTcpSocket *getsimulator()
    {
        return &simulator;
    }

private:
    static bool isArduinoPort(const QSerialPortInfo &info);

    static const quint16 simulator_port = 47110;
    QSerialPort serial;
    QTcpSocket simulator;
    QByteArray telnet, buffer;
    QString arduino_port_name;
};
