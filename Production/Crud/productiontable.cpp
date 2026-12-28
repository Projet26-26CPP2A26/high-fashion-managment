#include "productiontable.h"
#include "productionui.h"
#include <QMouseEvent>
#include <QPainter>

QStringList ProductionTaskModel::headers()
{
    return {"Réf", "Commande", "Étape", "Employé", "Début", "Fin prévue", "Priorité", "Avancement", "Actions"};
}

void ProductionTaskModel::setRows(const QVector<Task> &r)
{
    beginResetModel();
    rows = r;
    endResetModel();
}

int ProductionTaskModel::rowCount(const QModelIndex &p) const
{
    return p.isValid() ? 0 : rows.size();
}

int ProductionTaskModel::columnCount(const QModelIndex &p) const
{
    return p.isValid() ? 0 : 9;
}

QVariant ProductionTaskModel::data(const QModelIndex &i, int role) const
{
    if (!i.isValid())
        return {};
    const Task &t = rows[i.row()];
    if (role == TaskRole)
        return QVariant::fromValue(t);
    if (role == Qt::UserRole) {
        switch (i.column()) {
        case 0:
            return t.id;
        case 1:
            return t.order;
        case 2:
            return t.step;
        case 3:
            return t.employeeLabel().isEmpty() ? QStringLiteral("\uFFFF") : t.employeeLabel();
        case 4:
            return qlonglong(t.start.toJulianDay());
        case 5:
            return qlonglong(t.end.toJulianDay());
        case 6:
            return t.priorityRank();
        case 7:
            return t.progress;
        }
    }
    return {};
}

void TaskProxy::setSearch(const QString &s)
{
    search = s.trimmed();
    invalidateFilter();
}

void TaskProxy::setPriority(const QString &p)
{
    prio = p;
    invalidateFilter();
}

void TaskProxy::setState(int s)
{
    state = s;
    invalidateFilter();
}

QVariant TaskProxy::headerData(int s, Qt::Orientation o, int role) const
{
    if (o == Qt::Horizontal && role == Qt::DisplayRole && s < ProductionTaskModel::headers().size()) {
        QString t = ProductionTaskModel::headers()[s];
        if (s == sc && s != 8)
            t += (so == Qt::AscendingOrder) ? "  ▴" : "  ▾";
        return t;
    }
    return QSortFilterProxyModel::headerData(s, o, role);
}

void TaskProxy::sort(int c, Qt::SortOrder o)
{
    if (c == 8)
        return;
    sc = c;
    so = o;
    QSortFilterProxyModel::sort(c, o);
    emit headerDataChanged(Qt::Horizontal, 0, columnCount() - 1);
}

bool TaskProxy::filterAcceptsRow(int r, const QModelIndex &p) const
{
    const Task t = sourceModel()->index(r, 0, p).data(ProductionTaskModel::TaskRole).value<Task>();
    if (!prio.isEmpty() && t.priority != prio)
        return false;
    if (state == 1 && !t.late())
        return false;
    if (state == 2 && t.done())
        return false;
    if (state == 3 && !t.done())
        return false;
    if (search.isEmpty())
        return true;
    const QString hay = QStringList{t.ref(),
                                    t.orderRef(),
                                    t.step,
                                    t.employeeLabel(),
                                    t.employeeRef(),
                                    ProductionUi::fmt(t.start),
                                    ProductionUi::fmt(t.end),
                                    t.priority,
                                    QString::number(t.progress) + " %"}
                            .join(' ');
    return hay.contains(search, Qt::CaseInsensitive);
}

QSize TaskDelegate::sizeHint(const QStyleOptionViewItem &, const QModelIndex &) const
{
    return {100, 60};
}

QRect TaskDelegate::editRect(const QRect &r)
{
    return QRect(r.left() + 4, r.center().y() - 15, 70, 30);
}

QRect TaskDelegate::deleteRect(const QRect &r)
{
    return QRect(editRect(r).right() + 6, r.center().y() - 15, 84, 30);
}

