#include "virtualboard.h"
#include "badgeservice.h"
#include "UiAnimations.h"
#include "sound.h"
#include <QComboBox>
#include <QFontMetrics>
#include <QHBoxLayout>
#include <QLinearGradient>
#include <QPainter>
#include <QPainterPath>
#include <QPushButton>
#include <QSignalBlocker>
#include <QTimer>
#include <QVBoxLayout>
#include <algorithm>
#include <cmath>

class BoardScreen {
public:
    static inline const QColor Gold{"#e2cf9f"}, Green{"#7fc08a"}, Red{"#d9645a"}, Amber{"#e0a458"}, Grey{"#8f8c86"};

    static QFont tftFont(int size)
    {
        QFont f("Inter");
        f.setPixelSize(size == 1 ? 9 : int(7.6 * size) + 1);
        f.setBold(size > 1);
        return f;
    }

    static void tftText(QPainter &p, double x, double y, double width, const QString &text, int size, const QColor &color)
    {
        QFont f = tftFont(size);
        while (size > 1 && QFontMetrics(f).horizontalAdvance(text) > width) {
            f = tftFont(--size);
        }
        p.setFont(f);
        p.setPen(color);
        p.drawText(QRectF(x, y, width, 8 * size), Qt::AlignLeft | Qt::AlignVCenter, text);
    }
};

VirtualBoard::VirtualBoard(QWidget *parent)
    : QWidget(parent)
{
    m_timer = new QTimer(this);
    setMinimumHeight(262);
    setSizePolicy(QSizePolicy::Preferred, QSizePolicy::Expanding);
    home();
    m_badges = new QComboBox;
    auto *button = new QPushButton(QStringLiteral("Passer le badge"));
    button->setObjectName("virtualScanButton");
    button->setProperty("primary", true);
    auto *row = new QHBoxLayout;
    row->addWidget(m_badges, 1);
    row->addWidget(button);
    m_box = new QVBoxLayout(this);
    m_box->setContentsMargins(0, 0, 0, 0);
    m_box->addStretch();
    m_box->addLayout(row);
    connect(button, &QPushButton::clicked, this, [this] {
        if (m_mode == Checking) {
            return;
        }
        const QString uid = m_badges->currentData().toString();
        present(uid);
        if (scan) {
            scan(uid);
        }
    });
    m_life.start();
    connect(m_timer, &QTimer::timeout, this, &VirtualBoard::tick);
    m_timer->start(Fx::ambientInterval(this) * 2);
}

void VirtualBoard::home()
{
    display(BoardScreen::Gold, BadgeGlyph, QStringLiteral("POINTAGE"), QStringLiteral("Bonjour"), QStringLiteral("Badge au lecteur"));
}

void VirtualBoard::pace()
{
    const bool busy = m_mode != Idle || m_card.running() || m_door.running() || m_text.running() || m_tone.running();
    const int interval = Fx::ambientInterval(this) * (busy ? 1 : 2);
    if (m_timer->interval() != interval) {
        m_timer->setTimerType(busy ? Qt::PreciseTimer : Qt::CoarseTimer);
        m_timer->setInterval(interval);
    }
}

void VirtualBoard::tick()
{
    const qint64 ms = m_mode ? m_clock.elapsed() : 0;
    if (m_mode && m_mode != Checking && ms > Motion::Slow * 2 && m_card.target() > 0) {
        m_card.go(0, Motion::Slow);
    }
    if (m_mode == Accepted && ms > 2600 && m_door.target() > 0) {
        m_door.go(0, Motion::Slow);
    }
    if (m_mode && ms > 3200) {
        m_mode = Idle;
        m_card.go(0, Motion::Slow);
        m_tone.go(0, Motion::Base);
        home();
    }
    pace();
    if (isVisible()) {
        update();
    }
}

void VirtualBoard::display(const QColor &accent, Glyph glyph, const QString &title, const QString &name, const QString &info)
{
    m_accent = accent;
    m_glyph = glyph;
    m_title = title;
    m_name = name;
    m_info = info;
    m_text.jump(0);
    m_text.go(1, Motion::Slow);
    pace();
    update();
}

void VirtualBoard::setBadges(const QVector<QPair<QString, QString>> &badges)
{
    const QSignalBlocker block(m_badges);
    const QString keep = m_badges->currentData().toString();
    m_badges->clear();
    for (const auto &b : badges) {
        m_badges->addItem(BadgeService::cardName(b.first), b.first);
    }
    m_badges->addItem(QStringLiteral("Test accès non autorisé"), QStringLiteral("0BADBAD0"));
    m_badges->setCurrentIndex(std::max(0, m_badges->findData(keep)));
}

