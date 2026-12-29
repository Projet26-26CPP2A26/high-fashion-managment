#include "materialspage.h"
#include "CardAnimation.h"
#include "ChartAnimation.h"
#include "FormAnimation.h"
#include "OrderAnimation.h"
#include "QrAnimation.h"
#include "TableAnimation.h"
#include "UiAnimations.h"
#include "badgelink.h"
#include "bornepage.h"
#include "dialogskin.h"
#include "materialui.h"
#include "stockreports.h"
#include "ui_materialspage.h"
#include <QDesktopServices>
#include <QShortcut>
#include <QTableWidget>
#include <QTimer>
#include <QUrl>
#include <QVariantAnimation>
#include <algorithm>
#include <cmath>

MaterialsPage::MaterialsPage(QWidget *parent)
    : ModulePage(
          {
              Section("Matières", "Matières premières", "Tissus, fils et fournitures de l'atelier.", Icons::Scissors),
              Section("Ajouter", "Fiche matière", "Créez ou modifiez une matière et son lot.", Icons::Document),
              Section("À commander", "Réapprovisionnement", "Anticipez les ruptures et préparez les achats.",
                      Icons::Alert),
              Section("Lots && QR", "Lots & QR codes", "Identifiez vos lots et suivez leur utilisation.",
                      Icons::Search),
              Section("Statistiques", "Statistiques du stock", "Valeur et besoins de votre stock par type.",
                      Icons::Chart),
              Section("Borne Arduino", "Borne Arduino", "Consultez et mettez à jour le stock depuis la borne.",
                      Icons::Assign),
          },
          parent),
      ui(new Ui::MaterialsPage)
{
    ui->setupUi(this);
    chart = new ChartAnimation(ui->chartLabel);
    borne = new BornePage;
    borne->ask = [this](const QString &message) { return arduinoAnswer(message); };
    ui->pages->addWidget(borne);
    qrAnimation = new QrAnimation(ui->qrImage);
    const QList<QLabel *> cardLabels = {ui->referencesIcon, ui->alertsIcon, ui->valueIcon, ui->suppliersIcon};
    const QList<Icons::Kind> cardIcons = {Icons::Grid, Icons::Alert, Icons::Chart, Icons::People};
    for (int i = 0; i < cardLabels.size(); ++i)
        cardLabels[i]->setPixmap(Icons::pixmap(cardIcons[i], QColor("#c9b27c"), 18));
    ui->chartLabel->setSizePolicy(QSizePolicy::Ignored, QSizePolicy::Expanding);
    ui->qrImage->setSizePolicy(QSizePolicy::Ignored, QSizePolicy::Preferred);
    ui->nameEdit->setMaxLength(120);
    ui->supplierEdit->setMaxLength(120);
    ui->colorEdit->setMaxLength(60);
    ui->lotEdit->setMaxLength(80);
    connectActions();
    connectBoard();
    for (QTableWidget *table : findChildren<QTableWidget *>())
        new TableAnimation(table);
    for (QFrame *card : {ui->referencesCard, ui->alertsCard, ui->valueCard, ui->suppliersCard})
        new CardGlow(card);
    buildForm();
    orderGuide = new OrderAnimation;
    ui->alertIntroLayout->addWidget(orderGuide);
    refresh();
    showPage(0);
    suivre({"matieres"}, [this] { refresh(); });
}

MaterialsPage::~MaterialsPage()
{
    A.getserial()->disconnect(this);
    A.getsimulator()->disconnect(this);
    delete ui;
}

