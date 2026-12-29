#include "activite.h"
#include "base.h"
#include "comptes.h"
#include "operations.h"
#include "registre.h"
#include "serveur.h"
#include "serveurconfig.h"
#include <QCommandLineParser>
#include <QCoreApplication>
#include <QDateTime>
#include <QDir>
#include <QFile>
#include <QMutex>
#include <QSslSocket>
#include <QTextStream>
#include <QTimer>
#include <cstdio>
#include <qt_windows.h>

namespace {
void journaliser(QtMsgType, const QMessageLogContext &contexte, const QString &texte)
{
    static QMutex verrou;
    static QFile fichier;
    const QMutexLocker garde(&verrou);
    const QDateTime maintenant = QDateTime::currentDateTime();
    const QByteArray ligne = QStringLiteral("%1 %2 %3\n")
                                 .arg(maintenant.toString(QStringLiteral("yyyy-MM-dd HH:mm:ss.zzz")),
                                     QString::fromLatin1(contexte.category), texte)
                                 .toUtf8();
    std::fwrite(ligne.constData(), 1, size_t(ligne.size()), stderr);
    std::fflush(stderr);
    const QString nom = QStringLiteral("serveur-%1.log").arg(maintenant.toString(QStringLiteral("yyyy-MM-dd")));
    const QDir dossier(QCoreApplication::applicationDirPath() + QStringLiteral("/journaux"));
    if (fichier.fileName() != dossier.filePath(nom)) {
        dossier.mkpath(QStringLiteral("."));
        fichier.close();
        fichier.setFileName(dossier.filePath(nom));
        if (!fichier.open(QIODevice::Append)) {
            return;
        }
    }
    fichier.write(ligne);
    fichier.flush();
}

QString lireSecret(const char *invite)
{
    std::fputs(invite, stdout);
    std::fflush(stdout);
    const HANDLE entree = GetStdHandle(STD_INPUT_HANDLE);
    DWORD mode = 0;
    const bool console = GetConsoleMode(entree, &mode);
    QString texte;
    if (console) {
        SetConsoleMode(entree, mode & ~DWORD(ENABLE_ECHO_INPUT));
        wchar_t tampon[256];
        DWORD lus = 0;
        if (ReadConsoleW(entree, tampon, 255, &lus, nullptr)) {
            texte = QString::fromWCharArray(tampon, int(lus));
        }
        SetConsoleMode(entree, mode);
        std::fputs("\n", stdout);
    } else {
        static QTextStream lecture(stdin);
        texte = lecture.readLine();
    }
    while (texte.endsWith(QLatin1Char('\n')) || texte.endsWith(QLatin1Char('\r'))) {
        texte.chop(1);
    }
    return texte;
}

int choisirSecret(Comptes &comptes, const QString &identifiant, bool nouveau)
{
    const QString premier = lireSecret("Mot de passe (10 caractères minimum) : ");
    if (premier != lireSecret("Répétez le mot de passe : ")) {
        std::puts("Les deux mots de passe sont différents. Rien n'a été changé.");
        return 1;
    }
    const Resultat r = nouveau ? comptes.creerAdmin(identifiant, premier)()() : comptes.remplacer(identifiant, premier)()();
    std::puts(!r.ok()    ? r.message.toUtf8().constData()
            : nouveau    ? "Compte administrateur créé."
                         : "Mot de passe remplacé.");
    return r.ok() ? 0 : 1;
}

// Un clic dans la fenêtre du serveur y ouvre une sélection de texte, qui suspendrait tous les postes.
void ignorerLesClics()
{
    const HANDLE entree = GetStdHandle(STD_INPUT_HANDLE);
    DWORD mode = 0;
    if (GetConsoleMode(entree, &mode)) {
        SetConsoleMode(entree, (mode | ENABLE_EXTENDED_FLAGS) & ~DWORD(ENABLE_QUICK_EDIT_MODE));
    }
}

int verifier()
{
    for (const char *table : {"employees", "clients", "commandes", "materials", "tache", "comptes", "taches_employe",
             "pointages", "demandes", "notifications"}) {
        QSqlQuery q = Base::executer(QStringLiteral("SELECT COUNT(*) FROM ") + QLatin1String(table));
        std::printf("%-16s %d\n", table, q.next() ? q.value(0).toInt() : -1);
    }
    QSqlQuery q = Base::executer(QStringLiteral("SELECT COUNT(*) FROM comptes WHERE role = 'ADMIN' AND actif = 1"));
    if (!q.next() || !q.value(0).toInt()) {
        std::puts("Aucun administrateur : lancez AUREA_Server --creer-admin <identifiant>.");
        return 1;
    }
    std::puts("Base prête.");
    return 0;
}

QString chercherConfig()
{
    const QString nom = QStringLiteral("serveur.local.ini");
    QDir dossier(QCoreApplication::applicationDirPath());
    do {
        if (dossier.exists(nom)) {
            return dossier.filePath(nom);
        }
    } while (dossier.cdUp());
    return nom;
}
}

