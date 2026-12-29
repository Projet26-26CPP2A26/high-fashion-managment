#include "badgepage.h"
#include "TransitionAnimation.h"
#include "UiAnimations.h"
#include "ConnectionAnimation.h"
#include "activitystore.h"
#include "badgelink.h"
#include "dialogskin.h"
#include "virtualboard.h"
#include <QClipboard>
#include <QComboBox>
#include <QDateTime>
#include <QFrame>
#include <QGridLayout>
#include <QGuiApplication>
#include <QHBoxLayout>
#include <QLabel>
#include <QLineEdit>
#include <QPushButton>
#include <QScrollArea>
#include <QSerialPortInfo>
#include <QTimer>
#include <QVBoxLayout>
#include <algorithm>
#include <functional>

class BadgeWidgets {
public:
    static QFrame *card(QLayout *content)
    {
        auto *frame = new QFrame;
        frame->setProperty("card", true);
        content->setContentsMargins(18, 14, 18, 14);
        frame->setLayout(content);
        return frame;
    }

    static QLabel *label(const QString &text, const char *role)
    {
        auto *l = new QLabel(text);
        l->setProperty(role, true);
        l->setTextFormat(Qt::PlainText);
        return l;
    }

    static QLabel *hintLabel(const QString &text)
    {
        QLabel *l = label(text, "muted");
        l->setWordWrap(true);
        return l;
    }

    static QLabel *value()
    {
        auto *l = new QLabel(QStringLiteral("—"));
        l->setTextFormat(Qt::PlainText);
        l->setTextInteractionFlags(Qt::TextSelectableByMouse);
        l->setWordWrap(true);
        l->setStyleSheet("color:#f3f0ea;font-weight:600;");
        return l;
    }
};

