#include "orderwindow.h"
#include "icons.h"
#include "pdfexport.h"
#include "fx.h"
#include <QApplication>
#include <QButtonGroup>
#include <QComboBox>
#include <QDateEdit>
#include <QDateTime>
#include <QDebug>
#include <QDesktopServices>
#include <QDialog>
#include <QDialogButtonBox>
#include <QDir>
#include <QDoubleSpinBox>
#include <QFile>
#include <QFileDialog>
#include <QFormLayout>
#include <QFrame>
#include <QGridLayout>
#include <QHBoxLayout>
#include <QHeaderView>
#include <QIcon>
#include <QInputDialog>
#include <QLabel>
#include <QLineEdit>
#include <QLinearGradient>
#include <QLocale>
#include <QMessageBox>
#include <QPainter>
#include <QPainterPath>
#include <QPixmap>
#include <QPushButton>
#include <QRegularExpression>
#include <QScrollArea>
#include <QShortcut>
#include <QShowEvent>
#include <QSqlError>
#include <QSqlQuery>
#include <QStackedWidget>
#include <QStyledItemDelegate>
#include <QTableWidget>
#include <QTimer>
#include <QUrl>
#include <QVBoxLayout>
#include <algorithm>
#include <cmath>
#include "stockmessage.h"

// ============================================================ Constantes (palette AUREA)
static const QStringList kStatuts = {QStringLiteral("En attente"), QStringLiteral("En cours"),
                                     QStringLiteral("Terminée"), QStringLiteral("Livrée")};
static const QColor kGold(0xe2, 0xcf, 0x9f);
static const QColor kVert(0x7f, 0xc0, 0x8a);
static const QColor kOrange(0xe0, 0xb0, 0x62);
static const QColor kRouge(0xd9, 0x8b, 0x8b);
static const QColor kBleu(0x86, 0xa9, 0xc7);
static const QColor kMuted(0x8f, 0x8c, 0x86);
static const QColor kCardBg(0x23, 0x23, 0x26);
static const double kRemiseVip = 10.0;
static const double kTauxHoraire = 35.0;
// Armoire connectée (DHT22 + photorésistance) : plages idéales pour la soie et la dentelle
static const double kHumMin = 45.0, kHumMax = 65.0;     // % d'humidité relative
static const double kTempMin = 15.0, kTempMax = 25.0;   // °C
static const double kLumMax = 60.0;                     // % de luminosité maximale
static const double kCapaciteJour = 24.0;        // heures/jour de l'atelier (ex. 3 couturières x 8 h)
static const double kSeuilVipMontant = 5000.0;   // DT cumulés pour devenir VIP (baisse-le pour la démo, ex. 15)
static const int    kSeuilVipNb = 5;             // ou nombre de commandes (ex. 3 pour la démo)

// ============================================================ AtelierOrder : CRUD
QString AtelierOrder::s_erreur;

QString AtelierOrder::derniereErreur() { return s_erreur; }

bool AtelierOrder::ajouter() const
{
    QSqlQuery q(QSqlDatabase::database(QStringLiteral("oracle"), false));
    q.prepare(QStringLiteral("INSERT INTO commandes_atelier (date_cmd, client_id, modele, montant, acompte, date_livraison, statut) "
                             "VALUES (TO_DATE(?, 'YYYY-MM-DD'), ?, ?, ?, ?, TO_DATE(?, 'YYYY-MM-DD'), ?)"));
    q.addBindValue(m_date.toString(Qt::ISODate));
    q.addBindValue(m_clientId);
    q.addBindValue(m_modele);
    q.addBindValue(m_montant);
    q.addBindValue(m_acompte);
    q.addBindValue(m_livraison.toString(Qt::ISODate));
    q.addBindValue(m_statut);
    if (!q.exec()) { s_erreur = q.lastError().text(); return false; }
    return true;
}

bool AtelierOrder::modifier() const
{
    QSqlQuery q(QSqlDatabase::database(QStringLiteral("oracle"), false));
    q.prepare(QStringLiteral("UPDATE commandes_atelier SET date_cmd=TO_DATE(?, 'YYYY-MM-DD'), client_id=?, modele=?, "
                             "montant=?, acompte=?, date_livraison=TO_DATE(?, 'YYYY-MM-DD'), statut=? WHERE id=?"));
    q.addBindValue(m_date.toString(Qt::ISODate));
    q.addBindValue(m_clientId);
    q.addBindValue(m_modele);
    q.addBindValue(m_montant);
    q.addBindValue(m_acompte);
    q.addBindValue(m_livraison.toString(Qt::ISODate));
    q.addBindValue(m_statut);
    q.addBindValue(m_id);
    if (!q.exec()) { s_erreur = q.lastError().text(); return false; }
    return true;
}

bool AtelierOrder::supprimer(int id)
{
    QSqlQuery q(QSqlDatabase::database(QStringLiteral("oracle"), false));
    q.prepare(QStringLiteral("DELETE FROM commandes_atelier WHERE id = ?"));
    q.addBindValue(id);
    if (!q.exec()) { s_erreur = q.lastError().text(); return false; }
    return true;
}

QVector<AtelierOrder> AtelierOrder::afficher()
{
    QVector<AtelierOrder> list;
    QSqlQuery q(QSqlDatabase::database(QStringLiteral("oracle"), false));
    if (!q.exec(QStringLiteral("SELECT id, TO_CHAR(date_cmd, 'YYYY-MM-DD'), client_id, modele, montant, acompte, "
                               "TO_CHAR(date_livraison, 'YYYY-MM-DD'), statut FROM commandes_atelier ORDER BY id"))) {
        s_erreur = q.lastError().text();
        qDebug() << "Erreur afficher :" << s_erreur;
        return list;
    }
    while (q.next())
        list << AtelierOrder(q.value(0).toInt(),
                             QDate::fromString(q.value(1).toString(), Qt::ISODate),
                             q.value(2).toInt(), q.value(3).toString(),
                             q.value(4).toDouble(), q.value(5).toDouble(),
                             QDate::fromString(q.value(6).toString(), Qt::ISODate),
                             q.value(7).toString());
    return list;
}

// ============================================================ Utilitaires
static QString fmtMoney(double v, int dec = 2)
{
    return QLocale(QLocale::French).toString(v, 'f', dec) + QStringLiteral(" DT");
}

static QString fmtMoneyAuto(double v)
{
    return fmtMoney(v, std::abs(v - std::round(v)) < 0.005 ? 0 : 2);
}

static QString cmdCode(int id)
{
    return QStringLiteral("CMD-%1").arg(id, 4, 10, QChar('0'));
}

static void setupTable(QTableWidget *t, const QStringList &headers)
{
    t->setColumnCount(headers.size());
    t->setHorizontalHeaderLabels(headers);
    t->verticalHeader()->setVisible(false);
    t->verticalHeader()->setDefaultSectionSize(42);
    t->setFrameShape(QFrame::NoFrame);
    t->setEditTriggers(QAbstractItemView::NoEditTriggers);
    t->setSelectionBehavior(QAbstractItemView::SelectRows);
    t->setSelectionMode(QAbstractItemView::SingleSelection);
    t->setShowGrid(false);
    t->setWordWrap(false);
    t->setFocusPolicy(Qt::NoFocus);
    t->horizontalHeader()->setSectionResizeMode(QHeaderView::Stretch);
    t->horizontalHeader()->setHighlightSections(false);
    t->horizontalHeader()->setDefaultAlignment(Qt::AlignLeft | Qt::AlignVCenter);
}

static QTableWidgetItem *setCell(QTableWidget *t, int row, int col, const QString &text, int id = -1)
{
    auto *it = new QTableWidgetItem(text);
    if (id >= 0) it->setData(Qt::UserRole, id);
    t->setItem(row, col, it);
    return it;
}

static QTableWidgetItem *setKeyCell(QTableWidget *t, int row, int col, const QString &text, double key, int id = -1)
{
    auto *it = new NumericItem(text);
    it->setData(Qt::UserRole + 1, key);
    if (id >= 0) it->setData(Qt::UserRole, id);
    t->setItem(row, col, it);
    return it;
}

static int selectedId(QTableWidget *t)
{
    const int r = t->currentRow();
    if (r < 0 || !t->item(r, 0)) return -1;
    return t->item(r, 0)->data(Qt::UserRole).toInt();
}

static bool askQuestion(QWidget *parent, const QString &title, const QString &text,
                        const QString &yes, const QString &no, bool danger = false)
{
    QMessageBox box(QMessageBox::Question, title, text, QMessageBox::NoButton, parent);
    QPushButton *accept = box.addButton(yes, QMessageBox::AcceptRole);
    box.addButton(no, QMessageBox::RejectRole);
    accept->setProperty(danger ? "danger" : "primary", true);
    box.exec();
    return box.clickedButton() == accept;
}

static QFrame *makeCard(const QString &title, QLayout **bodyOut, QWidget *rightWidget = nullptr)
{
    auto *f = new QFrame;
    f->setProperty("card", true);
    auto *v = new QVBoxLayout(f);
    v->setContentsMargins(18, 16, 18, 16);
    v->setSpacing(10);

    auto *head = new QHBoxLayout;
    auto *t = new QLabel(title);
    t->setProperty("section", true);
    head->addWidget(t);
    head->addStretch(1);
    if (rightWidget) head->addWidget(rightWidget);
    v->addLayout(head);

    auto *body = new QVBoxLayout;
    body->setSpacing(8);
    v->addLayout(body, 1);
    if (bodyOut) *bodyOut = body;
    return f;
}

static QLabel *makePill(const QString &text)
{
    auto *pill = new QLabel(text);
    pill->setProperty("pill", true);
    return pill;
}

static QFrame *makeStatCard(const QString &title, Icons::Kind icon, QLabel **value, QLabel **sub)
{
    auto *f = new QFrame;
    f->setProperty("card", true);
    auto *g = new QGridLayout(f);
    g->setContentsMargins(16, 14, 16, 14);
    g->setVerticalSpacing(4);

    auto *t = new QLabel(title);
    t->setProperty("muted", true);
    auto *ic = new QLabel;
    ic->setProperty("iconbox", true);
    ic->setFixedSize(30, 30);
    ic->setAlignment(Qt::AlignCenter);
    ic->setPixmap(Icons::pixmap(icon, kGold, 18));

    *value = new QLabel(QStringLiteral("0"));
    (*value)->setProperty("kpi", true);
    *sub = new QLabel;
    (*sub)->setProperty("muted", true);

    auto *row = new QHBoxLayout;
    row->setSpacing(8);
    row->addWidget(*value, 0, Qt::AlignBottom);
    row->addWidget(*sub, 0, Qt::AlignBottom);
    row->addStretch(1);

    g->addWidget(t, 0, 0);
    g->addWidget(ic, 0, 1, Qt::AlignRight);
    g->addLayout(row, 1, 0, 1, 2);
    return f;
}

static QLabel *fieldLabel(const QString &text)
{
    auto *l = new QLabel(text);
    l->setProperty("muted", true);
    return l;
}

// ------------------------------------------------ Classes utilitaires locales
class Suivi {
public:
    Suivi(const QString &texte, const QColor &couleur, int niveau)
        : m_texte(texte), m_couleur(couleur), m_niveau(niveau) {}
    QString texte() const { return m_texte; }
    QColor couleur() const { return m_couleur; }
    int niveau() const { return m_niveau; } // 0 = vert, 1 = orange, 2 = rouge
private:
    QString m_texte;
    QColor m_couleur;
    int m_niveau;
};

class SeedMaterial {
public:
    SeedMaterial(const char *nom, const char *type, const char *couleur, double qte,
                 double seuil, double prix, const char *four, const char *lot)
        : m_nom(nom), m_type(type), m_couleur(couleur), m_qte(qte),
        m_seuil(seuil), m_prix(prix), m_four(four), m_lot(lot) {}
    const char *nom() const { return m_nom; }
    const char *type() const { return m_type; }
    const char *couleur() const { return m_couleur; }
    double qte() const { return m_qte; }
    double seuil() const { return m_seuil; }
    double prix() const { return m_prix; }
    const char *four() const { return m_four; }
    const char *lot() const { return m_lot; }
private:
    const char *m_nom, *m_type, *m_couleur;
    double m_qte, m_seuil, m_prix;
    const char *m_four, *m_lot;
};

class SeedOrder {
public:
    SeedOrder(int off, int client, const char *modele, double montant,
              double acompte, int livr, const char *statut)
        : m_off(off), m_client(client), m_modele(modele), m_montant(montant),
        m_acompte(acompte), m_livr(livr), m_statut(statut) {}
    int off() const { return m_off; }
    int client() const { return m_client; }
    const char *modele() const { return m_modele; }
    double montant() const { return m_montant; }
    double acompte() const { return m_acompte; }
    int livr() const { return m_livr; }
    const char *statut() const { return m_statut; }
private:
    int m_off, m_client;
    const char *m_modele;
    double m_montant, m_acompte;
    int m_livr;
    const char *m_statut;
};

class NavDef {
public:
    NavDef(const QString &text, Icons::Kind icon) : m_text(text), m_icon(icon) {}
    QString text() const { return m_text; }
    Icons::Kind icon() const { return m_icon; }
private:
    QString m_text;
    Icons::Kind m_icon;
};

