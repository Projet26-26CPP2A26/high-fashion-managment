#pragma once
#include "productionstore.h"
#include <QDialog>

class QComboBox;
class QDateEdit;
class QLabel;
class QSpinBox;

class TaskDialog : public QDialog {
public:
    TaskDialog(QWidget *parent, const QString &title, const Task &t, const QVector<Person> &staff,
               const QVector<Task> &all, const QVector<OrderInfo> &orderList);
    Task result() const;
    void accept() override;

private:
    Task original;
    QVector<Person> people;
    QVector<Task> tasks;
    QVector<OrderInfo> orderInfos;
    QSpinBox *progress;
    QComboBox *step, *prio, *emp, *orderBox;
    QDateEdit *start, *end;
    QLabel *hint;

    void suggestEmployee();
};