BadgePage::BadgePage(EmployeeRepository &repository, ActivityStore &store, QWidget *parent)
    : QWidget(parent)
    , m_repository(repository)
    , m_store(store)
{
    auto *root = new QHBoxLayout(this);
    root->setContentsMargins(0, 0, 0, 0);
    root->setSpacing(16);

    auto *left = new QVBoxLayout;
    left->setSpacing(14);
    auto *link = new QVBoxLayout;
    link->setSpacing(9);
    m_state = BadgeWidgets::label(QStringLiteral("Non connectée"), "muted");
    m_light = new LinkLight;
    auto *stateRow = new QHBoxLayout;
    stateRow->setSpacing(6);
    stateRow->addWidget(BadgeWidgets::label(QStringLiteral("Lecteur de badges"), "section"));
    stateRow->addStretch();
    stateRow->addWidget(m_light);
    stateRow->addWidget(m_state);
    link->addLayout(stateRow);
    m_ports = new QComboBox;
    auto *reload = new QPushButton(QStringLiteral("Actualiser"));
    m_connect = new QPushButton(QStringLiteral("Connecter"));
    m_connect->setProperty("primary", true);
    auto *linkRow = new QHBoxLayout;
    linkRow->addWidget(m_ports, 1);
    linkRow->addWidget(reload);
    linkRow->addWidget(m_connect);
    link->addLayout(linkRow);
    m_cards << BadgeWidgets::card(link);
    left->addWidget(m_cards.last());

    auto *screen = new QVBoxLayout;
    screen->setSpacing(9);
    screen->addWidget(BadgeWidgets::label(QStringLiteral("Afficheur"), "section"));
    m_board = new VirtualBoard;
    screen->addWidget(m_board, 1);
    m_cards << BadgeWidgets::card(screen);
    left->addWidget(m_cards.last(), 1);
    root->addLayout(left, 2);

    auto *tools = new QVBoxLayout;
    tools->setSpacing(14);

    auto *assignBox = new QVBoxLayout;
    assignBox->setSpacing(9);
    assignBox->addWidget(BadgeWidgets::label(QStringLiteral("Associer un badge"), "section"));
    m_people = new QComboBox;
    m_uid = new QLineEdit;
    m_uid->setMaxLength(30);
    m_uid->setPlaceholderText(QStringLiteral("Numéro du badge, ex. 04A1B2C3"));
    auto *last = new QPushButton(QStringLiteral("Dernier lu"));
    auto *assignButton = new QPushButton(QStringLiteral("Associer"));
    assignButton->setProperty("primary", true);
    auto *releaseButton = new QPushButton(QStringLiteral("Retirer"));
    releaseButton->setProperty("danger", true);
    auto *fields = new QHBoxLayout;
    fields->addWidget(m_people, 1);
    fields->addWidget(m_uid, 1);
    auto *buttons = new QHBoxLayout;
    buttons->addWidget(last);
    buttons->addStretch();
    buttons->addWidget(releaseButton);
    buttons->addWidget(assignButton);
    m_hint = BadgeWidgets::hintLabel(QString());
    m_hint->hide();
    assignBox->addLayout(fields);
    assignBox->addLayout(buttons);
    assignBox->addWidget(m_hint);
    m_cards << BadgeWidgets::card(assignBox);
    tools->addWidget(m_cards.last());

    auto *programBox = new QVBoxLayout;
    programBox->setSpacing(9);
    programBox->addWidget(BadgeWidgets::label(QStringLiteral("Programmer une carte"), "section"));
    m_target = new QComboBox;
    m_program = new QPushButton(QStringLiteral("Programmer"));
    m_program->setProperty("primary", true);
    auto *programRow = new QHBoxLayout;
    programRow->addWidget(m_target, 1);
    programRow->addWidget(m_program);
    programBox->addLayout(programRow);
    m_progHint = BadgeWidgets::hintLabel(QStringLiteral("Choisissez le titulaire puis posez une carte sur le lecteur."));
    programBox->addWidget(m_progHint);
    m_cards << BadgeWidgets::card(programBox);
    tools->addWidget(m_cards.last());

    auto *identifyBox = new QVBoxLayout;
    identifyBox->setSpacing(9);
    auto *identifyHead = new QHBoxLayout;
    identifyHead->addWidget(BadgeWidgets::label(QStringLiteral("Identifier un badge"), "section"));
    identifyHead->addStretch();
    m_identify = new QPushButton(QStringLiteral("Lire un badge"));
    identifyHead->addWidget(m_identify);
    identifyBox->addLayout(identifyHead);
    auto *grid = new QGridLayout;
    grid->setHorizontalSpacing(16);
    grid->setVerticalSpacing(6);
    m_owner = BadgeWidgets::value();
    m_number = BadgeWidgets::value();
    m_content = BadgeWidgets::value();
    grid->addWidget(BadgeWidgets::label(QStringLiteral("Titulaire"), "muted"), 0, 0);
    grid->addWidget(m_owner, 0, 1);
    grid->addWidget(BadgeWidgets::label(QStringLiteral("Numéro"), "muted"), 1, 0);
    grid->addWidget(m_number, 1, 1);
    grid->addWidget(BadgeWidgets::label(QStringLiteral("Contenu"), "muted"), 2, 0);
    grid->addWidget(m_content, 2, 1);
    grid->setColumnStretch(1, 1);
    identifyBox->addLayout(grid);
    m_identifyHint = BadgeWidgets::hintLabel(QStringLiteral("Posez un badge pour savoir à qui il appartient."));
    identifyBox->addWidget(m_identifyHint);
    m_cards << BadgeWidgets::card(identifyBox);
    tools->addWidget(m_cards.last());

    auto *copyBox = new QVBoxLayout;
    copyBox->setSpacing(9);
    copyBox->addWidget(BadgeWidgets::label(QStringLiteral("Copier un badge"), "section"));
    m_copy = new QPushButton(QStringLiteral("Copier un badge"));
    m_paste = new QPushButton(QStringLiteral("Coller sur une carte"));
    m_paste->setProperty("primary", true);
    auto *copyRow = new QHBoxLayout;
    copyRow->addWidget(m_copy);
    copyRow->addStretch();
    copyRow->addWidget(m_paste);
    copyBox->addLayout(copyRow);
    m_copyHint = BadgeWidgets::hintLabel(QString());
    copyBox->addWidget(m_copyHint);
    m_cards << BadgeWidgets::card(copyBox);
    tools->addWidget(m_cards.last());

    auto *formatBox = new QVBoxLayout;
    formatBox->setSpacing(9);
    auto *formatHead = new QHBoxLayout;
    formatHead->addWidget(BadgeWidgets::label(QStringLiteral("Formater un badge"), "section"));
    formatHead->addStretch();
    m_format = new QPushButton(QStringLiteral("Formater"));
    m_format->setProperty("danger", true);
    formatHead->addWidget(m_format);
    formatBox->addLayout(formatHead);
    m_formatHint = BadgeWidgets::hintLabel(QStringLiteral("Efface la carte et la libère de son titulaire."));
    formatBox->addWidget(m_formatHint);
    m_cards << BadgeWidgets::card(formatBox);
    tools->addWidget(m_cards.last());
    tools->addStretch();
    tools->setContentsMargins(0, 0, 8, 0);

    auto *toolsHost = new QWidget;
    toolsHost->setObjectName("badgeColumn");
    toolsHost->setStyleSheet(QStringLiteral("QWidget#badgeColumn { background: transparent; }"));
    toolsHost->setLayout(tools);
    auto *scroller = new QScrollArea;
    scroller->setWidget(toolsHost);
    scroller->setWidgetResizable(true);
    scroller->setFrameShape(QFrame::NoFrame);
    scroller->setHorizontalScrollBarPolicy(Qt::ScrollBarAlwaysOff);
    scroller->viewport()->setAutoFillBackground(false);
    scroller->setMinimumWidth(460);
    root->addWidget(scroller, 3);

    m_countdown = new QTimer(this);
    m_countdown->setInterval(1000);
    connect(m_countdown, &QTimer::timeout, this, [this] {
        if (--m_left <= 0) {
            BadgeLink::instance().send(QStringLiteral("STOP"));
            stop(false, QStringLiteral("Aucun badge présenté : opération annulée."));
            return;
        }
        m_toolButton->setText(QStringLiteral("Annuler (%1 s)").arg(m_left));
    });

    connect(reload, &QPushButton::clicked, this, &BadgePage::refreshPorts);
    connect(m_connect, &QPushButton::clicked, this, &BadgePage::toggleSerial);
    connect(&BadgeLink::instance(), &BadgeLink::stateChanged, this, &BadgePage::showLink);
    BadgeService::setAdmin(m_store.setting(QStringLiteral("admin_badge")));
    BadgeLink::instance().receiver = [this](const QString &line) {
        return handle(line, true);
    };
    connect(&m_service, &BadgeService::scanned, this, [this](int id, bool arrival) {
        if (arrival) {
            m_repository.clockIn(id);
        } else {
            m_repository.clockOut(id);
        }
        emit passed(id, arrival);
        emit attendanceChanged();
    });
    connect(&m_service, &BadgeService::refused, this, [this](const QString &) {
        m_store.addEntry(
            QString(), QStringLiteral("Test accès non autorisé"), QStringLiteral("BADGE"), QStringLiteral("REFUSE"));
    });
    connect(&m_service, &BadgeService::changed, this, &BadgePage::refresh);
    m_board->scan = [this](const QString &uid) {
        QTimer::singleShot(Motion::Base, this, [this, uid] {
            virtualScan(uid);
        });
    };

    connect(last, &QPushButton::clicked, this, [this] {
        m_uid->setText(m_service.lastUid());
    });
    connect(m_people, &QComboBox::currentIndexChanged, this, [this] {
        if (m_ready) {
            const int id = m_people->currentData().toInt();
            m_uid->setText(id < 0 ? BadgeService::admin() : m_service.badgeOf(id));
        }
    });
    connect(assignButton, &QPushButton::clicked, this, [this] {
        const int id = m_people->currentData().toInt();
        const QString uid = BadgeService::normalize(m_uid->text());
        if (id < 0) {
            const bool free = !uid.isEmpty() && !m_service.employeeOf(uid);
            if (free) {
                m_store.saveSetting(QStringLiteral("admin_badge"), uid);
                BadgeService::setAdmin(uid);
                refresh();
            }
            report(free,
                free ? QStringLiteral("Badge du responsable enregistré.")
                     : QStringLiteral("Badge invalide ou déjà associé à un employé."));
            return;
        }
        if (!uid.isEmpty() && uid == BadgeService::admin()) {
            report(false, QStringLiteral("Ce badge appartient au responsable RH."));
            return;
        }
        const bool ok = id > 0 && m_service.assign(m_uid->text(), id);
        report(ok, ok ? QStringLiteral("Badge associé.") : m_service.error());
    });
    connect(releaseButton, &QPushButton::clicked, this, [this] {
        if (m_people->currentData().toInt() < 0) {
            m_store.saveSetting(QStringLiteral("admin_badge"), QStringLiteral("-"));
            BadgeService::setAdmin(QStringLiteral("-"));
            m_uid->clear();
            refresh();
            report(true, QStringLiteral("Badge retiré."));
            return;
        }
        const bool ok = m_service.release(m_people->currentData().toInt());
        if (ok) {
            m_uid->clear();
        }
        report(ok, ok ? QStringLiteral("Badge retiré.") : m_service.error());
    });

    const auto toolButton = [this](QPushButton *button, Tool tool, const std::function<int()> &target) {
        connect(button, &QPushButton::clicked, this, [this, tool, target] {
            if (m_tool == tool) {
                BadgeLink::instance().send(QStringLiteral("STOP"));
                stop(false, QStringLiteral("Opération annulée."));
                return;
            }
            start(tool, target ? target() : 0);
        });
    };
    toolButton(m_program, Program, [this] {
        return m_target->currentData().toInt();
    });
    toolButton(m_identify, Identify, nullptr);
    toolButton(m_copy, Copy, nullptr);
    toolButton(m_paste, Paste, [this] {
        return m_store.setting(QStringLiteral("badge_copy")).section('|', 0, 0).toInt();
    });
    toolButton(m_format, Format, nullptr);

    refreshPorts();
    showLink();
    showCopy();
}

