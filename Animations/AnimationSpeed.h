#ifndef ANIMATIONSPEED_H
#define ANIMATIONSPEED_H

#include <QWidget>

class SmoothTimers
{
public:
    SmoothTimers();
    ~SmoothTimers();
};

class Motion
{
public:
    static constexpr int Fast = 180;
    static constexpr int Page = 240;
    static constexpr int Normal = 320;
    static constexpr int Long = 700;
    static constexpr double Pi = 3.14159265358979;

    static int frame(const QWidget *w);
    static double part(double t, double from, double to);
    static double soft(double v);
    static double both(double v);
    static double spring(double v);
    static double mix(double a, double b, double t);
};

#endif
