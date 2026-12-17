cmake_minimum_required(VERSION 3.16)
project(A3BankSimulation LANGUAGES CXX)

set(CMAKE_CXX_STANDARD 17)
set(CMAKE_CXX_STANDARD_REQUIRED ON)
set(CMAKE_CXX_EXTENSIONS OFF)

# 测试代码按仓库根目录相对路径读取 A3/data 样例，统一以仓库根目录作为 CTest 工作目录
get_filename_component(A3_REPO_ROOT "${CMAKE_CURRENT_SOURCE_DIR}/.." ABSOLUTE)

# 自动处理 Qt 的信号槽（MOC）和 .ui 界面文件（UIC）
set(CMAKE_AUTOMOC ON)
set(CMAKE_AUTOUIC ON)

# 查找 Qt6 的界面、数据库与网络模块
find_package(Qt6 REQUIRED COMPONENTS Widgets Sql Network)

add_library(a3_compile_options INTERFACE)
target_include_directories(a3_compile_options INTERFACE
    ${CMAKE_CURRENT_SOURCE_DIR}
    ${CMAKE_CURRENT_SOURCE_DIR}/model
)
target_compile_options(a3_compile_options INTERFACE
    $<$<CXX_COMPILER_ID:MSVC>:/W4 /utf-8>
    $<$<NOT:$<CXX_COMPILER_ID:MSVC>>:-Wall -Wextra -Wpedantic>
)

add_library(a3_core STATIC
    input/customer_input.cpp
    input/customer_input.hpp
    model/member2_waiting_queue.cpp
    model/member2_waiting_queue.hpp
    model/customer.hpp
    model/record.hpp
    model/window.hpp
    model/event_list.cpp
    model/event_list.hpp
    simulation/bank_simulation.cpp
    simulation/bank_simulation.hpp
    statistics/daily_statistics.cpp
    statistics/daily_statistics.hpp
)
target_link_libraries(a3_core PUBLIC a3_compile_options)

# Qt 组件库
add_library(a3_qt_components STATIC
    account/account_store.cpp
    account/account_store.hpp
    account/account_flow.cpp
    account/account_flow.hpp
    ui/member2_waiting_queue_panel.cpp
    ui/member2_waiting_queue_panel.hpp
    ui/bank_simulation_page.cpp
    ui/bank_simulation_page.hpp
    records/database.cpp
    records/database.hpp
    records/customer_records.cpp
    records/customer_records.hpp
    ui/account_page.cpp
    ui/account_page.hpp
    ui/customer_input_page.cpp
    ui/customer_input_page.hpp
    ui/member1_style.hpp
    ui/records_statistics_page.cpp
    ui/records_statistics_page.hpp
    ui/main_window.cpp
    ui/main_window.hpp
)
target_link_libraries(a3_qt_components
    PUBLIC
        a3_core
        Qt6::Widgets
        Qt6::Sql
        Qt6::Network
)

add_executable(a3_bank app/main.cpp)
target_link_libraries(a3_bank PRIVATE a3_qt_components)

enable_testing()

add_executable(test_member1_input tests/test_member1_input.cpp)
target_link_libraries(test_member1_input PRIVATE a3_core)
add_test(NAME Member1InputTests COMMAND test_member1_input)
set_tests_properties(Member1InputTests PROPERTIES WORKING_DIRECTORY "${A3_REPO_ROOT}")

add_executable(test_member1_account tests/test_member1_account.cpp)
target_link_libraries(test_member1_account PRIVATE a3_qt_components)
add_test(NAME Member1AccountTests COMMAND test_member1_account)

add_executable(member2_test_waiting_queue tests/member2_test_waiting_queue.cpp)
target_link_libraries(member2_test_waiting_queue PRIVATE a3_core)
add_test(NAME WaitingQueueTests COMMAND member2_test_waiting_queue)

add_executable(member3_test_simulation tests/member3_test_simulation.cpp)
target_link_libraries(member3_test_simulation PRIVATE a3_core)
add_test(NAME Member3SimulationTests COMMAND member3_test_simulation)

add_executable(test_member4_core tests/test_member4_core.cpp)
target_link_libraries(test_member4_core PRIVATE a3_core)
add_test(NAME Member4CoreTests COMMAND test_member4_core)

add_executable(test_records_db tests/test_records_db.cpp)
target_link_libraries(test_records_db PRIVATE a3_qt_components)
add_test(NAME RecordsDbTests COMMAND test_records_db)

add_executable(test_records_ui tests/test_records_ui.cpp)
target_link_libraries(test_records_ui PRIVATE a3_qt_components)
add_test(NAME RecordsUiTests COMMAND test_records_ui)
set_tests_properties(RecordsUiTests PROPERTIES ENVIRONMENT "QT_QPA_PLATFORM=offscreen")

# 成员 3 模拟页独立演示：单独展示模拟页，不参与 a3_bank 主程序链接
add_executable(member3_page_demo tests/member3_page_demo.cpp)
target_link_libraries(member3_page_demo PRIVATE a3_qt_components)