void MaterialsPage::connectActions()
{
    StockUi::configure(ui->materialsTable, {174, 84, 84, 60, 56, 60, 94, 158, 105, 115});
    StockUi::configure(ui->alertsTable, {200, 190, 75, 75, 75, 80, 120, 120});
    StockUi::configure(ui->statsTable, {250, 180, 180, 200});
    connect(ui->newMaterialButton, &QPushButton::clicked, this, [this] { edit(); });
    connect(ui->searchEdit, &QLineEdit::textChanged, this, [this] { updateInventory(); });
    connect(ui->typeFilter, &QComboBox::currentIndexChanged, this, [this] { updateInventory(); });
    connect(ui->stockFilter, &QComboBox::currentIndexChanged, this, [this] { updateInventory(); });
    connect(ui->sortCombo, &QComboBox::currentIndexChanged, this, [this] { updateInventory(); });
    connect(ui->editButton, &QPushButton::clicked, this, [this] {
        const auto id = selectedId(ui->materialsTable);
        if (id)
            edit(id);
    });
    connect(ui->materialsTable, &QTableWidget::cellDoubleClicked, this, [this] {
        const auto id = selectedId(ui->materialsTable);
        if (id)
            edit(id);
    });
    connect(ui->deleteButton, &QPushButton::clicked, this, &MaterialsPage::removeSelected);
    connect(ui->stockButton, &QPushButton::clicked, this, [this] { changeStock(selectedId(ui->materialsTable)); });
    connect(ui->openQrButton, &QPushButton::clicked, this, [this] {
        const auto id = selectedId(ui->materialsTable);
        if (id) {
            selectQrLot(id);
            showPage(3);
        }
    });
    connect(ui->materialsTable, &QTableWidget::itemSelectionChanged, this, [this] {
        const int id = selectedId(ui->materialsTable);
        const bool enabled = id != 0;
        for (auto *b : {ui->editButton, ui->deleteButton, ui->stockButton, ui->openQrButton})
            b->setEnabled(enabled);
        const Material m = repo.findMaterial(id);
        ui->selectionLabel->setText(m.id() ? QStringLiteral("ID %1 · Lot %2").arg(m.id()).arg(m.lot())
                                           : QStringLiteral("Sélectionnez une matière pour agir."));
    });
    connect(ui->saveButton, &QPushButton::clicked, this, &MaterialsPage::save);
    connect(ui->cancelButton, &QPushButton::clicked, this, [this] { showPage(0); });
    connect(ui->exportButton, &QPushButton::clicked, this, &MaterialsPage::exportInventory);
    connect(ui->purchaseOrderButton, &QPushButton::clicked, this, &MaterialsPage::purchaseOrder);
    connect(ui->orderAllButton, &QPushButton::clicked, this, &MaterialsPage::orderAll);
    connect(ui->receiveButton, &QPushButton::clicked, this, [this] { changeStock(selectedId(ui->alertsTable), true); });
    connect(ui->alertsTable, &QTableWidget::itemSelectionChanged, this, [this] {
        const Material m = repo.findMaterial(selectedId(ui->alertsTable));
        const bool enabled = m.id() != 0;
        ui->purchaseOrderButton->setEnabled(enabled);
        ui->receiveButton->setEnabled(enabled);
        ui->reorderQuantity->setEnabled(enabled);
        ui->reorderQuantity->setDecimals(
            (m.unit() == QStringLiteral("pièce") || m.unit() == QStringLiteral("bobine")) ? 0 : 2);
        ui->reorderQuantity->setSuffix(enabled ? " " + m.unit() : QString());
        ui->reorderQuantity->setValue(ordered.value(m.id(), m.toOrder()));
        showOrderStep();
    });
    connect(ui->reorderQuantity, &QDoubleSpinBox::valueChanged, this, &MaterialsPage::showOrderStep);
    connect(ui->lotCombo, &QComboBox::currentIndexChanged, this, [this] { updateLot(); });
    connect(ui->refreshQrButton, &QPushButton::clicked, this, [this] { updateLot(); });
    connect(ui->openPhonePageButton, &QPushButton::clicked, this, [this] {
        if (!currentQrText.isEmpty())
            QDesktopServices::openUrl(QUrl(currentQrText));
    });
    connect(ui->findLotButton, &QPushButton::clicked, this, [this] { scanCode(ui->scanEdit->text()); });
    connect(ui->scanEdit, &QLineEdit::returnPressed, this, [this] { scanCode(ui->scanEdit->text()); });
    connect(ui->scanImageButton, &QPushButton::clicked, this, &MaterialsPage::scanImage);
    connect(ui->consumeButton, &QPushButton::clicked, this, &MaterialsPage::consume);
    connect(ui->saveQrButton, &QPushButton::clicked, this, &MaterialsPage::saveQr);
    connect(ui->printLabelButton, &QPushButton::clicked, this, &MaterialsPage::printLabel);
    connect(ui->statsPdfButton, &QPushButton::clicked, this, &MaterialsPage::exportStats);
    connect(new QShortcut(QKeySequence::New, this), &QShortcut::activated, this, [this] { edit(); });
    connect(new QShortcut(QKeySequence::Find, this), &QShortcut::activated, this, [this] {
        showPage(0);
        ui->searchEdit->setFocus();
    });
    connect(new QShortcut(QKeySequence::Save, this), &QShortcut::activated, this, [this] {
        if (ui->pages->currentIndex() == 1)
            save();
    });
}