void VirtualBoard::present(const QString &)
{
    m_mode = Checking;
    m_clock.start();
    m_card.go(1, Motion::Slow);
    m_tone.go(1, Motion::Base);
    display(BoardScreen::Gold, WaitGlyph, QStringLiteral("VÉRIFICATION"), QStringLiteral("Un instant"), QStringLiteral("Lecture du badge"));
}

void VirtualBoard::reply(const QString &line, bool sound)
{
    const QString type = line.section(';', 0, 0), name = line.section(';', 1, 1), info = line.section(';', 2, 2);
    m_clock.start();
    if (sound) {
        Sound::play(type == "IN" || type == "INSCRIT" || type == "LU" ? QStringLiteral("arrivee")
                : type == "VIDE" ? QStringLiteral("depart")
                : type == "OUT"  ? QStringLiteral("depart")
                : type == "WAIT" ? QStringLiteral("deja")
                                 : QStringLiteral("refus"));
    }
    m_mode = Refused;
    m_tone.go(1, Motion::Base);
    if (type == "IN" || type == "OUT") {
        m_mode = Accepted;
        m_door.go(1, Motion::Slow);
        display(type == "IN" ? BoardScreen::Green : BoardScreen::Gold, ValidGlyph,
            type == "IN" ? QStringLiteral("BIENVENUE") : QStringLiteral("À BIENTÔT"), name,
            (type == "IN" ? QStringLiteral("Arrivée à ") : QStringLiteral("Travail ")) + info);
    } else if (type == "WAIT") {
        m_mode = Known;
        display(BoardScreen::Amber, KnownGlyph, QStringLiteral("DÉJÀ ENREGISTRÉ"), name, QStringLiteral("Déjà pointé"));
    } else if (type == "LU") {
        m_mode = Known;
        display(BoardScreen::Green, ValidGlyph, QStringLiteral("BADGE LU"), name, QStringLiteral("Voir l'écran"));
    } else if (type == "VIDE") {
        m_mode = Known;
        display(BoardScreen::Gold, ValidGlyph, QStringLiteral("BADGE FORMATÉ"), QStringLiteral("Carte vide"),
            QStringLiteral("Prête à associer"));
    } else if (type == "INSCRIT") {
        m_mode = Known;
        display(BoardScreen::Green, ValidGlyph, QStringLiteral("BADGE PROGRAMMÉ"), name, QStringLiteral("Carte prête"));
    } else if (type == "NO") {
        display(BoardScreen::Red, RefusedGlyph, QStringLiteral("ACCÈS REFUSÉ"), name.isEmpty() ? QStringLiteral("Badge inconnu") : name,
            QStringLiteral("Voir l'accueil"));
    } else {
        display(BoardScreen::Red, RefusedGlyph, QStringLiteral("BASE HORS LIGNE"), QStringLiteral("Erreur"), QStringLiteral("Réessayez"));
    }
}

QRectF VirtualBoard::module() const
{
    double w = std::clamp((height() - 88.0) / 0.75 + 28, 200.0, 460.0);
    while (w > 200 && w + 18 + 100 * ((w - 28) * 0.75 + 34) / 216 > width()) {
        w -= 4;
    }
    return QRectF(6, 6 + m_lift, w, (w - 28) * 0.75 + 34);
}

void VirtualBoard::resizeEvent(QResizeEvent *event)
{
    m_lift = 0;
    m_lift = std::max(0.0, (height() - module().height() - 58) / 2);
    m_box->setContentsMargins(0, 0, 0, int(m_lift));
    QWidget::resizeEvent(event);
}

void VirtualBoard::paintEvent(QPaintEvent *)
{
    QPainter p(this);
    p.setRenderHint(QPainter::Antialiasing);
    m_row = module().right() + 18;
    m_scale = module().height() / 216;
    paintModule(p);
    paintDoor(p);
    paintReader(p, m_mode ? m_accent : BoardScreen::Gold);
    paintCard(p);
}