BadgePage::~BadgePage()
{
    BadgeLink::instance().receiver = nullptr;
}

QHash<int, bool> BadgePage::holders()
{
    QHash<int, bool> out;
    for (const auto &b : m_service.badges()) {
        MorphOverlay::breathe();
        const int id = m_service.employeeOf(b.first);
        if (id) {
            out.insert(id, m_service.inside(id));
        }
    }
    return out;
}

void BadgePage::say(QLabel *hint, int tone, const QString &text)
{
    static const char *colors[] = {"", "color:#7fc08a", "color:#f0b9bb", "color:#e0a458"};
    hint->setStyleSheet(QString::fromLatin1(colors[tone]));
    hint->setText(text);
    hint->show();
    if (isVisible()) {
        Fx::reveal(hint, 0, Motion::Base);
    }
}

void BadgePage::report(bool ok, const QString &text)
{
    say(m_hint, ok ? 1 : 2, text);
    if (!ok && isVisible()) {
        Fx::shake(m_uid);
    }
}

void BadgePage::fillPeople(QComboBox *box)
{
    const int keep = box->currentData().toInt();
    box->clear();
    box->addItem(QStringLiteral("Responsable RH (administrateur)"), -1);
    const QVector<Employee> people = m_repository.loadEmployees();
    for (const Employee &e : people) {
        box->addItem(e.name() + QStringLiteral(" · ") + e.reference(), e.id());
    }
    box->setCurrentIndex(std::max(0, box->findData(keep)));
}

