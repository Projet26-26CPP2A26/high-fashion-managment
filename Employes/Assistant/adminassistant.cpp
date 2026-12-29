#include "adminassistant.h"
#include "AnimationSpeed.h"
#include "assistanttext.h"
#include <QApplication>
#include <QEvent>
#include <QFrame>
#include <QGraphicsDropShadowEffect>
#include <QGraphicsOpacityEffect>
#include <QHBoxLayout>
#include <QLabel>
#include <QLineEdit>
#include <QNetworkAccessManager>
#include <QNetworkReply>
#include <QPainter>
#include <QPainterPath>
#include <QParallelAnimationGroup>
#include <QPropertyAnimation>
#include <QPushButton>
#include <QScrollArea>
#include <QScrollBar>
#include <QStyle>
#include <QTimer>
#include <QVariantAnimation>
#include <QVBoxLayout>
#include <QtMath>
#include <algorithm>
#include <cmath>


class AssistantIcons {
public:
    static inline const QString Style = QStringLiteral(
        "QFrame#assistantPanel { background: #1f1f22; border: 1px solid #3a3427; border-radius: 16px; }"
        "QFrame#assistantHead { background: qlineargradient(x1:0,y1:0,x2:1,y2:0, stop:0 #262320, stop:1 #1f1f22); "
        "border: none; border-bottom: 1px solid #2c2c30; border-top-left-radius: 16px; border-top-right-radius: 16px; }"
        "QLabel#assistantAvatar { border-radius: 19px; "
        "background: qlineargradient(x1:0,y1:0,x2:1,y2:1, stop:0 #c4a876, stop:0.5 #ebdcae, stop:1 #c9ad7a); }"
        "QLabel#assistantTitle { font-family: 'Cormorant Garamond', 'Georgia'; font-size: 16pt; font-weight: 600; "
        "color: #e2cf9f; }"
        "QLabel#assistantNote { color: #8f8c86; font-size: 8pt; }"
        "QWidget#assistantThread { background: transparent; }"
        "QLabel[bubble=\"mine\"] { color: #1c1c1e; border-radius: 12px; border-bottom-right-radius: 4px; "
        "padding: 9px 12px; "
        "background: qlineargradient(x1:0,y1:0,x2:1,y2:0, stop:0 #c4a876, stop:0.5 #ebdcae, stop:1 #c9ad7a); }"
        "QLabel[bubble=\"ai\"] { color: #f3f0ea; background: #29292c; border: 1px solid #36363a; border-radius: 12px; "
        "border-bottom-left-radius: 4px; padding: 9px 12px; }"
        "QLabel[bubble=\"typing\"] { background: #29292c; border: 1px solid #36363a; border-radius: 12px; "
        "border-bottom-left-radius: 4px; padding: 8px 12px; }"
        "QLabel[bubble=\"error\"] { color: #f0b9bb; background: #3a2a2e; border: 1px solid #5e3d44; border-radius: 12px; "
        "padding: 9px 12px; }"
        "QPushButton[chip=\"true\"] { text-align: left; background: #242427; border: 1px solid #36363a; border-radius: 10px; "
        "padding: 8px 12px; font-weight: 500; color: #d9d4c8; }"
        "QPushButton[chip=\"true\"]:hover { border-color: #c9b27c; color: #fff7e0; background: #2a2a2d; }"
        "QPushButton[round=\"true\"] { background: transparent; border: none; border-radius: 15px; padding: 0; }"
        "QPushButton[round=\"true\"]:hover { background: #2e2c28; }"
        "QPushButton[round=\"true\"]:pressed { background: #3a3427; }"
        "QFrame#assistantCard { background: #24221e; border: 1px solid #5a4d33; border-radius: 12px; }"
        "QFrame#assistantCard QLabel { background: transparent; border: none; color: #f3f0ea; }"
        "QLabel#cardTitle { color: #c9b27c; font-size: 8pt; font-weight: 700; }"
        "QFrame#assistantAlert { background: #2a2520; border: 1px solid #5a4430; border-left: 3px solid #e0a458; "
        "border-radius: 12px; }"
        "QFrame#assistantAlert QLabel { background: transparent; border: none; color: #f3f0ea; }"
        "QLabel#alertTitle { color: #e0a458; font-size: 8pt; font-weight: 700; }");

