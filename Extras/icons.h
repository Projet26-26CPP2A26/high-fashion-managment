#ifndef ICONS_H
#define ICONS_H

#include <QColor>
#include <QIcon>
#include <QPixmap>

class Icons
{
public:
    enum Kind { Grid, People, Assign, Chart, Help, Search, Alert, Document };

    static QPixmap pixmap(Kind kind, const QColor &color, int size = 20);

    static QIcon nav(Kind kind, const QColor &rest = QColor("#b9b4a8"), const QColor &active = QColor("#1c1c1e"));
};

#endif
