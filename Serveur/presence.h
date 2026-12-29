#pragma once
#include <QHash>
#include <QObject>
#include <QSet>

class Presence : public QObject {
    Q_OBJECT
public:
    using QObject::QObject;
    QSet<int> employes() const;
    bool enLigne(int employe) const;
    void arrivee(int employe);
    void depart(int employe);

signals:
    void change(int employe, bool enLigne);

private:
    QHash<int, int> m_connexions;
};
