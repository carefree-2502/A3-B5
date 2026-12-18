#pragma once

#include "a3_controller.hpp"

#include <QQuickPaintedItem>

namespace studio {

// A3 客户排队与办理甘特时间轴画布（纯 C++ QPainter 矢量自绘）：
// 清晰区分每位客户的「到达 → 等待段（浅灰蓝）→ 办理段（翠绿/暖琥珀）→ 离开」，
// 直观展示等待时间、办理时长与总逗留时间的对应关系。
class A3GanttCanvas : public QQuickPaintedItem {
    Q_OBJECT
    Q_PROPERTY(studio::A3Controller* controller READ controller WRITE setController NOTIFY
                   controllerChanged)
    Q_PROPERTY(
        bool useSavedRecords READ useSavedRecords WRITE setUseSavedRecords NOTIFY modeChanged)

public:
    explicit A3GanttCanvas(QQuickItem* parent = nullptr);

    A3Controller* controller() const { return controller_; }
    void setController(A3Controller* controller);

    bool useSavedRecords() const { return useSavedRecords_; }
    void setUseSavedRecords(bool useSaved);

    void paint(QPainter* painter) override;

signals:
    void controllerChanged();
    void modeChanged();

private:
    void reconnectController();

    A3Controller* controller_ = nullptr;
    bool useSavedRecords_ = false;
};

} // namespace studio
