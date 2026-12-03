#pragma once
#include <QJsonArray>
#include <QString>
#include <QStringList>

namespace AssistantText {
extern const char *const Host;
extern const char *const Rules;
extern const char *const Guide;
extern const QString Welcome;
extern const QStringList Suggestions;
QJsonArray tools();
}