void BadgePage::enter()
{
    m_ready = m_service.ready();
    if (!m_ready) {
        report(false, QStringLiteral("Tables des badges absentes : lancez CreateDatabase.bat."));
        return;
    }
    if (m_store.setting(QStringLiteral("scans_imported")).isEmpty()) {
        const QVector<BadgeScan> old = m_service.scans();
        for (auto it = old.rbegin(); it != old.rend(); ++it) {
            m_store.addEntry(QString(), it->name.isEmpty() ? QStringLiteral("Test accès non autorisé") : it->name,
                QStringLiteral("BADGE"), it->kind, QString(), it->at);
        }
        m_store.saveSetting(QStringLiteral("scans_imported"), QStringLiteral("1"));
    }
    fillPeople(m_people);
    fillPeople(m_target);
    refreshPorts();
    refresh();
    showCopy();
    int delay = Motion::Step;
    for (QWidget *w : std::as_const(m_cards)) {
        Fx::reveal(w, delay);
        delay += Motion::Step;
    }
}

void BadgePage::refreshPorts()
{
    if (!BadgeLink::instance().idle()) {
        if (m_ports->count()) {
            return;
        }
    }
    m_ports->clear();
    const QList<QSerialPortInfo> ports = QSerialPortInfo::availablePorts();
    for (const QSerialPortInfo &info : ports) {
        m_ports->addItem(info.portName() + QStringLiteral(" · ")
                + (info.description().isEmpty() ? QStringLiteral("port série") : info.description()),
            info.portName());
    }
    m_ports->addItem(QStringLiteral("Wokwi · simulateur"), QStringLiteral("wokwi"));
    m_connect->setEnabled(true);
}

