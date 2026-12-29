#pragma once
#include <QColor>
#include <QStringList>
#include <QVector>
#include <QWidget>

class RevenueChart : public QWidget {
public:
    explicit RevenueChart(QWidget *parent = nullptr);
    void setData(const QStringList &labels, const QVector<double> &values, const QString &unit);
    QSize sizeHint() const override { return QSize(400, 240); }

protected:
    void paintEvent(QPaintEvent *) override;

private:
    QStringList m_labels;
    QVector<double> m_values;
    QString m_unit;
};

class StatusChart : public QWidget {
public:
    explicit StatusChart(QWidget *parent = nullptr);
    void setData(const QStringList &labels, const QVector<double> &values, const QVector<QColor> &colors);
    QSize sizeHint() const override { return QSize(400, 220); }

protected:
    void paintEvent(QPaintEvent *) override;

private:
    QStringList m_labels;
    QVector<double> m_values;
    QVector<QColor> m_colors;
};
