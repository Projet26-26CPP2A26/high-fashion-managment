#pragma once
#include "modulepage.h"
#include <QFrame>
#include <QVector>

class QPushButton;

class SectionBar : public QFrame {
    Q_OBJECT
public:
    explicit SectionBar(ModulePage *module, QWidget *parent = nullptr);

private:
    void select(int index);
    void count(int index, int value);
    ModulePage *m_module;
    QVector<QPushButton *> m_tabs;
};
