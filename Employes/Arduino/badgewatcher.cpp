#include "badgewatcher.h"
#include "badgelink.h"
#include <QCoreApplication>
#include <QDir>
#include <QElapsedTimer>
#include <QLocalServer>
#include <QLocalSocket>
#include <QProcess>
#include <QSerialPort>
#include <QTimer>

class WatcherState {
public:
    static bool appRunning()
    {
        QLocalSocket socket;
        socket.connectToServer(QStringLiteral("AUREA_integration_app"));
        return socket.waitForConnected(150);
    }
};

int BadgeWatcher::run(const QStringList &forward)
{
    {
        QLocalSocket other;
        other.connectToServer(QStringLiteral("AUREA_integration_watch"));
        if (other.waitForConnected(150)) {
            return 0;
        }
    }
    QLocalServer::removeServer(QStringLiteral("AUREA_integration_watch"));
    QLocalServer server;
    server.listen(QStringLiteral("AUREA_integration_watch"));

    QSerialPort port;
    QByteArray buffer;
    QElapsedTimer pause;
    bool closing = false;
    QTimer timer;
    QObject::connect(&timer, &QTimer::timeout, [&] {
        if (closing || (pause.isValid() && pause.elapsed() < 15000)) {
            return;
        }
        if (WatcherState::appRunning()) {
            if (port.isOpen()) {
                port.close();
            }
            return;
        }
        if (port.isOpen()) {
            return;
        }
        const QString name = BadgeLink::arduinoPort();
        if (name.isEmpty()) {
            return;
        }
        buffer.clear();
        port.setPortName(name);
        port.setBaudRate(QSerialPort::Baud9600);
        port.open(QIODevice::ReadWrite);
    });
    QObject::connect(&port, &QSerialPort::errorOccurred, [&](QSerialPort::SerialPortError error) {
        if (error == QSerialPort::ResourceError) {
            port.close();
        }
    });
    QObject::connect(&port, &QSerialPort::readyRead, [&] {
        if (closing) {
            port.readAll();
            return;
        }
        buffer += port.readAll();
        int end;
        while ((end = int(buffer.indexOf('\n'))) >= 0) {
            const QString line = QString::fromLatin1(buffer.left(end)).trimmed();
            buffer.remove(0, end + 1);
            const int at = int(line.indexOf(QStringLiteral("BADGE:")));
            if (at < 0) {
                continue;
            }
            const QString uid = line.mid(at + 6).trimmed();
            port.write("\nOPEN;AUREA\n");
            port.flush();
            port.waitForBytesWritten(1000);
            buffer.clear();
            closing = true;
            pause.start();
            QTimer::singleShot(400, [&, uid] {
                port.close();
                closing = false;
                QProcess::startDetached(QCoreApplication::applicationFilePath(),
                    QStringList(forward) << QStringLiteral("--badge") << uid, QDir::currentPath());
            });
            return;
        }
        if (buffer.size() > 4096) {
            buffer.clear();
        }
    });
    timer.start(1500);
    return qApp->exec();
}
