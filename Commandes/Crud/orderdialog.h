#pragma once
#include "order.h"

class QWidget;

class OrderDialog {
public:
    static bool ouvrir(QWidget *parent, const QString &title, AtelierOrder &c, const QVector<AtelierClient> &clients);
    static int nouveauClient(QWidget *parent, const QVector<AtelierClient> &existants, QString *nomOut);
};
