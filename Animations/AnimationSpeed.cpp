#include "AnimationSpeed.h"
#include <QScreen>
#include <algorithm>
#include <cmath>

#ifdef Q_OS_WIN
#ifndef NOMINMAX
#define NOMINMAX
#endif
#include <windows.h>
#include <mmsystem.h>
#endif

SmoothTimers::SmoothTimers()
{
#ifdef Q_OS_WIN
    timeBeginPeriod(1);
#endif
}

SmoothTimers::~SmoothTimers()
{
#ifdef Q_OS_WIN
    timeEndPeriod(1);
#endif
}

int Motion::frame(const QWidget *w)
{
    const double hz = w->screen() ? w->screen()->refreshRate() : 60;
    return std::clamp(int(1000 / std::max(30.0, hz)), 6, 33);
}

double Motion::part(double t, double from, double to)
{
    return std::clamp((t - from) / (to - from), 0.0, 1.0);
}

double Motion::soft(double v)
{
    v = std::clamp(v, 0.0, 1.0);
    return 1 - std::pow(1 - v, 3);
}

double Motion::both(double v)
{
    v = std::clamp(v, 0.0, 1.0);
    return v * v * v * (v * (6 * v - 15) + 10);
}

double Motion::spring(double v)
{
    v = std::clamp(v, 0.0, 1.0);
    return 1 + 2.1 * std::pow(v - 1, 3) + 1.1 * std::pow(v - 1, 2);
}

double Motion::mix(double a, double b, double t)
{
    return a + (b - a) * t;
}