// Règle de base : date de livraison + statut
static Suivi suiviBase(const AtelierOrder &c)
{
    const int jours = QDate::currentDate().daysTo(c.livraison());

    if (c.statut() == QStringLiteral("Livrée")) return {QStringLiteral("Livrée"), kVert, 0};
    if (c.statut() == QStringLiteral("Terminée")) return {QStringLiteral("Prête à livrer"), kVert, 0};
    if (jours < 0) return {QStringLiteral("Retard de %1 j").arg(-jours), kRouge, 2};

    if (c.statut() == QLatin1String("En attente")) {
        if (jours <= 3) return {QStringLiteral("Critique · J-%1").arg(jours), kRouge, 2};
        if (jours <= 7) return {QStringLiteral("À risque · J-%1").arg(jours), kOrange, 1};
        return {QStringLiteral("À temps"), kVert, 0};
    }
    if (jours <= 2) return {QStringLiteral("À risque · J-%1").arg(jours), kOrange, 1};
    return {QStringLiteral("À temps"), kVert, 0};
}

// Métier 1 : ajoute la détection de surcharge de l'atelier (prédictif)
static Suivi suiviFor(const AtelierOrder &c, bool surcharge = false)
{
    Suivi s = suiviBase(c);
    if (s.niveau() == 0 && surcharge && c.statut() != QLatin1String("Livrée")
        && c.statut() != QLatin1String("Terminée"))
        return {QStringLiteral("Surcharge atelier"), kOrange, 1};
    return s;
}

// ------------------------------------------------ Métiers (AtelierOrder)
// Même règle que l'affichage : l'Arduino et l'écran comptent donc les mêmes retards
bool AtelierOrder::enRetard() const
{
    return suiviBase(*this).niveau() == 2;
}

int AtelierOrder::compterRetards()
{
    int n = 0;
    for (const AtelierOrder &c : afficher())
        if (c.enRetard()) ++n;
    return n;
}

int AtelierOrder::livrerPlusUrgente()
{
    AtelierOrder cible;
    bool trouve = false;
    for (const AtelierOrder &c : afficher()) {
        if (!c.enRetard()) continue;
        if (!trouve || c.livraison() < cible.livraison()) {
            cible = c;
            trouve = true;
        }
    }
    if (!trouve) return -1;
    cible.setStatut(QStringLiteral("Livrée"));
    return cible.modifier() ? cible.id() : -1;
}

int AtelierOrder::joursRestants() const
{
    return QDate::currentDate().daysTo(m_livraison);
}

// Estimation : la moitié du montant correspond à de la main-d'œuvre
double AtelierOrder::heuresEstimees() const
{
    return (m_montant * 0.5) / kTauxHoraire;
}

// Commandes que l'atelier ne pourra pas finir à temps vu la charge cumulée
QSet<int> AtelierOrder::surcharges(const QVector<AtelierOrder> &cmds)
{
    QVector<AtelierOrder> ouvertes;
    for (const AtelierOrder &c : cmds)
        if (c.statut() != QLatin1String("Livrée") && c.statut() != QLatin1String("Terminée"))
            ouvertes << c;
    std::sort(ouvertes.begin(), ouvertes.end(),
              [](const AtelierOrder &a, const AtelierOrder &b) { return a.livraison() < b.livraison(); });

    QSet<int> risque;
    double charge = 0;
    for (const AtelierOrder &c : ouvertes) {
        charge += c.heuresEstimees() * (c.statut() == QLatin1String("En cours") ? 0.5 : 1.0);
        const int jours = std::max(0, c.joursRestants());
        if (charge > jours * kCapaciteJour) risque.insert(c.id());
    }
    return risque;
}

// Métier 2 : date de livraison proposée selon la charge de l'atelier
QDate AtelierOrder::dateLivraisonSuggeree(double heuresDevis)
{
    double charge = 0;
    for (const AtelierOrder &c : afficher())
        if (c.statut() != QLatin1String("Livrée") && c.statut() != QLatin1String("Terminée"))
            charge += c.heuresEstimees() * (c.statut() == QLatin1String("En cours") ? 0.5 : 1.0);

    // le plus long des deux : travail propre à la commande (6 h/jour) ou file d'attente de l'atelier
    int ouvres = std::max(int(std::ceil(heuresDevis / 6.0)),
                          int(std::ceil((charge + heuresDevis) / kCapaciteJour)));
    ouvres = std::max(ouvres, 3);

    QDate d = QDate::currentDate();
    while (ouvres > 0) {
        d = d.addDays(1);
        if (d.dayOfWeek() <= 5) --ouvres;   // on saute samedi et dimanche
    }
    return d;
}

// ------------------------------------------------ Métiers (AtelierClient) : VIP automatique
QSet<int> AtelierClient::clientsVipAuto()
{
    QSet<int> vip;
    QSqlQuery q(QSqlDatabase::database(QStringLiteral("oracle"), false));
    if (!q.exec(QStringLiteral("SELECT client_id, COALESCE(SUM(montant),0), COUNT(*) "
                               "FROM commandes_atelier GROUP BY client_id")))
        return vip;
    while (q.next())
        if (q.value(1).toDouble() >= kSeuilVipMontant || q.value(2).toInt() >= kSeuilVipNb)
            vip.insert(q.value(0).toInt());
    return vip;
}

double AtelierClient::cumul(int clientId)
{
    QSqlQuery q(QSqlDatabase::database(QStringLiteral("oracle"), false));
    q.prepare(QStringLiteral("SELECT COALESCE(SUM(montant),0) FROM commandes_atelier WHERE client_id = ?"));
    q.addBindValue(clientId);
    return (q.exec() && q.next()) ? q.value(0).toDouble() : 0.0;
}

// ------------------------------------------------ Nouveau client
QString AtelierClient::s_erreur;

int AtelierClient::creer(const QString &nom, const QString &mail)
{
    QSqlDatabase db = QSqlDatabase::database(QSqlDatabase::defaultConnection, false);

    // Colonnes de base + toute colonne obligatoire (NOT NULL sans valeur par défaut) de la table clients
    QStringList cols = {QStringLiteral("nom"), QStringLiteral("categorie")};
    QVariantList vals = {nom, QStringLiteral("Standard")};
    QSqlQuery info(db);
    if (info.exec(QStringLiteral("PRAGMA table_info(clients)"))) {
        while (info.next()) {
            const QString col = info.value(1).toString();
            const QString type = info.value(2).toString().toUpper();
            const bool notNull = info.value(3).toInt() == 1;
            const bool hasDefault = !info.value(4).isNull();
            const bool pk = info.value(5).toInt() > 0;
            if (col.compare(QLatin1String("nom"), Qt::CaseInsensitive) == 0
                || col.compare(QLatin1String("categorie"), Qt::CaseInsensitive) == 0)
                continue;
            if (col.compare(QLatin1String("mail"), Qt::CaseInsensitive) == 0) {
                cols << col;
                vals << (mail.isEmpty() ? QStringLiteral("") : mail);
            } else if (notNull && !hasDefault && !pk) {
                cols << col;
                if (type.contains(QLatin1String("INT")) || type.contains(QLatin1String("REAL"))
                    || type.contains(QLatin1String("NUM")) || type.contains(QLatin1String("DOUBLE")))
                    vals << 0;
                else
                    vals << QStringLiteral("");
            }
        }
    }

    QSqlQuery q(db);
    q.prepare(QStringLiteral("INSERT INTO clients (%1) VALUES (%2)")
                  .arg(cols.join(QStringLiteral(", ")),
                       QStringList(cols.size(), QStringLiteral("?")).join(QStringLiteral(", "))));
    for (const QVariant &v : vals) q.addBindValue(v);
    if (!q.exec()) {
        s_erreur = q.lastError().text();
        return -1;
    }
    int id = q.lastInsertId().toInt();
    if (id <= 0) {   // certains pilotes ne renvoient pas l'id : on le relit
        QSqlQuery m(db);
        m.prepare(QStringLiteral("SELECT MAX(id) FROM clients WHERE nom = ?"));
        m.addBindValue(nom);
        if (m.exec() && m.next()) id = m.value(0).toInt();
    }
    if (id <= 0) {
        s_erreur = QStringLiteral("Client créé, mais identifiant introuvable.");
        return -1;
    }
    return id;
}

// ------------------------------------------------ Armoire connectée (ReleveEnv)
int ReleveEnv::niveau() const
{
    if (m_humidite < kHumMin - 10 || m_humidite > kHumMax + 10
        || m_temperature < kTempMin - 5 || m_temperature > kTempMax + 5)
        return 2;
    if (m_humidite < kHumMin || m_humidite > kHumMax
        || m_temperature < kTempMin || m_temperature > kTempMax
        || lumierePct() > kLumMax)
        return 1;
    return 0;
}

QString ReleveEnv::diagnostic() const
{
    QStringList p;
    if (m_humidite > kHumMax) p << QStringLiteral("humidité trop élevée (risque de moisissure)");
    if (m_humidite < kHumMin) p << QStringLiteral("air trop sec (fibres fragilisées)");
    if (m_temperature > kTempMax) p << QStringLiteral("température trop élevée");
    if (m_temperature < kTempMin) p << QStringLiteral("température trop basse");
    if (lumierePct() > kLumMax) p << QStringLiteral("lumière trop forte (les couleurs passent)");
    if (p.isEmpty()) return QStringLiteral("Conditions idéales pour la soie et la dentelle");
    QString s = p.join(QStringLiteral(" · "));
    s[0] = s[0].toUpper();
    return s;
}

bool ReleveEnv::ajouter() const
{
    QSqlQuery q(QSqlDatabase::database(QStringLiteral("oracle"), false));
    q.prepare(QStringLiteral("INSERT INTO releves_env (temperature, humidite, lumiere) VALUES (?, ?, ?)"));
    q.addBindValue(m_temperature);
    q.addBindValue(m_humidite);
    q.addBindValue(m_lumiere);
    if (!q.exec()) {
        qDebug() << "Erreur insertion relevé :" << q.lastError().text();
        return false;
    }
    return true;
}

QVector<ReleveEnv> ReleveEnv::afficher(int n, QStringList *heures)
{
    QVector<ReleveEnv> list;
    if (heures) heures->clear();
    QSqlQuery q(QSqlDatabase::database(QStringLiteral("oracle"), false));
    q.prepare(QStringLiteral("SELECT temperature, humidite, lumiere, TO_CHAR(date_releve, 'HH24:MI') FROM "
                             "(SELECT * FROM releves_env ORDER BY id DESC) WHERE ROWNUM <= ?"));
    q.addBindValue(n);
    if (!q.exec()) {
        qDebug() << "Erreur lecture relevés :" << q.lastError().text();
        return list;
    }
    while (q.next()) {   // du plus récent au plus ancien -> on insère en tête
        list.prepend(ReleveEnv(q.value(0).toDouble(), q.value(1).toDouble(), q.value(2).toInt()));
        if (heures) heures->prepend(q.value(3).toString());
    }
    return list;
}

bool ReleveEnv::depuisLigne(const QString &payload, ReleveEnv &out)
{
    const QStringList p = payload.split(',');
    if (p.size() != 3) return false;
    bool ok1 = false, ok2 = false, ok3 = false;
    const double t = p[0].toDouble(&ok1);
    const double h = p[1].toDouble(&ok2);
    const int l = p[2].toInt(&ok3);
    if (!ok1 || !ok2 || !ok3 || h < 0 || h > 100 || t < -40 || t > 80) return false;
    out = ReleveEnv(t, h, l);
    return true;
}

static QColor tint(const QColor &c)
{
    const double a = 0.14;
    return QColor(int(kCardBg.red() * (1 - a) + c.red() * a),
                  int(kCardBg.green() * (1 - a) + c.green() * a),
                  int(kCardBg.blue() * (1 - a) + c.blue() * a));
}

static void tintRow(QTableWidget *t, int row, const QColor &c)
{
    for (int col = 0; col < t->columnCount(); ++col)
        if (t->item(row, col)) t->item(row, col)->setBackground(QBrush(tint(c)));
}

class TintDelegate : public QStyledItemDelegate {
public:
    using QStyledItemDelegate::QStyledItemDelegate;
    void paint(QPainter *p, const QStyleOptionViewItem &opt, const QModelIndex &idx) const override
    {
        const QVariant bg = idx.data(Qt::BackgroundRole);
        if (bg.isValid() && !(opt.state & QStyle::State_Selected))
            p->fillRect(opt.rect, qvariant_cast<QBrush>(bg));
        QStyledItemDelegate::paint(p, opt, idx);
    }
};

// ------------------------------------------------ Export PDF
static void exportHtmlToPdf(QWidget *parent, const QString &html, const QString &defaultName, bool landscape)
{
    QString path = QFileDialog::getSaveFileName(parent, QStringLiteral("Enregistrer le PDF"),
                                                QDir::homePath() + "/" + defaultName,
                                                QStringLiteral("Documents PDF (*.pdf)"));
    if (path.isEmpty()) return;
    if (!path.endsWith(QLatin1String(".pdf"), Qt::CaseInsensitive)) path += QLatin1String(".pdf");

    QString error;
    if (!Reports::writePdf(path, html, &error, landscape)) {
        QMessageBox::warning(parent, QStringLiteral("AUREA"), error);
        return;
    }
    if (askQuestion(parent, QStringLiteral("Export PDF"),
                    QStringLiteral("PDF enregistré :\n%1\n\nL'ouvrir maintenant ?").arg(path),
                    QStringLiteral("Ouvrir"), QStringLiteral("Plus tard")))
        QDesktopServices::openUrl(QUrl::fromLocalFile(path));
}

static const char *kPdfHead =
    "<html><body style=\"font-family:Inter,'Segoe UI',Arial,sans-serif; color:#222; font-size:9pt;\">"
    "<table width=\"100%\"><tr>"
    "<td><img src=\":/assets/logo_aurea.png\" width=\"90\"></td>"
    "<td align=\"right\"><span style=\"font-size:9pt; color:#777;\">AUREA — Atelier haute couture</span></td>"
    "</tr></table>";

