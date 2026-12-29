#include "motdepasse.h"
#include <QPasswordDigestor>
#include <QRandomGenerator>

namespace {
QByteArray calculer(const QString &motDePasse, const QByteArray &sel, int iterations)
{
    return QPasswordDigestor::deriveKeyPbkdf2(QCryptographicHash::Sha256,
        motDePasse.normalized(QString::NormalizationForm_C).toUtf8(), sel, iterations, MotDePasse::TailleHache);
}
}

MotDePasse::Empreinte MotDePasse::creer(const QString &motDePasse)
{
    Empreinte e;
    e.sel.resize(TailleSel);
    for (char &octet : e.sel) {
        octet = char(QRandomGenerator::system()->bounded(256));
    }
    e.iterations = Iterations;
    e.hache = calculer(motDePasse, e.sel, e.iterations);
    return e;
}

bool MotDePasse::verifier(const QString &motDePasse, const Empreinte &empreinte)
{
    if (empreinte.sel.isEmpty() || empreinte.iterations <= 0 || empreinte.hache.size() != TailleHache) {
        return false;
    }
    const QByteArray calcule = calculer(motDePasse, empreinte.sel, empreinte.iterations);
    uchar ecart = 0;
    for (int i = 0; i < TailleHache; ++i) {
        ecart |= uchar(calcule[i]) ^ uchar(empreinte.hache[i]);
    }
    return ecart == 0;
}

QString MotDePasse::refus(const QString &motDePasse, const QString &identifiant)
{
    if (motDePasse.trimmed().size() < LongueurMin) {
        return QStringLiteral("Le mot de passe doit contenir au moins %1 caractères.").arg(LongueurMin);
    }
    if (motDePasse.size() > 128) {
        return QStringLiteral("Le mot de passe ne peut pas dépasser 128 caractères.");
    }
    if (motDePasse.compare(identifiant, Qt::CaseInsensitive) == 0) {
        return QStringLiteral("Le mot de passe doit être différent de l'identifiant.");
    }
    return {};
}

QString MotDePasse::temporaire()
{
    const QString lettres = QStringLiteral("abcdefghijkmnpqrstuvwxyzABCDEFGHJKLMNPQRSTUVWXYZ23456789");
    QString texte;
    for (int i = 0; i < 14; ++i) {
        texte += lettres[QRandomGenerator::system()->bounded(int(lettres.size()))];
    }
    return texte;
}