void MaterialsPage::connectBoard()
{
    connect(A.getserial(), &QSerialPort::readyRead, this, &MaterialsPage::readArduino);
    connect(A.getserial(), &QSerialPort::errorOccurred, this, [this](QSerialPort::SerialPortError e) {
        if (e == QSerialPort::ResourceError)
            QTimer::singleShot(0, this, [this] {
                A.close_arduino();
                connectArduino();
            });
    });
    connect(A.getsimulator(), &QTcpSocket::readyRead, this, &MaterialsPage::readArduino);
    connect(A.getsimulator(), &QTcpSocket::connected, this, [this] {
        arduinoData.clear();
        setArduinoState(true, QStringLiteral("Arduino simulé connecté (Wokwi)"));
    });
    connect(A.getsimulator(), &QTcpSocket::disconnected, this, [this] {
        arduinoData.clear();
        setArduinoState(false, QStringLiteral("Arduino non connecté"));
    });
    arduinoTimer = new QTimer(this);
    connect(arduinoTimer, &QTimer::timeout, this, &MaterialsPage::connectArduino);
}

void MaterialsPage::openSection(int index)
{
    if (index == 1)
        edit();
    else
        showPage(index);
}

void MaterialsPage::search(const QString &text)
{
    ui->searchEdit->setText(text);
    if (!text.trimmed().isEmpty() && current() != 0)
        showPage(0);
}

QString MaterialsPage::searchHint() const
{
    return "Rechercher une matière…";
}

QString MaterialsPage::help() const
{
    return "Matières : ajouter, modifier, supprimer, filtrer, trier, entrée / sortie de stock et export PDF.\n\n"
           "À commander : choisissez une ligne, créez le bon de commande PDF, puis « Marchandise reçue » à "
           "l'arrivée.\n\n"
           "Lots & QR : scannez le code avec le téléphone pour afficher la fiche du lot. Recréez-le après une "
           "modification du stock.\n\n"
           "Borne Arduino : ID, puis A pour une entrée, B pour une sortie, C pour consulter.\n\n"
           "Ctrl+N : nouvelle matière. Ctrl+F : rechercher. Ctrl+S : enregistrer.";
}

void MaterialsPage::setActive(bool active)
{
    if (active) {
        refresh();
        connectArduino();
        arduinoTimer->start(3000);
    } else {
        arduinoTimer->stop();
        A.close_arduino();
        setArduinoState(false, "Arduino non connecté");
        BadgeLink::instance().pause(false);
    }
}

void MaterialsPage::setArduinoState(bool on, const QString &text)
{
    borne->setLink(on, text);
}

void MaterialsPage::notify(const QString &message)
{
    Fx::toast(this, message);
}

void MaterialsPage::failure(const QString &message)
{
    DialogSkin::warn(this, "AUREA", message);
}

