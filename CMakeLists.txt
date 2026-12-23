cmake_minimum_required(VERSION 3.21)

project(campus_social_net LANGUAGES C CXX)

set(CMAKE_C_STANDARD 11)
set(CMAKE_C_STANDARD_REQUIRED ON)
set(CMAKE_C_EXTENSIONS OFF)

set(CMAKE_CXX_STANDARD 17)
set(CMAKE_CXX_STANDARD_REQUIRED ON)

option(SOCIAL_BUILD_GUI "构建 Qt 6 图形界面（可选；不开启也可完整构建纯 C 核心与测试）" ON)
option(SOCIAL_BUILD_TESTS "构建 L1 数据结构单元测试" ON)

if(MSVC)
    add_compile_options(/utf-8 /W4)
    add_compile_definitions(_CRT_SECURE_NO_WARNINGS)
else()
    add_compile_options(-Wall -Wextra -Wpedantic)
    if(MINGW)
        add_compile_definitions(__USE_MINGW_ANSI_STDIO=1)
    endif()
endif()

# ==============================================================================
# L1: 基础数据结构层（纯 C11，自研 ADT，零第三方依赖）
# ==============================================================================
add_library(ds_lib STATIC
    ds/hash_table.c
    ds/adj_list.c
    ds/queue.c
    ds/dsu.c
    ds/binary_heap.c
)
target_include_directories(ds_lib PUBLIC ${CMAKE_CURRENT_SOURCE_DIR}/ds)

# ==============================================================================
# L2: 核心业务与算法层（纯 C11，只依赖 ds_lib；对外仅暴露 include/social_api.h）
# ==============================================================================
add_library(social_core STATIC
    core/social_api.c
    core/social_store.c
    core/csv_io.c
    core/graph_query.c
    core/recommend.c
)
# PUBLIC 仅暴露 include/（契约边界），PRIVATE 才可见 core/ 与 ds/
target_include_directories(social_core
    PUBLIC  ${CMAKE_CURRENT_SOURCE_DIR}/include
    PRIVATE ${CMAKE_CURRENT_SOURCE_DIR}/core
)
target_link_libraries(social_core PRIVATE ds_lib)

# ==============================================================================
# L3: 无界面命令行 & 性能基准测试（纯 C11，不依赖 Qt）
# ==============================================================================
add_executable(social_cli app/social_cli.c)
target_link_libraries(social_cli PRIVATE social_core)

add_executable(social_bench app/social_bench.c app/bench_runner.c)
target_link_libraries(social_bench PRIVATE social_core)
if(UNIX)
    target_link_libraries(social_bench PRIVATE m)
endif()

# ==============================================================================
# L1 单元测试（CTest）
# ==============================================================================
if(SOCIAL_BUILD_TESTS)
    enable_testing()

    add_executable(test_ds_a tests/test_ds_a.c)
    target_link_libraries(test_ds_a PRIVATE ds_lib)
    add_test(NAME ds_member_a COMMAND test_ds_a)

    add_executable(test_store_a tests/test_store_a.c)
    target_link_libraries(test_store_a PRIVATE social_core)
    target_compile_definitions(test_store_a PRIVATE
        SOCIAL_DATA_DIR="${CMAKE_CURRENT_SOURCE_DIR}/data"
    )
    add_test(NAME store_member_a COMMAND test_store_a)

    add_executable(test_ds_b tests/test_ds_b.c)
    target_link_libraries(test_ds_b PRIVATE ds_lib)
    add_test(NAME ds_member_b COMMAND test_ds_b)

    add_executable(test_ds_c tests/test_ds_c.c)
    target_link_libraries(test_ds_c PRIVATE ds_lib)
    add_test(NAME ds_member_c COMMAND test_ds_c)

    add_executable(test_core_bc tests/test_core_bc.c)
    target_link_libraries(test_core_bc PRIVATE social_core)
    target_compile_definitions(test_core_bc PRIVATE
        SOCIAL_DATA_DIR="${CMAKE_CURRENT_SOURCE_DIR}/data"
    )
    add_test(NAME core_member_bc COMMAND test_core_bc)
endif()

# ==============================================================================
# L4: 图形界面层（Qt 6 Widgets / C++17，严格通过 include/social_api.h 解耦）
# 注意：social_gui 只链接 social_core，不可直接访问 ds/ 或 core/ 内部头文件
# ==============================================================================
if(SOCIAL_BUILD_GUI)
    find_package(Qt6 6.5 QUIET COMPONENTS Widgets)

    if(NOT Qt6_FOUND)
        message(STATUS
            "[social_gui] 未找到 Qt 6，本次仅构建纯 C 核心、CLI、Bench 与单元测试。"
            "如需构建 GUI，请加参数 -DCMAKE_PREFIX_PATH=C:/Qt/6.8.3/msvc2022_64")
    elseif(WIN32 AND CMAKE_CXX_COMPILER_ID STREQUAL "GNU" AND Qt6_DIR MATCHES "msvc")
        message(WARNING
            "[social_gui] 当前为 MinGW 工具链，但 Qt 为 MSVC 版本，本次跳过 GUI 构建。")
    else()
        qt_standard_project_setup()

        qt_add_executable(social_gui
            gui/main_gui.cpp
            gui/SocialGuards.h
            gui/MainWindow.h
            gui/MainWindow.cpp
            gui/GraphCanvas.h
            gui/GraphCanvas.cpp
            gui/DataPanel.h
            gui/DataPanel.cpp
            gui/AnalysisPanel.h
            gui/AnalysisPanel.cpp
            gui/RecommendPanel.h
            gui/RecommendPanel.cpp
        )
        target_link_libraries(social_gui PRIVATE social_core Qt6::Widgets)
        target_compile_definitions(social_gui PRIVATE
            SOCIAL_DATA_DIR="${CMAKE_CURRENT_SOURCE_DIR}/data"
        )
        set_target_properties(social_gui PROPERTIES WIN32_EXECUTABLE ON)
    endif()
endif()
