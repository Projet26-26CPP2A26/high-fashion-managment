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
#include <QShortcut>
#include <QTableWidget>
#include <QTimer>
#include <QVariantAnimation>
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
    qrAnimation = new QrAnimation(ui->qrImage);
    buildTables();
    connectInventory();
    connectOrders();
    connectQr();
    connectShortcuts();
    buildArduino();
    buildAnimations();
    buildForm();
    refresh();
    showPage(0);
}

MaterialsPage::~MaterialsPage()
{
    A.getserial()->disconnect(this);
    A.getsimulator()->disconnect(this);
    delete ui;
}

void MaterialsPage::buildTables()
{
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
    StockUi::configure(ui->materialsTable, {174, 84, 84, 60, 56, 60, 94, 158, 105, 115});
    StockUi::configure(ui->alertsTable, {200, 190, 75, 75, 75, 80, 120, 120});
    StockUi::configure(ui->statsTable, {250, 180, 180, 200});
}

void MaterialsPage::connectInventory()
{
    connect(ui->newMaterialButton, &QPushButton::clicked, this, [this] { edit(); });
    connect(ui->searchEdit, &QLineEdit::textChanged, this, &MaterialsPage::updateInventory);
    connect(ui->typeFilter, &QComboBox::currentIndexChanged, this, &MaterialsPage::updateInventory);
    connect(ui->stockFilter, &QComboBox::currentIndexChanged, this, &MaterialsPage::updateInventory);
    connect(ui->sortCombo, &QComboBox::currentIndexChanged, this, &MaterialsPage::updateInventory);
    connect(ui->editButton, &QPushButton::clicked, this, &MaterialsPage::editSelected);
    connect(ui->materialsTable, &QTableWidget::cellDoubleClicked, this, &MaterialsPage::editSelected);
    connect(ui->deleteButton, &QPushButton::clicked, this, &MaterialsPage::removeSelected);
    connect(ui->stockButton, &QPushButton::clicked, this, [this] { changeStock(selectedId(ui->materialsTable)); });
    connect(ui->openQrButton, &QPushButton::clicked, this, &MaterialsPage::openSelectedQr);
    connect(ui->materialsTable, &QTableWidget::itemSelectionChanged, this, &MaterialsPage::materialSelected);
    connect(ui->saveButton, &QPushButton::clicked, this, &MaterialsPage::save);
    connect(ui->cancelButton, &QPushButton::clicked, this, [this] { showPage(0); });
    connect(ui->exportButton, &QPushButton::clicked, this, &MaterialsPage::exportInventory);
}

void MaterialsPage::connectShortcuts()
{
    connect(ui->statsPdfButton, &QPushButton::clicked, this, &MaterialsPage::exportStats);
    connect(new QShortcut(QKeySequence::New, this), &QShortcut::activated, this, [this] { edit(); });
    connect(new QShortcut(QKeySequence::Find, this), &QShortcut::activated, this, &MaterialsPage::goToSearch);
    connect(new QShortcut(QKeySequence::Save, this), &QShortcut::activated, this, &MaterialsPage::saveShortcut);
}

void MaterialsPage::buildArduino()
{
    borne = new BornePage;
    connect(borne, &BornePage::request, this, &MaterialsPage::answerBorne);
    ui->pages->addWidget(borne);
    connect(A.getserial(), &QSerialPort::readyRead, this, &MaterialsPage::readArduino);
    connect(A.getserial(), &QSerialPort::errorOccurred, this, &MaterialsPage::arduinoError);
    connect(A.getsimulator(), &QTcpSocket::readyRead, this, &MaterialsPage::readArduino);
    connect(A.getsimulator(), &QTcpSocket::connected, this, &MaterialsPage::simulatorConnected);
    connect(A.getsimulator(), &QTcpSocket::disconnected, this, &MaterialsPage::simulatorDisconnected);
    arduinoTimer = new QTimer(this);
    connect(arduinoTimer, &QTimer::timeout, this, &MaterialsPage::connectArduino);
}