void MaterialsPage::showPage(int index)
{
    Fx::switchPage(ui->pages, index);
    ui->metricsRow->setVisible(index == 0 || index == 2);
    announce(index);
    QTimer::singleShot(0, this, [this, index] {
        if (ui->pages->currentIndex() != index)
            return;
        if (index == 4)
            updateStats();
        enterPage(index);
    });
}

void MaterialsPage::count(QLabel *label, double value, const std::function<QString(double)> &format)
{
    const double from = label->property("shown").toDouble();
    label->setProperty("shown", value);
    auto *animation = new QVariantAnimation(label);
    animation->setDuration(700);
    animation->setStartValue(from);
    animation->setEndValue(value);
    animation->setEasingCurve(QEasingCurve::OutCubic);
    connect(animation, &QVariantAnimation::valueChanged, label,
            [label, format](const QVariant &v) { label->setText(format(v.toDouble())); });
    animation->start(QAbstractAnimation::DeleteWhenStopped);
}

void MaterialsPage::buildForm()
{
    form = new FormAnimation;
    ui->formCardLayout->insertWidget(ui->formCardLayout->indexOf(ui->validationLabel), form);
    const auto text = [](QLineEdit *e) { return [e] { return !e->text().trimmed().isEmpty(); }; };
    const auto value = [](QDoubleSpinBox *s) { return [s] { return s->value() > 0; }; };
    QVector<FieldGlow *> fields;
    for (QLineEdit *e : {ui->nameEdit, ui->lotEdit, ui->colorEdit, ui->supplierEdit}) {
        fields.append(new FieldGlow(e, text(e)));
        connect(e, &QLineEdit::textChanged, this, &MaterialsPage::previewForm);
    }
    for (QDoubleSpinBox *s : {ui->quantityEdit, ui->minimumEdit, ui->priceEdit}) {
        fields.append(new FieldGlow(s, value(s)));
        connect(s, &QDoubleSpinBox::valueChanged, this, &MaterialsPage::previewForm);
    }
    for (QComboBox *c : {ui->typeEdit, ui->unitEdit}) {
        fields.append(new FieldGlow(c, [c] { return !c->currentText().isEmpty(); }));
        connect(c, &QComboBox::currentTextChanged, this, &MaterialsPage::previewForm);
    }
    form->setFields(fields);
    previewForm();
}

void MaterialsPage::previewForm()
{
    Material material;
    material.setName(ui->nameEdit->text());
    material.setType(ui->typeEdit->currentText());
    material.setColor(ui->colorEdit->text());
    material.setSupplier(ui->supplierEdit->text());
    material.setLot(ui->lotEdit->text());
    material.setUnit(ui->unitEdit->currentText());
    material.setQuantity(ui->quantityEdit->value());
    material.setMinimum(ui->minimumEdit->value());
    material.setPrice(ui->priceEdit->value());
    form->show(material);
}

void MaterialsPage::enterPage(int index)
{
    if (!isVisible())
        return;
    QList<QWidget *> blocks;
    if (index == 0 || index == 2) {
        blocks = {ui->referencesCard, ui->alertsCard, ui->valueCard, ui->suppliersCard};
        for (QLabel *label : {ui->referencesValue, ui->alertsValue, ui->suppliersValue, ui->valueValue})
            label->setProperty("shown", 0.0);
    }
    if (index == 0)
        blocks += {ui->filtersRow, ui->inventoryActions};
    if (index == 1)
        blocks = {ui->identityRow, ui->descriptionRow, ui->quantityRow, form, ui->formActions};
    if (index == 2)
        blocks += {ui->alertIntro};
    for (int i = 0; i < blocks.size(); ++i)
        PopIn::play(blocks[i], 70 * i);
    if (index == 0)
        if (auto *t = dynamic_cast<TableAnimation *>(ui->materialsTable->itemDelegate()))
            t->replay();
    if (index == 2)
        if (auto *t = dynamic_cast<TableAnimation *>(ui->alertsTable->itemDelegate()))
            t->replay();
    if (index == 0 || index == 2)
        QTimer::singleShot(260, this, [this] { showMetrics(); });
}

