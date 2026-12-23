// 数值范围由使用它的页面提供。窗口个数和办理分钟都用这个控件，但上下限不同。

import QtQuick
import QtQuick.Controls.Basic

// 统一样式数值微调框：温暖纸白底色，左右加减按钮具备清晰悬停与按压回弹反馈。
SpinBox {
    id: root

    implicitWidth: 96
    implicitHeight: 34
    font.family: Theme.fontFamily
    font.pixelSize: 13
    opacity: enabled ? 1.0 : 0.45

    contentItem: TextInput {
        z: 2
        text: root.textFromValue(root.value, root.locale)
        font: root.font
        color: Theme.inkPrimary
        selectionColor: Theme.accentSoft
        selectedTextColor: Theme.inkPrimary
        horizontalAlignment: Qt.AlignHCenter
        verticalAlignment: Qt.AlignVCenter
        readOnly: !root.editable
        validator: root.validator
        inputMethodHints: Qt.ImhFormattedNumbersOnly
    }

    down.indicator: Rectangle {
        x: 1
        y: 1
        width: 26
        height: root.height - 2
        radius: Theme.radiusControl - 1
        color: root.down.pressed ? Theme.surfacePressed : (root.down.hovered ? Theme.surfaceSoft : Theme.surfaceSoftClear)
        Behavior on color { ColorAnimation { duration: 100 } }

        HoverHandler {
            cursorShape: root.enabled ? Qt.PointingHandCursor : Qt.ArrowCursor
        }

        Text {
            anchors.centerIn: parent
            text: "−"
            color: root.down.pressed ? Theme.inkPrimary : Theme.inkSecondary
            font.pixelSize: 15
            font.bold: true
            scale: root.down.pressed ? 0.86 : 1.0
            Behavior on scale { NumberAnimation { duration: 80; easing.type: Easing.OutCubic } }
        }
    }

    up.indicator: Rectangle {
        x: root.width - width - 1
        y: 1
        width: 26
        height: root.height - 2
        radius: Theme.radiusControl - 1
        color: root.up.pressed ? Theme.surfacePressed : (root.up.hovered ? Theme.surfaceSoft : Theme.surfaceSoftClear)
        Behavior on color { ColorAnimation { duration: 100 } }

        HoverHandler {
            cursorShape: root.enabled ? Qt.PointingHandCursor : Qt.ArrowCursor
        }

        Text {
            anchors.centerIn: parent
            text: "+"
            color: root.up.pressed ? Theme.inkPrimary : Theme.inkSecondary
            font.pixelSize: 15
            font.bold: true
            scale: root.up.pressed ? 0.86 : 1.0
            Behavior on scale { NumberAnimation { duration: 80; easing.type: Easing.OutCubic } }
        }
    }

    background: Rectangle {
        radius: Theme.radiusControl
        color: root.enabled ? Theme.surface : Theme.surfaceSoft
        border.width: root.activeFocus ? 1.5 : 1
        border.color: root.activeFocus ? Theme.inkPrimary : (root.hovered ? Theme.inkSecondary : Theme.borderStrong)
        Behavior on border.color { ColorAnimation { duration: 120 } }
    }
}
