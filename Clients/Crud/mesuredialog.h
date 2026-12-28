#pragma once
#include "client.h"
#include <QDialog>

class QDateEdit;
class QDoubleSpinBox;

class MesureDialog : public QDialog {
public:
    MesureDialog(QWidget *parent, const Client::Mesure &mesure);
    Client::Mesure resultat() const;

private:
    Client::Mesure mesure;
    QDateEdit *date;
    QList<QDoubleSpinBox *> champs;
};
