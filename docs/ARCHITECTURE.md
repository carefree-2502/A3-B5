# A3-B5 全局系统架构与技术栈

本文档说明 **A3 银行业务模拟**、**B5 最佳任务分配** 与 **A3-B5 Studio 统一工作台** 的全局架构拓扑、模块复用边界及技术栈选型。

按页面找负责人和源码入口，见[四人分工与源码导航](TEAM.md)。同一业务的 Studio 页面和独立版页面分别位于 `studio/qml/` 与 `A3/ui/`、`B5/ui/`，两套页面复用下文列出的 C++ 业务模块。

## 1. 全局系统架构图

![A3-B5 全局系统架构图](architecture_diagram.png)

## 2. 技术栈总览

| 分层 | 核心技术 / 工具 | 对应模块与路径 | 选型职责与关键约束 |
| --- | --- | --- | --- |
| 核心语言与标准 | `C++17`（`-Wall -Wextra -Wpedantic` / `/W4 /utf-8`） | 全仓核心代码 | 零编译器扩展；核心算法、并发调度、数据库事务与矢量绘图均在 C++17 中实现 |
| A3 数据结构与引擎 | 手写单链表（禁 STL 队列/有序容器） | `A3/model/`、`A3/simulation/` | `WaitingQueue`（双单链表发号）与 `EventList`（有序离散事件链）按课程红线手写节点与指针 |
| A3 鉴权与持久化 | `Qt6::Sql`（SQLite）、`Qt6::Network`（PBKDF2-HMAC-SHA256） | `A3/account/`、`A3/records/` | `600,000` 次迭代加独立随机盐；同日覆盖保存采用单事务先删后写，失败自动回滚 |
| A3 录入与统计 | 纯 C++17 校验与统计引擎 | `A3/input/`、`A3/statistics/` | 校验到达时间 `0–719`、业务时长 `1–5` / `1–15`；独立验算分类人数与平均逗留时间 |
| B5 存储与算法 | C++ STL（`std::vector`、`std::priority_queue`、`std::thread`、`std::atomic`） | `B5/model/`、`B5/solver/`、`B5/input/` | 单块一维 `std::vector<int>` 行主序映射二维矩阵；支持朴素 DFS、上界剪枝、动态列最小分支限界与 Best-First A* |
| 统一工作台前端 | `Qt 6.12 Quick`（QML + `QuickControls2` `Basic` + `QuickDialogs2`） | `studio/qml/` | 声明式暖纸编辑布局、轮播灯箱与交互动效，仅做状态绑定与槽调用，不承载业务算法 |
| 矢量可视化画布 | `QQuickPaintedItem` + `QPainter`（纯 C++17） | `studio/src/*_canvas.*` | `A3GanttCanvas` 实时甘特轴、`B5TreeCanvas` 可缩放拖拽剪枝树、`B5ChartCanvas` 线性/对数双栏对比图 |
| 内置文档渲染 | `QTextDocument`（`MarkdownDialectGitHub`） | `studio/src/studio_info_controller.*` | 本地解析 GFM 表格、代码块、图片与相对文档链接，支持离线图文阅读 |
| 独立交付端 | `Qt6::Widgets`（`A3`、`b5_gui`）+ 纯 C++17 CLI（`b5_assignment`） | `A3/ui/`、`B5/ui/`、`B5/app/` | 完整保留队友原实现与 CLI 基准工具，与 `studio/` 非侵入式并行共存 |
| 构建与测试 | `CMake >= 3.16`、`Ninja` / MinGW GCC 15 / MSVC、`CTest` | `A3/CMakeLists.txt`、`B5/CMakeLists.txt`、`studio/CMakeLists.txt` | 7 组纯 C++17 独立单测 + 14 组 Qt `CTest` 离屏回归（A3 7 + B5 6 + Studio 1） |
| 质量门禁与 CI/CD | Python 3 标准库、`clang-format`、`GitHub Actions`、`windeployqt` | `tools/gates/`、`tools/ci/`、`.github/workflows/` | 自动校验 UTF-8 无 BOM、LF、简体中文注释、A3 手写数据结构红线；Ubuntu/Windows 双平台 CI 与 Release 打包 |

## 3. 核心架构边界与数据流

| 边界维度 | 设计约定 | 工程收益 |
| --- | --- | --- |
| 非侵入静态库复用 | `studio/CMakeLists.txt` 直接将 `A3/` 与 `B5/` 核心源码编为 `studio_a3_backend` 与 `studio_b5_backend` | 零代码复制、零修改队友 UI 与公共头文件，保证双端算法与验算口径 100% 一致 |
| 跨线程求解隔离 | `B5Controller` 在拷贝出的 `CostMatrix` 快照上启动后台 `std::thread`，通过 `std::atomic<bool>` 节点级取消并通过 `Qt::QueuedConnection` 回传 UI | 大规模搜索与四策略对比不阻塞主线程渲染，编辑矩阵即同步清理旧结果与回放 |
| 事务与校验分层 | A3 数据校验下沉至纯 C++17 `validateCustomer` / `validateCompletedRecord`，SQLite 同日写入封装在 `replaceRecordsForDate` 单事务内 | GUI、工作台与单元测试共用同一套校验与回滚保障，避免出现半写入脏数据 |
| 跨模块公共契约 | `A3/model/*.hpp` 与 `B5/model/*.hpp` 作为唯一数据结构定义源 | 四人并行开发互不阻塞，降低合入冲突与接口漂移风险 |

## 4. 仓库目录拓扑

| 路径 | 定位 | 交付产物 |
| --- | --- | --- |
| `A3/` | 银行业务模拟（录入、手写队列/事件链、模拟、SQLite 记录、统计、Widgets 界面与 7 组单测） | `A3` 桌面端 |
| `B5/` | 最佳任务分配（一维矩阵、四策略求解器、受控事件流、性能对比、CLI、Widgets 界面与 6 组单测） | `b5_assignment` CLI、`b5_gui` 桌面端 |
| `studio/` | 统一双模块 Qt Quick 工作台（QML 视图、C++17 控制器、矢量画布、内置文档阅读器与集成自测） | `a3_b5_studio` 工作台 |
| `docs/` | 全局系统架构图与技术栈设计文档 | `ARCHITECTURE.md`、`architecture_diagram.png` |
| `tools/` | 代码风格/红线门禁脚本与本地 C++ 双模式构建验证脚本 | `style_gate.py`、`run_cpp_checks.py` |
| `.github/workflows/` | Ubuntu / Windows 双平台 CI 与 Release 便携包发布流水线 | `ci.yml`、`release.yml` |
