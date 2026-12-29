#include "sectionbar.h"
#include "UiAnimations.h"
#include <QButtonGroup>
#include <QFontMetrics>
#include <QHBoxLayout>
#include <QPushButton>

SectionBar::SectionBar(ModulePage *module, QWidget *parent)
    : QFrame(parent)
    , m_module(module)
{
    setObjectName("sectionBar");
    auto *row = new QHBoxLayout(this);
    row->setContentsMargins(20, 10, 20, 10);
    row->setSpacing(4);
    auto *group = new QButtonGroup(this);
    const QList<Section> sections = module->sections();
    for (int i = 0; i < sections.size(); ++i) {
        auto *tab = new QPushButton(QStringLiteral("  ") + sections[i].title(), this);
        tab->setProperty("nav", true);
        tab->setCheckable(true);
        tab->setIcon(Icons::nav(sections[i].icon()));
        tab->setIconSize(QSize(18, 18));
        tab->setMinimumHeight(42);
        tab->setCursor(Qt::PointingHandCursor);
        group->addButton(tab, i);
        row->addWidget(tab);
        m_tabs.append(tab);
        connect(tab, &QPushButton::clicked, module, [module, i] {
            module->openSection(i);
        });
    }
    row->addStretch();
    Fx::navIndicator(this, m_tabs);
    connect(module, &ModulePage::sectionOpened, this, &SectionBar::select);
    connect(module, &ModulePage::sectionCounted, this, &SectionBar::count);
    select(module->current());
}

void SectionBar::resizeEvent(QResizeEvent *event)
{
    QFrame::resizeEvent(event);
    fit();
}

// Fenêtre étroite : les onglets perdent leur icône plutôt que de se recouvrir.
void SectionBar::fit()
{
    int texts = 0;
    QVector<int> widths;
    for (const QPushButton *tab : std::as_const(m_tabs)) {
        QFont font = tab->font();
        font.setWeight(QFont::DemiBold);
        widths << QFontMetrics(font).horizontalAdvance(tab->text());
        texts += widths.last();
    }
    const int count = int(m_tabs.size()), room = width() - 40 - 4 * count;
    const bool compact = texts + 62 * count > room;
    if (compact != m_compact) {
        m_compact = compact;
        setStyleSheet(compact ? QStringLiteral("QPushButton[nav=\"true\"]{padding:9px 6px;}") : QString());
    }
    for (int i = 0; i < count; ++i) {
        m_tabs[i]->setIconSize(compact ? QSize(0, 0) : QSize(18, 18));
        m_tabs[i]->setMinimumWidth(widths[i] + (compact ? 18 : 62));
    }
}

void SectionBar::select(int index)
{
    if (index >= 0 && index < m_tabs.size()) {
        m_tabs[index]->setChecked(true);
    }
}

void SectionBar::count(int index, int value)
{
    const QString title = QStringLiteral("  ") + m_module->sections().at(index).title();
    m_tabs[index]->setText(value ? title + QStringLiteral("  ·  %1").arg(value) : title);
    fit();
}