void TaskDelegate::paint(QPainter *p, const QStyleOptionViewItem &o, const QModelIndex &ix) const
{
    const Task t = ix.data(ProductionTaskModel::TaskRole).value<Task>();
    p->save();
    p->setRenderHint(QPainter::Antialiasing);
    if (o.state & QStyle::State_Selected)
        p->fillRect(o.rect, QColor(201, 178, 124, 36));
    else if (o.state & QStyle::State_MouseOver)
        p->fillRect(o.rect, QColor(255, 255, 255, 8));
    p->setPen(QColor("#2f2f33"));
    p->drawLine(o.rect.bottomLeft(), o.rect.bottomRight());

    QRect r = o.rect.adjusted(10, 0, -6, 0);
    QFont f = o.font;
    QColor col = Kit::text;
    QString txt;
    Qt::Alignment al = Qt::AlignVCenter | Qt::AlignLeft;

    switch (ix.column()) {
    case 0:
        txt = t.ref();
        col = Kit::muted;
        f.setPointSizeF(9);
        break;
    case 1:
        txt = t.orderRef();
        break;
    case 2:
        txt = t.step;
        f.setWeight(QFont::DemiBold);
        f.setPointSizeF(10.5);
        break;
    case 3: {
        if (t.employeeLabel().isEmpty()) {
            txt = "Non assigné";
            col = Kit::muted;
            f.setItalic(true);
            break;
        }
        const QRectF av(r.left(), r.center().y() - 13, 26, 26);
        p->setPen(Qt::NoPen);
        p->setBrush(QColor("#3a3427"));
        p->drawEllipse(av);
        QFont af = f;
        af.setPointSizeF(8);
        af.setWeight(QFont::DemiBold);
        p->setFont(af);
        p->setPen(Kit::gold);
        p->drawText(av, Qt::AlignCenter,
                    t.employeeName.isEmpty() ? QStringLiteral("–") : ProductionUi::initialsOf(t.employeeName));
        r.setLeft(r.left() + 36);
        txt = t.employeeLabel();
        if (!t.employeeAvailable) {
            col = Kit::warn;
            txt += "  ·  indisponible";
        }
        break;
    }
    case 4:
        txt = ProductionUi::fmt(t.start);
        break;
    case 5:
        txt = ProductionUi::fmt(t.end);
        if (t.late())
            col = Kit::crit;
        break;
    case 6:
        p->setPen(Qt::NoPen);
        p->setBrush(ProductionUi::prioColor(t.priority));
        p->drawEllipse(QPointF(r.left() + 4, r.center().y()), 4, 4);
        r.setLeft(r.left() + 18);
        txt = t.priority;
        break;
    case 7: {
        const QRect track(r.left(), r.center().y() - 3, r.width() - 48, 6);
        p->setPen(Qt::NoPen);
        p->setBrush(Kit::track);
        p->drawRoundedRect(track, 3, 3);
        QRect fill = track;
        fill.setWidth(track.width() * t.progress / 100);
        QLinearGradient g(fill.topLeft(), fill.topRight());
        if (t.done()) {
            g.setColorAt(0, Kit::ok);
            g.setColorAt(1, Kit::ok);
        } else {
            g.setColorAt(0, QColor("#c9b27c"));
            g.setColorAt(1, QColor("#e9d8a8"));
        }
        p->setBrush(g);
        if (t.progress > 0)
            p->drawRoundedRect(fill, 3, 3);
        txt = QString::number(t.progress) + " %";
        r = QRect(r.right() - 42, r.top(), 42, r.height());
        al = Qt::AlignVCenter | Qt::AlignRight;
        break;
    }
    case 8: {
        QFont bf = f;
        bf.setPointSizeF(9);
        bf.setWeight(QFont::DemiBold);
        p->setFont(bf);
        const QRect e = editRect(o.rect), d = deleteRect(o.rect);
        p->setPen(QColor("#3a3a3f"));
        p->setBrush(QColor("#2a2a2d"));
        p->drawRoundedRect(e, 8, 8);
        p->setPen(Kit::text);
        p->drawText(e, Qt::AlignCenter, QStringLiteral("Modifier"));
        p->setPen(QColor("#5e3d44"));
        p->setBrush(QColor("#3a2a2e"));
        p->drawRoundedRect(d, 8, 8);
        p->setPen(Kit::crit);
        p->drawText(d, Qt::AlignCenter, QStringLiteral("Supprimer"));
        p->restore();
        return;
    }
    }
    p->setFont(f);
    p->setPen(col);
    p->drawText(r, al, p->fontMetrics().elidedText(txt, Qt::ElideRight, r.width()));
    p->restore();
}

bool TaskDelegate::editorEvent(QEvent *e, QAbstractItemModel *, const QStyleOptionViewItem &o, const QModelIndex &ix)
{
    if (ix.column() == 8 && e->type() == QEvent::MouseButtonRelease) {
        auto *me = static_cast<QMouseEvent *>(e);
        if (me->button() == Qt::LeftButton) {
            const QPoint pt = me->position().toPoint();
            if (editRect(o.rect).contains(pt)) {
                if (onEdit)
                    onEdit(ix);
                return true;
            }
            if (deleteRect(o.rect).contains(pt)) {
                if (onDelete)
                    onDelete(ix);
                return true;
            }
        }
    }
    return false;
}
