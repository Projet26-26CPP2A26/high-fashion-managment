#pragma once
#include <QList>
#include <QObject>
#include <functional>

class Suite {
public:
    using Fabrique = std::function<QObject *()>;
    static QList<Fabrique> &toutes()
    {
        static QList<Fabrique> liste;
        return liste;
    }
    explicit Suite(Fabrique fabrique)
    {
        toutes().append(std::move(fabrique));
    }
};

#define SUITE(Classe)                                                                                                  \
    static const Suite enregistrement_##Classe([]() -> QObject * {                                                     \
        return new Classe;                                                                                             \
    });