void BadgePage::toggleSerial()
{
    BadgeLink &link = BadgeLink::instance();
    if (!link.idle()) {
        link.disconnectLink();
        return;
    }
    const QString port = m_ports->currentData().toString();
    if (port == "wokwi") {
        link.connectWokwi();
    } else if (!link.connectSerial(port)) {
        Fx::shake(m_cards.first());
    }
}

void BadgePage::showLink()
{
    const BadgeLink &link = BadgeLink::instance();
    m_light->setState(LinkLight::State(link.state()));
    m_connect->setText(link.state() == BadgeLink::On ? QStringLiteral("Déconnecter")
            : link.state() == BadgeLink::Waiting     ? QStringLiteral("Annuler")
                                                     : QStringLiteral("Connecter"));
    m_state->setText(link.text());
    if (link.state() != BadgeLink::Off && link.text().contains("Wokwi") && m_ports->count()) {
        m_ports->setCurrentIndex(std::max(0, m_ports->findData(QStringLiteral("wokwi"))));
    }
}

void BadgePage::start(Tool tool, int employeeId)
{
    if (m_tool != Idle) {
        return;
    }
    if ((tool == Program || tool == Paste) && employeeId == 0) {
        return;
    }
    if (tool == Format
        && !DialogSkin::ask(this, QStringLiteral("Formater un badge ?"),
            QStringLiteral("La prochaine carte posée sera effacée et retirée de son titulaire."),
            QStringLiteral("Formater"), QStringLiteral("Annuler"))) {
        return;
    }
    m_tool = tool;
    m_toolId = employeeId;
    m_toolButton = tool == Program ? m_program
        : tool == Identify         ? m_identify
        : tool == Copy             ? m_copy
        : tool == Paste            ? m_paste
                                   : m_format;
    m_toolHint = tool == Program ? m_progHint
        : tool == Identify       ? m_identifyHint
        : tool == Format         ? m_formatHint
                                 : m_copyHint;
    m_toolText = m_toolButton->text();
    if (tool == Program || tool == Paste) {
        if (tool == Program) {
            m_target->setCurrentIndex(std::max(0, m_target->findData(employeeId)));
        }
        m_toolName = employeeId < 0
            ? QStringLiteral("Admin")
            : BadgeService::plain(m_repository.findEmployee(employeeId).name().section(' ', 0, 0), 10);
        BadgeLink::instance().send(QStringLiteral("PROG;%1;%2")
                .arg(m_toolName, employeeId < 0 ? QStringLiteral("ADMIN") : QString::number(employeeId)));
    } else {
        BadgeLink::instance().send(tool == Format ? QStringLiteral("FMT") : QStringLiteral("READ"));
    }
    for (QPushButton *b : {m_program, m_identify, m_copy, m_paste, m_format}) {
        b->setEnabled(b == m_toolButton);
    }
    m_target->setEnabled(false);
    m_left = 30;
    m_toolButton->setText(QStringLiteral("Annuler (30 s)"));
    m_countdown->start();
    say(m_toolHint, 3,
        BadgeLink::instance().state() == BadgeLink::On
            ? QStringLiteral("Posez le badge sur le lecteur…")
            : QStringLiteral("Lecteur non connecté : utilisez l'afficheur ou connectez l'Arduino."));
}

