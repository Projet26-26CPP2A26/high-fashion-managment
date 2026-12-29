#include "activityboard.h"
#include "badgelink.h"
#include "badgepage.h"
#include "badgewatcher.h"
#include "scantoast.h"
#include "badgeservice.h"
#include "activitystore.h"
#include "dialogskin.h"
#include "employeedesk.h"
#include "employeemodule.h"
#include "employeerepository.h"
#include "mainwindow.h"
#include "UiAnimations.h"
#include "greeting.h"
#include "logindialog.h"
#include "sound.h"
#include "TransitionAnimation.h"
#include "oraclecheck.h"
#include "oracleconnection.h"
#include "oraclemodulecheck.h"
#include <QApplication>
#include <QCommandLineParser>
#include <QDir>
#include <QEventLoop>
#include <QFont>
#include <QFontDatabase>
#include <QIcon>
#include <QLabel>
#include <QLocalServer>
#include <QLocalSocket>
#include <QLocale>
#include <QMessageBox>
#include <QPointer>
#include <QProcess>
#include <QScreen>
#include <QStandardPaths>
#include <QThread>
#include <QTimer>
#include <cstdio>
#include <memory>

class WindowTools {
public:
    static void bringFront(QWidget *window)
    {
        if (!window) {
            return;
        }
        window->raise();
        window->activateWindow();
#ifdef Q_OS_WIN
        const HWND handle = reinterpret_cast<HWND>(window->winId());
        if (IsIconic(handle)) {
            ShowWindow(handle, SW_RESTORE);
        }
        keybd_event(VK_MENU, 0, KEYEVENTF_EXTENDEDKEY, 0);
        SetWindowPos(handle, HWND_TOPMOST, 0, 0, 0, 0, SWP_NOMOVE | SWP_NOSIZE | SWP_SHOWWINDOW);
        SetForegroundWindow(handle);
        SetWindowPos(handle, HWND_NOTOPMOST, 0, 0, 0, 0, SWP_NOMOVE | SWP_NOSIZE | SWP_SHOWWINDOW);
        keybd_event(VK_MENU, 0, KEYEVENTF_EXTENDEDKEY | KEYEVENTF_KEYUP, 0);
#endif
    }
};

