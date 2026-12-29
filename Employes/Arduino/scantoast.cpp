#include "scantoast.h"
#include "badgelink.h"
#include "logindialog.h"
#include "sound.h"
#include <QApplication>
#include <QGuiApplication>
#include <QPainter>
#include <QPainterPath>
#include <QScreen>
#include <QTimer>
#include <QVariantAnimation>

ScanToast::ScanToast()
    : QWidget(nullptr, Qt::ToolTip | Qt::FramelessWindowHint | Qt::WindowStaysOnTopHint)
{
    setAttribute(Qt::WA_TranslucentBackground);
    setAttribute(Qt::WA_ShowWithoutActivating);
    setFixedSize(360, 96);
    m_hide = new QTimer(this);
    m_hide->setSingleShot(true);
    m_fade = new QVariantAnimation(this);
    m_fade->setDuration(260);
    m_fade->setEasingCurve(QEasingCurve::OutCubic);
    connect(m_fade, &QVariantAnimation::valueChanged, this, [this](const QVariant &v) {
        setWindowOpacity(v.toDouble());
    });
    connect(m_fade, &QVariantAnimation::finished, this, [this] {
        if (m_fade->endValue().toDouble() == 0.0) {
            hide();
        }
    });
    connect(m_hide, &QTimer::timeout, this, [this] {
        m_fade->stop();
        m_fade->setStartValue(windowOpacity());
        m_fade->setEndValue(0.0);
        m_fade->start();
    });
}

void ScanToast::install()
{
    static ScanToast *toast = new ScanToast;
    QObject::connect(&BadgeLink::instance(), &BadgeLink::answered, toast, [](const QString &reply) {
        if (reply.isEmpty() || qobject_cast<LoginDialog *>(QApplication::activeWindow())) {
            return;
        }
        toast->showReply(reply);
    });
}

void ScanToast::showReply(const QString &reply)
{
    const QString type = reply.section(';', 0, 0), name = reply.section(';', 1, 1), info = reply.section(';', 2, 2);
    QString sound = QStringLiteral("refus");
    if (type == "IN") {
        m_accent = QColor(127, 192, 138);
        m_title = QStringLiteral("Accès autorisé");
        m_name = name;
        m_info = QStringLiteral("Arrivée à ") + info;
        sound = QStringLiteral("arrivee");
    } else if (type == "OUT") {
        m_accent = QColor(226, 207, 159);
        m_title = QStringLiteral("À bientôt");
        m_name = name;
        m_info = QStringLiteral("Travail ") + info;
        sound = QStringLiteral("depart");
    } else if (type == "WAIT") {
        m_accent = QColor(224, 164, 88);
        m_title = QStringLiteral("Déjà enregistré");
        m_name = name;
        m_info = QStringLiteral("Déjà pointé");
        sound = QStringLiteral("deja");
    } else if (type == "INSCRIT") {
        m_accent = QColor(127, 192, 138);
        m_title = QStringLiteral("Badge programmé");
        m_name = name;
        m_info = QStringLiteral("Carte prête");
        sound = QStringLiteral("arrivee");
    } else if (type == "LU") {
        m_accent = QColor(127, 192, 138);
        m_title = QStringLiteral("Badge lu");
        m_name = name;
        m_info = QStringLiteral("Détails sur la page Badges");
        sound = QStringLiteral("arrivee");
    } else if (type == "VIDE") {
        m_accent = QColor(226, 207, 159);
        m_title = QStringLiteral("Badge formaté");
        m_name = QStringLiteral("Carte vide");
        m_info = QStringLiteral("Prête à associer");
        sound = QStringLiteral("depart");
    } else if (type == "NO") {
        m_accent = QColor(217, 100, 90);
        m_title = QStringLiteral("Accès refusé");
        m_name = name.isEmpty() ? QStringLiteral("Badge inconnu") : name;
        m_info = QStringLiteral("Voir l'accueil");
    } else {
        m_accent = QColor(217, 100, 90);
        m_title = QStringLiteral("Base hors ligne");
        m_name = QStringLiteral("Erreur");
        m_info = QStringLiteral("Réessayez");
    }
    Sound::play(sound);
    QScreen *screen = QGuiApplication::primaryScreen();
    if (QWidget *active = QApplication::activeWindow()) {
        screen = active->screen();
    }
    const QRect area = screen->availableGeometry();
    move(area.right() - width() - 24, area.bottom() - height() - 24);
    update();
    if (!isVisible()) {
        setWindowOpacity(0.0);
        show();
    }
    raise();
    m_fade->stop();
    m_fade->setStartValue(windowOpacity());
    m_fade->setEndValue(1.0);
    m_fade->start();
    m_hide->start(3500);
}

void ScanToast::paintEvent(QPaintEvent *)
{
    QPainter p(this);
    p.setRenderHint(QPainter::Antialiasing);
    const QRectF box = QRectF(rect()).adjusted(1, 1, -1, -1);
    QPainterPath path;
    path.addRoundedRect(box, 14, 14);
    p.fillPath(path, QColor(35, 35, 38, 245));
    p.setPen(QPen(m_accent, 1.5));
    p.drawPath(path);
    p.setPen(Qt::NoPen);
    p.setBrush(m_accent);
    p.drawEllipse(QPointF(44, height() / 2.0), 20, 20);
    p.setPen(QColor(35, 35, 38));
    QFont mark = font();
    mark.setPixelSize(22);
    mark.setBold(true);
    p.setFont(mark);
    const bool ok = m_accent != QColor(217, 100, 90);
    p.drawText(QRectF(24, height() / 2.0 - 20, 40, 40), Qt::AlignCenter, ok ? QStringLiteral("✓") : QStringLiteral("✕"));
    QFont small = font();
    small.setPixelSize(12);
    small.setBold(true);
    p.setFont(small);
    p.setPen(m_accent);
    p.drawText(QRectF(80, 14, width() - 96, 18), Qt::AlignLeft | Qt::AlignVCenter, m_title.toUpper());
    QFont big = font();
    big.setPixelSize(20);
    big.setBold(true);
    p.setFont(big);
    p.setPen(QColor(243, 240, 234));
    p.drawText(QRectF(80, 34, width() - 96, 26), Qt::AlignLeft | Qt::AlignVCenter,
        p.fontMetrics().elidedText(m_name, Qt::ElideRight, width() - 96));
    small.setBold(false);
    p.setFont(small);
    p.setPen(QColor(143, 140, 134));
    p.drawText(QRectF(80, 62, width() - 96, 18), Qt::AlignLeft | Qt::AlignVCenter, m_info);
}
