#pragma once
#include "AnimationSpeed.h"

#include <QApplication>
#include <QEvent>
#include <QFrame>
#include <QGraphicsDropShadowEffect>
#include <QGraphicsOpacityEffect>
#include <QPainter>
#include <QPointer>
#include <QPushButton>
#include <QScreen>
#include <QShortcut>
#include <QLabel>
#include <QPropertyAnimation>
#include <QStackedWidget>
#include <QTabWidget>
#include <QTimer>
#include <QVariantAnimation>
#include <QVector>
#include <QWidget>
#include <algorithm>

#ifdef Q_OS_WIN
#ifndef NOMINMAX
#define NOMINMAX
#endif
#include <windows.h>
#include <dwmapi.h>
#endif

class Fx {
public:
    static int frameInterval(const QWidget *w);
    static int ambientInterval(const QWidget *w);
    static void installFrames();
    static void steady(QWidget *w);
    static void openWindow(QWidget *w);
    static void shake(QWidget *w);
    static void switchPage(QStackedWidget *stack, int index);
    static void switchPage(QTabWidget *stack, int index);

    static void countTo(QLabel *label, int value);
    static void toast(QWidget *window, const QString &text);
    static void navIndicator(QWidget *sidebar, const QVector<QPushButton *> &buttons);
    static void glowButtons(QWidget *);
    static void fullScreenKey(QWidget *window);
    static void reveal(QWidget *w, int delay, int duration = Motion::Slow);

private:
    class Glow;
    class FrameDriver;
    static double refreshRate(const QScreen *screen);
    static int ambientFor(const QScreen *screen);
    template <class Pages>
    static void animatePage(Pages *stack, int index);
};
