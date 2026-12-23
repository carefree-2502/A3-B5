// 程序先建立三个控制器，再把对象名交给 QML。查按钮行为时，从 onClicked 里的对象名找回对应 C++ 类。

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

    QQuickStyle::setStyle(QStringLiteral("Basic"));

    qmlRegisterType<studio::A3GanttCanvas>("Studio.Canvas", 1, 0, "A3GanttCanvas");
    qmlRegisterType<studio::B5TreeCanvas>("Studio.Canvas", 1, 0, "B5TreeCanvas");
    qmlRegisterType<studio::B5ChartCanvas>("Studio.Canvas", 1, 0, "B5ChartCanvas");
    qmlRegisterType<studio::StudioEmblem>("Studio.Canvas", 1, 0, "StudioEmblem");
    qmlRegisterType<studio::EditorialImage>("Studio.Canvas", 1, 0, "EditorialImage");

    studio::A3Controller a3Controller;
    studio::B5Controller b5Controller;
    studio::StudioInfoController infoController;

    // 这三个对象把界面和计算连接起来。比如页面写 a3Controller，实际调用的就是下面登记的对象。
    // 要跟一次按钮操作，先找 QML 的 onClicked，再按对象名和方法名找回 C++。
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
