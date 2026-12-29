#include "atelierassistant.h"
#include "client.h"
#include "materialrepository.h"
#include "order.h"
#include "productionstore.h"
#include <QHash>
#include <QVariant>
#include <QRegularExpression>
#include <algorithm>
#include <cmath>

AtelierAssistant::AtelierAssistant(const Card &card)
    : m_card(card)
{
}

QString AtelierAssistant::text(const QJsonObject &args, const char *key)
{
    return args.value(QLatin1String(key)).toString().trimmed();
}

double AtelierAssistant::numeric(const QJsonObject &args, const char *key)
{
    return args.value(QLatin1String(key)).toVariant().toDouble();
}

QString AtelierAssistant::bold(const QString &value)
{
    return "<b>" + value.toHtmlEscaped() + "</b>";
}

QString AtelierAssistant::amount(double value)
{
    return QString::number(value, 'f', std::abs(value - std::round(value)) < 0.005 ? 0 : 2);
}

QString AtelierAssistant::choose(const QString &wanted, const QStringList &allowed)
{
    for (const QString &a : allowed) {
        if (a.compare(wanted, Qt::CaseInsensitive) == 0) {
            return a;
        }
    }
    for (const QString &a : allowed) {
        if (wanted.size() > 2 && a.startsWith(wanted, Qt::CaseInsensitive)) {
            return a;
        }
    }
    return QString();
}

bool AtelierAssistant::readDate(const QJsonObject &args, const char *key, QDate &date, QString &problem)
{
    const QString value = text(args, key);
    if (value.isEmpty()) {
        return true;
    }
    QDate read = QDate::fromString(value.left(10), Qt::ISODate);
    if (!read.isValid()) {
        read = QDate::fromString(value, QStringLiteral("dd/MM/yyyy"));
    }
    if (!read.isValid()) {
        problem = QStringLiteral("Date invalide : « %1 ».").arg(value);
        return false;
    }
    date = read;
    return true;
}

QString AtelierAssistant::find(const QString &wanted, const QVector<Target> &list, const QString &kind, Target &out)
{
    static const QRegularExpression number(QStringLiteral("^(?:#|n°|(CMD|TSK|EMP)-?)?\\s*0*(\\d+)$"),
        QRegularExpression::CaseInsensitiveOption);
    const QRegularExpressionMatch match = number.match(wanted);
    const int id = match.hasMatch() ? match.captured(2).toInt() : 0;
    const QString prefix = match.captured(1);
    QVector<Target> found;
    for (const Target &t : list) {
        if ((id && t.id == id && t.reference.startsWith(prefix, Qt::CaseInsensitive)) || t.reference.compare(wanted, Qt::CaseInsensitive) == 0
            || t.label.compare(wanted, Qt::CaseInsensitive) == 0) {
            out = t;
            return QString();
        }
        if (!wanted.isEmpty() && !id && t.label.contains(wanted, Qt::CaseInsensitive)) {
            found.append(t);
        }
    }
    if (found.size() == 1) {
        out = found.first();
        return QString();
    }
    if (found.isEmpty()) {
        return QStringLiteral("%1 introuvable : « %2 ».").arg(kind, wanted);
    }
    QStringList names;
    for (int i = 0; i < std::min<int>(int(found.size()), 6); ++i) {
        names << found[i].reference + " " + found[i].label;
    }
    return QStringLiteral("Plusieurs résultats pour « %1 » : %2. Précisez.").arg(wanted, names.join(" ; "));
}

QVector<AtelierAssistant::Target> AtelierAssistant::clients()
{
    QVector<Target> out;
    for (const auto &c : Client::listeClients()) {
        out.append(Target{c.first, QStringLiteral("n°%1").arg(c.first), c.second});
    }
    return out;
}

QVector<AtelierAssistant::Target> AtelierAssistant::orders()
{
    QHash<int, QString> names;
    for (const auto &c : Client::listeClients()) {
        names.insert(c.first, c.second);
    }
    QVector<Target> out;
    for (const AtelierOrder &o : AtelierOrder::afficher()) {
        out.append(Target{o.id(), QStringLiteral("CMD-%1").arg(o.id(), 4, 10, QChar('0')),
            o.modele() + " · " + names.value(o.clientId())});
    }
    return out;
}

