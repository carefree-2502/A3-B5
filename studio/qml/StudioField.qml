// 输入框只负责收集和显示文本。是否允许空值、时间是否合法，仍由各自的业务入口检查。

import QtQuick
import QtQuick.Controls.Basic

// 统一样式输入框：温暖纸白底色，聚焦时显示清晰炭黑边框。
TextField {
    id: root

    implicitHeight: 40
    leftPadding: 13
    rightPadding: 13
    color: Theme.inkPrimary
    placeholderTextColor: Theme.inkMuted
    selectionColor: Theme.accentSoft
    selectedTextColor: Theme.inkPrimary
    font.family: Theme.fontFamily
    font.pixelSize: 14

    background: Rectangle {
        radius: Theme.radiusControl
        color: root.enabled ? Theme.surface : Theme.surfaceSoft
        border.width: root.activeFocus ? 1.5 : 1
        border.color: root.activeFocus ? Theme.inkPrimary : Theme.borderStrong

        Behavior on border.color {
            ColorAnimation { duration: 150; easing.type: Easing.OutCubic }
        }
    }
}
