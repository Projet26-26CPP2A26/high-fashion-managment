#include "adminassistant.h"
#include "assistanttext.h"
#include <QCoreApplication>
#include <QDir>
#include <QFile>
#include <QJsonDocument>
#include <QJsonObject>
#include <QLabel>
#include <QLayout>
#include <QLineEdit>
#include <QNetworkAccessManager>
#include <QNetworkReply>
#include <QPushButton>
#include <QRegularExpression>
#include <QSettings>
#include <QTimer>
#include <QVBoxLayout>
#include <algorithm>


class AssistantKey {
public:
    static QByteArray apiKey()
    {
        const QByteArray env = qgetenv("GEMINI_API_KEY").trimmed();
        if (!env.isEmpty()) {
            return env;
        }
        QDir dir(QCoreApplication::applicationDirPath());
        for (int i = 0; i < 6; ++i) {
            QFile file(dir.filePath(QStringLiteral("ai.env")));
            if (file.open(QIODevice::ReadOnly)) {
                for (const QByteArray &line : file.readAll().split('\n')) {
                    if (line.trimmed().startsWith("GEMINI_API_KEY=")) {
                        return line.trimmed().mid(15).trimmed();
                    }
                }
            }
            if (!dir.cdUp()) {
                break;
            }
        }
        return QSettings(QStringLiteral("HKEY_CURRENT_USER\\Environment"), QSettings::NativeFormat)
            .value(QStringLiteral("GEMINI_API_KEY"))
            .toString()
            .trimmed()
            .toUtf8();
    }
};

void AdminAssistant::ask(const QString &raw)
{
    const QString question = raw.trimmed().left(1000);
    if (question.isEmpty() || busy) {
        return;
    }
    input->clear();
    suggestions->hide();
    bubble(question, "mine");
    const QByteArray key = AssistantKey::apiKey();
    if (key.isEmpty()) {
        bubble(QStringLiteral("Clé API absente. Ajoutez la ligne GEMINI_API_KEY=votre_clé dans le fichier ai.env à la "
                              "racine du projet."),
            "error");
        return;
    }
    const QDateTime now = QDateTime::currentDateTime();
    if (pausedUntil.isValid() && now < pausedUntil) {
        bubble(QStringLiteral("Limite gratuite atteinte. Réessayez dans %1 s.").arg(now.secsTo(pausedUntil) + 1),
            "error");
        return;
    }
    history.append(QJsonObject{{"role", "user"}, {"parts", QJsonArray{QJsonObject{{"text", question}}}}});
    while (history.size() > 7) {
        history.removeFirst();
        history.removeFirst();
    }
    const QString chosen = qEnvironmentVariable("AUREA_AI_MODEL");
    QJsonObject config{{"maxOutputTokens", 1500}, {"temperature", 0.2}};
    if (chosen.isEmpty()) {
        config.insert("thinkingConfig", QJsonObject{{"thinkingLevel", "minimal"}});
    }
    busy = true;
    send->setText(QStringLiteral("Arrêter"));
    send->setProperty("primary", false);
    send->setEnabled(true);
    repolish(send);
    typing = bubble(QString(), "typing");
    phase = 0;
    drawDots();
    dots->start(16);
    QTimer::singleShot(30, this, [this, key, chosen, config] {
        if (stopped) {
            settle(QStringLiteral("Réponse interrompue."));
            return;
        }
        const QString system = QString::fromUtf8(AssistantText::Rules) + "\n\n<guide>\n" + QString::fromUtf8(AssistantText::Guide)
            + "\n</guide>\n<donnees>\n" + dashboard() + "\n" + context() + "\nAlertes en cours : "
            + (current.isEmpty() ? QStringLiteral("aucune") : current.join(" ; ")) + "\n</donnees>";
        const QJsonObject body{{"system_instruction", QJsonObject{{"parts", QJsonArray{QJsonObject{{"text", system}}}}}},
            {"contents", history}, {"tools", AssistantText::tools()}, {"generationConfig", config}};
        QNetworkRequest request(QUrl(QStringLiteral("https://%1/v1beta/models/%2:streamGenerateContent?alt=sse")
                .arg(QString::fromLatin1(AssistantText::Host), chosen.isEmpty() ? QStringLiteral("gemini-flash-lite-latest") : chosen)));
        request.setHeader(QNetworkRequest::ContentTypeHeader, "application/json");
        request.setRawHeader("x-goog-api-key", key);
        request.setTransferTimeout(60000);
        reply = net->post(request, QJsonDocument(body).toJson(QJsonDocument::Compact));
        connect(reply, &QNetworkReply::readyRead, this, &AdminAssistant::feed);
        connect(reply, &QNetworkReply::finished, this, &AdminAssistant::ended);
    });
}