void BadgePage::stop(bool ok, const QString &text)
{
    if (m_tool == Idle) {
        return;
    }
    m_countdown->stop();
    m_tool = Idle;
    m_toolButton->setText(m_toolText);
    for (QPushButton *b : {m_program, m_identify, m_copy, m_format}) {
        b->setEnabled(true);
    }
    m_target->setEnabled(true);
    showCopy();
    say(m_toolHint, ok ? 1 : 2, text);
}

QString BadgePage::ownerOf(const QString &uid, int *id)
{
    int owner = 0;
    QString text = QStringLiteral("Aucun titulaire");
    if (!uid.isEmpty() && uid == BadgeService::admin()) {
        owner = -1;
        text = QStringLiteral("Responsable RH (administrateur)");
    } else if ((owner = m_service.employeeOf(uid))) {
        const Employee e = m_repository.findEmployee(owner);
        text = e.name() + QStringLiteral(" · ") + e.reference();
    }
    if (id) {
        *id = owner;
    }
    return text;
}

void BadgePage::showCopy()
{
    const QString copy = m_store.setting(QStringLiteral("badge_copy"));
    const int id = copy.section('|', 0, 0).toInt();
    m_paste->setEnabled(m_tool == Idle && id != 0);
    if (m_tool != Idle) {
        return;
    }
    if (copy.isEmpty()) {
        say(m_copyHint, 0, QStringLiteral("Aucun badge copié. Copiez un badge pour le coller ensuite sur une autre carte."));
        return;
    }
    say(m_copyHint, 0,
        QStringLiteral("Copie enregistrée : %1 · carte %2").arg(copy.section('|', 2, 2), copy.section('|', 1, 1))
            + (id ? QString() : QStringLiteral(" (sans titulaire, rien à coller)")));
}

