#include "wavehand.h"
#include "UiAnimations.h"
#include <QPainter>
#include <QRadialGradient>
#include <QTimer>
#include <QtMath>
#include <algorithm>
#include <cmath>

class WaveStyle {
public:
    static inline const QColor Gold{226, 207, 159};
    static inline const QColor Card{35, 35, 38};

    static double clamp01(double v)
    {
        return std::clamp(v, 0.0, 1.0);
    }

    static double easeOutBack(double v)
    {
        v = clamp01(v);
        const double c = 1.70158;
        const double x = v - 1;
        return 1 + (c + 1) * x * x * x + c * x * x;
    }

    static QColor alpha(QColor c, double a)
    {
        c.setAlphaF(clamp01(a));
        return c;
    }
};

WaveHand::WaveHand(QWidget *parent)
    : QWidget(parent)
    , m_timer(new QTimer(this))
{
    setFixedSize(112, 112);
    setAttribute(Qt::WA_TranslucentBackground);
    connect(m_timer, &QTimer::timeout, this, qOverload<>(&QWidget::update));
    m_clock.start();
}

void WaveHand::replay()
{
    m_clock.restart();
    update();
}

void WaveHand::showEvent(QShowEvent *event)
{
    QWidget::showEvent(event);
    replay();
    m_timer->start(Fx::frameInterval(this));
}

void WaveHand::hideEvent(QHideEvent *event)
{
    QWidget::hideEvent(event);
    m_timer->stop();
}

void WaveHand::paintEvent(QPaintEvent *)
{
    QPainter p(this);
    p.setRenderHint(QPainter::Antialiasing);
    p.setRenderHint(QPainter::TextAntialiasing);
    p.setRenderHint(QPainter::SmoothPixmapTransform);
    const double t = m_clock.elapsed() / 1000.0;
    const QPointF c(width() / 2.0, height() / 2.0);
    const double pop = WaveStyle::easeOutBack(t / 0.5);

    QRadialGradient glow(c, 56);
    glow.setColorAt(0, WaveStyle::alpha(WaveStyle::Gold, 0.22 * WaveStyle::clamp01(t / 0.4)));
    glow.setColorAt(1, WaveStyle::alpha(WaveStyle::Gold, 0.0));
    p.setPen(Qt::NoPen);
    p.setBrush(glow);
    p.drawEllipse(c, 56, 56);

    for (int i = 0; i < 2; ++i) {
        const double phase = std::fmod(std::max(0.0, t - 0.3) / 1.8 + i / 2.0, 1.0);
        p.setPen(QPen(WaveStyle::alpha(WaveStyle::Gold, (1 - phase) * 0.5 * WaveStyle::clamp01((t - 0.3) / 0.3)), 1.2));
        p.setBrush(Qt::NoBrush);
        const double r = 34 + phase * 20;
        p.drawEllipse(c, r, r);
    }

    p.save();
    p.translate(c);
    p.scale(pop, pop);
    p.setPen(QPen(WaveStyle::Gold, 1.6));
    p.setBrush(WaveStyle::Card);
    p.drawEllipse(QPointF(0, 0), 34, 34);
    p.setPen(QPen(WaveStyle::alpha(WaveStyle::Gold, 0.3), 1.0));
    p.setBrush(Qt::NoBrush);
    p.drawEllipse(QPointF(0, 0), 29, 29);

    const double cycle = std::fmod(std::max(0.0, t - 0.25), 2.6);
    const double active = cycle < 1.3 ? std::sin(M_PI * cycle / 1.3) : 0.0;
    const double angle = 22.0 * active * std::sin(cycle * 2 * M_PI * 2.3);
    const QPointF wrist(7, 14);
    p.translate(wrist);
    p.rotate(angle);
    p.translate(-wrist);
    QFont f(QStringLiteral("Segoe UI Emoji"));
    f.setPixelSize(32);
    p.setFont(f);
    p.setPen(Qt::white);
    p.drawText(QRectF(-30, -30, 60, 60), Qt::AlignCenter, QString::fromUtf8("\xF0\x9F\x91\x8B"));
    p.restore();
}
