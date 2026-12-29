#include "activitystore.h"
#include "api.h"
#include "appels.h"
#include <QFile>
#include <QFileInfo>
#include <QSettings>
#include <algorithm>

namespace {
constexpr int kProjectionMax = 45;

QDateTime moment(const QJsonValue &v)
{
    return QDateTime::fromString(v.toString(), Qt::ISODate);
}

WorkSession seanceDe(const QJsonObject &o)
{
    WorkSession s;
    s.id = o.value("id").toInt();
    s.name = ActivityStore::referenceOf(o.value("employe").toInt());
    s.position = o.value("poste").toString();
    s.task = o.value("tache").toString();
    s.state = o.value("etat").toString();
    s.endReason = o.value("motif").toString();
    s.via = o.value("via").toString();
    s.login = moment(o.value("debut"));
    s.lastSeen = moment(o.value("vue"));
    s.logout = moment(o.value("fin"));
    s.work = o.value("travail").toInt();
    s.pause = o.value("pause").toInt();
    s.idle = o.value("inactif").toInt();
    s.off = o.value("horsPoste").toInt();
    s.online = o.value("enLigne").toBool();
    return s;
}

WorkTask tacheDe(const QJsonObject &o)
{
    WorkTask t;
    t.id = o.value("id").toInt();
    t.who = ActivityStore::referenceOf(o.value("employe").toInt());
    t.title = o.value("titre").toString();
    t.planned = o.value("prevu").toInt();
    t.spent = o.value("passe").toInt();
    t.state = o.value("etat").toInt();
    t.specialty = o.value("specialite").toString();
    t.details = o.value("details").toString();
    const QJsonArray etapes = o.value("etapes").toArray();
    for (const QJsonValue &etape : etapes) {
        t.steps << etape.toString();
    }
    t.stepsDone = o.value("faites").toInt();
    t.note = o.value("note").toString();
    t.feedback = o.value("retour").toString();
    t.rating = o.value("evaluation").toInt();
    t.attachment = o.value("depot").toInt();
    t.file = o.value("fichier").toString();
    return t;
}

QVector<WorkTask> tachesDe(const QJsonArray &liste)
{
    QVector<WorkTask> taches;
    for (const QJsonValue &v : liste) {
        taches.append(tacheDe(v.toObject()));
    }
    return taches;
}
}

QJsonObject ActivityStore::totals(const WorkSession &s)
{
    return {{"id", s.id}, {"etat", s.state}, {"travail", s.work}, {"pause", s.pause}, {"inactif", s.idle},
        {"horsPoste", s.off}};
}

bool ActivityStore::start(WorkSession &session, DayStart *day)
{
    // Travail gardé sur ce poste si le serveur était injoignable à la fin de la séance précédente.
    QSettings local;
    const QString cle = QStringLiteral("reprise/") + session.name;
    const QJsonObject reprise = QJsonObject::fromVariantMap(local.value(cle).toMap());
    QJsonObject r;
    if (!Appels::faire("seances.ouvrir", {{"reprise", reprise}}, &m_error, &r)) {
        return false;
    }
    local.remove(cle);
    session.id = r.value("id").toInt();
    session.login = moment(r.value("debut"));
    session.lastSeen = session.login;
    session.via = r.value("via").toString();
    session.state = QStringLiteral("Actif");
    session.online = true;
    if (day) {
        day->work = r.value("travailAvant").toInt();
        day->pause = r.value("pauseAvant").toInt();
        day->sessionsEver = r.value("jamais").toInt();
        day->sessionsToday = r.value("avant").toInt();
    }
    return true;
}

void ActivityStore::keepForLater(const WorkSession &session, const QJsonObject &message)
{
    QJsonObject totaux = message;
    totaux.insert("vue", Horloge::maintenant().toString(Qt::ISODate));
    QSettings().setValue(QStringLiteral("reprise/") + session.name, totaux.toVariantMap());
}

void ActivityStore::forgetKept(const WorkSession &session)
{
    QSettings().remove(QStringLiteral("reprise/") + session.name);
}

QVector<WorkTask> ActivityStore::myTasks(double *rating)
{
    const QJsonObject r = Appels::lire("taches.miennes", {"taches"}, &m_error);
    if (rating) {
        *rating = r.value("moyenne").toDouble();
    }
    return tachesDe(r.value("taches").toArray());
}

bool ActivityStore::saveNow(const QJsonObject &message)
{
    return Appels::faire("seances.enregistrer", message, &m_error);
}

bool ActivityStore::startTask(int id)
{
    return Appels::faire("taches.demarrer", {{"id", id}}, &m_error);
}

bool ActivityStore::setSteps(int id, int mask)
{
    return Appels::faire("taches.etapes", {{"id", id}, {"faites", mask}}, &m_error);
}

bool ActivityStore::submit(const WorkTask &task, const QString &note, const QString &path)
{
    QJsonObject args{{"id", task.id}, {"note", note}, {"passe", task.spent}};
    if (!path.isEmpty()) {
        QFile fichier(path);
        if (!fichier.open(QIODevice::ReadOnly)) {
            m_error = QStringLiteral("Le fichier joint est introuvable ou illisible.");
            return false;
        }
        args.insert("nom", QFileInfo(path).fileName());
        args.insert("contenu", QString::fromLatin1(fichier.readAll().toBase64()));
    }
    return Appels::faire("taches.deposer", args, &m_error);
}