static const char *kPdfHeaderRow = "<tr bgcolor=\"#e5d5a1\">";

// Demande le nom d'un nouveau client, le crée dans la base et renvoie son id (-1 si annulé ou erreur)
static int nouveauClient(QWidget *parent, const QVector<AtelierClient> &existants, QString *nomOut)
{
    bool ok = false;
    const QString nom = QInputDialog::getText(parent, QStringLiteral("Nouveau client"),
                                              QStringLiteral("Nom complet du client :"),
                                              QLineEdit::Normal, QString(), &ok).trimmed();
    if (!ok) return -1;
    if (nom.length() < 2 || !nom.contains(QRegularExpression(QStringLiteral("\\p{L}")))) {
        QMessageBox::warning(parent, QStringLiteral("AUREA"),
                             QStringLiteral("Le nom doit contenir au moins 2 caractères, dont des lettres."));
        return -1;
    }
    for (const AtelierClient &cl : existants)     // déjà présent : on le réutilise
        if (cl.nom().compare(nom, Qt::CaseInsensitive) == 0) {
            if (nomOut) *nomOut = cl.nom();
            return cl.id();
        }
    bool okMail = false;
    const QString mail = QInputDialog::getText(parent, QStringLiteral("Nouveau client"),
                                               QStringLiteral("Adresse e-mail (facultatif) :"),
                                               QLineEdit::Normal, QString(), &okMail).trimmed();
    if (!okMail) return -1;
    if (!mail.isEmpty() && (!mail.contains('@') || !mail.contains('.'))) {
        QMessageBox::warning(parent, QStringLiteral("AUREA"), QStringLiteral("Adresse e-mail invalide."));
        return -1;
    }
    const int id = AtelierClient::creer(nom, mail);
    if (id < 0) {
        QMessageBox::warning(parent, QStringLiteral("AUREA"),
                             QStringLiteral("Impossible d'ajouter le client :\n") + AtelierClient::derniereErreur());
        return -1;
    }
    if (nomOut) *nomOut = nom;
    return id;
}

// ============================================================ Dialogue commande
static bool commandeDialog(QWidget *parent, const QString &title, AtelierOrder &c, const QVector<AtelierClient> &clients)
{
    if (!c.date().isValid()) c.setDate(QDate::currentDate());
    if (!c.livraison().isValid()) c.setLivraison(c.date().addDays(21));

    QDialog dlg(parent);
    dlg.setWindowTitle(title);
    dlg.setMinimumWidth(480);

    auto *client = new QComboBox;
    for (const AtelierClient &cl : clients)
        client->addItem(QStringLiteral("C%1 · %2%3").arg(cl.id(), 3, 10, QChar('0')).arg(cl.nom(), cl.vip() ? QStringLiteral("  ★ VIP") : QString()),
                        cl.id());
    const int ci = client->findData(c.clientId());
    if (ci >= 0) client->setCurrentIndex(ci);

    auto *modele = new QLineEdit(c.modele());
    modele->setPlaceholderText(QStringLiteral("Ex. Robe de soirée drapée"));
    modele->setMaxLength(60);

    auto *montant = new QDoubleSpinBox;
    montant->setRange(0, 1000000);
    montant->setDecimals(2);
    montant->setSuffix(QStringLiteral(" DT"));
    montant->setValue(c.montant());

    auto *acompte = new QDoubleSpinBox;
    acompte->setRange(0, 1000000);
    acompte->setDecimals(2);
    acompte->setSuffix(QStringLiteral(" DT"));
    acompte->setValue(c.acompte());

    auto *date = new QDateEdit(c.date());
    date->setCalendarPopup(true);
    date->setDisplayFormat(QStringLiteral("dd/MM/yyyy"));
    auto *livraison = new QDateEdit(c.livraison());
    livraison->setCalendarPopup(true);
    livraison->setDisplayFormat(QStringLiteral("dd/MM/yyyy"));

    auto *statut = new QComboBox;
    statut->addItems(kStatuts);
    statut->setCurrentText(c.statut());

    auto *error = new QLabel;
    error->setStyleSheet(QStringLiteral("color:#d98b8b;"));
    error->setWordWrap(true);

    auto *form = new QFormLayout;
    form->setVerticalSpacing(12);
    form->setHorizontalSpacing(16);
    auto *newClient = new QPushButton(QStringLiteral("+ Nouveau client"));
    newClient->setCursor(Qt::PointingHandCursor);
    auto *clientRow = new QHBoxLayout;
    clientRow->addWidget(client, 1);
    clientRow->addWidget(newClient);
    form->addRow(QStringLiteral("Client"), clientRow);
    form->addRow(QStringLiteral("Modèle"), modele);
    form->addRow(QStringLiteral("Montant"), montant);
    form->addRow(QStringLiteral("Acompte"), acompte);
    form->addRow(QStringLiteral("Date de commande"), date);
    form->addRow(QStringLiteral("Date de livraison"), livraison);
    form->addRow(QStringLiteral("Statut"), statut);

    auto *box = new QDialogButtonBox(QDialogButtonBox::Ok | QDialogButtonBox::Cancel);
    box->button(QDialogButtonBox::Ok)->setProperty("primary", true);
    box->button(QDialogButtonBox::Ok)->setText(QStringLiteral("Enregistrer"));
    box->button(QDialogButtonBox::Cancel)->setText(QStringLiteral("Annuler"));

    auto *lay = new QVBoxLayout(&dlg);
    lay->setContentsMargins(22, 22, 22, 18);
    lay->setSpacing(14);
    lay->addLayout(form);
    lay->addWidget(error);
    lay->addWidget(box);

    QObject::connect(newClient, &QPushButton::clicked, &dlg, [&]() {
        QString nom;
        const int id = nouveauClient(&dlg, clients, &nom);
        if (id < 0) return;
        int i = client->findData(id);
        if (i < 0) {
            client->addItem(QStringLiteral("C%1 · %2").arg(id, 3, 10, QChar('0')).arg(nom), id);
            i = client->count() - 1;
        }
        client->setCurrentIndex(i);
        error->clear();
    });
    QObject::connect(box, &QDialogButtonBox::rejected, &dlg, &QDialog::reject);
    QObject::connect(box, &QDialogButtonBox::accepted, &dlg, [&]() {
        const QString m = modele->text().trimmed();

        if (client->currentIndex() < 0) {
            error->setText(QStringLiteral("Choisissez un client."));
            client->setFocus();
            return;
        }
        if (m.isEmpty()) {
            error->setText(QStringLiteral("Le modèle est obligatoire."));
            modele->setFocus();
            return;
        }
        if (m.length() < 3) {
            error->setText(QStringLiteral("Le modèle doit contenir au moins 3 caractères."));
            modele->setFocus();
            return;
        }
        if (!m.contains(QRegularExpression(QStringLiteral("\\p{L}")))) {
            error->setText(QStringLiteral("Le modèle doit contenir des lettres."));
            modele->setFocus();
            return;
        }
        if (montant->value() <= 0) {
            error->setText(QStringLiteral("Le montant doit être supérieur à 0."));
            montant->setFocus();
            return;
        }
        if (acompte->value() < 0 || acompte->value() > montant->value()) {
            error->setText(QStringLiteral("L'acompte doit être compris entre 0 et le montant."));
            acompte->setFocus();
            return;
        }
        if (livraison->date() < date->date()) {
            error->setText(QStringLiteral("La date de livraison doit être après la date de commande."));
            livraison->setFocus();
            return;
        }
        if (statut->currentIndex() < 0) {
            error->setText(QStringLiteral("Choisissez un statut."));
            statut->setFocus();
            return;
        }
        error->clear();
        dlg.accept();
    });

    if (dlg.exec() != QDialog::Accepted) return false;
    c.setClientId(client->currentData().toInt());
    c.setModele(modele->text().trimmed());
    c.setMontant(montant->value());
    c.setAcompte(acompte->value());
    c.setDate(date->date());
    c.setLivraison(livraison->date());
    c.setStatut(statut->currentText());
    return true;
}

// ============================================================ RevenueChart
RevenueChart::RevenueChart(QWidget *parent) : QWidget(parent)
{
    setMinimumHeight(220);
}

void RevenueChart::setData(const QStringList &labels, const QVector<double> &values, const QString &unit)
{
    m_labels = labels;
    m_values = values;
    m_unit = unit;
    update();
}

void RevenueChart::paintEvent(QPaintEvent *)
{
    QPainter p(this);
    p.setRenderHint(QPainter::Antialiasing);

    QFont f = font();
    f.setPointSize(8);
    p.setFont(f);

    double maxV = 0;
    for (double v : m_values) maxV = std::max(maxV, v);

    double step = 1;
    if (maxV > 0) {
        const double raw = maxV / 4.0;
        const double mag = std::pow(10.0, std::floor(std::log10(raw)));
        const double norm = raw / mag;
        step = (norm <= 1 ? 1 : norm <= 2 ? 2 : norm <= 5 ? 5 : 10) * mag;
    }
    const double axisMax = step * 4;

    auto yLabel = [&](int i) { return QLocale(QLocale::French).toString(qRound(step * i)) + m_unit; };
    int left = 40;
    for (int i = 0; i <= 4; ++i)
        left = std::max(left, p.fontMetrics().horizontalAdvance(yLabel(i)) + 16);

    const int right = 28, top = 12, bottom = 30;
    const QRectF plot(left, top, width() - left - right, height() - top - bottom);
    const int n = m_values.size();

    for (int i = 0; i <= 4; ++i) {
        const double y = plot.bottom() - plot.height() * i / 4.0;
        p.setPen(QPen(QColor(255, 255, 255, 14), 1));
        p.drawLine(QPointF(plot.left(), y), QPointF(plot.right(), y));
        p.setPen(kMuted);
        p.drawText(QRectF(0, y - 9, left - 8, 18), Qt::AlignRight | Qt::AlignVCenter, yLabel(i));
    }
    if (n < 2) return;

    QVector<QPointF> pts;
    for (int i = 0; i < n; ++i) {
        const double x = plot.left() + plot.width() * i / (n - 1);
        const double y = plot.bottom() - m_values[i] / axisMax * plot.height();
        pts << QPointF(x, y);
    }

    QPainterPath line;
    line.moveTo(pts[0]);
    for (int i = 0; i < n - 1; ++i) {
        const QPointF p0 = pts[std::max(i - 1, 0)];
        const QPointF p1 = pts[i];
        const QPointF p2 = pts[i + 1];
        const QPointF p3 = pts[std::min(i + 2, n - 1)];
        line.cubicTo(p1 + (p2 - p0) / 6.0, p2 - (p3 - p1) / 6.0, p2);
    }

    QPainterPath area = line;
    area.lineTo(pts.last().x(), plot.bottom());
    area.lineTo(pts.first().x(), plot.bottom());
    area.closeSubpath();

    QLinearGradient g(0, plot.top(), 0, plot.bottom());
    g.setColorAt(0.0, QColor(kGold.red(), kGold.green(), kGold.blue(), 95));
    g.setColorAt(1.0, QColor(kGold.red(), kGold.green(), kGold.blue(), 0));
    p.setPen(Qt::NoPen);
    p.setBrush(g);
    p.drawPath(area);

    p.setBrush(Qt::NoBrush);
    p.setPen(QPen(kGold, 2.2, Qt::SolidLine, Qt::RoundCap, Qt::RoundJoin));
    p.drawPath(line);

    p.setBrush(kGold);
    p.setPen(Qt::NoPen);
    p.drawEllipse(pts.last(), 4.5, 4.5);

    p.setPen(kMuted);
    for (int i = 0; i < n && i < m_labels.size(); ++i)
        p.drawText(QRectF(pts[i].x() - 25, plot.bottom() + 6, 50, 18), Qt::AlignCenter, m_labels[i]);
}

// ============================================================ StatusChart
StatusChart::StatusChart(QWidget *parent) : QWidget(parent)
{
    setMinimumHeight(190);
}

void StatusChart::setData(const QStringList &labels, const QVector<double> &values, const QVector<QColor> &colors)
{
    m_labels = labels;
    m_values = values;
    m_colors = colors;
    update();
}

void StatusChart::paintEvent(QPaintEvent *)
{
    QPainter p(this);
    p.setRenderHint(QPainter::Antialiasing);
    QFont f = font();
    f.setPointSize(9);
    p.setFont(f);

    const int n = m_values.size();
    if (n == 0) return;
    double maxV = 1;
    for (double v : m_values) maxV = std::max(maxV, v);

    const QRectF plot(16, 22, width() - 32, height() - 22 - 28);
    const double slot = plot.width() / n;
    const double bw = std::min(64.0, slot * 0.5);

    p.setPen(QPen(QColor(255, 255, 255, 20), 1));
    p.drawLine(QPointF(plot.left(), plot.bottom()), QPointF(plot.right(), plot.bottom()));

    for (int i = 0; i < n; ++i) {
        const double cx = plot.left() + slot * (i + 0.5);
        const double h = m_values[i] / maxV * plot.height();
        const QRectF bar(cx - bw / 2, plot.bottom() - h, bw, h);
        const QColor c = i < m_colors.size() ? m_colors[i] : kGold;

        QLinearGradient g(0, bar.top(), 0, bar.bottom());
        g.setColorAt(0, c);
        g.setColorAt(1, QColor(c.red(), c.green(), c.blue(), 90));
        p.setPen(Qt::NoPen);
        p.setBrush(g);
        if (h > 0) p.drawRoundedRect(bar, 5, 5);

        p.setPen(QColor(0xf3, 0xf0, 0xea));
        p.drawText(QRectF(cx - slot / 2, bar.top() - 20, slot, 18), Qt::AlignCenter, QString::number(qRound(m_values[i])));
        p.setPen(kMuted);
        p.drawText(QRectF(cx - slot / 2, plot.bottom() + 6, slot, 18), Qt::AlignCenter,
                   i < m_labels.size() ? m_labels[i] : QString());
    }
}

