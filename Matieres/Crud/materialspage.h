#pragma once
#include "arduino.h"
#include "materialrepository.h"
#include "modulepage.h"
#include <QHash>
#include <QImage>
#include <QSet>

namespace Ui {
class MaterialsPage;
}
class BornePage;
class ChartAnimation;
class FormAnimation;
class OrderAnimation;
class QLabel;
class QTableWidget;
class QTimer;
class QrAnimation;

class MaterialsPage : public ModulePage {
    Q_OBJECT
public:
    explicit MaterialsPage(QWidget *parent = nullptr);
    ~MaterialsPage() override;
    void openSection(int index) override;
    void search(const QString &text) override;
    QString searchHint() const override;
    QString help() const override;
    void refreshData() override;
    void setActive(bool active) override;

private slots:
    void updateInventory();
    void editSelected();
    void materialSelected();
    void openSelectedQr();
    void save();
    void saveShortcut();
    void removeSelected();
    void goToSearch();
    void previewForm();

    void alertSelected();
    void showOrderStep();
    void purchaseOrder();
    void orderAll();

    void updateLot();
    void openPhonePage();
    void scanImage();
    void consume();
    void saveQr();
    void printLabel();

    void exportInventory();
    void exportStats();
    void updateStats();
    void showMetrics();

    void connectArduino();
    void readArduino();
    void arduinoError(QSerialPort::SerialPortError error);
    void arduinoUnplugged();
    void simulatorConnected();
    void simulatorDisconnected();
    void answerBorne(const QString &message);

private:
    void buildTables();
    void buildArduino();
    void buildAnimations();
    void buildForm();
    void connectInventory();
    void connectOrders();
    void connectQr();
    void connectShortcuts();

    void refresh();
    void refreshAlerts();
    void showPage(int index);
    void enterPage(int index);
    void edit(int id = 0);
    void changeStock(int id, bool receiptOnly = false);
    void selectQrLot(int id);
    void scanCode(const QString &code);
    void orderReady(const QString &path, const QString &text);
    void showAlert(const QVector<Material> &list);
    void setArduinoState(bool on, const QString &text);
    void notify(const QString &message);
    void failure(const QString &message);
    int selectedId(QTableWidget *table) const;
    QVector<Material> filteredMaterials() const;
    QString pdfPath(const QString &suggestion);
    QByteArray lcdLine(const QString &text) const;
    QByteArray arduinoAnswer(const QString &message);
    static void count(QLabel *label, double value, bool money);

    Ui::MaterialsPage *ui;
    MaterialRepository repo;
    QVector<Material> materials;
    QSet<int> lowIds;
    QHash<int, double> ordered;
    QImage currentQr;
    QString currentQrText;
    int editingId = 0;

    Arduino A;
    QByteArray arduinoData;
    QTimer *arduinoTimer;
    BornePage *borne;

    QrAnimation *qrAnimation;
    ChartAnimation *chart;
    FormAnimation *form;
    OrderAnimation *orderGuide;
};
