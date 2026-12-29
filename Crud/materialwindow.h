#ifndef MATERIALWINDOW_H
#define MATERIALWINDOW_H

#include "arduino.h"
#include "materialrepository.h"
#include <QHash>
#include <QImage>
#include <QList>
#include <QMainWindow>
#include <QSet>

namespace Ui
{
class MaterialWindow;
}
class BornePage;
class ChartAnimation;
class FormAnimation;
class LinkLight;
class LivingLogo;
class OrderAnimation;
class QLabel;
class QPushButton;
class QrAnimation;
class QTableWidget;
class SpoolAnimation;

class MaterialWindow : public QMainWindow
{
    Q_OBJECT

public:
    explicit MaterialWindow(QWidget *parent = nullptr);
    ~MaterialWindow() override;
    void setPage(int index);
    void playOpening();

protected:
    void resizeEvent(QResizeEvent *event) override;
    void closeEvent(QCloseEvent *event) override;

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
    void showHelp();
    void openingFinished();

    void connectArduino();
    void readArduino();
    void arduinoError(QSerialPort::SerialPortError error);
    void arduinoUnplugged();
    void simulatorConnected();
    void simulatorDisconnected();
    void answerBorne(const QString &message);

private:
    void loadTheme();
    void buildMenu();
    void buildTables();
    void buildArduino();
    void buildAnimations();
    void buildForm();
    void connectInventory();
    void connectOrders();
    void connectQr();
    void connectShortcuts();

    void refresh();
    int refreshAlerts();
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
    QList<QPushButton *> navButtons() const;
    QVector<Material> filteredMaterials() const;
    QString pdfPath(const QString &suggestion);
    QByteArray lcdLine(const QString &text) const;
    QByteArray arduinoAnswer(const QString &message);

    Ui::MaterialWindow *ui;
    MaterialRepository repo;
    QVector<Material> materials;
    QVector<Material> waitingAlerts;
    QSet<int> lowIds;
    QHash<int, double> ordered;
    QImage currentQr;
    QString currentQrText;
    int editingId = 0;
    bool opening = false;
    bool leaving = false;

    Arduino A;
    QByteArray arduinoData;
    QLabel *arduinoLabel;
    LinkLight *arduinoLight;
    BornePage *borne;
    QPushButton *navBorne;

    QrAnimation *qrAnimation;
    ChartAnimation *chart;
    FormAnimation *form;
    OrderAnimation *orderGuide;
    LivingLogo *livingLogo;
    SpoolAnimation *spool;
};

#endif