QVector<AtelierAssistant::Target> AtelierAssistant::materials()
{
    QVector<Target> out;
    MaterialRepository stock;
    for (const Material &m : stock.loadMaterials()) {
        out.append(Target{m.id(), m.lot(), m.name()});
    }
    return out;
}

QVector<AtelierAssistant::Target> AtelierAssistant::tasks()
{
    QVector<Target> out;
    TaskStore store;
    for (const Task &t : store.all()) {
        out.append(Target{t.id, t.ref(), t.step + " · " + t.orderRef() + " · " + t.employeeLabel()});
    }
    return out;
}

QVector<AtelierAssistant::Target> AtelierAssistant::employees()
{
    QVector<Target> out;
    TaskStore store;
    for (const Person &p : store.people()) {
        out.append(Target{p.id, QStringLiteral("EMP-%1").arg(p.id, 3, 10, QChar('0')), p.name});
    }
    return out;
}

QString AtelierAssistant::propose(const QString &name, const QJsonObject &args)
{
    if (name == "ajouter_mesures") {
        return measureAction(args);
    }
    if (name == "mouvement_stock") {
        return stockAction(args);
    }
    if (name.endsWith("_client")) {
        return clientAction(name, args);
    }
    if (name.endsWith("_commande")) {
        return orderAction(name, args);
    }
    if (name.endsWith("_matiere")) {
        return materialAction(name, args);
    }
    return productionAction(name, args);
}

QString AtelierAssistant::clientAction(const QString &name, const QJsonObject &args)
{
    const bool adding = name == "ajouter_client";
    Client client;
    if (!adding) {
        Target target;
        const QString problem = find(text(args, "client"), clients(), QStringLiteral("Client"), target);
        if (!problem.isEmpty()) {
            return problem;
        }
        if (!Client::charger(target.id, client)) {
            return Client::derniereErreur();
        }
    }
    if (name == "supprimer_client") {
        int count = 0;
        for (const AtelierOrder &o : AtelierOrder::afficher()) {
            count += o.clientId() == client.getID();
        }
        m_card(QStringLiteral("<span style='color:#f0b9bb'>Supprimer définitivement</span> %1 ? Ses mesures, ses "
                              "<b>%2 commande(s)</b> et leurs tâches de production seront supprimées.")
                   .arg(bold(client.getNom()))
                   .arg(count),
            QStringLiteral("CLIENT SUPPRIMÉ"), [client](QString &message) {
                const bool ok = Client::supprimer(client.getID());
                message = ok ? QStringLiteral("Client %1 supprimé.").arg(client.getNom()) : Client::derniereErreur();
                return ok;
            });
        return QString();
    }
    QStringList changes;
    if (!text(args, "nom").isEmpty()) {
        client.setNom(text(args, "nom"));
        changes << QStringLiteral("nom : ") + bold(client.getNom());
    }
    if (!text(args, "mail").isEmpty()) {
        client.setMail(text(args, "mail"));
        changes << QStringLiteral("e-mail : ") + bold(client.getMail());
    }
    if (!text(args, "telephone").isEmpty()) {
        client.setTel(text(args, "telephone").remove(QRegularExpression(QStringLiteral("[\\s.-]"))));
        changes << QStringLiteral("téléphone : ") + bold(client.getTel());
    }
    QString problem;
    QDate birth;
    if (!readDate(args, "naissance", birth, problem)) {
        return problem;
    }
    if (birth.isValid()) {
        client.setNaissance(birth.toString(Qt::ISODate));
        changes << QStringLiteral("naissance : ") + bold(birth.toString("dd/MM/yyyy"));
    }
    if (!text(args, "categorie").isEmpty()) {
        const QString category = choose(text(args, "categorie"), {QStringLiteral("Standard"), QStringLiteral("VIP")});
        if (category.isEmpty()) {
            return QStringLiteral("Catégorie inconnue : Standard ou VIP.");
        }
        client.setCategorie(category);
        changes << QStringLiteral("catégorie : ") + bold(category);
    }
    if (changes.isEmpty()) {
        return QStringLiteral("Indiquez ce qu'il faut modifier pour %1.").arg(client.getNom());
    }
    if (!client.valider(problem)) {
        return problem;
    }
    m_card((adding ? QStringLiteral("Ajouter le client :<br>") : QStringLiteral("Modifier le client n°%1 :<br>").arg(client.getID()))
            + changes.join("<br>"),
        adding ? QStringLiteral("CLIENT AJOUTÉ") : QStringLiteral("CLIENT MODIFIÉ"), [client, adding](QString &message) {
            Client saved = client;
            const bool ok = adding ? saved.ajouter() : saved.modifier();
            message = !ok   ? Client::derniereErreur()
                : adding ? QStringLiteral("Client %1 ajouté.").arg(saved.getNom())
                         : QStringLiteral("Client %1 modifié.").arg(saved.getNom());
            return ok;
        });
    return QString();
}

