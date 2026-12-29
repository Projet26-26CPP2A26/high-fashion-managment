#include "badgelink.h"
#include <QCoreApplication>
#include <QDateTime>
#include <QSerialPortInfo>
#include <QTimer>

BadgeLink &BadgeLink::instance()
{
    static BadgeLink *link = new BadgeLink(qApp);
    return *link;
}

BadgeLink::BadgeLink(QObject *parent)
    : QObject(parent)
{
    connect(&m_serial, &QSerialPort::readyRead, this, [this] {
        m_buffer += m_serial.readAll();
        process(m_serial);
    });
    connect(&m_serial, &QSerialPort::errorOccurred, this, [this](QSerialPort::SerialPortError error) {
        if (error != QSerialPort::ResourceError) {
            return;
        }
        m_serial.close();
        setState(Error, QStringLiteral("Carte débranchée"));
    });
    connect(&m_tcp, &QTcpSocket::readyRead, this, &BadgeLink::readNetwork);
    connect(&m_tcp, &QTcpSocket::connected, this, [this] {
        setState(On, QStringLiteral("Connectée à Wokwi"));
    });
    connect(&m_tcp, &QTcpSocket::errorOccurred, this, [this] {
        m_tcp.abort();
        setState(Error, QStringLiteral("Wokwi ne répond pas"));
    });
}

void BadgeLink::setState(State state, const QString &text)
{
    if (state == On && m_state != On) {
        m_onAt = QDateTime::currentMSecsSinceEpoch();
    }
    m_state = state;
    m_text = text;
    emit stateChanged();
}

bool BadgeLink::connectSerial(const QString &port)
{
    m_buffer.clear();
    m_hello = false;
    m_serial.setPortName(port);
    m_serial.setBaudRate(QSerialPort::Baud9600);
    if (!m_serial.open(QIODevice::ReadWrite)) {
        setState(Error, QStringLiteral("Connexion impossible : ") + m_serial.errorString());
        return false;
    }
    m_serial.setDataTerminalReady(true);
    setState(On, QStringLiteral("Connectée sur ") + port);
    return true;
}

void BadgeLink::connectWokwi()
{
    m_buffer.clear();
    m_hello = false;
    m_telnet = 0;
    setState(Waiting, QStringLiteral("Connexion à Wokwi…"));
    m_tcp.connectToHost(QStringLiteral("127.0.0.1"), 4000);
}

void BadgeLink::disconnectLink()
{
    if (m_presence) {
        m_presence = false;
        emit presenceChanged(false);
    }
    if (m_auto) {
        m_auto->stop();
    }
    m_serial.close();
    m_tcp.abort();
    setState(Off, QStringLiteral("Non connectée"));
}

void BadgeLink::startAuto()
{
    if (m_auto) {
        return;
    }
    m_auto = new QTimer(this);
    connect(m_auto, &QTimer::timeout, this, [this] {
        m_auto->setInterval(2000);
        if (!idle()) {
            return;
        }
        const QString port = arduinoPort();
        if (!port.isEmpty()) {
            connectSerial(port);
        } else if (qEnvironmentVariableIsSet("AUREA_WOKWI")) {
            connectWokwi();
        }
    });
    m_auto->start(300);
}

bool BadgeLink::pause(bool paused)
{
    if (!m_auto) {
        return true;
    }
    if (!paused) {
        m_auto->start(300);
        return true;
    }
    if (m_state == On && m_hello) {
        return false;
    }
    disconnectLink();
    return true;
}

void BadgeLink::sendWhenReady(const QString &line)
{
    const qint64 waited = QDateTime::currentMSecsSinceEpoch() - m_onAt;
    if (m_state == On && (m_hello || waited >= 2500)) {
        send(line);
        return;
    }
    m_pending = line;
    m_pendingAt = QDateTime::currentMSecsSinceEpoch();
    QTimer::singleShot(m_state == On ? int(2500 - waited) : 2500, this, &BadgeLink::flushPending);
}

void BadgeLink::flushPending()
{
    if (m_pending.isEmpty()) {
        return;
    }
    if (m_state != On) {
        if (QDateTime::currentMSecsSinceEpoch() - m_pendingAt < 30000) {
            QTimer::singleShot(1000, this, &BadgeLink::flushPending);
        } else {
            m_pending.clear();
        }
        return;
    }
    if (!m_hello && QDateTime::currentMSecsSinceEpoch() - m_onAt < 2500) {
        QTimer::singleShot(500, this, &BadgeLink::flushPending);
        return;
    }
    const QString line = m_pending;
    m_pending.clear();
    send(line);
}

QString BadgeLink::arduinoPort()
{
    const QList<QSerialPortInfo> ports = QSerialPortInfo::availablePorts();
    for (const QSerialPortInfo &info : ports) {
        const quint16 vendor = info.vendorIdentifier();
        if (vendor == 0x2341 || vendor == 0x2A03 || vendor == 0x1A86 || vendor == 0x0403
            || info.description().contains(QStringLiteral("Arduino"), Qt::CaseInsensitive)) {
            return info.portName();
        }
    }
    return QString();
}

void BadgeLink::send(const QString &line)
{
    const QByteArray data = '\n' + line.toLatin1() + '\n';
    if (m_serial.isOpen()) {
        m_serial.write(data);
    } else if (m_tcp.state() == QAbstractSocket::ConnectedState) {
        m_tcp.write(data);
    }
}

void BadgeLink::readNetwork()
{
    const QByteArray data = m_tcp.readAll();
    for (const char ch : data) {
        const uchar c = uchar(ch);
        if (m_telnet == 0) {
            if (c == 255) {
                m_telnet = 1;
            } else {
                m_buffer += ch;
            }
        } else if (m_telnet == 1) {
            m_telnet = c == 250 ? 3 : c >= 251 && c <= 254 ? 2 : 0;
        } else if (m_telnet == 2) {
            m_telnet = 0;
        } else if (m_telnet == 3) {
            if (c == 255) {
                m_telnet = 4;
            }
        } else {
            m_telnet = c == 240 ? 0 : 3;
        }
    }
    process(m_tcp);
}

void BadgeLink::process(QIODevice &device)
{
    if (m_buffer.size() > 4096) {
        m_buffer.clear();
    }
    int end;
    while ((end = int(m_buffer.indexOf('\n'))) >= 0) {
        const QString line = QString::fromLatin1(m_buffer.left(end)).trimmed();
        m_buffer.remove(0, end + 1);
        if (line.contains(QStringLiteral("PRES:"))) {
            const bool nearby = line.endsWith(QChar('1'));
            if (nearby != m_presence) {
                m_presence = nearby;
                emit presenceChanged(nearby);
            }
            continue;
        }
        if (line == "HELLO") {
            m_hello = true;
        }
        if (line == "HELLO" && !m_pending.isEmpty()) {
            if (QDateTime::currentMSecsSinceEpoch() - m_pendingAt < 30000) {
                device.write(m_pending.toLatin1() + '\n');
            }
            m_pending.clear();
            continue;
        }
        const int at = int(line.indexOf(QStringLiteral("BADGE:")));
        if (at < 0) {
            continue;
        }
        const QString reply = receiver ? receiver(line.mid(at)) : QStringLiteral("NO;Patientez");
        if (!reply.isEmpty()) {
            device.write('\n' + reply.toLatin1() + '\n');
        }
        emit answered(reply);
    }
}
