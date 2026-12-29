#pragma once
#include <QObject>
#include <QSerialPort>
#include <QTcpSocket>
#include <functional>

class QTimer;

class BadgeLink : public QObject {
    Q_OBJECT
public:
    enum State { Off, Waiting, On, Error };

    static BadgeLink &instance();
    std::function<QString(const QString &)> receiver;
    State state() const
    {
        return m_state;
    }
    QString text() const
    {
        return m_text;
    }
    bool presence() const
    {
        return m_presence;
    }
    bool idle() const
    {
        return !m_serial.isOpen() && m_tcp.state() == QAbstractSocket::UnconnectedState;
    }
    bool connectSerial(const QString &port);
    void connectWokwi();
    void disconnectLink();
    void startAuto();
    bool pause(bool paused);
    void send(const QString &line);
    static QString arduinoPort();
    void sendWhenReady(const QString &line);

signals:
    void stateChanged();
    void answered(const QString &reply);
    void presenceChanged(bool nearby);

private:
    explicit BadgeLink(QObject *parent);
    void readNetwork();
    void flushPending();
    void process(QIODevice &device);
    void setState(State state, const QString &text);
    QSerialPort m_serial;
    QTcpSocket m_tcp;
    QByteArray m_buffer;
    int m_telnet = 0;
    State m_state = Off;
    QString m_text = QStringLiteral("Non connectée");
    QTimer *m_auto = nullptr;
    QString m_pending;
    qint64 m_pendingAt = 0;
    bool m_hello = false;
    bool m_presence = false;
    qint64 m_onAt = 0;
};
