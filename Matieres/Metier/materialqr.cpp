#include "materialspage.h"
#include "QrAnimation.h"
#include "dialogskin.h"
#include "stockreports.h"
#include "qrcode.h"
#include "sound.h"
#include "ui_materialspage.h"
#include "materialui.h"
#include <QBuffer>
#include <QDateTime>
#include <QDesktopServices>
#include <QFileDialog>
#include <QImageReader>
#include <QInputDialog>
#include <QPixmap>
#include <QUrl>
#include <algorithm>

void MaterialsPage::connectQr()
{
    connect(ui->lotCombo, &QComboBox::currentIndexChanged, this, &MaterialsPage::updateLot);
    connect(ui->refreshQrButton, &QPushButton::clicked, this, &MaterialsPage::updateLot);
    connect(ui->openPhonePageButton, &QPushButton::clicked, this, &MaterialsPage::openPhonePage);
    connect(ui->findLotButton, &QPushButton::clicked, this, [this] { scanCode(ui->scanEdit->text()); });
    connect(ui->scanEdit, &QLineEdit::returnPressed, this, [this] { scanCode(ui->scanEdit->text()); });
    connect(ui->scanImageButton, &QPushButton::clicked, this, &MaterialsPage::scanImage);
    connect(ui->consumeButton, &QPushButton::clicked, this, &MaterialsPage::consume);
    connect(ui->saveQrButton, &QPushButton::clicked, this, &MaterialsPage::saveQr);
    connect(ui->printLabelButton, &QPushButton::clicked, this, &MaterialsPage::printLabel);
}

void MaterialsPage::selectQrLot(int id)
{
    const int index = ui->lotCombo->findData(id);
    if (index >= 0)
        ui->lotCombo->setCurrentIndex(index);
    updateLot();
}

void MaterialsPage::updateLot()
{
    const Material m = repo.findMaterial(ui->lotCombo->currentData().toInt());
    const bool enabled = m.id() != 0;
    for (auto *b : {ui->saveQrButton, ui->printLabelButton, ui->consumeButton})
        b->setEnabled(enabled);
    ui->consumeQuantity->setEnabled(enabled);
    currentQr = QImage();
    currentQrText.clear();
    ui->openPhonePageButton->setEnabled(false);
    if (!enabled) {
        qrAnimation->clear();
        ui->qrImage->setPixmap(QPixmap());
        ui->qrImage->setText(QString("Ajoutez une matière pour créer une étiquette QR."));
        ui->lotDetailsLabel->setText(QString("Aucun lot enregistré."));
        ui->qrPayload->clear();
        return;
    }
    currentQrText = QrService::pageUrl(m);
    const QString code = currentQrText;
    currentQr = QrService::generate(code);
    ui->qrImage->setPixmap(QPixmap());
    ui->qrImage->clear();
    qrAnimation->setCode(QrService::generate(code, 1));
    ui->qrPayload->setText(
        QString("Fiche datée · Lot %1 · %2").arg(m.lot(), QDateTime::currentDateTime().toString("dd/MM/yyyy HH:mm")));
    ui->qrPayload->setToolTip(code);
    ui->qrTitle->setText(QString("Lot ") + m.lot());
    ui->openPhonePageButton->setEnabled(!currentQrText.isEmpty());
    ui->phoneHelpLabel->setText(QString("Scannez avec l’appareil photo du téléphone : la fiche du lot "
                                        "s’affiche. Stock daté : recréez le QR après modification."));
    ui->lotDetailsLabel->setText(
        QString("%1\n%2 · %3\nFournisseur : %4\nStock : %5 %6 · Seuil : %7 %6\nPrix unitaire : %8")
            .arg(m.name(), m.type(), m.color(), m.supplier(), StockReports::quantity(m.quantity()), m.unit(),
                 StockReports::quantity(m.minimum()), StockReports::money(m.price())));
    ui->consumeQuantity->setDecimals((m.unit() == QString("pièce") || m.unit() == QString("bobine")) ? 0 : 2);
    ui->consumeQuantity->setSuffix(" " + m.unit());
    ui->consumeButton->setEnabled(m.quantity() > 0);
    ui->consumeQuantity->setMaximum(m.quantity());
    ui->consumeQuantity->setValue(std::min(1.0, m.quantity()));
}

void MaterialsPage::openPhonePage()
{
    if (!currentQrText.isEmpty())
        QDesktopServices::openUrl(QUrl(currentQrText));
}

void MaterialsPage::saveQr()
{
    const Material m = repo.findMaterial(ui->lotCombo->currentData().toInt());
    if (!m.id() || currentQr.isNull())
        return;
    QString path =
        QFileDialog::getSaveFileName(this, QString("Enregistrer le QR code"),
                                     QString("AUREA-QR-") + m.lot() + QString(".png"), QString("Image PNG (*.png)"));
    if (path.isEmpty())
        return;
    if (!path.endsWith(QString(".png"), Qt::CaseInsensitive))
        path += QString(".png");
    if (!currentQr.save(path, "PNG")) {
        failure(QString("Impossible d’enregistrer cette image."));
        return;
    }
    notify(QString("Étiquette QR enregistrée : ") + path);
}

