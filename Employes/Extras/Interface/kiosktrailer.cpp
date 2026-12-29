#include "kiosktrailer.h"
#include "UiAnimations.h"
#include <QDateTime>
#include <QLinearGradient>
#include <QLocale>
#include <QPainter>
#include <QPainterPath>
#include <QTimer>
#include <QtMath>
#include <algorithm>
#include <cmath>

class TrailerStyle {
public:
    static inline const QColor Gold{226, 207, 159};
    static inline const QColor Deep{201, 178, 124};
    static inline const QColor Soft{143, 140, 134};
    static inline const QColor Ink{243, 240, 234};
    static inline const QColor Card{35, 35, 38};
    static inline const double Scene = 5.6;
    static inline const double Fade = 0.8;
    static inline const int Scenes = 5;

    static double clamp01(double v)
    {
        return std::clamp(v, 0.0, 1.0);
    }

    static double easeOut(double v)
    {
        const double x = 1.0 - clamp01(v);
        return 1.0 - x * x * x;
    }

    static double easeInOut(double v)
    {
        v = clamp01(v);
        return v < 0.5 ? 4 * v * v * v : 1 - std::pow(-2 * v + 2, 3) / 2;
    }

    static QColor alpha(QColor c, double a)
    {
        c.setAlphaF(clamp01(a));
        return c;
    }

    static QFont serif(int size, bool italic = false)
    {
        QFont f(QStringLiteral("Cormorant Garamond"));
        f.setPixelSize(size);
        f.setItalic(italic);
        f.setWeight(QFont::DemiBold);
        return f;
    }

    static QFont sans(int size, bool bold = false, double spacing = 0)
    {
        QFont f(QStringLiteral("Inter"));
        f.setPixelSize(size);
        f.setWeight(bold ? QFont::DemiBold : QFont::Normal);
        if (spacing > 0) {
            f.setLetterSpacing(QFont::AbsoluteSpacing, spacing);
        }
        return f;
    }
};

KioskTrailer::KioskTrailer(QWidget *parent)
    : QWidget(parent)
    , m_timer(new QTimer(this))
{
    setCursor(Qt::PointingHandCursor);
    setMinimumHeight(320);
    connect(m_timer, &QTimer::timeout, this, qOverload<>(&QWidget::update));
    m_clock.start();
}

void KioskTrailer::showEvent(QShowEvent *event)
{
    QWidget::showEvent(event);
    m_timer->start(Fx::ambientInterval(this));
}

void KioskTrailer::hideEvent(QHideEvent *event)
{
    QWidget::hideEvent(event);
    m_timer->stop();
}

void KioskTrailer::mousePressEvent(QMouseEvent *event)
{
    QWidget::mousePressEvent(event);
    if (woken) {
        woken();
    }
}

void KioskTrailer::paintEvent(QPaintEvent *)
{
    QPainter p(this);
    p.setRenderHint(QPainter::Antialiasing);
    p.setRenderHint(QPainter::TextAntialiasing);
    p.setRenderHint(QPainter::SmoothPixmapTransform);
    const double t = m_clock.elapsed() / 1000.0;
    const int scene = int(t / TrailerStyle::Scene) % TrailerStyle::Scenes;
    const double local = std::fmod(t, TrailerStyle::Scene);
    const double u = local / TrailerStyle::Scene;
    const double fade = std::min(TrailerStyle::clamp01(local / TrailerStyle::Fade), TrailerStyle::clamp01((TrailerStyle::Scene - local) / TrailerStyle::Fade));
    p.save();
    p.setOpacity(fade);
    switch (scene) {
    case 0:
        logoScene(p, u);
        break;
    case 1:
        needleScene(p, u, t);
        break;
    case 2:
        scissorsScene(p, u, t);
        break;
    case 3:
        fabricScene(p, u, t);
        break;
    default:
        clockScene(p, u);
        break;
    }
    p.restore();
}

