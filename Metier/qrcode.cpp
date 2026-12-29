#include "materialwindow.h"
#include "QrAnimation.h"
#include "pdfexport.h"
#include "qrcode.h"
#include "qrcodegen.hpp"
#include "sound.h"
#include "ui_materialwindow.h"
#include "uihelpers.h"
extern "C" {
#include "quirc.h"
}
#include <QBuffer>
#include <QDateTime>
#include <QDesktopServices>
#include <QFileDialog>
#include <QImageReader>
#include <QInputDialog>
#include <QPainter>
#include <QPixmap>
#include <QUrl>
#include <algorithm>
#include <cstring>

static const QString siteUrl = "https://itty.bitty.site/#";

void MaterialWindow::connectQr()
{
    connect(ui->lotCombo, &QComboBox::currentIndexChanged, this, &MaterialWindow::updateLot);
    connect(ui->refreshQrButton, &QPushButton::clicked, this, &MaterialWindow::updateLot);
    connect(ui->openPhonePageButton, &QPushButton::clicked, this, &MaterialWindow::openPhonePage);
    connect(ui->findLotButton, &QPushButton::clicked, this, [this] { scanCode(ui->scanEdit->text()); });
    connect(ui->scanEdit, &QLineEdit::returnPressed, this, [this] { scanCode(ui->scanEdit->text()); });
    connect(ui->scanImageButton, &QPushButton::clicked, this, &MaterialWindow::scanImage);
    connect(ui->consumeButton, &QPushButton::clicked, this, &MaterialWindow::consume);
    connect(ui->saveQrButton, &QPushButton::clicked, this, &MaterialWindow::saveQr);
    connect(ui->printLabelButton, &QPushButton::clicked, this, &MaterialWindow::printLabel);
}

void MaterialWindow::selectQrLot(int id)
{
    const int index = ui->lotCombo->findData(id);
    if (index >= 0)
        ui->lotCombo->setCurrentIndex(index);
    updateLot();
}

void MaterialWindow::updateLot()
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

QString QrService::pageUrl(const Material &m, const QDateTime &recorded)
{
    const QString etat = m.quantity() == 0 ? "Rupture" : m.low() ? "À commander" : "Disponible";
    const QString couleur = m.quantity() == 0 ? "#e8a9b0" : m.low() ? "#e6ce89" : "#b7ccb3";
    const QList<QStringList> lignes = {{"Lot", m.lot()},
                                       {"Type", m.type()},
                                       {"Couleur", m.color()},
                                       {"Fournisseur", m.supplier()},
                                       {"Stock", StockReports::quantity(m.quantity()) + " " + m.unit()},
                                       {"Seuil", StockReports::quantity(m.minimum()) + " " + m.unit()},
                                       {"Prix", StockReports::money(m.price()) + " / " + m.unit()},
                                       {"Date", recorded.toString("dd/MM/yyyy")}};
    QString html = "<style>p,h2{animation:a 1s}@keyframes a{0%{translate:0 "
                   "40px}}body{background:#1c1c1e;color:#f3f0ea}h1,h2{font:32px "
                   "Georgia;color:#e2cf9f}h1{font-size:16px;letter-spacing:8px}"
                   "p{display:flex;justify-content:space-between;gap:20px;border-bottom:1px solid "
                   "#c9b27c55;color:#b9b4a8}b{color:#f3f0ea;text-align:right}</style>"
                   "<h1>AUREA</h1><h2>" +
                   m.name().toHtmlEscaped() + "</h2><i style=color:" + couleur + ">● " + etat + "</i>";
    for (const QStringList &ligne : lignes)
        html += "<p>" + ligne[0] + "<b>" + ligne[1].toHtmlEscaped() + "</b>";
    const QByteArray page = qCompress(html.toUtf8(), 9).mid(4).toBase64(QByteArray::OmitTrailingEquals);
    return siteUrl + QUrl::toPercentEncoding(m.lot()) + "/" + page;
}