void MaterialsPage::buildAnimations()
{
    for (QTableWidget *table : findChildren<QTableWidget *>())
        new TableAnimation(table);
    for (QFrame *card : {ui->referencesCard, ui->alertsCard, ui->valueCard, ui->suppliersCard})
        new CardGlow(card);
    orderGuide = new OrderAnimation;
    ui->alertIntroLayout->addWidget(orderGuide);
}

void MaterialsPage::editSelected()
{
    const auto id = selectedId(ui->materialsTable);
    if (id)
        edit(id);
}

void MaterialsPage::openSelectedQr()
{
    const auto id = selectedId(ui->materialsTable);
    if (id) {
        selectQrLot(id);
        showPage(3);
    }
}

void MaterialsPage::materialSelected()
{
    const int id = selectedId(ui->materialsTable);
    const bool enabled = id != 0;
    for (auto *b : {ui->editButton, ui->deleteButton, ui->stockButton, ui->openQrButton})
        b->setEnabled(enabled);
    const Material m = repo.findMaterial(id);
    ui->selectionLabel->setText(m.id() ? QString("ID %1 · Lot %2").arg(m.id()).arg(m.lot())
                                       : QString("Sélectionnez une matière pour agir."));
}

void MaterialsPage::goToSearch()
{
    showPage(0);
    ui->searchEdit->setFocus();
}

void MaterialsPage::saveShortcut()
{
    if (ui->pages->currentIndex() == 1)
        save();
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

void MaterialsPage::refreshData()
{
    refresh();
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

void MaterialsPage::count(QLabel *label, double value, bool money)
{
    const double from = label->property("shown").toDouble();
    label->setProperty("shown", value);
    auto *animation = new QVariantAnimation(label);
    animation->setDuration(700);
    animation->setStartValue(from);
    animation->setEndValue(value);
    animation->setEasingCurve(QEasingCurve::OutCubic);
    connect(animation, &QVariantAnimation::valueChanged, label, [label, money](const QVariant &v) {
        const double shown = v.toDouble();
        label->setText(money ? StockReports::money(shown) : QString::number(std::lround(shown)));
    });
    animation->start(QAbstractAnimation::DeleteWhenStopped);
}

void MaterialsPage::buildForm()
{
    form = new FormAnimation;
    ui->formCardLayout->insertWidget(ui->formCardLayout->indexOf(ui->validationLabel), form);
    QVector<FieldGlow *> fields;
    for (QLineEdit *e : {ui->nameEdit, ui->lotEdit, ui->colorEdit, ui->supplierEdit}) {
        fields.append(new FieldGlow(e));
        connect(e, &QLineEdit::textChanged, this, &MaterialsPage::previewForm);
    }
    for (QDoubleSpinBox *s : {ui->quantityEdit, ui->minimumEdit, ui->priceEdit}) {
        fields.append(new FieldGlow(s));
        connect(s, &QDoubleSpinBox::valueChanged, this, &MaterialsPage::previewForm);
    }
    for (QComboBox *c : {ui->typeEdit, ui->unitEdit}) {
        fields.append(new FieldGlow(c));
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
        QTimer::singleShot(260, this, &MaterialsPage::showMetrics);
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
    count(ui->referencesValue, materials.size(), false);
    count(ui->alertsValue, low, false);
    count(ui->valueValue, value, true);
    count(ui->suppliersValue, suppliers.size(), false);
}

void MaterialsPage::refresh()
{
    materials = repo.loadMaterials();
    if (!repo.error().isEmpty()) {
        failure(repo.error());
        return;
    }
    showMetrics();
    borne->setMaterials(materials);
    updateInventory();
    refreshAlerts();
    const int lotId = ui->lotCombo->currentData().toInt();
    ui->lotCombo->blockSignals(true);
    ui->lotCombo->clear();
    for (const auto &m : materials)
        ui->lotCombo->addItem(m.lot() + QString(" — ") + m.name(), m.id());
    if (materials.isEmpty())
        ui->lotCombo->addItem(QString("Aucun lot enregistré"), 0);
    int position = ui->lotCombo->findData(lotId);
    ui->lotCombo->setCurrentIndex(position >= 0 ? position : 0);
    ui->lotCombo->blockSignals(false);
    updateLot();
    updateStats();
}
