#pragma once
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
    void on_btnRappel_clicked();
    void on_btnAjouterCommande_clicked();
    void on_btnRelance_clicked();

private:
    static QString fr(const QString &iso);
    static void fillRow(QTableWidget *t, int row, int id, const QStringList &values);
    static void setupTable(QTableWidget *t, const QStringList &headers);
    static void styleChart(QChart *chart, const QString &title);

    void setupIcons();
    void setupTables();
    void setupCombos();
    void reloadClientCombos();
    void refreshClients();
    void refreshMesures();
    void refreshFidelite();
    void buildCharts();
    void showPage(int index);
    void startAdd();
    bool startEdit(int id);
    int currentId(QTableWidget *t) const;
    void openMail(const QString &to, const QString &subject, const QString &body);

    static const QColor Gold, Grey, Text;
    Ui::ClientsPage *ui;
    int m_editId = -1;
};
