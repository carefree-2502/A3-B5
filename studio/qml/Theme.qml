// 不同业务颜色从这里引用。改颜色时同时检查图例与画布，画布的色值还在对应的 C++ 文件中。

pragma Singleton
import QtQml
import QtQuick

// Windows 优先用系统中文字体，避免在没有思源字体的演示机上字体回退不一致。
QtObject {
    readonly property color canvasBg: "#FAF9F5"
    readonly property color surface: "#FFFFFF"
    readonly property color surfaceSoft: "#F3F1EA"
    readonly property color surfaceSoftClear: "#00F3F1EA"
    readonly property color surfaceHover: "#EBE8DF"
    readonly property color surfaceHoverClear: "#00EBE8DF"
    readonly property color surfacePressed: "#DFDBD0"
    readonly property color border: "#E6E2D8"
    readonly property color borderStrong: "#D1CCC0"
    readonly property color dividerSubtle: "#EFECE4"

    // 主按钮与主强调色：炭黑主按钮 + 暖陶红品牌标识色
    readonly property color primary: "#141413"
    readonly property color primaryHover: "#2C2B28"
    readonly property color primaryPressed: "#050504"
    readonly property color primarySoft: "#EFECE4"

    readonly property color accent: "#D97757"
    readonly property color accentHover: "#C46444"
    readonly property color accentPressed: "#A95134"
    readonly property color accentSoft: "#FBF0EB"

    // 语义数据色（仅用于真实业务区分与图表状态）
    readonly property color emerald: "#246A50"
    readonly property color emeraldSoft: "#E8F4EF"
    readonly property color amber: "#B8731E"
    readonly property color amberSoft: "#FCF2E3"
    readonly property color danger: "#C04238"
    readonly property color dangerHover: "#A1342B"
    readonly property color dangerSoft: "#FCECEB"
    readonly property color info: "#2E5E9E"
    readonly property color infoSoft: "#EAF1FA"

    // 文字对比层级（满足 WCAG AA）
    readonly property color inkPrimary: "#141413"
    readonly property color inkSecondary: "#57544C"
    readonly property color inkMuted: "#736F66"

    // 兼容旧引用别名
    readonly property color sidebarBg: "#141413"
    readonly property color sidebarActive: "#2C2B28"
    readonly property color sidebarAccent: "#D97757"
    readonly property color sidebarMuted: "#B7B2A7"

    readonly property int radiusCard: 16
    readonly property int radiusSheet: 4
    readonly property int radiusControl: 8

    // 仅使用 2 套字体族：展示衬线 + 现代无衬线
    readonly property string serifFamily: Qt.platform.os === "windows" ? "SimSun" : "Noto Serif SC"
    readonly property string fontFamily: Qt.platform.os === "windows" ? "Microsoft YaHei UI" : "Noto Sans SC"
    readonly property string monoFamily: Qt.platform.os === "windows" ? "Microsoft YaHei UI" : "Noto Sans SC"
}
