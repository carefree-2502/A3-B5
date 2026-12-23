// 等待后台完成时继续处理界面事件。检查计算期间的编辑状态，以及结束后按钮是否恢复。

// 成员 3 主窗口测试：验证策略选择、后台求解与界面锁定、矩阵修改清除旧结果、错误提示、
// 性能对比页和搜索面板接入。
#include "model/assignment_result.hpp"
#include "model/performance.hpp"
#include "ui/cost_input_page.hpp"
#include "ui/main_window.hpp"
#include "ui/performance_page.hpp"
#include "ui/result_page.hpp"
#include "ui/search_panel.hpp"

#include <QApplication>
#include <QComboBox>
#include <QCoreApplication>
#include <QElapsedTimer>
#include <QEventLoop>
#include <QLabel>
#include <QPushButton>
#include <QSpinBox>
#include <QStackedWidget>
#include <QTableWidget>
#include <QThread>

#include <cstdlib>
#include <functional>
#include <iostream>
#include <stdexcept>

namespace {

void require(bool condition, const char* description) {
    if (!condition) {
        throw std::runtime_error(description);
    }
}

template <typename Widget>
Widget& control(const QWidget& root, const char* name) {
    auto* found = root.findChild<Widget*>(QString::fromLatin1(name));
    require(found != nullptr, name);
    return *found;
}

// 等待条件成立并处理排队到界面线程的事件；超时返回 false。
bool waitUntil(const std::function<bool()>& predicate, int timeoutMs = 10000) {
    QElapsedTimer timer;
    timer.start();
    while (!predicate()) {
        if (timer.elapsed() > timeoutMs) {
            return false;
        }
        QCoreApplication::processEvents(QEventLoop::AllEvents, 20);
        QThread::msleep(1);
    }
    return true;
}

// 等待后台求解或性能对比结束并处理排队到界面线程的完成回调。
bool waitUntilIdle(const b5::MainWindow& window, int timeoutMs = 10000) {
    return waitUntil([&window]() { return !window.isSolving(); }, timeoutMs);
}

void runWindowChecks() {
    b5::MainWindow window;
    b5::CostInputPage* input = window.costInputPage();
    b5::ResultPage* result = window.resultPage();
    require(input != nullptr && result != nullptr, "主窗口必须接入录入页和结果页");

    auto& modeCombo = control<QComboBox>(window, "solveMode");
    auto& solveButton = control<QPushButton>(window, "solveButton");
    auto& cancelButton = control<QPushButton>(window, "cancelButton");
    require(modeCombo.count() == 4, "策略下拉框应有四种策略");
    require(window.currentMode() == b5::SolveMode::BranchAndBoundDfs, "默认策略应为 DFS 分支限界");
    require(solveButton.isEnabled() && !cancelButton.isEnabled(), "空闲时只能求解不能取消");

    int startedCount = 0;
    int finishedCount = 0;
    b5::SolveStatus lastStatus = b5::SolveStatus::NotRun;
    QObject::connect(&window, &b5::MainWindow::solveStarted, &window,
                     [&startedCount](b5::SolveMode) { ++startedCount; });
    QObject::connect(&window, &b5::MainWindow::solveFinished, &window,
                     [&finishedCount, &lastStatus](b5::SolveStatus status) {
                         ++finishedCount;
                         lastStatus = status;
                     });

    QString error;
    require(input->importFile(QStringLiteral("B5/data/assignment.txt"), error),
            "应能导入 4×3 样例");

    // 四种策略都能完成样例并得到最小费用 9，结束后界面恢复可操作。
    for (int index = 0; index < modeCombo.count(); ++index) {
        modeCombo.setCurrentIndex(index);
        solveButton.click();
        require(waitUntilIdle(window), "求解超时");
        require(control<QLabel>(*result, "resultStatus").text().startsWith(QStringLiteral("求解已完成")),
                "每种策略都应成功完成 4×3 样例");
        require(control<QLabel>(*result, "minimumTotalCost").text() == QStringLiteral("9"),
                "四种策略的最小总费用都应为 9");
        require(lastStatus == b5::SolveStatus::Completed, "结束状态应为完成");
        require(input->isEnabled() && solveButton.isEnabled() && !cancelButton.isEnabled(),
                "求解结束后应恢复操作");
        require(finishedCount == index + 1 && startedCount == index + 1, "开始/结束信号次数不对");
    }

    // 修改矩阵后旧结果与搜索面板必须同步清除，避免把旧分配或旧统计显示在新矩阵上。
    auto* defaultSearchPanel = window.findChild<b5::SearchPanel*>();
    require(defaultSearchPanel != nullptr, "主窗口应默认接入成员 2 的搜索面板");
    require(control<QLabel>(*defaultSearchPanel, "visitedNodes").text() != QStringLiteral("0"),
            "求解完成后搜索面板应有非零已访问节点数");

    auto& matrix = control<QTableWidget>(*input, "costMatrix");
    matrix.item(0, 0)->setText(QStringLiteral("0"));
    require(control<QLabel>(*result, "minimumTotalCost").text().isEmpty(),
            "修改矩阵后旧结果应清除");
    require(control<QLabel>(*result, "resultStatus").text() == QStringLiteral("等待求解结果。"),
            "修改矩阵后结果页应回到等待状态");
    require(control<QLabel>(*defaultSearchPanel, "visitedNodes").text() == QStringLiteral("0"),
            "修改矩阵后搜索面板统计应重置");
    require(control<QLabel>(*defaultSearchPanel, "searchStatus").text() ==
                QStringLiteral("等待求解。"),
            "修改矩阵后搜索面板应回到等待状态");

    // 空单元格无法求解：不进入求解、界面保持可用、结果页显示原因。
    matrix.item(0, 1)->setText(QString());
    solveButton.click();
    require(!window.isSolving() && input->isEnabled(), "空费用矩阵不应进入求解");
    require(control<QLabel>(*result, "resultStatus").text().contains(QStringLiteral("未填写")),
            "应提示尚未填写的单元格");

    // 性能对比页：重新导入样例后点击「开始对比」，四种策略都应完成、费用一致且方案合法。
    require(input->importFile(QStringLiteral("B5/data/assignment.txt"), error),
            "应能重新导入 4×3 样例");
    b5::PerformancePage* performance = window.performancePage();
    require(performance != nullptr, "主窗口必须接入性能对比页");
    control<QSpinBox>(window, "benchmarkRepetitions").setValue(2);
    control<QPushButton>(window, "startBenchmark").click();
    require(waitUntil([performance]() { return !performance->isRunning(); }), "性能对比超时");
    const b5::PerformanceReport& benchmark = performance->report();
    require(benchmark.rows.size() == 4u && benchmark.completedCount == 4,
            "四种策略都应完成性能对比");
    require(benchmark.costsAgree && benchmark.commonMinCost == 9,
            "四种策略的最优费用应一致且等于 9");
    require(benchmark.allPlansValid, "四种策略的方案都应通过校验");
    auto& benchmarkTable = control<QTableWidget>(window, "benchmarkTable");
    require(benchmarkTable.rowCount() == 4, "性能对比表应有四行");
    for (int row = 0; row < 4; ++row) {
        require(benchmarkTable.item(row, 2)->text() == QStringLiteral("9"),
                "性能对比表的最优费用应为 9");
        require(benchmarkTable.item(row, 7)->text() == QStringLiteral("合法"),
                "性能对比表的方案校验应为合法");
    }
    require(control<QLabel>(window, "benchmarkSummary")
                .text()
                .contains(QStringLiteral("最优费用一致：9")),
            "性能对比摘要应显示最优费用一致");
    require(input->isEnabled() && solveButton.isEnabled(), "性能对比结束后应恢复操作");

    // 性能对比完成后再修改矩阵，性能对比页的旧结果表与摘要也必须清空。
    matrix.item(0, 0)->setText(QStringLiteral("8"));
    require(performance->report().rows.empty(), "修改矩阵后应清空旧的性能对比报告");
    require(benchmarkTable.item(0, 2)->text() == QStringLiteral("—"),
            "修改矩阵后性能对比表的旧费用应重置为占位符");
    require(control<QLabel>(window, "benchmarkSummary").text().isEmpty(),
            "修改矩阵后性能对比摘要应清空");

    // 成员 2 的搜索面板默认接入；也会保留接入点，可替换或传回 nullptr 恢复占位。
    auto* searchStack = window.findChild<QStackedWidget*>(QStringLiteral("searchPanelHost"));
    auto* placeholder = window.findChild<QLabel*>(QStringLiteral("searchPlaceholder"));
    require(searchStack != nullptr && placeholder != nullptr, "应预留搜索面板占位区");
    auto* defaultPanel = window.findChild<b5::SearchPanel*>();
    require(defaultPanel != nullptr && searchStack->currentWidget() == defaultPanel,
            "主窗口应默认接入成员 2 的搜索面板");
    auto* panel = new QLabel(QStringLiteral("模拟搜索面板"));
    window.setSearchPanel(panel);
    require(searchStack->currentWidget() == panel, "接入的搜索面板应显示在搜索过程页");
    window.setSearchPanel(nullptr);
    require(searchStack->currentWidget() == placeholder, "移除搜索面板后应恢复占位提示");

    window.close();
}

} // namespace

int main(int argc, char* argv[]) {
    QApplication app(argc, argv);
    try {
        runWindowChecks();
    } catch (const std::exception& error) {
        std::cerr << error.what() << '\n';
        return EXIT_FAILURE;
    }
    std::cout << "B5 成员 3 主窗口测试全部通过。\n";
    return EXIT_SUCCESS;
}
