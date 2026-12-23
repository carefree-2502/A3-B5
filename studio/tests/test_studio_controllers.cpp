// 先在临时目录测试录入、保存、查改，再求解同一张矩阵并逐步回放。最后用真正的 QML 引擎检查页面连接。

// A3-B5 Qt Quick 工作台集成自测：
// 1. 验证 A3Controller（注册登录、样例导入、模拟跑通、事务保存/查询/更正）；
// 2. 验证 B5Controller（样例矩阵求解、状态空间树事件回放、四策略性能对比与矩阵修改重置）；
// 3. 验证 QQmlApplicationEngine 真实加载 Main.qml 无任何属性/绑定报错，并支持按需离屏抓图巡检。

#include "a3_controller.hpp"
#include "a3_gantt_canvas.hpp"
#include "b5_chart_canvas.hpp"
#include "b5_controller.hpp"
#include "b5_tree_canvas.hpp"
#include "editorial_visuals.hpp"
#include "studio_info_controller.hpp"

#include <QCoreApplication>
#include <QDir>
#include <QElapsedTimer>
#include <QEventLoop>
#include <QFile>
#include <QFontDatabase>
#include <QGuiApplication>
#include <QHoverEvent>
#include <QImage>
#include <QQmlApplicationEngine>
#include <QQmlContext>
#include <QQmlExpression>
#include <QQuickItem>
#include <QQuickStyle>
#include <QQuickWindow>
#include <QTemporaryDir>
#include <QThread>
#include <QUrl>

#include <cstdlib>
#include <functional>
#include <iostream>