QString AtelierAssistant::measureAction(const QJsonObject &args)
{
    Target target;
    const QString problem = find(text(args, "client"), clients(), QStringLiteral("Client"), target);
    if (!problem.isEmpty()) {
        return problem;
    }
    const QList<Client::Mesure> previous = Client::mesures(target.id);
    Client::Mesure m = previous.isEmpty() ? Client::Mesure() : previous.first();
    QStringList lines, missing;
    const auto read = [&](const char *key, const QString &label, double &value) {
        const bool given = args.contains(QLatin1String(key));
        if (given) {
            value = numeric(args, key);
        }
        if (value < 10 || value > 250) {
            missing << label;
        }
        lines << QStringLiteral("%1 : <b>%2 cm</b>%3").arg(label, amount(value), given ? QString() : QStringLiteral(" (inchangé)"));
    };
    read("poitrine", QStringLiteral("poitrine"), m.poitrine);
    read("taille", QStringLiteral("taille"), m.taille);
    read("hanches", QStringLiteral("hanches"), m.hanches);
    read("epaules", QStringLiteral("épaules"), m.epaules);
    read("manche", QStringLiteral("manche"), m.manche);
    read("hauteur", QStringLiteral("hauteur"), m.hauteur);
    if (!missing.isEmpty()) {
        return QStringLiteral("Mesures à préciser pour %1, entre 10 et 250 cm : %2.").arg(target.label, missing.join(", "));
    }
    m_card(QStringLiteral("Enregistrer les mesures de %1 :<br>").arg(bold(target.label)) + lines.join("<br>"),
        QStringLiteral("MESURES ENREGISTRÉES"), [target, m](QString &message) {
            const bool ok = Client::ajouterMesure(target.id, m);
            message = ok ? QStringLiteral("Mesures de %1 enregistrées.").arg(target.label) : Client::derniereErreur();
            return ok;
        });
    return QString();
}

