#include "fx.h"

#include <QApplication>
#include <QDialog>
#include <QPainter>
#include <QRandomGenerator>
#include <QVector>
#include <cmath>
#include <QEvent>
#include <QEasingCurve>
#include <QGraphicsDropShadowEffect>
#include <QGraphicsOpacityEffect>
#include <QLabel>
#include <QLayout>
#include <QParallelAnimationGroup>
#include <QPointer>
#include <QPoint>
#include <QPropertyAnimation>
#include <QPushButton>
#include <QTimer>
#include <QVariantAnimation>

namespace Fx {

void fondu(QWidget *w, int dureeMs, int retardMs)
{
    if (!w) return;

    auto *effet = new QGraphicsOpacityEffect(w);
    effet->setOpacity(0.0);
    w->setGraphicsEffect(effet);

    auto *a = new QPropertyAnimation(effet, "opacity", w);
    a->setDuration(dureeMs);
    a->setStartValue(0.0);
    a->setEndValue(1.0);
    a->setEasingCurve(QEasingCurve::OutCubic);
    // Une fois fini, on retire l'effet : le widget redevient normal
    QObject::connect(a, &QPropertyAnimation::finished, w, [w]() { w->setGraphicsEffect(nullptr); });

    QTimer::singleShot(retardMs, a, [a]() { a->start(QAbstractAnimation::DeleteWhenStopped); });
}

void transitionPage(QWidget *page, int dureeMs)
{
    // Pas de nouvelle animation tant que la precedente n'est pas finie
    if (!page || page->property("fxPageEnCours").toBool()) return;
    page->setProperty("fxPageEnCours", true);

    const QPoint finale = page->pos();

    auto *effet = new QGraphicsOpacityEffect(page);
    effet->setOpacity(0.0);
    page->setGraphicsEffect(effet);

    auto *groupe = new QParallelAnimationGroup(page);

    auto *fondu = new QPropertyAnimation(effet, "opacity", groupe);
    fondu->setDuration(dureeMs);
    fondu->setStartValue(0.0);
    fondu->setEndValue(1.0);
    fondu->setEasingCurve(QEasingCurve::OutCubic);

    auto *glisse = new QPropertyAnimation(page, "pos", groupe);
    glisse->setDuration(dureeMs);
    glisse->setStartValue(finale + QPoint(70, 0));   // part 70 px a droite
    glisse->setEndValue(finale);
    glisse->setEasingCurve(QEasingCurve::OutCubic);

    QObject::connect(groupe, &QParallelAnimationGroup::finished, page, [page, finale]() {
        page->setGraphicsEffect(nullptr);
        page->move(finale);
        page->setProperty("fxPageEnCours", false);
    });
    groupe->start(QAbstractAnimation::DeleteWhenStopped);
}

namespace {

struct Particule {
    double angle;     // direction du depart (radians)
    double vitesse;   // vitesse initiale (pixels par seconde)
    double rayon;     // taille de l'etincelle
    double retard;    // depart legerement decale (0 a 0.2)
};

// Calque transparent, pose sur la fenetre, qui dessine les etincelles.
class Particules : public QWidget
{
public:
    Particules(QWidget *parent, const QPoint &origine, const QColor &couleur, int nombre, int dureeMs)
        : QWidget(parent), m_origine(origine), m_couleur(couleur), m_dureeS(dureeMs / 1000.0)
    {
        setAttribute(Qt::WA_TransparentForMouseEvents);   // ne bloque aucun clic
        setGeometry(parent->rect());

        const double pi = 3.14159265358979323846;
        QRandomGenerator *hasard = QRandomGenerator::global();
        for (int i = 0; i < nombre; ++i) {
            Particule p;
            p.angle = hasard->generateDouble() * 2.0 * pi;
            p.vitesse = 80.0 + hasard->generateDouble() * 240.0;
            p.rayon = 2.5 + hasard->generateDouble() * 4.5;
            p.retard = hasard->generateDouble() * 0.2;
            m_particules.append(p);
        }

        auto *a = new QVariantAnimation(this);
        a->setDuration(dureeMs);
        a->setStartValue(0.0);
        a->setEndValue(1.0);
        QObject::connect(a, &QVariantAnimation::valueChanged, this, [this](const QVariant &v) {
            m_t = v.toDouble();
            update();
        });
        QObject::connect(a, &QVariantAnimation::finished, this, [this]() { deleteLater(); });

        raise();
        show();
        a->start();
    }

protected:
    void paintEvent(QPaintEvent *) override
    {
        QPainter p(this);
        p.setRenderHint(QPainter::Antialiasing);
        p.setPen(Qt::NoPen);

        for (const Particule &s : m_particules) {
            const double t = (m_t - s.retard) / (1.0 - s.retard);
            if (t <= 0.0 || t >= 1.0) continue;

            const double avance = 1.0 - (1.0 - t) * (1.0 - t);          // ralentit en s'eloignant
            const double dist = s.vitesse * m_dureeS * avance * 0.5;
            const double x = m_origine.x() + std::cos(s.angle) * dist;
            const double y = m_origine.y() + std::sin(s.angle) * dist
                             + 140.0 * t * t;                           // retombe doucement (gravite)
            const double r = s.rayon * (1.0 - 0.6 * t);

            QColor coeur = m_couleur;
            coeur.setAlphaF(1.0 - t);
            QColor halo = m_couleur;
            halo.setAlphaF((1.0 - t) * 0.25);

            p.setBrush(halo);
            p.drawEllipse(QPointF(x, y), r * 2.4, r * 2.4);
            p.setBrush(coeur);
            p.drawEllipse(QPointF(x, y), r, r);
        }
    }

private:
    QPoint m_origine;
    QColor m_couleur;
    double m_dureeS;
    double m_t = 0.0;
    QVector<Particule> m_particules;
};

} // namespace

void etincelles(QWidget *source, const QColor &couleur, int nombre, int dureeMs)
{
    if (!source) return;
    QWidget *fenetre = source->window();
    const QPoint centre = source->mapTo(fenetre, source->rect().center());
    new Particules(fenetre, centre, couleur, nombre, dureeMs);
}

namespace {

// Liste les widgets poses directement dans un layout (y compris les layouts imbriques)
void collecter(QLayout *layout, QList<QWidget *> &sortie)
{
    for (int i = 0; i < layout->count(); ++i) {
        QLayoutItem *item = layout->itemAt(i);
        if (QWidget *w = item->widget()) {
            sortie << w;
        } else if (QLayout *sous = item->layout()) {
            collecter(sous, sortie);
        }
    }
}

} // namespace

void cascadeEnfants(QWidget *page, int pasMs, int dureeMs, int decalagePx)
{
    if (!page || !page->layout()) return;

    QList<QWidget *> liste;
    collecter(page->layout(), liste);

    int i = 0;
    for (QWidget *w : liste) {
        // Si le widget a deja un effet (ex. ombre d'une carte), on le garde :
        // dans ce cas l'element glisse seulement, sans fondu.
        QPointer<QGraphicsOpacityEffect> effet;
        if (!w->graphicsEffect()) {
            effet = new QGraphicsOpacityEffect(w);
            effet->setOpacity(0.0);
            w->setGraphicsEffect(effet);
        }

        const int retard = 60 + i * pasMs;
        ++i;

        QTimer::singleShot(retard, w, [w, effet, dureeMs, decalagePx]() {
            const QPoint finale = w->pos();   // lue ici : le layout est alors en place

            auto *groupe = new QParallelAnimationGroup(w);

            if (effet) {
                auto *fondu = new QPropertyAnimation(effet.data(), "opacity", groupe);
                fondu->setDuration(dureeMs);
                fondu->setStartValue(0.0);
                fondu->setEndValue(1.0);
                fondu->setEasingCurve(QEasingCurve::OutCubic);
            }

            auto *monte = new QPropertyAnimation(w, "pos", groupe);
            monte->setDuration(dureeMs);
            monte->setStartValue(finale + QPoint(0, decalagePx));
            monte->setEndValue(finale);
            monte->setEasingCurve(QEasingCurve::OutBack);   // petit rebond a l'arrivee

            QObject::connect(groupe, &QParallelAnimationGroup::finished, w, [w, effet]() {
                if (effet && w->graphicsEffect() == effet.data()) {
                    w->setGraphicsEffect(nullptr);
                }
            });
            groupe->start(QAbstractAnimation::DeleteWhenStopped);
        });
    }
}

void cascade(const QList<QWidget *> &widgets, int pasMs, int dureeMs)
{
    int i = 0;
    for (QWidget *w : widgets) {
        fondu(w, dureeMs, i * pasMs);
        ++i;
    }
}

void lueur(QWidget *w, const QColor &couleur, int dureeMs)
{
    if (!w) return;

    auto *ombre = new QGraphicsDropShadowEffect(w);
    ombre->setColor(couleur);
    ombre->setOffset(0, 0);
    ombre->setBlurRadius(0);
    w->setGraphicsEffect(ombre);

    auto *a = new QPropertyAnimation(ombre, "blurRadius", w);
    a->setDuration(dureeMs);
    a->setKeyValueAt(0.0, 0.0);
    a->setKeyValueAt(0.4, 30.0);   // le halo est a son maximum
    a->setKeyValueAt(1.0, 0.0);
    a->setEasingCurve(QEasingCurve::InOutQuad);
    QObject::connect(a, &QPropertyAnimation::finished, w, [w]() { w->setGraphicsEffect(nullptr); });
    a->start(QAbstractAnimation::DeleteWhenStopped);
}

void compteur(QLabel *label, int cible, int dureeMs, const QString &suffixe)
{
    if (!label) return;

    auto *a = new QVariantAnimation(label);
    a->setDuration(dureeMs);
    a->setStartValue(0);
    a->setEndValue(cible);
    a->setEasingCurve(QEasingCurve::OutCubic);
    QObject::connect(a, &QVariantAnimation::valueChanged, label,
                     [label, suffixe](const QVariant &v) {
                         label->setText(QString::number(v.toInt()) + suffixe);
                     });
    QObject::connect(a, &QVariantAnimation::finished, label,
                     [label, cible, suffixe]() {
                         label->setText(QString::number(cible) + suffixe);
                     });
    a->start(QAbstractAnimation::DeleteWhenStopped);
}

namespace {

// Filtre d'evenements : chaque QDialog qui s'affiche apparait en fondu.
class FonduDialogues : public QObject
{
public:
    using QObject::QObject;

protected:
    bool eventFilter(QObject *obj, QEvent *ev) override
    {
        if (ev->type() == QEvent::Show) {
            auto *dlg = qobject_cast<QDialog *>(obj);
            if (dlg && dlg->isWindow() && !dlg->property("fxFondu").toBool()) {
                dlg->setProperty("fxFondu", true);
                dlg->setWindowOpacity(0.0);
                auto *a = new QPropertyAnimation(dlg, "windowOpacity", dlg);
                a->setDuration(220);
                a->setStartValue(0.0);
                a->setEndValue(1.0);
                a->setEasingCurve(QEasingCurve::OutCubic);
                a->start(QAbstractAnimation::DeleteWhenStopped);
            }
        }
        return QObject::eventFilter(obj, ev);
    }
};

// Filtre d'evenements : un halo dore s'allume quand la souris survole un bouton.
class SurvolBoutons : public QObject
{
public:
    using QObject::QObject;

protected:
    bool eventFilter(QObject *obj, QEvent *ev) override
    {
        auto *btn = qobject_cast<QPushButton *>(obj);
        if (btn) {
            switch (ev->type()) {
            case QEvent::Enter:
                if (btn->isEnabled()) animer(btn, true);
                break;
            case QEvent::Leave:
                animer(btn, false);
                break;
            case QEvent::Hide:
            case QEvent::EnabledChange:
                retirer(btn);
                break;
            default:
                break;
            }
        }
        return QObject::eventFilter(obj, ev);
    }

private:
    static void retirer(QPushButton *btn)
    {
        if (btn->graphicsEffect() && btn->graphicsEffect()->objectName() == QLatin1String("fxSurvol")) {
            btn->setGraphicsEffect(nullptr);
        }
    }