    static inline const QString LauncherStyle = QStringLiteral(
        "QPushButton { border: none; border-radius: 28px; color: #1c1c1e; font-size: 15pt; font-weight: 600; "
        "background: qlineargradient(x1:0,y1:0,x2:1,y2:1, stop:0 #c4a876, stop:0.5 #ebdcae, stop:1 #c9ad7a); }"
        "QPushButton:hover { background: qlineargradient(x1:0,y1:0,x2:1,y2:1, stop:0 #d0b684, stop:0.5 #f4e7bc, "
        "stop:1 #d4b988); }");

    static void canvas(int size, QPainter &p, QPixmap &image)
    {
        const qreal ratio = qApp->devicePixelRatio();
        image = QPixmap(QSize(size, size) * ratio);
        image.setDevicePixelRatio(ratio);
        image.fill(Qt::transparent);
        p.begin(&image);
        p.setRenderHint(QPainter::Antialiasing);
        p.translate(size / 2.0, size / 2.0);
        p.scale(size / 24.0, size / 24.0);
    }

    static QPixmap mark(const QColor &color, int size, qreal t = 0)
    {
        QPixmap image;
        QPainter p;
        canvas(size, p, image);
        p.rotate(90 * t);
        p.setOpacity(1 - t);
        QPainterPath shape;
        shape.addRoundedRect(QRectF(-9.5, -8.5, 19, 14), 5.5, 5.5);
        QPainterPath tail;
        tail.moveTo(-5, 4.5);
        tail.lineTo(-7, 10);
        tail.lineTo(1, 4.5);
        tail.closeSubpath();
        p.setPen(QPen(color, 1.9, Qt::SolidLine, Qt::RoundCap, Qt::RoundJoin));
        p.setBrush(Qt::NoBrush);
        p.drawPath(shape.united(tail));
        p.setPen(Qt::NoPen);
        p.setBrush(color);
        for (int i = -1; i <= 1; ++i) {
            p.drawEllipse(QPointF(i * 4.4, -1.5), 1.5, 1.5);
        }
        p.setOpacity(t);
        p.setPen(QPen(color, 2.2, Qt::SolidLine, Qt::RoundCap));
        p.drawLine(QPointF(-6, -6), QPointF(6, 6));
        p.drawLine(QPointF(6, -6), QPointF(-6, 6));
        p.end();
        return image;
    }

    static QPixmap renew(const QColor &color, int size)
    {
        QPixmap image;
        QPainter p;
        canvas(size, p, image);
        p.setPen(QPen(color, 2, Qt::SolidLine, Qt::RoundCap));
        p.drawArc(QRectF(-7, -7, 14, 14), 100 * 16, 290 * 16);
        p.setPen(Qt::NoPen);
        p.setBrush(color);
        p.drawPolygon(QPolygonF({QPointF(-2.5, -10.5), QPointF(3.5, -7), QPointF(-2.5, -3.5)}));
        p.end();
        return image;
    }
};

