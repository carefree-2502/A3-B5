// 下拉框显示文字，业务层收到的是选项编号。改变选项顺序时要一起核对对应的枚举值。

import QtQuick
import QtQuick.Controls.Basic

// 统一样式下拉选择框：纸白背景、悬停与按压反馈、浅色弹出菜单。
ComboBox {
    id: root

    implicitHeight: 36
    hoverEnabled: true
    font.family: Theme.fontFamily
    font.pixelSize: 13
    opacity: enabled ? 1.0 : 0.45

    HoverHandler {
        cursorShape: root.enabled ? Qt.PointingHandCursor : Qt.ArrowCursor
    }

    indicator: Text {
        x: root.width - width - 11
        y: (root.height - height) / 2
        text: "▾"
        color: root.down ? Theme.inkPrimary : Theme.inkSecondary
        font.pixelSize: 12
    }

    contentItem: Text {
        leftPadding: 12
        rightPadding: 28
        text: root.displayText
        font: root.font
        color: Theme.inkPrimary
        verticalAlignment: Text.AlignVCenter
        elide: Text.ElideRight
    }

    background: Rectangle {
        radius: Theme.radiusControl
        color: root.down ? Theme.surfacePressed : (root.hovered ? Theme.surfaceSoft : Theme.surface)
        border.width: (root.down || root.popup.visible) ? 1.5 : 1
        border.color: (root.down || root.popup.visible) ? Theme.inkPrimary : (root.hovered ? Theme.inkSecondary : Theme.borderStrong)
        scale: (root.enabled && root.down) ? 0.985 : 1.0
        Behavior on color { ColorAnimation { duration: 120 } }
        Behavior on border.color { ColorAnimation { duration: 120 } }
        Behavior on scale { NumberAnimation { duration: 90; easing.type: Easing.OutCubic } }
    }

    delegate: ItemDelegate {
        id: itemDel
        width: root.popup.width - 8
        implicitHeight: 34
        highlighted: root.highlightedIndex === index

        HoverHandler {
            cursorShape: Qt.PointingHandCursor
        }

        contentItem: Text {
            text: modelData
            color: (root.currentIndex === index || itemDel.down) ? Theme.inkPrimary : Theme.inkSecondary
            font.family: Theme.fontFamily
            font.pixelSize: 13
            font.weight: root.currentIndex === index ? Font.DemiBold : Font.Normal
            elide: Text.ElideRight
            verticalAlignment: Text.AlignVCenter
        }

        background: Rectangle {
            radius: 7
            color: itemDel.down
                   ? Theme.surfacePressed
                   : (itemDel.hovered || itemDel.highlighted ? Theme.surfaceSoft : Theme.surfaceSoftClear)
            Behavior on color { ColorAnimation { duration: 100 } }
        }
    }

    popup: Popup {
        y: root.height + 4
        width: root.width
        implicitHeight: contentItem.implicitHeight + 8
        padding: 4

        background: Rectangle {
            radius: 12
            color: Theme.surface
            border.width: 1
            border.color: Theme.borderStrong
        }

        contentItem: ListView {
            clip: true
            implicitHeight: contentHeight
            model: root.popup.visible ? root.delegateModel : null
            currentIndex: root.highlightedIndex
            spacing: 2
        }
    }
}