namespace {

int g_failures = 0;

void check(bool passed, const char* expr, int line) {
    if (!passed) {
        ++g_failures;
        std::cerr << "FAIL line " << line << ": " << expr << '\n';
    }
}

#define CHECK(expr) check((expr), #expr, __LINE__)

bool waitUntil(const std::function<bool()>& predicate, int timeoutMs = 15000) {
    QElapsedTimer timer;
    timer.start();
    while (!predicate()) {
        if (timer.elapsed() > timeoutMs) {
            return false;
        }
        QCoreApplication::processEvents(QEventLoop::AllEvents, 20);
        QThread::msleep(2);
    }
    return true;
}

QQuickItem* findVisualItemByName(QQuickItem* root, const QString& name) {
    if (root == nullptr) {
        return nullptr;
    }
    if (root->objectName() == name) {
        return root;
    }
    for (QQuickItem* child : root->childItems()) {
        if (auto* found = findVisualItemByName(child, name)) {
            return found;
        }
    }
    return nullptr;
}

void testA3ControllerEndToEnd(const QTemporaryDir& tempDir) {
    const QString dbPath = tempDir.filePath(QStringLiteral("studio_a3_test.db"));
    studio::A3Controller a3(nullptr, dbPath, QStringLiteral("studio_test_conn"));
    CHECK(a3.databaseReady());
    CHECK(!a3.loggedIn());

    // 注册、登录、改名
    CHECK(a3.registerUser(QStringLiteral("demo"), QStringLiteral("secret"),
                          QStringLiteral("secret")));
    CHECK(a3.login(QStringLiteral("demo"), QStringLiteral("secret")));
    CHECK(a3.loggedIn());
    CHECK(a3.updateDisplayName(QStringLiteral("演示操作员")));
    CHECK(a3.displayName() == QStringLiteral("演示操作员"));

    // 5 人样例 + 默认 3+1 窗口运行并保存
    CHECK(a3.loadSampleCustomers());
    CHECK(a3.customerCount() == 5);
    // 临时目录模拟解压到中文路径的情况。用同一组数据逐步走到 005 等候的时刻。
    const auto csv = tempDir.filePath(QStringLiteral("客户样例.csv"));
    const auto matrix = tempDir.filePath(QStringLiteral("任务样例.txt"));
    CHECK(QFile::copy(QStringLiteral("A3/data/customers.csv"), csv));
    CHECK(QFile::copy(QStringLiteral("B5/data/assignment.txt"), matrix));
    CHECK(a3.importCsvFile(csv));
    studio::B5Controller imported;
    CHECK(imported.importMatrixFile(matrix));
    // 固定时长后可以逐步预言时钟。第六步要停在第 10 分钟，此时特殊队里应有且只有一人。
    // 跑完再改变窗口数，页面上的旧结果应立即失效，但过去已经保存的营业记录不应该被删除。
    for (const int expected : {0, 1, 3, 5, 6, 10}) {
        CHECK(a3.stepSimulation());
        CHECK(a3.displayMinute() == expected);
    }
    CHECK(a3.specialQueue().size() == 1);
    CHECK(a3.runToCompletion());
    CHECK(a3.displayMinute() == 24);
    a3.setGeneralWindowCount(2);
    CHECK(!a3.hasSimResult() && !a3.simFinished());
    a3.setGeneralWindowCount(3);
    a3.setBusinessDate(QStringLiteral("2026-12-17"));
    CHECK(a3.runToCompletion());
    CHECK(a3.simFinished());
    CHECK(a3.simGeneralCount() == 3);
    CHECK(a3.simSpecialCount() == 2);
    CHECK(a3.simGeneralAvgStay() == QStringLiteral("3.67 分钟"));
    CHECK(a3.simSpecialAvgStay() == QStringLiteral("14.50 分钟"));

    CHECK(a3.existingRecordCountForSimDate() == 0);
    CHECK(a3.saveSimulationResult());
    CHECK(a3.existingRecordCountForSimDate() == 5);
    CHECK(a3.generalServedCount() == 3);
    CHECK(a3.specialServedCount() == 2);
    CHECK(a3.generalAvgStayText() == QStringLiteral("3.67 分钟"));
    CHECK(a3.specialAvgStayText() == QStringLiteral("14.50 分钟"));

    // 查号定位：支持补零与纯数字、正确拦截不存在或非法输入
    CHECK(a3.searchTicket(QStringLiteral("003")));
    CHECK(a3.highlightedTicket() == 3);
    CHECK(a3.searchTicket(QStringLiteral("3")));
    CHECK(a3.highlightedTicket() == 3);
    CHECK(!a3.searchTicket(QStringLiteral("999")));
    CHECK(a3.highlightedTicket() == -1);
    CHECK(!a3.searchTicket(QStringLiteral("abc")));
    CHECK(a3.highlightedTicket() == -1);

    // 非法更正校验全覆盖：一般业务超时、特殊业务超时、空姓名、开始早于到达、结束不晚于开始、到达越界
    CHECK(!a3.updateRecordItem(5, QStringLiteral("赵明"), false, 10, 16, 24));
    CHECK(!a3.updateRecordItem(5, QStringLiteral("赵明"), true, 10, 16, 32));
    CHECK(!a3.updateRecordItem(5, QStringLiteral("   "), true, 10, 16, 20));
    CHECK(!a3.updateRecordItem(5, QStringLiteral("赵明"), true, 10, 9, 15));
    CHECK(!a3.updateRecordItem(5, QStringLiteral("赵明"), true, 10, 16, 16));
    CHECK(!a3.updateRecordItem(5, QStringLiteral("赵明"), true, 720, 720, 725));

    // 合法更正（005 赵明结束时间改为 20）：特殊业务均留应从 (15+14)/2=14.50 更新为 (15+10)/2=12.50
    CHECK(a3.updateRecordItem(5, QStringLiteral("赵明"), true, 10, 16, 20));
    CHECK(a3.specialServedCount() == 2);
    CHECK(a3.specialAvgStayText() == QStringLiteral("12.50 分钟"));

    // 跨业务类型更正（005 改为一般业务、办理 4 分钟）：一般 4 人均留 (5+2+4+10)/4=5.25，特殊 1 人均留 15.00
    CHECK(a3.updateRecordItem(5, QStringLiteral("赵明"), false, 10, 16, 20));
    CHECK(a3.generalServedCount() == 4);
    CHECK(a3.specialServedCount() == 1);
    CHECK(a3.generalAvgStayText() == QStringLiteral("5.25 分钟"));
    CHECK(a3.specialAvgStayText() == QStringLiteral("15.00 分钟"));

    // 保存第二个营业日并验证多日切换与同日覆盖替换
    a3.clearCustomers();
    CHECK(a3.addCustomer(QStringLiteral("林岚"), 5, false, QStringLiteral("3")));
    a3.setBusinessDate(QStringLiteral("2026-12-18"));
    CHECK(a3.runToCompletion());
    CHECK(a3.existingRecordCountForSimDate() == 0);
    CHECK(a3.saveSimulationResult());
    CHECK(a3.businessDates().size() == 2);
    CHECK(a3.businessDates().first() == QStringLiteral("2026-12-18"));
    CHECK(a3.generalServedCount() == 1 && a3.specialServedCount() == 0);
    CHECK(a3.generalAvgStayText() == QStringLiteral("3.00 分钟"));
    CHECK(a3.specialAvgStayText() == QStringLiteral("—"));

    // 切回 2026-12-17 应完整还原 5 条记录并重置高亮
    a3.selectDate(QStringLiteral("2026-12-17"));
    CHECK(a3.selectedDate() == QStringLiteral("2026-12-17"));
    CHECK(a3.highlightedTicket() == -1);
    CHECK(a3.savedRecordsList().size() == 5);
    CHECK(a3.generalServedCount() == 4 && a3.specialServedCount() == 1);

    // 同日覆盖保存 2026-12-18（替换 1 条为 2 条）
    CHECK(a3.addCustomer(QStringLiteral("顾言"), 6, true, QStringLiteral("10")));
    a3.setBusinessDate(QStringLiteral("2026-12-18"));
    CHECK(a3.runToCompletion());
    CHECK(a3.existingRecordCountForSimDate() == 1);
    CHECK(a3.saveSimulationResult());
    CHECK(a3.existingRecordCountForSimDate() == 2);
    CHECK(a3.generalServedCount() == 1 && a3.specialServedCount() == 1);
    CHECK(a3.specialAvgStayText() == QStringLiteral("10.00 分钟"));

    a3.logout();
    CHECK(!a3.loggedIn());
}

void testB5ControllerEndToEnd() {
    studio::B5Controller b5;
    CHECK(b5.loadSampleMatrix());
    CHECK(b5.personCount() == 4 && b5.taskCount() == 3);

    // 默认分支限界求解 4×3 样例
    b5.setSolveMode(2);
    CHECK(b5.startSolve());
    CHECK(waitUntil([&b5]() { return !b5.solving(); }));
    CHECK(b5.hasResult() && b5.resultOptimal());
    CHECK(b5.minTotalCostText() == QStringLiteral("9"));
    CHECK(b5.expandedNodes() == 9 && b5.prunedBranches() == 8 && b5.generatedNodes() == 17);
    CHECK(b5.replayTotalSteps() > 0);
    CHECK(b5.assignmentRows().size() == 3);
    CHECK(b5.unassignedPersons().size() == 1);

    // 默认在最后，查找应回到第一处剪枝。再次按下，移动到下一处。
    CHECK(b5.hasRecordedPrune());
    b5.seekNextPrune();
    const int firstPrune = b5.replayStep();
    CHECK(firstPrune > 0 && b5.replayPruned() == 1);
    b5.seekNextPrune();
    CHECK(b5.replayStep() > firstPrune && b5.replayPruned() == 2);
    for (int i = 0; i < 3; ++i) {
        b5.seekNextPrune();
    }
    CHECK(b5.replayStep() == 32 && b5.replayPruned() == 5);
    CHECK(b5.replayCurrentCostText() == QStringLiteral("7"));
    CHECK(b5.replayBestCostText() == QStringLiteral("9"));
    CHECK(b5.replaySummaryText().contains(QStringLiteral("剩余至少 6")));
    // 单步回放控制
    b5.resetReplay();
    CHECK(b5.replayStep() == 0);
    CHECK(b5.replayExpanded() == 0 && b5.replayPruned() == 0 && b5.replayGenerated() == 0);
    CHECK(b5.replayBestCostText() == QStringLiteral("—"));
    b5.stepForward();
    CHECK(b5.replayStep() == 1);
    b5.stepBackward();
    CHECK(b5.replayStep() == 0);

    b5.setSolveMode(0);
    CHECK(!b5.hasResult() && !b5.hasRecordedPrune() && b5.replayTotalSteps() == 0);
    CHECK(b5.startSampleReplay());
    CHECK(waitUntil([&b5]() { return !b5.solving(); }));
    CHECK(b5.solveMode() == 2 && b5.prunedBranches() == 8);
    // 四策略性能对比
    b5.setBenchmarkRepetitions(2);
    CHECK(b5.startBenchmark());
    CHECK(waitUntil([&b5]() { return !b5.benchmarkRunning(); }));
    CHECK(b5.performanceReport().completedCount == 4);
    CHECK(b5.performanceReport().costsAgree && b5.performanceReport().commonMinCost == 9);
    CHECK(b5.benchmarkSummary().contains(QStringLiteral("最优费用完全一致：9")));

    // 修改单元格后应同步清除旧结果、回放与性能对比
    b5.setCellValue(0, 0, QStringLiteral("8"));
    CHECK(!b5.hasResult());
    CHECK(b5.replayTotalSteps() == 0);
    CHECK(b5.performanceReport().rows.empty());
}

void testQmlEngineLoadsMainWithoutErrors(const QTemporaryDir& tempDir) {
    QQuickStyle::setStyle(QStringLiteral("Basic"));
    qmlRegisterType<studio::A3GanttCanvas>("Studio.Canvas", 1, 0, "A3GanttCanvas");
    qmlRegisterType<studio::B5TreeCanvas>("Studio.Canvas", 1, 0, "B5TreeCanvas");
    qmlRegisterType<studio::B5ChartCanvas>("Studio.Canvas", 1, 0, "B5ChartCanvas");
    qmlRegisterType<studio::StudioEmblem>("Studio.Canvas", 1, 0, "StudioEmblem");
    qmlRegisterType<studio::EditorialImage>("Studio.Canvas", 1, 0, "EditorialImage");

    const QString dbPath = tempDir.filePath(QStringLiteral("studio_qml_test.db"));
    studio::A3Controller a3(nullptr, dbPath, QStringLiteral("studio_qml_conn"));
    studio::B5Controller b5;
    studio::StudioInfoController info;

    // 验证设计文档原文与 Markdown 富文本渲染接口均能正确解析 README.md 与 docs/ARCHITECTURE.md。
    CHECK(
        info.readLocalDoc(QStringLiteral("README.md")).contains(QStringLiteral("A3 银行业务模拟")));
    const QString renderedHtml = info.readLocalDocHtml(QStringLiteral("README.md"));
    CHECK(renderedHtml.contains(QStringLiteral("<table")));
    CHECK(renderedHtml.contains(QStringLiteral("A3 银行业务模拟")));
    const QString archHtml = info.readLocalDocHtml(QStringLiteral("docs/ARCHITECTURE.md"));
    CHECK(archHtml.contains(QStringLiteral("<img")));
    CHECK(archHtml.contains(QStringLiteral("architecture_diagram.png")));
    CHECK(archHtml.contains(QStringLiteral("<table")));

    QQmlApplicationEngine engine;
    int warningCount = 0;
    QObject::connect(&engine, &QQmlApplicationEngine::warnings, &engine,
                     [&warningCount](const QList<QQmlError>& warnings) {
                         for (const QQmlError& w : warnings) {
                             ++warningCount;
                             std::cerr << "QML WARNING: " << w.toString().toStdString() << '\n';
                         }
                     });
    engine.rootContext()->setContextProperty(QStringLiteral("a3Controller"), &a3);
    engine.rootContext()->setContextProperty(QStringLiteral("b5Controller"), &b5);
    engine.rootContext()->setContextProperty(QStringLiteral("infoController"), &info);

    engine.load(QUrl(QStringLiteral("qrc:/qt/qml/Studio/qml/Main.qml")));
    CHECK(!engine.rootObjects().isEmpty());
    CHECK(warningCount == 0);

    // 验证 QML JS 引擎可直接调用 A3/B5 控制器的所有属性设置与模拟控制方法（防回归 TypeError）
    if (!engine.rootObjects().isEmpty()) {
        auto evalQml = [&](const QString& script) {
            QQmlExpression expr(engine.rootContext(), engine.rootObjects().first(), script);
            const QVariant result = expr.evaluate();
            if (expr.hasError()) {
                ++g_failures;
                std::cerr << "QML EXPR ERROR: " << expr.error().toString().toStdString() << '\n';
            }
            return result;
        };

        CHECK(a3.loadSampleCustomers());
        evalQml(QStringLiteral("a3Controller.setBusinessDate('2026-12-21');"
                               "a3Controller.setGeneralWindowCount(4);"
                               "a3Controller.setSpecialWindowCount(2);"
                               "a3Controller.setSpeedMultiplier(4);"
                               "a3Controller.stepSimulation();"
                               "a3Controller.runToCompletion();"));
        CHECK(a3.businessDate() == QStringLiteral("2026-12-21"));
        CHECK(a3.generalWindowCount() == 4);
        CHECK(a3.specialWindowCount() == 2);
        CHECK(a3.speedMultiplier() == 4);
        CHECK(a3.simFinished());
        CHECK(a3.servedCount() == 5);

        // 重置后应彻底清空内部模拟状态，且可重新修改窗口数并立即生效预览
        evalQml(QStringLiteral("a3Controller.resetSimulation();"
                               "a3Controller.setGeneralWindowCount(3);"
                               "a3Controller.setSpecialWindowCount(1);"));
        CHECK(!a3.simRunning() && !a3.simFinished() && !a3.hasSimResult());
        CHECK(a3.servedCount() == 0);
        CHECK(a3.windows().size() == 4);
        CHECK(a3.simulationRecords().empty());

        evalQml(QStringLiteral("b5Controller.setSolveMode(1);"
                               "b5Controller.setReplaySpeedMs(120);"
                               "b5Controller.setBenchmarkRepetitions(3);"
                               "b5Controller.setBenchmarkTimeoutMs(12000);"
                               "b5Controller.setSolveMode(2);"));
        CHECK(b5.solveMode() == 2);
        CHECK(b5.replaySpeedMs() == 120);
        CHECK(b5.benchmarkRepetitions() == 3);
        CHECK(b5.benchmarkTimeoutMs() == 12000);
        CHECK(warningCount == 0);
    }

    // 验证「组员分工」分段切换与「设计文档」折叠行在连续悬停移动时无闪烁丢焦
    if (!engine.rootObjects().isEmpty()) {
        if (auto* win = qobject_cast<QQuickWindow*>(engine.rootObjects().first())) {
            for (int i = 0; i < 6; ++i) {
                QCoreApplication::processEvents(QEventLoop::AllEvents, 20);
                QThread::msleep(10);
            }
            if (auto* overview = win->findChild<QObject*>(QStringLiteral("overviewPage"))) {
                if (QObject* flick = overview->property("contentItem").value<QObject*>()) {
                    auto verifyHoverSweep = [&](const QString& objName, double scrollY) {
                        flick->setProperty("contentY", scrollY);
                        for (int i = 0; i < 4; ++i) {
                            QCoreApplication::processEvents(QEventLoop::AllEvents, 20);
                        }
                        auto* item = findVisualItemByName(win->contentItem(), objName);
                        CHECK(item != nullptr);
                        if (item == nullptr) {
                            return;
                        }
                        // 在控件自身坐标内取点，再映射到窗口。投影缩放后原始宽度和屏幕宽度不同。
                        int falseDrops = 0;
                        bool entered = false;
                        QPointF prevPos(0.0, 0.0);
                        for (int step = 0; step < 12; ++step) {
                            const qreal frac = 0.12 + 0.76 * (static_cast<qreal>(step) / 11.0);
                            const QPointF pos = item->mapToScene(
                                QPointF(item->width() * frac, item->height() * 0.5));
                            QHoverEvent ev(step == 0 ? QEvent::HoverEnter : QEvent::HoverMove, pos,
                                           win->mapToGlobal(pos), prevPos);
                            QCoreApplication::sendEvent(win, &ev);
                            QCoreApplication::processEvents(QEventLoop::AllEvents, 10);
                            const bool hov = item->property("hovered").toBool();
                            if (step == 0) {
                                entered = hov;
                            } else if (!hov) {
                                ++falseDrops;
                            }
                            prevPos = pos;
                        }
                        CHECK(entered);
                        CHECK(falseDrops == 0);
                    };
                    verifyHoverSweep(QStringLiteral("divisionSegBtn_1"), 670.0);
                    verifyHoverSweep(QStringLiteral("docHeadBtn_0"), 1260.0);
                    flick->setProperty("contentY", 0.0);
                }
            }
            // 验证更正弹窗连续打开不同记录时不会残留上次编辑过的旧值
            if (auto* a3View = win->findChild<QObject*>(QStringLiteral("a3View"))) {
                CHECK(a3.registerUser(QStringLiteral("qml_check"), QStringLiteral("secret"),
                                      QStringLiteral("secret")));
                CHECK(a3.login(QStringLiteral("qml_check"), QStringLiteral("secret")));
                CHECK(a3.loadSampleCustomers());
                a3.setBusinessDate(QStringLiteral("2026-12-16"));
                CHECK(a3.runToCompletion());
                CHECK(a3.saveSimulationResult());
                const QVariantList recs = a3.savedRecordsList();
                CHECK(recs.size() >= 2);
                if (recs.size() >= 2) {
                    QMetaObject::invokeMethod(a3View, "openEditRecordDialog",
                                              Q_ARG(QVariant, recs[0]));
                    if (auto* nameField =
                            win->findChild<QObject*>(QStringLiteral("editNameField"))) {
                        CHECK(nameField->property("text").toString() == QStringLiteral("陈晓"));
                        nameField->setProperty("text", QStringLiteral("临时改名"));
                    }
                    if (auto* typeSeg = win->findChild<QObject*>(QStringLiteral("editTypeSeg"))) {
                        CHECK(typeSeg->property("currentIndex").toInt() == 0);
                        typeSeg->setProperty("currentIndex", 1);
                    }
                    if (auto* dlg = win->findChild<QObject*>(QStringLiteral("editRecordDialog"))) {
                        QMetaObject::invokeMethod(dlg, "close");
                    }
                    QMetaObject::invokeMethod(a3View, "openEditRecordDialog",
                                              Q_ARG(QVariant, recs[1]));
                    if (auto* nameField =
                            win->findChild<QObject*>(QStringLiteral("editNameField"))) {
                        CHECK(nameField->property("text").toString() == QStringLiteral("王宁"));
                    }
                    if (auto* typeSeg = win->findChild<QObject*>(QStringLiteral("editTypeSeg"))) {
                        CHECK(typeSeg->property("currentIndex").toInt() == 1);
                    }
                    if (auto* endSpin = win->findChild<QObject*>(QStringLiteral("editEndSpin"))) {
                        CHECK(endSpin->property("value").toInt() == 16);
                    }
                    if (auto* dlg = win->findChild<QObject*>(QStringLiteral("editRecordDialog"))) {
                        QMetaObject::invokeMethod(dlg, "close");
                    }
                }
                a3.logout();
            }
        }
    }

    // 若外部指定了抓图目录，则输出首屏与切页截图供人工视觉复检。
    const QString captureDir = qEnvironmentVariable("STUDIO_CAPTURE_DIR");
    if (!captureDir.isEmpty() && !engine.rootObjects().isEmpty()) {
        QDir().mkpath(captureDir);
        if (auto* win = qobject_cast<QQuickWindow*>(engine.rootObjects().first())) {
            if (qEnvironmentVariableIsSet("STUDIO_SMALL_SCREEN")) {
                win->resize(1152, 648);
            } else {
                win->resize(1380, 860);
            }
            auto pumpAndGrab = [&](const QString& fileName) {
                for (int i = 0; i < 8; ++i) {
                    QCoreApplication::processEvents(QEventLoop::AllEvents, 30);
                    QThread::msleep(25);
                }
                const QImage img = win->grabWindow();
                if (!img.isNull()) {
                    img.save(QDir(captureDir).filePath(fileName));
                }
            };
            pumpAndGrab(QStringLiteral("01_home_hero.png"));

            // 打开灯箱大图截屏，再关闭后向下滚动到「组员分工」2×2 网格截屏
            if (auto* overview = win->findChild<QObject*>(QStringLiteral("overviewPage"))) {
                const QVariant slides = overview->property("gallerySlides");
                win->setProperty("lightboxSlides", slides);
                win->setProperty("lightboxIndex", 2);
                if (auto* lb = win->findChild<QObject*>(QStringLiteral("lightboxDialog"))) {
                    QMetaObject::invokeMethod(lb, "open");
                    pumpAndGrab(QStringLiteral("02_home_lightbox_3.png"));
                    win->setProperty("lightboxIndex", 3);
                    pumpAndGrab(QStringLiteral("02_home_lightbox_4.png"));
                    QMetaObject::invokeMethod(lb, "close");
                }
                // 打开设计文档阅读器截屏验证全局架构图与技术栈表格渲染
                win->setProperty(
                    "readerTitle",
                    QStringLiteral("项目全局系统架构图与技术栈总览（docs/ARCHITECTURE.md）"));
                win->setProperty("readerPath", QStringLiteral("docs/ARCHITECTURE.md"));
                win->setProperty("readerContent",
                                 info.readLocalDocHtml(QStringLiteral("docs/ARCHITECTURE.md")));
                if (auto* dr = win->findChild<QObject*>(QStringLiteral("docReaderDialog"))) {
                    QMetaObject::invokeMethod(dr, "open");
                    pumpAndGrab(QStringLiteral("05_doc_reader_arch.png"));
                    QMetaObject::invokeMethod(dr, "close");
                }
                if (QObject* flick = overview->property("contentItem").value<QObject*>()) {
                    flick->setProperty("contentY", 670.0);
                    pumpAndGrab(QStringLiteral("03_home_division_a3.png"));
                    overview->setProperty("divisionTab", 1);
                    pumpAndGrab(QStringLiteral("04_home_division_b5.png"));
                }
            }

            // 切到 A3 依次抓取：未登录门禁、客户录入、营业厅实时模拟、记录与统计、个人账号
            win->setProperty("currentSection", 1);
            pumpAndGrab(QStringLiteral("06_a3_auth_gate.png"));

            a3.registerUser(QStringLiteral("demo"), QStringLiteral("secret"),
                            QStringLiteral("secret"));
            a3.login(QStringLiteral("demo"), QStringLiteral("secret"));
            a3.updateDisplayName(QStringLiteral("演示操作员"));
            a3.loadSampleCustomers();
            a3.setBusinessDate(QStringLiteral("2026-12-18"));

            if (auto* a3View = win->findChild<QObject*>(QStringLiteral("a3View"))) {
                a3View->setProperty("currentSubTab", 0);
                pumpAndGrab(QStringLiteral("07_a3_customers.png"));

                a3View->setProperty("currentSubTab", 1);
                for (int step = 0; step < 6; ++step) {
                    a3.stepSimulation();
                }
                pumpAndGrab(QStringLiteral("08_a3_waiting.png"));
                a3.runToCompletion();
                pumpAndGrab(QStringLiteral("08_a3_simulation.png"));

                a3.saveSimulationResult();
                a3.searchTicket(QStringLiteral("005"));
                a3View->setProperty("currentSubTab", 2);
                pumpAndGrab(QStringLiteral("09_a3_records.png"));

                a3View->setProperty("currentSubTab", 3);
                pumpAndGrab(QStringLiteral("10_a3_account.png"));
            }

            // 切到 B5 依次抓取：矩阵与最优解高亮、状态空间树回放、性能对比空态与完成态
            b5.loadSampleMatrix();
            b5.setSolveMode(2);
            b5.startSolve();
            waitUntil([&b5]() { return !b5.solving(); });
            win->setProperty("currentSection", 2);
            if (auto* b5View = win->findChild<QObject*>(QStringLiteral("b5View"))) {
                b5View->setProperty("currentSubTab", 0);
                pumpAndGrab(QStringLiteral("11_b5_matrix.png"));

                b5View->setProperty("currentSubTab", 1);
                pumpAndGrab(QStringLiteral("12_b5_tree.png"));
                b5.seekNextPrune();
                b5.seekNextPrune();
                b5.seekNextPrune();
                b5.seekNextPrune();
                b5.seekNextPrune();
                pumpAndGrab(QStringLiteral("12_b5_prune.png"));

                b5View->setProperty("currentSubTab", 2);
                pumpAndGrab(QStringLiteral("13_b5_benchmark_empty.png"));

                b5.setBenchmarkRepetitions(2);
                b5.startBenchmark();
                waitUntil([&b5]() { return !b5.benchmarkRunning(); });
                pumpAndGrab(QStringLiteral("14_b5_benchmark_done.png"));
            }
        }
    }
}

} // namespace

int main(int argc, char* argv[]) {
    QGuiApplication app(argc, argv);
    // Windows 的离屏插件可能读不到系统字体。仅抓图时显式加载本机字体。
#ifdef Q_OS_WIN
    if (qEnvironmentVariableIsSet("STUDIO_CAPTURE_DIR")) {
        for (const auto* name : {"msyh.ttc", "msyhbd.ttc", "simsun.ttc", "seguisym.ttf"}) {
            QFontDatabase::addApplicationFont(qEnvironmentVariable("WINDIR") +
                                              QStringLiteral("/Fonts/") + QString::fromLatin1(name));
        }
    }
#endif
    QTemporaryDir tempDir;
    CHECK(tempDir.isValid());

    if (tempDir.isValid()) {
        testA3ControllerEndToEnd(tempDir);
    }
    testB5ControllerEndToEnd();
    if (tempDir.isValid()) {
        testQmlEngineLoadsMainWithoutErrors(tempDir);
    }

    if (g_failures == 0) {
        std::cout << "A3-B5 Studio 控制器与 QML 加载集成自测全部通过。\n";
        return EXIT_SUCCESS;
    }
    std::cout << g_failures << " CHECK(S) FAILED\n";
    return EXIT_FAILURE;
}