AdminAssistant::AdminAssistant(ActivityStore &store, EmployeeRepository &people, QWidget *host)
    : QObject(host)
    , store(store)
    , people(people)
    , host(host)
    , net(new QNetworkAccessManager(this))
    , dots(new QTimer(this))
    , reveal(new QTimer(this))
    , atelier([this](const QString &summary, const QString &title, const AtelierAssistant::Run &run) {
        card(summary, title, run);
    })
{
    launcher = new QPushButton(host);
    launcher->setFixedSize(56, 56);
    launcher->setCursor(Qt::PointingHandCursor);
    launcher->setToolTip(QStringLiteral("Assistant AUREA"));
    launcher->setIcon(QIcon(AssistantIcons::mark(QColor("#1c1c1e"), 26)));
    launcher->setIconSize(QSize(26, 26));
    launcher->setStyleSheet(AssistantIcons::LauncherStyle);
    auto *glow = new QGraphicsDropShadowEffect(launcher);
    glow->setOffset(0, 4);
    glow->setColor(QColor(201, 178, 124, 130));
    launcher->setGraphicsEffect(glow);
    auto *breath = new QPropertyAnimation(glow, "blurRadius", this);
    breath->setDuration(2800);
    breath->setKeyValueAt(0, 16.0);
    breath->setKeyValueAt(0.5, 34.0);
    breath->setKeyValueAt(1, 16.0);
    breath->setEasingCurve(QEasingCurve::InOutSine);
    breath->setLoopCount(-1);
    breath->start();
    connect(launcher, &QPushButton::clicked, this, &AdminAssistant::toggle);

    shade = new QFrame(host);
    shade->setStyleSheet(QStringLiteral("background: #1f1f22; border-radius: 16px;"));
    auto *shadow = new QGraphicsDropShadowEffect(shade);
    shadow->setBlurRadius(44);
    shadow->setOffset(0, 12);
    shadow->setColor(QColor(0, 0, 0, 170));
    shade->setGraphicsEffect(shadow);
    shade->hide();

    panel = new QFrame(host);
    panel->setObjectName("assistantPanel");
    panel->setStyleSheet(AssistantIcons::Style);
    panel->hide();
    auto *column = new QVBoxLayout(panel);
    column->setContentsMargins(0, 0, 0, 0);
    column->setSpacing(0);

    auto *head = new QFrame;
    head->setObjectName("assistantHead");
    auto *headRow = new QHBoxLayout(head);
    headRow->setContentsMargins(16, 14, 10, 12);
    headRow->setSpacing(12);
    auto *avatar = new QLabel;
    avatar->setObjectName("assistantAvatar");
    avatar->setFixedSize(38, 38);
    avatar->setAlignment(Qt::AlignCenter);
    avatar->setPixmap(AssistantIcons::mark(QColor("#1c1c1e"), 22));
    headRow->addWidget(avatar);
    auto *titles = new QVBoxLayout;
    titles->setSpacing(0);
    auto *title = new QLabel(QStringLiteral("Assistant AUREA"));
    title->setObjectName("assistantTitle");
    auto *note = new QLabel(QStringLiteral("<span style='color:#7fc08a'>●</span>&nbsp; En ligne · actions à confirmer"));
    note->setObjectName("assistantNote");
    titles->addWidget(title);
    titles->addWidget(note);
    headRow->addLayout(titles, 1);
    auto *reset = new QPushButton;
    reset->setIcon(QIcon(AssistantIcons::renew(QColor("#b9b4a8"), 18)));
    reset->setToolTip(QStringLiteral("Nouvelle conversation"));
    auto *close = new QPushButton;
    close->setIcon(QIcon(AssistantIcons::mark(QColor("#b9b4a8"), 18, 1)));
    close->setToolTip(QStringLiteral("Fermer"));
    for (QPushButton *b : {reset, close}) {
        b->setProperty("round", true);
        b->setFixedSize(30, 30);
        b->setIconSize(QSize(18, 18));
        b->setCursor(Qt::PointingHandCursor);
        headRow->addWidget(b);
    }
    connect(reset, &QPushButton::clicked, this, &AdminAssistant::clear);
    connect(close, &QPushButton::clicked, this, &AdminAssistant::toggle);
    column->addWidget(head);

    scroll = new QScrollArea;
    scroll->setWidgetResizable(true);
    scroll->setHorizontalScrollBarPolicy(Qt::ScrollBarAlwaysOff);
    connect(scroll->verticalScrollBar(), &QScrollBar::rangeChanged, scroll, [this](int, int max) {
        scroll->verticalScrollBar()->setValue(max);
    });
    column->addWidget(scroll, 1);

    suggestions = new QWidget;
    auto *chips = new QVBoxLayout(suggestions);
    chips->setContentsMargins(16, 4, 16, 8);
    chips->setSpacing(6);
    for (const QString &s : AssistantText::Suggestions) {
        auto *chip = new QPushButton(s);
        chip->setProperty("chip", true);
        chip->setCursor(Qt::PointingHandCursor);
        chips->addWidget(chip);
        connect(chip, &QPushButton::clicked, this, [this, s] {
            ask(s);
        });
    }
    column->addWidget(suggestions);

    auto *bar = new QHBoxLayout;
    bar->setContentsMargins(14, 8, 14, 14);
    bar->setSpacing(8);
    input = new QLineEdit;
    input->setPlaceholderText(QStringLiteral("Posez une question sur AUREA…"));
    input->setMaxLength(1000);
    send = new QPushButton(QStringLiteral("Envoyer"));
    send->setProperty("primary", true);
    send->setCursor(Qt::PointingHandCursor);
    send->setEnabled(false);
    bar->addWidget(input, 1);
    bar->addWidget(send);
    column->addLayout(bar);
    connect(input, &QLineEdit::textChanged, this, [this](const QString &text) {
        send->setEnabled(busy || !text.trimmed().isEmpty());
    });
    connect(input, &QLineEdit::returnPressed, this, [this] {
        ask(input->text());
    });
    connect(send, &QPushButton::clicked, this, [this] {
        if (!busy) {
            ask(input->text());
            return;
        }
        stopped = true;
        if (reply) {
            reply->abort();
        }
    });

    connect(dots, &QTimer::timeout, this, [this] {
        ++phase;
        drawDots();
    });
    connect(reveal, &QTimer::timeout, this, &AdminAssistant::step);

    badge = new QLabel(launcher);
    badge->setFixedSize(20, 20);
    badge->move(38, 0);
    badge->setAlignment(Qt::AlignCenter);
    badge->setStyleSheet(QStringLiteral(
        "background: #d9645a; color: #ffffff; border-radius: 10px; font-size: 8pt; font-weight: 700;"));
    badge->hide();
    toast = new QPushButton(host);
    toast->setCursor(Qt::PointingHandCursor);
    toast->setStyleSheet(QStringLiteral(
        "QPushButton { background: #2a2520; color: #f3f0ea; border: 1px solid #5a4430; border-left: 3px solid #e0a458; "
        "border-radius: 12px; padding: 10px 14px; font-weight: 500; text-align: left; }"
        "QPushButton:hover { border-color: #e0a458; }"));
    toast->hide();
    connect(toast, &QPushButton::clicked, this, [this] {
        toast->hide();
        if (!panel->isVisible()) {
            toggle();
        }
    });
    watch = new QTimer(this);
    connect(watch, &QTimer::timeout, this, &AdminAssistant::scan);
    watch->start(60000);
    QTimer::singleShot(4000, this, &AdminAssistant::scan);
    QTimer::singleShot(2500, this, [this] {
        net->connectToHostEncrypted(QString::fromLatin1(AssistantText::Host));
        context();
    });

    host->installEventFilter(this);
    place();
    fresh();
}

