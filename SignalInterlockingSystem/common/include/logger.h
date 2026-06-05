/**
 * @file logger.h
 * @brief 日志模块 — 可变参数宏 + 级别控制
 *
 * === 知识点 ===
 * 1. 可变参数宏 __VA_ARGS__
 * 2. #define 条件编译（可通过宏开关控制日志级别）
 * 3. fprintf 输出到 stderr 或文件
 * 4. __FILE__, __LINE__, __func__ 预定义宏（调试信息）
 */

#ifndef LOGGER_H
#define LOGGER_H

#include <stdio.h>

/* ======================== 日志级别 ======================== */

typedef enum {
    LOG_LEVEL_DEBUG = 0,
    LOG_LEVEL_INFO  = 1,
    LOG_LEVEL_WARN  = 2,
    LOG_LEVEL_ERROR = 3,
    LOG_LEVEL_NONE  = 4   /* 关闭所有日志 */
} LogLevel;

/* 编译期可设置的最小日志级别（发行版一般设为 LOG_LEVEL_INFO） */
#ifndef LOG_MIN_LEVEL
#define LOG_MIN_LEVEL LOG_LEVEL_DEBUG
#endif

/* ======================== 日志宏 ======================== */

/**
 * 使用可变参数宏实现类似 printf 的日志接口。
 *
 * ##__VA_ARGS__ 是 GNU C 扩展：当可变参数为空时，
 * 前面的 ## 会删除多余的逗号，避免编译错误。
 */

#if LOG_MIN_LEVEL <= LOG_LEVEL_DEBUG
#define LOG_DEBUG(fmt, ...) \
    logger_log(LOG_LEVEL_DEBUG, __FILE__, __LINE__, __func__, fmt, ##__VA_ARGS__)
#else
#define LOG_DEBUG(fmt, ...) ((void)0)
#endif

#if LOG_MIN_LEVEL <= LOG_LEVEL_INFO
#define LOG_INFO(fmt, ...) \
    logger_log(LOG_LEVEL_INFO, __FILE__, __LINE__, __func__, fmt, ##__VA_ARGS__)
#else
#define LOG_INFO(fmt, ...) ((void)0)
#endif

#if LOG_MIN_LEVEL <= LOG_LEVEL_WARN
#define LOG_WARN(fmt, ...) \
    logger_log(LOG_LEVEL_WARN, __FILE__, __LINE__, __func__, fmt, ##__VA_ARGS__)
#else
#define LOG_WARN(fmt, ...) ((void)0)
#endif

#if LOG_MIN_LEVEL <= LOG_LEVEL_ERROR
#define LOG_ERROR(fmt, ...) \
    logger_log(LOG_LEVEL_ERROR, __FILE__, __LINE__, __func__, fmt, ##__VA_ARGS__)
#else
#define LOG_ERROR(fmt, ...) ((void)0)
#endif

/* ======================== API ======================== */

/**
 * @brief 设置日志输出文件（默认 stderr）
 */
void logger_set_output(FILE* fp);

/**
 * @brief 设置运行时最小日志级别
 */
void logger_set_level(LogLevel level);

/**
 * @brief 核心日志函数（一般通过宏调用）
 */
void logger_log(LogLevel level, const char* file, int line,
                const char* func, const char* fmt, ...);

#endif /* LOGGER_H */
