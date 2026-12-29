#pragma once
#include "arduino.h"
#include "modulepage.h"
#include "order.h"
#include "releveenv.h"
#include <QDateTime>
#include <QSystemTrayIcon>

class QComboBox;
class QDoubleSpinBox;
class QLabel;
class QLineEdit;
class QPushButton;
class QStackedWidget;
class QTableWidget;
class QTimer;
class RevenueChart;
class StatusChart;

class OrdersPage : public ModulePage {
    Q_OBJECT
public:
    explicit OrdersPage(QWidget *parent = nullptr);
    void openSection(int index) override;
    void search(const QString &text) override;
    QString searchHint() const override;
    QString help() const override;
    void refreshData() override;
    void setActive(bool active) override;

private:
    QWidget *buildDashboardPage();
    QWidget *buildCommandesPage();
    QWidget *buildDevisPage();
    void showPage(int index);

    void refreshAll();
    void refreshDashboard();
    void refreshCommandes();
    void refreshEnv(bool rechargerCourbe);
    void reloadCombos();

    void addCommande();
    void editCommande();
    void deleteCommande();
    bool insertCommande(AtelierOrder &c);
    void applyCommandeFilter();
    void applyCommandeSort();
    void exportCommandesPdf();
    bool isVip(int clientId) const;
    QString clientLabel(int clientId) const;

    void onDevisClientChanged();
    void addDevisLine();
    void removeDevisLine();
    void updateDevis();
    void exportDevisPdf();
    void createCommandeFromDevis();
    bool stockSuffisant();
    void deduireStock(int commandeId);

    void connectArduino();
    void arduinoTick();
    void updateFooter();
    void envoyerAfficheur();
    void traiterReleve(const QString &payload);
    double valeurTissus() const;
    void verifierAlertes();

    QVector<AtelierClient> m_clients;
    QSet<int> m_vipAuto;
    QStackedWidget *m_pages = nullptr;
    QLabel *m_footer = nullptr;

    QSystemTrayIcon *m_tray = nullptr;
    QLabel *m_envTemp = nullptr, *m_envHum = nullptr, *m_envLum = nullptr;
    QLabel *m_envEtat = nullptr, *m_envValeur = nullptr;
    RevenueChart *m_envChart = nullptr;
    ReleveEnv m_releve;
    bool m_releveValide = false;
    QDateTime m_envLastSave;
    int m_envNiveauPrec = 0;

    QSet<int> m_alertes;

    QLabel *m_statTotal = nullptr, *m_statTotalSub = nullptr;
    QLabel *m_statEnCours = nullptr, *m_statEnCoursSub = nullptr;
    QLabel *m_statLivrees = nullptr, *m_statLivreesSub = nullptr;
    QLabel *m_statCA = nullptr, *m_statCASub = nullptr;
    QPushButton *m_alertBtn = nullptr;
    RevenueChart *m_caChart = nullptr;
    StatusChart *m_statutChart = nullptr;
    QTableWidget *m_dashRetards = nullptr;
    QTableWidget *m_dashRecent = nullptr;

    QString m_cmdFilter;
    QComboBox *m_cmdSort = nullptr;
    QPushButton *m_cmdSortDir = nullptr;
    QTableWidget *m_cmdTable = nullptr;

    QComboBox *m_dvClient = nullptr;
    QLineEdit *m_dvModele = nullptr;
    QDoubleSpinBox *m_dvHeures = nullptr;
    QDoubleSpinBox *m_dvTaux = nullptr;
    QDoubleSpinBox *m_dvRemise = nullptr;
    QComboBox *m_dvMatiere = nullptr;
    QDoubleSpinBox *m_dvQte = nullptr;
    QTableWidget *m_dvTable = nullptr;
    QLabel *m_dvMat = nullptr, *m_dvMO = nullptr, *m_dvSub = nullptr, *m_dvRem = nullptr, *m_dvTotal = nullptr;
    QLabel *m_dvVipLabel = nullptr;
    QLabel *m_dvLivraison = nullptr;
    QVector<QuoteLine> m_dvLines;
    int m_dvLastVip = -1;

    Arduino m_arduino;
    QTimer *m_arduinoTimer = nullptr;
    int m_retards = 0;
    int m_lastSent = -1;
    int m_arduinoWait = 0;
};
