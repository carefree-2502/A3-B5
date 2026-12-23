// 首页的两个入口分别打开当前矩阵和重新装入样例。讲解自定义数据时用前者，以免替换当前输入。

import QtQuick
import QtQuick.Controls.Basic
import QtQuick.Layouts
import Studio.Canvas 1.0

ScrollView {
    id: root
    clip: true
    contentWidth: availableWidth

    signal openA3Module(int subTab)
    signal openB5Module(int subTab)
    signal requestReadDoc(string title, string relativePath)
    signal requestOpenLightbox(var slides, int index)

    property bool pageActive: true
    property bool lightboxOpen: false
    property bool registerMode: false
    property int activeSlide: 0
    property int divisionTab: 0 // 0 = A3 银行业务模拟（4人）, 1 = B5 最佳任务分配（4人）
    property int expandedDocIndex: -1

    readonly property real scrollY: contentItem ? contentItem.contentY : 0

    readonly property var gallerySlides: [
        {
            tag: "数据结构示意图",
            shortTitle: "链表队列与事件链",
            title: "谁先到，谁先办理？",
            caption: "两类客户分别排队，共用一套号码。每到一个事件时刻，先办结，再取号，最后分配窗口。",
            image: "qrc:/qt/qml/Studio/assets/slide_01_queue_ds.jpg",
            paperColor: "#EDE6D8",
            highlights: [
                "WaitingQueue 用两条单链表排队，从队尾加入，从队首取出",
                "EventList 按时间排序，同一分钟先处理办结事件",
                "特殊窗口先叫特殊客户，特殊队列为空时也能叫一般客户"
            ],
            ctaLabel: "进入 A3 营业厅模拟",
            actionKind: "a3",
            actionTab: 1,
            actionUrl: ""
        },
        {
            tag: "算法搜索示意图",
            shortTitle: "状态空间树与剪枝",
            title: "哪些分配可以提前排除？",
            caption: "如果已花的费用加上剩余任务的最低估计，已经赶不上当前方案，就不用再往下试。",
            image: "qrc:/qt/qml/Studio/assets/slide_02_search_tree.jpg",
            paperColor: "#DCE2D8",
            highlights: [
                "CostMatrix 连续一维存储，按行主序 index = person × cols + task 读写",
                "对比朴素 DFS、上界剪枝、动态下界分支限界与 Best-First A*",
                "4×3 样例最低费用为 9，朴素搜索展开 41 个节点，分支限界展开 9 个"
            ],
            ctaLabel: "一键演示 B5 剪枝树",
            actionKind: "b5_demo",
            actionTab: 1,
            actionUrl: ""
        },
        {
            tag: "银行账户简笔画",
            shortTitle: "账号与营业记录",
            title: "同一天保存两次会怎样？",
            caption: "确认覆盖后，系统在一次事务里替换当天记录。写入失败时，可以保留上一次的结果。",
            image: "qrc:/qt/qml/Studio/assets/slide_03_bank_account.jpg",
            paperColor: "#EFE4D8",
            highlights: [
                "每次注册或改密都生成新盐，数据库只保存盐、参数和密码派生值",
                "客户支持手工录入、CSV 批量导入与随机生成，拦截越界时间与时长",
                "用营业日和取号编号定位一条记录，修改后重新计算平均逗留时间"
            ],
            ctaLabel: "进入 A3 客户录入",
            actionKind: "a3",
            actionTab: 0,
            actionUrl: ""
        },
        {
            tag: "开发流程简笔画",
            shortTitle: "集成与测试",
            title: "如何检查两个版本的计算结果？",
            caption: "独立程序和 Studio 共用计算代码。我们用相同的输入核对叫号顺序、最低费用和搜索节点数。",
            image: "qrc:/qt/qml/Studio/assets/slide_04_dev_workflow.jpg",
            paperColor: "#E3E5E0",
            highlights: [
                "先用小样例测试各个模块，再把输入、计算和显示连起来",
                "style_gate.py 校验 UTF-8、简体中文注释及 A3 手写数据结构红线",
                "在 Ubuntu 和 Windows 上检查构建和测试结果"
            ],
            ctaLabel: "打开 GitHub CI 流水线",
            actionKind: "url",
            actionTab: 0,
            actionUrl: "https://github.com/carefree-2502/A3-B5/actions"
        }
    ]

    function stepSlide(delta) {
        const n = gallerySlides.length
        activeSlide = (activeSlide + delta + n) % n
    }

    // 轮播自动播放（悬停卡片、打开灯箱或切离首页时自动暂停）
    Timer {
        id: carouselTimer
        interval: 5200
        repeat: true
        running: root.pageActive && !root.lightboxOpen && !carouselHover.hovered
        onTriggered: root.stepSlide(1)
    }

    readonly property var a3Members: [
        {
            emblem: "input",
            role: "成员 1",
            handle: "@carefree-2502 · 客户录入与账号",
            cta: "进入客户录入",
            module: "a3",
            tab: 0,
            items: [
                "维护公共客户头文件 model/customer.hpp",
                "手工录入、CSV 导入与随机生成及校验",
                "PBKDF2-HMAC-SHA256 60 万次迭代账号体系",
                "客户录入页、个人账号页与 A3 视觉统一"
            ]
        },
        {
            emblem: "queue",
            role: "成员 2",
            handle: "@Zarken2997 · 取号与排队",
            cta: "查看手写队列",
            module: "a3",
            tab: 1,
            items: [
                "两条单向链表组成 WaitingQueue",
                "取走最后一人时同时清空头尾指针",
                "从 001 连续发号与特殊窗口优先叫号规则",
                "等候队列实时面板与完整队列单元测试"
            ]
        },
        {
            emblem: "engine",
            role: "成员 3",
            handle: "@1thirteen · 窗口与模拟引擎",
            cta: "查看营业厅模拟",
            module: "a3",
            tab: 1,
            items: [
                "手写有序事件链表 EventList 与窗口模型",
                "支持动态配置 N 个一般与特殊业务窗口",
                "同分钟严格遵循办结、入队、叫号顺序",
                "银行模拟页实时推进与模拟边界回归测试"
            ]
        },
        {
            emblem: "records",
            role: "成员 4",
            handle: "@puresky271 · 记录与工程组装",
            cta: "查看记录与统计",
            module: "a3",
            tab: 2,
            items: [
                "SQLite 建表、同日原子事务覆盖与回滚",
                "按营业日与取号编号查询、更正与日均统计",
                "CMake 构建体系、双平台 CI 与 Release 打包",
                "主窗口集成与 Qt Quick 统一可视化工作台"
            ]
        }
    ]

    readonly property var b5Members: [
        {
            code: "01",
            emblem: "matrix",
            role: "成员 1 · 矩阵录入与结果页",
            handle: "@carefree-2502",
            cta: "矩阵录入 ↗",
            module: "b5",
            tab: 0,
            items: [
                "实现费用矩阵表格编辑，实时校验 n ≥ m > 0 与非负整数",
                "支持加载 4×3 样例、文件导入与可复现随机矩阵",
                "求解期间自动锁定编辑，改动矩阵同步通知清除旧结果",
                "交付分配结果页，呈现单项费用、最优总费用与未分配人员"
            ]
        },
        {
            code: "02",
            emblem: "tree",
            role: "成员 2 · 求解控制与搜索过程",
            handle: "@Zarken2997",
            cta: "状态树回放 ↗",
            module: "b5",
            tab: 1,
            items: [
                "通过 SolveOptions 传入取消检查和事件设置",
                "记录选人、回溯、剪枝和更新最优解的过程",
                "撰写四策略时间/空间复杂度与节点统计口径设计文档",
                "实现搜索过程回放面板及控制接口/UI 自动化回归单测"
            ]
        },
        {
            code: "03",
            emblem: "bench",
            role: "成员 3 · 主窗口与性能对比",
            handle: "@1thirteen",
            cta: "性能基准 ↗",
            module: "b5",
            tab: 2,
            items: [
                "组装 B5 主窗口，协调后台线程矩阵快照求解与状态切换",
                "实现四策略同快照中位数耗时对比与分配方案独立合法校验",
                "交付性能对比页与 B5 CMake 图形应用目标 b5_gui",
                "完善多线程取消、超时标记与主窗口/性能对比单元测试"
            ]
        },
        {
            code: "04",
            emblem: "core",
            role: "成员 4 · 核心算法与构建",
            handle: "@puresky271",
            cta: "矩阵与求解 ↗",
            module: "b5",
            tab: 0,
            items: [
                "基于一维 std::vector<int> 封装二维 CostMatrix",
                "实现朴素 DFS、剪枝、分支限界与 A* 四策略引擎",
                "补齐节点级超时/取消、CLI 入口与核心回归单测",
                "统筹 B5 双平台 CI、Release 打包与状态树画布"
            ]
        }
    ]

    readonly property var designDocs: [
        {
            title: "项目全局系统架构图与技术栈总览（docs/ARCHITECTURE.md）",
            path: "docs/ARCHITECTURE.md",
            summary: "Studio 与独立程序如何共用算法、数据库和测试。"
        },
        {
            title: "A3 银行业务模拟规格与手写数据结构约定（README.md）",
            path: "README.md",
            summary: "营业时间、窗口规则和五位客户的手算结果。"
        },
        {
            title: "B5 最佳任务分配方案与四策略状态空间树（B5/README.md）",
            path: "B5/README.md",
            summary: "从费用矩阵到最优方案，核对四种算法的节点数。"
        },
        {
            title: "B5 求解控制接口、事件语义与复杂度分析（B5/docs/member2_search_design.md）",
            path: "B5/docs/member2_search_design.md",
            summary: "查看取消检查、回放事件和时间、空间复杂度。"
        },
        {
            title: "团队协作流程、代码风格门禁与 CI/CD 流水线（CONTRIBUTING.md）",
            path: "CONTRIBUTING.md",
            summary: "如何在本地构建工程、运行测试和提交修改。"
        }
    ]

    readonly property var recentPrs: [
        { num: 18, label: "#18  Release 打包 B5 GUI 与成员 1 单测" },
        { num: 17, label: "#17  B5 主窗口、搜索面板与性能对比" },
        { num: 16, label: "#16  B5 求解控制与可解释搜索事件" },
        { num: 15, label: "#15  B5 CMake 构建与 CTest 接入 CI" },
        { num: 14, label: "#14  B5 费用矩阵录入与结果页面" },
        { num: 11, label: "#11  A3 有序事件链表与银行模拟页" },
        { num: 9,  label: "#9   A3 记录统计页与主窗口组装" },
        { num: 6,  label: "#6   A3 手写链表 WaitingQueue 模块" }
    ]

    ColumnLayout {
        width: root.availableWidth
        spacing: 0

        // ============================================================
        // ============================================================
        Item {
            Layout.fillWidth: true
            implicitHeight: Math.max(624, heroRow.implicitHeight + 68)

            RowLayout {
                id: heroRow
                anchors.horizontalCenter: parent.horizontalCenter
                anchors.verticalCenter: parent.verticalCenter
                width: Math.min(parent.width - 72, 1080)
                spacing: 52

                // 左侧：居中的大字号衬线主标题 + 浮动白色登录/快速开始卡
                ColumnLayout {
                    Layout.fillWidth: true
                    Layout.preferredWidth: 460
                    Layout.minimumWidth: 380
                    Layout.maximumWidth: 470
                    Layout.alignment: Qt.AlignVCenter
                    spacing: 16

                    Text {
                        Layout.fillWidth: true
                        text: "排队与分配"
                        color: Theme.inkPrimary
                        font.family: Theme.serifFamily
                        font.pixelSize: 44
                        font.bold: true
                        font.letterSpacing: -1
                        horizontalAlignment: Text.AlignHCenter
                    }

                    Text {
                        Layout.fillWidth: true
                        text: "客户为什么要等？怎样分配任务才最省钱？"
                        color: Theme.inkSecondary
                        font.family: Theme.fontFamily
                        font.pixelSize: 15
                        horizontalAlignment: Text.AlignHCenter
                        wrapMode: Text.WordWrap
                    }

                    // 浮动纯白登录与快速直达卡片
                    Rectangle {
                        Layout.fillWidth: true
                        Layout.topMargin: 10
                        implicitHeight: authCardCol.implicitHeight + 52
                        radius: 20
                        color: Theme.surface
                        border.width: 1
                        border.color: Theme.border

                        ColumnLayout {
                            id: authCardCol
                            anchors.left: parent.left
                            anchors.right: parent.right
                            anchors.top: parent.top
                            anchors.margins: 26
                            spacing: 11

                            StudioButton {
                                Layout.fillWidth: true
                                implicitHeight: 42
                                variant: "secondary"
                                text: "B5　编辑费用矩阵"
                                onClicked: root.openB5Module(0)
                            }

                            StudioButton {
                                Layout.fillWidth: true
                                implicitHeight: 42
                                variant: "secondary"
                                text: "用 4×3 样例查看剪枝过程"
                                onClicked: {
                                    if (b5Controller.startSampleReplay()) root.openB5Module(1)
                                }
                            }

                            RowLayout {
                                Layout.fillWidth: true
                                Layout.topMargin: 4
                                Layout.bottomMargin: 4
                                spacing: 12
                                Rectangle { Layout.fillWidth: true; height: 1; color: Theme.border }
                                Text {
                                    text: a3Controller.loggedIn ? "已登录 A3 系统账号" : "A3　登录办理业务"
                                    color: Theme.inkMuted
                                    font.family: Theme.fontFamily
                                    font.pixelSize: 13
                                }
                                Rectangle { Layout.fillWidth: true; height: 1; color: Theme.border }
                            }

                            ColumnLayout {
                                visible: !a3Controller.loggedIn
                                Layout.fillWidth: true
                                spacing: 10

                                StudioField {
                                    id: heroUsername
                                    Layout.fillWidth: true
                                    placeholderText: "输入 A3 用户名"
                                }

                                StudioField {
                                    id: heroPassword
                                    Layout.fillWidth: true
                                    placeholderText: "输入密码"
                                    echoMode: TextInput.Password
                                    onAccepted: {
                                        if (!root.registerMode) {
                                            if (a3Controller.login(heroUsername.text, heroPassword.text)) {
                                                heroPassword.text = ""
                                                root.openA3Module(1)
                                            } else {
                                                heroPassword.text = ""
                                            }
                                        }
                                    }
                                }

                                StudioField {
                                    id: heroConfirm
                                    visible: root.registerMode
                                    Layout.fillWidth: true
                                    placeholderText: "再次确认密码"
                                    echoMode: TextInput.Password
                                }

                                Rectangle {
                                    visible: a3Controller.authNotice.length > 0 && (a3Controller.authNoticeIsError || root.registerMode)
                                    Layout.fillWidth: true
                                    implicitHeight: heroAuthMsg.implicitHeight + 14
                                    radius: 8
                                    color: a3Controller.authNoticeIsError ? Theme.dangerSoft : Theme.emeraldSoft
                                    Text {
                                        id: heroAuthMsg
                                        anchors.fill: parent
                                        anchors.margins: 7
                                        text: a3Controller.authNotice
                                        color: a3Controller.authNoticeIsError ? Theme.danger : Theme.emerald
                                        font.family: Theme.fontFamily
                                        font.pixelSize: 13
                                        wrapMode: Text.WordWrap
                                    }
                                }

                                StudioButton {
                                    Layout.fillWidth: true
                                    implicitHeight: 44
                                    variant: "primary"
                                    text: root.registerMode ? "注册本机账号" : "登录进入 A3 银行业务模拟"
                                    onClicked: {
                                        if (root.registerMode) {
                                            if (a3Controller.registerUser(heroUsername.text, heroPassword.text, heroConfirm.text)) {
                                                root.registerMode = false
                                                heroPassword.text = ""
                                                heroConfirm.text = ""
                                            }
                                        } else {
                                            if (a3Controller.login(heroUsername.text, heroPassword.text)) {
                                                heroPassword.text = ""
                                                root.openA3Module(1)
                                            } else {
                                                heroPassword.text = ""
                                            }
                                        }
                                    }
                                }

                                AbstractButton {
                                    id: toggleAuthBtn
                                    Layout.alignment: Qt.AlignHCenter
                                    Layout.topMargin: 2
                                    padding: 2
                                    hoverEnabled: true
                                    onClicked: root.registerMode = !root.registerMode

                                    HoverHandler { cursorShape: Qt.PointingHandCursor }

                                    contentItem: Text {
                                        text: root.registerMode ? "已有账号？返回登录" : "首次使用？注册本地 A3 账号"
                                        color: toggleAuthBtn.down ? Theme.accent : (toggleAuthBtn.hovered ? Theme.inkPrimary : Theme.inkSecondary)
                                        font.family: Theme.fontFamily
                                        font.pixelSize: 13
                                        font.underline: toggleAuthBtn.hovered
                                        scale: toggleAuthBtn.down ? 0.96 : 1.0
                                        opacity: toggleAuthBtn.down ? 0.72 : 1.0
                                        Behavior on scale { NumberAnimation { duration: 90; easing.type: Easing.OutCubic } }
                                        Behavior on color { ColorAnimation { duration: 110 } }
                                    }
                                    background: null
                                }
                            }

                            ColumnLayout {
                                visible: a3Controller.loggedIn
                                Layout.fillWidth: true
                                spacing: 10

                                Text {
                                    Layout.fillWidth: true
                                    text: "当前操作员：" + a3Controller.displayName + "（" + a3Controller.username + "）"
                                    color: Theme.inkPrimary
                                    font.family: Theme.fontFamily
                                    font.pixelSize: 14
                                    font.weight: Font.Medium
                                    horizontalAlignment: Text.AlignHCenter
                                }

                                StudioButton {
                                    Layout.fillWidth: true
                                    implicitHeight: 44
                                    variant: "primary"
                                    text: "继续进入 A3 银行业务模拟"
                                    onClicked: root.openA3Module(1)
                                }

                                AbstractButton {
                                    id: logoutLinkBtn
                                    Layout.alignment: Qt.AlignHCenter
                                    padding: 2
                                    hoverEnabled: true
                                    onClicked: a3Controller.logout()

                                    HoverHandler { cursorShape: Qt.PointingHandCursor }

                                    contentItem: Text {
                                        text: "退出并切换账号"
                                        color: logoutLinkBtn.down ? Theme.accent : (logoutLinkBtn.hovered ? Theme.inkPrimary : Theme.inkSecondary)
                                        font.family: Theme.fontFamily
                                        font.pixelSize: 13
                                        font.underline: logoutLinkBtn.hovered
                                        scale: logoutLinkBtn.down ? 0.96 : 1.0
                                        opacity: logoutLinkBtn.down ? 0.72 : 1.0
                                        Behavior on scale { NumberAnimation { duration: 90; easing.type: Easing.OutCubic } }
                                        Behavior on color { ColorAnimation { duration: 110 } }
                                    }
                                    background: null
                                }
                            }
                        }
                    }

                    Text {
                        Layout.fillWidth: true
                        Layout.topMargin: 4
                        horizontalAlignment: Text.AlignHCenter
                        wrapMode: Text.WordWrap
                        text: "A3 数据保存在本机，B5 无需登录"
                        color: Theme.inkMuted
                        font.family: Theme.fontFamily
                        font.pixelSize: 13
                    }
                }

                // 右侧：编辑手绘插画轮播灯箱卡（支持自动轮播、悬停暂停、左右切换与点击放大灯箱）
                Rectangle {
                    id: carouselCard
                    Layout.preferredWidth: 492
                    Layout.preferredHeight: 556
                    Layout.alignment: Qt.AlignVCenter
                    radius: 22
                    color: Theme.surface
                    border.width: 1
                    border.color: carouselHover.hovered ? Theme.borderStrong : Theme.border
                    Behavior on border.color { ColorAnimation { duration: 160 } }

                    HoverHandler {
                        id: carouselHover
                    }

                    readonly property var currentSlide: root.gallerySlides[root.activeSlide]

                    ColumnLayout {
                        anchors.fill: parent
                        anchors.margins: 10
                        spacing: 0

                        Item {
                            Layout.fillWidth: true
                            Layout.preferredHeight: 404

                            Item {
                                anchors.fill: parent
                                scale: stageMouse.pressed ? 0.99 : 1.0
                                Behavior on scale { NumberAnimation { duration: 100; easing.type: Easing.OutCubic } }

                                Repeater {
                                    model: root.gallerySlides
                                    delegate: EditorialImage {
                                        anchors.fill: parent
                                        source: modelData.image
                                        radius: 15
                                        fillMode: "cover"
                                        showBorder: false
                                        backdropColor: modelData.paperColor
                                        opacity: index === root.activeSlide ? 1.0 : 0.0
                                        Behavior on opacity {
                                            NumberAnimation { duration: 340; easing.type: Easing.OutCubic }
                                        }
                                    }
                                }
                            }

                            // 点击画布打开高清灯箱大图
                            MouseArea {
                                id: stageMouse
                                anchors.fill: parent
                                cursorShape: Qt.PointingHandCursor
                                onClicked: root.requestOpenLightbox(root.gallerySlides, root.activeSlide)
                            }

                            // 左上角：柔和纸感分类索引胶囊
                            Rectangle {
                                anchors.left: parent.left
                                anchors.top: parent.top
                                anchors.margins: 14
                                implicitHeight: 28
                                implicitWidth: slideTagText.implicitWidth + 20
                                radius: 14
                                color: "#EBFAF9F5"
                                border.width: 1
                                border.color: Theme.border

                                Text {
                                    id: slideTagText
                                    anchors.centerIn: parent
                                    text: "0" + (root.activeSlide + 1) + " / 0" + root.gallerySlides.length + " · " + carouselCard.currentSlide.tag
                                    color: Theme.inkPrimary
                                    font.family: Theme.fontFamily
                                    font.pixelSize: 12
                                    font.weight: Font.Medium
                                }
                            }

                            // 右上角：放大灯箱按钮（固定外框命中区，仅内部视觉圆缩放）
                            AbstractButton {
                                id: zoomBtn
                                anchors.right: parent.right
                                anchors.top: parent.top
                                anchors.margins: 14
                                width: 32
                                height: 32
                                padding: 0
                                hoverEnabled: true
                                onClicked: root.requestOpenLightbox(root.gallerySlides, root.activeSlide)

                                HoverHandler { cursorShape: Qt.PointingHandCursor }

                                background: Rectangle {
                                    radius: 16
                                    color: zoomBtn.down ? Theme.primaryPressed : (zoomBtn.hovered ? Theme.inkPrimary : "#EBFAF9F5")
                                    border.width: 1
                                    border.color: (zoomBtn.down || zoomBtn.hovered) ? Theme.inkPrimary : Theme.border
                                    scale: zoomBtn.down ? 0.88 : 1.0
                                    Behavior on color { ColorAnimation { duration: 120 } }
                                    Behavior on scale { NumberAnimation { duration: 90; easing.type: Easing.OutCubic } }
                                }

                                contentItem: Text {
                                    horizontalAlignment: Text.AlignHCenter
                                    verticalAlignment: Text.AlignVCenter
                                    text: "+"
                                    color: (zoomBtn.down || zoomBtn.hovered) ? Theme.surface : Theme.inkPrimary
                                    font.pixelSize: 15
                                    scale: zoomBtn.down ? 0.88 : 1.0
                                    Behavior on scale { NumberAnimation { duration: 90; easing.type: Easing.OutCubic } }
                                }
                            }

                            // 左侧切换按钮
                            AbstractButton {
                                id: prevBtn
                                anchors.left: parent.left
                                anchors.leftMargin: 12
                                anchors.verticalCenter: parent.verticalCenter
                                width: 34
                                height: 34
                                padding: 0
                                hoverEnabled: true
                                opacity: (carouselHover.hovered || prevBtn.hovered || prevBtn.down) ? 1.0 : 0.72
                                Behavior on opacity { NumberAnimation { duration: 150 } }
                                onClicked: {
                                    root.stepSlide(-1)
                                    carouselTimer.restart()
                                }

                                HoverHandler { cursorShape: Qt.PointingHandCursor }

                                background: Rectangle {
                                    radius: 17
                                    color: prevBtn.down ? Theme.primaryPressed : (prevBtn.hovered ? Theme.inkPrimary : "#E6FAF9F5")
                                    border.width: 1
                                    border.color: (prevBtn.down || prevBtn.hovered) ? Theme.inkPrimary : Theme.border
                                    scale: prevBtn.down ? 0.88 : 1.0
                                    Behavior on color { ColorAnimation { duration: 120 } }
                                    Behavior on scale { NumberAnimation { duration: 90; easing.type: Easing.OutCubic } }
                                }

                                contentItem: Text {
                                    horizontalAlignment: Text.AlignHCenter
                                    verticalAlignment: Text.AlignVCenter
                                    text: "‹"
                                    color: (prevBtn.down || prevBtn.hovered) ? Theme.surface : Theme.inkPrimary
                                    font.pixelSize: 20
                                    scale: prevBtn.down ? 0.88 : 1.0
                                    Behavior on scale { NumberAnimation { duration: 90; easing.type: Easing.OutCubic } }
                                }
                            }

                            // 右侧切换按钮
                            AbstractButton {
                                id: nextBtn
                                anchors.right: parent.right
                                anchors.rightMargin: 12
                                anchors.verticalCenter: parent.verticalCenter
                                width: 34
                                height: 34
                                padding: 0
                                hoverEnabled: true
                                opacity: (carouselHover.hovered || nextBtn.hovered || nextBtn.down) ? 1.0 : 0.72
                                Behavior on opacity { NumberAnimation { duration: 150 } }
                                onClicked: {
                                    root.stepSlide(1)
                                    carouselTimer.restart()
                                }

                                HoverHandler { cursorShape: Qt.PointingHandCursor }

                                background: Rectangle {
                                    radius: 17
                                    color: nextBtn.down ? Theme.primaryPressed : (nextBtn.hovered ? Theme.inkPrimary : "#E6FAF9F5")
                                    border.width: 1
                                    border.color: (nextBtn.down || nextBtn.hovered) ? Theme.inkPrimary : Theme.border
                                    scale: nextBtn.down ? 0.88 : 1.0
                                    Behavior on color { ColorAnimation { duration: 120 } }
                                    Behavior on scale { NumberAnimation { duration: 90; easing.type: Easing.OutCubic } }
                                }

                                contentItem: Text {
                                    horizontalAlignment: Text.AlignHCenter
                                    verticalAlignment: Text.AlignVCenter
                                    text: "›"
                                    color: (nextBtn.down || nextBtn.hovered) ? Theme.surface : Theme.inkPrimary
                                    font.pixelSize: 20
                                    scale: nextBtn.down ? 0.88 : 1.0
                                    Behavior on scale { NumberAnimation { duration: 90; easing.type: Easing.OutCubic } }
                                }
                            }
                        }

                        // 下半部：插画标题、简注与圆点指示控制栏
                        ColumnLayout {
                            Layout.fillWidth: true
                            Layout.fillHeight: true
                            Layout.leftMargin: 12
                            Layout.rightMargin: 12
                            Layout.topMargin: 14
                            Layout.bottomMargin: 8
                            spacing: 6

                            Text {
                                Layout.fillWidth: true
                                text: carouselCard.currentSlide.title
                                color: Theme.inkPrimary
                                font.family: Theme.serifFamily
                                font.pixelSize: 17
                                font.bold: true
                                elide: Text.ElideRight
                            }

                            Text {
                                Layout.fillWidth: true
                                text: carouselCard.currentSlide.caption
                                color: Theme.inkSecondary
                                font.family: Theme.fontFamily
                                font.pixelSize: 13
                                lineHeight: 1.45
                                wrapMode: Text.WordWrap
                                maximumLineCount: 2
                                elide: Text.ElideRight
                            }

                            Item { Layout.fillHeight: true }

                            RowLayout {
                                Layout.fillWidth: true
                                spacing: 10

                                // 可点击轮播胶囊指示器（固定外层热区，避免缩放抖动）
                                Row {
                                    spacing: 2
                                    Repeater {
                                        model: root.gallerySlides.length
                                        delegate: AbstractButton {
                                            id: dotBtn
                                            implicitWidth: (index === root.activeSlide ? 24 : 8) + 8
                                            implicitHeight: 20
                                            padding: 0
                                            hoverEnabled: true
                                            Behavior on implicitWidth { NumberAnimation { duration: 220; easing.type: Easing.OutCubic } }
                                            onClicked: {
                                                root.activeSlide = index
                                                carouselTimer.restart()
                                            }

                                            HoverHandler { cursorShape: Qt.PointingHandCursor }

                                            contentItem: Item {
                                                Rectangle {
                                                    anchors.centerIn: parent
                                                    width: Math.max(8, dotBtn.width - 8)
                                                    height: 8
                                                    radius: 4
                                                    color: index === root.activeSlide
                                                           ? (dotBtn.down ? Theme.accentPressed : (dotBtn.hovered ? Theme.accentHover : Theme.accent))
                                                           : (dotBtn.down ? Theme.inkPrimary : (dotBtn.hovered ? Theme.inkSecondary : Theme.borderStrong))
                                                    scale: dotBtn.down ? 0.85 : 1.0
                                                    Behavior on color { ColorAnimation { duration: 140 } }
                                                    Behavior on scale { NumberAnimation { duration: 90; easing.type: Easing.OutCubic } }
                                                }
                                            }
                                            background: null
                                        }
                                    }
                                }

                                Item { Layout.fillWidth: true }

                                AbstractButton {
                                    id: openLbBtn
                                    padding: 2
                                    hoverEnabled: true
                                    onClicked: root.requestOpenLightbox(root.gallerySlides, root.activeSlide)

                                    HoverHandler { cursorShape: Qt.PointingHandCursor }

                                    contentItem: Text {
                                        text: "放大查看"
                                        color: openLbBtn.down ? Theme.accentPressed : (openLbBtn.hovered ? Theme.accent : Theme.inkSecondary)
                                        font.family: Theme.fontFamily
                                        font.pixelSize: 12
                                        font.weight: Font.Medium
                                        scale: openLbBtn.down ? 0.95 : 1.0
                                        opacity: openLbBtn.down ? 0.72 : 1.0
                                        Behavior on color { ColorAnimation { duration: 120 } }
                                        Behavior on scale { NumberAnimation { duration: 90; easing.type: Easing.OutCubic } }
                                    }
                                    background: null
                                }
                            }
                        }
                    }
                }
            }
        }

        // ============================================================
        // 第二幕：组员分工（A3 保持四列并列卡片，B5 采用 2×2 四人对称网格）
        // ============================================================
        ColumnLayout {
            Layout.alignment: Qt.AlignHCenter
            Layout.topMargin: 72
            Layout.preferredWidth: Math.min(root.availableWidth - 96, 1140)
            Layout.maximumWidth: 1140
            spacing: 24

            Text {
                Layout.alignment: Qt.AlignHCenter
                text: "组员分工"
                color: Theme.inkPrimary
                font.family: Theme.serifFamily
                font.pixelSize: 32
                font.bold: true
            }

            Rectangle {
                Layout.alignment: Qt.AlignHCenter
                implicitHeight: 40
                implicitWidth: segRow.implicitWidth + 8
                radius: 10
                color: Theme.surfaceSoft
                border.width: 1
                border.color: Theme.border

                Row {
                    id: segRow
                    anchors.centerIn: parent
                    spacing: 4

                    Repeater {
                        model: ["A3 银行业务模拟（4 人）", "B5 最佳任务分配（4 人）"]
                        delegate: AbstractButton {
                            id: segBtn
                            objectName: "divisionSegBtn_" + index
                            implicitHeight: 32
                            implicitWidth: 196
                            padding: 0
                            hoverEnabled: true
                            onClicked: root.divisionTab = index

                            HoverHandler { cursorShape: Qt.PointingHandCursor }

                            background: Rectangle {
                                radius: 8
                                color: segBtn.down
                                       ? Theme.surfacePressed
                                       : (root.divisionTab === index
                                          ? Theme.surface
                                          : (segBtn.hovered ? Theme.surfaceHover : Theme.surfaceHoverClear))
                                border.width: root.divisionTab === index ? 1 : 0
                                border.color: Theme.border
                                scale: segBtn.down ? 0.97 : 1.0
                                Behavior on color { ColorAnimation { duration: 120 } }
                                Behavior on scale { NumberAnimation { duration: 90; easing.type: Easing.OutCubic } }
                            }

                            contentItem: Text {
                                horizontalAlignment: Text.AlignHCenter
                                verticalAlignment: Text.AlignVCenter
                                text: modelData
                                color: (root.divisionTab === index || segBtn.hovered || segBtn.down) ? Theme.inkPrimary : Theme.inkSecondary
                                font.family: Theme.fontFamily
                                font.pixelSize: 13
                                font.weight: root.divisionTab === index ? Font.DemiBold : Font.Normal
                                scale: segBtn.down ? 0.97 : 1.0
                                Behavior on color { ColorAnimation { duration: 110 } }
                                Behavior on scale { NumberAnimation { duration: 90; easing.type: Easing.OutCubic } }
                            }
                        }
                    }
                }
            }

            // A3：四列并列卡片（依次呈现 1 → 2 → 3 → 4 流程分工）
            RowLayout {
                visible: root.divisionTab === 0
                Layout.fillWidth: true
                spacing: 18

                Repeater {
                    model: root.a3Members
                    delegate: Rectangle {
                        Layout.fillWidth: true
                        Layout.fillHeight: true
                        Layout.preferredWidth: 100
                        implicitHeight: Math.max(468, a3CardCol.implicitHeight + 48)
                        radius: 18
                        color: Theme.surface
                        border.width: 1
                        border.color: a3CardHover.hovered ? Theme.borderStrong : Theme.border
                        Behavior on border.color { ColorAnimation { duration: 150 } }

                        HoverHandler {
                            id: a3CardHover
                        }

                        ColumnLayout {
                            id: a3CardCol
                            anchors.left: parent.left
                            anchors.right: parent.right
                            anchors.top: parent.top
                            anchors.margins: 24
                            spacing: 12

                            StudioEmblem {
                                width: 42
                                height: 42
                                kind: modelData.emblem
                                strokeColor: Theme.inkPrimary
                            }

                            Text {
                                text: modelData.role
                                color: Theme.inkPrimary
                                font.family: Theme.serifFamily
                                font.pixelSize: 22
                                font.bold: true
                            }

                            Text {
                                text: modelData.handle
                                color: Theme.inkSecondary
                                font.family: Theme.fontFamily
                                font.pixelSize: 13
                                wrapMode: Text.WordWrap
                                Layout.fillWidth: true
                            }

                            StudioButton {
                                Layout.fillWidth: true
                                Layout.topMargin: 6
                                implicitHeight: 40
                                variant: "primary"
                                text: modelData.cta
                                onClicked: root.openA3Module(modelData.tab)
                            }

                            Rectangle {
                                Layout.fillWidth: true
                                Layout.topMargin: 4
                                Layout.bottomMargin: 4
                                height: 1
                                color: Theme.border
                            }

                            Repeater {
                                model: modelData.items
                                delegate: RowLayout {
                                    Layout.fillWidth: true
                                    spacing: 8
                                    Text {
                                        text: "✓"
                                        color: Theme.accent
                                        font.family: Theme.fontFamily
                                        font.pixelSize: 14
                                        font.bold: true
                                        Layout.alignment: Qt.AlignTop
                                    }
                                    Text {
                                        text: modelData
                                        color: Theme.inkSecondary
                                        font.family: Theme.fontFamily
                                        font.pixelSize: 13
                                        lineHeight: 1.45
                                        wrapMode: Text.WordWrap
                                        Layout.fillWidth: true
                                    }
                                }
                            }
                        }
                    }
                }
            }

            // B5：2×2 四人对称分工矩阵
            GridLayout {
                visible: root.divisionTab === 1
                Layout.fillWidth: true
                columns: 2
                columnSpacing: 20
                rowSpacing: 20

                Repeater {
                    model: root.b5Members
                    delegate: Rectangle {
                        Layout.fillWidth: true
                        Layout.fillHeight: true
                        Layout.preferredWidth: 100
                        implicitHeight: memberCardCol.implicitHeight + 44
                        radius: 18
                        color: Theme.surface
                        border.width: 1
                        border.color: b5CardHover.hovered ? Theme.borderStrong : Theme.border
                        Behavior on border.color { ColorAnimation { duration: 150 } }

                        HoverHandler {
                            id: b5CardHover
                        }

                        ColumnLayout {
                            id: memberCardCol
                            anchors.left: parent.left
                            anchors.right: parent.right
                            anchors.top: parent.top
                            anchors.margins: 22
                            spacing: 14

                            // 卡片顶栏：线稿图标盒 + 角色与 GitHub 账号 + 轻量直达动作
                            RowLayout {
                                Layout.fillWidth: true
                                spacing: 14

                                Rectangle {
                                    Layout.preferredWidth: 44
                                    Layout.preferredHeight: 44
                                    radius: 12
                                    color: Theme.surfaceSoft
                                    border.width: 1
                                    border.color: Theme.border

                                    StudioEmblem {
                                        anchors.centerIn: parent
                                        width: 30
                                        height: 30
                                        kind: modelData.emblem
                                        strokeColor: Theme.inkPrimary
                                    }
                                }

                                ColumnLayout {
                                    Layout.fillWidth: true
                                    spacing: 3

                                    Text {
                                        text: modelData.role
                                        color: Theme.inkPrimary
                                        font.family: Theme.serifFamily
                                        font.pixelSize: 18
                                        font.bold: true
                                        elide: Text.ElideRight
                                        Layout.fillWidth: true
                                    }

                                    Text {
                                        text: modelData.code + " · " + modelData.handle
                                        color: Theme.inkMuted
                                        font.family: Theme.fontFamily
                                        font.pixelSize: 13
                                        elide: Text.ElideRight
                                        Layout.fillWidth: true
                                    }
                                }

                                StudioButton {
                                    variant: "secondary"
                                    implicitHeight: 34
                                    text: modelData.cta
                                    onClicked: root.openB5Module(modelData.tab)
                                }
                            }

                            Rectangle {
                                Layout.fillWidth: true
                                height: 1
                                color: Theme.border
                            }

                            // 交付职责列表（宽卡单行舒展排布）
                            ColumnLayout {
                                Layout.fillWidth: true
                                spacing: 8

                                Repeater {
                                    model: modelData.items
                                    delegate: RowLayout {
                                        Layout.fillWidth: true
                                        spacing: 9
                                        Text {
                                            text: "✓"
                                            color: Theme.accent
                                            font.family: Theme.fontFamily
                                            font.pixelSize: 14
                                            font.bold: true
                                            Layout.alignment: Qt.AlignTop
                                        }
                                        Text {
                                            text: modelData
                                            color: Theme.inkSecondary
                                            font.family: Theme.fontFamily
                                            font.pixelSize: 13
                                            lineHeight: 1.45
                                            wrapMode: Text.WordWrap
                                            Layout.fillWidth: true
                                        }
                                    }
                                }
                            }
                        }
                    }
                }
            }

            // 模块数据流与交接契约纯文字注脚
            Text {
                Layout.fillWidth: true
                Layout.topMargin: 2
                horizontalAlignment: Text.AlignHCenter
                wrapMode: Text.WordWrap
                text: root.divisionTab === 0
                      ? "客户录入 → 两条单链表排队 → 按事件调度窗口 → 保存记录并分类统计"
                      : "录入费用矩阵 → 后台搜索 → 查看分配结果与搜索过程 → 对比四种策略"
                color: Theme.inkMuted
                font.family: Theme.fontFamily
                font.pixelSize: 13
            }
        }

        // ============================================================
        // 第三幕：设计文档（居中细线条折叠目录）
        // ============================================================
        ColumnLayout {
            Layout.alignment: Qt.AlignHCenter
            Layout.topMargin: 88
            Layout.preferredWidth: Math.min(root.availableWidth - 96, 780)
            Layout.maximumWidth: 780
            spacing: 24

            Text {
                Layout.alignment: Qt.AlignHCenter
                text: "设计文档"
                color: Theme.inkPrimary
                font.family: Theme.serifFamily
                font.pixelSize: 32
                font.bold: true
            }

            ColumnLayout {
                Layout.fillWidth: true
                spacing: 0

                Repeater {
                    model: root.designDocs
                    delegate: ColumnLayout {
                        Layout.fillWidth: true
                        spacing: 0

                        readonly property bool isOpen: root.expandedDocIndex === index

                        Rectangle {
                            Layout.fillWidth: true
                            height: 1
                            color: Theme.border
                        }

                        AbstractButton {
                            id: docHeadBtn
                            objectName: "docHeadBtn_" + index
                            Layout.fillWidth: true
                            implicitHeight: 62
                            padding: 0
                            hoverEnabled: true
                            onClicked: root.expandedDocIndex = isOpen ? -1 : index

                            HoverHandler { cursorShape: Qt.PointingHandCursor }

                            background: Item {
                                Rectangle {
                                    anchors.fill: parent
                                    anchors.topMargin: 5
                                    anchors.bottomMargin: 5
                                    radius: 10
                                    color: docHeadBtn.down
                                           ? Theme.surfacePressed
                                           : (docHeadBtn.hovered ? Theme.surfaceSoft : Theme.surfaceSoftClear)
                                    scale: docHeadBtn.down ? 0.992 : 1.0
                                    Behavior on color { ColorAnimation { duration: 120 } }
                                    Behavior on scale { NumberAnimation { duration: 90; easing.type: Easing.OutCubic } }
                                }
                            }

                            contentItem: Item {
                                RowLayout {
                                    anchors.fill: parent
                                    anchors.leftMargin: 12
                                    anchors.rightMargin: 12
                                    spacing: 12
                                    scale: docHeadBtn.down ? 0.992 : 1.0
                                    Behavior on scale { NumberAnimation { duration: 90; easing.type: Easing.OutCubic } }

                                    Text {
                                        text: modelData.title
                                        color: (docHeadBtn.down || docHeadBtn.hovered) ? Theme.accent : Theme.inkPrimary
                                        font.family: Theme.fontFamily
                                        font.pixelSize: 15
                                        font.weight: Font.Medium
                                        elide: Text.ElideRight
                                        Layout.fillWidth: true
                                        Behavior on color { ColorAnimation { duration: 120 } }
                                    }

                                    Text {
                                        text: "›"
                                        color: (docHeadBtn.down || docHeadBtn.hovered) ? Theme.accent : Theme.inkSecondary
                                        font.pixelSize: 20
                                        rotation: isOpen ? 90 : 0
                                        Behavior on rotation { NumberAnimation { duration: 180; easing.type: Easing.OutCubic } }
                                        Behavior on color { ColorAnimation { duration: 120 } }
                                    }
                                }
                            }
                        }

                        Item {
                            Layout.fillWidth: true
                            clip: true
                            implicitHeight: isOpen ? (docBodyCol.implicitHeight + 24) : 0
                            Behavior on implicitHeight {
                                NumberAnimation { duration: 200; easing.type: Easing.OutCubic }
                            }

                            ColumnLayout {
                                id: docBodyCol
                                anchors.left: parent.left
                                anchors.right: parent.right
                                anchors.top: parent.top
                                anchors.topMargin: 6
                                anchors.leftMargin: 12
                                anchors.rightMargin: 12
                                spacing: 12

                                Text {
                                    text: modelData.summary
                                    color: Theme.inkSecondary
                                    font.family: Theme.fontFamily
                                    font.pixelSize: 14
                                    lineHeight: 1.65
                                    wrapMode: Text.WordWrap
                                    Layout.fillWidth: true
                                }

                                RowLayout {
                                    spacing: 16
                                    StudioButton {
                                        text: "在工作台内阅读全文"
                                        variant: "secondary"
                                        implicitHeight: 34
                                        onClicked: root.requestReadDoc(modelData.title, modelData.path)
                                    }
                                    AbstractButton {
                                        id: openSysBtn
                                        padding: 2
                                        hoverEnabled: true
                                        onClicked: infoController.openLocalDoc(modelData.path)

                                        HoverHandler { cursorShape: Qt.PointingHandCursor }

                                        contentItem: Text {
                                            text: "使用系统默认编辑器打开 ↗"
                                            color: openSysBtn.down ? Theme.accent : (openSysBtn.hovered ? Theme.inkPrimary : Theme.inkSecondary)
                                            font.family: Theme.fontFamily
                                            font.pixelSize: 13
                                            font.underline: openSysBtn.hovered
                                            scale: openSysBtn.down ? 0.96 : 1.0
                                            opacity: openSysBtn.down ? 0.72 : 1.0
                                            Behavior on scale { NumberAnimation { duration: 90; easing.type: Easing.OutCubic } }
                                            Behavior on color { ColorAnimation { duration: 110 } }
                                        }
                                        background: null
                                    }
                                }
                            }
                        }
                    }
                }

                Rectangle {
                    Layout.fillWidth: true
                    height: 1
                    color: Theme.border
                }
            }
        }

        // ============================================================
        // 第四幕：底部编辑页脚（工作记录、GitHub 仓库、文档索引与交付形态）
        // ============================================================
        Rectangle {
            Layout.fillWidth: true
            Layout.topMargin: 96
            height: 1
            color: Theme.border
        }

        Item {
            Layout.fillWidth: true
            implicitHeight: footerGrid.implicitHeight + 96

            RowLayout {
                id: footerGrid
                anchors.horizontalCenter: parent.horizontalCenter
                anchors.top: parent.top
                anchors.topMargin: 48
                width: Math.min(parent.width - 72, 1080)
                spacing: 36

                // 左侧品牌与版权信息
                ColumnLayout {
                    Layout.preferredWidth: 220
                    Layout.alignment: Qt.AlignTop
                    spacing: 12

                    RowLayout {
                        spacing: 9
                        StudioEmblem {
                            width: 24
                            height: 24
                            kind: "brand"
                            strokeColor: Theme.accent
                        }
                        Text {
                            text: "A3-B5 Studio"
                            color: Theme.inkPrimary
                            font.family: Theme.serifFamily
                            font.pixelSize: 18
                            font.bold: true
                        }
                    }

                    Text {
                        text: "数据结构课程综合设计\n纯 C++17 核心 · Qt 6 Quick"
                        color: Theme.inkSecondary
                        font.family: Theme.fontFamily
                        font.pixelSize: 13
                        lineHeight: 1.55
                    }

                    Item { implicitHeight: 28 }

                    Text {
                        text: "MIT License · 2026\ncarefree-2502 / A3-B5"
                        color: Theme.inkMuted
                        font.family: Theme.fontFamily
                        font.pixelSize: 13
                        lineHeight: 1.5
                    }
                }

                // 列 1：近期工作记录（真实 PR 里程碑）
                ColumnLayout {
                    Layout.fillWidth: true
                    Layout.alignment: Qt.AlignTop
                    spacing: 10

                    Text {
                        text: "工作记录（已合并 PR）"
                        color: Theme.inkPrimary
                        font.family: Theme.fontFamily
                        font.pixelSize: 13
                        font.bold: true
                    }

                    Repeater {
                        model: root.recentPrs
                        delegate: AbstractButton {
                            id: prLinkBtn
                            Layout.fillWidth: true
                            padding: 0
                            hoverEnabled: true
                            onClicked: infoController.openExternalUrl("https://github.com/carefree-2502/A3-B5/pull/" + modelData.num)

                            HoverHandler { cursorShape: Qt.PointingHandCursor }

                            contentItem: Text {
                                text: modelData.label
                                color: prLinkBtn.down ? Theme.accent : (prLinkBtn.hovered ? Theme.inkPrimary : Theme.inkSecondary)
                                font.family: Theme.fontFamily
                                font.pixelSize: 13
                                font.underline: prLinkBtn.hovered
                                opacity: prLinkBtn.down ? 0.7 : 1.0
                                elide: Text.ElideRight
                                horizontalAlignment: Text.AlignLeft
                                Behavior on color { ColorAnimation { duration: 110 } }
                            }
                            background: null
                        }
                    }
                }

                // 列 2：GitHub 仓库与质量门禁
                ColumnLayout {
                    Layout.preferredWidth: 210
                    Layout.alignment: Qt.AlignTop
                    spacing: 10

                    Text {
                        text: "GitHub 仓库"
                        color: Theme.inkPrimary
                        font.family: Theme.fontFamily
                        font.pixelSize: 13
                        font.bold: true
                    }

                    Repeater {
                        model: [
                            { label: "上游主仓 carefree-2502/A3-B5", url: "https://github.com/carefree-2502/A3-B5" },
                            { label: "Pull Requests（#1 – #18）", url: "https://github.com/carefree-2502/A3-B5/pulls" },
                            { label: "GitHub Actions 双平台 CI", url: "https://github.com/carefree-2502/A3-B5/actions" },
                            { label: "发布版本 Releases", url: "https://github.com/carefree-2502/A3-B5/releases" }
                        ]
                        delegate: AbstractButton {
                            id: ghLinkBtn
                            padding: 0
                            hoverEnabled: true
                            onClicked: infoController.openExternalUrl(modelData.url)

                            HoverHandler { cursorShape: Qt.PointingHandCursor }

                            contentItem: Text {
                                text: modelData.label
                                color: ghLinkBtn.down ? Theme.accent : (ghLinkBtn.hovered ? Theme.inkPrimary : Theme.inkSecondary)
                                font.family: Theme.fontFamily
                                font.pixelSize: 13
                                font.underline: ghLinkBtn.hovered
                                opacity: ghLinkBtn.down ? 0.7 : 1.0
                                horizontalAlignment: Text.AlignLeft
                                Behavior on color { ColorAnimation { duration: 110 } }
                            }
                            background: null
                        }
                    }
                }

                // 列 3：设计文档与交付形态
                ColumnLayout {
                    Layout.preferredWidth: 210
                    Layout.alignment: Qt.AlignTop
                    spacing: 10

                    Text {
                        text: "文档与交付形态"
                        color: Theme.inkPrimary
                        font.family: Theme.fontFamily
                        font.pixelSize: 13
                        font.bold: true
                    }

                    Repeater {
                        model: [
                            { label: "全局架构与技术栈 ARCHITECTURE.md", doc: "docs/ARCHITECTURE.md" },
                            { label: "A3 规格书 README.md", doc: "README.md" },
                            { label: "B5 规格书 B5/README.md", doc: "B5/README.md" },
                            { label: "B5 搜索与复杂度设计", doc: "B5/docs/member2_search_design.md" },
                            { label: "协作规范 CONTRIBUTING.md", doc: "CONTRIBUTING.md" }
                        ]
                        delegate: AbstractButton {
                            id: docLinkBtn
                            padding: 0
                            hoverEnabled: true
                            onClicked: root.requestReadDoc(modelData.label, modelData.doc)

                            HoverHandler { cursorShape: Qt.PointingHandCursor }

                            contentItem: Text {
                                text: modelData.label
                                color: docLinkBtn.down ? Theme.accent : (docLinkBtn.hovered ? Theme.inkPrimary : Theme.inkSecondary)
                                font.family: Theme.fontFamily
                                font.pixelSize: 13
                                font.underline: docLinkBtn.hovered
                                opacity: docLinkBtn.down ? 0.7 : 1.0
                                horizontalAlignment: Text.AlignLeft
                                Behavior on color { ColorAnimation { duration: 110 } }
                            }
                            background: null
                        }
                    }

                    Text {
                        Layout.topMargin: 6
                        text: "三端复用：CLI · Qt Widgets · Studio"
                        color: Theme.inkMuted
                        font.family: Theme.fontFamily
                        font.pixelSize: 13
                    }
                }
            }
        }
    }
}
