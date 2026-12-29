#include "materialwindow.h"
#include "bornepage.h"
#include "CardAnimation.h"
#include "ChartAnimation.h"
#include "ClosingAnimation.h"
#include "ConnectionAnimation.h"
#include "dialogskin.h"
#include "FormAnimation.h"
#include "icons.h"
#include "LogoAnimation.h"
#include "OrderAnimation.h"
#include "pdfexport.h"
#include "QrAnimation.h"
#include "sound.h"
#include "TableAnimation.h"
#include "TransitionAnimation.h"
#include "ui_materialwindow.h"
#include "UiAnimations.h"
#include "uihelpers.h"
#include <QButtonGroup>
#include <QCloseEvent>
#include <QDate>
#include <QDesktopServices>
#include <QEventLoop>
#include <QFile>
#include <QLocale>
#include <QPixmap>
#include <QResizeEvent>
#include <QSet>
#include <QShortcut>
#include <QSqlDatabase>
#include <QTableWidget>
#include <QTimer>
#include <QUrl>
#include <algorithm>
#include <cmath>

MaterialWindow::MaterialWindow(QWidget *parent) : QMainWindow(parent), ui(new Ui::MaterialWindow)
{
    ui->setupUi(this);
    loadTheme();
    buildMenu();
    buildTables();
    connectInventory();
    connectOrders();
    connectQr();
    connectShortcuts();
    buildArduino();
    buildAnimations();
    buildForm();
    refresh();
    setPage(0);
}

void MaterialWindow::loadTheme()
{
    QFile theme(":/assets/theme.qss");
    if (theme.open(QIODevice::ReadOnly))
        setStyleSheet(QString::fromUtf8(theme.readAll()));
    QPixmap mark = QPixmap(":/assets/logo_aurea.png")
                       .scaled(QSize(70, 70) * devicePixelRatioF(), Qt::KeepAspectRatio, Qt::SmoothTransformation);
    mark.setDevicePixelRatio(devicePixelRatioF());
    ui->logoMark->setPixmap(mark);
}

void MaterialWindow::buildMenu()
{
    ui->navCaption->hide();
    ui->sidebarLayout->insertSpacing(ui->sidebarLayout->indexOf(ui->brandSubtitle) + 1, 18);
    livingLogo = new LivingLogo(ui->logoMark);
    spool = new SpoolAnimation;
    ui->sidebarLayout->insertWidget(ui->sidebarLayout->indexOf(ui->sidebarNote), spool);
    chart = new ChartAnimation(ui->chartLabel);
    navBorne = new QPushButton(QString("Borne Arduino"));
    navBorne->setProperty("nav", true);
    navBorne->setCheckable(true);
    ui->sidebarLayout->insertWidget(ui->sidebarLayout->indexOf(ui->navStats) + 1, navBorne);
    borne = new BornePage;
    connect(borne, &BornePage::request, this, &MaterialWindow::answerBorne);
    ui->pages->addWidget(borne);
    qrAnimation = new QrAnimation(ui->qrImage);
    const QList<QPushButton *> iconButtons = {ui->navInventory, ui->navEditor, ui->navAlerts, ui->navQr,
                                              ui->navStats,     navBorne,      ui->helpButton};
    const QList<Icons::Kind> buttonIcons = {Icons::Grid,  Icons::Document, Icons::Alert, Icons::Search,
                                            Icons::Chart, Icons::Assign,   Icons::Help};
    for (int i = 0; i < iconButtons.size(); ++i) {
        iconButtons[i]->setIcon(Icons::nav(buttonIcons[i]));
        iconButtons[i]->setIconSize(QSize(20, 20));
    }
    const QList<QLabel *> cardLabels = {ui->referencesIcon, ui->alertsIcon, ui->valueIcon, ui->suppliersIcon};
    const QList<Icons::Kind> cardIcons = {Icons::Grid, Icons::Alert, Icons::Chart, Icons::People};
    for (int i = 0; i < cardLabels.size(); ++i)
        cardLabels[i]->setPixmap(Icons::pixmap(cardIcons[i], QColor("#c9b27c"), 18));
    auto *nav = new QButtonGroup(this);
    nav->setExclusive(true);
    const QList<QPushButton *> buttons = navButtons();
    for (QPushButton *b : buttons) {
        b->setMinimumHeight(44);
        b->setCursor(Qt::PointingHandCursor);
    }
    new NavPill(ui->sidebar, buttons);
    for (int i = 0; i < buttons.size(); ++i) {
        nav->addButton(buttons[i], i);
        connect(buttons[i], &QPushButton::clicked, this, [this, i] {
            if (i == 1)
                edit();
            else
                setPage(i);
        });
    }
}

