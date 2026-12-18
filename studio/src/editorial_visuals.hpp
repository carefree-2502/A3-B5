#pragma once

#include <QColor>
#include <QImage>
#include <QQuickPaintedItem>
#include <QString>

namespace studio {

// 品牌与组员分工矢量图标（纯 C++ QPainter 抗锯齿绘制）：
// - "brand"：原创几何节点分叉与队列基座标识（非星芒形态）；
// - "input" / "queue" / "engine" / "records" / "matrix" / "tree" / "bench" / "core"：极简细线条徽标。
class StudioEmblem : public QQuickPaintedItem {
    Q_OBJECT
    Q_PROPERTY(QString kind READ kind WRITE setKind NOTIFY kindChanged)
    Q_PROPERTY(QColor strokeColor READ strokeColor WRITE setStrokeColor NOTIFY strokeColorChanged)

public:
    explicit StudioEmblem(QQuickItem* parent = nullptr);

    QString kind() const { return kind_; }
    void setKind(const QString& kind);

    QColor strokeColor() const { return strokeColor_; }
    void setStrokeColor(const QColor& color);

    void paint(QPainter* painter) override;

signals:
    void kindChanged();
    void strokeColorChanged();

private:
    QString kind_ = QStringLiteral("brand");
    QColor strokeColor_ = QColor(QStringLiteral("#D97757"));
};

// 圆角编辑插画画布（纯 C++ QPainter 高品质缩放与抗锯齿圆角裁剪）：
// 支持 cover（铺满裁剪）与 contain（完整居中适配）两种模式，供轮播卡片与灯箱大图复用。
class EditorialImage : public QQuickPaintedItem {
    Q_OBJECT
    Q_PROPERTY(QString source READ source WRITE setSource NOTIFY sourceChanged)
    Q_PROPERTY(qreal radius READ radius WRITE setRadius NOTIFY radiusChanged)
    Q_PROPERTY(QString fillMode READ fillMode WRITE setFillMode NOTIFY fillModeChanged)
    Q_PROPERTY(
        QColor backdropColor READ backdropColor WRITE setBackdropColor NOTIFY backdropColorChanged)
    Q_PROPERTY(bool showBorder READ showBorder WRITE setShowBorder NOTIFY showBorderChanged)

public:
    explicit EditorialImage(QQuickItem* parent = nullptr);

    QString source() const { return source_; }
    void setSource(const QString& source);

    qreal radius() const { return radius_; }
    void setRadius(qreal radius);

    QString fillMode() const { return fillMode_; }
    void setFillMode(const QString& fillMode);

    QColor backdropColor() const { return backdropColor_; }
    void setBackdropColor(const QColor& color);

    bool showBorder() const { return showBorder_; }
    void setShowBorder(bool showBorder);

    void paint(QPainter* painter) override;

signals:
    void sourceChanged();
    void radiusChanged();
    void fillModeChanged();
    void backdropColorChanged();
    void showBorderChanged();

private:
    void reloadImage();

    QString source_;
    qreal radius_ = 20.0;
    QString fillMode_ = QStringLiteral("cover");
    QColor backdropColor_ = QColor(QStringLiteral("#EFECE4"));
    bool showBorder_ = true;
    QImage image_;
};

} // namespace studio