// ============================================================ OrderWindow
OrderWindow::OrderWindow(QWidget *parent) : QMainWindow(parent)
{
    setWindowTitle(QStringLiteral("AUREA — Gestion des commandes"));
    resize(1260, 800);

    QFile theme(QStringLiteral(":/orders/theme.qss"));
    if (theme.open(QIODevice::ReadOnly)) setStyleSheet(QString::fromUtf8(theme.readAll()));

    m_ready = openDatabase();
    buildUi();

    connect(m_globalSearch, &QLineEdit::textChanged, this, [this](const QString &text) {
        m_cmdFilter->setText(text);
        if (!text.trimmed().isEmpty()) setPage(1);
    });

    refreshAll();

    // Arduino : connexion, réception du bouton « LIVRE », envoi du nombre de retards
    connect(m_arduino.getserial(), &QSerialPort::errorOccurred, this, [this](QSerialPort::SerialPortError e) {
        if (e == QSerialPort::ResourceError) {   // carte débranchée
            m_arduino.close_arduino();
            updateFooter();
        }
    });
    connectArduino();
    m_arduinoTimer = new QTimer(this);
    connect(m_arduinoTimer, &QTimer::timeout, this, &OrderWindow::arduinoTick);
    m_arduinoTimer->start(200);

    m_clock = new QTimer(this);
    connect(m_clock, &QTimer::timeout, this, &OrderWindow::updateClock);
    m_clock->start(20 * 1000);

    // Alertes J-3 (notification Windows)
    m_tray = new QSystemTrayIcon(QIcon(QStringLiteral(":/assets/logo_aurea.png")), this);
    m_tray->show();
    m_alertTimer = new QTimer(this);
    connect(m_alertTimer, &QTimer::timeout, this, &OrderWindow::verifierAlertes);
    m_alertTimer->start(60 * 60 * 1000);                             // toutes les heures
    QTimer::singleShot(1500, this, &OrderWindow::verifierAlertes);   // et au lancement

    updateClock();
    setPage(0);
}

void OrderWindow::setSidebarVisible(bool visible)
{
    m_sidebar->setVisible(visible);
}

void OrderWindow::showEvent(QShowEvent *event)
{
    QMainWindow::showEvent(event);
    if (m_cmdTable) refreshAll();
}

// ------------------------------------------------------------ Base de données
bool OrderWindow::openDatabase()
{
    m_db = QSqlDatabase::database(QSqlDatabase::defaultConnection, false);
    if (!m_db.isValid() || !m_db.isOpen()) return false;
    m_dbPath = m_db.databaseName();
    createTables();
    seedIfEmpty();
    return true;
}

void OrderWindow::createTables()
{
    QSqlQuery q(m_db);
    q.exec(QStringLiteral("CREATE TABLE IF NOT EXISTS matieres ("
                          "id INTEGER PRIMARY KEY AUTOINCREMENT, nom TEXT NOT NULL, type TEXT, couleur TEXT,"
                          "quantite REAL DEFAULT 0, seuil_min REAL DEFAULT 0, prix REAL DEFAULT 0,"
                          "fournisseur TEXT, id_lot TEXT)"));
    q.exec(QStringLiteral("CREATE TABLE IF NOT EXISTS commandes_atelier ("
                          "id INTEGER PRIMARY KEY AUTOINCREMENT,"
                          "date_commande TEXT NOT NULL, client_id INTEGER NOT NULL, modele TEXT NOT NULL,"
                          "montant REAL DEFAULT 0, acompte REAL DEFAULT 0,"
                          "date_livraison TEXT NOT NULL, statut TEXT NOT NULL DEFAULT 'En attente')"));
    q.exec(QStringLiteral("CREATE TABLE IF NOT EXISTS atelier_meta (cle TEXT PRIMARY KEY, valeur TEXT)"));
}

void OrderWindow::seedIfEmpty()
{
    QSqlQuery flag(m_db);
    flag.exec(QStringLiteral("SELECT valeur FROM atelier_meta WHERE cle='commandes_exemples'"));
    if (flag.next()) return;

    QVector<int> clientIds;
    QSqlQuery cq(m_db);
    cq.exec(QStringLiteral("SELECT id FROM clients ORDER BY id"));
    while (cq.next()) clientIds << cq.value(0).toInt();
    if (clientIds.isEmpty()) return;

    m_db.transaction();

    QSqlQuery mcnt(m_db);
    mcnt.exec(QStringLiteral("SELECT COUNT(*) FROM matieres"));
    if (mcnt.next() && mcnt.value(0).toInt() == 0) {
        const SeedMaterial ms[] = {
                                    {"Soie duchesse", "Tissu", "Ivoire", 42, 15, 68, "Soieries de Lyon", "L-2026-014"},
                                    {"Satin de soie", "Tissu", "Noir", 8, 12, 52, "Soieries de Lyon", "L-2026-016"},
                                    {"Dentelle de Calais", "Dentelle", "Blanc cassé", 25, 10, 120, "Maison Solstiss", "L-2026-021"},
                                    {"Organza", "Tissu", "Champagne", 30, 10, 38, "Soieries de Lyon", "L-2026-009"},
                                    {"Laine bouclée", "Tissu", "Bordeaux", 18, 8, 55, "Lainières d'Italie", "L-2026-017"},
                                    {"Doublure viscose", "Tissu", "Beige", 60, 20, 12, "Textiles du Cap Bon", "L-2026-005"},
                                    {"Fil d'or", "Fil", "Or", 6, 8, 14.5, "Passementerie Royale", "L-2026-030"},
                                    {"Perles de nacre (sachet)", "Perles", "Nacre", 40, 10, 22, "Perlerie d'Orient", "L-2026-027"},
                                    {"Boutons nacre (lot de 10)", "Mercerie", "Nacre", 15, 6, 12, "Passementerie Royale", "L-2026-031"},
                                    {"Fermeture invisible", "Mercerie", "Noir", 40, 50, 2.8, "Mercerie Centrale", "L-2026-002"}};
        QSqlQuery mi(m_db);
        mi.prepare(QStringLiteral("INSERT INTO matieres(nom,type,couleur,quantite,seuil_min,prix,fournisseur,id_lot) "
                                  "VALUES(?,?,?,?,?,?,?,?)"));
        for (const SeedMaterial &m : ms) {
            mi.addBindValue(QString::fromUtf8(m.nom()));
            mi.addBindValue(QString::fromUtf8(m.type()));
            mi.addBindValue(QString::fromUtf8(m.couleur()));
            mi.addBindValue(m.qte());
            mi.addBindValue(m.seuil());
            mi.addBindValue(m.prix());
            mi.addBindValue(QString::fromUtf8(m.four()));
            mi.addBindValue(QString::fromUtf8(m.lot()));
            mi.exec();
        }
    }

    QSqlQuery ocnt(m_db);
    ocnt.exec(QStringLiteral("SELECT COUNT(*) FROM commandes_atelier"));
    if (ocnt.next() && ocnt.value(0).toInt() == 0) {
        const SeedOrder os[] = {
                                 {-170, 1, "Robe de mariée sirène", 5200, 1500, -120, "Livrée"},
                                 {-140, 3, "Caftan brodé main", 3400, 1000, -95, "Livrée"},
                                 {-118, 2, "Tailleur haute couture", 2800, 800, -80, "Livrée"},
                                 {-95, 5, "Robe de soirée drapée", 2100, 600, -60, "Livrée"},
                                 {-70, 4, "Manteau en laine bouclée", 1900, 500, -40, "Livrée"},
                                 {-55, 6, "Ensemble cérémonie", 2600, 800, -25, "Livrée"},
                                 {-38, 1, "Robe fourreau satin", 1750, 500, -10, "Livrée"},
                                 {-30, 7, "Jupe plissée soie", 980, 300, -3, "Terminée"},
                                 {-22, 2, "Robe de mariée princesse", 6100, 2000, -4, "En cours"},
                                 {-16, 8, "Caftan brodé main", 3900, 1200, 1, "En cours"},
                                 {-12, 3, "Tailleur haute couture", 3100, 900, 2, "En attente"},
                                 {-9, 5, "Robe de soirée drapée", 2450, 700, 6, "En attente"},
                                 {-6, 4, "Manteau en laine bouclée", 2200, 600, 12, "En cours"},
                                 {-2, 6, "Ensemble cérémonie", 2750, 800, 25, "En attente"}};
        QSqlQuery oi(m_db);
        oi.prepare(QStringLiteral("INSERT INTO commandes_atelier(date_commande, client_id, modele, montant, acompte, date_livraison, statut) "
                                  "VALUES(?,?,?,?,?,?,?)"));
        const QDate today = QDate::currentDate();
        for (const SeedOrder &o : os) {
            oi.addBindValue(today.addDays(o.off()).toString(Qt::ISODate));
            oi.addBindValue(clientIds[(o.client() - 1) % clientIds.size()]);
            oi.addBindValue(QString::fromUtf8(o.modele()));
            oi.addBindValue(o.montant());
            oi.addBindValue(o.acompte());
            oi.addBindValue(today.addDays(o.livr()).toString(Qt::ISODate));
            oi.addBindValue(QString::fromUtf8(o.statut()));
            oi.exec();
        }
    }

    QSqlQuery mark(m_db);
    mark.exec(QStringLiteral("INSERT INTO atelier_meta(cle, valeur) VALUES('commandes_exemples', '1')"));
    m_db.commit();
}

QSqlDatabase OrderWindow::ordersDb() const
{
    return QSqlDatabase::database(QStringLiteral("oracle"), false);
}

// Le CRUD est dans la classe AtelierOrder : la fenêtre ne fait qu'appeler ses méthodes.
bool OrderWindow::insertCommande(const AtelierOrder &c)
{
    if (!c.ajouter()) {
        QMessageBox::warning(this, QStringLiteral("AUREA"), AtelierOrder::derniereErreur());
        return false;
    }
    return true;
}

QVector<AtelierClient> OrderWindow::loadClients() const
{
    QVector<AtelierClient> list;
    QSqlQuery q(m_db);
    q.exec(QStringLiteral("SELECT id, nom, categorie FROM clients ORDER BY nom"));
    while (q.next()) {
        AtelierClient c;
        c.setId(q.value(0).toInt());
        c.setNom(q.value(1).toString());
        c.setVip(q.value(2).toString().compare(QLatin1String("VIP"), Qt::CaseInsensitive) == 0);
        list << c;
    }
    return list;
}

QVector<AtelierOrder> OrderWindow::loadCommandes() const
{
    return AtelierOrder::afficher();
}

QVector<AtelierMaterial> OrderWindow::loadMatieres() const
{
    QVector<AtelierMaterial> list;
    QSqlQuery q(m_db);
    q.exec(QStringLiteral("SELECT id, nom, type, couleur, quantite, seuil_min, prix, fournisseur, id_lot "
                          "FROM matieres ORDER BY nom"));
    while (q.next()) {
        AtelierMaterial m;
        m.setId(q.value(0).toInt());
        m.setNom(q.value(1).toString());
        m.setType(q.value(2).toString());
        m.setCouleur(q.value(3).toString());
        m.setQuantite(q.value(4).toDouble());
        m.setSeuil(q.value(5).toDouble());
        m.setPrix(q.value(6).toDouble());
        m.setFournisseur(q.value(7).toString());
        m.setLot(q.value(8).toString());
        list << m;
    }
    return list;
}

// Métier 2 : VIP saisi dans le module Clients OU devenu VIP automatiquement (historique)
bool OrderWindow::isVip(int clientId) const
{
    if (m_vipAuto.contains(clientId)) return true;
    for (const AtelierClient &c : m_clients)
        if (c.id() == clientId) return c.vip();
    return false;
}

QString OrderWindow::clientLabel(int clientId) const
{
    for (const AtelierClient &c : m_clients)
        if (c.id() == clientId)
            return QStringLiteral("C%1 · %2").arg(c.id(), 3, 10, QChar('0')).arg(c.nom());
    return QStringLiteral("C%1").arg(clientId, 3, 10, QChar('0'));
}

// Métier 2 : décrémente le stock des matières du devis et signale les seuils atteints
void OrderWindow::deduireStock()
{
    QStringList bas;
    for (const QuoteLine &l : m_dvLines) {
        QSqlQuery u(m_db);
        u.prepare(QStringLiteral("UPDATE matieres SET quantite = quantite - ? WHERE id = ?"));
        u.addBindValue(l.qte());
        u.addBindValue(l.matiereId());
        u.exec();

        QSqlQuery s(m_db);
        s.prepare(QStringLiteral("SELECT nom, quantite, seuil_min FROM matieres WHERE id = ?"));
        s.addBindValue(l.matiereId());
        if (s.exec() && s.next() && s.value(1).toDouble() <= s.value(2).toDouble())
            bas << QStringLiteral("%1 : reste %2 (seuil %3)")
                       .arg(s.value(0).toString())
                       .arg(s.value(1).toDouble())
                       .arg(s.value(2).toDouble());
    }
    if (!bas.isEmpty())
        QMessageBox::warning(this, QStringLiteral("Stock bas"),
                             QStringLiteral("À réapprovisionner :\n") + bas.join('\n'));
}

