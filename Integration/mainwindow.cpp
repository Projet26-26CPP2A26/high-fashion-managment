#include "horloge.h"
#include "mainwindow.h"
#include "LogoAnimation.h"
#include "TransitionAnimation.h"
#include "UiAnimations.h"
#include "bandeau.h"
#include "clientspage.h"
#include "dialogskin.h"
#include "employeespage.h"
#include "icons.h"
#include "materialspage.h"
#include "administrateursdialog.h"
#include "dialogskin.h"
#include "notificationbell.h"
#include "orderspage.h"
#include "productionpage.h"
#include "sectionbar.h"
#include <QButtonGroup>
#include <QCloseEvent>
#include <QDateTime>
#include <QFile>
#include <QHBoxLayout>
#include <QLabel>
#include <QLineEdit>
#include <QLocale>
#include <QPushButton>
#include <QShortcut>
#include <QSignalBlocker>
#include <QStackedWidget>
#include <QTimer>
#include <QVBoxLayout>

MainWindow::MainWindow(ActivityStore &store, QWidget *parent)
    : QMainWindow(parent)
{
    setWindowTitle(QStringLiteral("AUREA — Atelier haute couture"));
    setMinimumSize(1180, 720);
    QFile theme(QStringLiteral(":/theme.qss"));
    if (theme.open(QIODevice::ReadOnly)) {
        setStyleSheet(QString::fromUtf8(theme.readAll()));
    }
    auto *root = new QWidget;
    root->setObjectName("centralwidget");
    setCentralWidget(root);
    auto *layout = new QHBoxLayout(root);
    layout->setContentsMargins(0, 0, 0, 0);
    layout->setSpacing(0);
    m_group = new QButtonGroup(this);
    layout->addWidget(buildSidebar());

    auto *column = new QWidget;
    column->setObjectName("mainColumn");
    auto *rows = new QVBoxLayout(column);
    rows->setContentsMargins(0, 0, 0, 0);
    rows->setSpacing(0);
    rows->addWidget(new Bandeau);
    m_bars = new QStackedWidget;
    m_bars->setObjectName("sectionBars");
    m_bars->setFixedHeight(62);
    rows->addWidget(m_bars);
    rows->addWidget(buildTitleBar());
    m_pages = new QStackedWidget;
    m_pages->setObjectName("content");
    rows->addWidget(m_pages, 1);
    layout->addWidget(column, 1);

    MorphOverlay::breathe();
    m_employees = new EmployeesPage(store);
    addModule(QStringLiteral("Gestion des employés"), Icons::People, [this] {
        return m_employees;
    });
    addModule(QStringLiteral("Gestion des clients"), Icons::Star, [] {
        return new ClientsPage;
    });
    addModule(QStringLiteral("Gestion des commandes"), Icons::Document, [] {
        return new OrdersPage;
    });
    addModule(QStringLiteral("Gestion des matières"), Icons::Scissors, [] {
        return new MaterialsPage;
    });
    addModule(QStringLiteral("Gestion de production"), Icons::Clock, [] {
        return new ProductionPage;
    });

    QVector<QPushButton *> buttons;
    for (QAbstractButton *button : m_group->buttons()) {
        buttons.append(static_cast<QPushButton *>(button));
    }
    Fx::navIndicator(m_sidebar, buttons);
    Fx::fullScreenKey(this);
    auto *clock = new QTimer(this);
    connect(clock, &QTimer::timeout, this, &MainWindow::updateDate);
    clock->start(20000);
    updateDate();
    openModule(0);
    LivingLogo::attach(findChild<QLabel *>("logo"));
}

QFrame *MainWindow::buildSidebar()
{
    m_sidebar = new QFrame;
    m_sidebar->setObjectName("sidebar");
    m_sidebar->setFixedWidth(256);
    auto *column = new QVBoxLayout(m_sidebar);
    column->setContentsMargins(14, 20, 14, 18);
    column->setSpacing(6);
    auto *logo = new QLabel;
    logo->setObjectName("logo");
    logo->setAlignment(Qt::AlignCenter);
    logo->setPixmap(QPixmap(QStringLiteral(":/assets/logo_aurea.png"))
            .scaled(70, 70, Qt::KeepAspectRatio, Qt::SmoothTransformation));
    auto *word = new QLabel(QStringLiteral("AUREA"));
    word->setObjectName("logoWord");
    word->setAlignment(Qt::AlignCenter);
    auto *tagline = new QLabel(QStringLiteral("ATELIER HAUTE COUTURE"));
    tagline->setObjectName("logoTagline");
    tagline->setAlignment(Qt::AlignCenter);
    column->addWidget(logo);
    column->addWidget(word);
    column->addWidget(tagline);
    column->addSpacing(24);
    m_moduleButtons = new QVBoxLayout;
    m_moduleButtons->setSpacing(6);
    column->addLayout(m_moduleButtons);
    column->addStretch();

    const auto action = [this, column](const QString &text, Icons::Kind icon, const std::function<void()> &run) {
        auto *button = new QPushButton(QStringLiteral("  ") + text, m_sidebar);
        button->setProperty("nav", true);
        button->setIcon(Icons::nav(icon));
        button->setIconSize(QSize(20, 20));
        button->setMinimumHeight(44);
        button->setCursor(Qt::PointingHandCursor);
        column->addWidget(button);
        connect(button, &QPushButton::clicked, this, run);
    };
    action(QStringLiteral("Administrateurs"), Icons::People, [this] {
        AdministrateursDialog dialog(this);
        DialogSkin::run(dialog);
    });
    action(QStringLiteral("Aide"), Icons::Help, [this] {
        showHelp();
    });
    action(QStringLiteral("Déconnexion"), Icons::Badge, [this] {
        logout();
    });
    return m_sidebar;
}

