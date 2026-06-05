# CLAUDE.md

This file provides guidance to Claude Code (claude.ai/code) when working with code in this repository.

## 项目概述

轨道交通信号机联锁控制仿真系统 — 铁路信号/嵌入式软件工程师练手项目，覆盖 C/S 架构、联锁逻辑、状态机、自定义通信协议、Win32 UI 等关键技术点。纯 C（C11）编写，支持 Windows (VS2015) / Linux / QNX 多平台编译。

## 构建与运行

### CMake 构建（推荐，全平台）

```bash
mkdir build && cd build
cmake ..
make -j4
```

### VS2015 构建

```bash
cmake .. -G "Visual Studio 14 2015"
cmake --build . --config Debug
```

在 VS2015 中打开 `build/SignalInterlockingSystem.sln`，将 `server` 设为启动项目运行。

### GCC 命令行直编

```bash
# 服务端
gcc -o server server/src/*.c engine/src/*.c common/src/*.c \
    -Icommon/include -Iengine/include -Iserver/include -lpthread

# 客户端
gcc -o client client/src/*.c common/src/*.c \
    -Icommon/include -Iclient/include -lpthread
```

### 运行测试

```bash
# CMake + ctest
ctest

# 直接运行
./test_interlocking
```

### 运行系统

```bash
./server/server    # 启动服务端（端口 8888）
./client/client    # 新终端启动客户端
```

## 模块架构

```
common/          → 纯C公共库（全平台可编译）
  ├─ signal_unit   : 信号机数据结构、函数指针二维状态表、二级指针链表
  ├─ route_table   : 联锁进路表、文件解析
  ├─ protocol      : 自定义协议（定长包头+变长包体）、粘包/半包处理
  └─ logger        : 日志系统

engine/          → 联锁逻辑引擎（无平台依赖，可移植到嵌入式）
  ├─ interlocking_core : 进路建立/锁闭/解锁、区段占用、紧急停车、状态机主循环
  └─ safety_check : 安全一致性校验（检测异常信号机、敌对进路冲突）

server/          → C/S 服务端
  ├─ tcp_server   : select() I/O 多路复用、多客户端管理、回调机制
  ├─ monitor      : 监控调度、联锁引擎驱动
  └─ win32_ui/    : Win32 GDI 监控界面（仅 Windows）

client/          → C/S 客户端（模拟下位机信号控制器）
  ├─ tcp_client   : Socket 连接、收发
  ├─ signal_controller : 信号机控制逻辑
  └─ config/      : 联锁表配置文件 (route_table.txt)

tools/           → 辅助工具
  ├─ log_analyzer      : 日志统计分析
  └─ traffic_simulator : 交通流自动模拟（集成 tcp_client）
```

### 模块依赖关系

```
engine 依赖 common
server 依赖 engine + common（Windows 额外链接 ws2_32、user32、gdi32）
client 依赖 common（Windows 额外链接 ws2_32）
traffic_simulator 依赖 client（tcp_client）+ common
monitor_ui 仅依赖 common + 系统 GUI 库（仅 WIN32 编译）
test_interlocking 依赖 engine + common
```

## 关键设计模式

### 1. 函数指针二维状态表（signal_unit.h / interlocking_algorithm.md）

信号机用 `StateHandler state_table[SIG_COUNT][EVT_COUNT]` 二维数组，每个 `(当前状态, 事件)` 对映射到一个状态处理函数。`signal_send_event()` 查表调用，这是嵌入式实时系统驱动状态机的标准模式。状态转移路径：红灯 →（EVT_ROUTE_SET）→ 绿灯 →（EVT_TRAIN_OCCUPY）→ 红灯。EVT_EMERGENCY 从任何状态硬线强制转红灯。

### 2. 二级指针

三个经典场景：
- **修改链表头**：`signal_list_append(SignalUnit** head, ...)`、`signal_list_remove(SignalUnit** head, ...)` 通过二级指针避免对头节点特殊处理
- **输出数组**：`route_table_find_by_signal(..., const Route** result)` 返回指向进路的指针数组
- **释放链表**：`signal_list_destroy_all(SignalUnit** head)` 释放后将头指针置 NULL

### 3. 平台抽象层（platform.h）

通过 `#ifdef _WIN32` 条件编译统一 Socket API（Winsock2 vs POSIX）、sleep（Sleep vs usleep）、close（closesocket vs close）等平台差异。`SOCKET_INIT()` / `SOCKET_CLEANUP()` 宏在 POSIX 下展开为空。

### 4. 自定义通信协议（protocol.h）

`#pragma pack(1)` 取消内存对齐，包头 16 字节（Magic 0xAA55 + Version + MsgType + BodyLen + Checksum + Reserved），后接可变长包体。`protocol_parse()` 实现零拷贝解析，返回消耗字节数供粘包/半包处理。所有多字节字段使用网络字节序。

## 二进制文件安全

.gitignore 和 CMake 输出存放在 `build/` 目录。本项目为纯源码，不包含预编译的 .exe 或 .dll 文件。

## Fail-safe 原则

- 信号机初始化为 SIG_RED（最安全状态）
- 任何未处理的事件保持当前状态不变
- 紧急停车直接写入 SIG_RED，跳过状态机
- 建立进路前检查所有其他已激活进路的互斥关系
