// A3-B5 统一双模块 Qt Quick 工作台入口：
// 全部核心数据结构、算法求解、SQLite 事务与矢量画布均由 C++17 实现，
// QML 层仅负责声明式排版与 GPU 加速过渡动效。

#include "a3_controller.hpp"
#include "a3_gantt_canvas.hpp"
#include "b5_chart_canvas.hpp"
#include "b5_controller.hpp"
#include "b5_tree_canvas.hpp"
#include "editorial_visuals.hpp"
#include "studio_info_controller.hpp"

#include <QGuiApplication>
#include <QQmlApplicationEngine>
#include <QQmlContext>
#include <QQuickStyle>
#include <QUrl>

#include <cstdlib>

int main(int argc, char* argv[]) {
    QGuiApplication app(argc, argv);
    QGuiApplication::setOrganizationName(QStringLiteral("A3Bank"));
    QGuiApplication::setApplicationName(QStringLiteral("A3BankSimulation"));

    // 统一使用跨平台 Basic 控件基线并叠加自有暖纸编辑视觉令牌，确保 Windows / Linux 一致呈现。
    QQuickStyle::setStyle(QStringLiteral("Basic"));

    qmlRegisterType<studio::A3GanttCanvas>("Studio.Canvas", 1, 0, "A3GanttCanvas");
    qmlRegisterType<studio::B5TreeCanvas>("Studio.Canvas", 1, 0, "B5TreeCanvas");
    qmlRegisterType<studio::B5ChartCanvas>("Studio.Canvas", 1, 0, "B5ChartCanvas");
    qmlRegisterType<studio::StudioEmblem>("Studio.Canvas", 1, 0, "StudioEmblem");
    qmlRegisterType<studio::EditorialImage>("Studio.Canvas", 1, 0, "EditorialImage");

    studio::A3Controller a3Controller;
    studio::B5Controller b5Controller;
    studio::StudioInfoController infoController;

    QQmlApplicationEngine engine;
    engine.rootContext()->setContextProperty(QStringLiteral("a3Controller"), &a3Controller);
    engine.rootContext()->setContextProperty(QStringLiteral("b5Controller"), &b5Controller);
    engine.rootContext()->setContextProperty(QStringLiteral("infoController"), &infoController);

    QObject::connect(
        &engine, &QQmlApplicationEngine::objectCreationFailed, &app,
        []() { QCoreApplication::exit(EXIT_FAILURE); }, Qt::QueuedConnection);

    engine.load(QUrl(QStringLiteral("qrc:/qt/qml/Studio/qml/Main.qml")));
    if (engine.rootObjects().isEmpty()) {
        return EXIT_FAILURE;
    }

    return app.exec();
}
