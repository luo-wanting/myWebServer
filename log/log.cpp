#include <string.h>
#include <time.h>
#include <sys/time.h>
#include <stdarg.h>
#include "log.h"
#include <pthread.h>

using namespace std;

Log::Log() {
    m_count = 0;
    m_is_async = false;
    m_fp = NULL;
    m_buf = NULL;
    m_log_queue = NULL;
    dir_name[0] = '\0';
    log_name[0] = '\0';
    pthread_mutex_init(&m_mutex, NULL);
}

Log::~Log() {
    if (m_fp != NULL) {
        fclose(m_fp);
    }
    if (m_buf != NULL) {
        delete[] m_buf;
    }
}

// 初始化日志系统
bool Log::init(const char *file_name, int log_buf_size, int split_lines, int max_queue_size) {
    // max_queue_size 大于 0 时启用异步日志模式
    if (max_queue_size >= 1) {
        m_is_async = true;
        m_log_queue = new block_queue<string>(max_queue_size);
        pthread_t tid;
        // 创建后台线程，负责从阻塞队列中取日志并写入文件
        pthread_create(&tid, NULL, flush_log_thread, NULL);
    }

    m_log_buf_size = log_buf_size;
    m_buf = new char[m_log_buf_size];
    memset(m_buf, '\0', m_log_buf_size);
    m_split_lines = split_lines;

    time_t t = time(NULL);
    struct tm *sys_tm = localtime(&t);
    struct tm my_tm = *sys_tm;

    // 从输入路径中拆分日志目录和日志文件名
    const char *p = strrchr(file_name, '/');
    string log_full_name;

    if (p == NULL) {
        snprintf(log_name, sizeof(log_name), "%s", file_name);
        char date_prefix[64] = {0};
        snprintf(date_prefix, sizeof(date_prefix), "%d_%02d_%02d_",
                 my_tm.tm_year + 1900, my_tm.tm_mon + 1, my_tm.tm_mday);
        log_full_name = string(date_prefix) + log_name;
    } else {
        snprintf(log_name, sizeof(log_name), "%s", p + 1);
        size_t dir_len = static_cast<size_t>(p - file_name + 1);
        if (dir_len >= sizeof(dir_name)) {
            dir_len = sizeof(dir_name) - 1;
        }
        strncpy(dir_name, file_name, dir_len);
        dir_name[dir_len] = '\0';
        char date_prefix[64] = {0};
        snprintf(date_prefix, sizeof(date_prefix), "%d_%02d_%02d_",
                 my_tm.tm_year + 1900, my_tm.tm_mon + 1, my_tm.tm_mday);
        log_full_name = string(dir_name) + date_prefix + log_name;
    }

    m_today = my_tm.tm_mday;
    m_fp = fopen(log_full_name.c_str(), "a");
    if (m_fp == NULL) return false;
    return true;
}

void Log::write_log(int level, const char *format, ...) {
    struct timeval now = {0, 0};
    gettimeofday(&now, NULL);
    time_t t = now.tv_sec;
    struct tm *sys_tm = localtime(&t);
    struct tm my_tm = *sys_tm;
    char s[16] = {0};

    switch (level) {
        case 0: strcpy(s, "[debug]:"); break;
        case 1: strcpy(s, "[info]:"); break;
        case 2: strcpy(s, "[warn]:"); break;
        case 3: strcpy(s, "[error]:"); break;
        default: strcpy(s, "[info]:"); break;
    }

    pthread_mutex_lock(&m_mutex);
    m_count++; // 更新当前日志文件行数

    // 按日期或行数切分日志文件
    if (m_today != my_tm.tm_mday || m_count % m_split_lines == 0) {
        fflush(m_fp);
        fclose(m_fp);
        char tail[64] = {0};
        snprintf(tail, sizeof(tail), "%d_%02d_%02d_", my_tm.tm_year + 1900, my_tm.tm_mon + 1, my_tm.tm_mday);

        string new_log;
        if (m_today != my_tm.tm_mday) {
            new_log = string(dir_name) + tail + log_name;
            m_today = my_tm.tm_mday;
            m_count = 0;
        } else {
            new_log = string(dir_name) + tail + log_name + "." + to_string(m_count / m_split_lines);
        }
        m_fp = fopen(new_log.c_str(), "a");
    }
    pthread_mutex_unlock(&m_mutex);

    va_list valst;
    va_start(valst, format);

    string log_str;
    pthread_mutex_lock(&m_mutex);

    // 写入日志时间、级别等公共前缀
    int n = snprintf(m_buf, 48, "%d-%02d-%02d %02d:%02d:%02d.%06ld %s ",
                     my_tm.tm_year + 1900, my_tm.tm_mon + 1, my_tm.tm_mday,
                     my_tm.tm_hour, my_tm.tm_min, my_tm.tm_sec, now.tv_usec, s);
    
    // 写入调用方传入的日志正文
    int m = vsnprintf(m_buf + n, m_log_buf_size - n - 1, format, valst);
    m_buf[n + m] = '\n';
    m_buf[n + m + 1] = '\0';
    log_str = m_buf;

    pthread_mutex_unlock(&m_mutex);

    // 异步模式下投递到阻塞队列；同步模式或队列已满时直接写文件
    if (m_is_async && !m_log_queue->full()) {
        m_log_queue->push(log_str);
    } else {
        pthread_mutex_lock(&m_mutex);
        fputs(log_str.c_str(), m_fp);
        pthread_mutex_unlock(&m_mutex);
    }

    va_end(valst);
}

// 异步日志线程：持续消费队列并写入文件
void Log::async_write_log() {
    string single_log;
    // 从阻塞队列中取出日志并写入文件
    while (m_log_queue->pop(single_log)) {
        pthread_mutex_lock(&m_mutex);
        fputs(single_log.c_str(), m_fp);
        fflush(m_fp); // 及时刷新，便于调试时实时查看日志
        pthread_mutex_unlock(&m_mutex);
    }
}
void Log::flush(void) {
    pthread_mutex_lock(&m_mutex);
    fflush(m_fp);
    pthread_mutex_unlock(&m_mutex);
}
