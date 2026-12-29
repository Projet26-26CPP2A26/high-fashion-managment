#pragma once
#include "AnimationSpeed.h"
#include <QColor>
#include <QElapsedTimer>
#include <QRectF>
#include <QWidget>

class QTimer;
class QPainter;

// Copie à l'écran de l'afficheur du lecteur de badges.
class VirtualBoard : public QWidget {
public:
    explicit VirtualBoard(QWidget *parent = nullptr);
    void present();
    void reply(const QString &line, bool sound = true);

protected:
    void paintEvent(QPaintEvent *) override;
    void resizeEvent(QResizeEvent *event) override;

private:
    enum Mode { Idle, Accepted, Refused, Known, Checking };
    enum Glyph { BadgeGlyph, WaitGlyph, ValidGlyph, RefusedGlyph, KnownGlyph };
    void display(const QColor &accent, Glyph glyph, const QString &title, const QString &name, const QString &info);
    void home();
    void tick();
    void pace();
    QRectF module() const;
    void paintModule(QPainter &p);
    void paintTft(QPainter &p, const QRectF &screen);
    void paintDoor(QPainter &p);
    void paintReader(QPainter &p, const QColor &tone);
    void paintCard(QPainter &p);
    QTimer *m_timer;
    QString m_title, m_name, m_info;
    QColor m_accent;
    Glyph m_glyph = BadgeGlyph;
    double m_row = 0, m_scale = 1, m_lift = 0;
    Mode m_mode = Idle;
    Motion::Tween m_door, m_card, m_text, m_tone;
    QElapsedTimer m_clock, m_life;
};