QString BadgePage::toolScan(const QString &line)
{
    const QString body = line.mid(line.indexOf(QStringLiteral("BADGE:")) + 6);
    const QString uid = BadgeService::normalize(body.section(';', 0, 0));
    if (uid.isEmpty()) {
        say(m_toolHint, 2, QStringLiteral("Badge illisible, réessayez."));
        return QStringLiteral("NO;Illisible");
    }
    if (m_tool == Program || m_tool == Paste) {
        const QString who =
            m_toolId < 0 ? QStringLiteral("le responsable RH") : m_repository.findEmployee(m_toolId).name();
        if (m_toolId > 0 && uid == BadgeService::admin()) {
            say(m_toolHint, 2, QStringLiteral("Carte réservée au responsable RH : formatez-la d'abord."));
            return QStringLiteral("NO;Carte admin");
        }
        if (m_toolId < 0) {
            if (m_service.employeeOf(uid)) {
                say(m_toolHint, 2, QStringLiteral("Cette carte appartient à un employé : formatez-la d'abord."));
                return QStringLiteral("NO;Deja attribuee");
            }
            m_store.saveSetting(QStringLiteral("admin_badge"), uid);
            BadgeService::setAdmin(uid);
        } else if (!m_service.assign(uid, m_toolId)) {
            say(m_toolHint, 2, m_service.error());
            return QStringLiteral("NO;Deja attribuee");
        }
        const bool paste = m_tool == Paste;
        stop(true, paste ? QStringLiteral("Copie collée : carte %1 programmée pour %2. L'ancienne carte est désactivée.")
                               .arg(uid, who)
                         : QStringLiteral("Carte %1 programmée pour %2.").arg(uid, who));
        refresh();
        return QStringLiteral("INSCRIT;") + m_toolName;
    }
    if (m_tool == Format) {
        int id = 0;
        ownerOf(uid, &id);
        if (id < 0) {
            m_store.saveSetting(QStringLiteral("admin_badge"), QStringLiteral("-"));
            BadgeService::setAdmin(QStringLiteral("-"));
        } else if (id > 0) {
            m_service.release(id);
        }
        stop(true, QStringLiteral("Badge %1 formaté : la carte est vide et libre.").arg(uid));
        refresh();
        return QStringLiteral("VIDE;");
    }
    int id = 0;
    const QString owner = ownerOf(uid, &id);
    const bool read = body.contains(';');
    const QString first = body.section(';', 1, 1), second = body.section(';', 2, 2);
    const QString content = !read ? QStringLiteral("Non lu (afficheur ou carte protégée)")
        : first.isEmpty() && second.isEmpty() ? QStringLiteral("Vide")
                                              : first + (second.isEmpty() ? QString() : QStringLiteral(" · ") + second);
    m_owner->setText(owner);
    m_number->setText(uid);
    m_content->setText(content);
    const QString shortName = id < 0 ? QStringLiteral("Admin")
        : id                         ? BadgeService::plain(owner.section(' ', 0, 0), 10)
                                     : QStringLiteral("Libre");
    if (m_tool == Copy) {
        m_store.saveSetting(QStringLiteral("badge_copy"),
            QStringLiteral("%1|%2|%3|%4").arg(QString::number(id), uid, owner, content));
        QGuiApplication::clipboard()->setText(QStringLiteral("Badge AUREA\nTitulaire : %1\nNuméro : %2\nContenu : %3\nCopié le : %4")
                .arg(owner, uid, content, QDateTime::currentDateTime().toString("dd/MM/yyyy HH:mm")));
        stop(true, QStringLiteral("Badge copié dans le presse-papiers et enregistré : collez-le sur une autre carte."));
    } else {
        stop(true, id ? QStringLiteral("Badge identifié.") : QStringLiteral("Ce badge n'appartient à personne."));
    }
    return QStringLiteral("LU;") + shortName;
}

QString BadgePage::handle(const QString &line, bool mirror)
{
    const int at = int(line.indexOf(QStringLiteral("BADGE:")));
    if (mirror && leave && m_tool == Idle && at >= 0
        && BadgeService::normalize(line.mid(at + 6).section(';', 0, 0)) == BadgeService::admin()) {
        QTimer::singleShot(Motion::Base, this, leave);
        return QStringLiteral("OUT;Admin;") + QTime::currentTime().toString(QStringLiteral("HH:mm"));
    }
    const QString reply = m_tool != Idle && line.contains(QStringLiteral("BADGE:")) ? toolScan(line.trimmed())
                                                                                    : m_service.receive(line);
    if (mirror && !reply.isEmpty()) {
        m_board->present(BadgeService::normalize(line.mid(line.indexOf(QStringLiteral("BADGE:")) + 6).section(';', 0, 0)));
        QTimer::singleShot(Motion::Base, m_board, [this, reply] {
            m_board->reply(reply, false);
        });
    }
    return reply;
}

QString BadgePage::virtualScan(const QString &uid)
{
    const QString reply = handle(QStringLiteral("BADGE:") + uid);
    m_board->reply(reply);
    return reply;
}

void BadgePage::refresh()
{
    QVector<QPair<QString, QString>> badges = m_service.badges();
    if (BadgeService::admin().size() > 3) {
        badges.prepend(qMakePair(BadgeService::admin(), QStringLiteral("Responsable RH")));
    }
    m_board->setBadges(badges);
}
