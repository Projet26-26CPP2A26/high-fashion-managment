#ifndef DIALOGSKIN_H
#define DIALOGSKIN_H

#include "LogoAnimation.h"
#include <QDialog>
#include <QElapsedTimer>
#include <QTimer>

class DialogSkin : public QDialog
{
public:
    DialogSkin(QWidget *parent, LivingIcon::Kind kind, const QString &title, const QString &text, const QString &accept,
               const QString &reject = QString());
    static bool ask(QWidget *parent, const QString &title, const QString &text,
                    const QString &accept = QString("Confirmer"));
    static void warn(QWidget *parent, const QString &title, const QString &text);
    static void info(QWidget *parent, const QString &title, const QString &text);

protected:
    void paintEvent(QPaintEvent *) override;
    void showEvent(QShowEvent *event) override;
    void done(int result) override;
    bool eventFilter(QObject *object, QEvent *event) override;

private:
    QWidget *m_shade = nullptr;
    QElapsedTimer m_clock;
    QTimer m_timer;
};

#endif
