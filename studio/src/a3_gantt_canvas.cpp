// 横轴是从开门起经过的分钟数。到达至开始画等待段，开始至结束画办理段。

#include "a3_gantt_canvas.hpp"

#include <QFont>
#include <QFontMetricsF>
#include <QPainter>
#include <QPainterPath>

#include <algorithm>
#include <cmath>
#include <vector>

namespace studio {

A3GanttCanvas::A3GanttCanvas(QQuickItem* parent) : QQuickPaintedItem(parent) {
    setAntialiasing(true);
    setRenderTarget(QQuickPaintedItem::FramebufferObject);
}

void A3GanttCanvas::setController(A3Controller* controller) {
    if (controller_ == controller) {
        return;
    }
    if (controller_ != nullptr) {
        disconnect(controller_, nullptr, this, nullptr);
    }
    controller_ = controller;
    reconnectController();
    emit controllerChanged();
    update();
}

void A3GanttCanvas::setUseSavedRecords(bool useSaved) {
    if (useSavedRecords_ == useSaved) {
        return;
    }
    useSavedRecords_ = useSaved;
    reconnectController();
    emit modeChanged();
    update();
}

void A3GanttCanvas::reconnectController() {
    if (controller_ == nullptr) {
        return;
    }
    disconnect(controller_, nullptr, this, nullptr);
    if (useSavedRecords_) {
        connect(controller_, &A3Controller::savedCanvasUpdated, this, [this]() { update(); });
        connect(controller_, &A3Controller::recordsChanged, this, [this]() { update(); });
    } else {
        connect(controller_, &A3Controller::simCanvasUpdated, this, [this]() { update(); });
    }
}

void A3GanttCanvas::paint(QPainter* painter) {
    painter->setRenderHint(QPainter::Antialiasing, true);
    painter->setRenderHint(QPainter::TextAntialiasing, true);

    const QRectF bounds(0.0, 0.0, width(), height());
    painter->fillRect(bounds, QColor(QStringLiteral("#FFFFFF")));

    if (controller_ == nullptr) {
        return;
    }

    const std::vector<a3::ServiceRecord>& records =
        useSavedRecords_ ? controller_->savedRecords() : controller_->simulationRecords();

    if (records.empty()) {
        painter->setPen(QColor(QStringLiteral("#736F66")));
        QFont emptyFont(QStringLiteral("Noto Sans SC"));
        emptyFont.setPixelSize(13);
        painter->setFont(emptyFont);
        painter->drawText(
            bounds.adjusted(28.0, 0.0, -28.0, 0.0), Qt::AlignCenter | Qt::TextWordWrap,
            useSavedRecords_
                ? QStringLiteral("该营业日暂无办理记录，保存模拟结果后将在此生成时间轴甘特图。")
                : QStringLiteral("有客户办结后，这里会显示他的排队和"
                                 "办理时间轴。"));
        return;
    }

    const qreal leftMargin = 112.0;
    const qreal rightMargin = 124.0;
    const qreal topMargin = 38.0;
    const qreal bottomMargin = 28.0;
    const QRectF plotRect(leftMargin, topMargin,
                          std::max(120.0, bounds.width() - leftMargin - rightMargin),
                          std::max(80.0, bounds.height() - topMargin - bottomMargin));

    int maxMinute = 10;
    if (!useSavedRecords_) {
        maxMinute = std::max(maxMinute, controller_->displayMinute() + 2);
    }
    for (const a3::ServiceRecord& rec : records) {
        maxMinute = std::max(maxMinute, rec.arrivalMinute + 2);
        if (rec.startMinute.has_value()) {
            maxMinute = std::max(maxMinute, *rec.startMinute + 2);
        }
        if (rec.endMinute.has_value()) {
            maxMinute = std::max(maxMinute, *rec.endMinute + 2);
        }
    }
    const int axisMax = std::max(10, static_cast<int>(std::ceil(maxMinute / 5.0) * 5.0));

    // 先把分钟除以横轴总时长，再乘可用像素宽度。到达、开始和结束都用同一把尺子。
    auto xForMinute = [&](double minute) -> qreal {
        return plotRect.left() + (minute / static_cast<double>(axisMax)) * plotRect.width();
    };

    QFont legendFont(QStringLiteral("Noto Sans SC"));
    legendFont.setPixelSize(11);
    painter->setFont(legendFont);
    qreal lx = plotRect.left();
    auto drawLegend = [&](const QColor& color, const QString& label) {
        painter->setPen(Qt::NoPen);
        painter->setBrush(color);
        painter->drawRoundedRect(QRectF(lx, 12.0, 10.0, 10.0), 2.0, 2.0);
        painter->setPen(QColor(QStringLiteral("#57544C")));
        painter->drawText(QRectF(lx + 15.0, 8.0, 92.0, 18.0), Qt::AlignVCenter | Qt::AlignLeft,
                          label);
        lx += 104.0;
    };
    drawLegend(QColor(QStringLiteral("#DDD8CC")), QStringLiteral("排队等待"));
    drawLegend(QColor(QStringLiteral("#246A50")), QStringLiteral("一般业务办理"));
    drawLegend(QColor(QStringLiteral("#B8731E")), QStringLiteral("特殊业务办理"));

    // 查号后把显示区移到目标所在的一组。只改变画布范围，统计仍然用全天记录。
    // 图里一次能放几行要看高度。查到的客户靠后时，先算出他属于哪一组，再从这一组的开头画。
    // 改变的是显示范围，计算当日统计使用的仍然是整天的记录。
    const auto capacity = static_cast<std::size_t>(std::clamp(plotRect.height() / 23.0, 1.0, 14.0));
    std::size_t first = 0;
    if (useSavedRecords_ && controller_->highlightedTicket() > 0) {
        const auto hit = std::find_if(records.begin(), records.end(), [this](const auto& rec) {
            return rec.ticketNumber == controller_->highlightedTicket();
        });
        if (hit != records.end()) {
            first = static_cast<std::size_t>(hit - records.begin()) / capacity * capacity;
        }
    }
    const std::size_t visibleCount = std::min(records.size() - first, capacity);
    if (records.size() > capacity) {
        painter->setPen(QColor(QStringLiteral("#736F66")));
        painter->drawText(
            QRectF(plotRect.left(), 8.0, bounds.width() - plotRect.left() - 16.0, 18.0),
            Qt::AlignVCenter | Qt::AlignRight,
            QStringLiteral("%1–%2 / %3").arg(first + 1).arg(first + visibleCount).arg(records.size()));
    }

    const int tickCount = 6;
    QFont tickFont(QStringLiteral("Noto Sans SC"));
    tickFont.setPixelSize(11);
    painter->setFont(tickFont);
    for (int i = 0; i <= tickCount; ++i) {
        const int minute = (axisMax * i) / tickCount;
        const qreal x = xForMinute(minute);
        painter->setPen(QPen(QColor(QStringLiteral("#EDEAE2")), 1.0));
        painter->drawLine(QPointF(x, plotRect.top()), QPointF(x, plotRect.bottom()));
        painter->setPen(QColor(QStringLiteral("#736F66")));
        painter->drawText(QRectF(x - 24.0, plotRect.bottom() + 6.0, 48.0, 18.0),
                          Qt::AlignHCenter | Qt::AlignTop, A3Controller::formatMinute(minute));
    }

    // 底部水平坐标基线
    painter->setPen(QPen(QColor(QStringLiteral("#D1CCC0")), 1.0));
    painter->drawLine(QPointF(plotRect.left(), plotRect.bottom()),
                      QPointF(plotRect.right(), plotRect.bottom()));

    const qreal rowStep =
        plotRect.height() / static_cast<qreal>(std::max<std::size_t>(1u, visibleCount));
    const qreal barHeight = std::clamp(rowStep * 0.48, 12.0, 22.0);

    QFont labelFont(QStringLiteral("Noto Sans SC"));
    labelFont.setPixelSize(12);
    QFont barTextFont(QStringLiteral("Noto Sans SC"));
    barTextFont.setPixelSize(12);

    for (std::size_t i = 0; i < visibleCount; ++i) {
        const a3::ServiceRecord& rec = records[first + i];
        const qreal rowTop = plotRect.top() + static_cast<qreal>(i) * rowStep;
        const qreal cy = rowTop + 0.5 * rowStep;
        const qreal barTop = cy - barHeight * 0.5;
        const bool isHighlighted =
            useSavedRecords_ && controller_->highlightedTicket() == rec.ticketNumber;

        // 斑马暖纸底纹或查号高亮底纹
        if (isHighlighted) {
            painter->fillRect(QRectF(8.0, rowTop, bounds.width() - 16.0, rowStep),
                              QColor(QStringLiteral("#FBF0EB")));
        } else if (i % 2 == 1) {
            painter->fillRect(QRectF(8.0, rowTop, bounds.width() - 16.0, rowStep),
                              QColor(QStringLiteral("#FAF9F5")));
        }

        // 左侧号码 + 姓名
        labelFont.setBold(isHighlighted);
        painter->setFont(labelFont);
        painter->setPen(isHighlighted ? QColor(QStringLiteral("#D97757"))
                                      : QColor(QStringLiteral("#141413")));
        const QString leftLabel = QStringLiteral("%1 %2").arg(
            A3Controller::formatTicket(rec.ticketNumber), QString::fromStdString(rec.name));
        painter->drawText(QRectF(12.0, barTop - 2.0, leftMargin - 22.0, barHeight + 4.0),
                          Qt::AlignVCenter | Qt::AlignRight, leftLabel);

        const int currentClock = useSavedRecords_ ? axisMax : controller_->displayMinute();
        const int waitEnd = rec.startMinute.value_or(std::max(rec.arrivalMinute, currentClock));
        const qreal xArrive = xForMinute(rec.arrivalMinute);
        const qreal xWaitEnd = xForMinute(waitEnd);

        if (xWaitEnd > xArrive + 1.0) {
            painter->setPen(Qt::NoPen);
            painter->setBrush(QColor(QStringLiteral("#DDD8CC")));
            painter->drawRoundedRect(
                QRectF(xArrive, barTop + 4.0, xWaitEnd - xArrive, std::max(4.0, barHeight - 8.0)),
                2.0, 2.0);
        }

        if (rec.startMinute.has_value()) {
            const int svcEnd = rec.endMinute.value_or(std::max(*rec.startMinute, currentClock));
            const qreal xStart = xForMinute(*rec.startMinute);
            const qreal xEnd = std::max(xStart + 4.0, xForMinute(svcEnd));
            const QColor fillColor = rec.serviceType == a3::ServiceType::Special
                                         ? QColor(QStringLiteral("#B8731E"))
                                         : QColor(QStringLiteral("#246A50"));
            painter->setPen(isHighlighted ? QPen(QColor(QStringLiteral("#141413")), 1.6)
                                          : Qt::NoPen);
            painter->setBrush(fillColor);
            painter->drawRoundedRect(QRectF(xStart, barTop, xEnd - xStart, barHeight), 3.0, 3.0);

            // 画布和记录表用同一组时刻。开始减到达是等待，结束减开始是办理，两段加起来就是逗留。
            if (rec.endMinute.has_value()) {
                // 没有等待时只标办理时长。有等待时把两段相加，让人可以对着记录表核算逗留时间。
                const int waitM = *rec.startMinute - rec.arrivalMinute;
                const int svcM = *rec.endMinute - *rec.startMinute;
                const int stayM = *rec.endMinute - rec.arrivalMinute;
                const QString note =
                    waitM > 0 ? QStringLiteral("等%1 + 办%2 = %3").arg(waitM).arg(svcM).arg(stayM)
                              : QStringLiteral("办理 %1 分钟").arg(svcM);
                painter->setFont(barTextFont);
                const QFontMetricsF fm(barTextFont);
                const qreal noteW = fm.horizontalAdvance(note) + 6.0;
                const QColor rowBg = isHighlighted
                                         ? QColor(QStringLiteral("#FBF0EB"))
                                         : (i % 2 == 1 ? QColor(QStringLiteral("#FAF9F5"))
                                                       : QColor(QStringLiteral("#FFFFFF")));
                painter->setPen(Qt::NoPen);
                painter->setBrush(rowBg);
                painter->drawRect(QRectF(xEnd + 5.0, barTop + 1.0, noteW, barHeight - 2.0));
                painter->setPen(QColor(QStringLiteral("#57544C")));
                painter->drawText(
                    QRectF(xEnd + 8.0, barTop - 1.0, rightMargin - 12.0, barHeight + 2.0),
                    Qt::AlignVCenter | Qt::AlignLeft, note);
            }
        } else {
            // 仍在排队时画到达时刻圆点
            painter->setPen(Qt::NoPen);
            painter->setBrush(QColor(QStringLiteral("#736F66")));
            painter->drawEllipse(QPointF(xArrive, cy), 3.5, 3.5);
        }
    }

    // 实时模拟当前时刻细虚线与顶部指针标记
    if (!useSavedRecords_ && controller_->displayMinute() > 0 && !controller_->simFinished()) {
        const qreal nowX = xForMinute(controller_->displayMinute());
        painter->setPen(QPen(QColor(QStringLiteral("#D97757")), 1.2, Qt::DashLine));
        painter->drawLine(QPointF(nowX, plotRect.top()), QPointF(nowX, plotRect.bottom()));
        QPainterPath marker;
        marker.moveTo(nowX - 4.0, plotRect.top() - 5.0);
        marker.lineTo(nowX + 4.0, plotRect.top() - 5.0);
        marker.lineTo(nowX, plotRect.top());
        marker.closeSubpath();
        painter->setPen(Qt::NoPen);
        painter->setBrush(QColor(QStringLiteral("#D97757")));
        painter->drawPath(marker);
    }
}

} // namespace studio
