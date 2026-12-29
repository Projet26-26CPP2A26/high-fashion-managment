#pragma once
#include <QByteArray>
#include <QString>

namespace MotDePasse {
constexpr int Iterations = 600000, TailleSel = 16, TailleHache = 32, LongueurMin = 10;

class Empreinte {
public:
    QByteArray sel, hache;
    int iterations = 0;
};

Empreinte creer(const QString &motDePasse);
bool verifier(const QString &motDePasse, const Empreinte &empreinte);
QString refus(const QString &motDePasse, const QString &identifiant);
QString temporaire();
}