    static void animer(QPushButton *btn, bool entrer)
    {
        QGraphicsDropShadowEffect *ombre = nullptr;
        if (QGraphicsEffect *existant = btn->graphicsEffect()) {
            // Un autre effet est deja actif (ex. lueur) : on ne touche a rien
            if (existant->objectName() != QLatin1String("fxSurvol")) return;
            ombre = static_cast<QGraphicsDropShadowEffect *>(existant);
        } else {
            if (!entrer) return;
            ombre = new QGraphicsDropShadowEffect(btn);
            ombre->setObjectName(QStringLiteral("fxSurvol"));
            ombre->setColor(QColor(201, 162, 39));
            ombre->setOffset(0, 0);
            ombre->setBlurRadius(0);
            btn->setGraphicsEffect(ombre);
        }

        // On arrete l'animation precedente pour eviter qu'elles se battent
        if (auto *ancienne = btn->findChild<QPropertyAnimation *>(QStringLiteral("fxSurvolAnim"))) {
            ancienne->stop();
        }

        auto *a = new QPropertyAnimation(ombre, "blurRadius", btn);
        a->setObjectName(QStringLiteral("fxSurvolAnim"));
        a->setDuration(220);
        a->setStartValue(ombre->blurRadius());
        a->setEndValue(entrer ? 24.0 : 0.0);
        a->setEasingCurve(QEasingCurve::OutCubic);
        if (!entrer) {
            QObject::connect(a, &QPropertyAnimation::finished, btn, [btn]() { retirer(btn); });
        }
        a->start(QAbstractAnimation::DeleteWhenStopped);
    }
};

} // namespace

void activerFonduDialogues()
{
    if (qApp) {
        qApp->installEventFilter(new FonduDialogues(qApp));
    }
}

void activerSurvolBoutons()
{
    if (qApp) {
        qApp->installEventFilter(new SurvolBoutons(qApp));
    }
}

} // namespace Fx