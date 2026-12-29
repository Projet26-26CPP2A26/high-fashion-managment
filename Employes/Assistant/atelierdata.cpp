#include "atelierassistant.h"
#include "client.h"
#include "materialrepository.h"
#include "order.h"
#include "productionstore.h"
#include <QHash>
#include <QMap>
#include <QSqlQuery>
#include <algorithm>

QString AtelierAssistant::data()
{
    return QStringList{clientData(), orderData(), materialData(), productionData()}.join('\n');
}

QString AtelierAssistant::clientData()
{
    const Client::Stats stats = Client::statistiques();
    const QList<Client::LigneFidelite> list = Client::classementFidelite();
    QHash<int, QString> sizes;
    for (const Client &c : Client::afficher()) {
        sizes.insert(c.getID(), c.getMensuration());
    }
    QStringList out;
    out << QStringLiteral("GESTION DES CLIENTS : %1 clients, %2 VIP, score moyen %3, retouches à prévoir %4")
               .arg(stats.total)
               .arg(stats.vip)
               .arg(stats.scoreMoyen, 0, 'f', 0)
               .arg(stats.retouches);
    out << QStringLiteral("Clients : id | nom | catégorie | score | commandes | montant total DT | mensurations | "
                          "taille conseillée | retouches");
    for (int i = 0; i < std::min<int>(int(list.size()), 60); ++i) {
        const Client::LigneFidelite &c = list[i];
        Client::Evolution change;
        const bool compared = Client::evolutionClient(c.id, change);
        const QString size = Client::tailleRecommandee(c.id);
        out << QStringLiteral("%1 | %2 | %3 | %4 | %5 | %6 | %7 | %8 | %9")
                   .arg(c.id)
                   .arg(c.nom, c.categorie)
                   .arg(c.score)
                   .arg(c.nbCommandes)
                   .arg(c.montant, 0, 'f', 0)
                   .arg(sizes.value(c.id).isEmpty() ? QStringLiteral("-") : sizes.value(c.id),
                       size.isEmpty() ? QStringLiteral("-") : size,
                       compared && change.niveau > 0 ? change.conseil : QStringLiteral("aucune"));
    }
    if (list.size() > 60) {
        out << QStringLiteral("(liste tronquée)");
    }
    return out.join('\n');
}

QString AtelierAssistant::orderData()
{
    QHash<int, QString> names;
    for (const AtelierClient &c : AtelierClient::afficher()) {
        names.insert(c.id(), c.nom());
    }
    QVector<AtelierOrder> list = AtelierOrder::afficher();
    const QSet<int> busy = AtelierOrder::surcharges(list);
    const QDate today = QDate::currentDate();
    double total = 0, month = 0, remaining = 0;
    int overdue = 0, urgent = 0;
    QMap<QString, int> states;
    for (const AtelierOrder &o : list) {
        total += o.montant();
        remaining += o.montant() - o.acompte();
        month += o.date().year() == today.year() && o.date().month() == today.month() ? o.montant() : 0;
        ++states[o.statut()];
        if (o.enRetard()) {
            ++(o.livraison() < today ? overdue : urgent);
        }
    }
    QStringList counts;
    for (auto it = states.cbegin(); it != states.cend(); ++it) {
        counts << it.key() + " " + QString::number(it.value());
    }
    QStringList out;
    out << QStringLiteral("GESTION DES COMMANDES : %1 commandes (%2), chiffre d'affaires %3 DT dont %4 DT ce mois, "
                          "montants moins acomptes %5 DT, livraison dépassée %6, critiques %7")
               .arg(list.size())
               .arg(counts.join(", "), amount(total), amount(month), amount(remaining))
               .arg(overdue)
               .arg(urgent);
    std::stable_sort(list.begin(), list.end(), [](const AtelierOrder &a, const AtelierOrder &b) {
        const bool first = a.statut() == QStringLiteral("Livrée"), second = b.statut() == QStringLiteral("Livrée");
        return first != second ? second : a.livraison() < b.livraison();
    });
    out << QStringLiteral("Commandes : référence | client | modèle | montant DT | acompte DT | date | livraison | statut | suivi");
    for (int i = 0; i < std::min<int>(int(list.size()), 80); ++i) {
        const AtelierOrder &o = list[i];
        out << QStringLiteral("CMD-%1 | %2 | %3 | %4 | %5 | %6 | %7 | %8 | %9")
                   .arg(o.id(), 4, 10, QChar('0'))
                   .arg(names.value(o.clientId()), o.modele(), amount(o.montant()), amount(o.acompte()),
                       o.date().toString("dd/MM/yyyy"), o.livraison().toString("dd/MM/yyyy"), o.statut(),
                       Suivi::pour(o, busy.contains(o.id())).texte());
    }
    if (list.size() > 80) {
        out << QStringLiteral("(liste tronquée)");
    }
    QSqlQuery q;
    if (q.exec("SELECT l.commande_id, m.name, l.quantite, m.unit FROM commande_matieres l "
               "JOIN materials m ON m.id = l.matiere_id ORDER BY l.commande_id DESC, m.name")) {
        out << QStringLiteral("Matières utilisées par commande : commande | matière | quantité");
        int rows = 0;
        while (q.next() && rows++ < 80) {
            out << QStringLiteral("CMD-%1 | %2 | %3 %4")
                       .arg(q.value(0).toInt(), 4, 10, QChar('0'))
                       .arg(q.value(1).toString(), amount(q.value(2).toDouble()), q.value(3).toString());
        }
    }
    return out.join('\n');
}

