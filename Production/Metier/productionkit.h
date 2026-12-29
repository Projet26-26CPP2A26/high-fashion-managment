#pragma once
#include <QColor>
#include <QPair>
#include <QPixmap>
#include <QStringList>
#include <QVector>
#include <QWidget>

class QPainter;

class Kit {
public:
    enum class Icon { Grid, Tasks, Calendar, Trend, Chart, Help, Search, Alert, Clock, Check, List, Chevron };
    static inline const QColor gold{"#e2cf9f"};
    static inline const QColor gold2{"#c9b27c"};
    static inline const QColor text{"#f3f0ea"};
    static inline const QColor muted{"#8f8c86"};
    static inline const QColor ok{"#7fc08a"};
    static inline const QColor warn{"#e2b25c"};
    static inline const QColor crit{"#e0807a"};
    static inline const QColor track{"#3b3b40"};
    static inline const QColor line{"#323236"};
    static QPixmap pixmap(Icon icon, int px, const QColor &color);

private:
    static void draw(QPainter &p, Icon icon, const QColor &color);
};

class AreaChart : public QWidget {
public:
    explicit AreaChart(QWidget *parent = nullptr) : QWidget(parent)
    {
        setMinimumHeight(230);
    }

    void setData(const QVector<double> &values, const QStringList &labels, const QString &unit = {});

protected:
    void paintEvent(QPaintEvent *) override;

private:
    QVector<double> vals;
    QStringList labs;
    QString suffix;
};

class BarChart : public QWidget {
public:
    explicit BarChart(QWidget *parent = nullptr) : QWidget(parent)
    {
    }

    void setData(const QVector<QPair<QString, double>> &rows, const QString &unit = {}, int decimals = 0);

protected:
    void paintEvent(QPaintEvent *) override;

private:
    QVector<QPair<QString, double>> data;
    QString suffix;
    int dec = 0;
};
