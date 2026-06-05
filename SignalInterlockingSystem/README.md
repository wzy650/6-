# 轨道交通信号机联锁控制仿真系统

## 项目定位

针对 **铁路信号/嵌入式软件工程师** 岗位的练手项目，覆盖岗位描述中要求的每一个关键技术点。

## 技术栈覆盖

| 岗位要求 | 本项目对应模块 | 关键技术点 |
|---------|--------------|-----------|
| **熟练使用C指针** | `common/src/signal_unit.c` | 函数指针二维表、二级指针链表、void* 扩展、指针算术序列化 |
| **C++优先** | 可选：将 `tcp_server.c` 改写为 C++ 类 | 类封装、继承、STL 替换手写链表 |
| **VxWorks/嵌入式Linux/QNX** | `engine/src/interlocking_core.c` | 定时器驱动轮循、状态机、平台抽象层（函数指针） |
| **VS2015 Windows C开发** | `server/win32_ui/main_dialog.c` | Win32 SDK、GDI 绘图、消息循环 |
| **C/S架构** | `server/ + client/` | TCP Socket、select 多路复用、自定义协议 |
| **辅助工具开发** | `tools/` | 日志分析、交通流模拟 |
| **铁路信号背景** | 整体 | 联锁逻辑、进路互斥、Fail-safe |
| **文档编写** | `docs/` + 代码注释 | 需求/概要/详细设计文档 |

## 目录结构

```
SignalInterlockingSystem/
├── common/           # 公共模块（纯C，全平台可编译）
│   ├── include/      # signal_unit.h, route_table.h, protocol.h, logger.h
│   └── src/          # 实现文件（指针操作密集区）
├── engine/           # 联锁逻辑引擎（可移植到嵌入式平台）
│   ├── include/      # interlocking_core.h, safety_check.h
│   ├── src/          # 核心逻辑实现
│   └── test/         # 单元测试（无框架，纯assert）
├── server/           # 服务端（C/S架构 Server，VS2015）
│   ├── include/      # tcp_server.h, monitor.h
│   ├── src/          # TCP服务端、监控调度
│   └── win32_ui/     # Win32 监控界面
├── client/           # 客户端（模拟下位机，可编译运行于Linux/QNX）
│   ├── include/      # tcp_client.h, signal_controller.h
│   ├── src/          # TCP客户端、控制器逻辑
│   └── config/       # 联锁表配置文件
└── tools/            # 辅助工具
    ├── log_analyzer/ # 日志统计分析
    └── traffic_simulator/ # 交通流自动模拟
```

## 快速开始

### 方式一：CMake 构建（推荐）

```bash
mkdir build && cd build
cmake ..
make -j4

# 运行测试
ctest

# 启动服务端
./server/server

# 新终端：启动客户端
./client/client
```

### 方式二：VS2015 构建

1. 安装 CMake，运行 `cmake .. -G "Visual Studio 14 2015"`
2. 打开 `build/SignalInterlockingSystem.sln`
3. 右键 `server` → 设为启动项目 → Ctrl+F5 运行

### 方式三：GCC 命令行

```bash
# 编译服务端
gcc -o server server/src/*.c engine/src/*.c common/src/*.c \
    -Icommon/include -Iengine/include -Iserver/include -lpthread

# 编译客户端
gcc -o client client/src/*.c common/src/*.c \
    -Icommon/include -Iclient/include -lpthread
```

## 学习路线

```
Phase 1 — C指针基础 (1-2周)
  深入阅读: common/src/signal_unit.c
  练习: 函数指针、链表操作、二级指针

Phase 2 — 状态机与联锁逻辑 (1-2周)
  深入阅读: engine/src/interlocking_core.c
  练习: 添加新的信号机状态、扩展状态转移表

Phase 3 — C/S通信 (1-2周)
  深入阅读: server/src/tcp_server.c + protocol.c
  练习: 增加新的消息类型、实现文件传输

Phase 4 — Win32界面 (1周)
  深入阅读: server/win32_ui/main_dialog.c
  练习: 添加实时曲线、信号机拖拽

Phase 5 — 辅助工具 (1周)
  深入阅读: tools/log_analyzer + traffic_sim
  练习: 添加图形化日志浏览、场景录制回放

Phase 6 — C++改写 (1周，可选加分)
  将通信层或界面层用 C++ 重写
  练习: 类封装、RAII、STL容器
```

## 设计原则

- **Fail-safe**: 所有默认值取最安全状态
- **高内聚低耦合**: engine 模块无平台依赖
- **防御式编程**: 所有函数做 NULL 检查
- **自文档化**: 详细的中文注释解释每个知识点
