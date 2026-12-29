#pragma once
#include "icons.h"
#include <QList>
#include <QString>
#include <QStringList>
#include <QTimer>
#include <QWidget>
#include <functional>

class Section {
public:
    Section(const QString &title, const QString &heading, const QString &subtitle, Icons::Kind icon)
        : m_title(title)
        , m_heading(heading)
        , m_subtitle(subtitle)
        , m_icon(icon)
    {
    }
    QString title() const
    {
        return m_title;
    }
    QString heading() const
    {
        return m_heading;
    }
    QString subtitle() const
    {
        return m_subtitle;
    }
    Icons::Kind icon() const
    {
        return m_icon;
    }

private:
    QString m_title, m_heading, m_subtitle;
    Icons::Kind m_icon;
};

class ModulePage : public QWidget {
    Q_OBJECT
public:
    ModulePage(const QList<Section> &sections, QWidget *parent = nullptr);
    QList<Section> sections() const
    {
        return m_sections;
    }
    int current() const
    {
        return m_current;
    }
    virtual void openSection(int index) = 0;
    virtual void search(const QString &text) = 0;
    virtual QString searchHint() const = 0;
    virtual QString help() const = 0;
    virtual void setActive(bool active);

signals:
    void sectionOpened(int index);
    void sectionCounted(int index, int count);

protected:
    void announce(int index);
    // Relance « recharger » dès que le serveur annonce un changement sur l'un de ces sujets.
    void suivre(const QStringList &sujets, const std::function<void()> &recharger);
    void showEvent(QShowEvent *event) override;

private:
    QList<Section> m_sections;
    int m_current = 0;

    class Abonnement {
    public:
        QStringList sujets;
        std::function<void()> recharger;
        bool aFaire = false;
    };
    void recharger();
    QList<Abonnement> m_suivis;
    QTimer m_attente;
};
