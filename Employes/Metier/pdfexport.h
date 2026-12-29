#pragma once
#include <QString>

class Reports {
public:
    static bool writePdf(const QString &path, const QString &html, QString *error = nullptr, bool landscape = false);
};