void AdminAssistant::fresh()
{
    auto *list = new QWidget;
    list->setObjectName("assistantThread");
    thread = new QVBoxLayout(list);
    thread->setContentsMargins(16, 14, 12, 8);
    thread->setSpacing(10);
    thread->addStretch();
    scroll->setWidget(list);
    history = QJsonArray();
    bubble(AssistantText::Welcome, "ai");
    suggestions->show();
}

bool AdminAssistant::eventFilter(QObject *watched, QEvent *event)
{
    if (watched == host && (event->type() == QEvent::Resize || event->type() == QEvent::Show)) {
        place();
    }
    return QObject::eventFilter(watched, event);
}

void AdminAssistant::place()
{
    const int margin = 26;
    launcher->move(host->width() - launcher->width() - margin, 72);
    const int top = launcher->geometry().bottom() + 16;
    const int w = std::min(430, host->width() - 2 * margin);
    const int h = std::max(260, std::min(660, host->height() - top - 18));
    panel->setGeometry(host->width() - w - margin, top, w, h);
    for (QLabel *label : panel->findChildren<QLabel *>()) {
        if (label->property("bubble").isValid()) {
            label->setMaximumWidth(w - 80);
        }
    }
    panel->raise();
    launcher->raise();
    shade->setGeometry(panel->geometry());
    shade->stackUnder(panel);
}

