// 同一块指标可以显示人数、费用或平均时长。这里接收已算好的显示值，不在界面重复计算平均数。

import QtQuick
import QtQuick.Layouts

// 扁平编辑风指标单元：无圆角卡片套壳、无左侧竖线彩条，纯以排版层次与留白呈现核心指标。
Item {
    id: root

    property string label: ""
    property string value: "—"
    property string caption: ""
    property color valueColor: Theme.inkPrimary
    property color dotColor: Theme.inkMuted
    property bool showDot: false
    property int valuePixelSize: 22

    implicitHeight: root.caption.length > 0 ? 94 : 66

    ColumnLayout {
        anchors.left: parent.left
        anchors.right: parent.right
        anchors.verticalCenter: parent.verticalCenter
        anchors.leftMargin: 16
        anchors.rightMargin: 16
        spacing: 3

        RowLayout {
            Layout.fillWidth: true
            spacing: 6

            Rectangle {
                visible: root.showDot
                width: 6
                height: 6
                radius: 3
                color: root.dotColor
                Layout.alignment: Qt.AlignVCenter
            }

            Text {
                text: root.label
                color: Theme.inkMuted
                font.family: Theme.fontFamily
                font.pixelSize: 12
                font.weight: Font.Medium
                elide: Text.ElideRight
                Layout.fillWidth: true
            }
        }

        Text {
            text: root.value
            color: root.valueColor
            font.family: Theme.fontFamily
            font.pixelSize: root.valuePixelSize
            font.weight: Font.DemiBold
            elide: Text.ElideRight
            Layout.fillWidth: true
        }

        Text {
            visible: root.caption.length > 0
            text: root.caption
            color: Theme.inkSecondary
            font.family: Theme.fontFamily
            font.pixelSize: 12
            elide: Text.ElideRight
            Layout.fillWidth: true
        }
    }
}