void MaterialWindow::buildTables()
{
    ui->chartLabel->setSizePolicy(QSizePolicy::Ignored, QSizePolicy::Expanding);
    ui->qrImage->setSizePolicy(QSizePolicy::Ignored, QSizePolicy::Preferred);
    ui->nameEdit->setMaxLength(120);
    ui->supplierEdit->setMaxLength(120);
    ui->colorEdit->setMaxLength(60);
    ui->lotEdit->setMaxLength(80);
    ui->todayLabel->setText(QLocale().toString(QDate::currentDate(), QString("dddd d MMMM yyyy")));
    for (QLabel *label : {ui->referencesNote, ui->alertsNote, ui->valueNote, ui->suppliersNote})
        label->setWordWrap(true);
    configure(ui->materialsTable, {174, 84, 84, 60, 56, 60, 94, 158, 105, 115});
    configure(ui->alertsTable, {200, 190, 75, 75, 75, 80, 120, 120});
    configure(ui->statsTable, {250, 180, 180, 200});
}

void MaterialWindow::connectInventory()
{
    connect(ui->newMaterialButton, &QPushButton::clicked, this, [this] { edit(); });
    connect(ui->searchEdit, &QLineEdit::textChanged, this, &MaterialWindow::updateInventory);
    connect(ui->typeFilter, &QComboBox::currentIndexChanged, this, &MaterialWindow::updateInventory);
    connect(ui->stockFilter, &QComboBox::currentIndexChanged, this, &MaterialWindow::updateInventory);
    connect(ui->sortCombo, &QComboBox::currentIndexChanged, this, &MaterialWindow::updateInventory);
    connect(ui->editButton, &QPushButton::clicked, this, &MaterialWindow::editSelected);
    connect(ui->materialsTable, &QTableWidget::cellDoubleClicked, this, &MaterialWindow::editSelected);
    connect(ui->deleteButton, &QPushButton::clicked, this, &MaterialWindow::removeSelected);
    connect(ui->stockButton, &QPushButton::clicked, this, [this] { changeStock(selectedId(ui->materialsTable)); });
    connect(ui->openQrButton, &QPushButton::clicked, this, &MaterialWindow::openSelectedQr);
    connect(ui->materialsTable, &QTableWidget::itemSelectionChanged, this, &MaterialWindow::materialSelected);
    connect(ui->saveButton, &QPushButton::clicked, this, &MaterialWindow::save);
    connect(ui->cancelButton, &QPushButton::clicked, this, [this] { setPage(0); });
    connect(ui->exportButton, &QPushButton::clicked, this, &MaterialWindow::exportInventory);
}

void MaterialWindow::connectShortcuts()
{
    connect(ui->helpButton, &QPushButton::clicked, this, &MaterialWindow::showHelp);
    connect(ui->statsPdfButton, &QPushButton::clicked, this, &MaterialWindow::exportStats);
    connect(new QShortcut(QKeySequence::New, this), &QShortcut::activated, this, [this] { edit(); });
    connect(new QShortcut(QKeySequence::Find, this), &QShortcut::activated, this, &MaterialWindow::goToSearch);
    connect(new QShortcut(QKeySequence::Save, this), &QShortcut::activated, this, &MaterialWindow::saveShortcut);
}

void MaterialWindow::buildArduino()
{
    arduinoLight = new LinkLight(this);
    ui->statusbar->addPermanentWidget(arduinoLight);
    arduinoLabel = new QLabel(this);
    arduinoLabel->setContentsMargins(0, 0, 12, 0);
    ui->statusbar->addPermanentWidget(arduinoLabel);
    connect(A.getserial(), &QSerialPort::readyRead, this, &MaterialWindow::readArduino);
    connect(A.getserial(), &QSerialPort::errorOccurred, this, &MaterialWindow::arduinoError);
    connect(A.getsimulator(), &QTcpSocket::readyRead, this, &MaterialWindow::readArduino);
    connect(A.getsimulator(), &QTcpSocket::connected, this, &MaterialWindow::simulatorConnected);
    connect(A.getsimulator(), &QTcpSocket::disconnected, this, &MaterialWindow::simulatorDisconnected);
    auto *arduinoTimer = new QTimer(this);
    connect(arduinoTimer, &QTimer::timeout, this, &MaterialWindow::connectArduino);
    arduinoTimer->start(3000);
    connectArduino();
}

void MaterialWindow::buildAnimations()
{
    HoverGlow::install(this);
    for (QTableWidget *table : findChildren<QTableWidget *>())
        new TableAnimation(table);
    for (QFrame *card : {ui->referencesCard, ui->alertsCard, ui->valueCard, ui->suppliersCard})
        new CardGlow(card);
    orderGuide = new OrderAnimation;
    ui->alertIntroLayout->addWidget(orderGuide);
}

