#include "materialmotion.h"
#include <QScreen>
#include <algorithm>
#include <cmath>

int StockMotion::frame(const QWidget *w)
{
    const double hz = w->screen() ? w->screen()->refreshRate() : 60;
    return std::clamp(int(1000 / std::max(30.0, hz)), 6, 33);
}

double StockMotion::part(double t, double from, double to)
{
    return std::clamp((t - from) / (to - from), 0.0, 1.0);
}

double StockMotion::soft(double v)
{
    v = std::clamp(v, 0.0, 1.0);
    return 1 - std::pow(1 - v, 3);
}

double StockMotion::both(double v)
{
    v = std::clamp(v, 0.0, 1.0);
    return v * v * v * (v * (6 * v - 15) + 10);
}

double StockMotion::spring(double v)
{
    v = std::clamp(v, 0.0, 1.0);
    return 1 + 2.1 * std::pow(v - 1, 3) + 1.1 * std::pow(v - 1, 2);
}

double StockMotion::mix(double a, double b, double t)
{
    return a + (b - a) * t;
}
