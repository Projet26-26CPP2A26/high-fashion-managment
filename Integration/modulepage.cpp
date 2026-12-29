#include "modulepage.h"

ModulePage::ModulePage(const QList<Section> &sections, QWidget *parent)
    : QWidget(parent)
    , m_sections(sections)
{
}

void ModulePage::setActive(bool)
{
}

void ModulePage::announce(int index)
{
    m_current = index;
    emit sectionOpened(index);
}
