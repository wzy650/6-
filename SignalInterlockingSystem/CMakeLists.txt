# ============================================================
# 轨道交通联锁控制仿真系统 — 顶层 CMakeLists.txt
# ============================================================
#
# 支持 VS2015 和 GCC/Clang 双平台编译
#
# VS2015 构建步骤:
#   1. 安装 CMake ≥ 3.10
#   2. 在 VS2015 开发者命令行中:
#      mkdir build && cd build
#      cmake .. -G "Visual Studio 14 2015"
#      cmake --build . --config Debug
#
# Linux/QNX 构建:
#   mkdir build && cd build
#   cmake ..
#   make -j4
#
# 交叉编译（Windows→QNX）:
#   需要 QNX SDK 的 toolchain 文件
#   cmake .. -DCMAKE_TOOLCHAIN_FILE=/path/to/qnx-toolchain.cmake
# ============================================================

cmake_minimum_required(VERSION 3.10)
project(SignalInterlockingSystem C)

set(CMAKE_C_STANDARD 11)
set(CMAKE_C_STANDARD_REQUIRED ON)

# ======================== 公共库 ========================

add_library(common STATIC
    common/src/signal_unit.c
    common/src/route_table.c
    common/src/protocol.c
    common/src/logger.c
)
target_include_directories(common PUBLIC
    common/include
)

# ======================== 联锁引擎 ========================

add_library(engine STATIC
    engine/src/interlocking_core.c
    engine/src/safety_check.c
)
target_include_directories(engine PUBLIC
    engine/include
)
target_link_libraries(engine PUBLIC common)

# ======================== 引擎测试 ========================

add_executable(test_interlocking
    engine/test/test_interlocking.c
)
target_include_directories(test_interlocking PRIVATE
    common/include
    engine/include
)
target_link_libraries(test_interlocking PRIVATE engine common)

# ======================== 服务端 ========================

add_executable(server
    server/src/tcp_server.c
    server/src/monitor.c
    server/src/main_server.c
)
target_include_directories(server PRIVATE
    common/include
    engine/include
    server/include
)
target_link_libraries(server PRIVATE engine common)

if(WIN32)
    target_link_libraries(server PRIVATE ws2_32)
endif()

# ======================== 客户端 ========================

add_executable(client
    client/src/tcp_client.c
    client/src/signal_controller.c
    client/src/main_client.c
)
target_include_directories(client PRIVATE
    common/include
    client/include
)
target_link_libraries(client PRIVATE common)

if(WIN32)
    target_link_libraries(client PRIVATE ws2_32)
endif()

# ======================== 辅助工具 ========================

add_executable(log_analyzer
    tools/log_analyzer/src/log_analyzer.c
)

add_executable(traffic_simulator
    tools/traffic_simulator/src/traffic_sim.c
    client/src/tcp_client.c
    common/src/protocol.c
    common/src/logger.c
)
target_include_directories(traffic_simulator PRIVATE
    common/include
    client/include
)

if(WIN32)
    target_link_libraries(traffic_simulator PRIVATE ws2_32)
endif()

# ======================== 可选: Win32 UI ========================

if(WIN32)
    add_executable(monitor_ui WIN32
        server/win32_ui/main_dialog.c
    )
    target_include_directories(monitor_ui PRIVATE
        common/include
    )
    target_link_libraries(monitor_ui PRIVATE user32 gdi32)
endif()

# ======================== 测试 ========================

enable_testing()
add_test(NAME interlocking_test
    COMMAND test_interlocking
)
