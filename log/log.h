#ifndef LOG_H
#define LOG_H

#include <stdio.h>
#include <string>
#include <stdarg.h>
#include "block_queue.h"

class Log {
public:
    // 获取日志单例；C++11 局部静态变量初始化是线程安全的
    static Log *get_instance() {
        static Log instance;
        return &instance;
    }

    // 异步日志线程入口函数
    static void *flush_log_thread(void *args) {
        (void)args;
        Log::get_instance()->async_write_log();
        return NULL;
    }

    // 初始化日志系统：文件名、缓冲区大小、单文件最大行数、异步队列大小
    bool init(const char *file_name, int log_buf_size = 8192, int split_lines = 5000000, int max_queue_size = 0);

    // 写入一条指定级别的日志
    void write_log(int level, const char *format, ...);

    void flush(void);

private:
    Log();
    virtual ~Log();
    void async_write_log();
private:
    char dir_name[512]; // 日志目录
    char log_name[512]; // 日志文件名
    int m_split_lines;  // 单个日志文件最大行数
    int m_log_buf_size; // 日志格式化缓冲区大小
    long long m_count;  // 当前日志文件已写入行数
    int m_today;        // 当前日志文件对应的日期
    FILE *m_fp;         // 日志文件指针
    char *m_buf;        // 日志格式化缓冲区
    block_queue<std::string> *m_log_queue; // 异步日志阻塞队列
    bool m_is_async;    // 是否启用异步日志
    pthread_mutex_t m_mutex;
};

// 日志级别宏，简化业务代码中的调用
#define LOG_DEBUG(...) Log::get_instance()->write_log(0, __VA_ARGS__)
#define LOG_INFO(...)  Log::get_instance()->write_log(1, __VA_ARGS__)
#define LOG_WARN(...)  Log::get_instance()->write_log(2, __VA_ARGS__)
#define LOG_ERROR(...) Log::get_instance()->write_log(3, __VA_ARGS__)

#ifdef ENABLE_ACCESS_LOG
#define LOG_ACCESS(...) Log::get_instance()->write_log(1, __VA_ARGS__)
#else
#define LOG_ACCESS(...) do {} while (0)
#endif

#endif
