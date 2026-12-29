#include "conversions.h"

namespace {
QString jour(const QDate &d)
{
    return d.isValid() ? d.toString(Qt::ISODate) : QString();
}
QDate jourDe(const QJsonValue &v)
{
    return QDate::fromString(v.toString(), Qt::ISODate);
}
}

QJsonObject versJson(const Employee &e)
{
    return {{"id", e.id()}, {"nom", e.name()}, {"email", e.email()}, {"poste", e.position()},
        {"specialite", e.specialty()}, {"embauche", jour(e.hired())}, {"disponible", e.available()},
        {"base", e.baseLoad()}, {"charge", e.load()}, {"version", e.version()}};
}

Employee employeDe(const QJsonObject &o)
{
    Employee e;
    e.setId(o.value("id").toInt());
    e.setName(o.value("nom").toString());
    e.setEmail(o.value("email").toString());
    e.setPosition(o.value("poste").toString());
    e.setSpecialty(o.value("specialite").toString());
    e.setHired(jourDe(o.value("embauche")));
    e.setAvailable(o.value("disponible").toBool(true));
    e.setBaseLoad(o.value("base").toInt());
    e.setLoad(o.value("charge").toInt());
    e.setVersion(o.value("version").toInt());
    return e;
}

QJsonObject versJson(const Client &c)
{
    return {{"id", c.getID()}, {"nom", c.getNom()}, {"mail", c.getMail()}, {"tel", c.getTel()},
        {"naissance", c.getNaissance()}, {"mensuration", c.getMensuration()}, {"categorie", c.getCategorie()},
        {"score", c.getScore()}, {"version", c.getVersion()}};
}

Client clientDe(const QJsonObject &o)
{
    Client c(o.value("id").toInt(), o.value("nom").toString(), o.value("mail").toString(), o.value("tel").toString(),
        o.value("naissance").toString(), o.value("mensuration").toString(), o.value("categorie").toString());
    c.setScore(o.value("score").toInt());
    c.setVersion(o.value("version").toInt());
    return c;
}

QJsonObject versJson(const Material &m)
{
    return {{"id", m.id()}, {"nom", m.name()}, {"type", m.type()}, {"couleur", m.color()}, {"quantite", m.quantity()},
        {"seuil", m.minimum()}, {"unite", m.unit()}, {"prix", m.price()}, {"fournisseur", m.supplier()},
        {"lot", m.lot()}, {"version", m.version()}};
}

Material matiereDe(const QJsonObject &o)
{
    Material m;
    m.setId(o.value("id").toInt());
    m.setName(o.value("nom").toString());
    m.setType(o.value("type").toString());
    m.setColor(o.value("couleur").toString());
    m.setQuantity(o.value("quantite").toDouble());
    m.setMinimum(o.value("seuil").toDouble());
    m.setUnit(o.value("unite").toString());
    m.setPrice(o.value("prix").toDouble());
    m.setSupplier(o.value("fournisseur").toString());
    m.setLot(o.value("lot").toString());
    m.setVersion(o.value("version").toInt());
    return m;
}

QJsonObject versJson(const Task &t)
{
    return {{"id", t.id}, {"commande", t.order}, {"etape", t.step}, {"employe", t.employeeId}, {"debut", jour(t.start)},
        {"fin", jour(t.end)}, {"priorite", t.priority}, {"avancement", t.progress}, {"version", t.version}};
}

Task tacheDe(const QJsonObject &o)
{
    Task t;
    t.id = o.value("id").toInt();
    t.order = o.value("commande").toInt();
    t.step = o.value("etape").toString().trimmed();
    t.employeeId = o.value("employe").toInt();
    t.start = jourDe(o.value("debut"));
    t.end = jourDe(o.value("fin"));
    t.priority = o.value("priorite").toString();
    t.progress = o.value("avancement").toInt();
    t.version = o.value("version").toInt();
    return t;
}
