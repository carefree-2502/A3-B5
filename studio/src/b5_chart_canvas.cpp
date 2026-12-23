// 左边按生成数量画总长度，右边比较中位耗时。对数刻度用来同时看清差异很大的数，原始值见表格。

#include "b5_chart_canvas.hpp"

#include "solver/assignment_solver.hpp"

#include <QFont>
#include <QPainter>

#include <algorithm>
#include <cmath>
#include <vector>

namespace studio {

B5ChartCanvas::B5ChartCanvas(QQuickItem* parent) : QQuickPaintedItem(parent) {
    setAntialiasing(true);
    setRenderTarget(QQuickPaintedItem::FramebufferObject);
}

void B5ChartCanvas::setController(B5Controller* controller) {
    if (controller_ == controller) {
        return;
    }
    if (controller_ != nullptr) {
        disconnect(controller_, nullptr, this, nullptr);
    }
    controller_ = controller;
    if (controller_ != nullptr) {
        connect(controller_, &B5Controller::chartDataUpdated, this, [this]() { update(); });
        connect(controller_, &B5Controller::benchmarkChanged, this, [this]() { update(); });
    }
    emit controllerChanged();
    update();
}

void B5ChartCanvas::setLogScale(bool enabled) {
    if (logScale_ == enabled) {
        return;
    }
    logScale_ = enabled;
    emit logScaleChanged();
    update();
}

void B5ChartCanvas::paint(QPainter* painter) {
    painter->setRenderHint(QPainter::Antialiasing, true);
    painter->setRenderHint(QPainter::TextAntialiasing, true);

    const QRectF bounds(0.0, 0.0, width(), height());
    painter->fillRect(bounds, QColor(QStringLiteral("#FFFFFF")));

    if (controller_ == nullptr) {
        return;
    }
    const auto& report = controller_->performanceReport();
    if (report.rows.empty()) {
        return;
    }

    const qreal outerPadX = 22.0;
    const qreal outerPadY = 16.0;
    const qreal centerGap = 44.0;
    const qreal halfW = std::max(180.0, (bounds.width() - outerPadX * 2.0 - centerGap) * 0.5);
    const QRectF leftPanel(outerPadX, outerPadY, halfW, bounds.height() - outerPadY * 2.0);
    const QRectF rightPanel(leftPanel.right() + centerGap, outerPadY, halfW,
                            bounds.height() - outerPadY * 2.0);

    const qreal splitX = leftPanel.right() + centerGap * 0.5;
    painter->setPen(QPen(QColor(QStringLiteral("#E6E2D8")), 1.0));
    painter->drawLine(QPointF(splitX, outerPadY), QPointF(splitX, bounds.height() - outerPadY));

    auto shortName = [](b5::SolveMode mode) -> QString {
        switch (mode) {
            case b5::SolveMode::NaiveDfs:
                return QStringLiteral("朴素 DFS");
            case b5::SolveMode::CostPrunedDfs:
                return QStringLiteral("上界剪枝");
            case b5::SolveMode::BranchAndBoundDfs:
                return QStringLiteral("分支限界");
            case b5::SolveMode::BestFirstAStar:
                return QStringLiteral("A* 优先");
        }
        return QStringLiteral("未知");
    };

    auto barColor = [](b5::SolveMode mode) -> QColor {
        switch (mode) {
            case b5::SolveMode::NaiveDfs:
                return QColor(QStringLiteral("#8C877C"));
            case b5::SolveMode::CostPrunedDfs:
                return QColor(QStringLiteral("#2E5E9E"));
            case b5::SolveMode::BranchAndBoundDfs:
                return QColor(QStringLiteral("#246A50"));
            case b5::SolveMode::BestFirstAStar:
                return QColor(QStringLiteral("#D97757"));
        }
        return QColor(QStringLiteral("#246A50"));
    };

    double maxNodes = 1.0;
    double maxTime = 0.01;
    for (const b5::PerformanceRow& row : report.rows) {
        if (row.result.feasible) {
            maxNodes = std::max(maxNodes, static_cast<double>(row.result.generatedNodes));
        }
        if (row.completedRuns > 0) {
            maxTime = std::max(maxTime, row.medianMilliseconds);
        }
    }

    // 切到对数视图只是换了从数值到像素的映射。零值单独返回，不能让没耗时的项目画出一段假柱。
    auto scaledRatio = [&](double value, double maxVal) -> double {
        if (value <= 0.0 || maxVal <= 0.0) {
            return 0.0;
        }
        if (logScale_) {
            const double num = std::log10(1.0 + value * 100.0);
            const double den = std::log10(1.0 + maxVal * 100.0);
            return den > 0.0 ? std::clamp(num / den, 0.03, 1.0) : 0.0;
        }
        return std::clamp(value / maxVal, 0.03, 1.0);
    };

    QFont titleFont(QStringLiteral("Noto Sans SC"));
    titleFont.setPixelSize(13);
    titleFont.setBold(true);
    QFont labelFont(QStringLiteral("Noto Sans SC"));
    labelFont.setPixelSize(12);
    QFont valueFont(QStringLiteral("Noto Sans SC"));
    valueFont.setPixelSize(11);

    auto drawHeader = [&](const QRectF& rect, const QString& title, const QString& sub) {
        painter->setFont(titleFont);
        painter->setPen(QColor(QStringLiteral("#141413")));
        painter->drawText(QRectF(rect.left(), rect.top(), rect.width(), 22.0),
                          Qt::AlignLeft | Qt::AlignVCenter, title);
        painter->setFont(valueFont);
        painter->setPen(QColor(QStringLiteral("#736F66")));
        painter->drawText(QRectF(rect.left(), rect.top(), rect.width(), 22.0),
                          Qt::AlignRight | Qt::AlignVCenter, sub);
        painter->setPen(QPen(QColor(QStringLiteral("#E6E2D8")), 1.0));
        painter->drawLine(QPointF(rect.left(), rect.top() + 28.0),
                          QPointF(rect.right(), rect.top() + 28.0));
    };

    drawHeader(leftPanel, QStringLiteral("状态空间树规模"),
               logScale_ ? QStringLiteral("对数坐标 · 展开 / 剪枝 / 待扩展")
                         : QStringLiteral("线性坐标 · 展开 / 剪枝 / 待扩展"));
    drawHeader(rightPanel, QStringLiteral("中位数求解耗时 (ms)"),
               logScale_ ? QStringLiteral("对数坐标 · 越短越快")
                         : QStringLiteral("线性坐标 · 越短越快"));

    const qreal topOffset = 40.0;
    const qreal rowH = (leftPanel.height() - topOffset - 4.0) / 4.0;
    const qreal barH = std::clamp(rowH * 0.42, 13.0, 20.0);
    const qreal nameW = 68.0;
    const qreal valW = 112.0;

    for (std::size_t i = 0; i < report.rows.size() && i < 4u; ++i) {
        const b5::PerformanceRow& row = report.rows[i];
        const qreal cy = leftPanel.top() + topOffset + (static_cast<qreal>(i) + 0.5) * rowH;
        const qreal barTop = cy - barH * 0.5;
        const QColor color = barColor(row.mode);

        // 左图：节点规模对比
        const qreal lBarX = leftPanel.left() + nameW;
        const qreal lBarMaxW = std::max(40.0, leftPanel.width() - nameW - valW - 10.0);
        painter->setFont(labelFont);
        painter->setPen(QColor(QStringLiteral("#141413")));
        painter->drawText(QRectF(leftPanel.left(), barTop - 2.0, nameW - 6.0, barH + 4.0),
                          Qt::AlignVCenter | Qt::AlignLeft, shortName(row.mode));
        painter->setPen(Qt::NoPen);
        painter->setBrush(QColor(QStringLiteral("#F3F1EA")));
        painter->drawRoundedRect(QRectF(lBarX, barTop, lBarMaxW, barH), 2.0, 2.0);

        if (row.result.feasible) {
            const double totalRatio =
                scaledRatio(static_cast<double>(row.result.generatedNodes), maxNodes);
            const qreal totalW = std::max(6.0, lBarMaxW * totalRatio);
            const double expShare = row.result.generatedNodes > 0
                                        ? static_cast<double>(row.result.expandedNodes) /
                                              static_cast<double>(row.result.generatedNodes)
                                        : 1.0;
            const qreal expW = totalW * expShare;

            // A* 弹出目标时，堆里的节点尚未展开，也没有被剪掉。用灰色单独表示。
            const bool bestFirst = row.mode == b5::SolveMode::BestFirstAStar;
            painter->setBrush(QColor(bestFirst ? QStringLiteral("#CACFD6")
                                               : QStringLiteral("#EDC6C3")));
            painter->drawRoundedRect(QRectF(lBarX, barTop, totalW, barH), 2.0, 2.0);
            painter->setBrush(color);
            painter->drawRoundedRect(QRectF(lBarX, barTop, expW, barH), 2.0, 2.0);

            painter->setFont(valueFont);
            painter->setPen(QColor(QStringLiteral("#57544C")));
            painter->drawText(QRectF(lBarX + lBarMaxW + 10.0, barTop - 2.0, valW, barH + 4.0),
                              Qt::AlignVCenter | Qt::AlignRight,
                              QStringLiteral("%1 / %2 / %3")
                                  .arg(row.result.expandedNodes)
                                  .arg(row.result.prunedBranches)
                                  .arg(row.result.generatedNodes - row.result.expandedNodes -
                                       row.result.prunedBranches));
        } else {
            painter->setFont(valueFont);
            painter->setPen(QColor(QStringLiteral("#C04238")));
            painter->drawText(QRectF(lBarX + 8.0, barTop - 2.0, lBarMaxW, barH + 4.0),
                              Qt::AlignVCenter | Qt::AlignLeft,
                              row.status == b5::PerformanceStatus::TimedOut
                                  ? QStringLiteral("超时中止")
                                  : QStringLiteral("未完成"));
        }

        // 右图：中位数耗时对比
        const qreal rBarX = rightPanel.left() + nameW;
        const qreal rBarMaxW = std::max(40.0, rightPanel.width() - nameW - valW - 10.0);
        painter->setFont(labelFont);
        painter->setPen(QColor(QStringLiteral("#141413")));
        painter->drawText(QRectF(rightPanel.left(), barTop - 2.0, nameW - 6.0, barH + 4.0),
                          Qt::AlignVCenter | Qt::AlignLeft, shortName(row.mode));
        painter->setPen(Qt::NoPen);
        painter->setBrush(QColor(QStringLiteral("#F3F1EA")));
        painter->drawRoundedRect(QRectF(rBarX, barTop, rBarMaxW, barH), 2.0, 2.0);

        if (row.completedRuns > 0 && row.status == b5::PerformanceStatus::Completed) {
            const double ratio = scaledRatio(row.medianMilliseconds, maxTime);
            const qreal w = std::max(6.0, rBarMaxW * ratio);
            painter->setBrush(color);
            painter->drawRoundedRect(QRectF(rBarX, barTop, w, barH), 2.0, 2.0);
            painter->setFont(valueFont);
            painter->setPen(QColor(QStringLiteral("#141413")));
            painter->drawText(QRectF(rBarX + rBarMaxW + 10.0, barTop - 2.0, valW, barH + 4.0),
                              Qt::AlignVCenter | Qt::AlignRight,
                              QStringLiteral("%1 ms").arg(row.medianMilliseconds, 0, 'f', 3));
        } else {
            painter->setFont(valueFont);
            painter->setPen(row.status == b5::PerformanceStatus::TimedOut
                                ? QColor(QStringLiteral("#B8731E"))
                                : QColor(QStringLiteral("#736F66")));
            painter->drawText(QRectF(rBarX + 8.0, barTop - 2.0, rBarMaxW, barH + 4.0),
                              Qt::AlignVCenter | Qt::AlignLeft,
                              row.status == b5::PerformanceStatus::TimedOut
                                  ? QStringLiteral("单次超时")
                                  : QStringLiteral("已取消/失败"));
        }
    }
}

} // namespace studio
