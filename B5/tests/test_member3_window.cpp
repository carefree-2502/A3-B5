// 成员 3 主窗口测试：验证策略选择、后台求解与界面锁定、矩阵修改清除旧结果、错误提示和搜索面板接入。
#include "model/assignment_result.hpp"
#include "model/solve_contract.hpp"
#include "ui/cost_input_page.hpp"
#include "ui/main_window.hpp"
#include "ui/result_page.hpp"

#include <QApplication>
#include <QComboBox>
#include <QCoreApplication>
#include <QElapsedTimer>
#include <QEventLoop>
#include <QLabel>
#include <QPushButton>
#include <QStackedWidget>
#include <QTableWidget>
#include <QThread>

#include <cstdlib>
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

// 等待后台求解结束并处理排队到界面线程的完成回调。
bool waitUntilIdle(const b5::MainWindow& window, int timeoutMs = 10000) {
    QElapsedTimer timer;
    timer.start();
    while (window.isSolving()) {
        if (timer.elapsed() > timeoutMs) {
            return false;
        }
        QCoreApplication::processEvents(QEventLoop::AllEvents, 20);
        QThread::msleep(1);
    }
    return true;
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
    b5::SolveStatus lastStatus = b5::SolveStatus::Failed;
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

    // 修改矩阵后旧结果必须清除，避免把旧分配显示在新矩阵上。
    auto& matrix = control<QTableWidget>(*input, "costMatrix");
    matrix.item(0, 0)->setText(QStringLiteral("0"));
    require(control<QLabel>(*result, "minimumTotalCost").text().isEmpty(),
            "修改矩阵后旧结果应清除");
    require(control<QLabel>(*result, "resultStatus").text() == QStringLiteral("等待求解结果。"),
            "修改矩阵后结果页应回到等待状态");

    // 空单元格无法求解：不进入求解、界面保持可用、结果页显示原因。
    matrix.item(0, 1)->setText(QString());
    solveButton.click();
    require(!window.isSolving() && input->isEnabled(), "空费用矩阵不应进入求解");
    require(control<QLabel>(*result, "resultStatus").text().contains(QStringLiteral("未填写")),
            "应提示尚未填写的单元格");

    // 成员 2 的搜索面板接入点：传入面板后显示它，传回 nullptr 恢复占位。
    auto* searchStack = window.findChild<QStackedWidget*>(QStringLiteral("searchPanelHost"));
    auto* placeholder = window.findChild<QLabel*>(QStringLiteral("searchPlaceholder"));
    require(searchStack != nullptr && placeholder != nullptr, "应预留搜索面板占位区");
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
