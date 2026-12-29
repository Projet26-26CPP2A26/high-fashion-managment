// Conduit la vraie application d'après un scénario, un ordre par ligne : AUREA_PILOTE=fichier.
#include <QApplication>
#include <QComboBox>
#include <QDialog>
#include <QElapsedTimer>
#include <QFile>
#include <QFileInfo>
#include <QLabel>
#include <QLineEdit>
#include <QListWidget>
#include <QPlainTextEdit>
#include <QPushButton>
#include <QRegularExpression>
#include <QTableView>
#include <QTimer>
#include <cstdio>

namespace {
QStringList ordres;
QString dossier;
QElapsedTimer attente;

void dire(const QString &texte)
{
    std::printf("%s\n", texte.toUtf8().constData());
    std::fflush(stdout);
}

QWidget *fenetre()
{
    QWidget *choix = QApplication::activeModalWidget();
    const QWidgetList fenetres = choix ? QWidgetList() : QApplication::topLevelWidgets();
    for (QWidget *w : fenetres) {
        const Qt::WindowType type = w->windowType();
        if (w->isVisible() && (type == Qt::Window || type == Qt::Dialog || type == Qt::Popup)
            && (!choix || w->width() * w->height() > choix->width() * choix->height())) {
            choix = w;
        }
    }
    if (QWidget *menu = QApplication::activePopupWidget()) {
        return menu;
    }
    // Les fenêtres de saisie d'AUREA sont posées dans la page : la dernière est au-dessus.
    QWidget *dessus = choix;
    for (QDialog *d : choix ? choix->findChildren<QDialog *>("aureaDialog") : QList<QDialog *>()) {
        dessus = d->isVisible() ? d : dessus;
    }
    return dessus;
}

template <class T>
QList<T *> visibles(QWidget *w)
{
    QList<T *> liste;
    for (T *enfant : w->findChildren<T *>()) {
        if (enfant->isVisible()) {
            liste << enfant;
        }
    }
    return liste;
}

QStringList textes(QWidget *w)
{
    QStringList liste;
    for (const QLabel *l : visibles<QLabel>(w)) {
        liste << l->text();
    }
    for (const QAbstractButton *b : visibles<QAbstractButton>(w)) {
        liste << b->text();
    }
    for (const QListWidget *l : visibles<QListWidget>(w)) {
        for (int i = 0; i < l->count(); ++i) {
            liste << l->item(i)->text();
        }
    }
    for (const QTableView *t : visibles<QTableView>(w)) {
        for (int i = 0; t->model() && i < t->model()->rowCount(); ++i) {
            for (int c = 0; c < t->model()->columnCount(); ++c) {
                liste << t->model()->index(i, c).data().toString();
            }
        }
    }
    liste.removeAll(QString());
    return liste;
}

// Vrai quand l'ordre est fini ; faux pour réessayer un peu plus tard.
bool executer(const QString &ordre)
{
    const QString verbe = ordre.section(' ', 0, 0), reste = ordre.section(' ', 1);
    if (verbe == "pause") {
        return attente.elapsed() > reste.toInt();
    }
    QWidget *w = fenetre();
    if (!w) {
        return false;
    }
    if (verbe == "attendre") {
        return textes(w).join('\n').contains(QRegularExpression(
            reste, QRegularExpression::CaseInsensitiveOption | QRegularExpression::MultilineOption));
    }
    if (verbe == "clic") {
        QAbstractButton *cible = nullptr;
        for (QAbstractButton *b : visibles<QAbstractButton>(w)) {
            if (b->isEnabled() && (b->objectName() == reste || b->text().contains(reste, Qt::CaseInsensitive))
                && (!cible || b->text().size() < cible->text().size())) {
                cible = b;
            }
        }
        if (cible) {
            QTimer::singleShot(0, cible, [cible] {
                cible->click();
            });
        }
        return cible;
    }
    if (verbe == "champ") {
        const QList<QLineEdit *> champs = visibles<QLineEdit>(w);
        QLineEdit *c = champs.value(reste.section(' ', 0, 0).toInt());
        if (c) {
            c->setText(reste.section(' ', 1));
            emit c->textEdited(c->text());
        }
        return c;
    }
    if (verbe == "motif") {
        const QList<QPlainTextEdit *> champs = visibles<QPlainTextEdit>(w);
        if (!champs.isEmpty()) {
            champs.first()->setPlainText(reste);
        }
        return !champs.isEmpty();
    }
    if (verbe == "choix") {
        for (QComboBox *c : visibles<QComboBox>(w)) {
            const int i = c->findText(reste, Qt::MatchContains);
            if (i >= 0) {
                c->setCurrentIndex(i);
                return true;
            }
        }
        return false;
    }
    if (verbe == "ligne") {
        for (QTableView *t : visibles<QTableView>(w)) {
            for (int i = 0; t->model() && i < t->model()->rowCount(); ++i) {
                for (int c = 0; c < t->model()->columnCount(); ++c) {
                    if (t->model()->index(i, c).data().toString().contains(reste)) {
                        t->selectRow(i);
                        return true;
                    }
                }
            }
        }
        return false;
    }
    if (verbe == "taille") {
        w->showNormal();
        w->resize(reste.section(' ', 0, 0).toInt(), reste.section(' ', 1).toInt());
        return true;
    }
    if (verbe == "image") {
        w->grab().save(dossier + '/' + reste + ".png");
        return true;
    }
    if (verbe == "textes") {
        dire(textes(w).join(" | ").simplified());
        return true;
    }
    if (verbe == "fermer") {
        QTimer::singleShot(0, w, &QWidget::close);
        return true;
    }
    if (verbe == "dire") {
        dire(reste);
        return true;
    }
    dire("ORDRE INCONNU " + ordre);
    return true;
}

void avancer()
{
    if (ordres.isEmpty()) {
        return;
    }
    const QString ordre = ordres.first();
    // Le prochain tour est prévu avant l'action : une fenêtre modale ne bloque pas le pilote.
    QTimer::singleShot(120, qApp, avancer);
    if (executer(ordre)) {
        ordres.removeFirst();
        attente.restart();
    } else if (!ordre.startsWith("pause") && attente.elapsed() > 90000) {
        dire("ECHEC " + ordre);
        if (QWidget *w = fenetre()) {
            w->grab().save(dossier + "/echec.png");
            dire(textes(w).join(" | ").simplified());
        }
        std::_Exit(3);
    }
}

void demarrer()
{
    if (QCoreApplication::arguments().contains("--watch")) {
        return;
    }
    QFile fichier(qEnvironmentVariable("AUREA_PILOTE"));
    if (!fichier.open(QIODevice::ReadOnly)) {
        return;
    }
    dossier = QFileInfo(fichier).absolutePath();
    for (const QString &ligne : QString::fromUtf8(fichier.readAll()).split('\n')) {
        const QString propre = ligne.trimmed();
        if (!propre.isEmpty() && !propre.startsWith('#')) {
            ordres << propre;
        }
    }
    attente.start();
    QTimer::singleShot(500, qApp, avancer);
}
}

Q_COREAPP_STARTUP_FUNCTION(demarrer)
