// 树由事件中的人员前缀重建。例如 [2,1] 的父节点是 [2]，两次经过同一前缀只画一个点。

#include "b5_tree_canvas.hpp"

#include <QCursor>
#include <QFont>
#include <QMouseEvent>
#include <QPainter>
#include <QPainterPath>
#include <QWheelEvent>

#include <algorithm>
#include <cmath>
#include <map>

namespace studio {
namespace {

constexpr std::size_t kMaxVisualTreeNodes = 260;

} // namespace

B5TreeCanvas::B5TreeCanvas(QQuickItem* parent) : QQuickPaintedItem(parent) {
    setAntialiasing(true);
    setRenderTarget(QQuickPaintedItem::FramebufferObject);
    setAcceptedMouseButtons(Qt::LeftButton);
    setCursor(Qt::OpenHandCursor);
    setFlag(ItemAcceptsInputMethod, false);
}

void B5TreeCanvas::setController(B5Controller* controller) {
    if (controller_ == controller) {
        return;
    }
    if (controller_ != nullptr) {
        disconnect(controller_, nullptr, this, nullptr);
    }
    controller_ = controller;
    if (controller_ != nullptr) {
        connect(controller_, &B5Controller::treeDataUpdated, this, [this]() {
            rebuildTree();
            if (!userTransformed_) {
                fitTreeToBounds();
            }
            update();
        });
        connect(controller_, &B5Controller::solveChanged, this, [this]() {
            userTransformed_ = false;
            rebuildTree();
            fitTreeToBounds();
            update();
        });
    }
    rebuildTree();
    fitTreeToBounds();
    emit controllerChanged();
    update();
}

void B5TreeCanvas::zoomIn() {
    zoom_ = std::clamp(zoom_ * 1.2, 0.25, 3.0);
    userTransformed_ = true;
    emit viewChanged();
    update();
}

void B5TreeCanvas::zoomOut() {
    zoom_ = std::clamp(zoom_ / 1.2, 0.25, 3.0);
    userTransformed_ = true;
    emit viewChanged();
    update();
}

void B5TreeCanvas::resetView() {
    userTransformed_ = false;
    fitTreeToBounds();
    emit viewChanged();
    update();
}

void B5TreeCanvas::geometryChange(const QRectF& newGeometry, const QRectF& oldGeometry) {
    QQuickPaintedItem::geometryChange(newGeometry, oldGeometry);
    if (!userTransformed_ && !nodes_.empty() && newGeometry.width() > 40.0 &&
        newGeometry.height() > 40.0) {
        fitTreeToBounds();
        update();
    }
}

// 滚轮缩放前记住鼠标落点。同步修正平移量，才能使指针下的节点尽量留在原地。
void B5TreeCanvas::wheelEvent(QWheelEvent* event) {
    const double factor = event->angleDelta().y() > 0 ? 1.15 : (1.0 / 1.15);
    const double nextZoom = std::clamp(zoom_ * factor, 0.25, 3.0);
    const QPointF cursor = event->position();
    const double ratio = nextZoom / zoom_;
    panOffset_ = cursor - (cursor - panOffset_) * ratio;
    zoom_ = nextZoom;
    userTransformed_ = true;
    emit viewChanged();
    update();
    event->accept();
}

void B5TreeCanvas::mousePressEvent(QMouseEvent* event) {
    if (event->button() == Qt::LeftButton) {
        dragging_ = true;
        lastMousePos_ = event->position();
        setCursor(Qt::ClosedHandCursor);
        event->accept();
    }
}

void B5TreeCanvas::mouseMoveEvent(QMouseEvent* event) {
    if (dragging_) {
        const QPointF delta = event->position() - lastMousePos_;
        lastMousePos_ = event->position();
        panOffset_ += delta;
        userTransformed_ = true;
        update();
        event->accept();
    }
}

void B5TreeCanvas::mouseReleaseEvent(QMouseEvent* event) {
    if (event->button() == Qt::LeftButton) {
        dragging_ = false;
        setCursor(Qt::OpenHandCursor);
        event->accept();
    }
}

void B5TreeCanvas::mouseDoubleClickEvent(QMouseEvent* event) {
    resetView();
    event->accept();
}

void B5TreeCanvas::rebuildTree() {
    nodes_.clear();
    truncatedDisplay_ = false;

    if (controller_ == nullptr) {
        return;
    }
    const auto& events = controller_->lastResult().events;
    const int stepLimit = std::clamp(controller_->replayStep(), 0, static_cast<int>(events.size()));
    if (events.empty() || stepLimit == 0) {
        return;
    }

    // 路径前缀 -> 树节点下标，确保每个状态空间树节点唯一对应一条分配前缀。
    std::map<std::vector<std::size_t>, int> pathToId;

    TreeNode root;
    root.id = 0;
    root.parentId = -1;
    root.depth = 0;
    root.onActivePath = true;
    nodes_.push_back(root);
    pathToId[{}] = 0;

    // 同一条分配路径会收到选择、进入、回溯等多次通知。先查路径表，已经画过的节点只更新状态。
    // 路径相同的多个动作归到一个节点上。只要有了人员前缀，就可以通过去掉最后一项找到父节点。
    // 显示上限限制画面规模，不会改变求解器的最优费用和完整统计。
    auto ensureNode = [&](const std::vector<std::size_t>& path) -> int {
        const auto it = pathToId.find(path);
        if (it != pathToId.end()) {
            return it->second;
        }
        // 画布只显示有限数量的节点。到达上限后仍可查看总统计，这个限制不参与任何剪枝判定。
        if (nodes_.size() >= kMaxVisualTreeNodes) {
            truncatedDisplay_ = true;
            return -1;
        }
        std::vector<std::size_t> parentPath = path;
        const std::size_t person = parentPath.back();
        parentPath.pop_back();
        int parentId = 0;
        if (!parentPath.empty()) {
            const auto pit = pathToId.find(parentPath);
            if (pit != pathToId.end()) {
                parentId = pit->second;
            }
        }
        TreeNode node;
        node.id = static_cast<int>(nodes_.size());
        node.parentId = parentId;
        node.depth = path.size();
        node.task = path.size() - 1;
        node.person = person;
        nodes_.push_back(node);
        nodes_[static_cast<std::size_t>(parentId)].children.push_back(node.id);
        pathToId[path] = node.id;
        return node.id;
    };

    int currentBestId = -1;
    std::vector<std::size_t> activePath;

    for (int i = 0; i < stepLimit; ++i) {
        const b5::SearchEvent& ev = events[static_cast<std::size_t>(i)];
        if (ev.path.empty()) {
            nodes_[0].lowerBound = ev.lowerBound;
            activePath.clear();
            continue;
        }

        const int id = ensureNode(ev.path);
        if (id < 0) {
            continue;
        }
        TreeNode& node = nodes_[static_cast<std::size_t>(id)];
        // 回溯事件记录的是退回父节点后的费用，不能把它写到刚离开的子节点上。
        if (ev.kind != b5::SearchEventKind::Backtrack) {
            node.cost = ev.currentCost;
        }
        if (ev.lowerBound > 0) {
            node.lowerBound = ev.lowerBound;
        }

        if (ev.kind == b5::SearchEventKind::Prune) {
            node.isPruned = true;
            node.pruneReason = ev.pruneReason;
            node.bestAtPrune = ev.bestCost;
        } else if (ev.kind == b5::SearchEventKind::NewBest) {
            if (currentBestId >= 0 && static_cast<std::size_t>(currentBestId) < nodes_.size()) {
                nodes_[static_cast<std::size_t>(currentBestId)].isBest = false;
            }
            node.isBest = true;
            currentBestId = id;
        }

        if (ev.kind == b5::SearchEventKind::Backtrack) {
            activePath = ev.path;
            if (!activePath.empty()) {
                activePath.pop_back();
            }
        } else {
            activePath = ev.path;
        }
    }

    // 标记当前激活路径（从当前节点一路回溯到根节点）。
    if (const auto activeIt = pathToId.find(activePath); activeIt != pathToId.end()) {
        int cursor = activeIt->second;
        while (cursor >= 0) {
            nodes_[static_cast<std::size_t>(cursor)].onActivePath = true;
            cursor = nodes_[static_cast<std::size_t>(cursor)].parentId;
        }
    }

    computeSubtreeWidth(0);
    assignPositions(0, 0.0, 108.0, 106.0);
}

// 叶子占一格，父节点占所有孩子宽度之和。这样相邻子树不会抢同一个横坐标。
double B5TreeCanvas::computeSubtreeWidth(int nodeId) {
    TreeNode& node = nodes_[static_cast<std::size_t>(nodeId)];
    if (node.children.empty()) {
        node.unitWidth = 1.0;
        return 1.0;
    }
    double sum = 0.0;
    for (int childId : node.children) {
        sum += computeSubtreeWidth(childId);
    }
    node.unitWidth = std::max(1.0, sum);
    return node.unitWidth;
}

// 横向取子树区间的中点，纵向按深度排列。同一深度对应已经分配了相同数量的任务。
void B5TreeCanvas::assignPositions(int nodeId, double leftX, double pitchX, double levelY) {
    TreeNode& node = nodes_[static_cast<std::size_t>(nodeId)];
    const double centerX = leftX + node.unitWidth * pitchX * 0.5;
    node.pos = QPointF(centerX, static_cast<double>(node.depth) * levelY);

    double childX = leftX;
    for (int childId : node.children) {
        const double w = nodes_[static_cast<std::size_t>(childId)].unitWidth;
        assignPositions(childId, childX, pitchX, levelY);
        childX += w * pitchX;
    }
}

// 宽和高分别算能放下的倍率，取其中较小值，避免纵向放得下而横向被切掉。
void B5TreeCanvas::fitTreeToBounds() {
    if (nodes_.empty() || width() < 40.0 || height() < 40.0) {
        zoom_ = 1.0;
        panOffset_ = QPointF(0.0, 0.0);
        return;
    }
    double minX = nodes_.front().pos.x();
    double maxX = minX;
    double minY = nodes_.front().pos.y();
    double maxY = minY;
    for (const TreeNode& n : nodes_) {
        minX = std::min(minX, n.pos.x());
        maxX = std::max(maxX, n.pos.x());
        minY = std::min(minY, n.pos.y());
        maxY = std::max(maxY, n.pos.y());
    }
    const double treeW = std::max(180.0, (maxX - minX) + 120.0);
    const double treeH = std::max(140.0, (maxY - minY) + 96.0);
    const double topPad = 56.0;
    const double bottomPad = 32.0;
    const double sidePad = 42.0;
    const double availW = std::max(100.0, width() - sidePad * 2.0);
    const double availH = std::max(100.0, height() - topPad - bottomPad);
    zoom_ = std::clamp(std::min(availW / treeW, availH / treeH), 0.30, 1.25);

    const double cx = (minX + maxX) * 0.5;
    const double cy = (minY + maxY) * 0.5;
    const double centerTargetY = topPad + availH * 0.5;
    panOffset_ = QPointF(width() * 0.5 - cx * zoom_, centerTargetY - cy * zoom_);
    emit viewChanged();
}

void B5TreeCanvas::paint(QPainter* painter) {
    painter->setRenderHint(QPainter::Antialiasing, true);
    painter->setRenderHint(QPainter::TextAntialiasing, true);

    const QRectF bounds(0.0, 0.0, width(), height());
    painter->fillRect(bounds, QColor(QStringLiteral("#FAF9F5")));

    // 极轻暖纸建筑点阵底纹
    painter->setPen(QColor(QStringLiteral("#E6E2D8")));
    for (qreal gx = 24.0; gx < bounds.width(); gx += 32.0) {
        for (qreal gy = 24.0; gy < bounds.height(); gy += 32.0) {
            painter->drawPoint(QPointF(gx, gy));
        }
    }

    if (nodes_.empty()) {
        return;
    }

    painter->save();
    painter->translate(panOffset_);
    painter->scale(zoom_, zoom_);

    QFont edgeFont(QStringLiteral("Noto Sans SC"));
    edgeFont.setPixelSize(10);
    QFont nodeTitleFont(QStringLiteral("Noto Sans SC"));
    nodeTitleFont.setPixelSize(11);
    nodeTitleFont.setBold(true);
    QFont nodeSubFont(QStringLiteral("Noto Sans SC"));
    nodeSubFont.setPixelSize(10);

    // 1. 先绘制所有树边（贝塞尔曲线），区分激活路径、剪枝虚线与已回溯边。
    for (const TreeNode& node : nodes_) {
        if (node.parentId < 0) {
            continue;
        }
        const TreeNode& parent = nodes_[static_cast<std::size_t>(node.parentId)];
        QPainterPath path;
        path.moveTo(parent.pos);
        const qreal midY = (parent.pos.y() + node.pos.y()) * 0.5;
        path.cubicTo(QPointF(parent.pos.x(), midY), QPointF(node.pos.x(), midY), node.pos);

        if (node.isPruned) {
            painter->setPen(QPen(QColor(QStringLiteral("#C04238")), 1.6, Qt::DashLine));
        } else if (node.isBest) {
            painter->setPen(QPen(QColor(QStringLiteral("#B8731E")), 2.4));
        } else if (node.onActivePath) {
            painter->setPen(QPen(QColor(QStringLiteral("#246A50")), 2.2));
        } else {
            painter->setPen(QPen(QColor(QStringLiteral("#CCC6B9")), 1.3));
        }
        painter->setBrush(Qt::NoBrush);
        painter->drawPath(path);

        // 边标注放在贝塞尔曲线 t=0.62 处（靠近已展开的子节点侧），避免浅层同级剪枝标签粘连
        const QPointF tagPos = path.pointAtPercent(0.62);
        const QString edgeText = QStringLiteral("T%1→P%2").arg(node.task + 1).arg(node.person + 1);
        painter->setFont(edgeFont);
        const QRectF tagRect(tagPos.x() - 22.0, tagPos.y() - 8.5, 44.0, 17.0);
        painter->setPen(Qt::NoPen);
        painter->setBrush(QColor(QStringLiteral("#FAF9F5")));
        painter->drawRect(tagRect);
        painter->setPen(node.isPruned ? QColor(QStringLiteral("#B33A30"))
                                      : QColor(QStringLiteral("#57544C")));
        painter->drawText(tagRect, Qt::AlignCenter, edgeText);
    }

    for (const TreeNode& node : nodes_) {
        const QPointF p = node.pos;
        if (node.depth == 0) {
            const QRectF r(p.x() - 30.0, p.y() - 16.0, 60.0, 32.0);
            painter->setPen(Qt::NoPen);
            painter->setBrush(QColor(QStringLiteral("#141413")));
            painter->drawRoundedRect(r, 4.0, 4.0);
            painter->setFont(nodeTitleFont);
            painter->setPen(Qt::white);
            painter->drawText(r, Qt::AlignCenter, QStringLiteral("起点"));
            continue;
        }

        const QRectF r(p.x() - 37.0, p.y() - 21.0, 74.0, 42.0);
        QColor fill = QColor(QStringLiteral("#FFFFFF"));
        QColor stroke = QColor(QStringLiteral("#D1CCC0"));
        QColor titleColor = QColor(QStringLiteral("#141413"));
        QColor subColor = QColor(QStringLiteral("#736F66"));

        if (node.isPruned) {
            fill = QColor(QStringLiteral("#FCECEB"));
            stroke = QColor(QStringLiteral("#C04238"));
            titleColor = QColor(QStringLiteral("#9A2D24"));
            subColor = QColor(QStringLiteral("#B33A30"));
        } else if (node.isBest) {
            fill = QColor(QStringLiteral("#FCF2E3"));
            stroke = QColor(QStringLiteral("#B8731E"));
            titleColor = QColor(QStringLiteral("#875210"));
            subColor = QColor(QStringLiteral("#A16214"));
        } else if (node.onActivePath) {
            fill = QColor(QStringLiteral("#E8F4EF"));
            stroke = QColor(QStringLiteral("#246A50"));
            titleColor = QColor(QStringLiteral("#164A37"));
            subColor = QColor(QStringLiteral("#246A50"));
        }

        painter->setPen(
            QPen(stroke, (node.isBest || node.onActivePath || node.isPruned) ? 1.8 : 1.1));
        painter->setBrush(fill);
        painter->drawRoundedRect(r, 4.0, 4.0);

        QString topText;
        QString bottomText;
        if (node.isPruned) {
            topText = QStringLiteral("剪枝");
            bottomText = node.pruneReason == b5::PruneReason::LowerBound
                             ? QStringLiteral("%1+%2≥%3")
                                   .arg(node.cost)
                                   .arg(node.lowerBound)
                                   .arg(node.bestAtPrune)
                             : QStringLiteral("g=%1≥%2").arg(node.cost).arg(node.bestAtPrune);
        } else if (node.isBest) {
            topText = QStringLiteral("当前最好");
            bottomText = QStringLiteral("费用 %1").arg(node.cost);
        } else {
            topText = QStringLiteral("P%1").arg(node.person + 1);
            bottomText = node.lowerBound > 0
                             ? QStringLiteral("g=%1 h=%2").arg(node.cost).arg(node.lowerBound)
                             : QStringLiteral("g=%1").arg(node.cost);
        }

        painter->setFont(nodeTitleFont);
        painter->setPen(titleColor);
        painter->drawText(QRectF(r.left(), r.top() + 3.0, r.width(), 19.0), Qt::AlignCenter,
                          topText);
        painter->setFont(nodeSubFont);
        painter->setPen(subColor);
        painter->drawText(QRectF(r.left(), r.top() + 20.0, r.width(), 18.0), Qt::AlignCenter,
                          bottomText);
    }

    painter->restore();

    QFont legendFont(QStringLiteral("Noto Sans SC"));
    legendFont.setPixelSize(11);
    painter->setFont(legendFont);
    qreal lx = 18.0;
    const qreal ly = 22.0;
    auto drawDot = [&](const QColor& c, const QString& text) {
        painter->setPen(Qt::NoPen);
        painter->setBrush(c);
        painter->drawEllipse(QPointF(lx + 4.0, ly), 3.8, 3.8);
        painter->setPen(QColor(QStringLiteral("#57544C")));
        painter->drawText(QRectF(lx + 12.0, ly - 10.0, 82.0, 20.0),
                          Qt::AlignVCenter | Qt::AlignLeft, text);
        lx += 94.0;
    };
    drawDot(QColor(QStringLiteral("#246A50")), QStringLiteral("当前路径"));
    drawDot(QColor(QStringLiteral("#B8731E")), QStringLiteral("当前最好"));
    drawDot(QColor(QStringLiteral("#C04238")), QStringLiteral("剪枝分支"));
    drawDot(QColor(QStringLiteral("#B7B2A7")), QStringLiteral("其他节点"));

    if (truncatedDisplay_) {
        painter->setPen(QColor(QStringLiteral("#875210")));
        painter->drawText(
            QRectF(18.0, bounds.height() - 28.0, bounds.width() - 36.0, 20.0),
            Qt::AlignVCenter | Qt::AlignLeft,
            QStringLiteral("搜索树较大：画布展示前 260 个节点，完整统计请见上方指标栏。"));
    }
}

} // namespace studio
