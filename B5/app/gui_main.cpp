// 这是独立图形版入口。求解按钮接到 MainWindow，统一工作台则从 studio/src/main.cpp 启动。

// B5 图形界面入口：创建主窗口并进入事件循环。
// 核心求解逻辑仍在 b5_core 中，主窗口通过 b5_qt_components 复用成员 1 的页面。

#include "ui/cost_input_page.hpp"
#include "ui/main_window.hpp"
#include "ui/result_page.hpp"

#include <QApplication>
#include <QString>

int main(int argc, char* argv[]) {
    QApplication app(argc, argv);
    QApplication::setApplicationName(QStringLiteral("B5Assignment"));

    b5::MainWindow window;
    if (argc > 1) {
        // 支持 “b5_gui <费用文件>” 直接预载入一个矩阵文件；导入失败时在结果页显示原因。
        QString error;
        if (!window.costInputPage()->importFile(QString::fromLocal8Bit(argv[1]), error)) {
            window.resultPage()->setError(error);
        }
    }
    window.show();
    return app.exec();
}
