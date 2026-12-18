import QtQuick
import QtQuick.Controls.Basic
import QtQuick.Layouts
import Studio.Canvas 1.0

// A3-B5 统一双模块工作台主窗口：
// 顶部单行极简通栏（呼应 Claude.ai 顶部导航），零重侧边栏干扰，为首页编辑排版与算法画布留出充裕空间。
ApplicationWindow {
    id: appWindow

    width: 1380
    height: 860
    minimumWidth: 1180
    minimumHeight: 740
    visible: true
    title: "A3-B5 数据结构与算法可视化工作台"
    color: Theme.canvasBg

    property int currentSection: 0 // 0 = 首页, 1 = A3, 2 = B5
    property string readerTitle: ""
    property string readerContent: ""
    property string readerPath: ""
    property var lightboxSlides: []
    property int lightboxIndex: 0

    function stepLightbox(delta) {
        if (!lightboxSlides || lightboxSlides.length === 0) {
            return
        }
        const total = lightboxSlides.length
        lightboxIndex = (lightboxIndex + delta + total) % total
    }

    function executeSlideAction(slide) {
        if (!slide) {
            return
        }
        lightboxDialog.close()
        if (slide.actionKind === "a3") {
            a3View.currentSubTab = slide.actionTab
            appWindow.currentSection = 1
        } else if (slide.actionKind === "b5") {
            b5View.currentSubTab = slide.actionTab
            appWindow.currentSection = 2
        } else if (slide.actionKind === "b5_demo") {
            b5Controller.loadSampleMatrix()
            b5Controller.setSolveMode(2)
            b5Controller.startSolve()
            b5View.currentSubTab = slide.actionTab
            appWindow.currentSection = 2
        } else if (slide.actionKind === "url") {
            infoController.openExternalUrl(slide.actionUrl)
        }
    }

    // 首页轮播插画灯箱大图弹窗（支持左右切换、缩略图直达与键盘方向键/Esc）
    Dialog {
        id: lightboxDialog
        objectName: "lightboxDialog"
        modal: true
        anchors.centerIn: Overlay.overlay
        width: Math.min(appWindow.width - 88, 1040)
        height: Math.min(appWindow.height - 68, 720)
        padding: 0
        topPadding: 0
        bottomPadding: 0
        leftPadding: 0
        rightPadding: 0
        spacing: 0
        onOpened: lightboxKeyScope.forceActiveFocus()

        Overlay.modal: Rectangle {
            color: "#B8141413"
        }

        background: Rectangle {
            radius: 22
            color: Theme.surface
            border.width: 1
            border.color: Theme.border
        }

        readonly property var activeSlide: (appWindow.lightboxSlides && appWindow.lightboxSlides.length > 0)
                                           ? appWindow.lightboxSlides[appWindow.lightboxIndex]
                                           : null

        contentItem: FocusScope {
            id: lightboxKeyScope
            focus: true
            clip: true
            Keys.onLeftPressed: appWindow.stepLightbox(-1)
            Keys.onRightPressed: appWindow.stepLightbox(1)
            Keys.onEscapePressed: lightboxDialog.close()

            ColumnLayout {
                anchors.fill: parent
                spacing: 0

                // 灯箱顶栏（固定高度，绝不挤压底部区域）
                Item {
                    Layout.fillWidth: true
                    Layout.preferredHeight: 60
                    Layout.minimumHeight: 60
                    Layout.maximumHeight: 60

                    RowLayout {
                        anchors.fill: parent
                        anchors.leftMargin: 24
                        anchors.rightMargin: 24
                        spacing: 12

                        Rectangle {
                            implicitHeight: 26
                            implicitWidth: lbBadgeText.implicitWidth + 18
                            radius: 7
                            color: Theme.surfaceSoft
                            border.width: 1
                            border.color: Theme.border

                            Text {
                                id: lbBadgeText
                                anchors.centerIn: parent
                                text: "0" + (appWindow.lightboxIndex + 1) + " / 0" + (appWindow.lightboxSlides ? appWindow.lightboxSlides.length : 0)
                                      + (lightboxDialog.activeSlide ? (" · " + lightboxDialog.activeSlide.tag) : "")
                                color: Theme.inkSecondary
                                font.family: Theme.fontFamily
                                font.pixelSize: 12
                                font.weight: Font.Medium
                            }
                        }

                        Text {
                            text: lightboxDialog.activeSlide ? lightboxDialog.activeSlide.title : ""
                            color: Theme.inkPrimary
                            font.family: Theme.serifFamily
                            font.pixelSize: 18
                            font.bold: true
                            elide: Text.ElideRight
                            Layout.fillWidth: true
                        }

                        StudioButton {
                            text: "‹ 上一张"
                            variant: "secondary"
                            implicitHeight: 32
                            onClicked: appWindow.stepLightbox(-1)
                        }

                        StudioButton {
                            text: "下一张 ›"
                            variant: "secondary"
                            implicitHeight: 32
                            onClicked: appWindow.stepLightbox(1)
                        }

                        StudioButton {
                            text: "关闭"
                            variant: "primary"
                            implicitHeight: 32
                            onClicked: lightboxDialog.close()
                        }
                    }
                }

                Rectangle { Layout.fillWidth: true; Layout.preferredHeight: 1; color: Theme.border }

                // 中间主体：显式允许垂直弹性缩放（Layout.minimumHeight: 0），杜绝长标题撑爆弹窗下沿
                Item {
                    Layout.fillWidth: true
                    Layout.fillHeight: true
                    Layout.minimumHeight: 0
                    clip: true

                    RowLayout {
                        anchors.fill: parent
                        anchors.leftMargin: 24
                        anchors.rightMargin: 24
                        anchors.topMargin: 20
                        anchors.bottomMargin: 20
                        spacing: 26

                        // 插画主舞台（显式给首选宽度与最小宽度，防止被右侧文字挤压缩窄）
                        Item {
                            Layout.fillWidth: true
                            Layout.fillHeight: true
                            Layout.preferredWidth: 560
                            Layout.minimumWidth: 420
                            Layout.minimumHeight: 0

                            EditorialImage {
                                anchors.fill: parent
                                source: lightboxDialog.activeSlide ? lightboxDialog.activeSlide.image : ""
                                radius: 16
                                fillMode: "contain"
                                backdropColor: lightboxDialog.activeSlide ? lightboxDialog.activeSlide.paperColor : Theme.surfaceSoft
                            }

                            // 左侧悬浮切图按钮（固定外框命中区，仅内部视觉圆缩放）
                            AbstractButton {
                                id: lbPrevBtn
                                anchors.left: parent.left
                                anchors.leftMargin: 14
                                anchors.verticalCenter: parent.verticalCenter
                                width: 38
                                height: 38
                                padding: 0
                                hoverEnabled: true
                                onClicked: appWindow.stepLightbox(-1)

                                HoverHandler { cursorShape: Qt.PointingHandCursor }

                                background: Rectangle {
                                    radius: 19
                                    color: lbPrevBtn.down ? Theme.primaryPressed : (lbPrevBtn.hovered ? Theme.inkPrimary : "#E8FAF9F5")
                                    border.width: 1
                                    border.color: (lbPrevBtn.down || lbPrevBtn.hovered) ? Theme.inkPrimary : Theme.borderStrong
                                    scale: lbPrevBtn.down ? 0.90 : 1.0
                                    Behavior on color { ColorAnimation { duration: 120 } }
                                    Behavior on scale { NumberAnimation { duration: 90; easing.type: Easing.OutCubic } }
                                }

                                contentItem: Text {
                                    horizontalAlignment: Text.AlignHCenter
                                    verticalAlignment: Text.AlignVCenter
                                    text: "‹"
                                    color: (lbPrevBtn.down || lbPrevBtn.hovered) ? Theme.surface : Theme.inkPrimary
                                    font.pixelSize: 22
                                    scale: lbPrevBtn.down ? 0.90 : 1.0
                                    Behavior on scale { NumberAnimation { duration: 90; easing.type: Easing.OutCubic } }
                                }
                            }

                            // 右侧悬浮切图按钮
                            AbstractButton {
                                id: lbNextBtn
                                anchors.right: parent.right
                                anchors.rightMargin: 14
                                anchors.verticalCenter: parent.verticalCenter
                                width: 38
                                height: 38
                                padding: 0
                                hoverEnabled: true
                                onClicked: appWindow.stepLightbox(1)

                                HoverHandler { cursorShape: Qt.PointingHandCursor }

                                background: Rectangle {
                                    radius: 19
                                    color: lbNextBtn.down ? Theme.primaryPressed : (lbNextBtn.hovered ? Theme.inkPrimary : "#E8FAF9F5")
                                    border.width: 1
                                    border.color: (lbNextBtn.down || lbNextBtn.hovered) ? Theme.inkPrimary : Theme.borderStrong
                                    scale: lbNextBtn.down ? 0.90 : 1.0
                                    Behavior on color { ColorAnimation { duration: 120 } }
                                    Behavior on scale { NumberAnimation { duration: 90; easing.type: Easing.OutCubic } }
                                }

                                contentItem: Text {
                                    horizontalAlignment: Text.AlignHCenter
                                    verticalAlignment: Text.AlignVCenter
                                    text: "›"
                                    color: (lbNextBtn.down || lbNextBtn.hovered) ? Theme.surface : Theme.inkPrimary
                                    font.pixelSize: 22
                                    scale: lbNextBtn.down ? 0.90 : 1.0
                                    Behavior on scale { NumberAnimation { duration: 90; easing.type: Easing.OutCubic } }
                                }
                            }
                        }

                        // 右侧讲解与模块直达栏（上部可滚动说明 + 底部固定操作区，绝不溢出）
                        ColumnLayout {
                            Layout.fillWidth: false
                            Layout.preferredWidth: 334
                            Layout.minimumWidth: 300
                            Layout.maximumWidth: 344
                            Layout.fillHeight: true
                            Layout.minimumHeight: 0
                            spacing: 12

                            ScrollView {
                                Layout.fillWidth: true
                                Layout.fillHeight: true
                                Layout.minimumHeight: 0
                                clip: true
                                contentWidth: availableWidth

                                ColumnLayout {
                                    width: parent.width
                                    spacing: 11

                                    Text {
                                        text: lightboxDialog.activeSlide ? lightboxDialog.activeSlide.title : ""
                                        color: Theme.inkPrimary
                                        font.family: Theme.serifFamily
                                        font.pixelSize: 20
                                        font.bold: true
                                        lineHeight: 1.3
                                        wrapMode: Text.WordWrap
                                        Layout.fillWidth: true
                                    }

                                    Text {
                                        text: lightboxDialog.activeSlide ? lightboxDialog.activeSlide.caption : ""
                                        color: Theme.inkSecondary
                                        font.family: Theme.fontFamily
                                        font.pixelSize: 13
                                        lineHeight: 1.55
                                        wrapMode: Text.WordWrap
                                        Layout.fillWidth: true
                                    }

                                    Rectangle {
                                        Layout.fillWidth: true
                                        Layout.topMargin: 2
                                        Layout.bottomMargin: 2
                                        height: 1
                                        color: Theme.border
                                    }

                                    Text {
                                        text: "图示对应的工程实现"
                                        color: Theme.inkPrimary
                                        font.family: Theme.fontFamily
                                        font.pixelSize: 13
                                        font.bold: true
                                    }

                                    Repeater {
                                        model: lightboxDialog.activeSlide ? lightboxDialog.activeSlide.highlights : []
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
                                                lineHeight: 1.48
                                                wrapMode: Text.WordWrap
                                                Layout.fillWidth: true
                                            }
                                        }
                                    }
                                }
                            }

                            Text {
                                text: "提示：可使用键盘 ← / → 切换插画，Esc 关闭灯箱"
                                color: Theme.inkMuted
                                font.family: Theme.fontFamily
                                font.pixelSize: 12
                                wrapMode: Text.WordWrap
                                Layout.fillWidth: true
                            }

                            StudioButton {
                                Layout.fillWidth: true
                                implicitHeight: 40
                                variant: "primary"
                                text: lightboxDialog.activeSlide ? lightboxDialog.activeSlide.ctaLabel : ""
                                onClicked: appWindow.executeSlideAction(lightboxDialog.activeSlide)
                            }
                        }
                    }
                }

                Rectangle { Layout.fillWidth: true; Layout.preferredHeight: 1; color: Theme.border }

                // 底部缩略图导航条（固定高度 + 自适应宽度的四张缩略图，稳妥贴合圆角底栏内）
                Item {
                    Layout.fillWidth: true
                    Layout.preferredHeight: 82
                    Layout.minimumHeight: 82
                    Layout.maximumHeight: 82

                    RowLayout {
                        anchors.fill: parent
                        anchors.leftMargin: 24
                        anchors.rightMargin: 24
                        anchors.topMargin: 13
                        anchors.bottomMargin: 13
                        spacing: 12

                        Repeater {
                            model: appWindow.lightboxSlides
                            delegate: AbstractButton {
                                id: thumbBtn
                                Layout.fillWidth: true
                                Layout.preferredWidth: 224
                                Layout.maximumWidth: 240
                                Layout.fillHeight: true
                                padding: 0
                                hoverEnabled: true
                                onClicked: appWindow.lightboxIndex = index

                                HoverHandler { cursorShape: Qt.PointingHandCursor }

                                background: Rectangle {
                                    radius: 12
                                    color: thumbBtn.down
                                           ? Theme.surfacePressed
                                           : (appWindow.lightboxIndex === index
                                              ? Theme.surface
                                              : (thumbBtn.hovered ? Theme.surfaceSoft : Theme.surfaceSoftClear))
                                    border.width: appWindow.lightboxIndex === index ? 2 : 1
                                    border.color: appWindow.lightboxIndex === index
                                                  ? Theme.accent
                                                  : ((thumbBtn.down || thumbBtn.hovered) ? Theme.borderStrong : Theme.border)
                                    scale: thumbBtn.down ? 0.97 : 1.0
                                    Behavior on color { ColorAnimation { duration: 120 } }
                                    Behavior on border.color { ColorAnimation { duration: 140 } }
                                    Behavior on scale { NumberAnimation { duration: 90; easing.type: Easing.OutCubic } }
                                }

                                contentItem: Item {
                                    RowLayout {
                                        anchors.fill: parent
                                        anchors.margins: 6
                                        spacing: 10
                                        scale: thumbBtn.down ? 0.97 : 1.0
                                        Behavior on scale { NumberAnimation { duration: 90; easing.type: Easing.OutCubic } }

                                        EditorialImage {
                                            Layout.preferredWidth: 42
                                            Layout.preferredHeight: 42
                                            source: modelData.image
                                            radius: 7
                                            fillMode: "cover"
                                            showBorder: false
                                            backdropColor: modelData.paperColor
                                        }

                                        ColumnLayout {
                                            Layout.fillWidth: true
                                            spacing: 2
                                            Text {
                                                text: "0" + (index + 1) + " · " + modelData.shortTitle
                                                color: Theme.inkPrimary
                                                font.family: Theme.fontFamily
                                                font.pixelSize: 12
                                                font.weight: appWindow.lightboxIndex === index ? Font.DemiBold : Font.Medium
                                                elide: Text.ElideRight
                                                Layout.fillWidth: true
                                            }
                                            Text {
                                                text: modelData.tag
                                                color: Theme.inkMuted
                                                font.family: Theme.fontFamily
                                                font.pixelSize: 11
                                                elide: Text.ElideRight
                                                Layout.fillWidth: true
                                            }
                                        }
                                    }
                                }
                            }
                        }
                    }
                }
            }
        }
    }

    // 内置设计文档阅读抽屉弹窗（支持完整 GFM Markdown 渲染、表格/代码块美化与站内/外链跳转）
    Dialog {
        id: docReaderDialog
        objectName: "docReaderDialog"
        modal: true
        anchors.centerIn: Overlay.overlay
        width: Math.min(appWindow.width - 100, 920)
        height: Math.min(appWindow.height - 84, 710)
        padding: 0
        topPadding: 0
        bottomPadding: 0
        leftPadding: 0
        rightPadding: 0
        spacing: 0
        onOpened: {
            docReaderKeyScope.forceActiveFocus()
            if (docScroll.contentItem) {
                docScroll.contentItem.contentY = 0
            }
        }

        Overlay.modal: Rectangle {
            color: "#A8141413"
        }

        background: Rectangle {
            radius: 20
            color: Theme.surface
            border.width: 1
            border.color: Theme.border
        }

        contentItem: FocusScope {
            id: docReaderKeyScope
            focus: true
            clip: true
            Keys.onEscapePressed: docReaderDialog.close()

            ColumnLayout {
                anchors.fill: parent
                spacing: 0

                // 弹窗标题栏
                Item {
                    Layout.fillWidth: true
                    Layout.preferredHeight: 64
                    Layout.minimumHeight: 64
                    Layout.maximumHeight: 64

                    RowLayout {
                        anchors.fill: parent
                        anchors.leftMargin: 24
                        anchors.rightMargin: 24
                        spacing: 12

                        Text {
                            text: appWindow.readerTitle
                            color: Theme.inkPrimary
                            font.family: Theme.serifFamily
                            font.pixelSize: 18
                            font.bold: true
                            elide: Text.ElideRight
                            Layout.fillWidth: true
                        }

                        StudioButton {
                            text: "本地打开"
                            variant: "secondary"
                            implicitHeight: 32
                            onClicked: infoController.openLocalDoc(appWindow.readerPath)
                        }

                        StudioButton {
                            text: "关闭"
                            variant: "primary"
                            implicitHeight: 32
                            onClicked: docReaderDialog.close()
                        }
                    }
                }

                Rectangle { Layout.fillWidth: true; Layout.preferredHeight: 1; color: Theme.border }

                // 文档富文本阅读画布（圆角留白内衬，彻底避免底部直角溢出）
                Rectangle {
                    Layout.fillWidth: true
                    Layout.fillHeight: true
                    Layout.minimumHeight: 0
                    Layout.margins: 12
                    radius: 14
                    color: Theme.canvasBg
                    border.width: 1
                    border.color: Theme.border
                    clip: true

                    ScrollView {
                        id: docScroll
                        anchors.fill: parent
                        clip: true
                        contentWidth: availableWidth

                        TextArea {
                            id: docTextArea
                            width: docScroll.availableWidth
                            readOnly: true
                            selectByMouse: true
                            wrapMode: TextArea.Wrap
                            textFormat: TextEdit.RichText
                            text: appWindow.readerContent
                            color: Theme.inkPrimary
                            font.family: Theme.fontFamily
                            font.pixelSize: 14
                            leftPadding: 28
                            rightPadding: 28
                            topPadding: 22
                            bottomPadding: 28
                            background: null

                            MouseArea {
                                anchors.fill: parent
                                acceptedButtons: Qt.NoButton
                                cursorShape: docTextArea.hoveredLink.length > 0 ? Qt.PointingHandCursor : Qt.IBeamCursor
                            }

                            onLinkActivated: function(link) {
                                if (link.startsWith("http://") || link.startsWith("https://")) {
                                    infoController.openExternalUrl(link)
                                    return
                                }
                                var resolved = infoController.resolveLinkedDocPath(appWindow.readerPath, link)
                                if (resolved.length > 0) {
                                    if (resolved.endsWith(".md")) {
                                        appWindow.readerTitle = resolved
                                        appWindow.readerPath = resolved
                                        appWindow.readerContent = infoController.readLocalDocHtml(resolved)
                                        if (docScroll.contentItem) {
                                            docScroll.contentItem.contentY = 0
                                        }
                                    } else {
                                        infoController.openLocalDoc(resolved)
                                    }
                                }
                            }
                        }
                    }
                }
            }
        }
    }

    ColumnLayout {
        anchors.fill: parent
        spacing: 0

        // 顶部单行极简导航栏：首页顶部无边框融入背景，滚动或进入子模块时呈现 1px 柔和发丝分隔。
        Rectangle {
            Layout.fillWidth: true
            implicitHeight: 64
            color: Theme.canvasBg

            RowLayout {
                anchors.fill: parent
                anchors.leftMargin: 32
                anchors.rightMargin: 32
                spacing: 24

                // 左侧品牌标志与字标（固定外框热区，仅内部视觉缩放）
                AbstractButton {
                    id: brandBtn
                    padding: 0
                    hoverEnabled: true
                    onClicked: appWindow.currentSection = 0

                    HoverHandler { cursorShape: Qt.PointingHandCursor }

                    contentItem: RowLayout {
                        spacing: 10
                        scale: brandBtn.down ? 0.96 : 1.0
                        opacity: brandBtn.down ? 0.72 : (brandBtn.hovered ? 0.86 : 1.0)
                        Behavior on scale { NumberAnimation { duration: 90; easing.type: Easing.OutCubic } }
                        Behavior on opacity { NumberAnimation { duration: 110 } }

                        StudioEmblem {
                            width: 26
                            height: 26
                            kind: "brand"
                            strokeColor: Theme.accent
                        }

                        Text {
                            text: "A3-B5 Studio"
                            color: Theme.inkPrimary
                            font.family: Theme.serifFamily
                            font.pixelSize: 20
                            font.bold: true
                        }
                    }
                    background: null
                }

                // 中间单行轻量导航项（AbstractButton + 同色相透明过渡）
                Row {
                    spacing: 6
                    Repeater {
                        model: ["首页", "A3 银行业务模拟", "B5 最佳任务分配"]
                        delegate: AbstractButton {
                            id: navBtn
                            implicitHeight: 34
                            implicitWidth: navText.implicitWidth + 24
                            padding: 0
                            hoverEnabled: true
                            onClicked: appWindow.currentSection = index

                            HoverHandler { cursorShape: Qt.PointingHandCursor }

                            background: Rectangle {
                                radius: 8
                                color: navBtn.down
                                       ? Theme.surfacePressed
                                       : (appWindow.currentSection === index
                                          ? Theme.surfaceSoft
                                          : (navBtn.hovered ? Theme.surfaceSoft : Theme.surfaceSoftClear))
                                scale: navBtn.down ? 0.96 : 1.0
                                Behavior on color { ColorAnimation { duration: 120 } }
                                Behavior on scale { NumberAnimation { duration: 90; easing.type: Easing.OutCubic } }
                            }

                            contentItem: Text {
                                id: navText
                                horizontalAlignment: Text.AlignHCenter
                                verticalAlignment: Text.AlignVCenter
                                text: modelData
                                color: (appWindow.currentSection === index || navBtn.hovered || navBtn.down) ? Theme.inkPrimary : Theme.inkSecondary
                                font.family: Theme.fontFamily
                                font.pixelSize: 14
                                font.weight: appWindow.currentSection === index ? Font.DemiBold : Font.Normal
                                scale: navBtn.down ? 0.96 : 1.0
                                Behavior on scale { NumberAnimation { duration: 90; easing.type: Easing.OutCubic } }
                            }
                        }
                    }
                }

                Item { Layout.fillWidth: true }

                // 右侧动作区（呼应 Claude.ai 右上角双动作布局）
                RowLayout {
                    spacing: 12

                    AbstractButton {
                        id: repoNavBtn
                        padding: 2
                        hoverEnabled: true
                        onClicked: infoController.openExternalUrl("https://github.com/carefree-2502/A3-B5")

                        HoverHandler { cursorShape: Qt.PointingHandCursor }

                        contentItem: Text {
                            text: "GitHub 仓库"
                            color: repoNavBtn.down ? Theme.accent : (repoNavBtn.hovered ? Theme.inkPrimary : Theme.inkSecondary)
                            font.family: Theme.fontFamily
                            font.pixelSize: 13
                            font.weight: Font.Medium
                            font.underline: repoNavBtn.hovered
                            scale: repoNavBtn.down ? 0.96 : 1.0
                            opacity: repoNavBtn.down ? 0.72 : 1.0
                            Behavior on scale { NumberAnimation { duration: 90; easing.type: Easing.OutCubic } }
                            Behavior on color { ColorAnimation { duration: 110 } }
                        }
                        background: null
                    }

                    StudioButton {
                        variant: "primary"
                        implicitHeight: 34
                        text: a3Controller.loggedIn
                              ? ("操作员：" + a3Controller.displayName)
                              : "立即体验 B5"
                        onClicked: {
                            if (a3Controller.loggedIn) {
                                a3View.currentSubTab = 1
                                appWindow.currentSection = 1
                            } else {
                                b5View.currentSubTab = 0
                                appWindow.currentSection = 2
                            }
                        }
                    }
                }
            }

            Rectangle {
                anchors.left: parent.left
                anchors.right: parent.right
                anchors.bottom: parent.bottom
                height: 1
                color: Theme.border
                opacity: (appWindow.currentSection !== 0 || overviewPage.scrollY > 10) ? 1.0 : 0.0
                Behavior on opacity { NumberAnimation { duration: 160 } }
            }
        }

        // 主内容区
        StackLayout {
            Layout.fillWidth: true
            Layout.fillHeight: true
            currentIndex: appWindow.currentSection

            OverviewPage {
                id: overviewPage
                objectName: "overviewPage"
                pageActive: appWindow.currentSection === 0
                lightboxOpen: lightboxDialog.visible
                onOpenA3Module: function(subTab) {
                    a3View.currentSubTab = subTab
                    appWindow.currentSection = 1
                }
                onOpenB5Module: function(subTab) {
                    b5View.currentSubTab = subTab
                    appWindow.currentSection = 2
                }
                onRequestReadDoc: function(title, relativePath) {
                    appWindow.readerTitle = title
                    appWindow.readerPath = relativePath
                    appWindow.readerContent = infoController.readLocalDocHtml(relativePath)
                    docReaderDialog.open()
                }
                onRequestOpenLightbox: function(slides, index) {
                    appWindow.lightboxSlides = slides
                    appWindow.lightboxIndex = index
                    lightboxDialog.open()
                }
            }

            Item {
                A3View {
                    id: a3View
                    objectName: "a3View"
                    anchors.fill: parent
                    anchors.leftMargin: 32
                    anchors.rightMargin: 32
                    anchors.topMargin: 4
                    anchors.bottomMargin: 18
                }
            }

            Item {
                B5View {
                    id: b5View
                    objectName: "b5View"
                    anchors.fill: parent
                    anchors.leftMargin: 32
                    anchors.rightMargin: 32
                    anchors.topMargin: 4
                    anchors.bottomMargin: 18
                }
            }
        }
    }
}
