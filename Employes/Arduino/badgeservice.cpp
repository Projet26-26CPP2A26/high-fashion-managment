#include "badgeservice.h"
#include <QRegularExpression>

QString BadgeService::normalize(const QString &uid)
{
    QString out = uid.trimmed().toUpper();
    out.remove(QRegularExpression("[\\s:-]"));
    static const QRegularExpression valid("^[0-9A-F]{4,20}$");
    return valid.match(out).hasMatch() ? out : QString();
}

QString BadgeService::plain(const QString &text, int length)
{
    QString out;
    for (const QChar c : text.normalized(QString::NormalizationForm_D)) {
        if (c.unicode() >= 32 && c.unicode() < 127 && c != QChar(';')) {
            out += c;
        }
    }
    return out.left(length);
}
