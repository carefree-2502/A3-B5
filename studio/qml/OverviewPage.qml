import QtQuick
import QtQuick.Controls.Basic
import QtQuick.Layouts
import Studio.Canvas 1.0

// 首页：暖纸编辑排版，整合登录与快速入口、编辑手绘轮播灯箱、2×2 四人组员分工网格、设计文档与工作记录页脚。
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

    // 供顶栏判断是否已向下滚动以显示发丝分割线。
    readonly property real scrollY: contentItem ? contentItem.contentY : 0

    // 首屏轮播灯箱插画数据（暖纸墨线编辑插画，覆盖数据结构、搜索剪枝、银行账户与开发流程）
    readonly property var gallerySlides: [
        {
            tag: "数据结构示意图",
            shortTitle: "链表队列与事件链",
            title: "手写链表队列与离散事件链",
            caption: "A3 禁用 STL 队列容器：手写双链表 WaitingQueue 连续发号，有序链表 EventList 按分钟推进。",
            image: "qrc:/qt/qml/Studio/assets/slide_01_queue_ds.jpg",
            paperColor: "#EDE6D8",
            highlights: [
                "WaitingQueue 以节点与指针手写一般/特殊两条单链表，析构清空无泄漏",
                "EventList 严格维护同分钟内先办结、再到达入队、最后叫号顺序",
                "特殊窗口优先服务特殊队列，队列为空时自动兜底接管一般业务"
            ],
            ctaLabel: "进入 A3 营业厅模拟",
            actionKind: "a3",
            actionTab: 1,
            actionUrl: ""
        },
        {
            tag: "算法搜索示意图",
            shortTitle: "状态空间树与剪枝",
            title: "状态空间搜索树与分支限界剪枝",
            caption: "以单块一维 std::vector<int> 映射二维费用矩阵，借动态列最小下界 g + h ≥ best 实时剪枝。",
            image: "qrc:/qt/qml/Studio/assets/slide_02_search_tree.jpg",
            paperColor: "#DCE2D8",
            highlights: [
                "CostMatrix 连续一维存储，按行主序 index = person × cols + task 读写",
                "同场对比朴素 DFS、上界剪枝、动态下界分支限界与 Best-First A*",
                "官方 4×3 样例展开节点由 41 降至 9，精准求得最低总费用 9"
            ],
            ctaLabel: "一键演示 B5 剪枝树",
            actionKind: "b5_demo",
            actionTab: 1,
            actionUrl: ""
        },
        {
            tag: "银行账户简笔画",
            shortTitle: "加密账号与多窗流转",
            title: "加密账户体系、多窗口办理与事务落库",
            caption: "PBKDF2 60 万次迭代守护本地账号，3+1 动态柜台协同接待客户并单事务写入 SQLite 账本。",
            image: "qrc:/qt/qml/Studio/assets/slide_03_bank_account.jpg",
            paperColor: "#EFE4D8",
            highlights: [
                "AccountStore 注册与改密均生成独立随机盐，哈希密文持久化落盘",
                "客户支持手工录入、CSV 批量导入与随机生成，拦截越界时间与时长",
                "同日重存自动弹出覆盖确认，任一写入异常整事务回滚保护原数据"
            ],
            ctaLabel: "进入 A3 客户录入",
            actionKind: "a3",
            actionTab: 0,
            actionUrl: ""
        },
        {
            tag: "开发流程简笔画",
            shortTitle: "四人分支与门禁交付",
            title: "四人并行开发、代码门禁与双平台交付",
            caption: "独立主题分支经 Pull Request 合入主仓，自动触发风格门禁、14 组 CTest 与 Release 打包。",
            image: "qrc:/qt/qml/Studio/assets/slide_04_dev_workflow.jpg",
            paperColor: "#E3E5E0",
            highlights: [
                "四位成员围绕公共 C++17 头文件契约并行开发，接口解耦零冲突",
                "style_gate.py 校验 UTF-8、简体中文注释及 A3 手写数据结构红线",
                "GitHub Actions 在 Ubuntu 与 Windows 双平台持续构建并产出安装包"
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
                "手写节点与指针双链表 WaitingQueue",
                "严禁 STL 队列替代，析构与清空无泄漏",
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
                "支持加载官方 4×3 样例、文件导入与可复现随机矩阵",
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
                "扩展 SolveOptions 受控入口与节点粒度取消检查语义",
                "记录选人、回溯、发现更优与上下界剪枝可解释事件流",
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
            role: "成员 4 · 核心算法与工程基座",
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
            summary: "以四层架构图全景呈现 A3-B5 Studio（Qt 6 Quick + C++17 矢量画布）、独立交付端、A3/B5 双核心内核、PBKDF2 与 SQLite 事务存储及双平台 CI/CD 质量门禁，并给出完整技术栈、跨层复用边界与目录拓扑表。"
        },
        {
            title: "A3 银行业务模拟规格与手写数据结构约定（README.md）",
            path: "README.md",
            summary: "完整定义了 08:00 至 20:00 营业规则、一般业务 1–5 分钟与特殊业务 1–15 分钟时长约束、手写双链表 WaitingQueue 与有序事件链表 EventList 的数据结构红线、PBKDF2-HMAC-SHA256 60 万次迭代账号存储、同日原子事务覆盖回滚策略，以及 001–005 固定样例的验算标准（一般 3 人均留 3.67 分钟、特殊 2 人均留 14.50 分钟）。"
        },
        {
            title: "B5 最佳任务分配方案与四策略状态空间树（B5/README.md）",
            path: "B5/README.md",
            summary: "说明基于 STL 单块一维 std::vector<int> 行主序映射的 CostMatrix 设计，对比朴素 DFS（41 节点）、上界剪枝（展开 13 / 剪枝 14）、动态列最小下界分支限界（展开 9 / 剪枝 8）与 Best-First A*（出队 4 / 生成 10）在官方 4×3 样例上求得最优总费用 9 的搜索行为，并规范跨模块接口契约。"
        },
        {
            title: "B5 求解控制接口、事件语义与复杂度分析（B5/docs/member2_search_design.md）",
            path: "B5/docs/member2_search_design.md",
            summary: "详细阐述 SolveStatus、SearchEventKind、PruneReason 与 SolveOptions 的线程与取消语义，统一 expandedNodes、prunedBranches 与 generatedNodes 统计口径，并给出四种状态空间树策略在最坏情况下的时间与空间复杂度推导，直接支撑课程性能对比报告。"
        },
        {
            title: "团队协作流程、代码风格门禁与 CI/CD 流水线（CONTRIBUTING.md）",
            path: "CONTRIBUTING.md",
            summary: "规定上游主仓 carefree-2502/A3-B5 的主题分支与 Pull Request 评审流程，说明 style_gate.py 门禁对 UTF-8 无 BOM、简体中文注释及手写数据结构禁令的自动校验，以及 GitHub Actions 在 Ubuntu 与 Windows 上同时验证 C++17 独立单测与 Qt 6 CMake 构建的完整链路。"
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
        // 第一幕：开屏主视觉 — 左侧登录与直达入口 + 右侧编辑手绘轮播灯箱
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
                        text: "推演秩序，求解最优"
                        color: Theme.inkPrimary
                        font.family: Theme.serifFamily
                        font.pixelSize: 44
                        font.bold: true
                        font.letterSpacing: -1
                        horizontalAlignment: Text.AlignHCenter
                    }

                    Text {
                        Layout.fillWidth: true
                        text: "面向 A3 银行排队模拟与 B5 任务分配的 C++17 可视化工作台"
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
                                text: "直接进入 B5 最佳任务分配"
                                onClicked: root.openB5Module(0)
                            }

                            StudioButton {
                                Layout.fillWidth: true
                                implicitHeight: 42
                                variant: "secondary"
                                text: "一键演示 B5 分支限界剪枝树"
                                onClicked: {
                                    b5Controller.loadSampleMatrix()
                                    b5Controller.setSolveMode(2)
                                    b5Controller.startSolve()
                                    root.openB5Module(1)
                                }
                            }

                            RowLayout {
                                Layout.fillWidth: true
                                Layout.topMargin: 4
                                Layout.bottomMargin: 4
                                spacing: 12
                                Rectangle { Layout.fillWidth: true; height: 1; color: Theme.border }
                                Text {
                                    text: a3Controller.loggedIn ? "已登录 A3 系统账号" : "或登录 A3 系统账号"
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
                                    text: root.registerMode ? "注册账号并加密落库" : "登录进入 A3 银行业务模拟"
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
                        text: "纯 C++17 核心内核 · 14 组 CTest 自动化验证 · 本地 SQLite 持久化"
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

                        // 上半部：4 张编辑墨线插画平滑淡入淡出舞台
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
                                    text: "⤢"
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
                                        text: "打开灯箱大图 ⤢"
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

            // 连通式双态分段切换器（等宽固定热区 + AbstractButton + 同色相透明过渡，彻底杜绝闪烁）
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
                      ? "A3 模块交接链路：01 客户录入与加密账号 → 02 手写双链表取号排队 → 03 有序事件链表推进模拟 → 04 SQLite 单事务落库与统计"
                      : "B5 模块协作架构：04 一维向量矩阵与四策略核心 ↔ 01 矩阵录入与结果页 · 02 SolveOptions 控制与事件流 · 03 多线程主窗与性能对比"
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
