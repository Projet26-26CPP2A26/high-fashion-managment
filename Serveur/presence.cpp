#include "presence.h"

QSet<int> Presence::employes() const
{
    return QSet<int>(m_connexions.keyBegin(), m_connexions.keyEnd());
}

bool Presence::enLigne(int employe) const
{
    return m_connexions.contains(employe);
}

void Presence::arrivee(int employe)
{
    if (employe > 0 && ++m_connexions[employe] == 1) {
        emit change(employe, true);
    }
}

void Presence::depart(int employe)
{
    const auto it = m_connexions.find(employe);
    if (it != m_connexions.end() && --it.value() == 0) {
        m_connexions.erase(it);
        emit change(employe, false);
    }
}
