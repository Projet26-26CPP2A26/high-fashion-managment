#pragma once
#include <QHash>
#include <QObject>
#include <QString>
#include <QVector>

// Badges et pointages au lecteur : le serveur décide, ce poste transmet et affiche.
class BadgeService : public QObject {
    Q_OBJECT
public:
    using QObject::QObject;
    static QString normalize(const QString &uid);
    static QString plain(const QString &text, int length);
    // Badge du responsable RH, vide s'il n'y en a pas.
    static QString admin();

    bool ready();
    QString error() const
    {
        return m_error;
    }
    QString receive(const QString &line);
    int employeeOf(const QString &uid);
    QString badgeOf(int employeeId);
    QHash<int, bool> holders();
    bool assign(const QString &uid, int employeeId);
    bool release(int employeeId);
    bool assignAdmin(const QString &uid);
    QString lastUid() const
    {
        return m_lastUid;
    }

signals:
    void scanned(int employeeId, bool arrival);
    void changed();

private:
    QString m_error, m_lastUid;
};
