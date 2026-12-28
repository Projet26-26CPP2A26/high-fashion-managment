#pragma once
#include "productionstore.h"
#include <QWidget>

class QComboBox;
class QLabel;
class QTableView;
class ProductionTaskModel;
class TaskProxy;

class TasksPage : public QWidget {
    Q_OBJECT
public:
    TasksPage(TaskStore *store, QWidget *parent = nullptr);
    void setTasks(const QVector<Task> &tasks);
    void setSearch(const QString &text);
    void setStateFilter(int index);
signals:
    void changed();

private:
    TaskStore *store;
    QVector<Task> tasks;
    ProductionTaskModel *model;
    TaskProxy *proxy;
    QTableView *view;
    QComboBox *stateBox, *prioBox;
    QLabel *count;
    void updateCount();
    void addTask();
    void editById(int id);
    void deleteById(int id);
    int selectedId() const;
    void exportPdf();
    QString reportHtml() const;
};