void VirtualBoard::paintModule(QPainter &p)
{
    const QRectF board = module();
    const double t = m_clock.isValid() ? m_clock.elapsed() / double(Motion::Slow) : 9;
    p.save();
    if (m_mode == Refused && t < 1) {
        p.translate(std::sin(t * 18) * 5 * (1 - t), 0);
    }
    const double level = m_tone.value();
    for (int i = 3; i > 0; --i) {
        QColor halo = m_accent;
        halo.setAlphaF(0.08 * level);
        p.setPen(QPen(halo, i * 3.5));
        p.setBrush(Qt::NoBrush);
        p.drawRoundedRect(board, 10, 10);
    }
    QLinearGradient pcb(board.topLeft(), board.bottomRight());
    pcb.setColorAt(0, QColor("#c22d23"));
    pcb.setColorAt(1, QColor("#8f1d17"));
    p.setPen(QPen(QColor("#6e1510"), 1));
    p.setBrush(pcb);
    p.drawRoundedRect(board, 10, 10);
    p.setPen(QPen(QColor("#d8b56a"), 1.6));
    p.setBrush(QColor("#2a0b09"));
    for (const QPointF &c : {board.topLeft() + QPointF(9, 9), board.topRight() + QPointF(-9, 9),
             board.bottomLeft() + QPointF(9, -9), board.bottomRight() + QPointF(-9, -9)}) {
        p.drawEllipse(c, 3.6, 3.6);
    }
    p.setPen(Qt::NoPen);
    p.setBrush(QColor("#d8b56a"));
    const double pins = board.width() * 0.5, step = pins / 9;
    for (int i = 0; i < 9; ++i) {
        p.drawRect(QRectF(board.center().x() - pins / 2 + i * step + step * 0.25, board.top() + 6, step * 0.5, 7));
    }
    const QRectF screen(board.left() + 14, board.top() + 24, board.width() - 28, board.height() - 34);
    p.setBrush(QColor("#0a0a0b"));
    p.drawRoundedRect(screen.adjusted(-3, -3, 3, 3), 3, 3);
    paintTft(p, screen);
    QLinearGradient glare(screen.topLeft(), screen.bottomRight());
    glare.setColorAt(0, QColor(255, 255, 255, 14));
    glare.setColorAt(0.45, QColor(255, 255, 255, 0));
    p.setPen(Qt::NoPen);
    p.setBrush(glare);
    p.drawRect(screen);
    p.restore();
}

