#pragma once
#include <QFrame>

// Ligne d'alerte affichée tant que la connexion au serveur est coupée.
class Bandeau : public QFrame {
public:
    explicit Bandeau(QWidget *parent = nullptr);
};
