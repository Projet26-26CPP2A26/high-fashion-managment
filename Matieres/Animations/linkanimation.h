#pragma once
#include <QElapsedTimer>
#include <QPainter>
#include <QTimer>
#include <QWidget>

class StockLight : public QWidget {
public:
    explicit StockLight(QWidget *parent = nullptr);
    void setOn(bool on);

protected:
    void paintEvent(QPaintEvent *) override;

private:
    bool m_on = false;
    QElapsedTimer m_clock;
    QTimer m_timer;
};

class DataFlow : public QWidget {
public:
    explicit DataFlow(QWidget *parent = nullptr);
    void send(int state);
    void setOn(bool on);

protected:
    void paintEvent(QPaintEvent *) override;

private:
    void node(QPainter &p, const QPointF &c, const QString &name, double light, const QColor &tone);
    int m_state = 0;
    bool m_on = false;
    QElapsedTimer m_life, m_clock;
    QTimer m_timer;
};