void KioskTrailer::caption(QPainter &p, const QString &title, const QString &sub, double u, double y)
{
    const double in = TrailerStyle::easeOut((u - 0.12) / 0.25);
    p.setFont(TrailerStyle::serif(30, true));
    p.setPen(TrailerStyle::alpha(TrailerStyle::Ink, in));
    p.drawText(QRectF(0, y + (1 - in) * 10, width(), 40), Qt::AlignCenter, title);
    const double late = TrailerStyle::easeOut((u - 0.25) / 0.25);
    p.setFont(TrailerStyle::sans(11, true, 2.4));
    p.setPen(TrailerStyle::alpha(TrailerStyle::Soft, late));
    p.drawText(QRectF(0, y + 42 + (1 - late) * 8, width(), 20), Qt::AlignCenter, sub.toUpper());
}

void KioskTrailer::logoScene(QPainter &p, double u)
{
    const QPointF c(width() / 2.0, height() * 0.34);
    const double ring = TrailerStyle::easeInOut(u / 0.35);
    p.setPen(QPen(TrailerStyle::Gold, 2.2, Qt::SolidLine, Qt::RoundCap));
    p.setBrush(Qt::NoBrush);
    p.drawArc(QRectF(c.x() - 64, c.y() - 64, 128, 128), 90 * 16, int(-360 * 16 * ring));
    p.setPen(QPen(TrailerStyle::alpha(TrailerStyle::Gold, 0.35 * ring), 1.0));
    p.drawArc(QRectF(c.x() - 78, c.y() - 78, 156, 156), 270 * 16, int(-300 * 16 * ring));

    const QPointF top(c.x(), c.y() - 40), left(c.x() - 28, c.y() + 38), right(c.x() + 28, c.y() + 38);
    const double a = TrailerStyle::easeOut((u - 0.18) / 0.2), b = TrailerStyle::easeOut((u - 0.28) / 0.2), bar = TrailerStyle::easeOut((u - 0.38) / 0.15);
    p.setPen(QPen(TrailerStyle::Gold, 4.2, Qt::SolidLine, Qt::RoundCap));
    p.drawLine(top, top + (left - top) * a);
    p.drawLine(top, top + (right - top) * b);
    const QPointF l = top + (left - top) * 0.62, r = top + (right - top) * 0.62;
    p.setPen(QPen(QColor(181, 72, 72), 1.6, Qt::SolidLine, Qt::RoundCap));
    p.drawLine(l - QPointF(8, 0), l - QPointF(8, 0) + (r - l + QPointF(16, 0)) * bar);

    const QString word = QStringLiteral("AUREA");
    p.setFont(TrailerStyle::serif(44));
    const QFontMetricsF fm(p.font());
    const double spacing = 10 + 18 * (1 - TrailerStyle::easeOut((u - 0.45) / 0.35));
    double total = 0;
    for (const QChar ch : word) {
        total += fm.horizontalAdvance(ch) + spacing;
    }
    total -= spacing;
    double x = width() / 2.0 - total / 2.0;
    for (int i = 0; i < word.size(); ++i) {
        const double v = TrailerStyle::easeOut((u - 0.45 - i * 0.05) / 0.2);
        p.setPen(TrailerStyle::alpha(TrailerStyle::Gold, v));
        p.drawText(QPointF(x, c.y() + 132 - (1 - v) * 12), QString(word.at(i)));
        x += fm.horizontalAdvance(word.at(i)) + spacing;
    }
    const double sub = TrailerStyle::easeOut((u - 0.7) / 0.2);
    p.setFont(TrailerStyle::sans(11, true, 3.0));
    p.setPen(TrailerStyle::alpha(TrailerStyle::Soft, sub));
    p.drawText(QRectF(0, c.y() + 148, width(), 20), Qt::AlignCenter, QStringLiteral("ATELIER HAUTE COUTURE"));
}

