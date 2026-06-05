/**
 * @file logger.c
 * @brief 日志模块实现
 */

#include "logger.h"
#include <stdarg.h>
#include <time.h>

static FILE* g_log_fp = NULL;
static LogLevel g_min_level = LOG_LEVEL_DEBUG;

static const char* level_names[] = {
    "DEBUG", "INFO", "WARN", "ERROR"
};

void logger_set_output(FILE* fp) {
    g_log_fp = fp;
}

void logger_set_level(LogLevel level) {
    g_min_level = level;
}

void logger_log(LogLevel level, const char* file, int line,
                const char* func, const char* fmt, ...) {
    if (level < g_min_level) return;

    FILE* out = g_log_fp ? g_log_fp : stderr;

    /* 时间戳 */
    time_t now = time(NULL);
    struct tm* tm_now = localtime(&now);

    /* 文件名简写（只保留最后一部分） */
    const char* short_file = file;
    const char* slash = NULL;
    for (const char* p = file; *p; p++) {
        if (*p == '/' || *p == '\\') slash = p;
    }
    if (slash) short_file = slash + 1;

    /* 打印日志头 */
    fprintf(out, "[%02d:%02d:%02d] [%-5s] [%s:%d %s] ",
            tm_now->tm_hour, tm_now->tm_min, tm_now->tm_sec,
            level_names[level], short_file, line, func);

    /* 打印消息体 */
    va_list args;
    va_start(args, fmt);
    vfprintf(out, fmt, args);
    va_end(args);

    fprintf(out, "\n");
    fflush(out);
}
