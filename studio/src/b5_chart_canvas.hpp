// 左边按生成数量画总长度，右边比较中位耗时。对数刻度用来同时看清差异很大的数，原始值见表格。
// 相关接口：B5ChartCanvas、controller、setController。

#pragma once

#include "b5_controller.hpp"

#include <QQuickPaintedItem>

namespace studio {

// B5 四策略性能对比可视化柱状图画布（纯 C++ QPainter 自绘）：
// 左图对比展开节点数与剪枝分支数，右图对比中位数求解耗时（ms），支持线性/对数坐标切换。
class B5ChartCanvas : public QQuickPaintedItem {
    Q_OBJECT
    Q_PROPERTY(studio::B5Controller* controller READ controller WRITE setController NOTIFY
                   controllerChanged)
    Q_PROPERTY(bool logScale READ logScale WRITE setLogScale NOTIFY logScaleChanged)

public:
    explicit B5ChartCanvas(QQuickItem* parent = nullptr);

    B5Controller* controller() const { return controller_; }
    void setController(B5Controller* controller);

    bool logScale() const { return logScale_; }
    void setLogScale(bool enabled);

    void paint(QPainter* painter) override;

signals:
    void controllerChanged();
    void logScaleChanged();

private:
    B5Controller* controller_ = nullptr;
    bool logScale_ = false;
};

} // namespace studio
