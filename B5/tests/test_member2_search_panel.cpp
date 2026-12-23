// 把事件交给面板后观察步进和还原。显示路径随事件位置变化，求解结果应保持不变。

#include "solver/assignment_solver.hpp"
#include "ui/search_panel.hpp"

#include <QApplication>
#include <QLabel>
#include <QPlainTextEdit>
#include <QPushButton>
#include <QStringList>
#include <QTableWidget>

#include <cstdlib>
#include <iostream>
#include <stdexcept>
#include <vector>

namespace {

void require(bool condition, const char* description) {
    if (!condition) {
        throw std::runtime_error(description);
    }
}

template <typename Widget>
Widget& control(const QWidget& page, const char* name) {
    auto* found = page.findChild<Widget*>(QString::fromLatin1(name));
    require(found != nullptr, name);
    return *found;
}

std::vector<b5::SearchEvent> makeEvents() {
    std::vector<b5::SearchEvent> events(4);
    events[0].kind = b5::SearchEventKind::EnterNode;
    events[0].depth = 0;
    events[0].expandedNodes = 1;
    events[0].generatedNodes = 1;

    events[1].kind = b5::SearchEventKind::ChoosePerson;
    events[1].task = 0;
    events[1].person = 1;
    events[1].depth = 1;
    events[1].path = {1};
    events[1].currentCost = 2;
    events[1].expandedNodes = 2;
    events[1].generatedNodes = 2;

    events[2].kind = b5::SearchEventKind::NewBest;
    events[2].task = 1;
    events[2].depth = 1;
    events[2].path = {1};
    events[2].currentCost = 2;
    events[2].bestCost = 2;
    events[2].hasBest = true;
    events[2].expandedNodes = 2;
    events[2].generatedNodes = 2;

    events[3].kind = b5::SearchEventKind::Prune;
    events[3].task = 1;
    events[3].person = 0;
    events[3].depth = 2;
    events[3].path = {1, 0};
    events[3].currentCost = 3;
    events[3].bestCost = 2;
    events[3].hasBest = true;
    events[3].pruneReason = b5::PruneReason::LowerBound;
    events[3].expandedNodes = 2;
    events[3].generatedNodes = 3;
    events[3].prunedBranches = 1;
    return events;
}

// 4 人 3 任务、最终访问 4 个节点、最优费用 3 的一组事件，用于复现“先显示最终统计再载入回放”。
std::vector<b5::SearchEvent> makeFinalSummaryEvents() {
    std::vector<b5::SearchEvent> events(8);
    events[0].kind = b5::SearchEventKind::EnterNode;
    events[0].depth = 0;
    events[0].expandedNodes = 1;
    events[0].generatedNodes = 1;

    events[1].kind = b5::SearchEventKind::ChoosePerson;
    events[1].task = 0;
    events[1].person = 1;
    events[1].depth = 1;
    events[1].path = {1};
    events[1].currentCost = 1;
    events[1].expandedNodes = 2;
    events[1].generatedNodes = 2;

    events[2].kind = b5::SearchEventKind::EnterNode;
    events[2].task = 1;
    events[2].depth = 1;
    events[2].path = {1};
    events[2].currentCost = 1;
    events[2].expandedNodes = 2;
    events[2].generatedNodes = 2;

    events[3].kind = b5::SearchEventKind::ChoosePerson;
    events[3].task = 1;
    events[3].person = 2;
    events[3].depth = 2;
    events[3].path = {1, 2};
    events[3].currentCost = 2;
    events[3].expandedNodes = 3;
    events[3].generatedNodes = 3;

    events[4].kind = b5::SearchEventKind::EnterNode;
    events[4].task = 2;
    events[4].depth = 2;
    events[4].path = {1, 2};
    events[4].currentCost = 2;
    events[4].expandedNodes = 3;
    events[4].generatedNodes = 3;

    events[5].kind = b5::SearchEventKind::ChoosePerson;
    events[5].task = 2;
    events[5].person = 3;
    events[5].depth = 3;
    events[5].path = {1, 2, 3};
    events[5].currentCost = 3;
    events[5].expandedNodes = 4;
    events[5].generatedNodes = 4;

    events[6].kind = b5::SearchEventKind::EnterNode;
    events[6].task = 3;
    events[6].depth = 3;
    events[6].path = {1, 2, 3};
    events[6].currentCost = 3;
    events[6].expandedNodes = 4;
    events[6].generatedNodes = 4;

    events[7].kind = b5::SearchEventKind::NewBest;
    events[7].task = 3;
    events[7].depth = 3;
    events[7].path = {1, 2, 3};
    events[7].currentCost = 3;
    events[7].bestCost = 3;
    events[7].hasBest = true;
    events[7].expandedNodes = 4;
    events[7].generatedNodes = 4;
    return events;
}

void runPanelChecks() {
    b5::SearchPanel panel;
    auto& status = control<QLabel>(panel, "searchStatus");
    auto& visited = control<QLabel>(panel, "visitedNodes");
    auto& generated = control<QLabel>(panel, "generatedNodes");
    auto& pruned = control<QLabel>(panel, "prunedNodes");
    auto& currentCost = control<QLabel>(panel, "currentCost");
    auto& bestCost = control<QLabel>(panel, "bestCost");
    auto& pathTable = control<QTableWidget>(panel, "currentPath");
    auto& eventLog = control<QPlainTextEdit>(panel, "eventLog");
    auto& play = control<QPushButton>(panel, "playButton");
    auto& pause = control<QPushButton>(panel, "pauseButton");
    auto& step = control<QPushButton>(panel, "stepButton");
    auto& cancel = control<QPushButton>(panel, "cancelButton");

    require(status.text() == QStringLiteral("等待求解。"), "初始状态应为等待求解");
    require(!play.isEnabled() && !pause.isEnabled() && !step.isEnabled() && !cancel.isEnabled(),
            "初始状态下播放、暂停、单步与取消均应不可用");
    require(pathTable.rowCount() == 0 && eventLog.toPlainText().isEmpty(),
            "初始状态下路径表与事件日志应为空");

    const auto events = makeEvents();
    panel.setMode(b5::SolveMode::BranchAndBoundDfs);
    panel.setEvents(events);
    require(status.text().contains(QStringLiteral("4 条事件")), "载入事件后应显示事件条数");
    require(play.isEnabled() && !pause.isEnabled() && step.isEnabled() && !cancel.isEnabled(),
            "载入事件后播放与单步可用，暂停与取消除外");
    require(pathTable.rowCount() == 0 && visited.text() == QStringLiteral("0"),
            "播放前不应显示路径或统计");

    step.click();
    require(pathTable.rowCount() == 0 && visited.text() == QStringLiteral("1"),
            "进入根节点后已访问节点应为 1 且路径为空");
    step.click();
    require(pathTable.rowCount() == 1, "选人后应出现第一项任务");
    require(pathTable.item(0, 1) && pathTable.item(0, 1)->text() == QStringLiteral("人员 2"),
            "选人后路径应显示对应人员");
    require(bestCost.text() == QStringLiteral("—"), "尚无最优方案时最优费用应显示占位符");
    require(visited.text() == QStringLiteral("2") &&
                currentCost.text() == QStringLiteral("2"),
            "选人后统计与当前费用应更新");
    require(eventLog.toPlainText().contains(QStringLiteral("选人")), "事件日志应记录选人事件");

    step.click();
    require(bestCost.text() == QStringLiteral("2"), "发现更优方案后应显示最优费用");
    step.click();
    require(pathTable.rowCount() == 2, "剪枝事件应展示候选路径长度");
    require(pathTable.item(0, 1) && pathTable.item(0, 1)->text() == QStringLiteral("人员 2") &&
                pathTable.item(1, 1) && pathTable.item(1, 1)->text() == QStringLiteral("人员 1"),
            "剪枝事件路径应显示任务 1 与任务 2 的候选人员");
    require(pruned.text() == QStringLiteral("1") && generated.text() == QStringLiteral("3"),
            "剪枝后统计应更新");
    require(eventLog.toPlainText().contains(QStringLiteral("剪枝（下界）")),
            "事件日志应记录剪枝原因与下界");
    require(!step.isEnabled() && play.isEnabled(), "播放完毕后单步不可用，播放可重新开始");

    panel.setEvents(events);
    require(pathTable.rowCount() == 0 && visited.text() == QStringLiteral("0") &&
                eventLog.toPlainText().isEmpty(),
            "重新载入事件应回到第 0 步");
    step.click();
    step.click();
    require(play.text() == QStringLiteral("继续"), "播放暂停后按钮文字应变为继续");
    play.click();
    require(!play.isEnabled() && pause.isEnabled() && !step.isEnabled(),
            "播放中应禁用播放与单步并启用暂停");
    pause.click();
    require(play.isEnabled() && !pause.isEnabled() && play.text() == QStringLiteral("继续"),
            "暂停后继续可用");
    play.click();
    pause.click();
    step.click();
    require(bestCost.text() == QStringLiteral("2"), "继续播放后可继续单步显示方案");

    panel.setEvents(events, true);
    require(status.text().contains(QStringLiteral("截断")), "事件被截断时应在状态中提示");

    bool cancelRequested = false;
    QObject::connect(&panel, &b5::SearchPanel::cancelRequested, &panel,
                     [&cancelRequested]() { cancelRequested = true; });
    panel.setRunning(true);
    require(cancel.isEnabled() && !play.isEnabled() && !step.isEnabled(),
            "求解中应允许取消并禁用播放控件");
    require(status.text() == QStringLiteral("求解中…"), "求解中状态提示应更新");
    cancel.click();
    require(cancelRequested, "点击取消求解应发出取消信号");
    panel.setRunning(false);
    require(!cancel.isEnabled() && status.text() == QStringLiteral("求解结束。"),
            "求解结束后应禁用取消并更新状态");

    b5::AssignmentResult summary;
    summary.status = b5::SolveStatus::Completed;
    summary.feasible = true;
    summary.minCost = 9;
    summary.expandedNodes = 9;
    summary.prunedBranches = 8;
    summary.generatedNodes = 17;
    panel.setStatistics(summary);
    require(status.text() == QStringLiteral("求解完成。"), "统计更新应显示完成状态");
    require(visited.text() == QStringLiteral("9") && generated.text() == QStringLiteral("17") &&
                pruned.text() == QStringLiteral("8") && bestCost.text() == QStringLiteral("9"),
            "统计更新应显示最终节点数与最优费用");

    summary.status = b5::SolveStatus::Cancelled;
    summary.feasible = false;
    summary.eventsTruncated = true;
    panel.setStatistics(summary);
    require(status.text().contains(QStringLiteral("取消")) &&
                status.text().contains(QStringLiteral("截断")),
            "取消且事件截断时应显示对应提示");

    panel.reset();
    require(status.text() == QStringLiteral("等待求解。") && pathTable.rowCount() == 0 &&
                eventLog.toPlainText().isEmpty() && !play.isEnabled() && !cancel.isEnabled(),
            "重置后应清空面板并恢复初始状态");

    panel.appendEvent(events[1]);
    require(pathTable.rowCount() == 1 &&
                pathTable.item(0, 1)->text() == QStringLiteral("人员 2") &&
                eventLog.toPlainText().contains(QStringLiteral("选人")),
            "实时追加事件应刷新路径与日志");
    require(visited.text() == QStringLiteral("2") && play.isEnabled(),
            "实时追加事件应刷新统计并允许回放");
}

void checkFinalStatisticsSurviveEventLoad() {
    b5::SearchPanel panel;
    auto& status = control<QLabel>(panel, "searchStatus");
    auto& visited = control<QLabel>(panel, "visitedNodes");
    auto& generated = control<QLabel>(panel, "generatedNodes");
    auto& pruned = control<QLabel>(panel, "prunedNodes");
    auto& currentCost = control<QLabel>(panel, "currentCost");
    auto& bestCost = control<QLabel>(panel, "bestCost");
    auto& pathTable = control<QTableWidget>(panel, "currentPath");
    auto& eventLog = control<QPlainTextEdit>(panel, "eventLog");
    auto& play = control<QPushButton>(panel, "playButton");
    auto& step = control<QPushButton>(panel, "stepButton");

    // 按交接文档顺序：先 setStatistics() 显示求解结束后的最终统计，再 setEvents() 载入回放。
    b5::AssignmentResult summary;
    summary.status = b5::SolveStatus::Completed;
    summary.feasible = true;
    summary.minCost = 3;
    summary.expandedNodes = 4;
    summary.generatedNodes = 4;
    summary.prunedBranches = 0;
    panel.setStatistics(summary);
    require(visited.text() == QStringLiteral("4") && generated.text() == QStringLiteral("4") &&
                pruned.text() == QStringLiteral("0") && currentCost.text() == QStringLiteral("0") &&
                bestCost.text() == QStringLiteral("3"),
            "setStatistics() 后应显示最终统计");

    const auto events = makeFinalSummaryEvents();
    panel.setEvents(events);
    require(status.text().contains(QStringLiteral("8 条事件")), "载入事件后应显示事件条数");
    require(visited.text() == QStringLiteral("4") && generated.text() == QStringLiteral("4") &&
                pruned.text() == QStringLiteral("0") && currentCost.text() == QStringLiteral("0") &&
                bestCost.text() == QStringLiteral("3"),
            "setEvents() 不应清空已显示的最终统计");
    require(pathTable.rowCount() == 0 && eventLog.toPlainText().isEmpty(),
            "载入事件只应重置回放进度，路径与日志应回到第 0 步");
    require(play.isEnabled() && step.isEnabled(), "载入事件后应可播放与单步");

    step.click();
    require(visited.text() == QStringLiteral("1") && generated.text() == QStringLiteral("1") &&
                bestCost.text() == QStringLiteral("—"),
            "回放进行中应按当前步显示事件统计");

    while (step.isEnabled()) {
        step.click();
    }
    require(visited.text() == QStringLiteral("4") && generated.text() == QStringLiteral("4") &&
                pruned.text() == QStringLiteral("0") && currentCost.text() == QStringLiteral("0") &&
                bestCost.text() == QStringLiteral("3"),
            "回放结束后应恢复显示最终统计");
    require(pathTable.rowCount() == 3, "回放结束后应显示三项任务的分配路径");
    require(pathTable.item(2, 1) && pathTable.item(2, 1)->text() == QStringLiteral("人员 4"),
            "回放结束后路径应显示任务 3 选中人员 4");
    require(eventLog.toPlainText().contains(QStringLiteral("发现更优方案")),
            "回放结束后日志应包含发现更优方案事件");

    panel.setEvents(std::vector<b5::SearchEvent>{});
    require(visited.text() == QStringLiteral("4") && bestCost.text() == QStringLiteral("3") &&
                status.text().contains(QStringLiteral("没有可播放")),
            "载入空事件列表时也应保留最终统计");

    panel.reset();
    require(visited.text() == QStringLiteral("0") && bestCost.text() == QStringLiteral("—"),
            "reset() 应清空最终统计");
}

} // namespace

int main(int argc, char* argv[]) {
    QApplication app(argc, argv);
    try {
        runPanelChecks();
        checkFinalStatisticsSurviveEventLoad();
    } catch (const std::exception& error) {
        std::cerr << "B5 成员 2 搜索面板测试失败：" << error.what() << '\n';
        return EXIT_FAILURE;
    }
    std::cout << "B5 成员 2 搜索面板测试全部通过。\n";
    return EXIT_SUCCESS;
}
