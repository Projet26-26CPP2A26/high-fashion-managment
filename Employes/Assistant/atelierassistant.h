#pragma once
#include <QDate>
#include <QJsonArray>
#include <QJsonObject>
#include <QString>
#include <QStringList>
#include <QVector>
#include <functional>

class AtelierAssistant {
public:
    using Run = std::function<bool(QString &)>;
    using Card = std::function<void(const QString &, const QString &, const Run &)>;

    explicit AtelierAssistant(const Card &card);
    static QJsonArray tools();
    static bool handles(const QString &name);
    QString propose(const QString &name, const QJsonObject &args);
    static QString data();
    static QVector<QStringList> issues();

private:
    class Target {
    public:
        int id = 0;
        QString reference, label;
    };

    static QString find(const QString &wanted, const QVector<Target> &list, const QString &kind, Target &out);
    static QVector<Target> clients();
    static QVector<Target> orders();
    static QVector<Target> materials();
    static QVector<Target> tasks();
    static QVector<Target> employees();
    static QString clientData();
    static QString orderData();
    static QString materialData();
    static QString productionData();
    static QString text(const QJsonObject &args, const char *key);
    static double numeric(const QJsonObject &args, const char *key);
    static QString bold(const QString &value);
    static QString choose(const QString &wanted, const QStringList &allowed);
    static bool readDate(const QJsonObject &args, const char *key, QDate &date, QString &problem);
    static QString amount(double value);

    QString clientAction(const QString &name, const QJsonObject &args);
    QString measureAction(const QJsonObject &args);
    QString orderAction(const QString &name, const QJsonObject &args);
    QString materialAction(const QString &name, const QJsonObject &args);
    QString stockAction(const QJsonObject &args);
    QString productionAction(const QString &name, const QJsonObject &args);

    Card m_card;
};