void MaterialWindow::editSelected()
{
    const auto id = selectedId(ui->materialsTable);
    if (id)
        edit(id);
}

void MaterialWindow::openSelectedQr()
{
    const auto id = selectedId(ui->materialsTable);
    if (id) {
        selectQrLot(id);
        setPage(3);
    }
}

void MaterialWindow::materialSelected()
{
    const int id = selectedId(ui->materialsTable);
    const bool enabled = id != 0;
    for (auto *b : {ui->editButton, ui->deleteButton, ui->stockButton, ui->openQrButton})
        b->setEnabled(enabled);
    const Material m = repo.findMaterial(id);
    ui->selectionLabel->setText(m.id() ? QString("ID %1 · Lot %2").arg(m.id()).arg(m.lot())
                                       : QString("Sélectionnez une matière pour agir."));
}

void MaterialWindow::showHelp()
{
    DialogSkin::info(
        this, QString("Aide — Gestion des matières"),
        QString("• Matières premières : recherchez, filtrez et sélectionnez une ligne pour modifier, supprimer ou "
                "enregistrer une entrée / sortie.\n\n"
                "• Ajouter une matière : chaque référence appartient à un lot unique. L’unité reste fixe une fois le "
                "lot enregistré.\n\n"
                "• Réapprovisionnement : 1) choisissez une ligne, 2) créez le bon de commande PDF et envoyez-le au "
                "fournisseur, 3) à l’arrivée, cliquez sur « Marchandise reçue ». Une alerte s’affiche dès qu’une "
                "matière passe sous son seuil. « Tout commander » crée un bon par fournisseur. Le PDF prépare une "
                "commande ; il ne modifie pas le stock. Enregistrez la réception à l’arrivée des marchandises.\n\n"
                "• Lots & QR : scannez le QR avec l’appareil photo du téléphone pour afficher la fiche du lot. Recréez "
                "le QR après une modification du stock. La consommation est confirmée avant déduction.\n\n"
                "• Statistiques : comparaison de la valeur des stocks par type, sans additionner des unités "
                "différentes.\n\n"
                "Ctrl+N : nouvelle matière. Ctrl+F : rechercher. Ctrl+S : enregistrer le formulaire.\n\n"
                "Base active : ") +
            QSqlDatabase::database().databaseName());
}

void MaterialWindow::goToSearch()
{
    setPage(0);
    ui->searchEdit->setFocus();
}

void MaterialWindow::saveShortcut()
{
    if (ui->pages->currentIndex() == 1)
        save();
}

void MaterialWindow::buildForm()
{
    form = new FormAnimation;
    ui->formCardLayout->insertWidget(ui->formCardLayout->indexOf(ui->validationLabel), form);
    QVector<FieldGlow *> fields;
    for (QLineEdit *e : {ui->nameEdit, ui->lotEdit, ui->colorEdit, ui->supplierEdit}) {
        fields.append(new FieldGlow(e));
        connect(e, &QLineEdit::textChanged, this, &MaterialWindow::previewForm);
    }
    for (QDoubleSpinBox *s : {ui->quantityEdit, ui->minimumEdit, ui->priceEdit}) {
        fields.append(new FieldGlow(s));
        connect(s, &QDoubleSpinBox::valueChanged, this, &MaterialWindow::previewForm);
    }
    for (QComboBox *c : {ui->typeEdit, ui->unitEdit}) {
        fields.append(new FieldGlow(c));
        connect(c, &QComboBox::currentTextChanged, this, &MaterialWindow::previewForm);
    }
    form->setFields(fields);
    previewForm();
}

void MaterialWindow::previewForm()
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

void MaterialWindow::enterPage(int index)
{
    if (opening || !isVisible())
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
        QTimer::singleShot(260, this, &MaterialWindow::showMetrics);
}

void MaterialWindow::setArduinoState(bool on, const QString &text)
{
    arduinoLabel->setText(text);
    arduinoLight->setOn(on);
    borne->setLink(on, text);
}

void MaterialWindow::playOpening()
{
    opening = true;
    Sound::play("ouverture");
    const int low = int(lowIds.size());
    auto *intro = new TransitionAnimation(this, ui->logoMark, QString("AUREA"),
                                          low ? QString("Bonjour · %1 matière(s) à commander").arg(low)
                                              : QString("Bonjour · votre stock est complet"));
    connect(intro, &TransitionAnimation::finished, this, &MaterialWindow::openingFinished);
}

void MaterialWindow::openingFinished()
{
    opening = false;
    refresh();
    enterPage(0);
    if (waitingAlerts.isEmpty())
        return;
    const QVector<Material> list = waitingAlerts;
    waitingAlerts.clear();
    showAlert(list);
}