QString AtelierAssistant::orderAction(const QString &name, const QJsonObject &args)
{
    const bool adding = name == "ajouter_commande";
    AtelierOrder order;
    Target target;
    QString problem;
    if (!adding) {
        problem = find(text(args, "commande"), orders(), QStringLiteral("Commande"), target);
        if (!problem.isEmpty()) {
            return problem;
        }
        for (const AtelierOrder &o : AtelierOrder::afficher()) {
            if (o.id() == target.id) {
                order = o;
            }
        }
    }
    if (name == "supprimer_commande") {
        m_card(QStringLiteral("<span style='color:#f0b9bb'>Supprimer définitivement</span> la commande %1 (%2) ? Ses tâches "
                              "de production seront supprimées.")
                   .arg(bold(target.reference), target.label.toHtmlEscaped()),
            QStringLiteral("COMMANDE SUPPRIMÉE"), [target](QString &message) {
                const bool ok = AtelierOrder::supprimer(target.id);
                message = ok ? QStringLiteral("Commande %1 supprimée.").arg(target.reference) : AtelierOrder::derniereErreur();
                return ok;
            });
        return QString();
    }
    QStringList changes;
    if (!text(args, "client").isEmpty()) {
        Target client;
        problem = find(text(args, "client"), clients(), QStringLiteral("Client"), client);
        if (!problem.isEmpty()) {
            return problem;
        }
        order.setClientId(client.id);
        changes << QStringLiteral("client : ") + bold(client.label);
    }
    if (!text(args, "modele").isEmpty()) {
        order.setModele(text(args, "modele").left(120));
        changes << QStringLiteral("modèle : ") + bold(order.modele());
    }
    if (args.contains("montant")) {
        order.setMontant(numeric(args, "montant"));
        changes << QStringLiteral("montant : <b>%1 DT</b>").arg(amount(order.montant()));
    }
    if (args.contains("acompte")) {
        order.setAcompte(numeric(args, "acompte"));
        changes << QStringLiteral("acompte : <b>%1 DT</b>").arg(amount(order.acompte()));
    }
    QDate delivery;
    if (!readDate(args, "livraison", delivery, problem)) {
        return problem;
    }
    if (!delivery.isValid() && adding) {
        delivery = AtelierOrder::dateLivraisonSuggeree(order.heuresEstimees());
    }
    if (delivery.isValid()) {
        order.setLivraison(delivery);
        changes << QStringLiteral("livraison : ") + bold(delivery.toString("dd/MM/yyyy"));
    }
    if (!text(args, "statut").isEmpty()) {
        const QString state = choose(text(args, "statut"), AtelierOrder::statuts());
        if (state.isEmpty()) {
            return QStringLiteral("Statut inconnu. Statuts possibles : %1.").arg(AtelierOrder::statuts().join(", "));
        }
        order.setStatut(state);
        changes << QStringLiteral("statut : ") + bold(state);
    }
    if (changes.isEmpty()) {
        return QStringLiteral("Indiquez ce qu'il faut modifier pour %1.").arg(target.reference);
    }
    if (order.clientId() == 0 || order.modele().isEmpty()) {
        return QStringLiteral("Indiquez le client et le modèle de la commande.");
    }
    if (order.montant() <= 0 || order.montant() > 9999999 || order.acompte() < 0 || order.acompte() > order.montant()) {
        return QStringLiteral("Le montant doit être positif et l'acompte compris entre 0 et le montant.");
    }
    if (order.livraison() < order.date()) {
        return QStringLiteral("La livraison doit être après la date de commande.");
    }
    m_card((adding ? QStringLiteral("Créer la commande :<br>")
                   : QStringLiteral("Modifier la commande %1 (%2) :<br>").arg(bold(target.reference), target.label.toHtmlEscaped()))
            + changes.join("<br>"),
        adding ? QStringLiteral("COMMANDE CRÉÉE") : QStringLiteral("COMMANDE MODIFIÉE"), [order, adding](QString &message) {
            AtelierOrder saved = order;
            const bool ok = adding ? saved.ajouter() : saved.modifier();
            const QString reference = QStringLiteral("CMD-%1").arg(saved.id(), 4, 10, QChar('0'));
            message = !ok   ? AtelierOrder::derniereErreur()
                : adding ? QStringLiteral("Commande %1 créée.").arg(reference)
                         : QStringLiteral("Commande %1 modifiée.").arg(reference);
            return ok;
        });
    return QString();
}

