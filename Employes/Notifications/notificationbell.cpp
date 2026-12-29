#include "notificationbell.h"
#include "UiAnimations.h"
#include "api.h"
#include "appels.h"
#include "horloge.h"
#include <QListWidget>
#include <QPainterPath>
#include <QVBoxLayout>

NotificationBell::NotificationBell(QWidget *parent)
    : QPushButton(parent)
{
    setObjectName("notificationBell");
    setFixedSize(46, 40);
    setCursor(Qt::PointingHandCursor);
    setToolTip(QStringLiteral("Notifications"));
    setAccessibleName(QStringLiteral("Notifications"));
    m_popup = new QFrame(this, Qt::Popup | Qt::FramelessWindowHint);
    m_popup->setObjectName("notificationPopup");
    m_popup->setStyleSheet("QFrame#notificationPopup{background:#232326;border:1px solid #c9b27c;}"
                           "QListWidget{background:transparent;border:none;outline:none;}"
                           "QListWidget::item{border-bottom:1px solid #323236;padding:10px;color:#b9b4a8;}"
                           "QListWidget::item:hover{background:#2e2e32;color:white;}");
    m_popup->setFixedSize(400, 420);
    auto *box = new QVBoxLayout(m_popup);
    box->setContentsMargins(8, 8, 8, 8);
    m_list = new QListWidget;
    m_list->setWordWrap(true);
    m_list->setHorizontalScrollBarPolicy(Qt::ScrollBarAlwaysOff);
    m_list->setVerticalScrollMode(QAbstractItemView::ScrollPerPixel);
    box->addWidget(m_list);
    connect(this, &QPushButton::clicked, this, &NotificationBell::showList);
    connect(m_list, &QListWidget::itemClicked, this, [this](QListWidgetItem *item) {
        m_popup->hide();
        emit opened(item->data(Qt::UserRole).toString());
    });
    connect(&Api::instance(), &Api::notification, this, [this](const QJsonObject &n) {
        Fx::toast(window(), n.value("titre").toString() + QStringLiteral(" · ") + n.value("texte").toString());
    });
    connect(&Api::instance(), &Api::change, this, [this](const QSet<QString> &subjects) {
        if (subjects.contains("notifications")) {
            reload();
        }
    });
    reload();
}

void NotificationBell::reload()
{
    QString error;
    const QJsonArray list = Appels::liste("notifications.liste", {"notifications"}, &error);
    if (!error.isEmpty()) {
        return;
    }
    m_unread = 0;
    m_list->clear();
    for (const QJsonValue &v : list) {
        const bool read = v["lue"].toBool();
        m_unread += !read;
        const QDateTime at = QDateTime::fromString(v["le"].toString(), Qt::ISODate);
        auto *item = new QListWidgetItem(QStringLiteral("%1 · %2\n%3")
                                             .arg(v["titre"].toString(),
                                                 at.toString(at.date() == Horloge::aujourdhui() ? "HH:mm" : "dd/MM HH:mm"),
                                                 v["texte"].toString()),
            m_list);
        item->setData(Qt::UserRole, v["sujet"].toString());
        if (!read) {
            item->setForeground(QColor("#f7ecd0"));
        }
    }
    if (list.isEmpty()) {
        auto *item = new QListWidgetItem(QStringLiteral("Aucune notification."), m_list);
        item->setFlags(Qt::NoItemFlags);
    }
    update();
}

void NotificationBell::showList()
{
    reload();
    m_popup->move(mapToGlobal(QPoint(width() - m_popup->width(), height() + 6)));
    m_popup->show();
    if (m_unread) {
        Api::instance().appelerAsync("notifications.lues", {}, this, [this](const Reponse &r) {
            if (r.ok) {
                m_unread = 0;
                update();
            }
        });
    }
}

void NotificationBell::paintEvent(QPaintEvent *event)
{
    QPushButton::paintEvent(event);
    QPainter p(this);
    p.setRenderHint(QPainter::Antialiasing);
    p.translate(width() / 2.0, height() / 2.0);
    p.setPen(QPen(QColor(underMouse() ? "#fff7e0" : "#e2cf9f"), 1.7, Qt::SolidLine, Qt::RoundCap, Qt::RoundJoin));
    QPainterPath bell;
    bell.moveTo(-7.5, 5);
    bell.cubicTo(-5, 2.5, -5.5, -1, -5.2, -3);
    bell.cubicTo(-4.6, -9.5, 4.6, -9.5, 5.2, -3);
    bell.cubicTo(5.5, -1, 5, 2.5, 7.5, 5);
    bell.closeSubpath();
    p.drawPath(bell);
    p.drawArc(QRectF(-2.6, 5.4, 5.2, 4.4), 200 * 16, 140 * 16);
    if (m_unread) {
        const QString text = m_unread > 99 ? QStringLiteral("99+") : QString::number(m_unread);
        QFont font = p.font();
        font.setPixelSize(10);
        font.setBold(true);
        p.setFont(font);
        const double w = std::max(16.0, p.fontMetrics().horizontalAdvance(text) + 8.0);
        const QRectF dot(22 - w, -18, w, 16);
        p.setPen(Qt::NoPen);
        p.setBrush(QColor("#c25b5b"));
        p.drawRoundedRect(dot, 8, 8);
        p.setPen(Qt::white);
        p.drawText(dot, Qt::AlignCenter, text);
    }
}
