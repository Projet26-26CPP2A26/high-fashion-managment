#pragma once
#include <QFile>
#include <QHash>
#include <QObject>
#include <QString>
#include <QThread>

#ifdef Q_OS_WIN
#ifndef NOMINMAX
#define NOMINMAX
#endif
#include <windows.h>
#endif

class Sound {
public:
    static void prepare();
    static void play(const QString &name);
};
