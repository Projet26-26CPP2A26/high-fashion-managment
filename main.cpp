#include "activityboard.h"
#include "api.h"
#include "appels.h"
#include "badgelink.h"
#include "badgepage.h"
#include "badgewatcher.h"
#include "scantoast.h"
#include "badgeservice.h"
#include "activitystore.h"
#include "conversions.h"
#include "dialogskin.h"
#include "employeedesk.h"
#include "mainwindow.h"
#include "UiAnimations.h"
#include "greeting.h"
#include "logindialog.h"
#include "sound.h"
#include "TransitionAnimation.h"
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
#include <QPointer>
#include <QProcess>
#include <QScreen>
#include <QTimer>
#include <memory>

namespace {
void bringFront(QWidget *window)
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
}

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
    parser.addOption({"watch", "Surveiller le lecteur de badges quand AUREA est fermé."});
    parser.addOption({"badge", "Ouvrir la session du titulaire de ce badge.", "uid"});
    parser.process(app);
    if (parser.isSet("watch")) {
        return BadgeWatcher::run();
    }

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
        QCoreApplication::applicationFilePath(), {QStringLiteral("--watch")}, QDir::currentPath());
    QString pendingBadge = parser.value("badge");
    const ClientConfig config = ClientConfig::lire(ClientConfig::chercher(QCoreApplication::applicationDirPath()));
    if (!config.valide()) {
        DialogSkin::warn(nullptr, QStringLiteral("AUREA"), config.erreur);
        return 1;
    }
    Api &api = Api::instance();
    api.configurer(config);
    ActivityStore store;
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
    BadgeLink::instance().startAuto();
    ScanToast::install();
    std::unique_ptr<LoginDialog> next(new LoginDialog);
    std::unique_ptr<EmployeeDesk> desk;
    std::unique_ptr<MainWindow> window;
    // Raison donnée par le serveur quand il ferme une session.
    QString ended;
    const auto endSession = [&api, &ended] {
        if (ended.isEmpty()) {
            Appels::faire("connexion.fin", {});
        }
        api.fermerSession();
    };

    for (;;) {
        std::unique_ptr<LoginDialog> login = std::move(next);
        if (!login) {
            login.reset(new LoginDialog);
        }
        if (overlay) {
            overlay->waitExpanded();
            overlay->waitMessage();
            // Les écrans de la session fermée ne doivent plus recevoir les données de la suivante.
            desk.reset();
            window.reset();
            login->arriveFrom(overlay);
            overlay = nullptr;
        } else {
            login->start();
            if (!pendingBadge.isEmpty()) {
                QTimer::singleShot(150, login.get(), [l = login.get()] {
                    bringFront(l);
                });
            }
        }
        if (!ended.isEmpty()) {
            login->showNotice(ended);
            ended.clear();
        }
        if (!pendingBadge.isEmpty()) {
            QTimer::singleShot(1200, login.get(), [l = login.get(), uid = pendingBadge] {
                bringFront(l);
                l->openForwardedBadge(uid);
            });
            pendingBadge.clear();
        }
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
            endSession();
            overlay->close();
            overlay = nullptr;
            DialogSkin::warn(nullptr, QStringLiteral("AUREA"), text);
        };
        desk.reset();
        window.reset();
        MorphOverlay::breathe();

        QEventLoop loop;
        bool logout = false, opened = false;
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
        const auto expelled = QObject::connect(&api, &Api::sessionFinie, &loop, [&](const QString &reason) {
            ended = reason;
            if (!opened) {
                return;
            }
            DialogSkin::closeAll();
            if (desk) {
                desk->expel();
            } else {
                window->logout();
            }
        });
        QObject::connect(&api, &Api::dejaEnregistre, &loop, [&space] {
            if (space) {
                Fx::toast(space, QStringLiteral("Déjà enregistré : le serveur l'avait reçu avant la coupure."));
            }
        });
        const QDate today = Horloge::aujourdhui();
        if (role == LoginDialog::EmployeeRole) {
            QString error;
            const Employee employee = employeDe(Appels::lire("profil.lire", {"employes"}, &error));
            if (!error.isEmpty()) {
                stop(error);
                continue;
            }
            desk.reset(new EmployeeDesk(store, employee));
            desk->setBadgeExit(login->usedBadge());
            BadgeLink::instance().receiver = [&desk](const QString &line) {
                QJsonObject r;
                if (!Appels::faire("seances.badge", {{"uid", BadgeService::normalize(line.section(':', 1))}}, nullptr, &r)) {
                    return QStringLiteral("ERR");
                }
                const QString reply = r.value("reponse").toString();
                if (reply.startsWith("OUT;") && desk) {
                    QTimer::singleShot(Motion::Base, desk.get(), [d = desk.get()] {
                        d->leaveByBadge();
                    });
                }
                return reply;
            };
            MorphOverlay::breathe();
            if (!desk->ready()) {
                desk.reset();
                stop(store.error());
                continue;
            }
            const QString firstName = employee.name().section(' ', 0, 0);
            space = desk.get();
            QObject::connect(desk.get(), &EmployeeDesk::closed, &loop, [&, firstName](bool again) {
                leave(again, QStringLiteral("À bientôt, ") + firstName,
                    (desk->sent() ? QStringLiteral("Travail enregistré : ") : QStringLiteral("Travail gardé sur ce PC : "))
                        + clockText(desk->workToday()));
                if (!desk->sent()) {
                    ended = QStringLiteral("Reconnectez-vous sur ce PC pour envoyer vos heures.");
                }
            });
            MorphOverlay::prepare(desk.get());
            Fx::steady(desk.get());
            desk->showMaximized();
            bringFront(desk.get());
            MorphOverlay::breathe();
            overlay->setMessage(
                Greeting::hello(desk->dayStart().sessionsEver, desk->dayStart().sessionsToday, firstName),
                Greeting::tasks(desk->tasks()));
        } else {
            const int ever = store.countEvents(adminName, adminEvent, QDate()),
                      before = store.countEvents(adminName, adminEvent, today);
            window.reset(new MainWindow(store));
            MorphOverlay::breathe();
            if (!window->ready()) {
                window.reset();
                stop(QStringLiteral("Les données de l'atelier n'ont pas pu être lues. Réessayez dans un instant."));
                continue;
            }
            store.log(adminName, adminEvent);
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
            bringFront(window.get());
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
                next.reset(new LoginDialog);
            }
        });
        opened = true;
        if (!ended.isEmpty()) {
            QTimer::singleShot(0, &loop, [&] {
                if (desk) {
                    desk->expel();
                } else {
                    window->logout();
                }
            });
        }
        loop.exec();
        QObject::disconnect(expelled);
        endSession();
        if (logout) {
            continue;
        }
        if (overlay) {
            overlay->waitClosed();
        }
        return 0;
    }
}