// Métier 1 : alerte (notification Windows) pour les livraisons à J-3 ou moins
void OrderWindow::verifierAlertes()
{
    QStringList lignes;
    for (const AtelierOrder &c : loadCommandes()) {
        if (c.statut() == QLatin1String("Livrée") || c.statut() == QLatin1String("Terminée")) continue;
        const int j = c.joursRestants();
        if (j >= 0 && j <= 3 && !m_alertes.contains(c.id())) {
            m_alertes.insert(c.id());
            lignes << QStringLiteral("%1 · %2 (J-%3)")
                          .arg(cmdCode(c.id()), clientLabel(c.clientId()).section(QStringLiteral(" · "), 1))
                          .arg(j);
        }
    }
    if (!lignes.isEmpty() && m_tray)
        m_tray->showMessage(QStringLiteral("AUREA — Livraisons proches"), lignes.join('\n'),
                            QSystemTrayIcon::Warning, 8000);
}

// Valeur (DT) des tissus et dentelles en stock : ce que l'armoire protège
double OrderWindow::valeurTissus() const
{
    double valeur = 0;
    for (const AtelierMaterial &m : loadMatieres())
        if (m.type() == QLatin1String("Tissu") || m.type() == QLatin1String("Dentelle"))
            valeur += m.quantite() * m.prix();
    return valeur;
}

// Arduino -> Qt -> Oracle : un relevé arrive toutes les 5 s
void OrderWindow::traiterReleve(const QString &payload)
{
    ReleveEnv r;
    if (!ReleveEnv::depuisLigne(payload, r)) {
        qDebug() << "Relevé invalide :" << payload;
        return;
    }
    m_releve = r;
    m_releveValide = true;

    // Enregistrement dans Oracle une fois par minute (historique)
    bool enregistre = false;
    const QDateTime now = QDateTime::currentDateTime();
    if (!m_envLastSave.isValid() || m_envLastSave.secsTo(now) >= 60) {
        if (r.ajouter()) {
            m_envLastSave = now;
            enregistre = true;
        }
    }

    // Alerte quand les conditions passent en « danger » (une seule fois par épisode)
    const int n = r.niveau();
    if (n == 2 && m_envNiveauPrec != 2 && m_tray)
        m_tray->showMessage(QStringLiteral("AUREA — Armoire à tissus en danger"),
                            r.diagnostic() + QStringLiteral("\nValeur exposée : ") + fmtMoneyAuto(valeurTissus()),
                            QSystemTrayIcon::Critical, 10000);
    m_envNiveauPrec = n;

    refreshEnv(enregistre);
}

void OrderWindow::refreshEnv(bool rechargerCourbe)
{
    if (!m_envEtat) return;

    if (!m_releveValide) {
        m_envEtat->setText(QStringLiteral("En attente des mesures de l'Arduino…"));
        m_envEtat->setStyleSheet(QStringLiteral("color:%1;").arg(kMuted.name()));
        m_envValeur->clear();
    } else {
        const int n = m_releve.niveau();
        const QColor col = n == 0 ? kVert : (n == 1 ? kOrange : kRouge);
        m_envTemp->setText(QString::number(m_releve.temperature(), 'f', 1) + QStringLiteral(" °C"));
        m_envHum->setText(QString::number(m_releve.humidite(), 'f', 0) + QStringLiteral(" %"));
        m_envLum->setText(QString::number(m_releve.lumierePct(), 'f', 0) + QStringLiteral(" %"));
        m_envEtat->setText(m_releve.diagnostic());
        m_envEtat->setStyleSheet(QStringLiteral("color:%1; font-weight:600;").arg(col.name()));
        m_envValeur->setText((n > 0 ? QStringLiteral("Valeur des tissus exposés : %1")
                                    : QStringLiteral("Valeur des tissus protégés : %1")).arg(fmtMoneyAuto(valeurTissus())));
    }

    if (rechargerCourbe) {
        QStringList heures;
        const QVector<ReleveEnv> hist = ReleveEnv::afficher(12, &heures);
        QVector<double> vals;
        for (const ReleveEnv &r : hist) vals << r.humidite();
        m_envChart->setData(heures, vals, QStringLiteral(" %"));
    }
}

// ------------------------------------------------------------ Interface
void OrderWindow::buildUi()
{
    auto *central = new QWidget;
    central->setObjectName(QStringLiteral("centralwidget"));
    setCentralWidget(central);
    auto *root = new QHBoxLayout(central);
    root->setContentsMargins(0, 0, 0, 0);
    root->setSpacing(0);

    root->addWidget(buildSidebar());

    auto *column = new QWidget;
    column->setObjectName(QStringLiteral("mainColumn"));
    auto *cv = new QVBoxLayout(column);
    cv->setContentsMargins(0, 0, 0, 0);
    cv->setSpacing(0);
    cv->addWidget(buildTopbar());

    m_pages = new QStackedWidget;
    m_pages->setObjectName(QStringLiteral("orderPages"));
    m_pages->addWidget(buildDashboardPage());
    m_pages->addWidget(buildCommandesPage());
    m_pages->addWidget(buildDevisPage());
    cv->addWidget(m_pages, 1);

    m_footer = new QLabel;
    m_footer->setObjectName(QStringLiteral("footerNote"));
    updateFooter();
    cv->addWidget(m_footer);

    root->addWidget(column, 1);
}

QWidget *OrderWindow::buildSidebar()
{
    m_sidebar = new QFrame;
    m_sidebar->setObjectName(QStringLiteral("sidebar"));
    m_sidebar->setFixedWidth(240);
    auto *v = new QVBoxLayout(m_sidebar);
    v->setContentsMargins(16, 22, 16, 18);
    v->setSpacing(6);

    auto *logo = new QLabel;
    logo->setAlignment(Qt::AlignCenter);
    logo->setPixmap(QPixmap(QStringLiteral(":/assets/logo_aurea.png")).scaled(70, 70, Qt::KeepAspectRatio, Qt::SmoothTransformation));
    auto *word = new QLabel(QStringLiteral("AUREA"));
    word->setObjectName(QStringLiteral("logoWord"));
    word->setAlignment(Qt::AlignCenter);
    auto *tagline = new QLabel(QStringLiteral("ATELIER HAUTE COUTURE"));
    tagline->setObjectName(QStringLiteral("logoTagline"));
    tagline->setAlignment(Qt::AlignCenter);
    v->addWidget(logo);
    v->addWidget(word);
    v->addWidget(tagline);
    v->addSpacing(26);

    const NavDef defs[] = {
        NavDef(QStringLiteral("Tableau de bord"), Icons::Grid),
        NavDef(QStringLiteral("Commandes"), Icons::Assign),
        NavDef(QStringLiteral("Devis"), Icons::Document),
    };
    auto *group = new QButtonGroup(this);
    group->setExclusive(true);
    for (int i = 0; i < 3; ++i) {
        auto *b = new QPushButton(QStringLiteral("  ") + defs[i].text(), m_sidebar);
        b->setProperty("nav", true);
        b->setCheckable(true);
        b->setIcon(Icons::nav(defs[i].icon()));
        b->setIconSize(QSize(20, 20));
        b->setCursor(Qt::PointingHandCursor);
        group->addButton(b, i);
        m_navButtons << b;
        v->addWidget(b);
        connect(b, &QPushButton::clicked, this, [this, i] { setPage(i); });
        auto *shortcut = new QShortcut(QKeySequence(QStringLiteral("Ctrl+%1").arg(i + 1)), this);
        connect(shortcut, &QShortcut::activated, this, [this, i] { setPage(i); });
    }
    v->addStretch(1);

    m_help = new QPushButton(QStringLiteral("  Aide"), m_sidebar);
    m_help->setProperty("nav", true);
    m_help->setIcon(Icons::nav(Icons::Help));
    m_help->setIconSize(QSize(20, 20));
    m_help->setCursor(Qt::PointingHandCursor);
    connect(m_help, &QPushButton::clicked, this, &OrderWindow::showHelp);
    v->addWidget(m_help);
    return m_sidebar;
}

QWidget *OrderWindow::buildTopbar()
{
    auto *bar = new QFrame;
    bar->setObjectName(QStringLiteral("topbar"));
    bar->setFixedHeight(76);
    auto *h = new QHBoxLayout(bar);
    h->setContentsMargins(26, 0, 26, 0);
    h->setSpacing(16);

    auto *titles = new QVBoxLayout;
    titles->setSpacing(2);
    m_pageTitle = new QLabel;
    m_pageTitle->setObjectName(QStringLiteral("pageTitle"));
    m_subtitle = new QLabel;
    m_subtitle->setObjectName(QStringLiteral("subtitle"));
    titles->addStretch(1);
    titles->addWidget(m_pageTitle);
    titles->addWidget(m_subtitle);
    titles->addStretch(1);
    h->addLayout(titles);
    h->addStretch(1);

    m_globalSearch = new QLineEdit;
    m_globalSearch->setObjectName(QStringLiteral("globalSearch"));
    m_globalSearch->setPlaceholderText(QStringLiteral("Rechercher une commande..."));
    m_globalSearch->setMinimumWidth(320);
    m_globalSearch->addAction(QIcon(Icons::pixmap(Icons::Search, kMuted, 16)), QLineEdit::LeadingPosition);
    h->addWidget(m_globalSearch);
    h->addStretch(1);

    m_dateLabel = new QLabel;
    m_dateLabel->setObjectName(QStringLiteral("dateLabel"));
    h->addWidget(m_dateLabel);
    return bar;
}

QWidget *OrderWindow::buildDashboardPage()
{
    auto *scroll = new QScrollArea;
    scroll->setWidgetResizable(true);
    scroll->setFrameShape(QFrame::NoFrame);
    auto *content = new QWidget;
    content->setObjectName(QStringLiteral("pageContent"));
    scroll->setWidget(content);

    auto *v = new QVBoxLayout(content);
    v->setContentsMargins(26, 22, 26, 12);
    v->setSpacing(16);

    auto *stats = new QHBoxLayout;
    stats->setSpacing(14);
    stats->addWidget(makeStatCard(QStringLiteral("Commandes"), Icons::Assign, &m_statTotal, &m_statTotalSub), 1);
    stats->addWidget(makeStatCard(QStringLiteral("En cours"), Icons::Clock, &m_statEnCours, &m_statEnCoursSub), 1);
    stats->addWidget(makeStatCard(QStringLiteral("Livrées"), Icons::Check, &m_statLivrees, &m_statLivreesSub), 1);
    stats->addWidget(makeStatCard(QStringLiteral("Chiffre d'affaires"), Icons::Chart, &m_statCA, &m_statCASub), 1);
    m_alertBtn = new QPushButton;
    m_alertBtn->setObjectName(QStringLiteral("alertButton"));
    m_alertBtn->setIcon(Icons::pixmap(Icons::Alert, QColor("#2a2417"), 20));
    m_alertBtn->setIconSize(QSize(20, 20));
    m_alertBtn->setCursor(Qt::PointingHandCursor);
    m_alertBtn->setMinimumWidth(230);
    connect(m_alertBtn, &QPushButton::clicked, this, [this]() {
        m_cmdFilter->clear();
        m_cmdSortDir->setProperty("desc", true);
        m_cmdSortDir->setText(QStringLiteral("↓ Décroissant"));
        const int idx = m_cmdSort->findData(8);
        if (idx >= 0) m_cmdSort->setCurrentIndex(idx);
        applyCommandeSort();
        setPage(1);
    });
    stats->addWidget(m_alertBtn, 1);
    v->addLayout(stats);

    auto *cols = new QHBoxLayout;
    cols->setSpacing(16);
    auto *left = new QVBoxLayout;
    left->setSpacing(16);
    auto *right = new QVBoxLayout;
    right->setSpacing(16);

    QLayout *body = nullptr;

    left->addWidget(makeCard(QStringLiteral("Chiffre d'affaires"), &body, makePill(QStringLiteral("6 derniers mois"))), 3);
    m_caChart = new RevenueChart;
    body->addWidget(m_caChart);

    left->addWidget(makeCard(QStringLiteral("Commandes par statut"), &body, makePill(QStringLiteral("Toutes les commandes"))), 2);
    m_statutChart = new StatusChart;
    m_statutChart->setMinimumHeight(200);
    body->addWidget(m_statutChart);

    right->addWidget(makeCard(QStringLiteral("Livraisons à surveiller"), &body, makePill(QStringLiteral("Plus urgentes en premier"))), 3);
    m_dashRetards = new QTableWidget;
    setupTable(m_dashRetards, {QStringLiteral("Commande"), QStringLiteral("Client"), QStringLiteral("Livraison"), QStringLiteral("Suivi")});
    m_dashRetards->setItemDelegate(new TintDelegate(m_dashRetards));
    m_dashRetards->setMinimumHeight(300);
    body->addWidget(m_dashRetards);

    right->addWidget(makeCard(QStringLiteral("Commandes récentes"), &body), 2);
    m_dashRecent = new QTableWidget;
    setupTable(m_dashRecent, {QStringLiteral("Date"), QStringLiteral("Client"), QStringLiteral("Modèle"), QStringLiteral("Montant")});
    m_dashRecent->setMinimumHeight(260);
    body->addWidget(m_dashRecent);

    cols->addLayout(left, 1);
    cols->addLayout(right, 1);
    v->addLayout(cols, 1);

    // Armoire connectée : relevés de l'Arduino (DHT22 + lumière), historique dans Oracle
    QLayout *envBody = nullptr;
    v->addWidget(makeCard(QStringLiteral("Conservation des tissus · armoire connectée"), &envBody,
                          makePill(QStringLiteral("Humidité · 12 derniers relevés"))));
    auto *envRow = new QHBoxLayout;
    envRow->setSpacing(24);
    auto *info = new QVBoxLayout;
    info->setSpacing(10);
    auto *kpis = new QHBoxLayout;
    kpis->setSpacing(28);
    auto addKpi = [&](const QString &titre, QLabel **val) {
        auto *col = new QVBoxLayout;
        col->setSpacing(2);
        col->addWidget(fieldLabel(titre));
        *val = new QLabel(QStringLiteral("—"));
        (*val)->setProperty("kpi", true);
        col->addWidget(*val);
        kpis->addLayout(col);
    };
    addKpi(QStringLiteral("Température"), &m_envTemp);
    addKpi(QStringLiteral("Humidité"), &m_envHum);
    addKpi(QStringLiteral("Lumière"), &m_envLum);
    kpis->addStretch(1);
    info->addLayout(kpis);
    m_envEtat = new QLabel;
    m_envEtat->setWordWrap(true);
    m_envValeur = fieldLabel(QString());
    info->addWidget(m_envEtat);
    info->addWidget(m_envValeur);
    info->addStretch(1);
    m_envChart = new RevenueChart;
    m_envChart->setMinimumHeight(190);
    envRow->addLayout(info, 2);
    envRow->addWidget(m_envChart, 3);
    static_cast<QVBoxLayout *>(envBody)->addLayout(envRow);
    return scroll;
}

