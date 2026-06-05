/**
 * @file platform.h
 * @brief 平台抽象层 — 统一 Windows/Linux/QNX 的平台差异
 *
 * === 知识点：条件编译 ===
 * 使用 #ifdef _WIN32 / #else 分支处理不同平台的 API 差异。
 * 这是跨平台 C 开发的基本功。
 *
 * 封装内容：
 *   1. Socket API（Winsock vs POSIX）
 *   2. 网络字节序转换（htons/htonl）
 *   3. 线程/睡眠
 *   4. 动态库加载
 */

#ifndef PLATFORM_H
#define PLATFORM_H

#include <stdint.h>
#include <stddef.h>

/* ======================== Socket 抽象层 ======================== */

#ifdef _WIN32
    #include <winsock2.h>
    #include <windows.h>

    typedef SOCKET  socket_t;
    /* Windows 的 INVALID_SOCKET 是 unsigned，与 int 比较有符号警告 */
    #define INVALID_SOCKET_VAL ((socket_t)(~0))
    #define SOCKET_ERR         SOCKET_ERROR

    /* Winsock 初始化/清理 */
    #define SOCKET_INIT() do { \
        WSADATA __wsa; \
        WSAStartup(MAKEWORD(2,2), &__wsa); \
    } while(0)

    #define SOCKET_CLEANUP() WSACleanup()
    #define CLOSE_SOCKET(fd) closesocket(fd)
    #define GET_SOCKET_ERR() WSAGetLastError()

    /* Windows 没有 usleep，用 Sleep 替代 */
    #define SLEEP_MS(ms) Sleep(ms)

#else
    #include <sys/socket.h>
    #include <netinet/in.h>
    #include <arpa/inet.h>
    #include <unistd.h>
    #include <errno.h>

    typedef int     socket_t;
    #define INVALID_SOCKET_VAL (-1)
    #define SOCKET_ERR         (-1)

    #define SOCKET_INIT()      ((void)0)
    #define SOCKET_CLEANUP()   ((void)0)
    #define CLOSE_SOCKET(fd)   close(fd)
    #define GET_SOCKET_ERR()   errno
    #define SLEEP_MS(ms)       usleep((ms) * 1000)

#endif

/* ======================== 网络字节序 ======================== */

/* htons/htonl 在 Win 下通过 <winsock2.h> 提供，
   在 Linux 下通过 <arpa/inet.h> 提供。
   在上面的条件包含中已经覆盖了。 */

/* ======================== 线程抽象（预留） ======================== */

#ifdef _WIN32
    typedef HANDLE thread_t;
#else
    #include <pthread.h>
    typedef pthread_t thread_t;
#endif

/** socklen_t: POSIX, 但 MinGW 可能未定义 */
#ifndef socklen_t
    #ifdef _WIN32
        typedef int socklen_t;
    #endif
#endif

#endif /* PLATFORM_H */
