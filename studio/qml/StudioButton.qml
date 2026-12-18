import QtQuick
import QtQuick.Controls.Basic

// 统一样式按钮：炭黑主操作 / 纸白描边次操作 / 陶红强调 / 危险与轻文本按钮。
// 缩放仅作用于视觉层（background/contentItem），外层命中框始终稳定，杜绝边缘悬停抖动。
Button {
    id: root

    property string variant: "secondary"

    implicitHeight: 38
    leftPadding: 16
    rightPadding: 16
    hoverEnabled: true
    font.family: Theme.fontFamily
    font.pixelSize: 13
    font.weight: (variant === "primary" || variant === "accent") ? Font.DemiBold : Font.Medium
    opacity: enabled ? 1.0 : 0.45

    HoverHandler {
        cursorShape: root.enabled ? Qt.PointingHandCursor : Qt.ArrowCursor
    }

    contentItem: Text {
        text: root.text
        font: root.font
        color: {
            if (root.variant === "primary" || root.variant === "accent" || root.variant === "danger") {
                return "#FFFFFF"
            }
            if (root.variant === "ghost") {
                return (root.down || root.hovered) ? Theme.inkPrimary : Theme.inkSecondary
            }
            return Theme.inkPrimary
        }
        horizontalAlignment: Text.AlignHCenter
        verticalAlignment: Text.AlignVCenter
        elide: Text.ElideRight
        scale: (root.enabled && root.down) ? 0.975 : 1.0
        Behavior on color { ColorAnimation { duration: 110 } }
        Behavior on scale { NumberAnimation { duration: 90; easing.type: Easing.OutCubic } }
    }

    background: Rectangle {
        radius: Theme.radiusControl
        border.width: root.variant === "secondary" ? 1 : 0
        border.color: root.down ? Theme.inkPrimary : (root.hovered ? Theme.inkSecondary : Theme.borderStrong)
        scale: (root.enabled && root.down) ? 0.975 : 1.0
        color: {
            if (root.variant === "primary") {
                return root.down ? Theme.primaryPressed : (root.hovered ? Theme.primaryHover : Theme.primary)
            }
            if (root.variant === "accent") {
                return root.down ? Theme.accentPressed : (root.hovered ? Theme.accentHover : Theme.accent)
            }
            if (root.variant === "danger") {
                return root.down ? "#852820" : (root.hovered ? Theme.dangerHover : Theme.danger)
            }
            if (root.variant === "ghost") {
                return root.down ? Theme.surfacePressed : (root.hovered ? Theme.surfaceSoft : Theme.surfaceSoftClear)
            }
            return root.down ? Theme.surfacePressed : (root.hovered ? Theme.surfaceSoft : Theme.surface)
        }

        Behavior on color {
            ColorAnimation { duration: 120; easing.type: Easing.OutCubic }
        }
        Behavior on border.color {
            ColorAnimation { duration: 120; easing.type: Easing.OutCubic }
        }
        Behavior on scale {
            NumberAnimation { duration: 90; easing.type: Easing.OutCubic }
        }
    }
}