QWidget *OrderWindow::buildCommandesPage()
{
    auto *page = new QWidget;
    page->setObjectName(QStringLiteral("pageContent"));
    auto *v = new QVBoxLayout(page);
    v->setContentsMargins(26, 22, 26, 12);
    v->setSpacing(14);

    auto *bar = new QHBoxLayout;
    bar->setSpacing(8);
    m_cmdFilter = new QLineEdit;
    m_cmdFilter->setPlaceholderText(QStringLiteral("Rechercher dans la liste..."));
    m_cmdFilter->setClearButtonEnabled(true);
    m_cmdFilter->setMinimumWidth(200);
    m_cmdFilter->setMaximumWidth(340);
    m_cmdFilter->addAction(QIcon(Icons::pixmap(Icons::Search, kMuted, 16)), QLineEdit::LeadingPosition);

    m_cmdSort = new QComboBox;
    m_cmdSort->addItem(QStringLiteral("Trier : commande"), 1);
    m_cmdSort->addItem(QStringLiteral("Trier : livraison"), 6);
    m_cmdSort->addItem(QStringLiteral("Trier : montant"), 4);
    m_cmdSort->addItem(QStringLiteral("Trier : statut"), 7);
    m_cmdSort->addItem(QStringLiteral("Trier : client"), 2);
    m_cmdSort->addItem(QStringLiteral("Trier : suivi"), 8);
    m_cmdSort->setCurrentIndex(1);
    connect(m_cmdSort, QOverload<int>::of(&QComboBox::currentIndexChanged), this, &OrderWindow::applyCommandeSort);

    m_cmdSortDir = new QPushButton(QStringLiteral("↑ Croissant"));
    m_cmdSortDir->setProperty("desc", false);
    connect(m_cmdSortDir, &QPushButton::clicked, this, [this]() {
        const bool desc = !m_cmdSortDir->property("desc").toBool();
        m_cmdSortDir->setProperty("desc", desc);
        m_cmdSortDir->setText(desc ? QStringLiteral("↓ Décroissant") : QStringLiteral("↑ Croissant"));
        applyCommandeSort();
    });

    auto *add = new QPushButton(QStringLiteral("+  Ajouter"));
    add->setProperty("primary", true);
    auto *edit = new QPushButton(QStringLiteral("Modifier"));
    auto *del = new QPushButton(QStringLiteral("Supprimer"));
    del->setProperty("danger", true);
    auto *pdf = new QPushButton(QStringLiteral("Exporter en PDF"));
    for (QPushButton *b : {add, edit, del, pdf, m_cmdSortDir}) b->setCursor(Qt::PointingHandCursor);
    connect(add, &QPushButton::clicked, this, &OrderWindow::addCommande);
    auto *afficheur = new QPushButton(QStringLiteral("Envoyer à l'afficheur"));
    connect(afficheur, &QPushButton::clicked, this, &OrderWindow::envoyerAfficheur);
    connect(edit, &QPushButton::clicked, this, &OrderWindow::editCommande);
    connect(del, &QPushButton::clicked, this, &OrderWindow::deleteCommande);
    connect(pdf, &QPushButton::clicked, this, &OrderWindow::exportCommandesPdf);

    bar->addWidget(m_cmdFilter, 1);
    bar->addWidget(m_cmdSort);
    bar->addWidget(m_cmdSortDir);
    bar->addStretch(1);
    bar->addWidget(pdf);
    bar->addWidget(afficheur);
    bar->addWidget(add);
    bar->addWidget(edit);
    bar->addWidget(del);
    v->addLayout(bar);

    auto *legend = new QLabel(QStringLiteral("<span style='color:%1'>● À temps</span> &nbsp;&nbsp; "
                                             "<span style='color:%2'>● À risque</span> &nbsp;&nbsp; "
                                             "<span style='color:%3'>● En retard / critique</span>")
                                  .arg(kVert.name(), kOrange.name(), kRouge.name()));
    legend->setProperty("muted", true);
    v->addWidget(legend);

    QLayout *body = nullptr;
    v->addWidget(makeCard(QStringLiteral("Liste des commandes"), &body), 1);
    m_cmdTable = new QTableWidget;
    setupTable(m_cmdTable, {QStringLiteral("ID"), QStringLiteral("Date"), QStringLiteral("Client"), QStringLiteral("Modèle"),
                            QStringLiteral("Montant"), QStringLiteral("Acompte"), QStringLiteral("Livraison"),
                            QStringLiteral("Statut"), QStringLiteral("Suivi")});
    for (int i = 0; i < m_cmdTable->columnCount(); ++i)
        m_cmdTable->horizontalHeader()->setSectionResizeMode(i, (i == 3) ? QHeaderView::Stretch : QHeaderView::ResizeToContents);
    m_cmdTable->setItemDelegate(new TintDelegate(m_cmdTable));
    m_cmdTable->horizontalHeader()->setSortIndicator(6, Qt::AscendingOrder);
    m_cmdTable->setSortingEnabled(true);
    connect(m_cmdTable, &QTableWidget::cellDoubleClicked, this, [this]() { editCommande(); });
    body->addWidget(m_cmdTable);

    connect(m_cmdFilter, &QLineEdit::textChanged, this, &OrderWindow::applyCommandeFilter);
    return page;
}

QWidget *OrderWindow::buildDevisPage()
{
    auto *scroll = new QScrollArea;
    scroll->setWidgetResizable(true);
    scroll->setFrameShape(QFrame::NoFrame);
    auto *page = new QWidget;
    page->setObjectName(QStringLiteral("pageContent"));
    scroll->setWidget(page);

    auto *v = new QVBoxLayout(page);
    v->setContentsMargins(26, 22, 26, 12);
    v->setSpacing(16);

    auto *cols = new QHBoxLayout;
    cols->setSpacing(16);
    auto *left = new QVBoxLayout;
    left->setSpacing(16);
    auto *right = new QVBoxLayout;
    right->setSpacing(16);

    QLayout *body = nullptr;

    left->addWidget(makeCard(QStringLiteral("Paramètres"), &body));
    auto *grid = new QGridLayout;
    grid->setHorizontalSpacing(14);
    grid->setVerticalSpacing(12);
    m_dvClient = new QComboBox;
    m_dvVipLabel = new QLabel;
    m_dvVipLabel->setObjectName(QStringLiteral("vipBadge"));
    m_dvModele = new QLineEdit;
    m_dvModele->setPlaceholderText(QStringLiteral("Ex. Robe de soirée drapée"));
    m_dvHeures = new QDoubleSpinBox;
    m_dvHeures->setRange(0, 1000);
    m_dvHeures->setDecimals(1);
    m_dvHeures->setSingleStep(0.5);
    m_dvHeures->setValue(20);
    m_dvHeures->setSuffix(QStringLiteral(" h"));
    m_dvTaux = new QDoubleSpinBox;
    m_dvTaux->setRange(0, 10000);
    m_dvTaux->setDecimals(2);
    m_dvTaux->setValue(kTauxHoraire);
    m_dvTaux->setSuffix(QStringLiteral(" DT / h"));
    m_dvRemise = new QDoubleSpinBox;
    m_dvRemise->setRange(0, 100);
    m_dvRemise->setDecimals(1);
    m_dvRemise->setSuffix(QStringLiteral(" %"));

    grid->addWidget(fieldLabel(QStringLiteral("Client")), 0, 0);
    grid->addWidget(m_dvClient, 0, 1);
    grid->addWidget(m_dvVipLabel, 0, 2);
    auto *newCli = new QPushButton(QStringLiteral("+ Nouveau client"));
    newCli->setCursor(Qt::PointingHandCursor);
    grid->addWidget(newCli, 0, 3);
    connect(newCli, &QPushButton::clicked, this, [this]() {
        QString nom;
        const int id = nouveauClient(this, m_clients, &nom);
        if (id < 0) return;
        m_clients = loadClients();
        reloadCombos();
        const int i = m_dvClient->findData(id);
        if (i >= 0) m_dvClient->setCurrentIndex(i);
    });
    grid->addWidget(fieldLabel(QStringLiteral("Modèle")), 1, 0);
    grid->addWidget(m_dvModele, 1, 1, 1, 2);
    grid->addWidget(fieldLabel(QStringLiteral("Heures de travail")), 2, 0);
    grid->addWidget(m_dvHeures, 2, 1, 1, 2);
    grid->addWidget(fieldLabel(QStringLiteral("Taux horaire")), 3, 0);
    grid->addWidget(m_dvTaux, 3, 1, 1, 2);
    grid->addWidget(fieldLabel(QStringLiteral("Remise VIP")), 4, 0);
    grid->addWidget(m_dvRemise, 4, 1, 1, 2);
    grid->setColumnStretch(1, 1);
    static_cast<QVBoxLayout *>(body)->addLayout(grid);

    left->addWidget(makeCard(QStringLiteral("Matières utilisées"), &body), 1);
    auto *row = new QHBoxLayout;
    row->setSpacing(10);
    m_dvMatiere = new QComboBox;
    m_dvQte = new QDoubleSpinBox;
    m_dvQte->setRange(0.1, 10000);
    m_dvQte->setDecimals(1);
    m_dvQte->setValue(2);
    auto *addLine = new QPushButton(QStringLiteral("Ajouter"));
    addLine->setProperty("primary", true);
    auto *delLine = new QPushButton(QStringLiteral("Retirer"));
    delLine->setProperty("danger", true);
    addLine->setCursor(Qt::PointingHandCursor);
    delLine->setCursor(Qt::PointingHandCursor);
    connect(addLine, &QPushButton::clicked, this, &OrderWindow::addDevisLine);
    connect(delLine, &QPushButton::clicked, this, &OrderWindow::removeDevisLine);
    row->addWidget(m_dvMatiere, 1);
    row->addWidget(fieldLabel(QStringLiteral("Qté")));
    row->addWidget(m_dvQte);
    row->addWidget(addLine);
    row->addWidget(delLine);
    static_cast<QVBoxLayout *>(body)->addLayout(row);
    m_dvTable = new QTableWidget;
    setupTable(m_dvTable, {QStringLiteral("Matière"), QStringLiteral("Quantité"), QStringLiteral("Prix unitaire"), QStringLiteral("Total")});
    m_dvTable->setMinimumHeight(220);
    body->addWidget(m_dvTable);

    right->addWidget(makeCard(QStringLiteral("Récapitulatif"), &body));
    auto *sum = new QGridLayout;
    sum->setHorizontalSpacing(16);
    sum->setVerticalSpacing(10);
    auto addRow = [&](int r, const QString &label, QLabel **val) {
        auto *l = fieldLabel(label);
        *val = new QLabel(QStringLiteral("0"));
        (*val)->setObjectName(QStringLiteral("sumValue"));
        (*val)->setAlignment(Qt::AlignRight | Qt::AlignVCenter);
        sum->addWidget(l, r, 0);
        sum->addWidget(*val, r, 1);
    };
    addRow(0, QStringLiteral("Matières"), &m_dvMat);
    addRow(1, QStringLiteral("Main-d'œuvre"), &m_dvMO);
    addRow(2, QStringLiteral("Sous-total"), &m_dvSub);
    addRow(3, QStringLiteral("Remise VIP"), &m_dvRem);
    auto *rule = new QFrame;
    rule->setProperty("rule", true);
    rule->setFixedHeight(1);
    sum->addWidget(rule, 4, 0, 1, 2);
    auto *tl = new QLabel(QStringLiteral("Total net"));
    tl->setObjectName(QStringLiteral("totalLabel"));
    m_dvTotal = new QLabel(QStringLiteral("0"));
    m_dvTotal->setObjectName(QStringLiteral("totalValue"));
    m_dvTotal->setAlignment(Qt::AlignRight | Qt::AlignVCenter);
    sum->addWidget(tl, 5, 0);
    sum->addWidget(m_dvTotal, 5, 1);
    sum->setColumnStretch(0, 1);
    static_cast<QVBoxLayout *>(body)->addLayout(sum);

    auto *pdf = new QPushButton(QStringLiteral("Exporter le devis en PDF"));
    pdf->setProperty("primary", true);
    auto *create = new QPushButton(QStringLiteral("Créer la commande"));
    pdf->setCursor(Qt::PointingHandCursor);
    create->setCursor(Qt::PointingHandCursor);
    connect(pdf, &QPushButton::clicked, this, &OrderWindow::exportDevisPdf);
    connect(create, &QPushButton::clicked, this, &OrderWindow::createCommandeFromDevis);

    // Métier 2 : date de livraison estimée selon la charge de l'atelier
    m_dvLivraison = fieldLabel(QString());
    body->addWidget(m_dvLivraison);

    body->addWidget(pdf);
    body->addWidget(create);
    right->addStretch(1);

    cols->addLayout(left, 3);
    cols->addLayout(right, 2);
    v->addLayout(cols, 1);

    connect(m_dvClient, QOverload<int>::of(&QComboBox::currentIndexChanged), this, &OrderWindow::onDevisClientChanged);
    connect(m_dvHeures, QOverload<double>::of(&QDoubleSpinBox::valueChanged), this, &OrderWindow::updateDevis);
    connect(m_dvTaux, QOverload<double>::of(&QDoubleSpinBox::valueChanged), this, &OrderWindow::updateDevis);
    connect(m_dvRemise, QOverload<double>::of(&QDoubleSpinBox::valueChanged), this, &OrderWindow::updateDevis);
    return scroll;
}

