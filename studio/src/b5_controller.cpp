// 矩阵编辑、后台搜索、回放和性能对比在这里衔接。先看 startSolve 如何取副本，接着看 finishSolve。

#include "b5_controller.hpp"

#include "input/cost_input.hpp"
#include "solver/assignment_solver.hpp"

#include <QClipboard>
#include "input_path.hpp"

#include <QCoreApplication>
#include <QDir>
#include <QFileInfo>
#include <QGuiApplication>
#include <QMetaObject>
#include <QUrl>
#include <QVariantMap>

#include <algorithm>
#include <limits>
#include <random>
#include <string>

namespace studio {
namespace {

QString performanceStatusText(b5::PerformanceStatus status) {
    switch (status) {
        case b5::PerformanceStatus::Completed:
            return QStringLiteral("完成");
        case b5::PerformanceStatus::TimedOut:
            return QStringLiteral("超时");
        case b5::PerformanceStatus::Cancelled:
            return QStringLiteral("已取消");
        case b5::PerformanceStatus::Failed:
            return QStringLiteral("失败");
    }
    return QStringLiteral("未知");
}

// 同一条事件同时用于右边的文字和左边的树。计算时从 0 开始编号，给人看的人员号和任务号要加 1。
QString describeEvent(const b5::SearchEvent& ev) {
    switch (ev.kind) {
        case b5::SearchEventKind::EnterNode:
            if (ev.depth == 0) {
                return QStringLiteral("进入根节点（起点），当前费用 0，下界 %1").arg(ev.lowerBound);
            }
            return QStringLiteral("进入深度 %1 节点，累计费用 g=%2")
                .arg(ev.depth)
                .arg(ev.currentCost);
        case b5::SearchEventKind::ChoosePerson:
            return QStringLiteral("任务 %1 → 尝试人员 %2（累计 g=%3，下界 h=%4）")
                .arg(ev.task + 1)
                .arg(ev.person + 1)
                .arg(ev.currentCost)
                .arg(ev.lowerBound);
        case b5::SearchEventKind::Backtrack:
            return QStringLiteral("回溯：撤销任务 %1 对人员 %2 的分配")
                .arg(ev.task + 1)
                .arg(ev.person + 1);
        case b5::SearchEventKind::NewBest:
            return QStringLiteral("找到更好的完整方案，总费用 %1").arg(ev.bestCost);
        case b5::SearchEventKind::Prune:
            if (ev.pruneReason == b5::PruneReason::LowerBound) {
                return QStringLiteral(
                           "下界剪枝：任务 %1 不选人员 %2。已花 %3，剩余至少 %4，合计 %5 ≥ 当前最好 %6。")
                    .arg(ev.task + 1)
                    .arg(ev.person + 1)
                    .arg(ev.currentCost)
                    .arg(ev.lowerBound)
                    .arg(ev.currentCost + ev.lowerBound)
                    .arg(ev.bestCost);
            }
            return QStringLiteral("上界剪枝：任务 %1 不选人员 %2。已花 %3 ≥ 当前最好 %4。")
                .arg(ev.task + 1)
                .arg(ev.person + 1)
                .arg(ev.currentCost)
                .arg(ev.bestCost);
    }
    return QString();
}

QString eventBadgeKind(b5::SearchEventKind kind) {
    switch (kind) {
        case b5::SearchEventKind::EnterNode:
            return QStringLiteral("enter");
        case b5::SearchEventKind::ChoosePerson:
            return QStringLiteral("choose");
        case b5::SearchEventKind::Backtrack:
            return QStringLiteral("backtrack");
        case b5::SearchEventKind::NewBest:
            return QStringLiteral("best");
        case b5::SearchEventKind::Prune:
            return QStringLiteral("prune");
    }
    return QStringLiteral("enter");
}

} // namespace

B5Controller::B5Controller(QObject* parent)
    : QObject(parent), solveStatusText_(QStringLiteral("就绪：选择搜索策略并点击「开始求解」。")),
      replaySummaryText_(QStringLiteral("完成一次求解后，可在此逐步回放状态空间树与剪枝分支。")),
      benchmarkStatus_(QStringLiteral(
          "就绪：点击「开始四策略对比」，对同一份矩阵快照关闭事件记录并重复计时。")) {
    connect(&replayTimer_, &QTimer::timeout, this, [this]() {
        if (!replayPlaying_) {
            replayTimer_.stop();
            return;
        }
        if (replayStep_ < replayTotalSteps()) {
            ++replayStep_;
            updateReplayProjection();
        } else {
            replayPlaying_ = false;
            replayTimer_.stop();
            emit replayChanged();
        }
    });
    replayTimer_.setInterval(replaySpeedMs_);

    // 默认载入4×3 样例，便于启动后立即体验。
    if (!loadSampleMatrix()) {
        resizeMatrix(4, 3);
    }
}

// 读到取消请求和线程退出是两个时刻。控制器析构时先发出停止请求，再等工作线程真正结束。
// 后台仍可能通过 this 读取标记，不能让控制器先销毁，否则会访问已经不存在的对象。
B5Controller::~B5Controller() {
    replayTimer_.stop();
    solveCancel_.store(true);
    benchmarkCancel_.store(true);
    if (solveWorker_.joinable()) {
        solveWorker_.join();
    }
    if (benchmarkWorker_.joinable()) {
        benchmarkWorker_.join();
    }
}

void B5Controller::setSolveMode(int mode) {
    if (solving_.load()) {
        return;
    }
    const int clamped = std::clamp(mode, 0, 3);
    const auto nextMode = static_cast<b5::SolveMode>(clamped);
    if (solveMode_ == nextMode) {
        return;
    }
    // 换策略只清空单次搜索。对比使用同一张矩阵，四行结果依然有效。
    solveMode_ = nextMode;
    clearSearch();
    solveStatusText_ = QStringLiteral("已切换策略，请重新求解。");
    emit solveChanged();
}

QString B5Controller::minTotalCostText() const {
    if (!hasResult_ || !resultOptimal_) {
        return QStringLiteral("—");
    }
    return QString::number(lastResult_.minCost);
}

void B5Controller::setReplaySpeedMs(int ms) {
    const int clamped = std::clamp(ms, 40, 1200);
    if (replaySpeedMs_ == clamped) {
        return;
    }
    replaySpeedMs_ = clamped;
    replayTimer_.setInterval(replaySpeedMs_);
    emit replayChanged();
}

void B5Controller::setBenchmarkRepetitions(int count) {
    const int clamped = std::clamp(count, 1, 20);
    if (benchmarkRepetitions_ == clamped) {
        return;
    }
    benchmarkRepetitions_ = clamped;
    emit benchmarkChanged();
}

void B5Controller::setBenchmarkTimeoutMs(int ms) {
    const int clamped = std::clamp(ms, 100, 600000);
    if (benchmarkTimeoutMs_ == clamped) {
        return;
    }
    benchmarkTimeoutMs_ = clamped;
    emit benchmarkChanged();
}

QVariantList B5Controller::benchmarkRows() const {
    QVariantList list;
    const std::vector<b5::PerformanceRow>& source =
        benchmarkReport_.rows.empty() ? liveBenchmarkRows_ : benchmarkReport_.rows;
    if (source.empty()) {
        const std::vector<b5::SolveMode> modes = {
            b5::SolveMode::NaiveDfs,
            b5::SolveMode::CostPrunedDfs,
            b5::SolveMode::BranchAndBoundDfs,
            b5::SolveMode::BestFirstAStar,
        };
        for (const b5::SolveMode mode : modes) {
            QVariantMap map;
            map.insert(QStringLiteral("modeName"), QString::fromUtf8(b5::solveModeName(mode)));
            map.insert(QStringLiteral("cliName"), QString::fromUtf8(b5::solveModeCliName(mode)));
            map.insert(QStringLiteral("statusText"), QStringLiteral("—"));
            map.insert(QStringLiteral("statusCode"), QStringLiteral("idle"));
            map.insert(QStringLiteral("minCostText"), QStringLiteral("—"));
            map.insert(QStringLiteral("expandedText"), QStringLiteral("—"));
            map.insert(QStringLiteral("prunedText"), QStringLiteral("—"));
            map.insert(QStringLiteral("generatedText"), QStringLiteral("—"));
            map.insert(QStringLiteral("medianText"), QStringLiteral("—"));
            map.insert(QStringLiteral("validText"), QStringLiteral("—"));
            list.append(map);
        }
        return list;
    }

    for (const b5::PerformanceRow& row : source) {
        QVariantMap map;
        map.insert(QStringLiteral("modeName"), QString::fromUtf8(b5::solveModeName(row.mode)));
        map.insert(QStringLiteral("cliName"), QString::fromUtf8(b5::solveModeCliName(row.mode)));
        QString status = performanceStatusText(row.status);
        if (!row.message.empty()) {
            status += QStringLiteral("（%1）").arg(QString::fromStdString(row.message));
        }
        map.insert(QStringLiteral("statusText"), status);
        QString code = QStringLiteral("done");
        if (row.status == b5::PerformanceStatus::TimedOut) {
            code = QStringLiteral("timeout");
        } else if (row.status == b5::PerformanceStatus::Cancelled) {
            code = QStringLiteral("cancelled");
        } else if (row.status == b5::PerformanceStatus::Failed) {
            code = QStringLiteral("failed");
        }
        map.insert(QStringLiteral("statusCode"), code);
        const bool ok = row.result.feasible;
        map.insert(QStringLiteral("minCostText"),
                   ok ? QString::number(row.result.minCost) : QStringLiteral("—"));
        map.insert(QStringLiteral("expandedText"),
                   ok ? QString::number(static_cast<qulonglong>(row.result.expandedNodes))
                      : QStringLiteral("—"));
        map.insert(QStringLiteral("prunedText"),
                   ok ? QString::number(static_cast<qulonglong>(row.result.prunedBranches))
                      : QStringLiteral("—"));
        map.insert(QStringLiteral("generatedText"),
                   ok ? QString::number(static_cast<qulonglong>(row.result.generatedNodes))
                      : QStringLiteral("—"));
        map.insert(QStringLiteral("medianText"),
                   row.completedRuns > 0 ? QString::number(row.medianMilliseconds, 'f', 3)
                                         : QStringLiteral("—"));
        map.insert(QStringLiteral("validText"),
                   ok ? (row.planValid ? QStringLiteral("合法") : QStringLiteral("不合法"))
                      : QStringLiteral("—"));
        list.append(map);
    }
    return list;
}

void B5Controller::resizeMatrix(int rows, int cols) {
    if (solving_.load() || benchmarkRunning_.load()) {
        return;
    }
    // 先按新的行列数逐格重建，用旧列数读取原来的格子。新添的位置默认填 1。
    // 四行三列改成四行四列，第二行起点从下标 3 移到 4，不能简单在末尾多补四个格子。
    const int safeRows = std::clamp(rows, 1, 12);
    const int safeCols = std::clamp(cols, 1, safeRows);
    QStringList nextCells;
    nextCells.reserve(safeRows * safeCols);
    for (int r = 0; r < safeRows; ++r) {
        for (int c = 0; c < safeCols; ++c) {
            if (r < personCount_ && c < taskCount_ && r * taskCount_ + c < matrixCells_.size()) {
                nextCells.append(matrixCells_[r * taskCount_ + c]);
            } else {
                nextCells.append(QStringLiteral("1"));
            }
        }
    }
    personCount_ = safeRows;
    taskCount_ = safeCols;
    matrixCells_ = std::move(nextCells);
    inputNotice_ = QStringLiteral("当前矩阵尺寸：%1 名人员 × %2 项任务（满足 n ≥ m > 0）。")
                       .arg(personCount_)
                       .arg(taskCount_);
    inputNoticeIsError_ = false;
    invalidateResults(QStringLiteral("矩阵尺寸已变更，请重新求解。"));
    emit matrixChanged();
}

// 下标按行展开。只点进格子但没有修改费用时，要保留刚算出来的答案。
void B5Controller::setCellValue(int row, int col, const QString& text) {
    if (solving_.load() || benchmarkRunning_.load()) {
        return;
    }
    if (row < 0 || row >= personCount_ || col < 0 || col >= taskCount_) {
        return;
    }
    // 表格需要区分点进某格与真正改动费用。只有内容变化，之前的答案、树和性能结果才需要一起清掉。
    const int idx = row * taskCount_ + col;
    if (idx < 0 || idx >= matrixCells_.size() || matrixCells_[idx] == text) {
        return;
    }
    matrixCells_[idx] = text;
    invalidateResults(QStringLiteral("费用矩阵已修改，旧结果与统计已同步清除，请重新求解。"));
    emit matrixChanged();
}

QString B5Controller::resolveSampleMatrixPath() const {
    return samplePath(QStringLiteral("B5"), QStringLiteral("assignment.txt"));
}

bool B5Controller::loadSampleMatrix() {
    const QString path = resolveSampleMatrixPath();
    if (path.isEmpty()) {
        inputNotice_ = QStringLiteral("未找到样例文件 B5/data/assignment.txt。");
        inputNoticeIsError_ = true;
        emit matrixChanged();
        return false;
    }
    return importMatrixFile(path);
}

// 先按文件格式读成矩阵，再核对是否能在编辑器里显示。12 行和 12 列是界面限制。
bool B5Controller::importMatrixFile(const QString& fileUrlOrPath) {
    if (solving_.load() || benchmarkRunning_.load()) {
        return false;
    }
    const QString localPath = localPathFromInput(fileUrlOrPath);
    b5::CostMatrix loaded;
    std::string error;
    if (!b5::loadCostMatrixFromFile(localPath.toStdString(), loaded, error)) {
        inputNotice_ = QString::fromStdString(error);
        inputNoticeIsError_ = true;
        emit matrixChanged();
        return false;
    }
    if (loaded.rows() > 12 || loaded.cols() > 12) {
        inputNotice_ = QStringLiteral("可视化编辑网格支持最大 12×12，当前文件为 %1×%2。")
                           .arg(loaded.rows())
                           .arg(loaded.cols());
        inputNoticeIsError_ = true;
        emit matrixChanged();
        return false;
    }
    personCount_ = static_cast<int>(loaded.rows());
    taskCount_ = static_cast<int>(loaded.cols());
    matrixCells_.clear();
    matrixCells_.reserve(personCount_ * taskCount_);
    for (int r = 0; r < personCount_; ++r) {
        for (int c = 0; c < taskCount_; ++c) {
            matrixCells_.append(QString::number(
                loaded.at(static_cast<std::size_t>(r), static_cast<std::size_t>(c))));
        }
    }
    inputNotice_ = QStringLiteral("已导入 %1（%2 名人员 × %3 项任务）。")
                       .arg(QFileInfo(localPath).fileName())
                       .arg(personCount_)
                       .arg(taskCount_);
    inputNoticeIsError_ = false;
    invalidateResults(
        QStringLiteral("已载入新费用矩阵，点击「开始求解」查看分配方案与状态空间树。"));
    emit matrixChanged();
    return true;
}

bool B5Controller::generateRandomMatrix(int rows, int cols, int minCost, int maxCost, int seed) {
    if (solving_.load() || benchmarkRunning_.load()) {
        return false;
    }
    if (rows < 1 || cols < 1 || rows < cols || rows > 12) {
        inputNotice_ = QStringLiteral("随机矩阵要求 1 ≤ 任务数 ≤ 人员数 ≤ 12。");
        inputNoticeIsError_ = true;
        emit matrixChanged();
        return false;
    }
    if (minCost < 0 || maxCost < minCost) {
        inputNotice_ = QStringLiteral("费用范围须满足 0 ≤ 最小费用 ≤ 最大费用。");
        inputNoticeIsError_ = true;
        emit matrixChanged();
        return false;
    }
    std::mt19937 rng(static_cast<std::mt19937::result_type>(seed));
    std::uniform_int_distribution<int> dist(minCost, maxCost);

    personCount_ = rows;
    taskCount_ = cols;
    matrixCells_.clear();
    matrixCells_.reserve(rows * cols);
    for (int i = 0; i < rows * cols; ++i) {
        matrixCells_.append(QString::number(dist(rng)));
    }
    inputNotice_ = QStringLiteral("已生成 %1×%2 随机矩阵（费用 %3–%4，种子 %5，完全可复现）。")
                       .arg(rows)
                       .arg(cols)
                       .arg(minCost)
                       .arg(maxCost)
                       .arg(seed);
    inputNoticeIsError_ = false;
    invalidateResults(QStringLiteral("已生成随机矩阵，点击「开始求解」或「开始四策略对比」。"));
    emit matrixChanged();
    return true;
}

// 表格允许正在编辑的空白值。真正计算前逐格转为整数，报错时指出人员和任务，整张表通过才返回。
std::optional<b5::CostMatrix> B5Controller::buildMatrixSnapshot(QString& error) const {
    if (personCount_ <= 0 || taskCount_ <= 0 || personCount_ < taskCount_) {
        error = QStringLiteral("矩阵尺寸非法：必须满足人员数 n ≥ 任务数 m > 0。");
        return std::nullopt;
    }
    b5::CostMatrix matrix(static_cast<std::size_t>(personCount_),
                          static_cast<std::size_t>(taskCount_));
    for (int r = 0; r < personCount_; ++r) {
        for (int c = 0; c < taskCount_; ++c) {
            const int idx = r * taskCount_ + c;
            const QString cell =
                idx < matrixCells_.size() ? matrixCells_[idx].trimmed() : QString();
            if (cell.isEmpty()) {
                error = QStringLiteral("人员 %1、任务 %2 的费用尚未填写。").arg(r + 1).arg(c + 1);
                return std::nullopt;
            }
            bool ok = false;
            // 先用范围更宽的类型读数。转不出来、费用小于零或者超过 int 能保存的范围，都不能交给求解器。
            // 错误信息里的行列号各加一，对应用户看到的人员和任务。
            const qlonglong val = cell.toLongLong(&ok);
            if (!ok || val < 0 || val > std::numeric_limits<int>::max()) {
                error = QStringLiteral("人员 %1、任务 %2 的费用「%3」须为非负整数。")
                            .arg(r + 1)
                            .arg(c + 1)
                            .arg(cell);
                return std::nullopt;
            }
            matrix.at(static_cast<std::size_t>(r), static_cast<std::size_t>(c)) =
                static_cast<int>(val);
        }
    }
    return matrix;
}

void B5Controller::clearSearch() {
    replayTimer_.stop();
    replayPlaying_ = false;
    replayStep_ = 0;
    hasResult_ = false;
    resultOptimal_ = false;
    lastResult_ = b5::AssignmentResult{};
    assignmentRows_.clear();
    unassignedPersons_.clear();

    replaySummaryText_ = QStringLiteral("等待新一轮求解以生成状态空间树。");
    replayCurrentCostText_ = QStringLiteral("—");
    replayBestCostText_ = QStringLiteral("—");
    replayExpanded_ = 0;
    replayPruned_ = 0;
    replayGenerated_ = 0;
    replayLogItems_.clear();
    emit replayChanged();
    emit treeDataUpdated();
}

void B5Controller::invalidateResults(const QString& reason) {
    // 改动一个格子后，旧的高亮、搜索树和比较表都不能再代表这张矩阵。
    clearSearch();
    solveStatusText_ = reason;
    benchmarkReport_ = b5::PerformanceReport{};
    liveBenchmarkRows_.clear();
    benchmarkSummary_.clear();
    benchmarkStatus_ = QStringLiteral("费用矩阵已变化，请重新开始性能对比。");

    emit solveChanged();
    emit benchmarkChanged();
    emit chartDataUpdated();
}

bool B5Controller::startSampleReplay() {
    // 首页和插图共用入口。样例缺失时不能拿编辑区里的旧矩阵冒充样例。
    if (solving_.load() || benchmarkRunning_.load() || !loadSampleMatrix()) {
        return false;
    }
    setSolveMode(static_cast<int>(b5::SolveMode::BranchAndBoundDfs));
    return startSolve();
}

// 开始前先确认没有另一轮搜索或比较。检查通过才清旧状态，这样输入错误不会启动一个空线程。
bool B5Controller::startSolve() {
    if (solving_.load() || benchmarkRunning_.load()) {
        return false;
    }
    QString error;
    const auto snapshot = buildMatrixSnapshot(error);
    if (!snapshot.has_value()) {
        inputNotice_ = error;
        inputNoticeIsError_ = true;
        solveStatusText_ = QStringLiteral("无法开始求解：%1").arg(error);
        emit matrixChanged();
        emit solveChanged();
        return false;
    }

    if (solveWorker_.joinable()) {
        solveWorker_.join();
    }

    clearSearch();
    solvedSnapshot_ = *snapshot;
    solveCancel_.store(false);
    solving_.store(true);
    const b5::SolveMode mode = solveMode_;
    solveStatusText_ =
        QStringLiteral("正在后台线程求解（%1）…").arg(QString::fromUtf8(b5::solveModeName(mode)));
    emit solveChanged();

    // 后台只读本轮副本，不直接访问 QML 单元格。结束后通过事件队列回到界面线程。
    // 启动工作线程时按值带走本轮矩阵和策略，取消请求则从控制器的原子标记读取。
    // 算完把结果排进控制器所属线程的事件队列。后台不直接改控件，主线程可以继续处理用户输入。
    const b5::CostMatrix workerSnapshot = solvedSnapshot_;
    solveWorker_ = std::thread([this, workerSnapshot, mode]() {
        b5::SolveOptions options;
        options.recordEvents = true;
        // 上限只影响可回放的前缀。实际搜索仍会继续，结束后的最优费用和节点总数来自整个过程。
        options.maxEvents = 2048;
        options.shouldCancel = [this]() { return solveCancel_.load(); };
        const b5::AssignmentResult result = b5::solveAssignment(workerSnapshot, mode, options);
        QMetaObject::invokeMethod(
            this, [this, result, mode]() { finishSolve(result, mode); }, Qt::QueuedConnection);
    });
    return true;
}

// 点击取消只是发出请求。后台在检查点读到标记后自行返回，不能从界面线程强行释放正在访问的对象。
void B5Controller::cancelSolve() {
    if (!solving_.load()) {
        return;
    }
    solveCancel_.store(true);
    solveStatusText_ = QStringLiteral("已请求取消，等待求解器在节点入口停止…");
    emit solveChanged();
}

// 这里是主线程。只有正常完成且有可行解才展示最优分配。独立核对人员和费用在四策略比较时进行。
void B5Controller::finishSolve(const b5::AssignmentResult& result, b5::SolveMode mode) {
    if (solveWorker_.joinable()) {
        solveWorker_.join();
    }
    solving_.store(false);
    solveCancel_.store(false);
    lastResult_ = result;
    hasResult_ = true;
    resultOptimal_ = (result.status == b5::SolveStatus::Completed && result.feasible);

    assignmentRows_.clear();
    unassignedPersons_.clear();

    // 结果数组以任务为下标，里面存选到的人员。把两个编号转成人习惯的形式，再取对应的单项费用。
    // 数值相同的格子可能很多，显示分配要认行和列，不能只找价格。
    if (resultOptimal_) {
        std::vector<bool> used(solvedSnapshot_.rows(), false);
        for (std::size_t t = 0; t < result.taskToPerson.size(); ++t) {
            const std::size_t p = result.taskToPerson[t];
            if (p < used.size()) {
                used[p] = true;
            }
            QVariantMap row;
            row.insert(QStringLiteral("taskIndex"), static_cast<int>(t + 1));
            row.insert(QStringLiteral("personIndex"), static_cast<int>(p + 1));
            row.insert(QStringLiteral("cost"), solvedSnapshot_.at(p, t));
            assignmentRows_.append(row);
        }
        for (std::size_t p = 0; p < used.size(); ++p) {
            if (!used[p]) {
                unassignedPersons_.append(QStringLiteral("人员 %1").arg(p + 1));
            }
        }
        solveStatusText_ =
            QStringLiteral("求解完成（%1）：最小总费用 %2，展开 %3 节点，剪枝 %4 次。")
                .arg(QString::fromUtf8(b5::solveModeName(mode)))
                .arg(result.minCost)
                .arg(result.expandedNodes)
                .arg(result.prunedBranches);
    } else if (result.status == b5::SolveStatus::Cancelled) {
        solveStatusText_ =
            QStringLiteral("求解已被用户取消（已展开 %1 节点）。").arg(result.expandedNodes);
    } else {
        solveStatusText_ = QStringLiteral("求解失败：费用矩阵无效或无可行解。");
    }

    // 先显示缓存中的最后一步。大树可能只记录了前 2048 个动作，不能把前缀当成整棵树。
    replayStep_ = static_cast<int>(lastResult_.events.size());
    updateReplayProjection();
    emit solveChanged();
    emit treeDataUpdated();
}

void B5Controller::playReplay() {
    if (lastResult_.events.empty()) {
        return;
    }
    if (replayStep_ >= replayTotalSteps()) {
        replayStep_ = 0;
        updateReplayProjection();
    }
    replayPlaying_ = true;
    replayTimer_.start(replaySpeedMs_);
    emit replayChanged();
}

void B5Controller::pauseReplay() {
    replayPlaying_ = false;
    replayTimer_.stop();
    emit replayChanged();
}

bool B5Controller::hasRecordedPrune() const {
    // 大树只缓存前一段事件。求解器剪过枝，不代表缓存里一定有这一步。
    return std::any_of(lastResult_.events.begin(), lastResult_.events.end(),
                       [](const auto& e) { return e.kind == b5::SearchEventKind::Prune; });
}

void B5Controller::seekNextPrune() {
    // 第 k 步已经显示 events[k-1]。从下标 k 找起，走到末尾就从头继续找。
    // 已显示第 k 步时，下一个要看的事件在下标 k。到数组末尾就从头找，最多只走一圈。
    // 出现剪枝时把下标加一转回步号。没有任何事件时不会进入循环，自然也不做取余。
    const int count = replayTotalSteps();
    for (int offset = 0; offset < count; ++offset) {
        const int index = (replayStep_ + offset) % count;
        if (lastResult_.events[static_cast<std::size_t>(index)].kind == b5::SearchEventKind::Prune) {
            seekReplay(index + 1);
            return;
        }
    }
}

void B5Controller::stepForward() {
    pauseReplay();
    if (replayStep_ < replayTotalSteps()) {
        ++replayStep_;
        updateReplayProjection();
    }
}

void B5Controller::stepBackward() {
    pauseReplay();
    if (replayStep_ > 0) {
        --replayStep_;
        updateReplayProjection();
    }
}

// 拖动进度条时先暂停，避免定时器同时往前走。这里改的是已播放的条数，不会重新跑算法。
void B5Controller::seekReplay(int step) {
    pauseReplay();
    const int clamped = std::clamp(step, 0, replayTotalSteps());
    if (clamped == replayStep_) {
        return;
    }
    replayStep_ = clamped;
    updateReplayProjection();
}

void B5Controller::resetReplay() {
    pauseReplay();
    replayStep_ = 0;
    updateReplayProjection();
}

// 事件保存了当时的费用、上界和计数。跳回过去时直接取那一步的快照，不能用最终统计代替。
void B5Controller::updateReplayProjection() {
    replayLogItems_.clear();
    if (lastResult_.events.empty()) {
        replayCurrentCostText_ = QStringLiteral("—");
        replayBestCostText_ =
            resultOptimal_ ? QString::number(lastResult_.minCost) : QStringLiteral("—");
        replayExpanded_ = static_cast<int>(lastResult_.expandedNodes);
        replayPruned_ = static_cast<int>(lastResult_.prunedBranches);
        replayGenerated_ = static_cast<int>(lastResult_.generatedNodes);
        replaySummaryText_ = QStringLiteral("当前暂无可回放搜索事件。");
        emit replayChanged();
        emit treeDataUpdated();
        return;
    }

    if (replayStep_ == 0) {
        replayCurrentCostText_ = QStringLiteral("0");
        // 第一个事件还没播放，此时连根节点也没有访问，不能提前显示最终答案。
        replayBestCostText_ = QStringLiteral("—");
        replayExpanded_ = 0;
        replayPruned_ = 0;
        replayGenerated_ = 0;
        replaySummaryText_ =
            QStringLiteral("准备从根节点开始回放（共 %1 条搜索事件%2）。")
                .arg(lastResult_.events.size())
                .arg(lastResult_.eventsTruncated ? QStringLiteral("，已截断") : QString());
    } else {
        // 界面上的步号从一开始，事件数组从零开始。显示第 32 步就取下标 31 的费用、最优值和计数。
        // 这里使用当时的快照。后台已经找到最终答案，也不能把它提前显示在第一步。
        const b5::SearchEvent& current =
            lastResult_.events[static_cast<std::size_t>(replayStep_ - 1)];
        replayCurrentCostText_ = QString::number(current.currentCost);
        replayBestCostText_ =
            current.hasBest ? QString::number(current.bestCost) : QStringLiteral("—");
        replayExpanded_ = static_cast<int>(current.expandedNodes);
        replayPruned_ = static_cast<int>(current.prunedBranches);
        replayGenerated_ = static_cast<int>(current.generatedNodes);
        replaySummaryText_ = QStringLiteral("[%1/%2] %3")
                                 .arg(replayStep_)
                                 .arg(lastResult_.events.size())
                                 .arg(describeEvent(current));
        if (lastResult_.eventsTruncated) {
            replaySummaryText_ += QStringLiteral("（仅回放前 %1 步，完整统计见求解页）")
                                      .arg(replayTotalSteps());
        }

        // 展示最近 40 条事件日志（最新在最上方，方便现场讲解）。
        const int startIdx = std::max(0, replayStep_ - 40);
        for (int i = replayStep_ - 1; i >= startIdx; --i) {
            const b5::SearchEvent& ev = lastResult_.events[static_cast<std::size_t>(i)];
            QVariantMap item;
            item.insert(QStringLiteral("step"), i + 1);
            item.insert(QStringLiteral("kind"), eventBadgeKind(ev.kind));
            item.insert(QStringLiteral("text"), describeEvent(ev));
            replayLogItems_.append(item);
        }
    }

    emit replayChanged();
    emit treeDataUpdated();
}

// 同一快照交给四种策略。每完成一种就单独通知页面，全部结束再核对总费用和方案有效性。
bool B5Controller::startBenchmark() {
    if (solving_.load() || benchmarkRunning_.load()) {
        return false;
    }
    QString error;
    const auto snapshot = buildMatrixSnapshot(error);
    if (!snapshot.has_value()) {
        benchmarkStatus_ = QStringLiteral("无法开始性能对比：%1").arg(error);
        emit benchmarkChanged();
        return false;
    }

    if (benchmarkWorker_.joinable()) {
        benchmarkWorker_.join();
    }

    benchmarkReport_ = b5::PerformanceReport{};
    liveBenchmarkRows_.clear();
    benchmarkSummary_.clear();
    benchmarkCancel_.store(false);
    benchmarkRunning_.store(true);
    benchmarkStatus_ = QStringLiteral("正在后台对比 4 种策略（关闭事件记录，重复 %1 次取中位数）…")
                           .arg(benchmarkRepetitions_);
    emit benchmarkChanged();
    emit chartDataUpdated();

    b5::PerformanceOptions options;
    options.repetitions = benchmarkRepetitions_;
    options.timeoutMilliseconds = static_cast<double>(benchmarkTimeoutMs_);
    // 后台只读本轮副本，不直接访问 QML 单元格。结束后通过事件队列回到界面线程。
    const b5::CostMatrix workerSnapshot = *snapshot;

    // 四种策略在同一个后台比较任务里依次运行。每得到一行就通知主线程，四行完成后再发总报告。
    // 界面逐行出现结果，并不意味着同时开了四个求解线程。
    benchmarkWorker_ = std::thread([this, workerSnapshot, options]() {
        const b5::PerformanceReport report = b5::runPerformanceComparison(
            workerSnapshot, options, [this]() { return benchmarkCancel_.load(); },
            [this](const b5::PerformanceRow& row) {
                QMetaObject::invokeMethod(
                    this, [this, row]() { onBenchmarkRowFinished(row); }, Qt::QueuedConnection);
            });
        QMetaObject::invokeMethod(
            this, [this, report]() { finishBenchmark(report); }, Qt::QueuedConnection);
    });
    return true;
}

void B5Controller::cancelBenchmark() {
    if (!benchmarkRunning_.load()) {
        return;
    }
    benchmarkCancel_.store(true);
    benchmarkStatus_ = QStringLiteral("已请求取消，正在中断当前策略…");
    emit benchmarkChanged();
}

void B5Controller::onBenchmarkRowFinished(const b5::PerformanceRow& row) {
    liveBenchmarkRows_.push_back(row);
    emit benchmarkChanged();
    emit chartDataUpdated();
}

void B5Controller::finishBenchmark(const b5::PerformanceReport& report) {
    if (benchmarkWorker_.joinable()) {
        benchmarkWorker_.join();
    }
    benchmarkRunning_.store(false);
    benchmarkCancel_.store(false);
    benchmarkReport_ = report;
    liveBenchmarkRows_ = report.rows;

    if (report.completedCount == 0) {
        benchmarkSummary_ = QStringLiteral("本次对比没有策略正常完成。");
    } else {
        benchmarkSummary_ =
            QStringLiteral("完成 %1/4 种策略 · %2 · %3%4")
                .arg(report.completedCount)
                .arg(report.costsAgree
                         ? QStringLiteral("最优费用完全一致：%1").arg(report.commonMinCost)
                         : QStringLiteral("注意：各策略最优费用不一致"))
                .arg(report.allPlansValid ? QStringLiteral("方案校验全部合法")
                                          : QStringLiteral("存在不合法方案"))
                .arg(report.hasTiedOptimalPlans ? QStringLiteral(" · 检测到并列最优方案")
                                                : QString());
    }
    benchmarkStatus_ = QStringLiteral(
        "对比完成：可切换线性/对数坐标轴查看差距，或一键复制 Markdown 表格到实验报告。");
    emit benchmarkChanged();
    emit chartDataUpdated();
}

QString B5Controller::copyMarkdownReport() {
    QString md;
    md += QStringLiteral("| 搜索策略 | 状态 | 最优费用 | 展开节点 | 剪枝分支 | 生成节点 | "
                         "中位数耗时 (ms) | 方案校验 |\n");
    md += QStringLiteral("| --- | --- | ---: | ---: | ---: | ---: | ---: | --- |\n");
    for (const QVariant& item : benchmarkRows()) {
        const QVariantMap m = item.toMap();
        md += QStringLiteral("| %1 | %2 | %3 | %4 | %5 | %6 | %7 | %8 |\n")
                  .arg(m.value(QStringLiteral("modeName")).toString(),
                       m.value(QStringLiteral("statusText")).toString(),
                       m.value(QStringLiteral("minCostText")).toString(),
                       m.value(QStringLiteral("expandedText")).toString(),
                       m.value(QStringLiteral("prunedText")).toString(),
                       m.value(QStringLiteral("generatedText")).toString(),
                       m.value(QStringLiteral("medianText")).toString(),
                       m.value(QStringLiteral("validText")).toString());
    }
    if (QClipboard* clipboard = QGuiApplication::clipboard(); clipboard != nullptr) {
        clipboard->setText(md);
    }
    benchmarkStatus_ = QStringLiteral("已复制 Markdown 性能对比表到剪贴板，可直接粘贴到实验报告。");
    emit benchmarkChanged();
    return md;
}

} // namespace studio