void VirtualBoard::paintTft(QPainter &p, const QRectF &screen)
{
    p.save();
    p.translate(screen.topLeft());
    p.scale(screen.width() / 320.0, screen.height() / 240.0);
    p.setClipRect(QRectF(0, 0, 320, 240));
    p.fillRect(QRectF(0, 0, 320, 240), QColor("#1b1b1d"));
    BoardScreen::tftText(p, 16, 14, 100, QStringLiteral("AUREA"), 3, BoardScreen::Gold);
    BoardScreen::tftText(p, 116, 24, 120, QStringLiteral("Atelier Velora"), 1, BoardScreen::Grey);
    p.setPen(QPen(BoardScreen::Gold, 1));
    p.drawLine(QPointF(16, 48.5), QPointF(304, 48.5));

    const QRectF card(16.5, 60.5, 287, 131);
    p.setPen(QPen(m_accent, 1));
    p.setBrush(QColor("#232326"));
    p.drawRoundedRect(card, 12, 12);
    p.setPen(Qt::NoPen);
    p.setBrush(m_accent);
    p.drawRect(QRectF(40, 60, 240, 3));

    const QPointF c(62, 126);
    p.setPen(QPen(m_accent, 2));
    p.setBrush(QColor("#1b1b1d"));
    p.drawEllipse(c, 27, 27);
    const double reveal = Motion::ease(m_text.value());
    QPen stroke(m_accent, 3, Qt::SolidLine, Qt::RoundCap, Qt::RoundJoin);
    if (m_glyph == BadgeGlyph) {
        p.setPen(QPen(m_accent, 1.6));
        p.setBrush(Qt::NoBrush);
        p.drawRoundedRect(QRectF(c.x() - 14, c.y() - 10, 28, 20), 3, 3);
        p.setPen(Qt::NoPen);
        p.setBrush(m_accent);
        p.drawRoundedRect(QRectF(c.x() - 10, c.y() - 5, 8, 7), 1, 1);
        p.drawRect(QRectF(c.x() + 1, c.y() - 3.5, 9, 1.4));
        p.drawRect(QRectF(c.x() + 1, c.y() + 0.5, 6, 1.4));
        p.drawRect(QRectF(c.x() - 10, c.y() + 5.5, 20, 1.4));
    } else if (m_glyph == WaitGlyph) {
        const int phase = int(m_clock.isValid() ? m_clock.elapsed() / 220 : 0) % 3;
        p.setPen(Qt::NoPen);
        for (int i = 0; i < 3; ++i) {
            p.setBrush(i == phase ? BoardScreen::Gold : QColor("#46443f"));
            p.drawEllipse(QPointF(c.x() - 12 + i * 12, c.y()), 4, 4);
        }
    } else {
        QPainterPath mark;
        if (m_glyph == ValidGlyph) {
            mark.moveTo(c + QPointF(-12, 0));
            mark.lineTo(c + QPointF(-4, 8));
            mark.lineTo(c + QPointF(12, -8));
        } else if (m_glyph == RefusedGlyph) {
            mark.moveTo(c + QPointF(-10, -10));
            mark.lineTo(c + QPointF(10, 10));
            mark.moveTo(c + QPointF(10, -10));
            mark.lineTo(c + QPointF(-10, 10));
        } else {
            mark.addEllipse(c, 12.5, 12.5);
            mark.moveTo(c);
            mark.lineTo(c + QPointF(0, -8));
            mark.moveTo(c);
            mark.lineTo(c + QPointF(7, 4));
        }
        const double length = mark.length() / stroke.widthF();
        stroke.setDashPattern({std::max(0.01, length * reveal), length * 2 + 1});
        p.setPen(stroke);
        p.setBrush(Qt::NoBrush);
        if (reveal > 0.01) {
            p.drawPath(mark);
        }
    }

    p.setOpacity(std::clamp(m_text.value(), 0.0, 1.0));
    p.translate(8 * (1 - reveal), 0);
    BoardScreen::tftText(p, 104, 84, 192, m_title, 2, m_accent);
    BoardScreen::tftText(p, 104, 108, 192, m_name, 3, QColor("#f3f0ea"));
    BoardScreen::tftText(p, 104, 146, 192, m_info, 2, BoardScreen::Grey);
    p.translate(-8 * (1 - reveal), 0);
    p.setOpacity(1);

    const bool open = m_door.value() > 0.5;
    const QColor door = open ? BoardScreen::Green : BoardScreen::Grey;
    p.setPen(QPen(door, 1.6));
    p.setBrush(Qt::NoBrush);
    p.drawRoundedRect(QRectF(open ? 22 : 18, 206, 10, 14), 5, 5);
    p.setPen(Qt::NoPen);
    p.setBrush(door);
    p.drawRoundedRect(QRectF(16, 214, 14, 12), 2, 2);
    BoardScreen::tftText(p, 40, 212, 170, open ? QStringLiteral("Porte ouverte") : QStringLiteral("Porte fermée"), 2, door);
    p.setBrush(BoardScreen::Green);
    p.drawEllipse(QPointF(222, 219), 3, 3);
    BoardScreen::tftText(p, 232, 215, 80, QStringLiteral("Lecteur RFID"), 1, BoardScreen::Grey);
    p.restore();
}

void VirtualBoard::paintDoor(QPainter &p)
{
    p.save();
    p.translate(m_row, m_lift);
    p.scale(m_scale, m_scale);
    const QRectF frame(0, 6, 84, 90);
    const double open = std::clamp(m_door.value(), 0.0, 1.0), w = 72 * (1 - 0.68 * open), skew = 12 * open;
    p.setPen(QPen(QColor("#6b5f43"), 2));
    p.setBrush(QColor("#121214"));
    p.drawRoundedRect(frame, 6, 6);
    QLinearGradient light(frame.topRight(), frame.bottomLeft());
    light.setColorAt(0, QColor(241, 225, 180, int(120 * open)));
    light.setColorAt(1, QColor(127, 192, 138, int(40 * open)));
    p.setPen(Qt::NoPen);
    p.setBrush(light);
    p.drawRoundedRect(frame.adjusted(6, 6, -6, -6), 3, 3);
    QPolygonF door;
    door << QPointF(frame.left() + 6, frame.top() + 6) << QPointF(frame.left() + 6 + w, frame.top() + 6 + skew)
         << QPointF(frame.left() + 6 + w, frame.bottom() - 6 - skew * 0.4)
         << QPointF(frame.left() + 6, frame.bottom() - 6);
    p.setPen(QPen(QColor("#c9b27c"), 1.2));
    p.setBrush(QColor("#3a3427"));
    p.drawPolygon(door);
    p.setPen(Qt::NoPen);
    p.setBrush(QColor("#e9d8a8"));
    p.drawEllipse(QPointF(frame.left() + w - 4, frame.center().y()), 2.6, 2.6);
    QFont small("Inter");
    small.setPointSizeF(8);
    p.setFont(small);
    p.setPen(QColor("#8f8c86"));
    p.drawText(QRectF(frame.left(), frame.bottom() + 2, frame.width(), 16), Qt::AlignCenter,
        QStringLiteral("Servo · porte"));
    p.restore();
}