QString AtelierAssistant::materialData()
{
    MaterialRepository stock;
    const QVector<Material> list = stock.loadMaterials();
    double value = 0;
    int low = 0;
    for (const Material &m : list) {
        value += m.quantity() * m.price();
        low += m.low();
    }
    QStringList out;
    out << QStringLiteral("GESTION DES MATIÈRES : %1 matières, valeur du stock %2 DT, %3 sous le seuil minimal")
               .arg(list.size())
               .arg(amount(value))
               .arg(low);
    out << QStringLiteral("Matières : id | nom | type | couleur | stock | seuil | unité | prix DT | fournisseur | lot | à commander");
    for (int i = 0; i < std::min<int>(int(list.size()), 100); ++i) {
        const Material &m = list[i];
        out << QStringLiteral("%1 | %2 | %3 | %4 | %5 | %6 | %7 | %8 | %9")
                   .arg(m.id())
                   .arg(m.name(), m.type(), m.color(), amount(m.quantity()), amount(m.minimum()), m.unit(), amount(m.price()),
                       m.supplier())
                + " | " + m.lot() + " | " + (m.low() ? amount(m.toOrder()) + " " + m.unit() : QStringLiteral("non"));
    }
    if (list.size() > 100) {
        out << QStringLiteral("(liste tronquée)");
    }
    return out.join('\n');
}

QString AtelierAssistant::productionData()
{
    TaskStore store;
    QVector<Task> list = store.all();
    int done = 0, late = 0, sum = 0;
    for (const Task &t : list) {
        done += t.done();
        late += t.late();
        sum += t.progress;
    }
    QStringList out;
    out << QStringLiteral("GESTION DE PRODUCTION : %1 tâches, %2 terminées, %3 en retard, avancement moyen %4 %")
               .arg(list.size())
               .arg(done)
               .arg(late)
               .arg(list.isEmpty() ? 0 : sum / int(list.size()));
    out << QStringLiteral("Étapes possibles : ") + TaskStore::steps().join(", ");
    std::stable_sort(list.begin(), list.end(), [](const Task &a, const Task &b) {
        return a.done() != b.done() ? b.done() : a.end < b.end;
    });
    out << QStringLiteral("Tâches de production : référence | commande | étape | employé | début | fin prévue | priorité | "
                          "avancement % | avancement attendu % | en retard");
    for (int i = 0; i < std::min<int>(int(list.size()), 80); ++i) {
        const Task &t = list[i];
        out << QStringLiteral("%1 | %2 | %3 | %4 | %5 | %6 | %7")
                   .arg(t.ref(), t.orderRef(), t.step, t.employeeId ? t.employeeLabel() : QStringLiteral("non affectée"),
                       t.start.toString("dd/MM/yyyy"), t.end.toString("dd/MM/yyyy"), t.priority)
                + QStringLiteral(" | %1 | %2 | %3").arg(t.progress).arg(t.expected()).arg(t.late() ? "oui" : "non");
    }
    if (list.size() > 80) {
        out << QStringLiteral("(liste tronquée)");
    }
    return out.join('\n');
}

QVector<QStringList> AtelierAssistant::issues()
{
    const QString day = QDate::currentDate().toString(Qt::ISODate);
    QVector<QStringList> out;
    int late = 0;
    for (const AtelierOrder &o : AtelierOrder::afficher()) {
        late += o.enRetard();
    }
    if (late > 0) {
        out.append({"orders:" + day + QString::number(late),
            QStringLiteral("**%1 commande(s)** en retard ou critiques").arg(late),
            QStringLiteral("Commandes en retard ou critiques ?")});
    }
    int low = 0;
    MaterialRepository stock;
    for (const Material &m : stock.loadMaterials()) {
        low += m.low();
    }
    if (low > 0) {
        out.append({"stock:" + day + QString::number(low), QStringLiteral("**%1 matière(s)** sous le seuil minimal").arg(low),
            QStringLiteral("Matières à commander ?")});
    }
    int waiting = 0;
    TaskStore store;
    for (const Task &t : store.all()) {
        waiting += t.late();
    }
    if (waiting > 0) {
        out.append({"production:" + day + QString::number(waiting),
            QStringLiteral("**%1 tâche(s) de production** en retard").arg(waiting),
            QStringLiteral("Production en retard ?")});
    }
    return out;
}