// ------------------------------------------------------------ Rafraîchissement
void OrderWindow::refreshAll()
{
    m_clients = loadClients();
    m_vipAuto = AtelierClient::clientsVipAuto();   // une seule requête groupée sur Oracle
    reloadCombos();
    refreshCommandes();
    refreshDashboard();
    updateDevis();
}

void OrderWindow::reloadCombos()
{
    const int oldClient = m_dvClient->currentData().toInt();
    m_dvClient->blockSignals(true);
    m_dvClient->clear();
    for (const AtelierClient &c : m_clients)
        m_dvClient->addItem(QStringLiteral("C%1 · %2").arg(c.id(), 3, 10, QChar('0')).arg(c.nom()), c.id());
    const int ci = m_dvClient->findData(oldClient);
    if (ci >= 0) m_dvClient->setCurrentIndex(ci);
    m_dvClient->blockSignals(false);
    if (ci < 0 || int(isVip(m_dvClient->currentData().toInt())) != m_dvLastVip) onDevisClientChanged();

    const int oldMat = m_dvMatiere->currentData().toInt();
    m_dvMatiere->clear();
    for (const AtelierMaterial &m : loadMatieres())
        m_dvMatiere->addItem(QStringLiteral("%1 — %2").arg(m.nom(), fmtMoney(m.prix())), m.id());
    const int mi = m_dvMatiere->findData(oldMat);
    if (mi >= 0) m_dvMatiere->setCurrentIndex(mi);
}

void OrderWindow::refreshDashboard()
{
    const QVector<AtelierOrder> cmds = loadCommandes();
    const QSet<int> surch = AtelierOrder::surcharges(cmds);   // métier 1

    int enCours = 0, livrees = 0, retards = 0;
    double ca = 0, acomptes = 0;
    QVector<int> parStatut(kStatuts.size(), 0);
    for (const AtelierOrder &c : cmds) {
        ca += c.montant();
        acomptes += c.acompte();
        if (c.statut() == QLatin1String("En cours")) ++enCours;
        if (c.statut() == QStringLiteral("Livrée")) ++livrees;
        const int si = kStatuts.indexOf(c.statut());
        if (si >= 0) ++parStatut[si];
        if (suiviFor(c, surch.contains(c.id())).niveau() == 2) ++retards;
    }

    m_retards = retards;   // envoyé à l'Arduino par arduinoTick()

    const QLocale fr(QLocale::French);
    m_statTotal->setText(QString::number(cmds.size()));
    m_statTotalSub->setText(QStringLiteral("au total"));
    m_statEnCours->setText(QString::number(enCours));
    m_statEnCoursSub->setText(QStringLiteral("sur %1").arg(cmds.size()));
    m_statLivrees->setText(QString::number(livrees));
    m_statLivreesSub->setText(QStringLiteral("sur %1").arg(cmds.size()));
    m_statCA->setText(fr.toString(qRound(ca)));
    m_statCASub->setText(QStringLiteral("DT · acomptes %1").arg(fr.toString(qRound(acomptes))));

    m_alertBtn->setText(retards > 0 ? QStringLiteral("Retards : %1   ›").arg(retards)
                                    : QStringLiteral("Aucun retard   ›"));

    QStringList labels;
    QVector<double> values;
    const QDate firstOfMonth(QDate::currentDate().year(), QDate::currentDate().month(), 1);
    for (int i = 5; i >= 0; --i) {
        const QDate m = firstOfMonth.addMonths(-i);
        labels << fr.toString(m, QStringLiteral("MMM")).remove('.');
        double sum = 0;
        for (const AtelierOrder &c : cmds)
            if (c.date().year() == m.year() && c.date().month() == m.month()) sum += c.montant();
        values << sum;
    }
    m_caChart->setData(labels, values, QStringLiteral(" DT"));

    QVector<double> sv;
    for (int n : parStatut) sv << n;
    m_statutChart->setData(kStatuts, sv, {kMuted, kGold, kVert, kBleu});

    QVector<AtelierOrder> open;
    for (const AtelierOrder &c : cmds)
        if (c.statut() != QStringLiteral("Livrée")) open << c;
    std::sort(open.begin(), open.end(), [](const AtelierOrder &a, const AtelierOrder &b) { return a.livraison() < b.livraison(); });
    m_dashRetards->setRowCount(0);
    for (int i = 0; i < open.size() && i < 8; ++i) {
        const AtelierOrder &c = open[i];
        const Suivi s = suiviFor(c, surch.contains(c.id()));
        const int r = m_dashRetards->rowCount();
        m_dashRetards->insertRow(r);
        setCell(m_dashRetards, r, 0, cmdCode(c.id()));
        setCell(m_dashRetards, r, 1, clientLabel(c.clientId()).section(QStringLiteral(" · "), 1));
        setCell(m_dashRetards, r, 2, c.livraison().toString(QStringLiteral("dd/MM/yy")));
        auto *it = setCell(m_dashRetards, r, 3, s.texte());
        it->setForeground(s.couleur());
        tintRow(m_dashRetards, r, s.couleur());
    }

    QVector<AtelierOrder> recent = cmds;
    std::sort(recent.begin(), recent.end(), [](const AtelierOrder &a, const AtelierOrder &b) {
        return a.date() != b.date() ? a.date() > b.date() : a.id() > b.id();
    });
    m_dashRecent->setRowCount(0);
    for (int i = 0; i < recent.size() && i < 8; ++i) {
        const AtelierOrder &c = recent[i];
        const int r = m_dashRecent->rowCount();
        m_dashRecent->insertRow(r);
        setCell(m_dashRecent, r, 0, c.date().toString(QStringLiteral("dd/MM/yy")));
        setCell(m_dashRecent, r, 1, clientLabel(c.clientId()).section(QStringLiteral(" · "), 1));
        setCell(m_dashRecent, r, 2, c.modele());
        setCell(m_dashRecent, r, 3, fmtMoney(c.montant(), 0));
    }

    refreshEnv(true);
}

void OrderWindow::refreshCommandes()
{
    const QVector<AtelierOrder> cmds = loadCommandes();
    const QSet<int> surch = AtelierOrder::surcharges(cmds);   // métier 1

    m_cmdTable->setSortingEnabled(false);
    m_cmdTable->setRowCount(0);
    for (const AtelierOrder &c : cmds) {
        const Suivi s = suiviFor(c, surch.contains(c.id()));
        const int r = m_cmdTable->rowCount();
        m_cmdTable->insertRow(r);
        setKeyCell(m_cmdTable, r, 0, cmdCode(c.id()), c.id(), c.id());
        setKeyCell(m_cmdTable, r, 1, c.date().toString(QStringLiteral("dd/MM/yy")), c.date().toJulianDay());
        setCell(m_cmdTable, r, 2, clientLabel(c.clientId()) + (isVip(c.clientId()) ? QStringLiteral("  ★") : QString()));
        setCell(m_cmdTable, r, 3, c.modele());
        setKeyCell(m_cmdTable, r, 4, fmtMoneyAuto(c.montant()), c.montant());
        setKeyCell(m_cmdTable, r, 5, fmtMoneyAuto(c.acompte()), c.acompte());
        setKeyCell(m_cmdTable, r, 6, c.livraison().toString(QStringLiteral("dd/MM/yy")), c.livraison().toJulianDay());
        setKeyCell(m_cmdTable, r, 7, c.statut(), kStatuts.indexOf(c.statut()));
        auto *it = setKeyCell(m_cmdTable, r, 8, s.texte(), s.niveau() * 1000 - QDate::currentDate().daysTo(c.livraison()));
        it->setForeground(s.couleur());
        QFont f = it->font();
        f.setBold(true);
        it->setFont(f);
        tintRow(m_cmdTable, r, s.couleur());
    }
    m_cmdTable->setSortingEnabled(true);
    applyCommandeFilter();
}

// ------------------------------------------------------------ Arduino
void OrderWindow::connectArduino()
{
    const int r = m_arduino.connect_arduino();   // 0 = connecté
    m_lastSent = -1;
    if (r == 0) m_arduinoClock.start();          // la carte redémarre à l'ouverture du port
    updateFooter();
}

void OrderWindow::updateFooter()
{
    QString t = m_ready ? QStringLiteral("Gestion des commandes · base Oracle")
                        : QStringLiteral("Gestion des commandes · base de données indisponible");
    t += m_arduino.isConnected()
             ? QStringLiteral(" · Arduino connecté (%1)").arg(m_arduino.getarduino_port_name())
             : QStringLiteral(" · Arduino non détecté");
    m_footer->setText(t);
}

void OrderWindow::arduinoTick()
{
    if (!m_arduino.isConnected()) {
        if (++m_arduinoWait >= 25) {   // nouvelle tentative toutes les ~5 s
            m_arduinoWait = 0;
            connectArduino();
        }
    }
}

// ------------------------------------------------------------ Slots généraux
void OrderWindow::updateClock()
{
    m_dateLabel->setText(QLocale(QLocale::French).toString(QDateTime::currentDateTime(), QStringLiteral("dddd d MMMM yyyy · HH:mm")));
}

void OrderWindow::setPage(int index)
{
    static const QStringList titles = {QStringLiteral("Tableau de bord"), QStringLiteral("Commandes"), QStringLiteral("Devis automatique")};
    static const QStringList subtitles = {QStringLiteral("Les commandes de votre atelier, au quotidien."),
                                          QStringLiteral("Ajoutez, suivez et exportez les commandes de l'atelier."),
                                          QStringLiteral("Prix calculé à partir des matières, des heures et de la remise VIP.")};
    if (index < 0 || index >= titles.size()) return;
    if (m_pages->currentIndex() != index) {
        m_pages->setCurrentIndex(index);
        Fx::transitionPage(m_pages->currentWidget());   // la page glisse et apparait
         Fx::cascadeEnfants(m_pages->currentWidget());   // les cartes montent une a une
    }    m_pageTitle->setText(titles[index]);
    m_subtitle->setText(subtitles[index]);
    m_navButtons[index]->setChecked(true);
}

void OrderWindow::showHelp()
{
    QMessageBox::information(this, QStringLiteral("AUREA — Guide"),
                             QStringLiteral("Commandes : ajouter, modifier (double-clic), supprimer, rechercher, trier "
                                            "(menu ou clic sur un en-tête) et exporter la liste en PDF.\n\n"
                                            "Suivi des retards : vert = à temps, orange = à risque ou surcharge de l'atelier, "
                                            "rouge = en retard ou critique (selon le statut, la date de livraison et la charge). "
                                            "Une notification s'affiche pour les livraisons à J-3.\n\n"
                                            "Devis : choisissez le client, les matières et les heures ; la remise VIP "
                                            "est appliquée automatiquement aux clients VIP (module Clients ou historique de commandes). "
                                            "La date de livraison est proposée selon la charge de l'atelier. "
                                            "« Créer la commande » l'enregistre et déduit les matières du stock.\n\n"
                                            "Ctrl+1 à Ctrl+3 : changer de page.\n\nBase active : ")
                                 + m_dbPath);
}

// ------------------------------------------------------------ Commandes
void OrderWindow::applyCommandeFilter()
{
    const QString f = m_cmdFilter->text().trimmed();
    for (int r = 0; r < m_cmdTable->rowCount(); ++r) {
        bool match = f.isEmpty();
        for (int c = 0; c < m_cmdTable->columnCount() && !match; ++c)
            if (m_cmdTable->item(r, c) && m_cmdTable->item(r, c)->text().contains(f, Qt::CaseInsensitive)) match = true;
        m_cmdTable->setRowHidden(r, !match);
    }
}

void OrderWindow::applyCommandeSort()
{
    const int col = m_cmdSort->currentData().toInt();
    const Qt::SortOrder order = m_cmdSortDir->property("desc").toBool() ? Qt::DescendingOrder : Qt::AscendingOrder;
    m_cmdTable->sortByColumn(col, order);
}

void OrderWindow::addCommande()
{
    AtelierOrder c;
    if (!m_clients.isEmpty()) c.setClientId(m_clients.first().id());
    if (!commandeDialog(this, QStringLiteral("Nouvelle commande"), c, m_clients)) return;
    if (insertCommande(c)) refreshAll();
}

