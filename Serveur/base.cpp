#include "base.h"
#include <QElapsedTimer>
#include <QLoggingCategory>
#include <QSettings>
#include <QSqlDatabase>
#include <QSqlError>

Q_LOGGING_CATEGORY(journalBase, "aurea.base")

namespace {
ReglagesBase g_reglages;
QString g_erreur;
QElapsedTimer g_essai;
constexpr int kDelaiReprise = 2000;

QString nom()
{
    return QString::fromLatin1(QSqlDatabase::defaultConnection);
}

QString piloteOracle()
{
    const QSettings registre(
        QStringLiteral("HKEY_LOCAL_MACHINE\\SOFTWARE\\ODBC\\ODBCINST.INI\\ODBC Drivers"), QSettings::NativeFormat);
    const QStringList pilotes = registre.childKeys();
    for (const QString &pilote : pilotes) {
        if (pilote.startsWith(QLatin1String("Oracle in "))) {
            return pilote;
        }
    }
    return {};
}

bool vivante()
{
    QSqlQuery q(QSqlDatabase::database(nom(), false));
    return q.exec(QStringLiteral("SELECT 1 FROM dual")) && q.next();
}

bool ouvrir()
{
    const QString pilote = g_reglages.pilote.isEmpty() ? piloteOracle() : g_reglages.pilote;
    if (pilote.isEmpty()) {
        g_erreur = QStringLiteral("Le pilote ODBC Oracle 64 bits est introuvable sur ce PC.");
        return false;
    }
    QSqlDatabase db = QSqlDatabase::addDatabase(QStringLiteral("QODBC"), nom());
    db.setDatabaseName(QStringLiteral("DRIVER={%1};DBQ=//%2:%3/%4")
                           .arg(pilote, g_reglages.hote)
                           .arg(g_reglages.port)
                           .arg(g_reglages.service));
    db.setUserName(g_reglages.utilisateur);
    db.setPassword(g_reglages.motDePasse);
    db.setConnectOptions(QStringLiteral("SQL_ATTR_LOGIN_TIMEOUT=5"));
    const bool ouverte = db.open();
    db.setPassword(QString());
    g_erreur = ouverte ? QString() : db.lastError().text().trimmed();
    return ouverte;
}
}

ReglagesBase ReglagesBase::lire(const QString &fichier)
{
    const QSettings ini(fichier, QSettings::IniFormat);
    ReglagesBase r;
    r.hote = ini.value(QStringLiteral("oracle/hote"), r.hote).toString();
    r.port = ini.value(QStringLiteral("oracle/port"), r.port).toInt();
    r.service = ini.value(QStringLiteral("oracle/service"), r.service).toString();
    r.utilisateur = ini.value(QStringLiteral("oracle/utilisateur")).toString();
    r.motDePasse = ini.value(QStringLiteral("oracle/motdepasse")).toString();
    r.pilote = ini.value(QStringLiteral("oracle/pilote")).toString();
    return r;
}

void Base::configurer(const ReglagesBase &reglages)
{
    fermer();
    g_reglages = reglages;
    g_erreur.clear();
    g_essai.invalidate();
}

bool Base::prete()
{
    if (QSqlDatabase::contains(nom()) && QSqlDatabase::database(nom(), false).isOpen()) {
        if (vivante()) {
            return true;
        }
        qCWarning(journalBase) << "connexion à Oracle perdue";
        fermer();
        g_essai.invalidate();
    }
    if (g_essai.isValid() && !g_essai.hasExpired(kDelaiReprise)) {
        return false;
    }
    const bool ouverte = ouvrir();
    if (ouverte) {
        qCInfo(journalBase) << "connecté à Oracle";
        g_essai.invalidate();
    } else {
        qCWarning(journalBase).noquote() << "Oracle injoignable :" << g_erreur;
        fermer();
        g_essai.start();
    }
    return ouverte;
}

QString Base::erreur()
{
    return g_erreur;
}

void Base::fermer()
{
    if (QSqlDatabase::contains(nom())) {
        QSqlDatabase::database(nom(), false).close();
        QSqlDatabase::removeDatabase(nom());
    }
}

QSqlQuery Base::executer(const QString &sql, const QVariantList &valeurs)
{
    QSqlDatabase db = QSqlDatabase::contains(nom()) ? QSqlDatabase::database(nom(), false) : QSqlDatabase();
    if (!db.isOpen()) {
        throw ErreurBase("base fermée");
    }
    QSqlQuery q(db);
    q.setForwardOnly(true);
    bool ok = q.prepare(sql);
    for (const QVariant &valeur : valeurs) {
        q.addBindValue(valeur);
    }
    ok = ok && q.exec();
    if (!ok) {
        throw ErreurBase((q.lastError().text().trimmed() + QStringLiteral(" [") + sql.left(80) + ']').toStdString());
    }
    return q;
}

int Base::suivant(const QString &table)
{
    // Les données d'origine ont été insérées avec des numéros fixes : la séquence doit les dépasser.
    QSqlQuery q = executer(QStringLiteral("SELECT NVL(MAX(id), 0) FROM ") + table);
    const int dernier = q.next() ? q.value(0).toInt() : 0;
    for (;;) {
        q = executer(QStringLiteral("SELECT seq_%1.NEXTVAL FROM dual").arg(table));
        if (!q.next()) {
            throw ErreurBase("séquence vide");
        }
        if (const int id = q.value(0).toInt(); id > dernier) {
            return id;
        }
    }
}

bool Base::debut()
{
    return QSqlDatabase::contains(nom()) && QSqlDatabase::database(nom(), false).transaction();
}

bool Base::valider()
{
    return QSqlDatabase::database(nom(), false).commit();
}

void Base::annuler()
{
    QSqlDatabase::database(nom(), false).rollback();
}