void AdminAssistant::toggle()
{
    const bool opening = !panel->isVisible();
    place();
    shade->hide();
    toast->hide();
    if (opening) {
        unread = 0;
        badge->hide();
    }
    auto *morph = new QVariantAnimation(launcher);
    morph->setDuration(Motion::Slow);
    morph->setEasingCurve(QEasingCurve::OutBack);
    morph->setStartValue(opening ? 0.0 : 1.0);
    morph->setEndValue(opening ? 1.0 : 0.0);
    connect(morph, &QVariantAnimation::valueChanged, launcher, [this](const QVariant &v) {
        launcher->setIcon(QIcon(AssistantIcons::mark(QColor("#1c1c1e"), 26, std::clamp(v.toDouble(), 0.0, 1.0))));
    });
    morph->start(QAbstractAnimation::DeleteWhenStopped);
    auto *pulse = new QPropertyAnimation(launcher, "iconSize", launcher);
    pulse->setDuration(Motion::Slow);
    pulse->setKeyValueAt(0, QSize(26, 26));
    pulse->setKeyValueAt(0.4, QSize(20, 20));
    pulse->setKeyValueAt(1, QSize(26, 26));
    pulse->setEasingCurve(QEasingCurve::OutCubic);
    pulse->start(QAbstractAnimation::DeleteWhenStopped);
    auto *fade = new QGraphicsOpacityEffect(panel);
    panel->setGraphicsEffect(fade);
    auto *group = new QParallelAnimationGroup(panel);
    auto *opacity = new QPropertyAnimation(fade, "opacity");
    opacity->setDuration(opening ? Motion::Base : Motion::Quick);
    opacity->setStartValue(opening ? 0.0 : 1.0);
    opacity->setEndValue(opening ? 1.0 : 0.0);
    auto *slide = new QPropertyAnimation(panel, "pos");
    slide->setDuration(opening ? Motion::Slow : Motion::Base);
    slide->setEasingCurve(opening ? QEasingCurve::OutBack : QEasingCurve::InCubic);
    const QPoint rest = panel->pos(), low = rest - QPoint(0, 28);
    slide->setStartValue(opening ? low : rest);
    slide->setEndValue(opening ? rest : low);
    group->addAnimation(opacity);
    group->addAnimation(slide);
    connect(group, &QAbstractAnimation::finished, panel, [this, opening, rest] {
        panel->move(rest);
        if (!opening) {
            panel->hide();
            return;
        }
        panel->setGraphicsEffect(nullptr);
        shade->setGeometry(panel->geometry());
        shade->show();
        shade->stackUnder(panel);
        input->setFocus();
        net->connectToHostEncrypted(QString::fromLatin1(AssistantText::Host));
        context();
    });
    if (opening) {
        panel->show();
        panel->raise();
        launcher->raise();
    }
    group->start(QAbstractAnimation::DeleteWhenStopped);
}

void AdminAssistant::clear()
{
    if (busy) {
        return;
    }
    auto *fade = new QGraphicsOpacityEffect(scroll->widget());
    scroll->widget()->setGraphicsEffect(fade);
    auto *out = new QPropertyAnimation(fade, "opacity", scroll->widget());
    out->setDuration(Motion::Quick);
    out->setStartValue(1.0);
    out->setEndValue(0.0);
    connect(out, &QAbstractAnimation::finished, this, &AdminAssistant::fresh, Qt::QueuedConnection);
    out->start(QAbstractAnimation::DeleteWhenStopped);
}

QLabel *AdminAssistant::bubble(const QString &text, const QString &kind)
{
    auto *label = new QLabel;
    label->setProperty("bubble", kind);
    label->setWordWrap(kind != "typing");
    label->setTextFormat(kind == "ai" ? Qt::MarkdownText : Qt::PlainText);
    label->setTextInteractionFlags(Qt::TextSelectableByMouse);
    label->setText(text);
    label->setMaximumWidth(std::max(220, panel->width() - 80));
    auto *row = new QHBoxLayout;
    if (kind == "mine") {
        row->addStretch();
    }
    row->addWidget(label);
    if (kind != "mine") {
        row->addStretch();
    }
    thread->insertLayout(thread->count() - 1, row);
    auto *fade = new QGraphicsOpacityEffect(label);
    label->setGraphicsEffect(fade);
    auto *in = new QPropertyAnimation(fade, "opacity", label);
    in->setDuration(Motion::Base);
    in->setEasingCurve(QEasingCurve::OutCubic);
    in->setStartValue(0.0);
    in->setEndValue(1.0);
    connect(in, &QAbstractAnimation::finished, label, [label] {
        label->setGraphicsEffect(nullptr);
    });
    in->start(QAbstractAnimation::DeleteWhenStopped);
    return label;
}

