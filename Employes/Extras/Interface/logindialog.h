#pragma once
#include <QDialog>
#include <QJsonObject>

class QLabel;
class QLineEdit;
class LoginScene;
class ErrorBanner;
class MorphOverlay;
class QPushButton;
class QVBoxLayout;
class BadgeAnimation;
class LinkLight;
class QStackedWidget;
class QTimer;
class KioskTrailer;
class WaveHand;

class LoginDialog : public QDialog {
    Q_OBJECT
public:
    enum Role { None, Admin, EmployeeRole };
    enum Mode { Unset, Online, Office };
    static Mode mode();
    static void setMode(Mode mode);
    explicit LoginDialog(QWidget *parent = nullptr);
    Role role() const
    {
        return m_role;
    }
    QString user() const;
    MorphOverlay *takeOverlay();
    void start();
    void arriveFrom(MorphOverlay *overlay);
    void reject() override;
    // Réponse du serveur à la connexion : compte, rôle, employé, nom.
    const QJsonObject &account() const
    {
        return m_account;
    }
    void showNotice(const QString &text);
    bool usedBadge() const
    {
        return m_usedBadge;
    }
    void openForwardedBadge(const QString &uid);
    ~LoginDialog() override;

private:
    void submit();
    void refuse(const QString &title, const QString &text);
    // Ouvre la session reçue ; faux si le mot de passe temporaire n'a pas été remplacé.
    bool enter(const QJsonObject &account, const QString &password);
    QString scanBadge(const QString &line);
    void answerBadge(bool ok, const QString &text);
    void showOffice();
    void leave(int delay);
    QWidget *createBadgePanel();
    QWidget *createChoicePanel();
    void applyMode(bool animated);
    void wake();
    void rest();
    void resetBadgeText();
    void showLink();
    void listen();
    QLineEdit *m_user, *m_password;
    QPushButton *m_button;
    void markFields(bool wrong);
    ErrorBanner *m_error;
    LoginScene *m_scene;
    QList<QWidget *> m_lines;
    QVBoxLayout *m_form = nullptr;
    MorphOverlay *m_overlay = nullptr;
    Role m_role = None;
    int m_failures = 0;
    bool m_leaving = false, m_usedBadge = false, m_busy = false;
    QJsonObject m_account;
    QTimer *m_dots;
    QStackedWidget *m_pages;
    BadgeAnimation *m_badge;
    LinkLight *m_light;
    QLabel *m_badgeTitle, *m_badgeText, *m_linkText;
    WaveHand *m_wave;
    QWidget *m_kioskBar;
    QPushButton *m_office = nullptr;
    QStackedWidget *m_kiosk;
    KioskTrailer *m_trailer;
    QTimer *m_sleep;
    QList<QWidget *> m_choiceLines;
};
