#ifndef FX_H
#define FX_H

#include <QColor>
#include <QList>
#include <QString>

class QLabel;
class QWidget;

// Petites animations simples pour l'interface (aucune dependance externe).
namespace Fx {

// Le widget apparait en fondu (retire ensuite l'effet pour ne pas ralentir l'affichage).
void fondu(QWidget *w, int dureeMs = 350, int retardMs = 0);

// Une page arrive en glissant depuis la droite, en fondu (changement d'onglet).
void transitionPage(QWidget *page, int dureeMs = 450);

// Les elements d'une page (cartes, boutons...) remontent l'un apres l'autre, en fondu.
void cascadeEnfants(QWidget *page, int pasMs = 80, int dureeMs = 420, int decalagePx = 30);

// Tous les boutons de l'application s'illuminent doucement au survol de la souris.
// A appeler une seule fois, apres la creation de QApplication.
void activerSurvolBoutons();

// Plusieurs widgets apparaissent l'un apres l'autre (cartes, boutons...).
void cascade(const QList<QWidget *> &widgets, int pasMs = 90, int dureeMs = 350);

// Halo lumineux qui s'allume puis s'eteint (ideal pour confirmer un clic).
void lueur(QWidget *w, const QColor &couleur = QColor(201, 162, 39), int dureeMs = 700);

// Le texte d'un QLabel compte de 0 jusqu'a la valeur cible (ex. statistiques).
void compteur(QLabel *label, int cible, int dureeMs = 700, const QString &suffixe = QString());

// Toutes les fenetres de dialogue de l'application s'ouvrent en fondu.
// A appeler une seule fois, apres la creation de QApplication.
void activerFonduDialogues();

} // namespace Fx

#endif // FX_H