QFrame *MainWindow::buildTitleBar()
{
    auto *bar = new QFrame;
    bar->setObjectName("topbar");
    bar->setFixedHeight(76);
    auto *row = new QHBoxLayout(bar);
    row->setContentsMargins(26, 0, 26, 0);
    row->setSpacing(18);
    auto *titles = new QVBoxLayout;
    titles->setSpacing(2);
    m_title = new QLabel;
    m_title->setObjectName("pageTitle");
    m_subtitle = new QLabel;
    m_subtitle->setObjectName("subtitle");
    m_subtitle->setSizePolicy(QSizePolicy::Ignored, QSizePolicy::Preferred);
    titles->addStretch();
    titles->addWidget(m_title);
    titles->addWidget(m_subtitle);
    titles->addStretch();
    m_search = new QLineEdit;
    m_search->setObjectName("globalSearch");
    m_search->setMinimumWidth(200);
    m_search->setMaximumWidth(300);
    m_search->setClearButtonEnabled(true);
    m_search->addAction(QIcon(Icons::pixmap(Icons::Search, QColor("#8f8c86"), 16)), QLineEdit::LeadingPosition);
    connect(m_search, &QLineEdit::textChanged, this, [this](const QString &text) {
        m_modules[m_current].page->search(text);
    });
    m_date = new QLabel;
    m_date->setObjectName("dateLabel");
    row->addLayout(titles, 3);
    row->addWidget(m_search, 1);
    row->addWidget(m_date, 0, Qt::AlignVCenter);
    auto *bell = new NotificationBell;
    connect(bell, &NotificationBell::opened, this, &MainWindow::openNotification);
    row->addWidget(bell);
    return bar;
}

void MainWindow::addModule(const QString &title, int icon, const std::function<ModulePage *()> &create)
{
    const int index = int(m_modules.size());
    Entry entry;
    entry.title = title;
    entry.create = create;
    m_modules.append(entry);
    auto *button = new QPushButton(QStringLiteral("  ") + title, m_sidebar);
    button->setProperty("nav", true);
    button->setCheckable(true);
    button->setIcon(Icons::nav(Icons::Kind(icon)));
    button->setIconSize(QSize(20, 20));
    button->setMinimumHeight(46);
    button->setCursor(Qt::PointingHandCursor);
    m_group->addButton(button, index);
    m_moduleButtons->addWidget(button);
    connect(button, &QPushButton::clicked, this, [this, index] {
        openModule(index);
    });
    auto *shortcut = new QShortcut(QKeySequence(QStringLiteral("Ctrl+%1").arg(index + 1)), this);
    connect(shortcut, &QShortcut::activated, this, [this, index] {
        openModule(index);
    });
}

ModulePage *MainWindow::module(int index)
{
    Entry &entry = m_modules[index];
    if (!entry.page) {
        entry.page = entry.create();
        m_pages->addWidget(entry.page);
        m_bars->addWidget(new SectionBar(entry.page));
        connect(entry.page, &ModulePage::sectionOpened, this, [this, index](int section) {
            if (index == m_current) {
                showSection(section);
            }
        });
    }
    return entry.page;
}

int MainWindow::moduleCount() const
{
    return int(m_modules.size());
}

void MainWindow::openModule(int index)
{
    if (index < 0 || index >= m_modules.size() || index == m_current) {
        return;
    }
    ModulePage *page = module(index);
    if (m_current >= 0) {
        m_modules[m_current].page->setActive(false);
    }
    m_current = index;
    {
        const QSignalBlocker block(m_search);
        m_search->clear();
    }
    page->search(QString());
    m_search->setPlaceholderText(page->searchHint());
    m_group->button(index)->setChecked(true);
    m_bars->setCurrentIndex(m_pages->indexOf(page));
    Fx::switchPage(m_pages, m_pages->indexOf(page));
    showSection(page->current());
    page->setActive(true);
}

void MainWindow::showSection(int index)
{
    const Section section = m_modules[m_current].page->sections().at(index);
    m_title->setText(section.heading());
    m_subtitle->setText(section.subtitle());
}

void MainWindow::openNotification(const QString &subject)
{
    openModule(0);
    m_employees->openSection(subject == QLatin1String("demandes") ? EmployeesPage::Requests
            : subject == QLatin1String("taches")                  ? EmployeesPage::Reviews
            : subject == QLatin1String("badges")                  ? EmployeesPage::Badges
                                                                  : EmployeesPage::Dashboard);
}

void MainWindow::showHelp()
{
    const Entry &entry = m_modules[m_current];
    DialogSkin::info(this, entry.title,
        entry.page->help() + QStringLiteral("\n\nCtrl+1 à Ctrl+%1 : changer de module. F11 : plein écran.").arg(moduleCount()));
}

void MainWindow::updateDate()
{
    m_date->setText(QLocale().toString(Horloge::maintenant(), "dddd d MMMM yyyy · HH:mm"));
}

bool MainWindow::ready() const
{
    return m_employees->ready();
}

void MainWindow::logout()
{
    m_logout = true;
    close();
}

void MainWindow::closeEvent(QCloseEvent *event)
{
    event->accept();
    if (m_leaving) {
        return;
    }
    m_leaving = true;
    m_modules[m_current].page->setActive(false);
    for (QTimer *timer : findChildren<QTimer *>()) {
        timer->stop();
    }
    emit closed(m_logout);
}