void VirtualBoard::paintReader(QPainter &p, const QColor &tone)
{
    p.save();
    p.translate(m_row, m_lift);
    p.scale(m_scale, m_scale);
    const double room = (width() - m_row) / m_scale;
    const QRectF box(4, 122, 76, 40);
    const double life = m_life.elapsed() / 1000.0, ms = m_clock.isValid() ? m_clock.elapsed() : 0;
    const bool answered = m_mode && m_mode != Checking;
    if (answered) {
        const double wave = std::min(1.0, ms / (Motion::Slow * 1.5));
        QColor ring = tone;
        ring.setAlphaF(0.5 * (1 - wave));
        const double grow = 9 * Motion::ease(wave);
        p.setPen(QPen(ring, 1.6));
        p.setBrush(Qt::NoBrush);
        p.drawRoundedRect(box.adjusted(-grow, -grow, grow, grow), 10 + grow, 10 + grow);
    }
    p.setPen(QPen(m_mode ? tone : QColor("#6b5f43"), 1.2));
    p.setBrush(QColor("#232326"));
    p.drawRoundedRect(box, 10, 10);
    if (!answered) {
        const double speed = m_mode == Checking ? 1.6 : 0.55;
        for (int i = 0; i < 3; ++i) {
            QColor c = m_mode ? tone : QColor("#c9b27c");
            c.setAlphaF(0.22 + 0.5 * std::pow(0.5 + 0.5 * std::sin((life * speed - i * 0.16) * 6.2832), 2));
            p.setPen(QPen(c, 1.8, Qt::SolidLine, Qt::RoundCap));
            p.setBrush(Qt::NoBrush);
            const double radius = 7 + i * 6;
            p.drawArc(QRectF(box.center().x() - radius, box.center().y() - radius, radius * 2, radius * 2), -45 * 16, 90 * 16);
        }
    }
    QFont small("Inter");
    small.setPointSizeF(8.5);
    p.setFont(small);
    p.setPen(QColor("#8f8c86"));
    p.drawText(QRectF(0, 166, room - 4, 18), Qt::AlignVCenter, QStringLiteral("Lecteur RC522"));
    p.setPen(Qt::NoPen);
    p.setBrush(m_mode ? tone : QColor("#77746e"));
    p.drawEllipse(QPointF(4, 194), 3, 3);
    p.setPen(m_mode ? tone : QColor("#8f8c86"));
    const QString text = m_mode == Accepted ? QStringLiteral("Porte ouverte")
        : m_mode == Refused                 ? QStringLiteral("Accès refusé")
        : m_mode == Known                   ? QStringLiteral("Déjà enregistré")
        : m_mode == Checking                ? QStringLiteral("Lecture du badge")
                                            : QStringLiteral("En attente");
    p.drawText(QRectF(13, 184, room - 17, 20), Qt::AlignVCenter, text);
    p.restore();
}

void VirtualBoard::paintCard(QPainter &p)
{
    const double go = m_card.value();
    if (go < 0.01) {
        return;
    }
    const QPointF from(70, 128), to(13, 123);
    const QPointF at = from + (to - from) * go - QPointF(0, std::sin(go * 3.1416) * 8);
    p.save();
    p.translate(m_row, m_lift);
    p.scale(m_scale, m_scale);
    p.setOpacity(std::min(1.0, go * 3));
    p.translate(at + QPointF(29, 19));
    p.rotate(-7 * std::sin(go * 3.1416));
    const QRectF body(-29, -19, 58, 38);
    p.setPen(Qt::NoPen);
    p.setBrush(QColor(0, 0, 0, 70));
    p.drawRoundedRect(body.translated(0, 3), 6, 6);
    QLinearGradient gold(body.topLeft(), body.bottomRight());
    gold.setColorAt(0, QColor("#bfa370"));
    gold.setColorAt(0.5, QColor("#f1e1b4"));
    gold.setColorAt(1, QColor("#c4a876"));
    p.setBrush(gold);
    p.drawRoundedRect(body, 6, 6);
    p.setBrush(QColor("#3a3427"));
    p.drawEllipse(QPointF(-15, -4), 5.5, 5.5);
    p.drawRoundedRect(QRectF(-4, -9, 24, 3.4), 1.7, 1.7);
    p.drawRoundedRect(QRectF(-4, -2, 17, 3.4), 1.7, 1.7);
    p.drawRoundedRect(QRectF(-21, 9, 41, 2.6), 1.3, 1.3);
    p.restore();
}
