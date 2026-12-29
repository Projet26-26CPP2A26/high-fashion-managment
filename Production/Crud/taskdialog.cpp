#include "horloge.h"
#include "taskdialog.h"
#include "dialogskin.h"
#include "productionui.h"
#include <QtWidgets>

TaskDialog::TaskDialog(QWidget *parent, const QString &title, const Task &t, const QVector<Person> &staff,
                       const QVector<Task> &all, const QVector<OrderInfo> &orderList)
    : QDialog(parent), original(t), people(staff), tasks(all), orderInfos(orderList)
{
    setWindowTitle(title);
    setMinimumWidth(480);
    step = new QComboBox;
    step->setEditable(true);
    step->addItems(TaskStore::steps());
    step->setCurrentText(t.step);
    step->lineEdit()->setPlaceholderText("ex. Broderie main");
    start = new QDateEdit(t.start.isValid() ? t.start : Horloge::aujourdhui());
    end = new QDateEdit(t.end.isValid() ? t.end : Horloge::aujourdhui().addDays(7));
    for (auto *d : {start, end}) {
        d->setCalendarPopup(true);
        d->setDisplayFormat("dd/MM/yyyy");
    }
    prio = new QComboBox;
    prio->addItems(TaskStore::priorities());
    prio->setCurrentText(t.priority);
    progress = new QSpinBox;
    progress->setRange(0, 100);
    progress->setSuffix(" %");
    progress->setValue(t.progress);
    progress->setButtonSymbols(QAbstractSpinBox::NoButtons);

    auto *form = new QFormLayout;
    form->setVerticalSpacing(12);
    orderBox = new QComboBox;
    for (const OrderInfo &o : orderInfos)
        orderBox->addItem(o.ref() + "  —  " + o.model +
                              (o.delivery.isValid() ? "  ·  livraison " + ProductionUi::fmt(o.delivery) : QString()),
                          o.id);
    orderBox->setCurrentIndex(std::max(0, orderBox->findData(t.order)));
    form->addRow("Commande", orderBox);
    form->addRow("Étape", step);
    emp = new QComboBox;
    emp->addItem("Non assigné", 0);
    for (const Person &p : people)
        emp->addItem(p.name + "  —  " + p.position + (p.available ? "" : "  (indisponible)"), p.id);
    emp->setCurrentIndex(std::max(0, emp->findData(t.employeeId)));
    auto *suggest = new QPushButton("Suggérer");
    suggest->setCursor(Qt::PointingHandCursor);
    auto *row = new QHBoxLayout;
    row->addWidget(emp, 1);
    row->addWidget(suggest);
    form->addRow("Employé", row);
    hint = ProductionUi::mk("", "muted");
    hint->setWordWrap(true);
    hint->setMinimumHeight(40);
    hint->setAlignment(Qt::AlignLeft | Qt::AlignTop);
    form->addRow("", hint);
    connect(suggest, &QPushButton::clicked, this, [this] { suggestEmployee(); });
    form->addRow("Date début", start);
    form->addRow("Date fin prévue", end);
    form->addRow("Priorité", prio);
    form->addRow("Avancement", progress);

    auto *bb = new QDialogButtonBox(QDialogButtonBox::Ok | QDialogButtonBox::Cancel);
    bb->button(QDialogButtonBox::Ok)->setText("Enregistrer");
    bb->button(QDialogButtonBox::Ok)->setProperty("primary", true);
    bb->button(QDialogButtonBox::Cancel)->setText("Annuler");
    connect(bb, &QDialogButtonBox::accepted, this, &QDialog::accept);
    connect(bb, &QDialogButtonBox::rejected, this, &QDialog::reject);

    auto *lay = new QVBoxLayout(this);
    lay->setContentsMargins(28, 24, 28, 24);
    lay->setSpacing(18);
    auto *head = ProductionUi::mk(title, "section");
    lay->addWidget(head);
    lay->addLayout(form);
    lay->addWidget(bb);
}

Task TaskDialog::result() const
{
    Task t = original;
    t.order = orderBox->currentData().toInt();
    t.step = step->currentText().trimmed();
    t.employeeId = emp->currentData().toInt();
    t.start = start->date();
    t.end = end->date();
    t.priority = prio->currentText();
    t.progress = progress->value();
    return t;
}

void TaskDialog::accept()
{
    if (step->currentText().trimmed().isEmpty()) {
        DialogSkin::warn(this, "Erreur", "L'étape est obligatoire.");
        return;
    }
    if (end->date() < start->date()) {
        DialogSkin::warn(this, "Erreur", "La date de fin prévue doit être après la date de début.");
        return;
    }
    const int id = emp->currentData().toInt();
    for (const Person &p : people)
        if (p.id == id && !p.available && id != original.employeeId) {
            DialogSkin::warn(this, "Employé indisponible", p.name + " est indisponible. Choisissez un autre employé.");
            return;
        }
    const int chosen = orderBox->currentData().toInt();
    for (const OrderInfo &o : orderInfos)
        if (o.id == chosen && o.delivery.isValid() && end->date() > o.delivery) {
            if (!DialogSkin::ask(
                    this, "Livraison dépassée",
                    QString("La fin prévue (%1) est après la livraison de %2 (%3).\nEnregistrer quand même ?")
                        .arg(ProductionUi::fmt(end->date()), o.ref(), ProductionUi::fmt(o.delivery))))
                return;
            break;
        }
    QDialog::accept();
}

void TaskDialog::suggestEmployee()
{
    const QString wanted = step->currentText().trimmed();
    QMap<int, int> open;
    for (const Task &t : tasks)
        if (!t.done() && t.id != original.id)
            ++open[t.employeeId];
    const Person *best = nullptr;
    int bestScore = -100000;
    for (const Person &p : people) {
        if (!p.available)
            continue;
        const bool same = QString::compare(p.specialty, wanted, Qt::CaseInsensitive) == 0;
        const int score = (same ? 100 : 0) - open[p.id] * 10;
        if (score > bestScore) {
            bestScore = score;
            best = &p;
        }
    }
    if (!best) {
        hint->setText("Aucun employé disponible.");
        return;
    }
    emp->setCurrentIndex(emp->findData(best->id));
    const bool same = QString::compare(best->specialty, wanted, Qt::CaseInsensitive) == 0;
    hint->setText(QString("Suggestion : %1 (%2, %3 tâche(s) en cours)")
                      .arg(best->name, same ? "spécialité identique" : "autre spécialité")
                      .arg(open[best->id]));
    adjustSize();
}
