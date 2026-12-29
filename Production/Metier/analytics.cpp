#include "horloge.h"
#include "analytics.h"
#include <algorithm>
#include <map>

QVector<Task> Analytics::planning(QVector<Task> v)
{
    v.erase(std::remove_if(v.begin(), v.end(), [](const Task &t) { return t.done(); }), v.end());
    std::sort(v.begin(), v.end(), [](const Task &a, const Task &b) {
        if (a.priorityRank() != b.priorityRank())
            return a.priorityRank() < b.priorityRank();
        if (a.end != b.end)
            return a.end < b.end;
        if (a.start != b.start)
            return a.start < b.start;
        return a.id < b.id;
    });
    return v;
}

QVector<OrderSummary> Analytics::orders(const QVector<Task> &v)
{
    std::map<int, OrderSummary> m;
    std::map<int, int> sum;
    for (const Task &t : v) {
        OrderSummary &o = m[t.order];
        o.order = t.order;
        ++o.tasks;
        sum[t.order] += t.progress;
        if (t.late())
            ++o.late;
    }
    QVector<OrderSummary> out;
    for (auto &kv : m) {
        kv.second.progress = qRound(sum[kv.first] / double(kv.second.tasks));
        out.append(kv.second);
    }
    return out;
}

QVector<StepDelay> Analytics::delays(const QVector<Task> &v)
{
    std::map<QString, StepDelay> m;
    for (const Task &t : v) {
        if (t.done() || t.gap() <= 0)
            continue;
        StepDelay &d = m[t.step];
        d.step = t.step;
        ++d.tasks;
        d.gap += t.gap();
        if (t.late())
            ++d.late;
    }
    QVector<StepDelay> out;
    for (auto &kv : m) {
        kv.second.gap /= kv.second.tasks;
        out.append(kv.second);
    }
    std::sort(out.begin(), out.end(), [](const StepDelay &a, const StepDelay &b) {
        if (a.gap != b.gap)
            return a.gap > b.gap;
        return a.tasks > b.tasks;
    });
    return out;
}

QVector<int> Analytics::workload(const QVector<Task> &v, int days)
{
    QVector<int> out(days, 0);
    const QDate today = Horloge::aujourdhui();
    for (int i = 0; i < days; ++i) {
        const QDate d = today.addDays(i);
        for (const Task &t : v)
            if (!t.done() && t.start <= d && d <= t.end)
                ++out[i];
    }
    return out;
}
