#include "modulepage.h"
#include "dialogskin.h"
#include "api.h"

ModulePage::ModulePage(const QList<Section> &sections, QWidget *parent)
    : QWidget(parent)
    , m_sections(sections)
{
    m_attente.setSingleShot(true);
    connect(&m_attente, &QTimer::timeout, this, &ModulePage::recharger);
    connect(&Api::instance(), &Api::change, this, [this](const QSet<QString> &sujets) {
        for (Abonnement &s : m_suivis) {
            for (const QString &sujet : s.sujets) {
                s.aFaire = s.aFaire || sujets.contains(sujet);
            }
            if (s.aFaire && !m_attente.isActive()) {
                m_attente.start(150);
            }
        }
    });
}

void ModulePage::setActive(bool)
{
}

void ModulePage::announce(int index)
{
    m_current = index;
    emit sectionOpened(index);
}

void ModulePage::suivre(const QStringList &sujets, const std::function<void()> &recharger)
{
    m_suivis.append({sujets, recharger, false});
}

void ModulePage::showEvent(QShowEvent *event)
{
    QWidget::showEvent(event);
    m_attente.start(0);
}

void ModulePage::recharger()
{
    if (!isVisible()) {
        return;
    }
    // Une liste rechargée sous une fenêtre de saisie ouverte ferait perdre la ligne en cours.
    if (DialogSkin::opened()) {
        m_attente.start(500);
        return;
    }
    for (Abonnement &s : m_suivis) {
        if (s.aFaire) {
            s.aFaire = false;
            s.recharger();
        }
    }
}