void MaterialWindow::closeEvent(QCloseEvent *event)
{
    event->accept();
    if (leaving || !isVisible() || isMinimized() || qApp->isSavingSession())
        return;
    leaving = true;
    if (!ClosingView::available())
        return;
    ClosingView::Scene scene;
    scene.area = isFullScreen() ? screen()->geometry() : screen()->availableGeometry();
    scene.window = QRectF(QRect(mapToGlobal(QPoint(0, 0)), size()));
    const QRect logo = LivingLogo::place(ui->logoMark, this);
    scene.logo = QRectF(QRect(mapToGlobal(logo.topLeft()), logo.size()));
    scene.shot = grab().toImage();
    scene.mark = QImage(":/assets/logo_aurea.png")
                     .scaled(QSize(240, 240) * devicePixelRatioF(), Qt::KeepAspectRatio, Qt::SmoothTransformation);
    ClosingView view(scene);
    if (!view.begin())
        return;
    view.setMessage(QString("À bientôt"), QString("Vos données sont enregistrées."));
    hide();
    QEventLoop loop;
    QTimer check;
    check.setTimerType(Qt::PreciseTimer);
    connect(&check, &QTimer::timeout, &loop, [&] {
        if (view.over())
            loop.quit();
    });
    check.start(4);
    loop.exec();
    view.hide();
}

MaterialWindow::~MaterialWindow()
{
    A.getserial()->disconnect(this);
    A.getsimulator()->disconnect(this);
    A.close_arduino();
    delete ui;
}

QList<QPushButton *> MaterialWindow::navButtons() const
{
    return {ui->navInventory, ui->navEditor, ui->navAlerts, ui->navQr, ui->navStats, navBorne};
}

void MaterialWindow::notify(const QString &message)
{
    ui->statusbar->showMessage(message, 12000);
    if (isVisible())
        UiAnimations::toast(this, message);
}

void MaterialWindow::failure(const QString &message)
{
    DialogSkin::warn(this, QString("AUREA"), message);
}

void MaterialWindow::setPage(int index)
{
    static const QStringList titles = {QString("Matières premières"),    QString("Fiche matière"),
                                       QString("Réapprovisionnement"),   QString("Lots & QR codes"),
                                       QString("Statistiques du stock"), QString("Borne Arduino")};
    static const QStringList subtitles = {QString("Tissus, fils et fournitures : une vue claire de votre atelier."),
                                          QString("Chaque détail compte, du fournisseur au dernier mètre de tissu."),
                                          QString("Anticipez les ruptures et préparez les prochains achats."),
                                          QString("Identifiez vos lots et suivez leur utilisation en atelier."),
                                          QString("Comprenez la valeur et les besoins de votre stock."),
                                          QString("Consultez et mettez à jour le stock depuis la borne de l’atelier.")};
    if (index < 0 || index >= 6)
        return;
    if (index != ui->pages->currentIndex())
        spool->hurry();
    UiAnimations::changePage(ui->pages, index);
    ui->pageTitle->setText(titles[index]);
    ui->pageSubtitle->setText(subtitles[index]);
    ui->breadcrumb->setText(QString("ATELIER / MATIÈRES"));
    ui->metricsRow->setVisible(index == 0 || index == 2);
    const QList<QPushButton *> buttons = navButtons();
    buttons[index]->setChecked(true);
    ui->newMaterialButton->setVisible(index != 1);
    if (index == 4)
        QTimer::singleShot(0, this, &MaterialWindow::updateStats);
    QTimer::singleShot(0, this, [this, index] {
        if (ui->pages->currentIndex() == index)
            enterPage(index);
    });
}

void MaterialWindow::showMetrics()
{
    int low = 0;
    double value = 0;
    QSet<QString> suppliers;
    for (const auto &m : materials) {
        low += m.low();
        value += m.quantity() * m.price();
        suppliers.insert(m.supplier().toCaseFolded());
    }
    UiAnimations::count(ui->referencesValue, materials.size(), false);
    UiAnimations::count(ui->alertsValue, low, false);
    UiAnimations::count(ui->valueValue, value, true);
    UiAnimations::count(ui->suppliersValue, suppliers.size(), false);
}

void MaterialWindow::refresh()
{
    materials = repo.loadMaterials();
    if (!repo.error().isEmpty()) {
        failure(repo.error());
        return;
    }
    showMetrics();
    borne->setMaterials(materials);
    updateInventory();
    const int low = refreshAlerts();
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
    ui->statusbar->showMessage(
        QString("%1 · %2 alerte(s) de stock").arg(QString("Stock enregistré"), QString::number(low)), 12000);
}

void MaterialWindow::resizeEvent(QResizeEvent *event)
{
    QMainWindow::resizeEvent(event);
    if (ui && ui->pages->currentIndex() == 4)
        QTimer::singleShot(0, this, &MaterialWindow::updateStats);
}
