// 先建父子关系，再从叶子向上统计子树要占多宽，最后给节点分配坐标。平移、缩放不触发求解。
// 实现细节见同目录 b5_tree_canvas.cpp。

#pragma once

#include "b5_controller.hpp"

#include <QPointF>
#include <QQuickPaintedItem>

#include <vector>

namespace studio {

// B5 状态空间搜索树矢量画布（纯 C++ QPainter 自绘）：
// 直接根据 b5::SearchEvent 回放进度实时构建搜索树、计算无重叠层次布局，
// 支持鼠标滚轮缩放、拖拽平移，高亮当前路径、剪枝红叉（含上下界标注）与最优解金环。
class B5TreeCanvas : public QQuickPaintedItem {
    Q_OBJECT
    Q_PROPERTY(studio::B5Controller* controller READ controller WRITE setController NOTIFY
                   controllerChanged)
    Q_PROPERTY(double zoomFactor READ zoomFactor NOTIFY viewChanged)

public:
    explicit B5TreeCanvas(QQuickItem* parent = nullptr);

    B5Controller* controller() const { return controller_; }
    void setController(B5Controller* controller);

    double zoomFactor() const { return zoom_; }

    Q_INVOKABLE void zoomIn();
    Q_INVOKABLE void zoomOut();
    Q_INVOKABLE void resetView();

    void paint(QPainter* painter) override;

signals:
    void controllerChanged();
    void viewChanged();

protected:
    void geometryChange(const QRectF& newGeometry, const QRectF& oldGeometry) override;
    void wheelEvent(QWheelEvent* event) override;
    void mousePressEvent(QMouseEvent* event) override;
    void mouseMoveEvent(QMouseEvent* event) override;
    void mouseReleaseEvent(QMouseEvent* event) override;
    void mouseDoubleClickEvent(QMouseEvent* event) override;

private:
    struct TreeNode {
        int id = 0;
        int parentId = -1;
        std::size_t depth = 0;
        std::size_t task = 0;
        std::size_t person = 0;
        long long cost = 0;
        long long lowerBound = 0;
        long long bestAtPrune = 0;
        bool isPruned = false;
        b5::PruneReason pruneReason = b5::PruneReason::None;
        bool isBest = false;
        bool onActivePath = false;
        std::vector<int> children;
        double unitWidth = 1.0;
        QPointF pos;
    };

    void rebuildTree();
    double computeSubtreeWidth(int nodeId);
    void assignPositions(int nodeId, double leftX, double pitchX, double levelY);
    void fitTreeToBounds();

    B5Controller* controller_ = nullptr;
    std::vector<TreeNode> nodes_;
    bool truncatedDisplay_ = false;
    double zoom_ = 1.0;
    QPointF panOffset_{0.0, 0.0};
    bool userTransformed_ = false;
    bool dragging_ = false;
    QPointF lastMousePos_;
};

} // namespace studio