void MaterialsPage::showMetrics()
{
    int low = 0;
    double value = 0;
    QSet<QString> suppliers;
    for (const auto &m : materials) {
        low += m.low();
        value += m.quantity() * m.price();
        suppliers.insert(m.supplier().toCaseFolded());
    }
    const auto whole = [](double v) { return QString::number(std::lround(v)); };
    count(ui->referencesValue, materials.size(), whole);
    count(ui->alertsValue, low, whole);
    count(ui->valueValue, value, [](double v) { return StockReports::money(v); });
    count(ui->suppliersValue, suppliers.size(), whole);
}

void MaterialsPage::refresh()
{
    materials = repo.loadMaterials();
    if (!repo.error().isEmpty()) {
        failure(repo.error());
        return;
    }
    int low = 0;
    for (const auto &m : materials)
        low += m.low();
    showMetrics();
    borne->setMaterials(materials);
    updateInventory();
    QVector<Material> lowList, newLow;
    QSet<int> ids;
    for (const auto &m : materials)
        if (m.low()) {
            lowList.append(m);
            ids.insert(m.id());
            if (!lowIds.contains(m.id()))
                newLow.append(m);
        }
    lowIds = ids;
    emit sectionCounted(2, low);
    std::stable_sort(lowList.begin(), lowList.end(), [](const Material &a, const Material &b) {
        return a.quantity() / a.minimum() < b.quantity() / b.minimum();
    });
    const int keptAlert = selectedId(ui->alertsTable);
    ui->alertsTable->setRowCount(0);
    for (const auto &m : lowList) {
        const int row = ui->alertsTable->rowCount();
        ui->alertsTable->insertRow(row);
        const QStringList vals = {m.name(),
                                  m.supplier(),
                                  StockReports::quantity(m.quantity()),
                                  StockReports::quantity(m.minimum()),
                                  m.unit(),
                                  StockReports::quantity(m.minimum() - m.quantity()),
                                  m.lot(),
                                  ordered.contains(m.id()) ? QStringLiteral("Commandé") : StockUi::state(m)};
        for (int c = 0; c < vals.size(); ++c)
            ui->alertsTable->setItem(row, c, StockUi::cell(vals[c], m.id()));
        ui->alertsTable->item(row, 0)->setForeground(QColor(m.quantity() == 0 ? "#e8a9b0" : "#e2cf9f"));
    }
    const bool haveAlerts = ui->alertsTable->rowCount() > 0;
    ui->purchaseOrderButton->setEnabled(haveAlerts);
    ui->orderAllButton->setEnabled(haveAlerts);
    ui->receiveButton->setEnabled(haveAlerts);
    ui->reorderQuantity->setEnabled(haveAlerts);
    if (haveAlerts) {
        int row = 0;
        for (int i = 0; i < ui->alertsTable->rowCount(); ++i)
            if (ui->alertsTable->item(i, 0)->data(Qt::UserRole).toInt() == keptAlert)
                row = i;
        ui->alertsTable->selectRow(row);
    }
    showOrderStep();
    const int lotId = ui->lotCombo->currentData().toInt();
    ui->lotCombo->blockSignals(true);
    ui->lotCombo->clear();
    for (const auto &m : materials)
        ui->lotCombo->addItem(m.lot() + QStringLiteral(" — ") + m.name(), m.id());
    if (materials.isEmpty())
        ui->lotCombo->addItem(QStringLiteral("Aucun lot enregistré"), 0);
    int position = ui->lotCombo->findData(lotId);
    ui->lotCombo->setCurrentIndex(position >= 0 ? position : 0);
    ui->lotCombo->blockSignals(false);
    updateLot();
    updateStats();
    if (!newLow.isEmpty())
        QTimer::singleShot(600, this, [this, newLow] { showAlert(newLow); });
}
