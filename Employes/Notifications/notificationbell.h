#pragma once
#include <QFrame>
#include <QPushButton>

class QListWidget;

// Cloche de la barre du haut : messages reçus du serveur, avec le nombre de non lus.
class NotificationBell : public QPushButton {
    Q_OBJECT
public:
    explicit NotificationBell(QWidget *parent = nullptr);
    int unread() const
    {
        return m_unread;
    }

signals:
    void opened(const QString &subject);

protected:
    void paintEvent(QPaintEvent *event) override;

private:
    void reload();
    void showList();
    int m_unread = 0;
    QFrame *m_popup;
    QListWidget *m_list;
};
