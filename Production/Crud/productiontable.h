#pragma once
#include "productionstore.h"
#include <QAbstractTableModel>
#include <QSortFilterProxyModel>
#include <QStyledItemDelegate>
#include <functional>

class ProductionTaskModel : public QAbstractTableModel {
public:
    enum { TaskRole = Qt::UserRole + 1 };

    static QStringList headers();
    QVector<Task> rows;
    void setRows(const QVector<Task> &r);
    int rowCount(const QModelIndex &p = {}) const override;
    int columnCount(const QModelIndex &p = {}) const override;
    QVariant data(const QModelIndex &i, int role) const override;
};

class TaskProxy : public QSortFilterProxyModel {
public:
    using QSortFilterProxyModel::QSortFilterProxyModel;
    void setSearch(const QString &s);
    void setPriority(const QString &p);
    void setState(int s);
    QVariant headerData(int s, Qt::Orientation o, int role = Qt::DisplayRole) const override;
    void sort(int c, Qt::SortOrder o = Qt::AscendingOrder) override;

protected:
    bool filterAcceptsRow(int r, const QModelIndex &p) const override;

private:
    QString prio, search;
    int state = 0, sc = 0;
    Qt::SortOrder so = Qt::AscendingOrder;
};

class TaskDelegate : public QStyledItemDelegate {
public:
    using QStyledItemDelegate::QStyledItemDelegate;
    std::function<void(const QModelIndex &)> onEdit, onDelete;

    QSize sizeHint(const QStyleOptionViewItem &, const QModelIndex &) const override;

    static QRect editRect(const QRect &r);
    static QRect deleteRect(const QRect &r);

    void paint(QPainter *p, const QStyleOptionViewItem &o, const QModelIndex &ix) const override;

    bool editorEvent(QEvent *e, QAbstractItemModel *, const QStyleOptionViewItem &o, const QModelIndex &ix) override;
};
