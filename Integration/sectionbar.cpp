#include "sectionbar.h"
#include "UiAnimations.h"
#include <QButtonGroup>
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
        tab->setMinimumWidth(tab->fontMetrics().horizontalAdvance(tab->text()) + 62);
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
    m_tabs[index]->setMinimumWidth(m_tabs[index]->fontMetrics().horizontalAdvance(m_tabs[index]->text()) + 62);
}
