#pragma once
#include <QString>
#include <QStringList>
#include <QVector>

class ReleveEnv {
public:
    static constexpr double HumMin = 45.0, HumMax = 65.0;
    static constexpr double TempMin = 15.0, TempMax = 25.0;
    static constexpr double LumMax = 60.0;

    ReleveEnv() = default;
    ReleveEnv(double temperature, double humidite, int lumiere)
        : m_temperature(temperature), m_humidite(humidite), m_lumiere(lumiere) {}

    double temperature() const { return m_temperature; }
    double humidite() const { return m_humidite; }
    int lumiere() const { return m_lumiere; }
    double lumierePct() const { return m_lumiere * 100.0 / 1023.0; }

    void setTemperature(double t) { m_temperature = t; }
    void setHumidite(double h) { m_humidite = h; }
    void setLumiere(int l) { m_lumiere = l; }

    int niveau() const;
    QString diagnostic() const;

    bool ajouter() const;
    static QVector<ReleveEnv> afficher(int n, QStringList *heures = nullptr);

    static bool depuisLigne(const QString &payload, ReleveEnv &out);

private:
    double m_temperature = 0;
    double m_humidite = 0;
    int m_lumiere = 0;
};
