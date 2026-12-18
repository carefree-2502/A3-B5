import QtQuick
import QtQuick.Controls.Basic
import QtQuick.Dialogs
import QtQuick.Layouts
import Studio.Canvas 1.0

// A3 银行业务模拟模块视图：
// 扁平暖纸编辑风工作台，以 1px 发丝线与清晰排版留白组织信息，
// 零圆角盒堆叠、零竖线彩条，并辅以定制编辑墨线插画呈现账号门禁与安全设置。
Item {
    id: root

    property int currentSubTab: 1
    property int pendingOverwriteCount: 0

    // 记录更正弹窗状态（通过 openEditRecordDialog 显式赋值，避免编辑后破坏 QML 绑定导致串行显示旧数据）
    property int editTicketNumber: 0
    property string editDialogError: ""

    function committedSpinValue(spin) {
        if (!spin || !spin.contentItem) {
            return spin ? spin.value : 0
        }
        const raw = spin.contentItem.text.trim()
        if (raw.length === 0) {
            return spin.value
        }
        const parsed = spin.valueFromText(raw, spin.locale)
        if (isNaN(parsed)) {
            return spin.value
        }
        return Math.max(spin.from, Math.min(spin.to, parsed))
    }

    function openEditRecordDialog(record) {
        root.editTicketNumber = record.ticketNumber
        root.editDialogError = ""
        editNameField.text = record.name
        editTypeSeg.currentIndex = record.isSpecial ? 1 : 0
        editArrivalSpin.value = record.arrivalMinute
        editStartSpin.value = record.startMinute >= 0 ? record.startMinute : record.arrivalMinute
        editEndSpin.value = record.endMinute > 0 ? record.endMinute : (editStartSpin.value + 1)
        editRecordDialog.open()
    }

    function syncDateComboIndex() {
        const idx = a3Controller.businessDates.indexOf(a3Controller.selectedDate)
        if (idx >= 0 && dateCombo.currentIndex !== idx) {
            dateCombo.currentIndex = idx
        }
    }

    Connections {
        target: a3Controller
        function onRecordsChanged() {
            root.syncDateComboIndex()
        }
    }

    FileDialog {
        id: csvFileDialog
        title: "选择客户 CSV 文件"
        nameFilters: ["CSV 文件 (*.csv)", "所有文件 (*)"]
        onAccepted: a3Controller.importCsvFile(selectedFile)
    }

    // 同日覆盖保存确认弹窗（默认主操作取消，严格遵循 README 原子事务规范）
    Dialog {
        id: overwriteDialog
        modal: true
        anchors.centerIn: Overlay.overlay
        width: 440
        padding: 24
        Overlay.modal: Rectangle { color: "#96141413" }
        background: Rectangle {
            radius: 12
            color: Theme.surface
            border.width: 1
            border.color: Theme.borderStrong
        }

        contentItem: ColumnLayout {
            spacing: 14

            Text {
                text: "确认覆盖营业日记录"
                color: Theme.inkPrimary
                font.family: Theme.serifFamily
                font.pixelSize: 18
                font.bold: true
                Layout.fillWidth: true
            }

            Rectangle { Layout.fillWidth: true; height: 1; color: Theme.border }

            Text {
                text: "当日已存在 " + root.pendingOverwriteCount + " 条办理记录，是否覆盖保存？"
                color: Theme.inkPrimary
                font.family: Theme.fontFamily
                font.pixelSize: 14
                font.weight: Font.Medium
                wrapMode: Text.WordWrap
                Layout.fillWidth: true
            }

            Text {
                text: "确认后将在同一 SQLite 事务内先删旧记录再写入全部新记录，任一步失败将自动回滚；取消则保持数据库不变。"
                color: Theme.inkSecondary
                font.family: Theme.fontFamily
                font.pixelSize: 13
                lineHeight: 1.5
                wrapMode: Text.WordWrap
                Layout.fillWidth: true
            }

            RowLayout {
                Layout.fillWidth: true
                Layout.topMargin: 6
                spacing: 10
                Item { Layout.fillWidth: true }
                StudioButton {
                    text: "取消（默认）"
                    variant: "primary"
                    implicitHeight: 36
                    onClicked: overwriteDialog.close()
                }
                StudioButton {
                    text: "确认覆盖保存"
                    variant: "danger"
                    implicitHeight: 36
                    onClicked: {
                        overwriteDialog.close()
                        if (a3Controller.saveSimulationResult()) {
                            root.currentSubTab = 2
                        }
                    }
                }
            }
        }
    }

    // 记录更正弹窗
    Dialog {
        id: editRecordDialog
        objectName: "editRecordDialog"
        modal: true
        anchors.centerIn: Overlay.overlay
        width: 460
        padding: 24
        Overlay.modal: Rectangle { color: "#96141413" }
        background: Rectangle {
            radius: 12
            color: Theme.surface
            border.width: 1
            border.color: Theme.borderStrong
        }

        contentItem: ColumnLayout {
            spacing: 12

            Text {
                text: "更正办理记录 · 编号 " + String(root.editTicketNumber).padStart(3, "0")
                color: Theme.inkPrimary
                font.family: Theme.serifFamily
                font.pixelSize: 18
                font.bold: true
                Layout.fillWidth: true
            }

            Rectangle { Layout.fillWidth: true; height: 1; color: Theme.border }

            Text { text: "客户姓名"; color: Theme.inkSecondary; font.family: Theme.fontFamily; font.pixelSize: 12 }
            StudioField {
                id: editNameField
                objectName: "editNameField"
                implicitHeight: 38
                Layout.fillWidth: true
            }

            Text { text: "业务类型"; color: Theme.inkSecondary; font.family: Theme.fontFamily; font.pixelSize: 12 }
            StudioSegmentedControl {
                id: editTypeSeg
                objectName: "editTypeSeg"
                Layout.fillWidth: true
                fillSegments: true
                implicitHeight: 34
                labels: ["一般业务（1–5 分钟）", "特殊业务（1–15 分钟）"]
                currentIndex: 0
            }

            GridLayout {
                columns: 3
                columnSpacing: 12
                rowSpacing: 6
                Layout.fillWidth: true
                Layout.topMargin: 2
                Text { text: "到达分钟 (0–719)"; color: Theme.inkSecondary; font.family: Theme.fontFamily; font.pixelSize: 12 }
                Text { text: "开始办理分钟"; color: Theme.inkSecondary; font.family: Theme.fontFamily; font.pixelSize: 12 }
                Text { text: "结束办理分钟"; color: Theme.inkSecondary; font.family: Theme.fontFamily; font.pixelSize: 12 }
                StudioSpinBox { id: editArrivalSpin; objectName: "editArrivalSpin"; from: 0; to: 719; value: 0; editable: true; Layout.fillWidth: true }
                StudioSpinBox { id: editStartSpin; objectName: "editStartSpin"; from: 0; to: 1440; value: 0; editable: true; Layout.fillWidth: true }
                StudioSpinBox { id: editEndSpin; objectName: "editEndSpin"; from: 1; to: 1440; value: 1; editable: true; Layout.fillWidth: true }
            }

            Text {
                visible: root.editDialogError.length > 0
                text: root.editDialogError
                color: Theme.danger
                font.family: Theme.fontFamily
                font.pixelSize: 12
                wrapMode: Text.WordWrap
                Layout.fillWidth: true
            }

            RowLayout {
                Layout.fillWidth: true
                Layout.topMargin: 8
                spacing: 10
                Item { Layout.fillWidth: true }
                StudioButton {
                    text: "取消"
                    implicitHeight: 36
                    onClicked: {
                        root.editDialogError = ""
                        editRecordDialog.close()
                    }
                }
                StudioButton {
                    text: "保存更正"
                    variant: "primary"
                    implicitHeight: 36
                    onClicked: {
                        const arrVal = root.committedSpinValue(editArrivalSpin)
                        const startVal = root.committedSpinValue(editStartSpin)
                        const endVal = root.committedSpinValue(editEndSpin)
                        editArrivalSpin.value = arrVal
                        editStartSpin.value = startVal
                        editEndSpin.value = endVal
                        if (a3Controller.updateRecordItem(
                                root.editTicketNumber,
                                editNameField.text,
                                editTypeSeg.currentIndex === 1,
                                arrVal,
                                startVal,
                                endVal)) {
                            root.editDialogError = ""
                            editRecordDialog.close()
                        } else {
                            root.editDialogError = a3Controller.recordNotice
                        }
                    }
                }
            }
        }
    }

    // 1. 未登录状态：暖纸编辑双栏账号门禁（零深黑重色块，定制建筑墨线插画 + 呼吸感表单）
    Item {
        id: authGate
        anchors.fill: parent
        visible: !a3Controller.loggedIn

        property bool registerMode: false

        Item {
            anchors.centerIn: parent
            width: Math.min(parent.width - 32, 920)
            height: Math.min(parent.height - 24, 520)

            RowLayout {
                anchors.fill: parent
                spacing: 0

                // 左侧编辑插画与说明
                ColumnLayout {
                    Layout.preferredWidth: 400
                    Layout.fillHeight: true
                    Layout.rightMargin: 40
                    spacing: 16

                    EditorialImage {
                        Layout.fillWidth: true
                        Layout.fillHeight: true
                        Layout.minimumHeight: 260
                        source: "qrc:/qt/qml/Studio/assets/a3_auth_editorial.jpg"
                        radius: 6
                        fillMode: "cover"
                        showBorder: false
                        backdropColor: "#F2ECDE"
                    }

                    Text {
                        text: "A3 银行业务模拟工作台"
                        color: Theme.inkPrimary
                        font.family: Theme.serifFamily
                        font.pixelSize: 22
                        font.bold: true
                        Layout.fillWidth: true
                    }

                    Text {
                        text: "采用本地 SQLite 账本与 PBKDF2-HMAC-SHA256（60 万次迭代 + 独立随机盐）守护操作员账号。登录后即可编排客户、观察手写链表队列与动态窗口流转。"
                        color: Theme.inkSecondary
                        font.family: Theme.fontFamily
                        font.pixelSize: 13
                        lineHeight: 1.6
                        wrapMode: Text.WordWrap
                        Layout.fillWidth: true
                    }
                }

                // 中央 1px 发丝分割线
                Rectangle {
                    Layout.preferredWidth: 1
                    Layout.fillHeight: true
                    Layout.topMargin: 12
                    Layout.bottomMargin: 12
                    color: Theme.border
                }

                // 右侧清爽纸面表单
                ColumnLayout {
                    Layout.fillWidth: true
                    Layout.fillHeight: true
                    Layout.leftMargin: 44
                    spacing: 12

                    Item { Layout.fillHeight: true; Layout.maximumHeight: 28 }

                    RowLayout {
                        Layout.fillWidth: true
                        Text {
                            text: authGate.registerMode ? "注册操作员账号" : "操作员登录"
                            color: Theme.inkPrimary
                            font.family: Theme.serifFamily
                            font.pixelSize: 24
                            font.bold: true
                        }
                        Item { Layout.fillWidth: true }
                        AbstractButton {
                            id: authSwitchBtn
                            padding: 4
                            hoverEnabled: true
                            onClicked: authGate.registerMode = !authGate.registerMode
                            HoverHandler { cursorShape: Qt.PointingHandCursor }
                            contentItem: Text {
                                text: authGate.registerMode ? "已有账号，返回登录" : "注册新账号"
                                color: authSwitchBtn.down ? Theme.accent : (authSwitchBtn.hovered ? Theme.inkPrimary : Theme.inkSecondary)
                                font.family: Theme.fontFamily
                                font.pixelSize: 13
                                font.weight: Font.Medium
                                font.underline: true
                                scale: authSwitchBtn.down ? 0.96 : 1.0
                                Behavior on scale { NumberAnimation { duration: 85; easing.type: Easing.OutCubic } }
                            }
                            background: null
                        }
                    }

                    Text {
                        text: authGate.registerMode
                              ? "创建本地唯一用户名与登录密码，密钥将自动加盐派生后落库。"
                              : "输入本地已注册的操作员凭据以进入营业厅模拟与账本统计。"
                        color: Theme.inkMuted
                        font.family: Theme.fontFamily
                        font.pixelSize: 13
                        wrapMode: Text.WordWrap
                        Layout.fillWidth: true
                        Layout.bottomMargin: 6
                    }

                    Text { text: "用户名"; color: Theme.inkSecondary; font.family: Theme.fontFamily; font.pixelSize: 12; font.weight: Font.Medium }
                    StudioField {
                        id: authUsername
                        placeholderText: "请输入唯一用户名"
                        Layout.fillWidth: true
                    }

                    Text { text: "密码"; color: Theme.inkSecondary; font.family: Theme.fontFamily; font.pixelSize: 12; font.weight: Font.Medium; Layout.topMargin: 2 }
                    StudioField {
                        id: authPassword
                        placeholderText: "请输入密码"
                        echoMode: TextInput.Password
                        Layout.fillWidth: true
                        onAccepted: {
                            if (!authGate.registerMode) {
                                a3Controller.login(authUsername.text, authPassword.text)
                                authPassword.text = ""
                            }
                        }
                    }

                    Text {
                        visible: authGate.registerMode
                        text: "确认密码"
                        color: Theme.inkSecondary
                        font.family: Theme.fontFamily
                        font.pixelSize: 12
                        font.weight: Font.Medium
                        Layout.topMargin: 2
                    }
                    StudioField {
                        id: authConfirm
                        visible: authGate.registerMode
                        placeholderText: "再次输入密码以确认"
                        echoMode: TextInput.Password
                        Layout.fillWidth: true
                    }

                    Text {
                        visible: a3Controller.authNotice.length > 0
                        text: a3Controller.authNotice
                        color: a3Controller.authNoticeIsError ? Theme.danger : Theme.emerald
                        font.family: Theme.fontFamily
                        font.pixelSize: 13
                        wrapMode: Text.WordWrap
                        Layout.fillWidth: true
                        Layout.topMargin: 4
                    }

                    StudioButton {
                        Layout.fillWidth: true
                        Layout.topMargin: 10
                        implicitHeight: 42
                        variant: "primary"
                        text: authGate.registerMode ? "创建账号并加密落库" : "登录进入 A3 工作区"
                        onClicked: {
                            if (authGate.registerMode) {
                                if (a3Controller.registerUser(authUsername.text, authPassword.text, authConfirm.text)) {
                                    authGate.registerMode = false
                                    authPassword.text = ""
                                    authConfirm.text = ""
                                }
                            } else {
                                a3Controller.login(authUsername.text, authPassword.text)
                                authPassword.text = ""
                            }
                        }
                    }

                    Item { Layout.fillHeight: true }
                }
            }
        }
    }

    // 2. 已登录状态：扁平通栏下划线导航 + 四业务子页签
    ColumnLayout {
        anchors.fill: parent
        visible: a3Controller.loggedIn
        spacing: 16

        // 顶部下划线子导航条（无卡片套壳，仅 1px 底部发丝分隔）
        Item {
            Layout.fillWidth: true
            implicitHeight: 46

            RowLayout {
                anchors.fill: parent
                spacing: 26

                Repeater {
                    model: ["客户录入", "营业厅实时模拟", "记录与统计", "个人账号"]
                    delegate: AbstractButton {
                        id: a3TabBtn
                        objectName: "a3SubTab_" + index
                        Layout.fillHeight: true
                        implicitWidth: tabLabel.implicitWidth + 8
                        padding: 0
                        hoverEnabled: true
                        onClicked: root.currentSubTab = index

                        HoverHandler { cursorShape: Qt.PointingHandCursor }

                        contentItem: Item {
                            Text {
                                id: tabLabel
                                anchors.centerIn: parent
                                text: modelData
                                color: root.currentSubTab === index
                                       ? Theme.inkPrimary
                                       : (a3TabBtn.hovered || a3TabBtn.down ? Theme.inkPrimary : Theme.inkMuted)
                                font.family: Theme.fontFamily
                                font.pixelSize: 14
                                font.weight: root.currentSubTab === index ? Font.DemiBold : Font.Normal
                                scale: a3TabBtn.down ? 0.96 : 1.0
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

                Text {
                    text: a3Controller.displayName + "（" + a3Controller.username + "）"
                    color: Theme.inkSecondary
                    font.family: Theme.fontFamily
                    font.pixelSize: 13
                }

                Rectangle { width: 1; height: 14; color: Theme.borderStrong }

                AbstractButton {
                    id: logoutBtn
                    padding: 4
                    hoverEnabled: true
                    onClicked: a3Controller.logout()
                    HoverHandler { cursorShape: Qt.PointingHandCursor }
                    contentItem: Text {
                        text: "退出登录"
                        color: logoutBtn.down ? Theme.danger : (logoutBtn.hovered ? Theme.inkPrimary : Theme.inkMuted)
                        font.family: Theme.fontFamily
                        font.pixelSize: 13
                        font.underline: logoutBtn.hovered
                        scale: logoutBtn.down ? 0.96 : 1.0
                        Behavior on scale { NumberAnimation { duration: 85; easing.type: Easing.OutCubic } }
                    }
                    background: null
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

        // 子页面栈
        StackLayout {
            Layout.fillWidth: true
            Layout.fillHeight: true
            currentIndex: root.currentSubTab

            // === 子页 0：客户录入（左编排面板 | 1px 竖发丝线 | 右宽松客户清单表） ===
            RowLayout {
                spacing: 0

                // 左侧：扁平导入与单条录入工作栏（零堆叠、零套盒）
                ScrollView {
                    Layout.preferredWidth: 320
                    Layout.fillHeight: true
                    clip: true
                    contentWidth: availableWidth

                    ColumnLayout {
                        width: parent.width - 24
                        spacing: 14

                        Text {
                            text: "快速导入"
                            color: Theme.inkPrimary
                            font.family: Theme.serifFamily
                            font.pixelSize: 17
                            font.bold: true
                        }

                        StudioButton {
                            text: "加载官方 5 人固定样例"
                            variant: "primary"
                            implicitHeight: 36
                            Layout.fillWidth: true
                            onClicked: a3Controller.loadSampleCustomers()
                        }

                        StudioButton {
                            text: "从本地导入 CSV 文件"
                            implicitHeight: 34
                            Layout.fillWidth: true
                            onClicked: csvFileDialog.open()
                        }

                        RowLayout {
                            Layout.fillWidth: true
                            spacing: 8
                            Text { text: "随机人数"; color: Theme.inkSecondary; font.family: Theme.fontFamily; font.pixelSize: 12 }
                            StudioSpinBox {
                                id: randCountSpin
                                from: 1; to: 50; value: 8
                                editable: true
                                implicitWidth: 86
                                implicitHeight: 32
                            }
                            StudioButton {
                                text: "随机生成"
                                implicitHeight: 32
                                Layout.fillWidth: true
                                onClicked: a3Controller.generateRandomCustomers(randCountSpin.value)
                            }
                        }

                        Rectangle {
                            Layout.fillWidth: true
                            Layout.topMargin: 6
                            Layout.bottomMargin: 4
                            height: 1
                            color: Theme.border
                        }

                        Text {
                            text: "手工添加客户"
                            color: Theme.inkPrimary
                            font.family: Theme.serifFamily
                            font.pixelSize: 17
                            font.bold: true
                        }

                        ColumnLayout {
                            Layout.fillWidth: true
                            spacing: 6
                            Text { text: "客户姓名"; color: Theme.inkSecondary; font.family: Theme.fontFamily; font.pixelSize: 12 }
                            StudioField {
                                id: newNameField
                                placeholderText: "例如：陈晓"
                                implicitHeight: 36
                                Layout.fillWidth: true
                            }
                        }

                        RowLayout {
                            Layout.fillWidth: true
                            spacing: 10
                            ColumnLayout {
                                Layout.fillWidth: true
                                spacing: 6
                                Text { text: "到达分钟 (0–719)"; color: Theme.inkSecondary; font.family: Theme.fontFamily; font.pixelSize: 12 }
                                StudioSpinBox {
                                    id: newArrivalSpin
                                    from: 0; to: 719; value: 0
                                    editable: true
                                    implicitHeight: 36
                                    Layout.fillWidth: true
                                }
                            }
                            ColumnLayout {
                                Layout.fillWidth: true
                                spacing: 6
                                Text { text: "固定时长（可选）"; color: Theme.inkSecondary; font.family: Theme.fontFamily; font.pixelSize: 12 }
                                StudioField {
                                    id: newFixedField
                                    placeholderText: "留空自动随机"
                                    implicitHeight: 36
                                    Layout.fillWidth: true
                                }
                            }
                        }

                        ColumnLayout {
                            Layout.fillWidth: true
                            spacing: 6
                            Text { text: "业务类型"; color: Theme.inkSecondary; font.family: Theme.fontFamily; font.pixelSize: 12 }
                            StudioSegmentedControl {
                                id: newTypeSeg
                                Layout.fillWidth: true
                                fillSegments: true
                                implicitHeight: 34
                                labels: ["一般业务（1–5m）", "特殊业务（1–15m）"]
                                currentIndex: 0
                            }
                        }

                        StudioButton {
                            text: "+ 添加到待模拟队列"
                            variant: "primary"
                            implicitHeight: 36
                            Layout.fillWidth: true
                            Layout.topMargin: 4
                            onClicked: {
                                if (a3Controller.addCustomer(newNameField.text, newArrivalSpin.value, newTypeSeg.currentIndex === 1, newFixedField.text)) {
                                    newNameField.text = ""
                                    newFixedField.text = ""
                                }
                            }
                        }

                        Text {
                            visible: a3Controller.inputNotice.length > 0
                            text: a3Controller.inputNotice
                            color: a3Controller.inputNoticeIsError ? Theme.danger : Theme.emerald
                            font.family: Theme.fontFamily
                            font.pixelSize: 13
                            lineHeight: 1.5
                            wrapMode: Text.WordWrap
                            Layout.fillWidth: true
                        }
                    }
                }

                // 竖向 1px 发丝线
                Rectangle {
                    Layout.preferredWidth: 1
                    Layout.fillHeight: true
                    color: Theme.border
                }

                // 右侧：清朗横线账本表（无圆角行卡片、无圆角类型胶囊）
                ColumnLayout {
                    Layout.fillWidth: true
                    Layout.fillHeight: true
                    Layout.leftMargin: 24
                    spacing: 12

                    RowLayout {
                        Layout.fillWidth: true
                        spacing: 12

                        Text {
                            text: "当日待模拟客户清单"
                            color: Theme.inkPrimary
                            font.family: Theme.serifFamily
                            font.pixelSize: 18
                            font.bold: true
                        }

                        Text {
                            text: "共 " + a3Controller.customerCount + " 位"
                            color: Theme.inkMuted
                            font.family: Theme.fontFamily
                            font.pixelSize: 13
                        }

                        Item { Layout.fillWidth: true }

                        AbstractButton {
                            id: clearCustBtn
                            enabled: a3Controller.customerCount > 0
                            opacity: enabled ? 1.0 : 0.35
                            padding: 4
                            hoverEnabled: true
                            onClicked: a3Controller.clearCustomers()
                            HoverHandler { cursorShape: clearCustBtn.enabled ? Qt.PointingHandCursor : Qt.ArrowCursor }
                            contentItem: Text {
                                text: "清空列表"
                                color: clearCustBtn.down ? Theme.danger : (clearCustBtn.hovered ? Theme.danger : Theme.inkSecondary)
                                font.family: Theme.fontFamily
                                font.pixelSize: 13
                                font.underline: clearCustBtn.hovered && clearCustBtn.enabled
                            }
                            background: null
                        }

                        StudioButton {
                            text: "前往营业厅模拟 →"
                            variant: "secondary"
                            implicitHeight: 32
                            onClicked: root.currentSubTab = 1
                        }
                    }

                    // 纸面表格容器（微圆角 4px，内部仅用 1px 横发丝线分栏）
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

                            // 表头行
                            Rectangle {
                                Layout.fillWidth: true
                                implicitHeight: 38
                                color: Theme.canvasBg

                                RowLayout {
                                    anchors.fill: parent
                                    anchors.leftMargin: 18
                                    anchors.rightMargin: 18
                                    spacing: 12
                                    Text { text: "序号"; Layout.preferredWidth: 52; color: Theme.inkMuted; font.family: Theme.fontFamily; font.pixelSize: 12; font.weight: Font.Medium }
                                    Text { text: "客户姓名"; Layout.fillWidth: true; color: Theme.inkMuted; font.family: Theme.fontFamily; font.pixelSize: 12; font.weight: Font.Medium }
                                    Text { text: "到达时刻"; Layout.preferredWidth: 130; color: Theme.inkMuted; font.family: Theme.fontFamily; font.pixelSize: 12; font.weight: Font.Medium }
                                    Text { text: "业务类型"; Layout.preferredWidth: 112; color: Theme.inkMuted; font.family: Theme.fontFamily; font.pixelSize: 12; font.weight: Font.Medium }
                                    Text { text: "办理时长"; Layout.preferredWidth: 112; color: Theme.inkMuted; font.family: Theme.fontFamily; font.pixelSize: 12; font.weight: Font.Medium }
                                    Text { text: "操作"; Layout.preferredWidth: 56; horizontalAlignment: Text.AlignRight; color: Theme.inkMuted; font.family: Theme.fontFamily; font.pixelSize: 12; font.weight: Font.Medium }
                                }

                                Rectangle {
                                    anchors.left: parent.left
                                    anchors.right: parent.right
                                    anchors.bottom: parent.bottom
                                    height: 1
                                    color: Theme.borderStrong
                                }
                            }

                            // 空表引导态
                            Item {
                                visible: a3Controller.customerCount === 0
                                Layout.fillWidth: true
                                Layout.fillHeight: true

                                ColumnLayout {
                                    anchors.centerIn: parent
                                    spacing: 10
                                    Text {
                                        Layout.alignment: Qt.AlignHCenter
                                        text: "当前待模拟清单为空"
                                        color: Theme.inkPrimary
                                        font.family: Theme.serifFamily
                                        font.pixelSize: 17
                                        font.bold: true
                                    }
                                    Text {
                                        Layout.alignment: Qt.AlignHCenter
                                        text: "可从左侧手工添加、随机生成，或直接载入官方 5 人样例验证均留指标。"
                                        color: Theme.inkMuted
                                        font.family: Theme.fontFamily
                                        font.pixelSize: 13
                                    }
                                    StudioButton {
                                        Layout.alignment: Qt.AlignHCenter
                                        Layout.topMargin: 6
                                        text: "加载官方 5 人固定样例"
                                        variant: "primary"
                                        implicitHeight: 36
                                        onClicked: a3Controller.loadSampleCustomers()
                                    }
                                }
                            }

                            ListView {
                                visible: a3Controller.customerCount > 0
                                Layout.fillWidth: true
                                Layout.fillHeight: true
                                clip: true
                                spacing: 0
                                model: a3Controller.customers
                                delegate: Item {
                                    id: custRow
                                    width: ListView.view.width
                                    height: 44

                                    HoverHandler { id: custRowHover }

                                    Rectangle {
                                        anchors.fill: parent
                                        color: custRowHover.hovered ? Theme.canvasBg : Theme.surface
                                        Behavior on color { ColorAnimation { duration: 100 } }
                                    }

                                    RowLayout {
                                        anchors.fill: parent
                                        anchors.leftMargin: 18
                                        anchors.rightMargin: 18
                                        spacing: 12

                                        Text {
                                            text: String(index + 1).padStart(2, "0")
                                            Layout.preferredWidth: 52
                                            color: Theme.inkMuted
                                            font.family: Theme.fontFamily
                                            font.pixelSize: 13
                                        }

                                        Text {
                                            text: modelData.name
                                            Layout.fillWidth: true
                                            color: Theme.inkPrimary
                                            font.family: Theme.fontFamily
                                            font.pixelSize: 14
                                            font.weight: Font.Medium
                                            elide: Text.ElideRight
                                        }

                                        Text {
                                            text: modelData.arrivalText + " (+" + modelData.arrivalMinute + "m)"
                                            Layout.preferredWidth: 130
                                            color: Theme.inkSecondary
                                            font.family: Theme.fontFamily
                                            font.pixelSize: 13
                                        }

                                        RowLayout {
                                            Layout.preferredWidth: 112
                                            spacing: 6
                                            Rectangle {
                                                width: 6
                                                height: 6
                                                radius: 3
                                                color: modelData.isSpecial ? Theme.amber : Theme.emerald
                                            }
                                            Text {
                                                text: modelData.serviceTypeText
                                                color: modelData.isSpecial ? Theme.amber : Theme.emerald
                                                font.family: Theme.fontFamily
                                                font.pixelSize: 13
                                                font.weight: Font.Medium
                                            }
                                        }

                                        Text {
                                            text: modelData.fixedText
                                            Layout.preferredWidth: 112
                                            color: Theme.inkSecondary
                                            font.family: Theme.fontFamily
                                            font.pixelSize: 13
                                        }

                                        AbstractButton {
                                            id: delCustBtn
                                            Layout.preferredWidth: 56
                                            implicitHeight: 28
                                            padding: 0
                                            hoverEnabled: true
                                            onClicked: a3Controller.removeCustomer(index)
                                            HoverHandler { cursorShape: Qt.PointingHandCursor }
                                            contentItem: Text {
                                                text: "移除"
                                                horizontalAlignment: Text.AlignRight
                                                verticalAlignment: Text.AlignVCenter
                                                color: delCustBtn.down ? Theme.danger : (delCustBtn.hovered ? Theme.danger : Theme.inkMuted)
                                                font.family: Theme.fontFamily
                                                font.pixelSize: 13
                                                font.underline: delCustBtn.hovered
                                            }
                                            background: null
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
            }

            // === 子页 1：营业厅实时模拟（宽松单行控制条 + 发丝指标账本 + 左右分栏主舞台） ===
            ColumnLayout {
                spacing: 14

                // 无盒控制条：左侧调度控制 + 连体倍速切换，右侧营业参数与入库
                RowLayout {
                    Layout.fillWidth: true
                    spacing: 10

                    StudioButton {
                        text: a3Controller.simRunning ? (a3Controller.simPaused ? "继续" : "暂停") : "开始模拟"
                        variant: "primary"
                        implicitHeight: 34
                        onClicked: {
                            if (a3Controller.simRunning) {
                                a3Controller.togglePauseSimulation()
                            } else {
                                a3Controller.setBusinessDate(simDateField.text)
                                a3Controller.startSimulation()
                            }
                        }
                    }

                    StudioButton {
                        text: "单步"
                        implicitHeight: 34
                        leftPadding: 12; rightPadding: 12
                        onClicked: {
                            a3Controller.setBusinessDate(simDateField.text)
                            a3Controller.stepSimulation()
                        }
                    }

                    StudioButton {
                        text: "一键完成"
                        implicitHeight: 34
                        leftPadding: 12; rightPadding: 12
                        onClicked: {
                            a3Controller.setBusinessDate(simDateField.text)
                            a3Controller.runToCompletion()
                        }
                    }

                    StudioButton {
                        text: "重置"
                        variant: "ghost"
                        implicitHeight: 34
                        leftPadding: 10; rightPadding: 10
                        onClicked: a3Controller.resetSimulation()
                    }

                    StudioSegmentedControl {
                        implicitHeight: 34
                        segmentMinWidth: 34
                        labels: ["1×", "2×", "4×", "8×"]
                        currentIndex: {
                            if (a3Controller.speedMultiplier === 1) return 0
                            if (a3Controller.speedMultiplier === 2) return 1
                            if (a3Controller.speedMultiplier === 4) return 2
                            return 3
                        }
                        onActivated: function(idx) {
                            var speeds = [1, 2, 4, 8]
                            a3Controller.setSpeedMultiplier(speeds[idx])
                        }
                    }

                    Item { Layout.fillWidth: true }

                    Text { text: "营业日"; color: Theme.inkSecondary; font.family: Theme.fontFamily; font.pixelSize: 12 }
                    StudioField {
                        id: simDateField
                        text: a3Controller.businessDate
                        enabled: !a3Controller.simRunning
                        implicitWidth: 108
                        implicitHeight: 32
                        font.pixelSize: 13
                        onEditingFinished: a3Controller.setBusinessDate(text)
                    }

                    Text { text: "一般窗"; color: Theme.inkSecondary; font.family: Theme.fontFamily; font.pixelSize: 12 }
                    StudioSpinBox {
                        from: 0; to: 12
                        value: a3Controller.generalWindowCount
                        enabled: !a3Controller.simRunning
                        implicitWidth: 78
                        implicitHeight: 32
                        onValueModified: a3Controller.setGeneralWindowCount(value)
                    }

                    Text { text: "特殊窗"; color: Theme.inkSecondary; font.family: Theme.fontFamily; font.pixelSize: 12 }
                    StudioSpinBox {
                        from: 1; to: 12
                        value: a3Controller.specialWindowCount
                        enabled: !a3Controller.simRunning
                        implicitWidth: 78
                        implicitHeight: 32
                        onValueModified: a3Controller.setSpecialWindowCount(value)
                    }

                    StudioButton {
                        text: "保存结果"
                        variant: (a3Controller.hasSimResult && !a3Controller.simRunning) ? "accent" : "secondary"
                        implicitHeight: 34
                        enabled: a3Controller.hasSimResult && !a3Controller.simRunning
                        onClicked: {
                            var existing = a3Controller.existingRecordCountForSimDate()
                            if (existing > 0) {
                                root.pendingOverwriteCount = existing
                                overwriteDialog.open()
                            } else if (a3Controller.saveSimulationResult()) {
                                root.currentSubTab = 2
                            }
                        }
                    }
                }

                // 扁平四列指标账本带（无圆角卡、无竖线彩条，仅 1px 暖灰发丝线分隔）
                Item {
                    Layout.fillWidth: true
                    implicitHeight: 96

                    Rectangle { anchors.left: parent.left; anchors.right: parent.right; anchors.top: parent.top; height: 1; color: Theme.border }
                    Rectangle { anchors.left: parent.left; anchors.right: parent.right; anchors.bottom: parent.bottom; height: 1; color: Theme.border }

                    RowLayout {
                        anchors.fill: parent
                        spacing: 0

                        KpiCard {
                            Layout.fillWidth: true
                            Layout.fillHeight: true
                            Layout.preferredWidth: 150
                            label: "当前模拟时钟（08:00–20:00）"
                            value: a3Controller.currentTimeText
                            caption: a3Controller.simStatusText
                        }

                        Rectangle { Layout.preferredWidth: 1; Layout.preferredHeight: 48; color: Theme.border }

                        KpiCard {
                            Layout.preferredWidth: 185
                            Layout.fillHeight: true
                            label: "已办结 / 总客户"
                            value: a3Controller.servedCount + " / " + a3Controller.customerCount
                            caption: a3Controller.simFinished ? "全部办理完成" : "离散事件链推进"
                        }

                        Rectangle { Layout.preferredWidth: 1; Layout.preferredHeight: 48; color: Theme.border }

                        KpiCard {
                            Layout.preferredWidth: 210
                            Layout.fillHeight: true
                            label: "一般业务平均逗留"
                            value: a3Controller.simGeneralAvgStay
                            caption: "已办 " + a3Controller.simGeneralCount + " 人"
                            showDot: true
                            dotColor: Theme.emerald
                        }

                        Rectangle { Layout.preferredWidth: 1; Layout.preferredHeight: 48; color: Theme.border }

                        KpiCard {
                            Layout.preferredWidth: 210
                            Layout.fillHeight: true
                            label: "特殊业务平均逗留"
                            value: a3Controller.simSpecialAvgStay
                            caption: "已办 " + a3Controller.simSpecialCount + " 人"
                            showDot: true
                            dotColor: Theme.amber
                        }
                    }
                }

                // 下方主工作区：左侧动态窗口 + 手写链表队列 | 1px 竖发丝线 | 右侧甘特画布
                RowLayout {
                    Layout.fillWidth: true
                    Layout.fillHeight: true
                    spacing: 0

                    // 左侧结构列
                    ColumnLayout {
                        Layout.preferredWidth: 424
                        Layout.fillHeight: true
                        Layout.rightMargin: 20
                        spacing: 14

                        // 动态营业窗口网格
                        RowLayout {
                            Layout.fillWidth: true
                            Text {
                                text: "动态营业窗口"
                                color: Theme.inkPrimary
                                font.family: Theme.serifFamily
                                font.pixelSize: 16
                                font.bold: true
                            }
                            Text {
                                text: "共 " + (a3Controller.generalWindowCount + a3Controller.specialWindowCount) + " 个窗口"
                                color: Theme.inkMuted
                                font.family: Theme.fontFamily
                                font.pixelSize: 12
                            }
                            Item { Layout.fillWidth: true }
                        }

                        GridView {
                            Layout.fillWidth: true
                            Layout.preferredHeight: 196
                            clip: true
                            cellWidth: Math.floor(width / 2)
                            cellHeight: 92
                            model: a3Controller.windows
                            delegate: Item {
                                width: GridView.view.cellWidth
                                height: GridView.view.cellHeight

                                Rectangle {
                                    anchors.top: parent.top
                                    anchors.bottom: parent.bottom
                                    anchors.left: parent.left
                                    anchors.right: parent.right
                                    anchors.leftMargin: index % 2 === 0 ? 0 : 5
                                    anchors.rightMargin: index % 2 === 0 ? 5 : 0
                                    anchors.topMargin: 4
                                    anchors.bottomMargin: 4
                                    radius: Theme.radiusSheet
                                    color: Theme.surface
                                    border.width: 1
                                    border.color: modelData.busy
                                                  ? (modelData.isSpecial ? Theme.amber : Theme.emerald)
                                                  : Theme.border
                                    clip: true
                                    Behavior on border.color { ColorAnimation { duration: 160 } }

                                    // 仅办理中在顶部显示极细 2px 水平状态线（杜绝左侧竖线彩条）
                                    Rectangle {
                                        anchors.left: parent.left
                                        anchors.right: parent.right
                                        anchors.top: parent.top
                                        height: 2
                                        color: modelData.isSpecial ? Theme.amber : Theme.emerald
                                        opacity: modelData.busy ? 1.0 : 0.0
                                        Behavior on opacity { NumberAnimation { duration: 160 } }
                                    }

                                    ColumnLayout {
                                        anchors.fill: parent
                                        anchors.leftMargin: 12
                                        anchors.rightMargin: 12
                                        anchors.topMargin: 10
                                        anchors.bottomMargin: 10
                                        spacing: 4

                                        RowLayout {
                                            Layout.fillWidth: true
                                            Text {
                                                text: modelData.number + " 号 · " + modelData.typeText
                                                color: Theme.inkPrimary
                                                font.family: Theme.fontFamily
                                                font.pixelSize: 12
                                                font.weight: Font.DemiBold
                                            }
                                            Item { Layout.fillWidth: true }
                                            Text {
                                                text: modelData.ticketText
                                                color: modelData.busy
                                                       ? (modelData.isSpecial ? Theme.amber : Theme.emerald)
                                                       : Theme.inkMuted
                                                font.family: Theme.fontFamily
                                                font.pixelSize: 12
                                                font.weight: Font.DemiBold
                                            }
                                        }

                                        Text {
                                            text: modelData.customerName + " · " + modelData.elapsedText
                                            color: Theme.inkSecondary
                                            font.family: Theme.fontFamily
                                            font.pixelSize: 12
                                            elide: Text.ElideRight
                                            Layout.fillWidth: true
                                        }

                                        Item { Layout.fillHeight: true }

                                        // 极简平直进度条
                                        Rectangle {
                                            Layout.fillWidth: true
                                            height: 3
                                            color: Theme.surfaceSoft
                                            Rectangle {
                                                height: parent.height
                                                width: parent.width * modelData.progress
                                                color: modelData.isSpecial ? Theme.amber : Theme.emerald
                                                Behavior on width { NumberAnimation { duration: 180; easing.type: Easing.OutCubic } }
                                            }
                                        }
                                    }
                                }
                            }
                        }

                        Rectangle { Layout.fillWidth: true; height: 1; color: Theme.border }

                        // 手写单链表等候队列（数据结构图元风，无圆角框套壳）
                        RowLayout {
                            Layout.fillWidth: true
                            Text {
                                text: "手写链表等候队列"
                                color: Theme.inkPrimary
                                font.family: Theme.serifFamily
                                font.pixelSize: 16
                                font.bold: true
                            }
                            Text {
                                text: "WaitingQueue"
                                color: Theme.inkMuted
                                font.family: Theme.fontFamily
                                font.pixelSize: 12
                            }
                            Item { Layout.fillWidth: true }
                        }

                        // 一般队列链
                        ColumnLayout {
                            Layout.fillWidth: true
                            spacing: 6

                            RowLayout {
                                spacing: 6
                                Rectangle { width: 6; height: 6; radius: 3; color: Theme.emerald }
                                Text {
                                    text: "一般队列（" + a3Controller.generalQueue.length + " 人排队）"
                                    color: Theme.inkSecondary
                                    font.family: Theme.fontFamily
                                    font.pixelSize: 12
                                    font.weight: Font.Medium
                                }
                            }

                            Item {
                                Layout.fillWidth: true
                                implicitHeight: 42

                                Text {
                                    visible: a3Controller.generalQueue.length === 0
                                    anchors.verticalCenter: parent.verticalCenter
                                    anchors.left: parent.left
                                    text: "generalHead_ → nullptr（队列为空）"
                                    color: Theme.inkMuted
                                    font.family: Theme.fontFamily
                                    font.pixelSize: 12
                                }

                                ListView {
                                    visible: a3Controller.generalQueue.length > 0
                                    anchors.fill: parent
                                    orientation: ListView.Horizontal
                                    spacing: 6
                                    clip: true
                                    model: a3Controller.generalQueue
                                    delegate: Row {
                                        anchors.verticalCenter: parent ? parent.verticalCenter : undefined
                                        spacing: 6
                                        Rectangle {
                                            height: 30
                                            width: gNodeLabel.implicitWidth + 18
                                            radius: 3
                                            color: Theme.surface
                                            border.width: 1
                                            border.color: Theme.emerald
                                            Text {
                                                id: gNodeLabel
                                                anchors.centerIn: parent
                                                text: modelData.ticketText + " " + modelData.name
                                                color: Theme.emerald
                                                font.family: Theme.fontFamily
                                                font.pixelSize: 12
                                                font.weight: Font.Medium
                                            }
                                        }
                                        Text {
                                            anchors.verticalCenter: parent.verticalCenter
                                            text: index < a3Controller.generalQueue.length - 1 ? "→" : "→ null"
                                            color: Theme.inkMuted
                                            font.family: Theme.fontFamily
                                            font.pixelSize: 12
                                        }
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

                        // 特殊队列链
                        ColumnLayout {
                            Layout.fillWidth: true
                            spacing: 6

                            RowLayout {
                                spacing: 6
                                Rectangle { width: 6; height: 6; radius: 3; color: Theme.amber }
                                Text {
                                    text: "特殊队列（" + a3Controller.specialQueue.length + " 人排队）"
                                    color: Theme.inkSecondary
                                    font.family: Theme.fontFamily
                                    font.pixelSize: 12
                                    font.weight: Font.Medium
                                }
                            }

                            Item {
                                Layout.fillWidth: true
                                implicitHeight: 42

                                Text {
                                    visible: a3Controller.specialQueue.length === 0
                                    anchors.verticalCenter: parent.verticalCenter
                                    anchors.left: parent.left
                                    text: "specialHead_ → nullptr（队列为空）"
                                    color: Theme.inkMuted
                                    font.family: Theme.fontFamily
                                    font.pixelSize: 12
                                }

                                ListView {
                                    visible: a3Controller.specialQueue.length > 0
                                    anchors.fill: parent
                                    orientation: ListView.Horizontal
                                    spacing: 6
                                    clip: true
                                    model: a3Controller.specialQueue
                                    delegate: Row {
                                        anchors.verticalCenter: parent ? parent.verticalCenter : undefined
                                        spacing: 6
                                        Rectangle {
                                            height: 30
                                            width: sNodeLabel.implicitWidth + 18
                                            radius: 3
                                            color: Theme.surface
                                            border.width: 1
                                            border.color: Theme.amber
                                            Text {
                                                id: sNodeLabel
                                                anchors.centerIn: parent
                                                text: modelData.ticketText + " " + modelData.name
                                                color: Theme.amber
                                                font.family: Theme.fontFamily
                                                font.pixelSize: 12
                                                font.weight: Font.Medium
                                            }
                                        }
                                        Text {
                                            anchors.verticalCenter: parent.verticalCenter
                                            text: index < a3Controller.specialQueue.length - 1 ? "→" : "→ null"
                                            color: Theme.inkMuted
                                            font.family: Theme.fontFamily
                                            font.pixelSize: 12
                                        }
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

                        Item { Layout.fillHeight: true }
                    }

                    // 竖向 1px 发丝分割线
                    Rectangle {
                        Layout.preferredWidth: 1
                        Layout.fillHeight: true
                        color: Theme.border
                    }

                    // 右侧：纯 C++ 矢量甘特时间轴
                    ColumnLayout {
                        Layout.fillWidth: true
                        Layout.fillHeight: true
                        Layout.leftMargin: 20
                        spacing: 10

                        RowLayout {
                            Layout.fillWidth: true
                            Text {
                                text: "客户排队与办理实时甘特时间轴"
                                color: Theme.inkPrimary
                                font.family: Theme.serifFamily
                                font.pixelSize: 16
                                font.bold: true
                            }
                            Item { Layout.fillWidth: true }
                            Text {
                                text: "C++ QPainter 矢量绘制"
                                color: Theme.inkMuted
                                font.family: Theme.fontFamily
                                font.pixelSize: 12
                            }
                        }

                        Rectangle {
                            Layout.fillWidth: true
                            Layout.fillHeight: true
                            radius: Theme.radiusSheet
                            color: Theme.surface
                            border.width: 1
                            border.color: Theme.border
                            clip: true

                            A3GanttCanvas {
                                anchors.fill: parent
                                controller: a3Controller
                                useSavedRecords: false
                            }
                        }
                    }
                }
            }

            // === 子页 2：记录与统计（无盒筛选条 + 扁平指标带 + 横线账本与甘特联动） ===
            ColumnLayout {
                spacing: 14

                RowLayout {
                    Layout.fillWidth: true
                    spacing: 10

                    Text { text: "选择营业日"; color: Theme.inkSecondary; font.family: Theme.fontFamily; font.pixelSize: 12 }
                    StudioComboBox {
                        id: dateCombo
                        model: a3Controller.businessDates
                        implicitWidth: 148
                        implicitHeight: 34
                        Component.onCompleted: root.syncDateComboIndex()
                        onActivated: a3Controller.selectDate(currentText)
                    }
                    StudioButton {
                        text: "刷新"
                        implicitHeight: 34
                        onClicked: a3Controller.refreshBusinessDates()
                    }

                    Text {
                        visible: a3Controller.recordNotice.length > 0
                        text: a3Controller.recordNotice
                        color: a3Controller.recordNoticeIsError ? Theme.danger : Theme.emerald
                        font.family: Theme.fontFamily
                        font.pixelSize: 13
                        elide: Text.ElideRight
                        Layout.fillWidth: true
                        Layout.leftMargin: 8
                    }

                    Item {
                        visible: a3Controller.recordNotice.length === 0
                        Layout.fillWidth: true
                    }

                    StudioField {
                        id: ticketSearchField
                        placeholderText: "按取号编号查询（如 003）"
                        implicitWidth: 196
                        implicitHeight: 34
                        font.pixelSize: 13
                        onAccepted: a3Controller.searchTicket(text)
                    }
                    StudioButton {
                        text: "查号定位"
                        variant: "primary"
                        implicitHeight: 34
                        onClicked: a3Controller.searchTicket(ticketSearchField.text)
                    }
                }

                // 扁平四列日结指标带
                Item {
                    Layout.fillWidth: true
                    implicitHeight: 96

                    Rectangle { anchors.left: parent.left; anchors.right: parent.right; anchors.top: parent.top; height: 1; color: Theme.border }
                    Rectangle { anchors.left: parent.left; anchors.right: parent.right; anchors.bottom: parent.bottom; height: 1; color: Theme.border }

                    RowLayout {
                        anchors.fill: parent
                        spacing: 0

                        KpiCard {
                            Layout.fillWidth: true
                            Layout.fillHeight: true
                            label: "一般业务已办人数"
                            value: String(a3Controller.generalServedCount)
                            caption: "营业日 " + (a3Controller.selectedDate.length > 0 ? a3Controller.selectedDate : "—")
                            showDot: true
                            dotColor: Theme.emerald
                        }

                        Rectangle { Layout.preferredWidth: 1; Layout.preferredHeight: 48; color: Theme.border }

                        KpiCard {
                            Layout.fillWidth: true
                            Layout.fillHeight: true
                            label: "一般业务平均逗留"
                            value: a3Controller.generalAvgStayText
                            caption: "逗留 = 结束时刻 − 到达时刻"
                        }

                        Rectangle { Layout.preferredWidth: 1; Layout.preferredHeight: 48; color: Theme.border }

                        KpiCard {
                            Layout.fillWidth: true
                            Layout.fillHeight: true
                            label: "特殊业务已办人数"
                            value: String(a3Controller.specialServedCount)
                            caption: "营业日 " + (a3Controller.selectedDate.length > 0 ? a3Controller.selectedDate : "—")
                            showDot: true
                            dotColor: Theme.amber
                        }

                        Rectangle { Layout.preferredWidth: 1; Layout.preferredHeight: 48; color: Theme.border }

                        KpiCard {
                            Layout.fillWidth: true
                            Layout.fillHeight: true
                            label: "特殊业务平均逗留"
                            value: a3Controller.specialAvgStayText
                            caption: "关门前到达均计入当日"
                        }
                    }
                }

                RowLayout {
                    Layout.fillWidth: true
                    Layout.fillHeight: true
                    spacing: 20

                    // 左侧：横线账本记录表
                    Rectangle {
                        Layout.fillWidth: true
                        Layout.preferredWidth: 125
                        Layout.fillHeight: true
                        radius: Theme.radiusSheet
                        color: Theme.surface
                        border.width: 1
                        border.color: Theme.border
                        clip: true

                        ColumnLayout {
                            anchors.fill: parent
                            spacing: 0

                            Rectangle {
                                Layout.fillWidth: true
                                implicitHeight: 38
                                color: Theme.canvasBg

                                RowLayout {
                                    anchors.fill: parent
                                    anchors.leftMargin: 16
                                    anchors.rightMargin: 16
                                    spacing: 10
                                    Text { text: "编号"; Layout.preferredWidth: 46; color: Theme.inkMuted; font.family: Theme.fontFamily; font.pixelSize: 12; font.weight: Font.Medium }
                                    Text { text: "姓名"; Layout.fillWidth: true; color: Theme.inkMuted; font.family: Theme.fontFamily; font.pixelSize: 12; font.weight: Font.Medium }
                                    Text { text: "类型"; Layout.preferredWidth: 74; color: Theme.inkMuted; font.family: Theme.fontFamily; font.pixelSize: 12; font.weight: Font.Medium }
                                    Text { text: "到达"; Layout.preferredWidth: 50; color: Theme.inkMuted; font.family: Theme.fontFamily; font.pixelSize: 12; font.weight: Font.Medium }
                                    Text { text: "起止时刻"; Layout.preferredWidth: 104; color: Theme.inkMuted; font.family: Theme.fontFamily; font.pixelSize: 12; font.weight: Font.Medium }
                                    Text { text: "办理 / 逗留"; Layout.preferredWidth: 108; color: Theme.inkMuted; font.family: Theme.fontFamily; font.pixelSize: 12; font.weight: Font.Medium }
                                    Text { text: "操作"; Layout.preferredWidth: 44; horizontalAlignment: Text.AlignRight; color: Theme.inkMuted; font.family: Theme.fontFamily; font.pixelSize: 12; font.weight: Font.Medium }
                                }

                                Rectangle {
                                    anchors.left: parent.left
                                    anchors.right: parent.right
                                    anchors.bottom: parent.bottom
                                    height: 1
                                    color: Theme.borderStrong
                                }
                            }

                            // 无记录空态引导
                            Item {
                                visible: a3Controller.savedRecordsList.length === 0
                                Layout.fillWidth: true
                                Layout.fillHeight: true

                                ColumnLayout {
                                    anchors.centerIn: parent
                                    width: parent.width - 48
                                    spacing: 8
                                    Text {
                                        Layout.alignment: Qt.AlignHCenter
                                        text: "该营业日暂无已保存记录"
                                        color: Theme.inkPrimary
                                        font.family: Theme.serifFamily
                                        font.pixelSize: 16
                                        font.bold: true
                                    }
                                    Text {
                                        Layout.alignment: Qt.AlignHCenter
                                        horizontalAlignment: Text.AlignHCenter
                                        text: "完成营业厅模拟后点击「保存结果」，即可通过 SQLite 事务落库并在此查询与统计。"
                                        color: Theme.inkMuted
                                        font.family: Theme.fontFamily
                                        font.pixelSize: 13
                                        wrapMode: Text.WordWrap
                                        Layout.fillWidth: true
                                    }
                                }
                            }

                            ListView {
                                visible: a3Controller.savedRecordsList.length > 0
                                Layout.fillWidth: true
                                Layout.fillHeight: true
                                clip: true
                                spacing: 0
                                model: a3Controller.savedRecordsList
                                delegate: Item {
                                    width: ListView.view.width
                                    height: 42

                                    readonly property bool isHit: a3Controller.highlightedTicket === modelData.ticketNumber
                                    HoverHandler { id: recRowHover }

                                    Rectangle {
                                        anchors.fill: parent
                                        color: isHit ? Theme.accentSoft : (recRowHover.hovered ? Theme.canvasBg : Theme.surface)
                                        Behavior on color { ColorAnimation { duration: 100 } }
                                    }

                                    RowLayout {
                                        anchors.fill: parent
                                        anchors.leftMargin: 16
                                        anchors.rightMargin: 16
                                        spacing: 10

                                        Text {
                                            text: modelData.ticketText
                                            Layout.preferredWidth: 46
                                            font.family: Theme.fontFamily
                                            font.pixelSize: 13
                                            font.weight: Font.DemiBold
                                            color: isHit ? Theme.accent : Theme.inkPrimary
                                        }
                                        Text {
                                            text: modelData.name
                                            Layout.fillWidth: true
                                            color: Theme.inkPrimary
                                            font.family: Theme.fontFamily
                                            font.pixelSize: 13
                                            elide: Text.ElideRight
                                        }
                                        Text {
                                            text: modelData.serviceTypeText
                                            Layout.preferredWidth: 74
                                            color: modelData.isSpecial ? Theme.amber : Theme.emerald
                                            font.family: Theme.fontFamily
                                            font.pixelSize: 12
                                            font.weight: Font.Medium
                                        }
                                        Text {
                                            text: modelData.arrivalText
                                            Layout.preferredWidth: 50
                                            font.family: Theme.fontFamily
                                            font.pixelSize: 12
                                            color: Theme.inkSecondary
                                        }
                                        Text {
                                            text: modelData.startText + "–" + modelData.endText
                                            Layout.preferredWidth: 104
                                            font.family: Theme.fontFamily
                                            font.pixelSize: 12
                                            color: Theme.inkSecondary
                                            elide: Text.ElideRight
                                        }
                                        Text {
                                            text: modelData.serviceText + " / " + modelData.stayText
                                            Layout.preferredWidth: 108
                                            font.family: Theme.fontFamily
                                            font.pixelSize: 12
                                            color: Theme.inkSecondary
                                            elide: Text.ElideRight
                                        }

                                        AbstractButton {
                                            id: editRecBtn
                                            Layout.preferredWidth: 44
                                            implicitHeight: 28
                                            padding: 0
                                            hoverEnabled: true
                                            onClicked: root.openEditRecordDialog(modelData)
                                            HoverHandler { cursorShape: Qt.PointingHandCursor }
                                            contentItem: Text {
                                                text: "更正"
                                                horizontalAlignment: Text.AlignRight
                                                verticalAlignment: Text.AlignVCenter
                                                color: editRecBtn.down ? Theme.accent : (editRecBtn.hovered ? Theme.inkPrimary : Theme.inkSecondary)
                                                font.family: Theme.fontFamily
                                                font.pixelSize: 12
                                                font.weight: Font.Medium
                                                font.underline: editRecBtn.hovered
                                            }
                                            background: null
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

                    // 右侧：当日已保存记录甘特图
                    ColumnLayout {
                        Layout.fillWidth: true
                        Layout.preferredWidth: 100
                        Layout.fillHeight: true
                        spacing: 8

                        RowLayout {
                            Layout.fillWidth: true
                            Text {
                                text: "当日记录时间轴"
                                color: Theme.inkPrimary
                                font.family: Theme.serifFamily
                                font.pixelSize: 16
                                font.bold: true
                            }
                            Item { Layout.fillWidth: true }
                            Text {
                                text: "查号定位后自动联动高亮"
                                color: Theme.inkMuted
                                font.family: Theme.fontFamily
                                font.pixelSize: 12
                            }
                        }

                        Rectangle {
                            Layout.fillWidth: true
                            Layout.fillHeight: true
                            radius: Theme.radiusSheet
                            color: Theme.surface
                            border.width: 1
                            border.color: Theme.border
                            clip: true

                            A3GanttCanvas {
                                anchors.fill: parent
                                controller: a3Controller
                                useSavedRecords: true
                            }
                        }
                    }
                }
            }

            // === 子页 3：个人账号（定制安全插画左栏 | 1px 竖发丝线 | 右侧编辑风设置表） ===
            ScrollView {
                clip: true
                contentWidth: availableWidth

                Item {
                    width: parent.width
                    implicitHeight: Math.max(accountRow.implicitHeight + 32, 540)

                    RowLayout {
                        id: accountRow
                        anchors.horizontalCenter: parent.horizontalCenter
                        anchors.top: parent.top
                        anchors.topMargin: 16
                        width: Math.min(parent.width - 16, 940)
                        spacing: 0

                        // 左侧：定制插画 + 账号安全信息账本
                        ColumnLayout {
                            Layout.preferredWidth: 370
                            Layout.alignment: Qt.AlignTop
                            Layout.rightMargin: 40
                            spacing: 16

                            EditorialImage {
                                Layout.fillWidth: true
                                Layout.preferredHeight: 266
                                source: "qrc:/qt/qml/Studio/assets/a3_account_editorial.jpg"
                                radius: 6
                                fillMode: "cover"
                                showBorder: false
                                backdropColor: "#F4EFE9"
                            }

                            Text {
                                text: "操作员账号与安全"
                                color: Theme.inkPrimary
                                font.family: Theme.serifFamily
                                font.pixelSize: 20
                                font.bold: true
                            }

                            Text {
                                text: "所有凭据均保存在本地 SQLite 数据库中，每次注册与修改密码都会重新生成独立随机盐。"
                                color: Theme.inkSecondary
                                font.family: Theme.fontFamily
                                font.pixelSize: 13
                                lineHeight: 1.55
                                wrapMode: Text.WordWrap
                                Layout.fillWidth: true
                            }

                            // 极简发丝键值清单
                            ColumnLayout {
                                Layout.fillWidth: true
                                Layout.topMargin: 4
                                spacing: 0

                                Repeater {
                                    model: [
                                        { k: "登录用户名", v: a3Controller.username },
                                        { k: "当前显示名称", v: a3Controller.displayName },
                                        { k: "密钥派生算法", v: "PBKDF2-HMAC-SHA256" },
                                        { k: "迭代强度", v: "600,000 次 · 独立随机盐" }
                                    ]
                                    delegate: Item {
                                        Layout.fillWidth: true
                                        implicitHeight: 38

                                        Rectangle {
                                            anchors.left: parent.left
                                            anchors.right: parent.right
                                            anchors.top: parent.top
                                            height: 1
                                            color: Theme.dividerSubtle
                                        }

                                        RowLayout {
                                            anchors.fill: parent
                                            Text {
                                                text: modelData.k
                                                color: Theme.inkMuted
                                                font.family: Theme.fontFamily
                                                font.pixelSize: 12
                                            }
                                            Item { Layout.fillWidth: true }
                                            Text {
                                                text: modelData.v
                                                color: Theme.inkPrimary
                                                font.family: Theme.fontFamily
                                                font.pixelSize: 13
                                                font.weight: Font.Medium
                                            }
                                        }
                                    }
                                }
                                Rectangle { Layout.fillWidth: true; height: 1; color: Theme.dividerSubtle }
                            }
                        }

                        // 中央 1px 发丝分割线
                        Rectangle {
                            Layout.preferredWidth: 1
                            Layout.fillHeight: true
                            Layout.minimumHeight: 440
                            color: Theme.border
                        }

                        // 右侧：单栏呼吸感资料与密码设置流
                        ColumnLayout {
                            Layout.fillWidth: true
                            Layout.alignment: Qt.AlignTop
                            Layout.leftMargin: 44
                            spacing: 12

                            Text {
                                text: "个人资料"
                                color: Theme.inkPrimary
                                font.family: Theme.serifFamily
                                font.pixelSize: 18
                                font.bold: true
                            }

                            Text {
                                text: "显示名称将展示在工作台顶栏与营业厅操作栏中。"
                                color: Theme.inkMuted
                                font.family: Theme.fontFamily
                                font.pixelSize: 13
                            }

                            Text { text: "显示名称"; color: Theme.inkSecondary; font.family: Theme.fontFamily; font.pixelSize: 12; font.weight: Font.Medium; Layout.topMargin: 4 }
                            StudioField {
                                id: displayNameField
                                text: a3Controller.displayName
                                Layout.fillWidth: true
                            }

                            RowLayout {
                                Layout.topMargin: 4
                                StudioButton {
                                    text: "保存显示名称"
                                    variant: "primary"
                                    implicitHeight: 38
                                    onClicked: a3Controller.updateDisplayName(displayNameField.text)
                                }
                                Item { Layout.fillWidth: true }
                            }

                            Rectangle {
                                Layout.fillWidth: true
                                Layout.topMargin: 16
                                Layout.bottomMargin: 12
                                height: 1
                                color: Theme.border
                            }

                            Text {
                                text: "修改登录密码"
                                color: Theme.inkPrimary
                                font.family: Theme.serifFamily
                                font.pixelSize: 18
                                font.bold: true
                            }

                            Text {
                                text: "验证当前原密码后更新，新密码将使用全新的随机盐重新派生摘要。"
                                color: Theme.inkMuted
                                font.family: Theme.fontFamily
                                font.pixelSize: 13
                            }

                            Text { text: "当前原密码"; color: Theme.inkSecondary; font.family: Theme.fontFamily; font.pixelSize: 12; font.weight: Font.Medium; Layout.topMargin: 4 }
                            StudioField { id: oldPwdField; placeholderText: "请输入当前原密码"; echoMode: TextInput.Password; Layout.fillWidth: true }

                            Text { text: "新密码"; color: Theme.inkSecondary; font.family: Theme.fontFamily; font.pixelSize: 12; font.weight: Font.Medium; Layout.topMargin: 2 }
                            StudioField { id: newPwdField; placeholderText: "请输入新密码"; echoMode: TextInput.Password; Layout.fillWidth: true }

                            Text { text: "确认新密码"; color: Theme.inkSecondary; font.family: Theme.fontFamily; font.pixelSize: 12; font.weight: Font.Medium; Layout.topMargin: 2 }
                            StudioField { id: confirmPwdField; placeholderText: "再次输入新密码以确认"; echoMode: TextInput.Password; Layout.fillWidth: true }

                            RowLayout {
                                Layout.topMargin: 6
                                StudioButton {
                                    text: "验证原密码并更新"
                                    variant: "primary"
                                    implicitHeight: 38
                                    onClicked: {
                                        if (a3Controller.changePassword(oldPwdField.text, newPwdField.text, confirmPwdField.text)) {
                                            oldPwdField.text = ""
                                            newPwdField.text = ""
                                            confirmPwdField.text = ""
                                        }
                                    }
                                }
                                Item { Layout.fillWidth: true }
                            }

                            Text {
                                visible: a3Controller.authNotice.length > 0
                                text: a3Controller.authNotice
                                color: a3Controller.authNoticeIsError ? Theme.danger : Theme.emerald
                                font.family: Theme.fontFamily
                                font.pixelSize: 13
                                wrapMode: Text.WordWrap
                                Layout.fillWidth: true
                                Layout.topMargin: 4
                            }
                        }
                    }
                }
            }
        }
    }
}
