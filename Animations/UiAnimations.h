#ifndef UIANIMATIONS_H
#define UIANIMATIONS_H

#include <QElapsedTimer>
#include <QFrame>
#include <QLabel>
#include <QPropertyAnimation>
#include <QPushButton>
#include <QStackedWidget>

class Ripple : public QWidget
{
public:
    Ripple(QPushButton *button, const QPoint &at);

protected:
    void paintEvent(QPaintEvent *) override;

private:
    QPointF m_at;
    QElapsedTimer m_clock;
};

class HoverGlow : public QObject
{
public:
    static void install(QWidget *root);

protected:
    explicit HoverGlow(QObject *parent);
    bool eventFilter(QObject *o, QEvent *e) override;
};

class NavPill : public QFrame
{
public:
    NavPill(QWidget *sidebar, const QList<QPushButton *> &buttons);

protected:
    bool eventFilter(QObject *o, QEvent *e) override;

private:
    void follow(QPushButton *b, bool animated);
    QList<QPushButton *> m_buttons;
    QPropertyAnimation m_move;
};

class UiAnimations
{
public:
    static QString format(double value, bool money);
    static void changePage(QStackedWidget *pages, int index);

    static void count(QLabel *label, double value, bool money);

    static void toast(QWidget *window, const QString &message);

    static void shake(QWidget *w);
};

#endif