void AdminAssistant::feed()
{
    if (!reply) {
        return;
    }
    const QByteArray chunk = reply->readAll();
    if (reply->attribute(QNetworkRequest::HttpStatusCodeAttribute).toInt() != 200) {
        raw += chunk;
        return;
    }
    pending += chunk;
    for (int end = pending.indexOf('\n'); end >= 0; end = pending.indexOf('\n')) {
        const QByteArray line = pending.left(end).trimmed();
        pending.remove(0, end + 1);
        if (!line.startsWith("data:")) {
            continue;
        }
        const QJsonObject json = QJsonDocument::fromJson(line.mid(5)).object();
        const QJsonObject content =
            json.value("candidates").toArray().first().toObject().value("content").toObject();
        for (const QJsonValue &part : content.value("parts").toArray()) {
            const QJsonObject piece = part.toObject();
            if (piece.contains("functionCall")) {
                calls.append(piece.value("functionCall").toObject());
            } else if (!piece.value("thought").toBool()) {
                target += piece.value("text").toString();
            }
        }
    }
    if (!live && !target.trimmed().isEmpty()) {
        dropTyping();
        live = bubble(QString(), "ai");
        reveal->start(22);
    }
}

void AdminAssistant::step()
{
    if (shown < target.size()) {
        shown = std::min<int>(int(target.size()), shown + std::max(2, int(target.size() - shown) / 7));
        live->setText(tidy(target.left(shown)));
        return;
    }
    if (done) {
        settle(QString());
    }
}

void AdminAssistant::ended()
{
    if (!reply) {
        return;
    }
    feed();
    const int status = reply->attribute(QNetworkRequest::HttpStatusCodeAttribute).toInt();
    const QNetworkReply::NetworkError failure = reply->error();
    reply->deleteLater();
    reply = nullptr;
    done = true;
    if (live) {
        if (stopped) {
            shown = int(target.size());
        }
        return;
    }
    if (!calls.isEmpty()) {
        settle(QString());
        return;
    }
    QString message;
    const QString detail = QString::fromUtf8(raw);
    if (stopped) {
        message = QStringLiteral("Réponse interrompue.");
    } else if (status == 401 || status == 403 || detail.contains("API key")) {
        message = QStringLiteral("Clé API refusée. Vérifiez GEMINI_API_KEY.");
    } else if (status == 429) {
        const QRegularExpressionMatch delay = QRegularExpression("retryDelay\"\\s*:\\s*\"(\\d+)").match(detail);
        const int wait = std::max(5, delay.hasMatch() ? delay.captured(1).toInt() : 30);
        pausedUntil = QDateTime::currentDateTime().addSecs(wait);
        message = QStringLiteral("Limite gratuite atteinte. Réessayez dans %1 s.").arg(wait);
    } else if (status >= 500) {
        message = QStringLiteral("Le service IA est surchargé. Réessayez dans un instant.");
    } else if (status >= 400) {
        message = QStringLiteral("Demande refusée par le service IA (%1).").arg(status);
    } else if (failure == QNetworkReply::OperationCanceledError || failure == QNetworkReply::TimeoutError) {
        message = QStringLiteral("Délai dépassé. Réessayez.");
    } else if (status == 200) {
        message = QStringLiteral("Réponse vide du service IA. Reformulez la question.");
    } else {
        message = QStringLiteral("Connexion au service IA impossible. Vérifiez la connexion Internet.");
    }
    settle(message);
}

void AdminAssistant::settle(const QString &error)
{
    reveal->stop();
    dropTyping();
    const QString answer = target.trimmed();
    const QJsonArray actions = calls;
    calls = QJsonArray();
    if (live && !actions.isEmpty()) {
        for (int i = 0; i < thread->count(); ++i) {
            QLayout *row = thread->itemAt(i)->layout();
            if (row && row->indexOf(live) >= 0) {
                delete thread->takeAt(i);
                break;
            }
        }
        live->deleteLater();
        live = nullptr;
    }
    if (live) {
        live->setText(tidy(answer));
    }
    QString remembered = answer;
    for (const QJsonValue &value : actions) {
        const QJsonObject action = value.toObject();
        remembered += (remembered.isEmpty() ? QString() : QStringLiteral("\n")) + QStringLiteral("[Action proposée : ")
            + action.value("name").toString() + " "
            + QString::fromUtf8(QJsonDocument(action.value("args").toObject()).toJson(QJsonDocument::Compact)) + "]";
    }
    if (remembered.isEmpty()) {
        history.removeLast();
    } else {
        history.append(QJsonObject{{"role", "model"}, {"parts", QJsonArray{QJsonObject{{"text", remembered}}}}});
    }
    if (!error.isEmpty()) {
        bubble(error, "error");
    }
    live = nullptr;
    target.clear();
    pending.clear();
    raw.clear();
    shown = 0;
    busy = false;
    stopped = false;
    done = false;
    send->setText(QStringLiteral("Envoyer"));
    send->setProperty("primary", true);
    send->setEnabled(!input->text().trimmed().isEmpty());
    repolish(send);
    input->setFocus();
    if (!actions.isEmpty()) {
        proposeAll(actions);
    }
}

void AdminAssistant::note(const QString &text)
{
    if (history.isEmpty()) {
        return;
    }
    QJsonObject last = history.last().toObject();
    if (last.value("role").toString() != "model") {
        return;
    }
    const QString before = last.value("parts").toArray().first().toObject().value("text").toString();
    last.insert("parts", QJsonArray{QJsonObject{{"text", before + "\n" + text}}});
    history.replace(history.size() - 1, last);
}
