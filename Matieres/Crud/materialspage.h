#pragma once
#include "arduino.h"
#include "materialrepository.h"
#include "modulepage.h"
#include <QHash>
#include <QImage>
#include <QSet>
#include <functional>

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
    void setActive(bool active) override;

private:
    Ui::MaterialsPage *ui;
    MaterialRepository repo;
    QVector<Material> materials;
    QSet<int> lowIds;
    int editingId = 0, editingVersion = 0;
    QImage currentQr;
    QString currentQrText;
    void refresh();
    void showMetrics();
    void updateInventory();
    void updateStats();
    void updateLot();
    void selectQrLot(int id);
    int selectedId(QTableWidget *table) const;
    QVector<Material> filteredMaterials() const;
    void edit(int id = 0);
    void save();
    void removeSelected();
    void changeStock(int id, bool receiptOnly = false);
    void purchaseOrder();
    Arduino A;
    QByteArray arduinoData;
    QTimer *arduinoTimer;
    BornePage *borne;
    QrAnimation *qrAnimation;
    ChartAnimation *chart;
    FormAnimation *form;
    OrderAnimation *orderGuide;
    QHash<int, double> ordered;
    void showOrderStep();
    void orderReady(const QString &path, const QString &text);
    void connectActions();
    void connectBoard();
    void showPage(int index);
    static void count(QLabel *label, double value, const std::function<QString(double)> &format);
    void buildForm();
    void enterPage(int index);
    void previewForm();
    void setArduinoState(bool on, const QString &text);
    void connectArduino();
    void readArduino();
    QByteArray arduinoAnswer(const QString &message);
    void orderAll();
    void showAlert(const QVector<Material> &list);
    void scanCode(const QString &code);
    void scanImage();
    void consume();
    void exportInventory();
    void exportStats();
    void saveQr();
    void printLabel();
    QString pdfPath(const QString &suggestion);
    void notify(const QString &message);
    void failure(const QString &message);
};
