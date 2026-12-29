#pragma once
#include <QJsonArray>
#include <QString>
#include <QStringList>

class AssistantText {
public:
    static const char *const Host;
    static const char *const Rules;
    static const char *const Guide;
    static const QString Welcome;
    static const QStringList Suggestions;
    static QJsonArray tools();
};