QString AtelierAssistant::materialAction(const QString &name, const QJsonObject &args)
{
    const bool adding = name == "ajouter_matiere";
    MaterialRepository stock;
    Material material;
    if (!adding) {
        Target target;
        const QString problem = find(text(args, "matiere"), materials(), QStringLiteral("Matière"), target);
        if (!problem.isEmpty()) {
            return problem;
        }
        material = stock.findMaterial(target.id);
    }
    if (name == "supprimer_matiere") {
        m_card(QStringLiteral("<span style='color:#f0b9bb'>Supprimer définitivement</span> la matière %1 (lot %2) ?")
                   .arg(bold(material.name()), material.lot().toHtmlEscaped()),
            QStringLiteral("MATIÈRE SUPPRIMÉE"), [material](QString &message) {
                MaterialRepository s;
                const bool ok = s.deleteMaterial(material.id());
                message = ok ? QStringLiteral("Matière %1 supprimée.").arg(material.name()) : s.error();
                return ok;
            });
        return QString();
    }
    QStringList changes;
    const auto word = [&](const char *key, const QString &label, void (Material::*set)(const QString &)) {
        const QString value = text(args, key);
        if (!value.isEmpty()) {
            (material.*set)(value);
            changes << label + " : " + bold(value);
        }
    };
    const auto number = [&](const char *key, const QString &label, void (Material::*set)(double)) {
        if (args.contains(QLatin1String(key))) {
            const double value = numeric(args, key);
            (material.*set)(value);
            changes << label + " : " + bold(amount(value));
        }
    };
    word("nom", QStringLiteral("nom"), &Material::setName);
    word("type", QStringLiteral("type"), &Material::setType);
    word("couleur", QStringLiteral("couleur"), &Material::setColor);
    number("quantite", QStringLiteral("stock"), &Material::setQuantity);
    number("seuil", QStringLiteral("seuil"), &Material::setMinimum);
    number("prix", QStringLiteral("prix en DT"), &Material::setPrice);
    word("fournisseur", QStringLiteral("fournisseur"), &Material::setSupplier);
    word("lot", QStringLiteral("lot"), &Material::setLot);
    if (adding) {
        const QString unit = choose(text(args, "unite"), {"m", "pièce", "bobine", "kg"});
        if (unit.isEmpty()) {
            return QStringLiteral("Unité inconnue : m, pièce, bobine ou kg.");
        }
        material.setUnit(unit);
        changes << QStringLiteral("unité : ") + bold(unit);
        for (int i = 1; material.lot().isEmpty() && i < 1000; ++i) {
            const QString lot = QStringLiteral("L-%1-%2").arg(QDate::currentDate().year()).arg(i, 3, 10, QChar('0'));
            if (stock.findLot(lot).id() <= 0) {
                material.setLot(lot);
                changes << QStringLiteral("lot : ") + bold(lot);
            }
        }
    }
    if (changes.isEmpty()) {
        return QStringLiteral("Indiquez ce qu'il faut modifier pour %1.").arg(material.name());
    }
    const QString problem = MaterialRepository::validate(material);
    if (!problem.isEmpty()) {
        return problem;
    }
    m_card((adding ? QStringLiteral("Ajouter la matière :<br>") : QStringLiteral("Modifier la matière n°%1 :<br>").arg(material.id()))
            + changes.join("<br>"),
        adding ? QStringLiteral("MATIÈRE AJOUTÉE") : QStringLiteral("MATIÈRE MODIFIÉE"), [material, adding](QString &message) {
            MaterialRepository s;
            Material saved = material;
            const bool ok = adding ? s.addMaterial(saved) : s.updateMaterial(saved);
            message = !ok   ? s.error()
                : adding ? QStringLiteral("Matière %1 ajoutée au stock.").arg(saved.name())
                         : QStringLiteral("Matière %1 modifiée.").arg(saved.name());
            return ok;
        });
    return QString();
}

QString AtelierAssistant::stockAction(const QJsonObject &args)
{
    Target target;
    const QString problem = find(text(args, "matiere"), materials(), QStringLiteral("Matière"), target);
    if (!problem.isEmpty()) {
        return problem;
    }
    MaterialRepository stock;
    const Material m = stock.findMaterial(target.id);
    const double quantity = std::abs(numeric(args, "quantite"));
    const QString way = text(args, "sens").toLower();
    const bool entry = way.startsWith('e');
    if (!entry && !way.startsWith('s')) {
        return QStringLiteral("Précisez s'il s'agit d'une entrée ou d'une sortie de stock.");
    }
    if (quantity <= 0) {
        return QStringLiteral("Indiquez une quantité positive.");
    }
    const double after = m.quantity() + (entry ? quantity : -quantity);
    if (after < 0) {
        return QStringLiteral("Stock insuffisant : il reste %1 %2 de %3.").arg(amount(m.quantity()), m.unit(), m.name());
    }
    m_card(QStringLiteral("%1 de <b>%2 %3</b> pour %4.<br><span style='color:#8f8c86'>Stock : %5 → %6 %3</span>")
               .arg(entry ? QStringLiteral("Entrée") : QStringLiteral("Sortie"), amount(quantity), m.unit(), bold(m.name()),
                   amount(m.quantity()), amount(after)),
        QStringLiteral("STOCK MIS À JOUR"), [m, quantity, entry](QString &message) {
            MaterialRepository s;
            if (!s.changeQuantity(m.id(), entry ? quantity : -quantity)) {
                message = s.error();
                return false;
            }
            message = QStringLiteral("Stock de %1 : %2 %3.").arg(m.name(), amount(s.findMaterial(m.id()).quantity()), m.unit());
            return true;
        });
    return QString();
}

