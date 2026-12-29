#include "bandeau.h"
#include "api.h"
#include <QHBoxLayout>
#include <QLabel>

Bandeau::Bandeau(QWidget *parent)
    : QFrame(parent)
{
    setObjectName("bandeau");
    setStyleSheet("QFrame#bandeau{background:#4a2f2f;border:none;border-bottom:1px solid #b56a6a;}"
                  "QFrame#bandeau QLabel{color:#f6d9d9;font-weight:600;}");
    setFixedHeight(34);
    auto *ligne = new QHBoxLayout(this);
    ligne->setContentsMargins(0, 0, 0, 0);
    auto *texte = new QLabel(QStringLiteral("Connexion au serveur perdue, reconnexion en cours…"));
    texte->setAlignment(Qt::AlignCenter);
    ligne->addWidget(texte);
    hide();
    connect(&Api::instance(), &Api::lien, this, [this](bool enLigne) {
        setVisible(!enLigne);
    });
}
