#pragma once
#include <QMainWindow>
#include <QVector>
#include <functional>

class ActivityStore;
class EmployeesPage;
class ModulePage;
class QButtonGroup;
class QFrame;
class QLabel;
class QLineEdit;
class QStackedWidget;
class QVBoxLayout;

class MainWindow : public QMainWindow {
    Q_OBJECT
public:
    explicit MainWindow(ActivityStore &store, QWidget *parent = nullptr);
    bool ready() const;
    void logout();
    void openModule(int index);
    ModulePage *module(int index);
    int moduleCount() const;

signals:
    void closed(bool logout);

protected:
    void closeEvent(QCloseEvent *event) override;

private:
    class Entry {
    public:
        QString title;
        std::function<ModulePage *()> create;
        ModulePage *page = nullptr;
    };
    QFrame *buildSidebar();
    QFrame *buildTitleBar();
    void addModule(const QString &title, int icon, const std::function<ModulePage *()> &create);
    void showSection(int index);
    void showHelp();
    void openNotification(const QString &subject);
    void updateDate();

    QVector<Entry> m_modules;
    EmployeesPage *m_employees;
    QButtonGroup *m_group;
    QFrame *m_sidebar;
    QVBoxLayout *m_moduleButtons;
    QStackedWidget *m_bars, *m_pages;
    QLabel *m_title, *m_subtitle, *m_date;
    QLineEdit *m_search;
    int m_current = -1;
    bool m_logout = false, m_leaving = false;
};
