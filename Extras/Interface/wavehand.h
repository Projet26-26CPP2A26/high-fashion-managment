#pragma once
#include <QElapsedTimer>
#include <QWidget>

class QTimer;

class WaveHand : public QWidget {
public:
    explicit WaveHand(QWidget *parent = nullptr);
    void replay();

protected:
    void paintEvent(QPaintEvent *event) override;
    void showEvent(QShowEvent *event) override;
    void hideEvent(QHideEvent *event) override;

private:
    QTimer *m_timer;
    QElapsedTimer m_clock;
};