void AdminAssistant::drawDots()
{
    if (!typing) {
        return;
    }
    const qreal ratio = typing->devicePixelRatioF();
    QPixmap image(QSize(40, 16) * ratio);
    image.setDevicePixelRatio(ratio);
    image.fill(Qt::transparent);
    QPainter p(&image);
    p.setRenderHint(QPainter::Antialiasing);
    p.setPen(Qt::NoPen);
    for (int i = 0; i < 3; ++i) {
        const double t = std::fmod(phase / 32.0 - i * 0.15 + 1.0, 1.0);
        const double lift = t < 0.45 ? std::sin(t / 0.45 * M_PI) : 0.0;
        QColor color("#c9b27c");
        color.setAlphaF(0.35 + 0.65 * lift);
        p.setBrush(color);
        p.drawEllipse(QPointF(7 + i * 13, 10 - 4.5 * lift), 3.3, 3.3);
    }
    typing->setPixmap(image);
}

void AdminAssistant::dropTyping()
{
    if (!typing) {
        return;
    }
    for (int i = 0; i < thread->count(); ++i) {
        QLayout *row = thread->itemAt(i)->layout();
        if (row && row->indexOf(typing) >= 0) {
            delete thread->takeAt(i);
            break;
        }
    }
    typing->deleteLater();
    typing = nullptr;
    dots->stop();
}

void AdminAssistant::alert(const QString &text, const QString &action)
{
    auto *frame = new QFrame;
    frame->setObjectName("assistantAlert");
    auto *box = new QVBoxLayout(frame);
    box->setContentsMargins(14, 10, 14, 10);
    box->setSpacing(6);
    auto *title = new QLabel(QStringLiteral("ALERTE · ") + QTime::currentTime().toString("HH:mm"));
    title->setObjectName("alertTitle");
    auto *body = new QLabel(tidy(text));
    body->setTextFormat(Qt::MarkdownText);
    body->setWordWrap(true);
    box->addWidget(title);
    box->addWidget(body);
    if (!action.isEmpty()) {
        auto *chip = new QPushButton(QStringLiteral("➜ ") + action);
        chip->setProperty("chip", true);
        chip->setSizePolicy(QSizePolicy::Ignored, QSizePolicy::Fixed);
        chip->setCursor(Qt::PointingHandCursor);
        box->addWidget(chip);
        connect(chip, &QPushButton::clicked, this, [this, action] {
            ask(action);
        });
    }
    auto *line = new QHBoxLayout;
    line->addWidget(frame);
    thread->insertLayout(thread->count() - 1, line);
    if (panel->isVisible()) {
        return;
    }
    ++unread;
    badge->setText(unread > 9 ? QStringLiteral("9+") : QString::number(unread));
    badge->show();
    toast->setText(QString(text).section('\n', 0, 0).remove(QStringLiteral("**")));
    toast->adjustSize();
    toast->resize(std::min(toast->width(), 360), toast->height());
    toast->move(host->width() - toast->width() - 26, launcher->geometry().bottom() + 16);
    toast->show();
    toast->raise();
    auto *fade = new QGraphicsOpacityEffect(toast);
    toast->setGraphicsEffect(fade);
    auto *in = new QPropertyAnimation(fade, "opacity", toast);
    in->setKeyValueAt(0, 0.0);
    in->setKeyValueAt(0.06, 1.0);
    in->setKeyValueAt(0.94, 1.0);
    in->setKeyValueAt(1, 0.0);
    in->setDuration(7000);
    connect(in, &QAbstractAnimation::finished, toast, [this] {
        toast->hide();
    });
    in->start(QAbstractAnimation::DeleteWhenStopped);
}

QString AdminAssistant::tidy(const QString &text)
{
    QStringList out;
    for (const QString &line : text.split('\n')) {
        const QString trimmed = line.trimmed();
        if (trimmed.startsWith(QStringLiteral("- ")) || trimmed.startsWith(QStringLiteral("* "))) {
            out << (line.startsWith(' ') ? QStringLiteral("&nbsp;&nbsp;&nbsp;&nbsp;◦&nbsp;") : QStringLiteral("•&nbsp;"))
                    + trimmed.mid(2);
        } else {
            out << line;
        }
    }
    return out.join(QStringLiteral("  \n")).replace(QStringLiteral("  \n  \n"), QStringLiteral("\n\n"));
}

void AdminAssistant::repolish(QWidget *w)
{
    w->style()->unpolish(w);
    w->style()->polish(w);
}