QImage QrService::generate(const QString &text, int scale)
{
    if (text.isEmpty() || scale < 1 || scale > 32)
        return {};
    try {
        const QByteArray bytes = text.toUtf8();
        const auto qr = qrcodegen::QrCode::encodeText(bytes.constData(), qrcodegen::QrCode::Ecc::LOW);
        const int border = 4, extent = (qr.getSize() + border * 2) * scale;
        QImage image(extent, extent, QImage::Format_RGB32);
        image.fill(Qt::white);
        QPainter painter(&image);
        for (int y = 0; y < qr.getSize(); ++y)
            for (int x = 0; x < qr.getSize(); ++x)
                if (qr.getModule(x, y))
                    painter.fillRect((x + border) * scale, (y + border) * scale, scale, scale, Qt::black);
        painter.end();
        return image;
    } catch (const std::exception &) {
        return {};
    }
}

void MaterialWindow::openPhonePage()
{
    if (!currentQrText.isEmpty())
        QDesktopServices::openUrl(QUrl(currentQrText));
}

void MaterialWindow::saveQr()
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

void MaterialWindow::printLabel()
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

void MaterialWindow::scanImage()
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

QStringList QrService::decode(const QImage &source, QString *error)
{
    if (error)
        error->clear();
    if (source.isNull()) {
        if (error)
            *error = QString("Cette image ne peut pas être ouverte.");
        return {};
    }
    QImage image = source;
    if (image.width() > 2400 || image.height() > 2400)
        image = image.scaled(2400, 2400, Qt::KeepAspectRatio, Qt::SmoothTransformation);
    image = image.convertToFormat(QImage::Format_Grayscale8);
    quirc *scanner = quirc_new();
    if (!scanner || quirc_resize(scanner, image.width(), image.height()) < 0) {
        if (scanner)
            quirc_destroy(scanner);
        if (error)
            *error = QString("Mémoire insuffisante pour lire ce QR code.");
        return {};
    }
    int w = 0, h = 0;
    uint8_t *buffer = quirc_begin(scanner, &w, &h);
    for (int y = 0; y < h; ++y)
        std::memcpy(buffer + y * w, image.constScanLine(y), static_cast<size_t>(w));
    quirc_end(scanner);
    QStringList results;
    for (int i = 0; i < quirc_count(scanner); ++i) {
        quirc_code code{};
        quirc_data data{};
        quirc_extract(scanner, i, &code);
        auto status = quirc_decode(&code, &data);
        if (status == QUIRC_ERROR_DATA_ECC) {
            quirc_flip(&code);
            status = quirc_decode(&code, &data);
        }
        if (status == QUIRC_SUCCESS)
            results.append(QString::fromUtf8(reinterpret_cast<const char *>(data.payload), data.payload_len));
    }
    quirc_destroy(scanner);
    results.removeDuplicates();
    if (results.isEmpty() && error)
        *error = QString("Aucun QR code lisible. Choisissez une image nette contenant le code complet.");
    return results;
}

QString QrService::lotFromCode(const QString &code)
{
    QString text = code.trimmed();
    if (text.startsWith(QString("https://"), Qt::CaseInsensitive)) {
        if (!text.startsWith(siteUrl, Qt::CaseInsensitive))
            return {};
        text = QUrl::fromPercentEncoding(text.mid(siteUrl.size()).section('/', 0, 0).toUtf8());
    } else if (text.startsWith(QString("AUREA:LOT:")))
        text = text.mid(10);
    else if (text.startsWith(QString("AUREA")) && text.contains('\n')) {
        const QStringList lines = text.split('\n');
        text.clear();
        for (const QString &raw : lines) {
            const QString line = raw.trimmed();
            const int colon = line.indexOf(':');
            if (colon > 0 && line.left(colon).trimmed() == QString("Lot")) {
                text = line.mid(colon + 1).trimmed();
                break;
            }
        }
    } else if (text.contains(':'))
        return {};
    if (text.isEmpty() || text.size() > 80)
        return {};
    for (const QChar c : text)
        if (c.isSpace() || c == ':' || !c.isPrint())
            return {};
    return text;
}

void MaterialWindow::scanCode(const QString &code)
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
    setPage(3);
    qrAnimation->succeed(m.lot());
    Sound::play("valide");
    notify(QString("Lot identifié : %1 · %2").arg(m.lot(), m.supplier()));
}

void MaterialWindow::consume()
{
    const Material m = repo.findMaterial(ui->lotCombo->currentData().toInt());
    if (!m.id())
        return;
    const double amount = ui->consumeQuantity->value();
    if (amount <= 0) {
        failure(QString("Indiquez une quantité positive."));
        return;
    }
    if (!confirm(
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