QString AtelierAssistant::productionAction(const QString &name, const QJsonObject &args)
{
    const bool adding = name == "ajouter_production";
    TaskStore store;
    Task task;
    Target target;
    QString problem;
    if (adding) {
        task.order = 0;
        task.start = QDate::currentDate();
    } else {
        problem = find(text(args, "tache"), tasks(), QStringLiteral("Tâche de production"), target);
        if (!problem.isEmpty()) {
            return problem;
        }
        for (const Task &t : store.all()) {
            if (t.id == target.id) {
                task = t;
            }
        }
    }
    if (name == "supprimer_production") {
        m_card(QStringLiteral("<span style='color:#f0b9bb'>Supprimer définitivement</span> la tâche %1 (%2) ?")
                   .arg(bold(target.reference), target.label.toHtmlEscaped()),
            QStringLiteral("TÂCHE SUPPRIMÉE"), [target](QString &message) {
                TaskStore s;
                const bool ok = s.remove(target.id);
                message = ok ? QStringLiteral("Tâche %1 supprimée.").arg(target.reference) : s.error();
                return ok;
            });
        return QString();
    }
    QStringList changes;
    if (!text(args, "commande").isEmpty()) {
        Target order;
        problem = find(text(args, "commande"), orders(), QStringLiteral("Commande"), order);
        if (!problem.isEmpty()) {
            return problem;
        }
        task.order = order.id;
        changes << QStringLiteral("commande : ") + bold(order.reference) + " " + order.label.toHtmlEscaped();
    }
    if (!text(args, "etape").isEmpty()) {
        const QString step = choose(text(args, "etape"), TaskStore::steps());
        if (step.isEmpty()) {
            return QStringLiteral("Étape inconnue. Étapes possibles : %1.").arg(TaskStore::steps().join(", "));
        }
        task.step = step;
        changes << QStringLiteral("étape : ") + bold(step);
    }
    const QString who = text(args, "employe");
    if (who.compare(QStringLiteral("aucun"), Qt::CaseInsensitive) == 0) {
        task.employeeId = 0;
        changes << QStringLiteral("employé : <b>aucun</b>");
    } else if (!who.isEmpty()) {
        Target person;
        problem = find(who, employees(), QStringLiteral("Employé"), person);
        if (!problem.isEmpty()) {
            return problem;
        }
        for (const Person &p : store.people()) {
            if (p.id == person.id && !p.available) {
                return QStringLiteral("%1 n'est pas disponible.").arg(p.name);
            }
        }
        task.employeeId = person.id;
        changes << QStringLiteral("employé : ") + bold(person.label);
    }
    if (!readDate(args, "debut", task.start, problem) || !readDate(args, "fin", task.end, problem)) {
        return problem;
    }
    if (adding || !text(args, "debut").isEmpty()) {
        changes << QStringLiteral("début : ") + bold(task.start.toString("dd/MM/yyyy"));
    }
    if (!text(args, "fin").isEmpty()) {
        changes << QStringLiteral("fin prévue : ") + bold(task.end.toString("dd/MM/yyyy"));
    }
    if (!text(args, "priorite").isEmpty()) {
        const QString priority = choose(text(args, "priorite"), TaskStore::priorities());
        if (priority.isEmpty()) {
            return QStringLiteral("Priorité inconnue : Haute, Moyenne ou Basse.");
        }
        task.priority = priority;
        changes << QStringLiteral("priorité : ") + bold(priority);
    }
    if (args.contains("avancement")) {
        task.progress = int(numeric(args, "avancement"));
        changes << QStringLiteral("avancement : <b>%1 %</b>").arg(task.progress);
    }
    if (changes.isEmpty()) {
        return QStringLiteral("Indiquez ce qu'il faut modifier pour %1.").arg(target.reference);
    }
    if (task.order < 1 || task.step.isEmpty()) {
        return QStringLiteral("Indiquez la commande et l'étape de la tâche.");
    }
    if (!task.end.isValid() || task.end < task.start) {
        return QStringLiteral("La date de fin prévue doit être après la date de début.");
    }
    if (task.progress < 0 || task.progress > 100) {
        return QStringLiteral("L'avancement doit être compris entre 0 et 100 %.");
    }
    m_card((adding ? QStringLiteral("Créer la tâche de production :<br>")
                   : QStringLiteral("Modifier la tâche %1 (%2) :<br>").arg(bold(target.reference), target.label.toHtmlEscaped()))
            + changes.join("<br>"),
        adding ? QStringLiteral("TÂCHE CRÉÉE") : QStringLiteral("TÂCHE MODIFIÉE"), [task, adding](QString &message) {
            TaskStore s;
            Task saved = task;
            const bool ok = s.save(saved);
            message = !ok   ? s.error()
                : adding ? QStringLiteral("Tâche %1 créée.").arg(saved.ref())
                         : QStringLiteral("Tâche %1 modifiée.").arg(saved.ref());
            return ok;
        });
    return QString();
}
