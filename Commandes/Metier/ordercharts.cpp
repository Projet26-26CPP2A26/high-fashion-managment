#include "ordercharts.h"
#include "orderui.h"
#include <QLinearGradient>
#include <QPainter>
#include <QPainterPath>
#include <algorithm>
#include <cmath>

RevenueChart::RevenueChart(QWidget *parent) : QWidget(parent)
{
    setMinimumHeight(220);
}

void RevenueChart::setData(const QStringList &labels, const QVector<double> &values, const QString &unit)
{
    m_labels = labels;
    m_values = values;
    m_unit = unit;
    update();
}

void RevenueChart::paintEvent(QPaintEvent *)
{
    QPainter p(this);
    p.setRenderHint(QPainter::Antialiasing);

    QFont f = font();
    f.setPointSize(8);
    p.setFont(f);

    double maxV = 0;
    for (double v : m_values) maxV = std::max(maxV, v);

    double step = 1;
    if (maxV > 0) {
        const double raw = maxV / 4.0;
        const double mag = std::pow(10.0, std::floor(std::log10(raw)));
        const double norm = raw / mag;
        step = (norm <= 1 ? 1 : norm <= 2 ? 2 : norm <= 5 ? 5 : 10) * mag;
    }
    const double axisMax = step * 4;

    auto yLabel = [&](int i) { return QLocale(QLocale::French).toString(qRound(step * i)) + m_unit; };
    int left = 40;
    for (int i = 0; i <= 4; ++i)
        left = std::max(left, p.fontMetrics().horizontalAdvance(yLabel(i)) + 16);

    const int right = 28, top = 12, bottom = 30;
    const QRectF plot(left, top, width() - left - right, height() - top - bottom);
    const int n = m_values.size();

    for (int i = 0; i <= 4; ++i) {
        const double y = plot.bottom() - plot.height() * i / 4.0;
        p.setPen(QPen(QColor(255, 255, 255, 14), 1));
        p.drawLine(QPointF(plot.left(), y), QPointF(plot.right(), y));
        p.setPen(OrderUi::Muted);
        p.drawText(QRectF(0, y - 9, left - 8, 18), Qt::AlignRight | Qt::AlignVCenter, yLabel(i));
    }
    if (n < 2) return;

    QVector<QPointF> pts;
    for (int i = 0; i < n; ++i) {
        const double x = plot.left() + plot.width() * i / (n - 1);
        const double y = plot.bottom() - m_values[i] / axisMax * plot.height();
        pts << QPointF(x, y);
    }

    QPainterPath line;
    line.moveTo(pts[0]);
    for (int i = 0; i < n - 1; ++i) {
        const QPointF p0 = pts[std::max(i - 1, 0)];
        const QPointF p1 = pts[i];
        const QPointF p2 = pts[i + 1];
        const QPointF p3 = pts[std::min(i + 2, n - 1)];
        line.cubicTo(p1 + (p2 - p0) / 6.0, p2 - (p3 - p1) / 6.0, p2);
    }

    QPainterPath area = line;
    area.lineTo(pts.last().x(), plot.bottom());
    area.lineTo(pts.first().x(), plot.bottom());
    area.closeSubpath();

    QLinearGradient g(0, plot.top(), 0, plot.bottom());
    g.setColorAt(0.0, QColor(OrderUi::Gold.red(), OrderUi::Gold.green(), OrderUi::Gold.blue(), 95));
    g.setColorAt(1.0, QColor(OrderUi::Gold.red(), OrderUi::Gold.green(), OrderUi::Gold.blue(), 0));
    p.setPen(Qt::NoPen);
    p.setBrush(g);
    p.drawPath(area);

    p.setBrush(Qt::NoBrush);
    p.setPen(QPen(OrderUi::Gold, 2.2, Qt::SolidLine, Qt::RoundCap, Qt::RoundJoin));
    p.drawPath(line);

    p.setBrush(OrderUi::Gold);
    p.setPen(Qt::NoPen);
    p.drawEllipse(pts.last(), 4.5, 4.5);

    p.setPen(OrderUi::Muted);
    for (int i = 0; i < n && i < m_labels.size(); ++i)
        p.drawText(QRectF(pts[i].x() - 25, plot.bottom() + 6, 50, 18), Qt::AlignCenter, m_labels[i]);
}

StatusChart::StatusChart(QWidget *parent) : QWidget(parent)
{
    setMinimumHeight(190);
}

void StatusChart::setData(const QStringList &labels, const QVector<double> &values, const QVector<QColor> &colors)
{
    m_labels = labels;
    m_values = values;
    m_colors = colors;
    update();
}

void StatusChart::paintEvent(QPaintEvent *)
{
    QPainter p(this);
    p.setRenderHint(QPainter::Antialiasing);
    QFont f = font();
    f.setPointSize(9);
    p.setFont(f);

    const int n = m_values.size();
    if (n == 0) return;
    double maxV = 1;
    for (double v : m_values) maxV = std::max(maxV, v);

    const QRectF plot(16, 22, width() - 32, height() - 22 - 28);
    const double slot = plot.width() / n;
    const double bw = std::min(64.0, slot * 0.5);

    p.setPen(QPen(QColor(255, 255, 255, 20), 1));
    p.drawLine(QPointF(plot.left(), plot.bottom()), QPointF(plot.right(), plot.bottom()));

    for (int i = 0; i < n; ++i) {
        const double cx = plot.left() + slot * (i + 0.5);
        const double h = m_values[i] / maxV * plot.height();
        const QRectF bar(cx - bw / 2, plot.bottom() - h, bw, h);
        const QColor c = i < m_colors.size() ? m_colors[i] : OrderUi::Gold;

        QLinearGradient g(0, bar.top(), 0, bar.bottom());
        g.setColorAt(0, c);
        g.setColorAt(1, QColor(c.red(), c.green(), c.blue(), 90));
        p.setPen(Qt::NoPen);
        p.setBrush(g);
        if (h > 0) p.drawRoundedRect(bar, 5, 5);

        p.setPen(QColor(0xf3, 0xf0, 0xea));
        p.drawText(QRectF(cx - slot / 2, bar.top() - 20, slot, 18), Qt::AlignCenter, QString::number(qRound(m_values[i])));
        p.setPen(OrderUi::Muted);
        p.drawText(QRectF(cx - slot / 2, plot.bottom() + 6, slot, 18), Qt::AlignCenter,
                   i < m_labels.size() ? m_labels[i] : QString());
    }
}