int main(int argc, char *argv[])
{
#ifdef Q_OS_WIN
    if (qEnvironmentVariableIsEmpty("QT_QPA_FONTDIR")) {
        qputenv("QT_QPA_FONTDIR", QDir(qEnvironmentVariable("WINDIR", "C:/Windows")).filePath("Fonts").toUtf8());
    }
#endif
    QApplication app(argc, argv);
    app.setApplicationName("AUREA Integration");
    app.setOrganizationName("Velora");
    app.setApplicationDisplayName("AUREA — Atelier haute couture");
    app.setWindowIcon(QIcon(":/assets/logo_aurea.png"));
    app.setStyle("Fusion");
    QLocale::setDefault(QLocale(QLocale::French, QLocale::France));

    for (const QString &file : QStringList{"segoeui.ttf", "segoeuib.ttf", "georgia.ttf"}) {
        QFontDatabase::addApplicationFont(QDir(qEnvironmentVariable("WINDIR", "C:/Windows")).filePath("Fonts/" + file));
    }
    for (const QString &file : QStringList{"Inter.ttf", "CormorantGaramond.ttf", "CormorantGaramond-Italic.ttf"}) {
        QFontDatabase::addApplicationFont(":/assets/fonts/" + file);
    }
    app.setFont(QFont("Inter", 10));
    app.setStyleSheet("QToolTip { background: #eee2bf; color: #23292b; border: none; padding: 7px; }");

    Fx::installFrames();

    QCommandLineParser parser;
    parser.setApplicationDescription("AUREA — Atelier haute couture (C++ / Qt Widgets)");
    parser.addHelpOption();
    parser.addOption({"oracle-test", "Tester la connexion Oracle (ODBC, DSN Source_Projet2A) puis quitter."});
    parser.addOption({"oracle-test-modules",
        "Tester le module Employés sur Oracle (CRUD, données d'essai supprimées) puis quitter."});
    parser.addOption({"oracle", "Conservé pour compatibilité : Oracle est toujours utilisé."});
    parser.addOption({"live", "Utilisation réelle : sans les employés animés de la démonstration."});
    parser.addOption({"watch", "Surveiller le lecteur de badges quand AUREA est fermé."});
    parser.addOption({"badge", "Ouvrir la session du titulaire de ce badge.", "uid"});
    parser.process(app);
    const QStringList forward = parser.isSet("live") ? QStringList{QStringLiteral("--live")} : QStringList();
    if (parser.isSet("watch")) {
        return BadgeWatcher::run(forward);
    }

    if (parser.isSet("oracle-test") || parser.isSet("oracle-test-modules")) {
        const OracleCheck::Report report =
            parser.isSet("oracle-test-modules") ? OracleModuleCheck::runModules() : OracleCheck::run();
        std::fprintf(stdout, "%s\n", qPrintable(report.text));
        std::fflush(stdout);
        QMessageBox box(report.ok ? QMessageBox::Information : QMessageBox::Warning, "AUREA — test Oracle", report.text,
            QMessageBox::Ok);
        box.setTextFormat(Qt::PlainText);
        box.exec();
        return report.ok ? 0 : 2;
    }

    class OracleShutdown {
    public:
        ~OracleShutdown()
        {
            OracleConnection::instance().shutdown();
        }
    } oracleShutdown;
    app.setQuitOnLastWindowClosed(false);
    QLocalServer::removeServer(QStringLiteral("AUREA_integration_app"));
    QLocalServer alive;
    alive.listen(QStringLiteral("AUREA_integration_app"));
    QLocalServer portRelease;
    portRelease.listen(QStringLiteral("AUREA_app"));
    for (QLocalServer *server : { &alive, &portRelease }) {
        QObject::connect(server, &QLocalServer::newConnection, server, [server] {
            while (QLocalSocket *socket = server->nextPendingConnection()) {
                QObject::connect(socket, &QLocalSocket::disconnected, socket, &QObject::deleteLater);
                socket->disconnectFromServer();
            }
        });
    }
    QProcess::startDetached(
        QCoreApplication::applicationFilePath(), QStringList(forward) << QStringLiteral("--watch"), QDir::currentPath());
    QString pendingBadge = parser.value("badge");
    if (!pendingBadge.isEmpty()) {
        LoginDialog::setMode(LoginDialog::Office);
    }

    const bool demo = !parser.isSet("live");
    ActivityStore store;
    if (!store.open(QStandardPaths::writableLocation(QStandardPaths::AppLocalDataLocation)
            + (demo ? "/activity_demo.sqlite" : "/activity.sqlite"))) {
        DialogSkin::warn(nullptr, "AUREA", QStringLiteral("Suivi d'activité indisponible : ") + store.error());
        return 1;
    }
    MorphOverlay *overlay = nullptr;
    const auto logoOf = [](QWidget *window) {
        const QLabel *logo = window->findChild<QLabel *>("logo");
        if (!logo) {
            return QRect(window->mapToGlobal(QPoint(80, 30)), QSize(64, 64));
        }
        const QSize size =
            logo->pixmap().isNull() ? QSize(64, 64) : logo->pixmap().size() / logo->pixmap().devicePixelRatio();
        return QRect(
            logo->mapToGlobal(QPoint((logo->width() - size.width()) / 2, (logo->height() - size.height()) / 2)), size);
    };
    const auto logoSwitch = [](QWidget *window) {
        return MorphOverlay::LogoSwitch([window = QPointer<QWidget>(window)](bool on) {
            QLabel *logo = window ? window->findChild<QLabel *>("logo") : nullptr;
            if (!logo) {
                return;
            }
            if (!logo->property("image").isValid()) {
                logo->setProperty("image", QVariant::fromValue(logo->pixmap()));
            }
            logo->setProperty("logoHidden", !on);
            QPixmap image = logo->property("image").value<QPixmap>();
            if (!on) {
                image.fill(Qt::transparent);
            }
            logo->setPixmap(image);
            if (on) {
                logo->repaint();
            }
        });
    };
    const auto loginArea = [](QWidget *window) {
        const QRect area = window->screen()->availableGeometry();
        return QRect(area.center() - QPoint(450, 280), QSize(900, 560));
    };
    const QString adminName = QStringLiteral("ADMIN"), adminEvent = QStringLiteral("Connexion du responsable RH");

    MorphOverlay::warmUp();
    Sound::prepare();
    std::unique_ptr<QThread> warm(QThread::create([] {
        OracleConnection::warmUp();
    }));
    warm->start();
    class WarmEnd {
    public:
        QThread *thread;
        ~WarmEnd()
        {
            thread->wait();
        }
    } warmEnd{warm.get()};
    if (demo && store.setting("admin_badge").isEmpty()) {
        store.saveSetting("admin_badge", "11223344");
    }
    BadgeService::setAdmin(store.setting("admin_badge"));
    BadgeLink::instance().startAuto();
    ScanToast::install();
    const auto scanLogin = [&store](const QString &text) {
        LoginDialog::BadgeResult out;
        const QString uid = BadgeService::normalize(text);
        if (!uid.isEmpty() && uid == BadgeService::admin()) {
            out.role = LoginDialog::Admin;
            out.name = QStringLiteral("Responsable RH");
            out.reply = QStringLiteral("IN;Admin;") + QTime::currentTime().toString("HH:mm");
            return out;
        }
        if (!OracleConnection::instance().open()) {
            out.reply = QStringLiteral("ERR");
            return out;
        }
        BadgeService service;
        out.reply = service.enter(uid);
        if (out.reply.startsWith("IN;")) {
            out.role = LoginDialog::EmployeeRole;
            out.employeeId = service.employeeOf(uid);
            EmployeeRepository people;
            out.name = people.findEmployee(out.employeeId).name();
        } else if (out.reply != "ERR") {
            store.addEntry(
                QString(), QStringLiteral("Test accès non autorisé"), QStringLiteral("BADGE"), QStringLiteral("REFUSE"));
        }
        return out;
    };
    const auto makeLogin = [&store, scanLogin] {
        auto *login = new LoginDialog;
        login->badgeHandler = scanLogin;
        login->refusedHandler = [&store](const QString &user) {
            store.addEntry(QString(), QStringLiteral("Identifiant refusé"), QStringLiteral("LIGNE"),
                QStringLiteral("REFUSE"), user.isEmpty() ? QStringLiteral("vide") : user);
        };
        login->badgeList = [&store] {
            QVector<QPair<QString, QString>> list;
            const QString admin = BadgeService::admin();
            if (admin.size() > 3) {
                list.append(qMakePair(admin, QStringLiteral("Responsable RH")));
            }
            if (OracleConnection::instance().open()) {
                BadgeService service;
                list += service.badges();
            }
            return list;
        };
        return login;
    };
    std::unique_ptr<LoginDialog> next(makeLogin());
    std::unique_ptr<EmployeeDesk> desk;
    std::unique_ptr<MainWindow> window;

    for (;;) {
        std::unique_ptr<LoginDialog> login = std::move(next);
        if (!login) {
            login.reset(makeLogin());
        }
        if (overlay) {
            overlay->waitExpanded();
            overlay->waitMessage();
            login->arriveFrom(overlay);
            overlay = nullptr;
        } else {
            login->start();
            if (!pendingBadge.isEmpty()) {
                QTimer::singleShot(150, login.get(), [l = login.get()] {
                    WindowTools::bringFront(l);
                });
            }
        }
        auto *early = new QTimer(login.get());
        QObject::connect(early, &QTimer::timeout, early, [early, &warm, &pendingBadge, l = login.get()] {
            if (warm->isFinished()) {
                early->stop();
                OracleConnection::instance().open();
                if (!pendingBadge.isEmpty()) {
                    const QString uid = pendingBadge;
                    pendingBadge.clear();
                    QTimer::singleShot(1200, l, [l, uid] {
                        WindowTools::bringFront(l);
                        l->scanBadge(QStringLiteral("BADGE:") + uid, false, true);
                    });
                }
            }
        });
        early->start(400);
        const bool accepted = login->exec() == QDialog::Accepted;
        overlay = login->takeOverlay();
        if (!accepted) {
            if (overlay) {
                overlay->setMessage(QStringLiteral("À bientôt"), QString());
                overlay->waitClosed();
            }
            return 0;
        }
        const LoginDialog::Role role = login->role();
        overlay->waitExpanded();
        const auto stop = [&](const QString &text) {
            overlay->close();
            overlay = nullptr;
            DialogSkin::warn(nullptr, QStringLiteral("AUREA"), text);
        };
        desk.reset();
        window.reset();
        MorphOverlay::breathe();

        QEventLoop loop;
        bool logout = false;
        QWidget *space = nullptr;
        const auto leave = [&](bool again, const QString &title, const QString &subtitle) {
            logout = again;
            if (!qApp->isSavingSession()) {
                Sound::play(QStringLiteral("deconnexion"));
                overlay =
                    new MorphOverlay(space, logoOf(space), again ? loginArea(space) : MorphOverlay::areaFor(space),
                        !again     ? Spectacle::Closing
                            : desk ? Spectacle::EmployeeOut
                                   : Spectacle::AdminOut,
                        logoSwitch(space));
                overlay->setMessage(title, subtitle);
            }
            loop.quit();
        };
        OracleConnection &oracle = OracleConnection::instance();
        if (!oracle.open()) {
            stop(oracle.errorMessage());
            continue;
        }
        MorphOverlay::breathe();
        const QDate today = QDate::currentDate();
        const QString via = login->usedBadge() ? QStringLiteral("BADGE") : QStringLiteral("LIGNE");
        if (role == LoginDialog::EmployeeRole) {
            EmployeeRepository people;
            Employee employee;
            const QVector<Employee> list = people.loadEmployees();
            for (const Employee &e : list) {
                if (login->employeeId() ? e.id() == login->employeeId() : !employee.id() || e.id() < employee.id()) {
                    employee = e;
                }
            }
            if (!people.error().isEmpty() || !employee.id()) {
                stop(people.error().isEmpty() ? QStringLiteral("Aucun employé dans la base.") : people.error());
                continue;
            }
            if (!(demo && login->usedBadge()) && store.hasLiveSession(employee.reference())) {
                stop(QStringLiteral(
                    "Cette session est déjà ouverte (ou vient d'être interrompue).\nRéessayez dans 20 secondes."));
                continue;
            }
            const int ever = store.countSessions(employee.reference(), QDate()),
                      before = store.countSessions(employee.reference(), today);
            desk.reset(new EmployeeDesk(store, employee, via));
            if (login->usedBadge()) {
                desk->setBadge(login->badgeUid(), login->virtualBadge());
            }
            BadgeLink::instance().receiver = [&desk, &store, employee](const QString &line) {
                BadgeService service;
                const QString uid = BadgeService::normalize(line.section(':', 1));
                if (uid.isEmpty() || service.employeeOf(uid) != employee.id()) {
                    return QStringLiteral("NO;Autre badge");
                }
                const QString reply = service.receive(line);
                if (reply.startsWith("OUT;") && service.employeeOf(uid) == employee.id() && desk) {
                    QTimer::singleShot(Motion::Base, desk.get(), [d = desk.get()] {
                        d->leaveByBadge();
                    });
                } else if (reply.startsWith("NO;")) {
                    store.addEntry(QString(), QStringLiteral("Test accès non autorisé"), QStringLiteral("BADGE"),
                        QStringLiteral("REFUSE"));
                }
                return reply;
            };
            MorphOverlay::breathe();
            if (!desk->ready()) {
                desk.reset();
                stop(store.error());
                continue;
            }
            const bool online = !login->usedBadge();
            if (online) {
                BadgeService().online(employee.id(), true);
            }
            const QString firstName = employee.name().section(' ', 0, 0);
            space = desk.get();
            QObject::connect(desk.get(), &EmployeeDesk::closed, &loop, [&, firstName, online, id = employee.id()](bool again) {
                if (online) {
                    BadgeService().online(id, false);
                }
                leave(again, QStringLiteral("À bientôt, ") + firstName,
                    QStringLiteral("Travail enregistré : ") + WorkRules::clockText(desk->workToday()));
            });
            MorphOverlay::prepare(desk.get());
            Fx::steady(desk.get());
            desk->showMaximized();
            WindowTools::bringFront(desk.get());
            MorphOverlay::breathe();
            overlay->setMessage(
                Greeting::hello(ever, before, firstName), Greeting::tasks(store.tasks(employee.reference())));
        } else {
            const int ever = store.countEvents(adminName, adminEvent, QDate()),
                      before = store.countEvents(adminName, adminEvent, today);
            window.reset(new MainWindow(store, demo));
            MorphOverlay::breathe();
            if (!window->ready()) {
                window.reset();
                stop(QString("Impossible de lire la table EMPLOYEES avec l'utilisateur « %1 ».\n"
                             "Vérifiez que CreateDatabase.bat a été exécuté avec cet utilisateur.")
                        .arg(OracleConnection::settings().user));
                continue;
            }
            store.logAt(adminName, adminEvent, QDateTime::currentDateTime());
            if (login->usedBadge()) {
                if (auto *page = window->findChild<BadgePage *>()) {
                    page->leave = [w = window.get()] {
                        w->logout();
                    };
                }
            }
            space = window.get();
            QObject::connect(window.get(), &MainWindow::closed, &loop, [&](bool again) {
                leave(again, QStringLiteral("À bientôt"), QStringLiteral("Vos données sont enregistrées."));
            });
            MorphOverlay::prepare(window.get());
            Fx::steady(window.get());
            window->showMaximized();
            WindowTools::bringFront(window.get());
            MorphOverlay::breathe();
            auto *board = window->findChild<ActivityBoard *>();
            overlay->setMessage(Greeting::hello(ever, before, QStringLiteral("responsable RH")),
                Greeting::team(board->connected(), int(board->reviews().size())));
        }
        overlay->land(
            [&logoOf, space] {
                return logoOf(space);
            },
            logoSwitch(space));
        overlay = nullptr;
        login.reset();
        QTimer::singleShot(4200, &loop, [&] {
            if (!next) {
                next.reset(makeLogin());
            }
        });
        loop.exec();
        if (logout) {
            continue;
        }
        if (overlay) {
            overlay->waitClosed();
        }
        return 0;
    }
}