int main(int argc, char *argv[])
{
    QCoreApplication app(argc, argv);
    QCoreApplication::setApplicationName(QStringLiteral("AUREA_Server"));
    qInstallMessageHandler(journaliser);
    QSslSocket::setActiveBackend(QStringLiteral("schannel"));

    QCommandLineParser options;
    options.addHelpOption();
    const QCommandLineOption fichier(QStringLiteral("config"), QStringLiteral("Fichier de configuration."),
        QStringLiteral("fichier"));
    const QCommandLineOption empreinte(
        QStringLiteral("empreinte"), QStringLiteral("Affiche l'empreinte à recopier sur les autres postes."));
    const QCommandLineOption admin(QStringLiteral("creer-admin"),
        QStringLiteral("Crée un compte administrateur ; le mot de passe est demandé."), QStringLiteral("identifiant"));
    const QCommandLineOption controle(QStringLiteral("verifier"), QStringLiteral("Vérifie la base de données."));
    const QCommandLineOption remplacement(QStringLiteral("nouveau-mot-de-passe"),
        QStringLiteral("Remplace un mot de passe oublié ; le nouveau est demandé."), QStringLiteral("identifiant"));
    options.addOptions({fichier, empreinte, admin, controle, remplacement});
    options.process(app);

    SetConsoleOutputCP(CP_UTF8);
    const QString chemin = options.isSet(fichier) ? options.value(fichier) : chercherConfig();
    const ServeurConfig config = ServeurConfig::lire(chemin);
    if (!config.valide()) {
        qCritical().noquote() << config.erreur;
        return 1;
    }
    if (options.isSet(empreinte)) {
        std::printf("%s\n", config.empreinte().constData());
        return 0;
    }

    Base::configurer(ReglagesBase::lire(chemin));
    Comptes comptes;
    if (options.isSet(admin) || options.isSet(controle) || options.isSet(remplacement)) {
        if (!Base::prete()) {
            qCritical().noquote() << Base::erreur();
            return 1;
        }
        try {
            if (options.isSet(controle)) {
                return verifier();
            }
            const bool nouveau = options.isSet(admin);
            return choisirSecret(comptes, options.value(nouveau ? admin : remplacement), nouveau);
        } catch (const std::exception &e) {
            qCritical().noquote() << QString::fromUtf8(e.what());
            return 1;
        }
    }

    ignorerLesClics();
    Operations operations;
    operations.debut = Base::debut;
    operations.valider = Base::valider;
    operations.annuler = Base::annuler;
    comptes.enregistrer(operations);
    Activite activite;
    activite.enregistrer(operations);
    Registre::employes(operations, comptes);
    Registre::clients(operations);
    Registre::commandes(operations);
    Registre::matieres(operations);
    Registre::production(operations);
    Registre::demandes(operations);
    operations.ajouter(
        QStringLiteral("serveur.etat"), Acces::Public, false, [](const Appelant &, const QJsonObject &) {
            return Resultat::reussi(
                QJsonObject{{"heure", QDateTime::currentDateTimeUtc().toString(Qt::ISODateWithMs)}});
        });

    Serveur serveur(operations);
    serveur.disponible = Base::prete;
    serveur.identifier = [&comptes](const QByteArray &jeton) {
        return comptes.identifier(jeton);
    };
    comptes.couper = [&serveur](int compte, int sauf, const QString &raison) {
        serveur.couper(compte, raison, sauf);
    };
    comptes.refusee = [&](const QString &libelle, const QString &via, const QString &detail) {
        serveur.diffuser(activite.refuser(libelle, via, detail));
    };
    activite.connexions = [&serveur] {
        return serveur.connexions();
    };
    QObject::connect(&serveur.presence(), &Presence::change, &serveur, [&serveur] {
        serveur.diffuser(Resultat::reussi({}, {QStringLiteral("seances")}));
    });
    QTimer presence;
    QObject::connect(&presence, &QTimer::timeout, &serveur, [&] {
        try {
            if (!serveur.connexions().isEmpty() && Base::prete()) {
                comptes.toucher(serveur.connexions());
            }
        } catch (const std::exception &e) {
            qWarning().noquote() << QString::fromUtf8(e.what());
        }
    });
    presence.start(5 * 60 * 1000);
    if (!Base::prete()) {
        qWarning() << "Oracle ne répond pas encore. Le serveur démarre et réessaiera.";
    }
    if (!serveur.demarrer(config.certificat, config.cle, config.https, config.wss, config.adresse)) {
        qCritical().noquote() << serveur.erreur();
        return 1;
    }
    qInfo().noquote() << QStringLiteral("Serveur AUREA prêt, ports %1 et %2.").arg(config.https).arg(config.wss);
    return app.exec();
}
