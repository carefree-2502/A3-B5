cmake_minimum_required(VERSION 3.16)
project(A3B5Studio LANGUAGES CXX)

set(CMAKE_CXX_STANDARD 17)
set(CMAKE_CXX_STANDARD_REQUIRED ON)
set(CMAKE_CXX_EXTENSIONS OFF)
set(CMAKE_AUTOMOC ON)

get_filename_component(STUDIO_REPO_ROOT "${CMAKE_CURRENT_SOURCE_DIR}/.." ABSOLUTE)

find_package(Qt6 REQUIRED COMPONENTS Quick QuickControls2 QuickDialogs2 Sql Network)
find_package(Threads REQUIRED)
if(COMMAND qt_policy)
    qt_policy(SET QTP0001 NEW)
    qt_policy(SET QTP0004 NEW)
endif()

add_library(studio_compile_options INTERFACE)
target_compile_options(studio_compile_options INTERFACE
    $<$<CXX_COMPILER_ID:MSVC>:/W4 /utf-8>
    $<$<NOT:$<CXX_COMPILER_ID:MSVC>>:-Wall -Wextra -Wpedantic>
)

# 直接复用 A3 现有纯 C++17 核心与数据库/账号层源码。
# 这里只把已有的银行模块编译成库。录入、队列、模拟、保存和统计都沿用独立工程的代码，界面不再算第二遍。
add_library(studio_a3_backend STATIC
    "${STUDIO_REPO_ROOT}/A3/input/customer_input.cpp"
    "${STUDIO_REPO_ROOT}/A3/model/member2_waiting_queue.cpp"
    "${STUDIO_REPO_ROOT}/A3/model/event_list.cpp"
    "${STUDIO_REPO_ROOT}/A3/simulation/bank_simulation.cpp"
    "${STUDIO_REPO_ROOT}/A3/statistics/daily_statistics.cpp"
    "${STUDIO_REPO_ROOT}/A3/records/database.cpp"
    "${STUDIO_REPO_ROOT}/A3/records/customer_records.cpp"
    "${STUDIO_REPO_ROOT}/A3/account/account_store.cpp"
)
target_include_directories(studio_a3_backend PUBLIC
    "${STUDIO_REPO_ROOT}/A3"
    "${STUDIO_REPO_ROOT}/A3/model"
)
target_link_libraries(studio_a3_backend PUBLIC studio_compile_options Qt6::Sql Qt6::Network)

# 直接复用 B5 现有纯 C++17 求解器、输入校验与性能对比核心。
# 工作台把独立工程中的求解器、输入和性能模块直接编入同一个静态库。
# 表格和按钮可以各有一套，求解规则只维护一份。比较两个程序时先确认输入和策略相同。
add_library(studio_b5_backend STATIC
    "${STUDIO_REPO_ROOT}/B5/input/cost_input.cpp"
    "${STUDIO_REPO_ROOT}/B5/solver/assignment_solver.cpp"
    "${STUDIO_REPO_ROOT}/B5/model/performance.cpp"
    "${STUDIO_REPO_ROOT}/B5/output/assignment_output.cpp"
)
target_include_directories(studio_b5_backend PUBLIC
    "${STUDIO_REPO_ROOT}/B5"
)
target_link_libraries(studio_b5_backend PUBLIC studio_compile_options)

# 工作台 C++ 控制器与 QPainter 矢量画布库
add_library(studio_controllers STATIC
    src/input_path.hpp
    src/a3_controller.hpp
    src/a3_controller.cpp
    src/a3_gantt_canvas.hpp
    src/a3_gantt_canvas.cpp
    src/b5_controller.hpp
    src/b5_controller.cpp
    src/b5_tree_canvas.hpp
    src/b5_tree_canvas.cpp
    src/b5_chart_canvas.hpp
    src/b5_chart_canvas.cpp
    src/editorial_visuals.hpp
    src/editorial_visuals.cpp
    src/studio_info_controller.hpp
    src/studio_info_controller.cpp
)
target_include_directories(studio_controllers PUBLIC
    "${CMAKE_CURRENT_SOURCE_DIR}/src"
)
target_link_libraries(studio_controllers PUBLIC
    studio_a3_backend
    studio_b5_backend
    Qt6::Quick
    Qt6::QuickControls2
    Qt6::QuickDialogs2
    Threads::Threads
)

# 将 QML 视图与编辑配图作为独立静态 QML 模块，同时供主程序与 CTest 离屏加载校验复用。
set_source_files_properties(qml/Theme.qml PROPERTIES QT_QML_SINGLETON_TYPE TRUE)

qt_add_library(studio_qml_module STATIC)
qt_add_qml_module(studio_qml_module
    URI Studio
    VERSION 1.0
    OUTPUT_DIRECTORY "${CMAKE_CURRENT_BINARY_DIR}/Studio"
    QML_FILES
        qml/Theme.qml
        qml/StudioButton.qml
        qml/StudioField.qml
        qml/StudioComboBox.qml
        qml/StudioSpinBox.qml
        qml/StudioSegmentedControl.qml
        qml/KpiCard.qml
        qml/OverviewPage.qml
        qml/A3View.qml
        qml/B5View.qml
        qml/Main.qml
    RESOURCES
        assets/slide_01_queue_ds.jpg
        assets/slide_02_search_tree.jpg
        assets/slide_03_bank_account.jpg
        assets/slide_04_dev_workflow.jpg
        assets/a3_auth_editorial.jpg
        assets/a3_account_editorial.jpg
        assets/b5_algorithm_vignette.jpg
)
target_link_libraries(studio_qml_module PUBLIC studio_controllers)

# 统一双模块 Qt Quick 工作台可执行程序
qt_add_executable(a3_b5_studio src/main.cpp)
target_link_libraries(a3_b5_studio PRIVATE studio_qml_module studio_qml_moduleplugin)

# 构建时同步复制 A3 与 B5 的固定样例数据到运行目录旁
add_custom_command(TARGET a3_b5_studio POST_BUILD
    COMMAND ${CMAKE_COMMAND} -E make_directory "$<TARGET_FILE_DIR:a3_b5_studio>/data"
    COMMAND ${CMAKE_COMMAND} -E copy_if_different
        "${STUDIO_REPO_ROOT}/A3/data/customers.csv"
        "$<TARGET_FILE_DIR:a3_b5_studio>/data/customers.csv"
    COMMAND ${CMAKE_COMMAND} -E copy_if_different
        "${STUDIO_REPO_ROOT}/B5/data/assignment.txt"
        "$<TARGET_FILE_DIR:a3_b5_studio>/data/assignment.txt"
)

enable_testing()

add_executable(test_studio_controllers tests/test_studio_controllers.cpp)
target_link_libraries(test_studio_controllers PRIVATE studio_qml_module studio_qml_moduleplugin)
add_test(NAME StudioControllersTests COMMAND test_studio_controllers)
set_tests_properties(StudioControllersTests PROPERTIES
    WORKING_DIRECTORY "${STUDIO_REPO_ROOT}"
    ENVIRONMENT "QT_QPA_PLATFORM=offscreen;QT_QUICK_BACKEND=software"
)
