import QtQuick
import QtQuick.Controls.Basic
import QtQuick.Layouts

// 克制连体分段选择器：用于倍速、业务类型、回放速率与坐标轴模式切换，避免零散按钮墙。
Rectangle {
    id: root

    property var labels: []
    property int currentIndex: 0
    property int segmentMinWidth: 42
    property bool fillSegments: false

    signal activated(int index)

    implicitHeight: 32
    implicitWidth: segRow.implicitWidth + 6
    radius: 6
    color: Theme.surfaceSoft
    border.width: 1
    border.color: Theme.border
    opacity: enabled ? 1.0 : 0.45

    RowLayout {
        id: segRow
        anchors.fill: parent
        anchors.margins: 3
        spacing: 2

        Repeater {
            model: root.labels
            delegate: AbstractButton {
                id: segBtn
                Layout.fillWidth: root.fillSegments
                Layout.fillHeight: true
                Layout.minimumWidth: root.segmentMinWidth
                implicitWidth: Math.max(root.segmentMinWidth, segText.implicitWidth + 18)
                padding: 0
                hoverEnabled: true
                enabled: root.enabled
                onClicked: {
                    root.currentIndex = index
                    root.activated(index)
                }

                HoverHandler {
                    cursorShape: root.enabled ? Qt.PointingHandCursor : Qt.ArrowCursor
                }

                background: Rectangle {
                    radius: 4
                    color: segBtn.down
                           ? Theme.surfacePressed
                           : (root.currentIndex === index
                              ? Theme.surface
                              : (segBtn.hovered ? Theme.surfaceHover : Theme.surfaceHoverClear))
                    border.width: root.currentIndex === index ? 1 : 0
                    border.color: Theme.border
                    scale: (root.enabled && segBtn.down) ? 0.96 : 1.0
                    Behavior on color { ColorAnimation { duration: 110 } }
                    Behavior on scale { NumberAnimation { duration: 85; easing.type: Easing.OutCubic } }
                }

                contentItem: Text {
                    id: segText
                    horizontalAlignment: Text.AlignHCenter
                    verticalAlignment: Text.AlignVCenter
                    text: modelData
                    color: (root.currentIndex === index || segBtn.hovered || segBtn.down)
                           ? Theme.inkPrimary
                           : Theme.inkSecondary
                    font.family: Theme.fontFamily
                    font.pixelSize: 12
                    font.weight: root.currentIndex === index ? Font.DemiBold : Font.Normal
                    scale: (root.enabled && segBtn.down) ? 0.96 : 1.0
                    Behavior on scale { NumberAnimation { duration: 85; easing.type: Easing.OutCubic } }
                }
            }
        }
    }
}
