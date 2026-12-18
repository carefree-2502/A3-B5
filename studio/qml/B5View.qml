import QtQuick
import QtQuick.Controls.Basic
import QtQuick.Dialogs
import QtQuick.Layouts
import Studio.Canvas 1.0

// B5 最佳任务分配方案模块视图：
// 扁平建筑排版工作台，包含最优解联动高亮矩阵、全幅状态空间树回放与学术三线表四策略性能对比。
Item {
    id: root

    property int currentSubTab: 0

    // 判断矩阵单元格 (rowIdx, colIdx) 是否属于当前最优分配方案
    function isOptimalCell(rowIdx, colIdx) {
        if (!b5Controller.hasResult || !b5Controller.assignmentRows) {
            return false
        }
        const rows = b5Controller.assignmentRows
        for (let i = 0; i < rows.length; ++i) {
            if (rows[i].personIndex === rowIdx + 1 && rows[i].taskIndex === colIdx + 1) {
                return true
            }
        }
        return false
    }

    // 判断是否已有至少一条真实性能对比数据
    readonly property bool hasBenchmarkData: {
        const rows = b5Controller.benchmarkRows
        if (!rows) return false
        for (let i = 0; i < rows.length; ++i) {
            if (rows[i].statusCode !== "idle") return true
        }
        return false
    }

    FileDialog {
        id: matrixFileDialog
        title: "选择费用矩阵文件"
        nameFilters: ["文本文件 (*.txt)", "所有文件 (*)"]
        onAccepted: b5Controller.importMatrixFile(selectedFile)
    }

    ColumnLayout {
        anchors.fill: parent
        spacing: 16

        // 顶部扁平下划线子导航条 + 全局求解策略动作（无外框圆角套壳）
        Item {
            Layout.fillWidth: true
            implicitHeight: 48

            RowLayout {
                anchors.fill: parent
                spacing: 26

                Repeater {
                    model: ["矩阵与求解", "状态空间树回放", "四策略性能对比"]
                    delegate: AbstractButton {
                        id: b5TabBtn
                        objectName: "b5SubTab_" + index
                        Layout.fillHeight: true
                        implicitWidth: b5TabText.implicitWidth + 8
                        padding: 0
                        hoverEnabled: true
                        onClicked: root.currentSubTab = index

                        HoverHandler { cursorShape: Qt.PointingHandCursor }

                        contentItem: Item {
                            Text {
                                id: b5TabText
                                anchors.centerIn: parent
                                text: modelData
                                color: root.currentSubTab === index
                                       ? Theme.inkPrimary
                                       : (b5TabBtn.hovered || b5TabBtn.down ? Theme.inkPrimary : Theme.inkMuted)
                                font.family: Theme.fontFamily
                                font.pixelSize: 14
                                font.weight: root.currentSubTab === index ? Font.DemiBold : Font.Normal
                                scale: b5TabBtn.down ? 0.96 : 1.0
                                Behavior on color { ColorAnimation { duration: 110 } }
                                Behavior on scale { NumberAnimation { duration: 85; easing.type: Easing.OutCubic } }
                            }

                            Rectangle {
                                anchors.left: parent.left
                                anchors.right: parent.right
                                anchors.bottom: parent.bottom
                                height: 2
                                color: Theme.inkPrimary
                                opacity: root.currentSubTab === index ? 1.0 : 0.0
                                Behavior on opacity { NumberAnimation { duration: 140 } }
                            }
                        }
                        background: null
                    }
                }

                Item { Layout.fillWidth: true }

                RowLayout {
                    spacing: 10
                    Layout.alignment: Qt.AlignVCenter

                    Text {
                        text: "求解策略"
                        color: Theme.inkSecondary
                        font.family: Theme.fontFamily
                        font.pixelSize: 12
                    }

                    StudioComboBox {
                        id: modeCombo
                        implicitWidth: 232
                        implicitHeight: 34
                        enabled: !b5Controller.solving && !b5Controller.benchmarkRunning
                        model: [
                            "朴素 DFS（完整树）",
                            "上界剪枝 DFS",
                            "DFS 分支限界（动态列最小）",
                            "Best-First 分支限界（A*）"
                        ]
                        currentIndex: b5Controller.solveMode
                        onActivated: b5Controller.setSolveMode(currentIndex)
                    }

                    StudioButton {
                        text: "取消"
                        variant: "danger"
                        implicitHeight: 34
                        visible: b5Controller.solving
                        onClicked: b5Controller.cancelSolve()
                    }

                    StudioButton {
                        text: b5Controller.solving ? "求解中…" : "开始求解"
                        variant: "primary"
                        implicitHeight: 34
                        enabled: !b5Controller.solving && !b5Controller.benchmarkRunning
                        onClicked: b5Controller.startSolve()
                    }
                }
            }

            Rectangle {
                anchors.left: parent.left
                anchors.right: parent.right
                anchors.bottom: parent.bottom
                height: 1
                color: Theme.border
            }
        }

        // B5 三页签内容栈
        StackLayout {
            Layout.fillWidth: true
            Layout.fillHeight: true
            currentIndex: root.currentSubTab

            // === 子页 0：矩阵与求解（左费用矩阵编排 | 1px 竖发丝线 | 右最优分配方案账本） ===
            RowLayout {
                spacing: 0

                // 左侧：费用矩阵编辑区
                ColumnLayout {
                    Layout.fillWidth: true
                    Layout.preferredWidth: 138
                    Layout.fillHeight: true
                    Layout.rightMargin: 28
                    spacing: 14

                    // 标题与快捷加载行
                    RowLayout {
                        Layout.fillWidth: true
                        spacing: 10

                        ColumnLayout {
                            spacing: 2
                            Text {
                                text: "费用矩阵"
                                color: Theme.inkPrimary
                                font.family: Theme.serifFamily
                                font.pixelSize: 18
                                font.bold: true
                            }
                            Text {
                                text: "一维 std::vector<int> 行主序存储 · 支持最优分配格自动高亮"
                                color: Theme.inkMuted
                                font.family: Theme.fontFamily
                                font.pixelSize: 12
                            }
                        }

                        Item { Layout.fillWidth: true }

                        StudioButton {
                            text: "加载 4×3 样例"
                            implicitHeight: 32
                            enabled: !b5Controller.solving && !b5Controller.benchmarkRunning
                            onClicked: b5Controller.loadSampleMatrix()
                        }

                        StudioButton {
                            text: "导入文件"
                            implicitHeight: 32
                            enabled: !b5Controller.solving && !b5Controller.benchmarkRunning
                            onClicked: matrixFileDialog.open()
                        }
                    }

                    // 扁平尺寸与随机生成控制行（无圆角背景盒，仅底部分割线）
                    RowLayout {
                        Layout.fillWidth: true
                        spacing: 10

                        Text { text: "人数 n"; color: Theme.inkSecondary; font.family: Theme.fontFamily; font.pixelSize: 12 }
                        StudioSpinBox {
                            id: rowsSpin
                            from: 1; to: 12
                            value: b5Controller.personCount
                            enabled: !b5Controller.solving && !b5Controller.benchmarkRunning
                            implicitWidth: 84; implicitHeight: 32
                            onValueModified: b5Controller.resizeMatrix(value, Math.min(value, b5Controller.taskCount))
                        }

                        Text { text: "任务 m"; color: Theme.inkSecondary; font.family: Theme.fontFamily; font.pixelSize: 12 }
                        StudioSpinBox {
                            id: colsSpin
                            from: 1; to: b5Controller.personCount
                            value: b5Controller.taskCount
                            enabled: !b5Controller.solving && !b5Controller.benchmarkRunning
                            implicitWidth: 84; implicitHeight: 32
                            onValueModified: b5Controller.resizeMatrix(b5Controller.personCount, value)
                        }

                        Rectangle { width: 1; height: 20; color: Theme.borderStrong }

                        Text { text: "种子"; color: Theme.inkSecondary; font.family: Theme.fontFamily; font.pixelSize: 12 }
                        StudioSpinBox {
                            id: seedSpin
                            from: 1; to: 9999; value: 42
                            editable: true
                            implicitWidth: 92; implicitHeight: 32
                        }

                        StudioButton {
                            text: "随机矩阵"
                            implicitHeight: 32
                            enabled: !b5Controller.solving && !b5Controller.benchmarkRunning
                            onClicked: b5Controller.generateRandomMatrix(b5Controller.personCount, b5Controller.taskCount, 1, 20, seedSpin.value)
                        }

                        Item { Layout.fillWidth: true }
                    }

                    // 纸面矩阵编辑画布（利落 4px 微圆角底板 + 清晰行列标尺 + 最优解陶红联动框 + 底部存储注记）
                    Rectangle {
                        Layout.fillWidth: true
                        Layout.fillHeight: true
                        radius: Theme.radiusSheet
                        color: Theme.surface
                        border.width: 1
                        border.color: Theme.border
                        clip: true

                        ColumnLayout {
                            anchors.fill: parent
                            spacing: 0

                            ScrollView {
                                Layout.fillWidth: true
                                Layout.fillHeight: true
                                Layout.margins: 22
                                clip: true

                                GridLayout {
                                    columns: b5Controller.taskCount + 1
                                    columnSpacing: 10
                                    rowSpacing: 10

                                    Text {
                                        text: "人员 \\ 任务"
                                        color: Theme.inkMuted
                                        font.family: Theme.fontFamily
                                        font.pixelSize: 12
                                        font.weight: Font.Medium
                                        Layout.preferredWidth: 74
                                    }

                                    Repeater {
                                        model: b5Controller.taskCount
                                        delegate: Text {
                                            text: "任务 " + (index + 1)
                                            color: Theme.inkPrimary
                                            font.family: Theme.fontFamily
                                            font.pixelSize: 12
                                            font.weight: Font.DemiBold
                                            horizontalAlignment: Text.AlignHCenter
                                            Layout.preferredWidth: 84
                                        }
                                    }

                                    Repeater {
                                        model: b5Controller.personCount * (b5Controller.taskCount + 1)
                                        delegate: Item {
                                            readonly property int rowIdx: Math.floor(index / (b5Controller.taskCount + 1))
                                            readonly property int colSlot: index % (b5Controller.taskCount + 1)
                                            readonly property bool chosenCell: colSlot > 0 && root.isOptimalCell(rowIdx, colSlot - 1)
                                            Layout.preferredWidth: colSlot === 0 ? 74 : 84
                                            Layout.preferredHeight: 42

                                            Text {
                                                visible: parent.colSlot === 0
                                                anchors.verticalCenter: parent.verticalCenter
                                                text: "人员 " + (parent.rowIdx + 1)
                                                color: Theme.inkSecondary
                                                font.family: Theme.fontFamily
                                                font.pixelSize: 13
                                                font.weight: Font.Medium
                                            }

                                            TextField {
                                                id: cellField
                                                visible: parent.colSlot > 0
                                                anchors.fill: parent
                                                horizontalAlignment: TextInput.AlignHCenter
                                                verticalAlignment: TextInput.AlignVCenter
                                                font.family: Theme.fontFamily
                                                font.pixelSize: 14
                                                font.weight: parent.chosenCell ? Font.DemiBold : Font.Normal
                                                color: parent.chosenCell ? Theme.accent : Theme.inkPrimary
                                                selectionColor: Theme.accentSoft
                                                selectedTextColor: Theme.inkPrimary
                                                enabled: !b5Controller.solving && !b5Controller.benchmarkRunning
                                                text: {
                                                    var ci = parent.rowIdx * b5Controller.taskCount + (parent.colSlot - 1)
                                                    return (parent.colSlot > 0 && ci < b5Controller.matrixCells.length)
                                                           ? b5Controller.matrixCells[ci] : ""
                                                }
                                                onTextEdited: b5Controller.setCellValue(parent.rowIdx, parent.colSlot - 1, text)

                                                background: Rectangle {
                                                    radius: 4
                                                    color: cellField.parent.chosenCell
                                                           ? Theme.accentSoft
                                                           : (cellField.enabled ? Theme.canvasBg : Theme.surfaceSoft)
                                                    border.width: cellField.activeFocus ? 1.5 : (cellField.parent.chosenCell ? 1.5 : 1)
                                                    border.color: cellField.activeFocus
                                                                  ? Theme.inkPrimary
                                                                  : (cellField.parent.chosenCell ? Theme.accent : Theme.border)
                                                    Behavior on border.color { ColorAnimation { duration: 120 } }
                                                    Behavior on color { ColorAnimation { duration: 140 } }
                                                }
                                            }
                                        }
                                    }
                                }
                            }

                            Rectangle { Layout.fillWidth: true; height: 1; color: Theme.dividerSubtle }

                            Item {
                                Layout.fillWidth: true
                                implicitHeight: 36

                                RowLayout {
                                    anchors.fill: parent
                                    anchors.leftMargin: 20
                                    anchors.rightMargin: 20
                                    spacing: 12

                                    Rectangle { width: 8; height: 8; radius: 2; color: Theme.accentSoft; border.width: 1; border.color: Theme.accent }
                                    Text {
                                        text: "陶红高亮格表示当前最优任务指派 · 点击任意数字可直接编辑并自动同步清除旧结果"
                                        color: Theme.inkMuted
                                        font.family: Theme.fontFamily
                                        font.pixelSize: 12
                                        elide: Text.ElideRight
                                        Layout.fillWidth: true
                                    }
                                }
                            }
                        }
                    }

                    Text {
                        visible: b5Controller.inputNotice.length > 0
                        text: b5Controller.inputNotice
                        color: b5Controller.inputNoticeIsError ? Theme.danger : Theme.inkSecondary
                        font.family: Theme.fontFamily
                        font.pixelSize: 12
                        wrapMode: Text.WordWrap
                        Layout.fillWidth: true
                    }
                }

                // 中央 1px 竖向发丝分割线
                Rectangle {
                    Layout.preferredWidth: 1
                    Layout.fillHeight: true
                    color: Theme.border
                }

                // 右侧：清爽编辑风求解结果栏（告别深黑大盒、竖线彩条与圆角费用标签）
                ColumnLayout {
                    Layout.fillWidth: true
                    Layout.preferredWidth: 100
                    Layout.fillHeight: true
                    Layout.leftMargin: 28
                    spacing: 14

                    // 主视觉数值区（纯衬线排版主角，无沉重黑盒）
                    RowLayout {
                        Layout.fillWidth: true
                        spacing: 12

                        ColumnLayout {
                            spacing: 4

                            RowLayout {
                                spacing: 10
                                Text {
                                    text: "最小总经费"
                                    color: Theme.inkMuted
                                    font.family: Theme.fontFamily
                                    font.pixelSize: 13
                                    font.weight: Font.Medium
                                }
                                Text {
                                    visible: b5Controller.resultOptimal
                                    text: "✓ 已验证全局最优"
                                    color: Theme.emerald
                                    font.family: Theme.fontFamily
                                    font.pixelSize: 12
                                    font.weight: Font.DemiBold
                                }
                            }

                            Text {
                                text: b5Controller.minTotalCostText
                                color: b5Controller.resultOptimal ? Theme.inkPrimary : Theme.inkMuted
                                font.family: Theme.serifFamily
                                font.pixelSize: 42
                                font.bold: true
                                lineHeight: 1.05
                            }
                        }

                        Item { Layout.fillWidth: true }

                        StudioButton {
                            visible: b5Controller.hasResult && b5Controller.replayTotalSteps > 0
                            text: "查看搜索树 →"
                            variant: "accent"
                            implicitHeight: 36
                            Layout.alignment: Qt.AlignBottom
                            onClicked: root.currentSubTab = 1
                        }
                    }

                    // 扁平三列节点指标行（发丝线分隔，零竖线彩条、零圆角卡片）
                    Item {
                        Layout.fillWidth: true
                        implicitHeight: 72

                        Rectangle { anchors.left: parent.left; anchors.right: parent.right; anchors.top: parent.top; height: 1; color: Theme.border }
                        Rectangle { anchors.left: parent.left; anchors.right: parent.right; anchors.bottom: parent.bottom; height: 1; color: Theme.border }

                        RowLayout {
                            anchors.fill: parent
                            spacing: 0

                            KpiCard {
                                Layout.fillWidth: true
                                Layout.fillHeight: true
                                label: "展开节点"
                                value: String(b5Controller.expandedNodes)
                                valuePixelSize: 20
                                showDot: true
                                dotColor: Theme.emerald
                            }

                            Rectangle { Layout.preferredWidth: 1; Layout.preferredHeight: 38; color: Theme.border }

                            KpiCard {
                                Layout.fillWidth: true
                                Layout.fillHeight: true
                                label: "剪枝分支"
                                value: String(b5Controller.prunedBranches)
                                valuePixelSize: 20
                                showDot: true
                                dotColor: Theme.danger
                            }

                            Rectangle { Layout.preferredWidth: 1; Layout.preferredHeight: 38; color: Theme.border }

                            KpiCard {
                                Layout.fillWidth: true
                                Layout.fillHeight: true
                                label: "生成节点"
                                value: String(b5Controller.generatedNodes)
                                valuePixelSize: 20
                            }
                        }
                    }

                    // 分配明细表头
                    RowLayout {
                        Layout.fillWidth: true
                        Text {
                            text: "最优任务分配明细"
                            color: Theme.inkPrimary
                            font.family: Theme.serifFamily
                            font.pixelSize: 16
                            font.bold: true
                        }
                        Item { Layout.fillWidth: true }
                        Text {
                            visible: b5Controller.assignmentRows.length > 0
                            text: "共 " + b5Controller.assignmentRows.length + " 项指派"
                            color: Theme.inkMuted
                            font.family: Theme.fontFamily
                            font.pixelSize: 12
                        }
                    }

                    // 极简横线明细清单（零圆角行卡片、零圆角费用徽章）
                    Item {
                        Layout.fillWidth: true
                        Layout.fillHeight: true

                        ColumnLayout {
                            visible: b5Controller.assignmentRows.length === 0
                            anchors.centerIn: parent
                            width: parent.width - 16
                            spacing: 8
                            Text {
                                Layout.alignment: Qt.AlignHCenter
                                text: "尚未运行求解"
                                color: Theme.inkPrimary
                                font.family: Theme.serifFamily
                                font.pixelSize: 16
                                font.bold: true
                            }
                            Text {
                                Layout.alignment: Qt.AlignHCenter
                                horizontalAlignment: Text.AlignHCenter
                                text: "点击右上角「开始求解」，左侧矩阵中对应的最优指派单元格将自动以陶红色高亮。"
                                color: Theme.inkMuted
                                font.family: Theme.fontFamily
                                font.pixelSize: 13
                                lineHeight: 1.5
                                wrapMode: Text.WordWrap
                                Layout.fillWidth: true
                            }
                        }

                        ListView {
                            visible: b5Controller.assignmentRows.length > 0
                            anchors.fill: parent
                            clip: true
                            spacing: 0
                            model: b5Controller.assignmentRows
                            delegate: Item {
                                width: ListView.view.width
                                height: 42

                                RowLayout {
                                    anchors.fill: parent
                                    spacing: 10

                                    Text {
                                        text: "任务 " + modelData.taskIndex
                                        color: Theme.inkPrimary
                                        font.family: Theme.fontFamily
                                        font.pixelSize: 14
                                        font.weight: Font.DemiBold
                                    }

                                    Text {
                                        text: "→"
                                        color: Theme.inkMuted
                                        font.family: Theme.fontFamily
                                        font.pixelSize: 13
                                    }

                                    Text {
                                        text: "人员 " + modelData.personIndex
                                        color: Theme.inkSecondary
                                        font.family: Theme.fontFamily
                                        font.pixelSize: 14
                                    }

                                    Item { Layout.fillWidth: true }

                                    Text {
                                        text: "费用 " + modelData.cost
                                        color: Theme.accent
                                        font.family: Theme.fontFamily
                                        font.pixelSize: 14
                                        font.weight: Font.DemiBold
                                    }
                                }

                                Rectangle {
                                    anchors.left: parent.left
                                    anchors.right: parent.right
                                    anchors.bottom: parent.bottom
                                    height: 1
                                    color: Theme.dividerSubtle
                                }
                            }
                        }
                    }

                    ColumnLayout {
                        Layout.fillWidth: true
                        spacing: 4

                        Text {
                            visible: b5Controller.unassignedPersons.length > 0
                            text: "未分配人员：" + b5Controller.unassignedPersons.join("、")
                            color: Theme.inkSecondary
                            font.family: Theme.fontFamily
                            font.pixelSize: 13
                        }

                        Text {
                            text: b5Controller.solveStatusText
                            color: Theme.inkMuted
                            font.family: Theme.fontFamily
                            font.pixelSize: 12
                            wrapMode: Text.WordWrap
                            Layout.fillWidth: true
                        }
                    }
                }
            }

            // === 子页 1：状态空间树回放（画布优先排版，释放垂直呼吸感） ===
            ColumnLayout {
                spacing: 12

                // 扁平回放控制条（无卡片套壳，右侧连体慢/中/快分段切换）
                RowLayout {
                    Layout.fillWidth: true
                    spacing: 10

                    StudioButton {
                        text: b5Controller.replayPlaying ? "暂停回放" : "逐步播放"
                        variant: "primary"
                        implicitHeight: 34
                        enabled: b5Controller.replayTotalSteps > 0
                        onClicked: b5Controller.replayPlaying ? b5Controller.pauseReplay() : b5Controller.playReplay()
                    }
                    StudioButton {
                        text: "上一步"
                        implicitHeight: 34
                        leftPadding: 12; rightPadding: 12
                        enabled: b5Controller.replayStep > 0
                        onClicked: b5Controller.stepBackward()
                    }
                    StudioButton {
                        text: "下一步"
                        implicitHeight: 34
                        leftPadding: 12; rightPadding: 12
                        enabled: b5Controller.replayStep < b5Controller.replayTotalSteps
                        onClicked: b5Controller.stepForward()
                    }
                    StudioButton {
                        text: "归零"
                        variant: "ghost"
                        implicitHeight: 34
                        leftPadding: 10; rightPadding: 10
                        enabled: b5Controller.replayTotalSteps > 0
                        onClicked: b5Controller.resetReplay()
                    }

                    Slider {
                        id: replaySlider
                        Layout.fillWidth: true
                        from: 0
                        to: Math.max(1, b5Controller.replayTotalSteps)
                        stepSize: 1
                        enabled: b5Controller.replayTotalSteps > 0
                        value: b5Controller.replayStep
                        onMoved: b5Controller.seekReplay(Math.round(value))

                        HoverHandler {
                            cursorShape: replaySlider.enabled ? Qt.PointingHandCursor : Qt.ArrowCursor
                        }

                        background: Rectangle {
                            x: replaySlider.leftPadding
                            y: replaySlider.topPadding + replaySlider.availableHeight / 2 - height / 2
                            implicitWidth: 200
                            implicitHeight: 4
                            width: replaySlider.availableWidth
                            height: implicitHeight
                            radius: 2
                            color: Theme.border

                            Rectangle {
                                width: replaySlider.visualPosition * parent.width
                                height: parent.height
                                color: Theme.accent
                                radius: 2
                            }
                        }

                        handle: Rectangle {
                            x: replaySlider.leftPadding + replaySlider.visualPosition * (replaySlider.availableWidth - width)
                            y: replaySlider.topPadding + replaySlider.availableHeight / 2 - height / 2
                            implicitWidth: 14
                            implicitHeight: 14
                            radius: 7
                            color: replaySlider.pressed ? Theme.accent : Theme.surface
                            border.width: 2
                            border.color: replaySlider.pressed ? Theme.accentPressed : Theme.inkPrimary
                            scale: replaySlider.pressed ? 1.18 : (replaySlider.hovered ? 1.08 : 1.0)
                            Behavior on scale { NumberAnimation { duration: 90; easing.type: Easing.OutCubic } }
                            Behavior on color { ColorAnimation { duration: 100 } }
                        }
                    }

                    Text {
                        text: b5Controller.replayStep + " / " + b5Controller.replayTotalSteps
                        color: Theme.inkPrimary
                        font.family: Theme.fontFamily
                        font.pixelSize: 13
                        font.weight: Font.DemiBold
                        Layout.preferredWidth: 64
                        horizontalAlignment: Text.AlignRight
                    }

                    StudioSegmentedControl {
                        implicitHeight: 32
                        segmentMinWidth: 34
                        labels: ["慢", "中", "快"]
                        currentIndex: {
                            if (b5Controller.replaySpeedMs >= 500) return 0
                            if (b5Controller.replaySpeedMs >= 200) return 1
                            return 2
                        }
                        onActivated: function(idx) {
                            var speeds = [600, 280, 90]
                            b5Controller.setReplaySpeedMs(speeds[idx])
                        }
                    }
                }

                // 紧凑五列发丝指标带（68px 高度，无竖线彩条、无圆角盒）
                Item {
                    Layout.fillWidth: true
                    implicitHeight: 68

                    Rectangle { anchors.left: parent.left; anchors.right: parent.right; anchors.top: parent.top; height: 1; color: Theme.border }
                    Rectangle { anchors.left: parent.left; anchors.right: parent.right; anchors.bottom: parent.bottom; height: 1; color: Theme.border }

                    RowLayout {
                        anchors.fill: parent
                        spacing: 0

                        KpiCard { Layout.fillWidth: true; Layout.fillHeight: true; valuePixelSize: 19; label: "当前路径费用 g"; value: b5Controller.replayCurrentCostText }
                        Rectangle { Layout.preferredWidth: 1; Layout.preferredHeight: 36; color: Theme.border }
                        KpiCard { Layout.fillWidth: true; Layout.fillHeight: true; valuePixelSize: 19; label: "当前已知最优"; value: b5Controller.replayBestCostText; showDot: true; dotColor: Theme.amber }
                        Rectangle { Layout.preferredWidth: 1; Layout.preferredHeight: 36; color: Theme.border }
                        KpiCard { Layout.fillWidth: true; Layout.fillHeight: true; valuePixelSize: 19; label: "已访问节点"; value: String(b5Controller.replayExpanded); showDot: true; dotColor: Theme.emerald }
                        Rectangle { Layout.preferredWidth: 1; Layout.preferredHeight: 36; color: Theme.border }
                        KpiCard { Layout.fillWidth: true; Layout.fillHeight: true; valuePixelSize: 19; label: "已剪枝分支"; value: String(b5Controller.replayPruned); showDot: true; dotColor: Theme.danger }
                        Rectangle { Layout.preferredWidth: 1; Layout.preferredHeight: 36; color: Theme.border }
                        KpiCard { Layout.fillWidth: true; Layout.fillHeight: true; valuePixelSize: 19; label: "累计生成节点"; value: String(b5Controller.replayGenerated) }
                    }
                }

                // 树画布 + 右侧可解释事件流
                RowLayout {
                    Layout.fillWidth: true
                    Layout.fillHeight: true
                    spacing: 0

                    // 左侧主画布（72% 宽度）
                    Rectangle {
                        Layout.fillWidth: true
                        Layout.preferredWidth: 250
                        Layout.fillHeight: true
                        radius: Theme.radiusSheet
                        color: Theme.canvasBg
                        border.width: 1
                        border.color: Theme.border
                        clip: true

                        B5TreeCanvas {
                            id: treeCanvas
                            anchors.fill: parent
                            controller: b5Controller
                        }

                        // 空态编辑插画引导（与插画底色一致 #F7F6F1，实现无边界纸面融合）
                        Rectangle {
                            visible: b5Controller.replayTotalSteps === 0
                            anchors.fill: parent
                            color: "#F7F6F1"

                            ColumnLayout {
                                anchors.centerIn: parent
                                width: Math.min(parent.width - 48, 480)
                                spacing: 12

                                EditorialImage {
                                    Layout.fillWidth: true
                                    Layout.preferredHeight: 204
                                    source: "qrc:/qt/qml/Studio/assets/b5_algorithm_vignette.jpg"
                                    radius: 4
                                    fillMode: "contain"
                                    showBorder: false
                                    backdropColor: "#F7F6F1"
                                }

                                Text {
                                    Layout.alignment: Qt.AlignHCenter
                                    text: "状态空间搜索树待生成"
                                    color: Theme.inkPrimary
                                    font.family: Theme.serifFamily
                                    font.pixelSize: 18
                                    font.bold: true
                                }

                                Text {
                                    Layout.alignment: Qt.AlignHCenter
                                    horizontalAlignment: Text.AlignHCenter
                                    text: "运行求解后，将在此绘制可滚轮缩放、拖拽平移的分支限界树，并实时标注剪枝公式与最优路径。"
                                    color: Theme.inkSecondary
                                    font.family: Theme.fontFamily
                                    font.pixelSize: 13
                                    lineHeight: 1.5
                                    wrapMode: Text.WordWrap
                                    Layout.fillWidth: true
                                }

                                StudioButton {
                                    Layout.alignment: Qt.AlignHCenter
                                    Layout.topMargin: 4
                                    text: "立即以当前矩阵求解"
                                    variant: "primary"
                                    implicitHeight: 36
                                    enabled: !b5Controller.solving && !b5Controller.benchmarkRunning
                                    onClicked: b5Controller.startSolve()
                                }
                            }
                        }

                        // 右上角极简连体缩放工具条（替代三枚分散圆角按钮）
                        Rectangle {
                            visible: b5Controller.replayTotalSteps > 0
                            anchors.top: parent.top
                            anchors.right: parent.right
                            anchors.margins: 12
                            implicitHeight: 30
                            implicitWidth: zoomRow.implicitWidth + 2
                            radius: 4
                            color: Theme.surface
                            border.width: 1
                            border.color: Theme.borderStrong

                            Row {
                                id: zoomRow
                                anchors.centerIn: parent
                                spacing: 0

                                Repeater {
                                    model: [
                                        { label: "＋", act: "in", w: 32 },
                                        { label: "－", act: "out", w: 32 },
                                        { label: "自适应", act: "fit", w: 58 }
                                    ]
                                    delegate: Row {
                                        Rectangle {
                                            visible: index > 0
                                            width: 1
                                            height: 28
                                            color: Theme.border
                                        }
                                        AbstractButton {
                                            id: zBtn
                                            width: modelData.w
                                            height: 28
                                            padding: 0
                                            hoverEnabled: true
                                            onClicked: {
                                                if (modelData.act === "in") treeCanvas.zoomIn()
                                                else if (modelData.act === "out") treeCanvas.zoomOut()
                                                else treeCanvas.resetView()
                                            }
                                            HoverHandler { cursorShape: Qt.PointingHandCursor }
                                            background: Rectangle {
                                                radius: 3
                                                color: zBtn.down
                                                       ? Theme.surfacePressed
                                                       : (zBtn.hovered ? Theme.surfaceSoft : Theme.surfaceSoftClear)
                                                Behavior on color { ColorAnimation { duration: 100 } }
                                            }
                                            contentItem: Text {
                                                text: modelData.label
                                                horizontalAlignment: Text.AlignHCenter
                                                verticalAlignment: Text.AlignVCenter
                                                color: Theme.inkPrimary
                                                font.family: Theme.fontFamily
                                                font.pixelSize: 12
                                                font.weight: Font.Medium
                                                scale: zBtn.down ? 0.92 : 1.0
                                                Behavior on scale { NumberAnimation { duration: 80; easing.type: Easing.OutCubic } }
                                            }
                                        }
                                    }
                                }
                            }
                        }
                    }

                    // 右侧：可解释搜索事件流（清爽编辑列表，无彩色圆角盒堆叠）
                    ColumnLayout {
                        Layout.fillWidth: true
                        Layout.preferredWidth: 100
                        Layout.fillHeight: true
                        Layout.leftMargin: 20
                        spacing: 10

                        Text {
                            text: "搜索事件流"
                            color: Theme.inkPrimary
                            font.family: Theme.serifFamily
                            font.pixelSize: 16
                            font.bold: true
                        }

                        // 当前步摘要：平直暖纸底 + 顶部 2px 水平陶红线（零左侧竖彩条、零胶囊盒）
                        Rectangle {
                            Layout.fillWidth: true
                            implicitHeight: curEvText.implicitHeight + 18
                            radius: 2
                            color: Theme.surfaceSoft

                            Rectangle {
                                anchors.left: parent.left
                                anchors.right: parent.right
                                anchors.top: parent.top
                                height: 2
                                color: Theme.accent
                            }

                            Text {
                                id: curEvText
                                anchors.fill: parent
                                anchors.leftMargin: 10
                                anchors.rightMargin: 10
                                anchors.topMargin: 10
                                anchors.bottomMargin: 8
                                text: b5Controller.replaySummaryText
                                color: Theme.inkPrimary
                                font.family: Theme.fontFamily
                                font.pixelSize: 12
                                font.weight: Font.Medium
                                lineHeight: 1.45
                                wrapMode: Text.WordWrap
                            }
                        }

                        ListView {
                            Layout.fillWidth: true
                            Layout.fillHeight: true
                            clip: true
                            spacing: 0
                            model: b5Controller.replayLogItems
                            delegate: Item {
                                width: ListView.view.width
                                height: Math.max(34, evRowText.implicitHeight + 14)

                                RowLayout {
                                    anchors.fill: parent
                                    anchors.topMargin: 6
                                    anchors.bottomMargin: 6
                                    spacing: 8

                                    Rectangle {
                                        width: 6
                                        height: 6
                                        radius: 3
                                        Layout.alignment: Qt.AlignTop
                                        Layout.topMargin: 5
                                        color: {
                                            if (modelData.kind === "prune") return Theme.danger
                                            if (modelData.kind === "best") return Theme.amber
                                            return Theme.inkMuted
                                        }
                                    }

                                    Text {
                                        id: evRowText
                                        Layout.fillWidth: true
                                        text: "#" + modelData.step + "  " + modelData.text
                                        color: {
                                            if (modelData.kind === "prune") return Theme.danger
                                            if (modelData.kind === "best") return Theme.amber
                                            return Theme.inkSecondary
                                        }
                                        font.family: Theme.fontFamily
                                        font.pixelSize: 12
                                        lineHeight: 1.4
                                        wrapMode: Text.WordWrap
                                    }
                                }

                                Rectangle {
                                    anchors.left: parent.left
                                    anchors.right: parent.right
                                    anchors.bottom: parent.bottom
                                    height: 1
                                    color: Theme.dividerSubtle
                                }
                            }
                        }
                    }
                }
            }

            // === 子页 2：四策略性能对比（学术期刊风无盒图 + 经典三线对比表） ===
            ColumnLayout {
                spacing: 14

                // 扁平控制条（左侧参数与运行，右侧连体坐标轴切换 + 导出）
                RowLayout {
                    Layout.fillWidth: true
                    spacing: 10

                    Text { text: "重复次数"; color: Theme.inkSecondary; font.family: Theme.fontFamily; font.pixelSize: 12 }
                    StudioSpinBox {
                        from: 1; to: 20
                        value: b5Controller.benchmarkRepetitions
                        enabled: !b5Controller.benchmarkRunning
                        implicitWidth: 86; implicitHeight: 32
                        onValueModified: b5Controller.setBenchmarkRepetitions(value)
                    }

                    Text { text: "单次超时 (ms)"; color: Theme.inkSecondary; font.family: Theme.fontFamily; font.pixelSize: 12 }
                    StudioSpinBox {
                        from: 100; to: 600000; stepSize: 1000
                        value: b5Controller.benchmarkTimeoutMs
                        enabled: !b5Controller.benchmarkRunning
                        editable: true
                        implicitWidth: 118; implicitHeight: 32
                        onValueModified: b5Controller.setBenchmarkTimeoutMs(value)
                    }

                    StudioButton {
                        text: b5Controller.benchmarkRunning ? "对比中…" : "开始四策略对比"
                        variant: "primary"
                        implicitHeight: 34
                        enabled: !b5Controller.solving && !b5Controller.benchmarkRunning
                        onClicked: b5Controller.startBenchmark()
                    }

                    StudioButton {
                        text: "中止对比"
                        variant: "danger"
                        implicitHeight: 34
                        visible: b5Controller.benchmarkRunning
                        onClicked: b5Controller.cancelBenchmark()
                    }

                    Item { Layout.fillWidth: true }

                    Text { text: "坐标轴"; color: Theme.inkSecondary; font.family: Theme.fontFamily; font.pixelSize: 12 }
                    StudioSegmentedControl {
                        implicitHeight: 32
                        segmentMinWidth: 50
                        labels: ["线性", "对数"]
                        currentIndex: chartCanvas.logScale ? 1 : 0
                        onActivated: function(idx) { chartCanvas.logScale = (idx === 1) }
                    }

                    StudioButton {
                        text: "复制 Markdown 表"
                        implicitHeight: 34
                        onClicked: b5Controller.copyMarkdownReport()
                    }
                }

                // 校验摘要行（纯语义文字，零圆角背景条）
                Text {
                    visible: b5Controller.benchmarkSummary.length > 0
                    text: "✓  " + b5Controller.benchmarkSummary
                    color: Theme.emerald
                    font.family: Theme.fontFamily
                    font.pixelSize: 13
                    font.weight: Font.Medium
                    Layout.fillWidth: true
                }

                // 上半部：可视化对比图（纯 C++ QPainter，平直微圆角纸板，内无嵌套盒）
                Rectangle {
                    Layout.fillWidth: true
                    Layout.fillHeight: true
                    Layout.minimumHeight: 220
                    radius: Theme.radiusSheet
                    color: Theme.surface
                    border.width: 1
                    border.color: Theme.border
                    clip: true

                    B5ChartCanvas {
                        id: chartCanvas
                        anchors.fill: parent
                        controller: b5Controller
                    }

                    // 空态编辑插画引导（底色与插画原生纸色 #F7F6F1 融为一体，零色块边界）
                    Rectangle {
                        visible: !root.hasBenchmarkData
                        anchors.fill: parent
                        color: "#F7F6F1"

                        RowLayout {
                            anchors.centerIn: parent
                            width: Math.min(parent.width - 64, 700)
                            spacing: 28

                            EditorialImage {
                                Layout.preferredWidth: 320
                                Layout.preferredHeight: 180
                                source: "qrc:/qt/qml/Studio/assets/b5_algorithm_vignette.jpg"
                                radius: 4
                                fillMode: "contain"
                                showBorder: false
                                backdropColor: "#F7F6F1"
                            }

                            ColumnLayout {
                                Layout.fillWidth: true
                                spacing: 8
                                Text {
                                    text: "同场对比四种搜索策略"
                                    color: Theme.inkPrimary
                                    font.family: Theme.serifFamily
                                    font.pixelSize: 18
                                    font.bold: true
                                }
                                Text {
                                    text: "在同一费用矩阵上依次执行朴素 DFS、上界剪枝、动态列最小分支限界与 Best-First A*，统计节点规模与中位数耗时并自动交叉验算最优值。"
                                    color: Theme.inkSecondary
                                    font.family: Theme.fontFamily
                                    font.pixelSize: 13
                                    lineHeight: 1.55
                                    wrapMode: Text.WordWrap
                                    Layout.fillWidth: true
                                }
                                StudioButton {
                                    Layout.topMargin: 4
                                    text: "运行四策略性能对比"
                                    variant: "primary"
                                    implicitHeight: 34
                                    enabled: !b5Controller.solving && !b5Controller.benchmarkRunning
                                    onClicked: b5Controller.startBenchmark()
                                }
                            }
                        }
                    }
                }

                // 下半部：经典学术三线性能对比表（顶粗炭黑线 + 中发丝线 + 底粗炭黑线，零圆角行条）
                ColumnLayout {
                    Layout.fillWidth: true
                    spacing: 0

                    Rectangle { Layout.fillWidth: true; height: 2; color: Theme.inkPrimary }

                    Item {
                        Layout.fillWidth: true
                        implicitHeight: 34

                        RowLayout {
                            anchors.fill: parent
                            anchors.leftMargin: 8
                            anchors.rightMargin: 8
                            spacing: 10
                            Text { text: "搜索策略"; Layout.fillWidth: true; color: Theme.inkPrimary; font.family: Theme.fontFamily; font.pixelSize: 12; font.weight: Font.DemiBold }
                            Text { text: "状态"; Layout.preferredWidth: 118; color: Theme.inkPrimary; font.family: Theme.fontFamily; font.pixelSize: 12; font.weight: Font.DemiBold }
                            Text { text: "最优费用"; Layout.preferredWidth: 74; horizontalAlignment: Text.AlignRight; color: Theme.inkPrimary; font.family: Theme.fontFamily; font.pixelSize: 12; font.weight: Font.DemiBold }
                            Text { text: "展开节点"; Layout.preferredWidth: 82; horizontalAlignment: Text.AlignRight; color: Theme.inkPrimary; font.family: Theme.fontFamily; font.pixelSize: 12; font.weight: Font.DemiBold }
                            Text { text: "剪枝分支"; Layout.preferredWidth: 82; horizontalAlignment: Text.AlignRight; color: Theme.inkPrimary; font.family: Theme.fontFamily; font.pixelSize: 12; font.weight: Font.DemiBold }
                            Text { text: "生成节点"; Layout.preferredWidth: 82; horizontalAlignment: Text.AlignRight; color: Theme.inkPrimary; font.family: Theme.fontFamily; font.pixelSize: 12; font.weight: Font.DemiBold }
                            Text { text: "中位数 (ms)"; Layout.preferredWidth: 96; horizontalAlignment: Text.AlignRight; color: Theme.inkPrimary; font.family: Theme.fontFamily; font.pixelSize: 12; font.weight: Font.DemiBold }
                            Text { text: "校验"; Layout.preferredWidth: 56; horizontalAlignment: Text.AlignRight; color: Theme.inkPrimary; font.family: Theme.fontFamily; font.pixelSize: 12; font.weight: Font.DemiBold }
                        }
                    }

                    Rectangle { Layout.fillWidth: true; height: 1; color: Theme.borderStrong }

                    Repeater {
                        model: b5Controller.benchmarkRows
                        delegate: Item {
                            Layout.fillWidth: true
                            implicitHeight: 36

                            RowLayout {
                                anchors.fill: parent
                                anchors.leftMargin: 8
                                anchors.rightMargin: 8
                                spacing: 10

                                Text {
                                    text: modelData.modeName
                                    Layout.fillWidth: true
                                    color: Theme.inkPrimary
                                    font.family: Theme.fontFamily
                                    font.pixelSize: 13
                                    font.weight: Font.Medium
                                    elide: Text.ElideRight
                                }
                                Text {
                                    text: modelData.statusText
                                    Layout.preferredWidth: 118
                                    font.family: Theme.fontFamily
                                    font.pixelSize: 12
                                    color: modelData.statusCode === "done"
                                           ? Theme.emerald
                                           : (modelData.statusCode === "timeout" ? Theme.amber : Theme.inkMuted)
                                    elide: Text.ElideRight
                                }
                                Text {
                                    text: modelData.minCostText
                                    Layout.preferredWidth: 74
                                    horizontalAlignment: Text.AlignRight
                                    font.family: Theme.fontFamily
                                    font.pixelSize: 13
                                    font.weight: Font.DemiBold
                                    color: Theme.inkPrimary
                                }
                                Text {
                                    text: modelData.expandedText
                                    Layout.preferredWidth: 82
                                    horizontalAlignment: Text.AlignRight
                                    font.family: Theme.fontFamily
                                    font.pixelSize: 13
                                    color: Theme.inkSecondary
                                }
                                Text {
                                    text: modelData.prunedText
                                    Layout.preferredWidth: 82
                                    horizontalAlignment: Text.AlignRight
                                    font.family: Theme.fontFamily
                                    font.pixelSize: 13
                                    color: modelData.prunedText === "—" ? Theme.inkMuted : Theme.danger
                                }
                                Text {
                                    text: modelData.generatedText
                                    Layout.preferredWidth: 82
                                    horizontalAlignment: Text.AlignRight
                                    font.family: Theme.fontFamily
                                    font.pixelSize: 13
                                    color: Theme.inkSecondary
                                }
                                Text {
                                    text: modelData.medianText
                                    Layout.preferredWidth: 96
                                    horizontalAlignment: Text.AlignRight
                                    font.family: Theme.fontFamily
                                    font.pixelSize: 13
                                    font.weight: Font.Medium
                                    color: Theme.inkPrimary
                                }
                                Text {
                                    text: modelData.validText
                                    Layout.preferredWidth: 56
                                    horizontalAlignment: Text.AlignRight
                                    font.family: Theme.fontFamily
                                    font.pixelSize: 12
                                    font.weight: Font.Medium
                                    color: modelData.validText === "合法" ? Theme.emerald : Theme.inkMuted
                                }
                            }

                            Rectangle {
                                visible: index < 3
                                anchors.left: parent.left
                                anchors.right: parent.right
                                anchors.bottom: parent.bottom
                                height: 1
                                color: Theme.dividerSubtle
                            }
                        }
                    }

                    Rectangle { Layout.fillWidth: true; height: 2; color: Theme.inkPrimary }

                    Text {
                        Layout.topMargin: 8
                        text: b5Controller.benchmarkStatus
                        color: Theme.inkMuted
                        font.family: Theme.fontFamily
                        font.pixelSize: 12
                        Layout.fillWidth: true
                    }
                }
            }
        }
    }
}
