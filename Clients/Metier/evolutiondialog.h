#pragma once
#include "client.h"
#include <QDialog>

class QChartView;
class QTableWidget;

class EvolutionDialog : public QDialog {
public:
    EvolutionDialog(QWidget *parent, int clientId, const QString &nom, const Client::Evolution &evolution);

private:
    QTableWidget *tableau(const Client::Evolution &evolution) const;
    QChartView *courbe(int clientId) const;
};