QVector<WorkSession> ActivityStore::sessions(const QDate &day)
{
    const QDateTime maintenant = Horloge::maintenant();
    QVector<WorkSession> liste;
    const QJsonArray lignes = Appels::liste(
        "seances.liste", {"seances", "taches", "employes"}, &m_error, {{"jour", day.toString(Qt::ISODate)}});
    for (const QJsonValue &v : lignes) {
        WorkSession s = seanceDe(v.toObject());
        if (s.online && !s.ended()) {
            // Entre deux envois du poste, le compteur en cours continue d'avancer à l'écran.
            const int depuis = std::clamp(int(s.lastSeen.secsTo(maintenant)), 0, kProjectionMax);
            int &compteur = s.state == QStringLiteral("En pause") ? s.pause
                : s.state == QStringLiteral("Inactif")            ? s.idle
                : s.state == QStringLiteral("PC coupé")           ? s.off
                                                                  : s.work;
            compteur += depuis;
            s.lastSeen = maintenant;
        }
        liste.append(s);
    }
    return liste;
}

QVector<ActivityEvent> ActivityStore::events(const QDate &day, const QString &who)
{
    QVector<ActivityEvent> liste;
    const QJsonArray lignes = Appels::liste(
        "journal.liste", {"journal"}, &m_error, {{"jour", day.toString(Qt::ISODate)}, {"employe", idOf(who)}});
    for (const QJsonValue &v : lignes) {
        const QJsonObject o = v.toObject();
        liste.append({moment(o.value("le")), o.value("qui").toString(), o.value("texte").toString()});
    }
    return liste;
}

QVector<WorkTask> ActivityStore::allTasks()
{
    return tachesDe(Appels::liste("taches.liste", {"taches"}, &m_error));
}

QHash<QString, QVector<WorkTask>> ActivityStore::tasksByPerson()
{
    QHash<QString, QVector<WorkTask>> parEmploye;
    for (const WorkTask &t : allTasks()) {
        parEmploye[t.who].append(t);
    }
    return parEmploye;
}

QVector<WorkTask> ActivityStore::tasks(const QString &who)
{
    return tasksByPerson().value(who);
}

QVector<WorkTask> ActivityStore::openTasks()
{
    QVector<WorkTask> liste = allTasks();
    liste.removeIf([](const WorkTask &t) {
        return t.state == WorkTask::Done;
    });
    return liste;
}

QVector<WorkTask> ActivityStore::pendingReviews()
{
    QVector<WorkTask> liste = allTasks();
    liste.removeIf([](const WorkTask &t) {
        return t.state != WorkTask::Submitted;
    });
    return liste;
}

bool ActivityStore::review(int id, bool accept, int rating, const QString &feedback)
{
    return Appels::faire(
        "taches.revoir", {{"id", id}, {"accepte", accept}, {"note", rating}, {"retour", feedback}}, &m_error);
}

bool ActivityStore::readFile(int attachment, QString *name, QByteArray *content)
{
    QJsonObject r;
    if (!Appels::faire("fichiers.lire", {{"depot", attachment}}, &m_error, &r)) {
        return false;
    }
    *name = r.value("nom").toString();
    *content = QByteArray::fromBase64(r.value("contenu").toString().toLatin1());
    return true;
}

int ActivityStore::acceptedToday()
{
    return Appels::lire("taches.qualite", {"taches"}, &m_error).value("acceptees").toInt();
}

double ActivityStore::averageRating()
{
    return Appels::lire("taches.qualite", {"taches"}, &m_error).value("moyenne").toDouble();
}

ReviewStats ActivityStore::reviewStats(const QString &who)
{
    const QJsonObject r = Appels::lire("taches.bilan", {"taches"}, &m_error, {{"employe", idOf(who)}});
    ReviewStats s;
    s.accepted = r.value("acceptees").toInt();
    s.rating = r.value("moyenne").toDouble();
    return s;
}

QVector<int> ActivityStore::dailyWork(const QString &who, int days)
{
    QVector<int> liste;
    const QJsonArray r =
        Appels::liste("seances.semaine", {"seances"}, &m_error, {{"employe", idOf(who)}, {"jours", days}});
    for (const QJsonValue &v : r) {
        liste.append(v.toInt());
    }
    liste.resize(days);
    return liste;
}

int ActivityStore::countEvents(const QString &who, const QString &text, const QDate &day)
{
    const Reponse r = Api::instance().appeler("journal.compter",
        {{"texte", text}, {"employe", idOf(who)}, {"jour", day.toString(Qt::ISODate)}});
    m_error = r.ok ? QString() : r.message;
    return r.donnees.toInt();
}

bool ActivityStore::log(const QString &who, const QString &text)
{
    return Appels::faire("journal.ajouter", {{"employe", idOf(who)}, {"texte", text}}, &m_error);
}

QVector<AccessEntry> ActivityStore::entries(int limit, const QString &via, EntryFilter filter)
{
    const QString filtre = filter == EntryFilter::Refusals ? QStringLiteral("refus")
        : filter == EntryFilter::Passages                  ? QStringLiteral("passages")
                                                           : QString();
    QVector<AccessEntry> liste;
    const QJsonArray lignes = Appels::liste(
        "journal.passages", {"journal"}, &m_error, {{"limite", limit}, {"via", via}, {"filtre", filtre}});
    for (const QJsonValue &v : lignes) {
        const QJsonObject o = v.toObject();
        AccessEntry e;
        e.id = o.value("id").toInt();
        e.at = moment(o.value("le"));
        e.who = o.value("qui").toString();
        e.label = o.value("libelle").toString();
        e.via = o.value("via").toString();
        e.kind = o.value("genre").toString();
        e.detail = o.value("detail").toString();
        liste.append(e);
    }
    return liste;
}