void KioskTrailer::needleScene(QPainter &p, double u, double t)
{
    QPainterPath thread;
    const double w = width(), y0 = height() * 0.42;
    thread.moveTo(-20, y0);
    for (int i = 1; i <= 60; ++i) {
        const double x = -20 + (w + 40) * i / 60.0;
        thread.lineTo(x, y0 + 34 * std::sin(i / 60.0 * 2 * M_PI * 1.5 + 0.6));
    }
    const double progress = TrailerStyle::easeInOut(u / 0.85);
    QPainterPath drawn;
    const int steps = std::max(2, int(progress * 160));
    for (int i = 0; i <= steps; ++i) {
        const QPointF pt = thread.pointAtPercent(progress * i / steps);
        if (i == 0) {
            drawn.moveTo(pt);
        } else {
            drawn.lineTo(pt);
        }
    }
    QPen threadPen(TrailerStyle::Deep, 2.0, Qt::SolidLine, Qt::RoundCap);
    p.setPen(threadPen);
    p.setBrush(Qt::NoBrush);
    p.drawPath(drawn);
    p.setPen(QPen(TrailerStyle::alpha(TrailerStyle::Gold, 0.18), 1.0, Qt::DashLine));
    p.drawPath(thread);

    const double head = std::clamp(progress, 0.001, 0.999);
    const QPointF tip = thread.pointAtPercent(head);
    const double angle = -thread.angleAtPercent(head);
    p.save();
    p.translate(tip);
    p.rotate(angle);
    QPainterPath needle;
    needle.moveTo(14, 0);
    needle.lineTo(-46, -2.6);
    needle.quadTo(-52, 0, -46, 2.6);
    needle.closeSubpath();
    QLinearGradient steel(QPointF(-50, -3), QPointF(-50, 3));
    steel.setColorAt(0, QColor(240, 236, 226));
    steel.setColorAt(1, QColor(150, 146, 138));
    p.setPen(Qt::NoPen);
    p.setBrush(steel);
    p.drawPath(needle);
    p.setBrush(TrailerStyle::Card);
    p.drawEllipse(QRectF(-44, -1.1, 7, 2.2));
    p.restore();

    for (int i = 0; i < 6; ++i) {
        const double s = std::fmod(t * 0.7 + i * 0.37, 1.0);
        const QPointF spark = thread.pointAtPercent(std::max(0.0, head - 0.02 - s * 0.12));
        p.setPen(Qt::NoPen);
        p.setBrush(TrailerStyle::alpha(TrailerStyle::Gold, (1 - s) * 0.6));
        p.drawEllipse(spark + QPointF(0, -6 - s * 14), 1.6, 1.6);
    }
    caption(p, QStringLiteral("Le geste juste"), QStringLiteral("Savoir-faire"), u, height() * 0.60);
}

void KioskTrailer::scissorsScene(QPainter &p, double u, double t)
{
    const double y = height() * 0.44, w = width();
    const double x = -60 + (w + 120) * TrailerStyle::easeInOut(u / 0.9);
    const double split = 6.0 * TrailerStyle::easeOut((u - 0.05) / 0.4);
    QLinearGradient fabric(QPointF(0, y - 70), QPointF(0, y + 70));
    fabric.setColorAt(0, TrailerStyle::alpha(TrailerStyle::Gold, 0.0));
    fabric.setColorAt(0.5, TrailerStyle::alpha(TrailerStyle::Gold, 0.10));
    fabric.setColorAt(1, TrailerStyle::alpha(TrailerStyle::Gold, 0.0));
    p.setPen(Qt::NoPen);
    p.setBrush(fabric);
    p.drawRect(QRectF(0, y - 70, std::max(0.0, x), 70 - split));
    p.drawRect(QRectF(0, y + split, std::max(0.0, x), 70 - split));
    p.drawRect(QRectF(std::max(0.0, x), y - 70, w, 140));
    p.setPen(QPen(TrailerStyle::alpha(TrailerStyle::Gold, 0.55), 1.4, Qt::DashLine));
    p.drawLine(QPointF(std::max(0.0, x), y), QPointF(w, y));
    p.setPen(QPen(TrailerStyle::Gold, 1.2));
    p.drawLine(QPointF(0, y - split), QPointF(std::max(0.0, x), y - split));
    p.drawLine(QPointF(0, y + split), QPointF(std::max(0.0, x), y + split));

    const double open = 14 * std::abs(std::sin(t * 9.0));
    p.save();
    p.translate(x, y);
    for (int side : {-1, 1}) {
        p.save();
        p.rotate(side * open);
        QPainterPath blade;
        blade.moveTo(0, 0);
        blade.quadTo(26, side * -5, 54, side * -1);
        blade.quadTo(26, side * 3, 0, side * 2);
        blade.closeSubpath();
        p.setPen(QPen(QColor(150, 146, 138), 0.8));
        p.setBrush(QColor(232, 228, 218));
        p.drawPath(blade);
        p.setPen(QPen(TrailerStyle::Gold, 3.0));
        p.setBrush(Qt::NoBrush);
        p.drawEllipse(QPointF(-22, side * 9), 10, 7);
        p.drawLine(QPointF(-12, side * 6), QPointF(0, side * 1));
        p.restore();
    }
    p.setPen(Qt::NoPen);
    p.setBrush(TrailerStyle::Gold);
    p.drawEllipse(QPointF(0, 0), 2.6, 2.6);
    p.restore();
    caption(p, QStringLiteral("La précision"), QStringLiteral("Coupe sur mesure"), u, height() * 0.62);
}