void OrderWindow::editCommande()
{
    const int id = selectedId(m_cmdTable);
    if (id < 0) {
        QMessageBox::information(this, QStringLiteral("Commandes"), QStringLiteral("Sélectionnez d'abord une commande."));
        return;
    }
    AtelierOrder c;
    for (const AtelierOrder &x : loadCommandes())
        if (x.id() == id) c = x;
    if (!commandeDialog(this, QStringLiteral("Modifier la commande ") + cmdCode(id), c, m_clients)) return;

    if (!c.modifier()) {
        QMessageBox::warning(this, QStringLiteral("AUREA"), AtelierOrder::derniereErreur());
        return;
    }

    // Oracle (stock matieres) -> Arduino : message pour cette commande
    if (c.statut() == QStringLiteral("En cours") && m_arduino.isConnected()) {
        const StockMessage msg = StockMessage::pourCommande(id);
        m_arduino.write_to_arduino(msg.enLigne());
        qDebug() << "Envoi a l'Arduino :" << msg.enLigne().trimmed();
    }

    refreshAll();
}
void OrderWindow::envoyerAfficheur()
{
    const int id = selectedId(m_cmdTable);
    if (id < 0) {
        QMessageBox::information(this, QStringLiteral("Afficheur"),
                                 QStringLiteral("Sélectionnez d'abord une commande."));
        return;
    }
    if (!m_arduino.isConnected()) {
        QMessageBox::information(this, QStringLiteral("Afficheur"),
                                 QStringLiteral("L'afficheur Arduino n'est pas connecté."));
        return;
    }

    // Oracle (stock matieres) -> Arduino : etat de la commande selectionnee
    const StockMessage msg = StockMessage::pourCommande(id);
    m_arduino.write_to_arduino(msg.enLigne());
    qDebug() << "Envoi a l'Arduino :" << msg.enLigne().trimmed();

    Fx::lueur(qobject_cast<QWidget *>(sender()));   // halo dore sur le bouton clique
}
void OrderWindow::deleteCommande()
{
    const int id = selectedId(m_cmdTable);
    if (id < 0) {
        QMessageBox::information(this, QStringLiteral("Commandes"), QStringLiteral("Sélectionnez d'abord une commande."));
        return;
    }
    if (!askQuestion(this, QStringLiteral("Supprimer"), QStringLiteral("Supprimer la commande %1 ?").arg(cmdCode(id)),
                     QStringLiteral("Supprimer"), QStringLiteral("Annuler"), true))
        return;
    if (!AtelierOrder::supprimer(id)) {
        QMessageBox::warning(this, QStringLiteral("AUREA"), AtelierOrder::derniereErreur());
        return;
    }
    refreshAll();
}

void OrderWindow::exportCommandesPdf()
{
    QString html = QString::fromUtf8(kPdfHead);
    html += QStringLiteral("<h2 style=\"color:#8a6d2b; margin-bottom:0;\">Liste des commandes</h2>"
                           "<p style=\"color:#777;\">Édité le %1</p>"
                           "<table width=\"100%\" cellspacing=\"0\" cellpadding=\"5\" style=\"font-size:8.5pt;\">")
                .arg(QDate::currentDate().toString(QStringLiteral("dd/MM/yyyy")));
    html += QString::fromUtf8(kPdfHeaderRow);
    const int cols = m_cmdTable->columnCount();
    for (int c = 0; c < cols; ++c)
        html += QStringLiteral("<th align=\"left\">") + m_cmdTable->horizontalHeaderItem(c)->text().toHtmlEscaped() + QStringLiteral("</th>");
    html += QStringLiteral("</tr>");

    int count = 0;
    double total = 0, acomptes = 0;
    for (int r = 0; r < m_cmdTable->rowCount(); ++r) {
        if (m_cmdTable->isRowHidden(r)) continue;
        ++count;
        total += m_cmdTable->item(r, 4)->data(Qt::UserRole + 1).toDouble();
        acomptes += m_cmdTable->item(r, 5)->data(Qt::UserRole + 1).toDouble();
        html += QStringLiteral("<tr>");
        for (int c = 0; c < cols; ++c) {
            QString cell = m_cmdTable->item(r, c)->text().toHtmlEscaped();
            if (c == 8)
                cell = QStringLiteral("<b><font color=\"%1\">%2</font></b>")
                           .arg(m_cmdTable->item(r, c)->foreground().color().darker(150).name(), cell);
            html += QStringLiteral("<td style=\"border-bottom:1px solid #ddd;\">") + cell + QStringLiteral("</td>");
        }
        html += QStringLiteral("</tr>");
    }
    html += QStringLiteral("</table>");
    html += QStringLiteral("<p><b>%1 commande(s)</b> — Montant total : <b>%2</b> — Acomptes : %3 — Reste à encaisser : %4</p>")
                .arg(count).arg(fmtMoney(total), fmtMoney(acomptes), fmtMoney(total - acomptes));
    html += QStringLiteral("</body></html>");

    exportHtmlToPdf(this, html, QStringLiteral("AUREA_commandes_%1.pdf").arg(QDate::currentDate().toString(QStringLiteral("yyyyMMdd"))), true);
}

// ------------------------------------------------------------ Devis automatique
// Métier 2 : statut VIP (saisi ou automatique) + cumul des commandes du client
void OrderWindow::onDevisClientChanged()
{
    const int id = m_dvClient->currentData().toInt();
    const bool vip = isVip(id);
    m_dvLastVip = vip ? 1 : 0;
    const QString cumul = fmtMoneyAuto(AtelierClient::cumul(id));
    m_dvVipLabel->setText(vip ? QStringLiteral("★ Client VIP · %1 cumulés").arg(cumul)
                              : QStringLiteral("Client standard · %1 cumulés").arg(cumul));
    m_dvRemise->setValue(vip ? kRemiseVip : 0.0);
    updateDevis();
}

void OrderWindow::addDevisLine()
{
    const int id = m_dvMatiere->currentData().toInt();
    if (id <= 0) return;
    for (const AtelierMaterial &m : loadMatieres()) {
        if (m.id() != id) continue;
        for (QuoteLine &l : m_dvLines)
            if (l.matiereId() == id) {
                l.setQte(l.qte() + m_dvQte->value());
                updateDevis();
                return;
            }
        m_dvLines.push_back(QuoteLine(m.id(), m.nom(), m_dvQte->value(), m.prix()));
        break;
    }
    updateDevis();
}

void OrderWindow::removeDevisLine()
{
    const int r = m_dvTable->currentRow();
    if (r < 0 || r >= m_dvLines.size()) return;
    m_dvLines.removeAt(r);
    updateDevis();
}

void OrderWindow::updateDevis()
{
    if (!m_dvTable) return;
    double mat = 0;
    m_dvTable->setRowCount(0);
    for (const QuoteLine &l : m_dvLines) {
        const int r = m_dvTable->rowCount();
        m_dvTable->insertRow(r);
        setCell(m_dvTable, r, 0, l.nom());
        setCell(m_dvTable, r, 1, QString::number(l.qte(), 'f', 1));
        setCell(m_dvTable, r, 2, fmtMoney(l.prix()));
        setCell(m_dvTable, r, 3, fmtMoney(l.qte() * l.prix()));
        mat += l.qte() * l.prix();
    }
    const double mo = m_dvHeures->value() * m_dvTaux->value();
    const double sub = mat + mo;
    const double rem = sub * m_dvRemise->value() / 100.0;

    m_dvMat->setText(fmtMoney(mat));
    m_dvMO->setText(fmtMoney(mo));
    m_dvSub->setText(fmtMoney(sub));
    m_dvRem->setText(QStringLiteral("- ") + fmtMoney(rem));
    m_dvTotal->setText(fmtMoney(sub - rem));

    if (m_dvLivraison)
        m_dvLivraison->setText(QStringLiteral("Livraison estimée : ")
                               + AtelierOrder::dateLivraisonSuggeree(m_dvHeures->value()).toString(QStringLiteral("dd/MM/yyyy")));
}

void OrderWindow::exportDevisPdf()
{
    if (m_dvLines.isEmpty() && m_dvHeures->value() <= 0) {
        QMessageBox::information(this, QStringLiteral("Devis"), QStringLiteral("Ajoutez des matières ou des heures de travail."));
        return;
    }
    double mat = 0;
    for (const QuoteLine &l : m_dvLines) mat += l.qte() * l.prix();
    const double mo = m_dvHeures->value() * m_dvTaux->value();
    const double sub = mat + mo;
    const double rem = sub * m_dvRemise->value() / 100.0;
    const double total = sub - rem;

    const QDateTime now = QDateTime::currentDateTime();
    const QString num = QStringLiteral("DEV-") + now.toString(QStringLiteral("yyyyMMdd-HHmm"));
    const QString client = m_dvClient->currentText().toHtmlEscaped();
    const QString modele = m_dvModele->text().trimmed().isEmpty() ? QStringLiteral("—") : m_dvModele->text().trimmed().toHtmlEscaped();

    const QString cell = QStringLiteral("<td style=\"border-bottom:1px solid #ddd;\">");
    const QString cellR = QStringLiteral("<td align=\"right\" style=\"border-bottom:1px solid #ddd;\">");

    QString html = QString::fromUtf8(kPdfHead);
    html += QStringLiteral("<table width=\"100%\"><tr><td><h1 style=\"color:#8a6d2b; margin:0;\">DEVIS</h1></td>"
                           "<td align=\"right\">N° <b>%1</b><br>Date : %2<br>Validité : 30 jours</td></tr></table><hr>")
                .arg(num, now.toString(QStringLiteral("dd/MM/yyyy")));
    html += QStringLiteral("<p><b>Client :</b> %1<br><b>Modèle :</b> %2<br><b>Livraison estimée :</b> %3</p>")
                .arg(client, modele,
                     AtelierOrder::dateLivraisonSuggeree(m_dvHeures->value()).toString(QStringLiteral("dd/MM/yyyy")));

    html += QStringLiteral("<table width=\"100%\" cellspacing=\"0\" cellpadding=\"6\">");
    html += QString::fromUtf8(kPdfHeaderRow);
    html += QStringLiteral("<th align=\"left\">Désignation</th><th align=\"right\">Quantité</th>"
                           "<th align=\"right\">Prix unitaire</th><th align=\"right\">Total</th></tr>");
    for (const QuoteLine &l : m_dvLines)
        html += QStringLiteral("<tr>") + cell + l.nom().toHtmlEscaped() + QStringLiteral("</td>")
                + cellR + QString::number(l.qte(), 'f', 1) + QStringLiteral("</td>")
                + cellR + fmtMoney(l.prix()) + QStringLiteral("</td>")
                + cellR + fmtMoney(l.qte() * l.prix()) + QStringLiteral("</td></tr>");
    html += QStringLiteral("<tr>") + cell + QStringLiteral("Main-d'œuvre</td>")
            + cellR + QString::number(m_dvHeures->value(), 'f', 1) + QStringLiteral(" h</td>")
            + cellR + fmtMoney(m_dvTaux->value()) + QStringLiteral(" / h</td>")
            + cellR + fmtMoney(mo) + QStringLiteral("</td></tr></table>");

    html += QStringLiteral("<br><table align=\"right\" cellspacing=\"0\" cellpadding=\"5\">");
    html += QStringLiteral("<tr><td>Matières</td><td align=\"right\">") + fmtMoney(mat) + QStringLiteral("</td></tr>");
    html += QStringLiteral("<tr><td>Main-d'œuvre</td><td align=\"right\">") + fmtMoney(mo) + QStringLiteral("</td></tr>");
    html += QStringLiteral("<tr><td>Sous-total</td><td align=\"right\">") + fmtMoney(sub) + QStringLiteral("</td></tr>");
    if (m_dvRemise->value() > 0)
        html += QStringLiteral("<tr><td>Remise VIP (%1 %)</td><td align=\"right\">- %2</td></tr>")
                    .arg(m_dvRemise->value(), 0, 'f', 1).arg(fmtMoney(rem));
    html += QStringLiteral("<tr bgcolor=\"#e5d5a1\"><td><b>TOTAL NET</b></td><td align=\"right\"><b style=\"font-size:13pt;\">")
            + fmtMoney(total) + QStringLiteral("</b></td></tr></table>");
    html += QStringLiteral("<p style=\"clear:both;\"></p><br><br><p style=\"color:#777; font-size:8.5pt;\">"
                           "Devis établi automatiquement à partir du prix des matières, des heures de travail et de la remise client.</p>");
    html += QStringLiteral("</body></html>");

    exportHtmlToPdf(this, html, num + QStringLiteral(".pdf"), false);
}

void OrderWindow::createCommandeFromDevis()
{
    if (m_dvLines.isEmpty() && m_dvHeures->value() <= 0) {
        QMessageBox::information(this, QStringLiteral("Devis"), QStringLiteral("Ajoutez des matières ou des heures de travail."));
        return;
    }
    double mat = 0;
    for (const QuoteLine &l : m_dvLines) mat += l.qte() * l.prix();
    const double sub = mat + m_dvHeures->value() * m_dvTaux->value();
    const double total = sub - sub * m_dvRemise->value() / 100.0;

    AtelierOrder c;
    c.setClientId(m_dvClient->currentData().toInt());
    c.setModele(m_dvModele->text().trimmed());
    c.setMontant(std::round(total * 100) / 100.0);
    c.setAcompte(std::round(total * 30) / 100.0);                                  // acompte = 30 %
    c.setLivraison(AtelierOrder::dateLivraisonSuggeree(m_dvHeures->value()));      // date selon la charge
    if (!commandeDialog(this, QStringLiteral("Nouvelle commande depuis le devis"), c, m_clients)) return;

    if (!insertCommande(c)) return;
    deduireStock();      // décrémente le stock + alerte de seuil
    m_dvLines.clear();
    refreshAll();
    setPage(1);
}