void MaterialsPage::printLabel()
{
    const Material m = repo.findMaterial(ui->lotCombo->currentData().toInt());
    if (!m.id())
        return;
    const QString path = pdfPath(QString("AUREA-etiquette-") + m.lot() + QString(".pdf"));
    if (path.isEmpty())
        return;
    QString error;
    if (!StockReports::labelPdf(path, m, currentQr, &error)) {
        failure(error);
        return;
    }
    notify(QString("Étiquette du lot exportée : ") + path);
}

bool StockReports::labelPdf(const QString &path, const Material &m, const QImage &qr, QString *error)
{
    if (qr.isNull()) {
        if (error)
            *error = QString("QR code indisponible.");
        return false;
    }
    QByteArray png;
    QBuffer buffer(&png);
    buffer.open(QIODevice::WriteOnly);
    qr.save(&buffer, "PNG");
    QString body =
        QString("<p><img width='260' height='260' src='data:image/png;base64,%1'></p><p><b>Lot :</b> "
                "%2<br><b>Matière :</b> %3<br><b>Type / couleur :</b> %4 / %5<br><b>Fournisseur :</b> %6</p><p "
                "class='muted'>Téléphone : ouvrez le lien avec la caméra. La fiche apparaît directement, sans "
                "compte (internet requis). Stock daté : recréez l’étiquette après modification.</p>")
            .arg(QString::fromLatin1(png.toBase64()), m.lot().toHtmlEscaped(), m.name().toHtmlEscaped(),
                 m.type().toHtmlEscaped(), m.color().toHtmlEscaped(), m.supplier().toHtmlEscaped());
    return writePdf(
        path,
        shell(QString("Étiquette de traçabilité"), QString("Un code pour retrouver l’origine de chaque lot."), body),
        error);
}

void MaterialsPage::scanImage()
{
    const QString path = QFileDialog::getOpenFileName(this, QString("Lire un QR code depuis une image"), {},
                                                      QString("Images (*.png *.jpg *.jpeg *.bmp *.webp)"));
    if (path.isEmpty())
        return;
    QImageReader reader(path);
    reader.setAutoTransform(true);
    const QSize size = reader.size();
    if (size.width() > 6000 || size.height() > 6000)
        reader.setScaledSize(size.scaled(2400, 2400, Qt::KeepAspectRatio));
    QString error;
    const auto codes = QrService::decode(reader.read(), &error);
    if (codes.isEmpty()) {
        failure(error);
        return;
    }
    QStringList matching;
    for (const auto &code : codes)
        if (!QrService::lotFromCode(code).isEmpty())
            matching.append(code);
    if (matching.isEmpty()) {
        failure(QString("Ce QR code ne contient pas un lot AUREA."));
        return;
    }
    QString choice = matching.first();
    if (matching.size() > 1) {
        bool ok = false;
        choice = QInputDialog::getItem(this, QString("Plusieurs lots détectés"), QString("Choisissez le code à lire"),
                                       matching, 0, false, &ok);
        if (!ok)
            return;
    }
    ui->scanEdit->setText(choice);
    scanCode(choice);
}

void MaterialsPage::scanCode(const QString &code)
{
    const QString lot = QrService::lotFromCode(code);
    if (lot.isEmpty()) {
        failure(QString("Code invalide. Utilisez un QR AUREA ou l’identifiant d’un lot."));
        return;
    }
    const Material m = repo.findLot(lot);
    if (!m.id()) {
        qrAnimation->refuse();
        Sound::play("refus");
        failure(QString("Le lot %1 est introuvable dans cette base.").arg(lot));
        return;
    }
    selectQrLot(m.id());
    showPage(3);
    qrAnimation->succeed(m.lot());
    Sound::play("valide");
    notify(QString("Lot identifié : %1 · %2").arg(m.lot(), m.supplier()));
}

void MaterialsPage::consume()
{
    const Material m = repo.findMaterial(ui->lotCombo->currentData().toInt());
    if (!m.id())
        return;
    const double amount = ui->consumeQuantity->value();
    if (amount <= 0) {
        failure(QString("Indiquez une quantité positive."));
        return;
    }
    if (!DialogSkin::ask(
            this, QString("Confirmer la consommation"),
            QString("Déduire %1 %2 du lot %3 ?\nStock après consommation : %4 %2.")
                .arg(StockReports::quantity(amount), m.unit(), m.lot(), StockReports::quantity(m.quantity() - amount))))
        return;
    if (!repo.changeQuantity(m.id(), -amount)) {
        failure(repo.error());
        return;
    }
    refresh();
    selectQrLot(m.id());
    qrAnimation->succeed("-" + StockReports::quantity(amount) + " " + m.unit());
    Sound::play("valide");
    notify(QString("Consommation enregistrée. Stock du lot mis à jour."));
}
