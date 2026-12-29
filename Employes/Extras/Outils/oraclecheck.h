#pragma once
#include <QString>

class OracleCheck {
public:
    class Report {
    public:
        bool ok = false;
        QString text;
    };
    static Report run();
};
