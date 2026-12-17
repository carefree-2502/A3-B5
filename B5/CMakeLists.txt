cmake_minimum_required(VERSION 3.16)
project(B5Assignment LANGUAGES CXX)

set(CMAKE_CXX_STANDARD 17)
set(CMAKE_CXX_STANDARD_REQUIRED ON)
set(CMAKE_CXX_EXTENSIONS OFF)

# 测试代码按仓库根目录相对路径读取 B5/data 样例，统一以仓库根目录作为 CTest 工作目录
get_filename_component(B5_REPO_ROOT "${CMAKE_CURRENT_SOURCE_DIR}/.." ABSOLUTE)

add_library(b5_compile_options INTERFACE)
target_include_directories(b5_compile_options INTERFACE ${CMAKE_CURRENT_SOURCE_DIR})
target_compile_options(b5_compile_options INTERFACE
    $<$<CXX_COMPILER_ID:MSVC>:/W4 /utf-8>
    $<$<NOT:$<CXX_COMPILER_ID:MSVC>>:-Wall -Wextra -Wpedantic>
)

# 纯 C++17 核心库：矩阵读入、状态空间求解与结果输出，不依赖 Qt
add_library(b5_core STATIC
    model/assignment_result.hpp
    model/cost_matrix.hpp
    input/cost_input.cpp
    input/cost_input.hpp
    solver/assignment_solver.cpp
    solver/assignment_solver.hpp
    output/assignment_output.cpp
    output/assignment_output.hpp
)
target_link_libraries(b5_core PUBLIC b5_compile_options)

add_executable(b5_assignment app/main.cpp)
target_link_libraries(b5_assignment PRIVATE b5_core)

enable_testing()

add_executable(test_b5_assignment tests/test_b5_assignment.cpp)
target_link_libraries(test_b5_assignment PRIVATE b5_core)
add_test(NAME B5AssignmentTests COMMAND test_b5_assignment)
set_tests_properties(B5AssignmentTests PROPERTIES WORKING_DIRECTORY "${B5_REPO_ROOT}")

# 成员 2：求解控制接口、取消检查与可解释搜索事件回归（纯 C++17，不依赖 Qt）
add_executable(test_member2_solver_control tests/test_member2_solver_control.cpp)
target_link_libraries(test_member2_solver_control PRIVATE b5_core)
add_test(NAME B5Member2SolverControlTests COMMAND test_member2_solver_control)
set_tests_properties(B5Member2SolverControlTests PROPERTIES WORKING_DIRECTORY "${B5_REPO_ROOT}")

# Qt 页面库：页面源码合入后自动纳入构建与 CTest，避免界面代码游离在 CI 之外
set(B5_UI_SOURCES
    ui/cost_input_page.cpp
    ui/cost_input_page.hpp
    ui/page_style.hpp
    ui/result_page.cpp
    ui/result_page.hpp
    ui/search_panel.cpp
    ui/search_panel.hpp
)
if(EXISTS "${CMAKE_CURRENT_SOURCE_DIR}/ui/cost_input_page.cpp")
    set(CMAKE_AUTOMOC ON)
    find_package(Qt6 REQUIRED COMPONENTS Widgets)

    add_library(b5_qt_components STATIC ${B5_UI_SOURCES})
    target_link_libraries(b5_qt_components PUBLIC b5_core Qt6::Widgets)

    add_executable(test_member1_pages tests/test_member1_pages.cpp)
    target_link_libraries(test_member1_pages PRIVATE b5_qt_components)
    add_test(NAME B5PagesTests COMMAND test_member1_pages)
    set_tests_properties(B5PagesTests PROPERTIES
        WORKING_DIRECTORY "${B5_REPO_ROOT}"
        ENVIRONMENT "QT_QPA_PLATFORM=offscreen"
    )

    # 成员 2：搜索面板逐步播放、暂停、继续与取消信号转发测试（offscreen）
    add_executable(test_member2_search_panel tests/test_member2_search_panel.cpp)
    target_link_libraries(test_member2_search_panel PRIVATE b5_qt_components)
    add_test(NAME B5SearchPanelTests COMMAND test_member2_search_panel)
    set_tests_properties(B5SearchPanelTests PROPERTIES
        WORKING_DIRECTORY "${B5_REPO_ROOT}"
        ENVIRONMENT "QT_QPA_PLATFORM=offscreen"
    )
endif()
