#pragma once
#include <QColor>
#include <QWidget>

class QTimer;
class QVariantAnimation;

class ScanToast : public QWidget {
public:
    static void install();
    void showReply(const QString &reply);

protected:
    void paintEvent(QPaintEvent *event) override;

private:
    ScanToast();
    QColor m_accent;
    QString m_title, m_name, m_info;
    QTimer *m_hide;
    QVariantAnimation *m_fade;
};
