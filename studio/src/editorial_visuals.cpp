#include "editorial_visuals.hpp"

#include <QPainter>
#include <QPainterPath>

#include <algorithm>
#include <cmath>

namespace studio {

StudioEmblem::StudioEmblem(QQuickItem* parent) : QQuickPaintedItem(parent) {
    setAntialiasing(true);
    setRenderTarget(QQuickPaintedItem::FramebufferObject);
}

void StudioEmblem::setKind(const QString& kind) {
    if (kind_ == kind) {
        return;
    }
    kind_ = kind;
    emit kindChanged();
    update();
}

void StudioEmblem::setStrokeColor(const QColor& color) {
    if (strokeColor_ == color) {
        return;
    }
    strokeColor_ = color;
    emit strokeColorChanged();
    update();
}

void StudioEmblem::paint(QPainter* painter) {
    painter->setRenderHint(QPainter::Antialiasing, true);

    const qreal w = width();
    const qreal h = height();
    const qreal s = std::min(w, h);
    const QPointF c(w * 0.5, h * 0.5);

    if (kind_ == QStringLiteral("brand")) {
        // 原创 A3-B5 几何徽标：炭黑圆角方框承载状态分叉路径与有序队列节点，顶点以暖陶红标示最优解。
        const qreal u = s / 28.0;
        const QColor ink(QStringLiteral("#141413"));
        const QColor paper(QStringLiteral("#FAF9F5"));

        painter->save();
        painter->translate((w - s) * 0.5, (h - s) * 0.5);

        // 外轮廓细圆角方框（建筑制图感，区别于星芒标识）
        painter->setPen(
            QPen(ink, std::max(1.4, 1.6 * u), Qt::SolidLine, Qt::RoundCap, Qt::RoundJoin));
        painter->setBrush(paper);
        painter->drawRoundedRect(QRectF(1.8 * u, 1.8 * u, 24.4 * u, 24.4 * u), 6.2 * u, 6.2 * u);

        // 内部状态树分支与底部队列链连线
        const QPointF apex(14.0 * u, 7.6 * u);
        const QPointF leftNode(8.2 * u, 19.2 * u);
        const QPointF rightNode(19.8 * u, 19.2 * u);

        painter->setPen(
            QPen(ink, std::max(1.4, 1.65 * u), Qt::SolidLine, Qt::RoundCap, Qt::RoundJoin));
        painter->drawLine(apex, leftNode);
        painter->drawLine(apex, rightNode);
        painter->drawLine(QPointF(10.8 * u, 19.2 * u), QPointF(16.9 * u, 19.2 * u));

        // 左下：实心炭黑队列方节点
        painter->setPen(Qt::NoPen);
        painter->setBrush(ink);
        painter->drawRoundedRect(QRectF(5.7 * u, 16.7 * u, 5.0 * u, 5.0 * u), 1.4 * u, 1.4 * u);

        // 右下：空心炭黑探索圆节点
        painter->setPen(QPen(ink, std::max(1.4, 1.6 * u)));
        painter->setBrush(paper);
        painter->drawEllipse(rightNode, 2.6 * u, 2.6 * u);

        // 顶部顶点：暖陶红实心最优解节点
        painter->setPen(Qt::NoPen);
        painter->setBrush(strokeColor_);
        painter->drawEllipse(apex, 3.0 * u, 3.0 * u);

        painter->restore();
        return;
    }

    // 分工卡片顶部极简线稿徽标（细炭黑笔触 + 局部陶红点缀）。
    QPen linePen(strokeColor_, 1.55, Qt::SolidLine, Qt::RoundCap, Qt::RoundJoin);
    painter->setPen(linePen);
    painter->setBrush(Qt::NoBrush);

    const QColor accent(QStringLiteral("#D97757"));
    const qreal u = s / 40.0;

    if (kind_ == QStringLiteral("input")) {
        // 账号与客户名录：人物轮廓 + 校验勾选框
        painter->drawEllipse(QPointF(15.0 * u, 13.0 * u), 4.5 * u, 4.5 * u);
        QPainterPath shoulders;
        shoulders.moveTo(7.0 * u, 28.0 * u);
        shoulders.quadTo(15.0 * u, 20.0 * u, 23.0 * u, 28.0 * u);
        painter->drawPath(shoulders);
        painter->drawRoundedRect(QRectF(24.0 * u, 11.0 * u, 10.0 * u, 16.0 * u), 2.5 * u, 2.5 * u);
        painter->setPen(QPen(accent, 1.6, Qt::SolidLine, Qt::RoundCap));
        painter->drawLine(QPointF(26.5 * u, 16.0 * u), QPointF(31.5 * u, 16.0 * u));
        painter->drawLine(QPointF(26.5 * u, 21.0 * u), QPointF(30.0 * u, 21.0 * u));
    } else if (kind_ == QStringLiteral("queue")) {
        // 手写单链表队列：三个节点圆角框 + 指针箭头
        painter->drawRoundedRect(QRectF(4.0 * u, 15.0 * u, 8.0 * u, 10.0 * u), 2.5 * u, 2.5 * u);
        painter->drawRoundedRect(QRectF(16.0 * u, 15.0 * u, 8.0 * u, 10.0 * u), 2.5 * u, 2.5 * u);
        painter->setPen(QPen(accent, 1.6, Qt::SolidLine, Qt::RoundCap));
        painter->drawRoundedRect(QRectF(28.0 * u, 15.0 * u, 8.0 * u, 10.0 * u), 2.5 * u, 2.5 * u);
        painter->setPen(linePen);
        painter->drawLine(QPointF(12.0 * u, 20.0 * u), QPointF(16.0 * u, 20.0 * u));
        painter->drawLine(QPointF(24.0 * u, 20.0 * u), QPointF(28.0 * u, 20.0 * u));
    } else if (kind_ == QStringLiteral("engine")) {
        // 有序事件链表与窗口推进：时钟圆盘 + 事件刻度
        painter->drawEllipse(c, 12.5 * u, 12.5 * u);
        painter->drawLine(c, QPointF(c.x(), c.y() - 7.0 * u));
        painter->setPen(QPen(accent, 1.7, Qt::SolidLine, Qt::RoundCap));
        painter->drawLine(c, QPointF(c.x() + 6.5 * u, c.y() + 3.0 * u));
    } else if (kind_ == QStringLiteral("records")) {
        // SQLite 事务与统计：数据库圆柱 + 柱状统计条
        painter->drawEllipse(QRectF(7.0 * u, 9.0 * u, 15.0 * u, 5.5 * u));
        painter->drawLine(QPointF(7.0 * u, 11.8 * u), QPointF(7.0 * u, 27.0 * u));
        painter->drawLine(QPointF(22.0 * u, 11.8 * u), QPointF(22.0 * u, 27.0 * u));
        painter->drawArc(QRectF(7.0 * u, 24.0 * u, 15.0 * u, 5.5 * u), 180 * 16, 180 * 16);
        painter->setPen(QPen(accent, 1.8, Qt::SolidLine, Qt::RoundCap));
        painter->drawLine(QPointF(27.0 * u, 28.0 * u), QPointF(27.0 * u, 20.0 * u));
        painter->drawLine(QPointF(32.0 * u, 28.0 * u), QPointF(32.0 * u, 14.0 * u));
    } else if (kind_ == QStringLiteral("matrix")) {
        // 一维向量二维费用矩阵：3x3 规整方格 + 对角高亮
        for (int r = 0; r < 3; ++r) {
            for (int col = 0; col < 3; ++col) {
                const QRectF cell((8.0 + col * 8.5) * u, (8.0 + r * 8.5) * u, 6.5 * u, 6.5 * u);
                if (r == col) {
                    painter->setPen(QPen(accent, 1.6));
                } else {
                    painter->setPen(linePen);
                }
                painter->drawRoundedRect(cell, 1.5 * u, 1.5 * u);
            }
        }
    } else if (kind_ == QStringLiteral("tree")) {
        // 状态空间剪枝树：根节点分叉 + 右下剪枝叉号
        const QPointF rootP(20.0 * u, 9.0 * u);
        const QPointF leftP(11.0 * u, 21.0 * u);
        const QPointF rightP(29.0 * u, 21.0 * u);
        const QPointF leafP(7.5 * u, 31.5 * u);
        const QPointF leaf2P(15.5 * u, 31.5 * u);
        painter->drawLine(rootP, leftP);
        painter->drawLine(rootP, rightP);
        painter->drawLine(leftP, leafP);
        painter->drawLine(leftP, leaf2P);
        painter->setBrush(QColor(QStringLiteral("#FAF9F5")));
        painter->drawEllipse(rootP, 3.2 * u, 3.2 * u);
        painter->drawEllipse(leftP, 3.0 * u, 3.0 * u);
        painter->drawEllipse(leafP, 2.6 * u, 2.6 * u);
        painter->drawEllipse(leaf2P, 2.6 * u, 2.6 * u);
        painter->setPen(QPen(accent, 1.7, Qt::SolidLine, Qt::RoundCap));
        painter->drawLine(QPointF(rightP.x() - 3.0 * u, rightP.y() - 3.0 * u),
                          QPointF(rightP.x() + 3.0 * u, rightP.y() + 3.0 * u));
        painter->drawLine(QPointF(rightP.x() + 3.0 * u, rightP.y() - 3.0 * u),
                          QPointF(rightP.x() - 3.0 * u, rightP.y() + 3.0 * u));
    } else if (kind_ == QStringLiteral("core")) {
        // 核心求解与工程基座：双层六边形内核 + 暖陶红中枢点
        QPainterPath hex;
        for (int i = 0; i < 6; ++i) {
            const double angle = (static_cast<double>(i) * 60.0 - 30.0) * 3.141592653589793 / 180.0;
            const QPointF pt(c.x() + std::cos(angle) * 12.2 * u,
                             c.y() + std::sin(angle) * 12.2 * u);
            if (i == 0) {
                hex.moveTo(pt);
            } else {
                hex.lineTo(pt);
            }
        }
        hex.closeSubpath();
        painter->drawPath(hex);
        painter->drawLine(QPointF(c.x(), c.y() - 12.2 * u), c);
        painter->drawLine(QPointF(c.x() - 10.6 * u, c.y() + 6.1 * u), c);
        painter->drawLine(QPointF(c.x() + 10.6 * u, c.y() + 6.1 * u), c);
        painter->setPen(QPen(accent, 1.7));
        painter->setBrush(QColor(QStringLiteral("#FAF9F5")));
        painter->drawEllipse(c, 3.6 * u, 3.6 * u);
    } else {
        // 四策略性能基准：递增折线 + 基准柱
        painter->drawLine(QPointF(7.0 * u, 31.0 * u), QPointF(33.0 * u, 31.0 * u));
        painter->drawRoundedRect(QRectF(9.0 * u, 22.0 * u, 5.0 * u, 9.0 * u), 1.2 * u, 1.2 * u);
        painter->drawRoundedRect(QRectF(17.5 * u, 16.0 * u, 5.0 * u, 15.0 * u), 1.2 * u, 1.2 * u);
        painter->setPen(QPen(accent, 1.6));
        painter->drawRoundedRect(QRectF(26.0 * u, 10.0 * u, 5.0 * u, 21.0 * u), 1.2 * u, 1.2 * u);
    }
}

EditorialImage::EditorialImage(QQuickItem* parent) : QQuickPaintedItem(parent) {
    setAntialiasing(true);
    setRenderTarget(QQuickPaintedItem::FramebufferObject);
}

void EditorialImage::setSource(const QString& source) {
    if (source_ == source) {
        return;
    }
    source_ = source;
    reloadImage();
    emit sourceChanged();
    update();
}

void EditorialImage::setRadius(qreal radius) {
    if (qFuzzyCompare(radius_, radius)) {
        return;
    }
    radius_ = radius;
    emit radiusChanged();
    update();
}

void EditorialImage::setFillMode(const QString& fillMode) {
    if (fillMode_ == fillMode) {
        return;
    }
    fillMode_ = fillMode;
    emit fillModeChanged();
    update();
}

void EditorialImage::setBackdropColor(const QColor& color) {
    if (backdropColor_ == color) {
        return;
    }
    backdropColor_ = color;
    emit backdropColorChanged();
    update();
}

void EditorialImage::setShowBorder(bool showBorder) {
    if (showBorder_ == showBorder) {
        return;
    }
    showBorder_ = showBorder;
    emit showBorderChanged();
    update();
}

void EditorialImage::reloadImage() {
    QString path = source_;
    if (path.startsWith(QStringLiteral("qrc:/"))) {
        path = QStringLiteral(":") + path.mid(4);
    }
    image_ = QImage(path);
}

void EditorialImage::paint(QPainter* painter) {
    painter->setRenderHint(QPainter::Antialiasing, true);
    painter->setRenderHint(QPainter::SmoothPixmapTransform, true);

    const QRectF bounds(0.0, 0.0, width(), height());
    if (bounds.isEmpty()) {
        return;
    }

    QPainterPath clip;
    clip.addRoundedRect(bounds, radius_, radius_);
    painter->setClipPath(clip);
    painter->fillRect(bounds, backdropColor_);

    if (image_.isNull()) {
        return;
    }

    const qreal imgAspect =
        static_cast<qreal>(image_.width()) / static_cast<qreal>(image_.height());
    const qreal boxAspect = bounds.width() / bounds.height();

    if (fillMode_ == QStringLiteral("contain")) {
        // 完整居中适配（灯箱模式绝不裁切插画内容）
        QRectF dstRect = bounds;
        if (imgAspect > boxAspect) {
            const qreal targetH = bounds.width() / imgAspect;
            dstRect.setY((bounds.height() - targetH) * 0.5);
            dstRect.setHeight(targetH);
        } else {
            const qreal targetW = bounds.height() * imgAspect;
            dstRect.setX((bounds.width() - targetW) * 0.5);
            dstRect.setWidth(targetW);
        }
        painter->drawImage(dstRect, image_);
    } else {
        // Aspect-fill 居中裁剪铺满圆角容器
        QRectF srcRect(0.0, 0.0, image_.width(), image_.height());
        if (imgAspect > boxAspect) {
            const qreal newW = image_.height() * boxAspect;
            srcRect.setX((image_.width() - newW) * 0.5);
            srcRect.setWidth(newW);
        } else {
            const qreal newH = image_.width() / boxAspect;
            srcRect.setY((image_.height() - newH) * 0.5);
            srcRect.setHeight(newH);
        }
        painter->drawImage(bounds, image_, srcRect);
    }

    if (showBorder_) {
        painter->setClipping(false);
        painter->setPen(QPen(QColor(20, 20, 19, 20), 1.0));
        painter->setBrush(Qt::NoBrush);
        painter->drawRoundedRect(bounds.adjusted(0.5, 0.5, -0.5, -0.5), radius_, radius_);
    }
}

} // namespace studio
