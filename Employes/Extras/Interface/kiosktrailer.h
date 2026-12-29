#pragma once
#include <QElapsedTimer>
#include <QWidget>
#include <functional>

class QPainter;
class QTimer;

class KioskTrailer : public QWidget {
public:
    explicit KioskTrailer(QWidget *parent = nullptr);
    std::function<void()> woken;

protected:
    void paintEvent(QPaintEvent *event) override;
    void showEvent(QShowEvent *event) override;
    void hideEvent(QHideEvent *event) override;
    void mousePressEvent(QMouseEvent *event) override;

private:
    void logoScene(QPainter &p, double u);
    void needleScene(QPainter &p, double u, double t);
    void scissorsScene(QPainter &p, double u, double t);
    void fabricScene(QPainter &p, double u, double t);
    void clockScene(QPainter &p, double u);
    void caption(QPainter &p, const QString &title, const QString &sub, double u, double y);

    QTimer *m_timer;
    QElapsedTimer m_clock;
};
