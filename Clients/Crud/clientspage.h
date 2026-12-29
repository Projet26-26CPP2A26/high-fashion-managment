#pragma once
#include "arduino.h"
#include "modulepage.h"

class QChart;
class QTableWidget;

namespace Ui {
class ClientsPage;
}

class ClientsPage : public ModulePage {
    Q_OBJECT
public:
    explicit ClientsPage(QWidget *parent = nullptr);
    ~ClientsPage() override;
    void openSection(int index) override;
    void search(const QString &text) override;
    QString searchHint() const override;
    QString help() const override;
    void setActive(bool active) override;

    static QString fr(const QString &iso);
    static QString cm(double valeur);
    static void fillRow(QTableWidget *t, int row, int id, const QStringList &values);
    static void setupTable(QTableWidget *t, const QStringList &headers);
    static void styleChart(QChart *chart, const QString &title);

    static const QColor Gold, Grey, Text;

private slots:
    void on_btnNouveau_clicked();
    void on_btnModifier_clicked();
    void on_btnSupprimer_clicked();
    void on_btnVoirMesures_clicked();
    void on_btnExportPdf_clicked();
    void on_btnEnregistrer_clicked();
    void on_btnAnnuler_clicked();
    void on_btnAjouterMesure_clicked();
    void on_btnTaille_clicked();
    void on_btnEvolution_clicked();
    void on_btnAlerte_clicked();
    void on_btnModifierMesure_clicked();
    void on_btnSupprimerMesure_clicked();
    void on_btnAjouterCommande_clicked();

private:
    void setupIcons();
    void setupTables();
    void setupCombos();
    void reloadClientCombos();
    void refreshClients();
    void refreshMesures(bool garderSaisie = false);
    void refreshFidelite();
    void buildCharts();
    void showPage(int index);
    void startAdd();
    bool startEdit(int id);
    int currentId(QTableWidget *t) const;
    bool connectArduino();

    Ui::ClientsPage *ui;
    Arduino m_arduino;
    int m_editId = -1, m_editVersion = 0;
};