void KioskTrailer::fabricScene(QPainter &p, double u, double t)
{
    const double w = width(), base = height() * 0.44;
    const double grow = TrailerStyle::easeOut(u / 0.4);
    for (int band = 0; band < 6; ++band) {
        QPainterPath ribbon;
        const double amp = (18 + band * 6) * grow;
        const double phase = t * (0.9 + band * 0.12) + band * 0.8;
        const double offset = (band - 2.5) * 12;
        ribbon.moveTo(0, base + offset);
        for (int i = 1; i <= 48; ++i) {
            const double x = w * i / 48.0;
            ribbon.lineTo(x, base + offset + amp * std::sin(i / 48.0 * 2 * M_PI + phase));
        }
        QLinearGradient g(QPointF(0, 0), QPointF(w, 0));
        g.setColorAt(0, TrailerStyle::alpha(TrailerStyle::Gold, 0.0));
        g.setColorAt(0.5, TrailerStyle::alpha(band % 2 ? TrailerStyle::Gold : TrailerStyle::Deep, 0.75 - band * 0.09));
        g.setColorAt(1, TrailerStyle::alpha(TrailerStyle::Gold, 0.0));
        p.setPen(QPen(QBrush(g), 1.6 + (band % 3) * 0.6, Qt::SolidLine, Qt::RoundCap));
        p.setBrush(Qt::NoBrush);
        p.drawPath(ribbon);
    }
    caption(p, QStringLiteral("Atelier Velora"), QStringLiteral("Haute couture"), u, height() * 0.62);
}

void KioskTrailer::clockScene(QPainter &p, double u)
{
    const QDateTime now = QDateTime::currentDateTime();
    const double in = TrailerStyle::easeOut(u / 0.3);
    p.setFont(TrailerStyle::serif(92));
    p.setPen(TrailerStyle::alpha(TrailerStyle::Gold, in));
    const QRectF box(0, height() * 0.24 + (1 - in) * 16, width(), 110);
    p.drawText(box, Qt::AlignCenter, now.toString(QStringLiteral("HH:mm")));
    const double line = TrailerStyle::easeOut((u - 0.15) / 0.3);
    p.setPen(QPen(TrailerStyle::alpha(TrailerStyle::Gold, 0.6), 1.2));
    p.drawLine(QPointF(width() / 2.0 - 90 * line, box.bottom() + 6), QPointF(width() / 2.0 + 90 * line, box.bottom() + 6));
    p.setFont(TrailerStyle::sans(12, true, 2.4));
    p.setPen(TrailerStyle::alpha(TrailerStyle::Soft, line));
    p.drawText(QRectF(0, box.bottom() + 16, width(), 22), Qt::AlignCenter,
        QLocale().toString(now, QStringLiteral("dddd d MMMM")).toUpper());
    const int hour = now.time().hour();
    caption(p, hour >= 18 || hour < 5 ? QStringLiteral("Bonsoir") : QStringLiteral("Bonjour"),
        QStringLiteral("Bienvenue à l'atelier"), u, box.bottom() + 46);
}
