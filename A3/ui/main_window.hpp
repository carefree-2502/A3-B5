// 独立版的页签在这里连接。客户名单从录入送到模拟，模拟结束的结果再送去保存和统计。
// 相关接口：MainWindow、recordsPage、tabWidget。

#pragma once

#include <QMainWindow>
#include <QSqlDatabase>

class QTabWidget;
class QWidget;

namespace a3 {

class RecordsStatisticsPage;

// 业务主窗口：组装客户录入、银行模拟、记录与统计、个人账号四个页签。
class MainWindow : public QMainWindow {
    Q_OBJECT

public:
    struct Pages {
        QWidget* customerInputPage = nullptr;
        QWidget* simulationPage = nullptr;
        QWidget* accountPage = nullptr;
    };

    explicit MainWindow(QSqlDatabase database, QWidget* parent = nullptr);
    MainWindow(QSqlDatabase database, const Pages& pages, QWidget* parent = nullptr);

    RecordsStatisticsPage* recordsPage() const;
    QTabWidget* tabWidget() const;

private:
    QTabWidget* tabs_ = nullptr;
    RecordsStatisticsPage* recordsPage_ = nullptr;
};

} // namespace a3
