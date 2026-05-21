#ifndef HTTP_CONN_H
#define HTTP_CONN_H

#include <unistd.h>
#include <signal.h>
#include <sys/types.h>
#include <sys/epoll.h>
#include <fcntl.h>
#include <sys/socket.h>
#include <netinet/in.h>
#include <arpa/inet.h>
#include <sys/stat.h>
#include <sys/mman.h>
#include <stdarg.h>
#include <errno.h>
#include <sys/uio.h>
#include <string.h>
#include <cstdio>
#include <cstdlib>
#include <atomic>

class http_conn {
public:
    static const int READ_BUFFER_SIZE = 2048;  // 读缓冲区大小
    static const int WRITE_BUFFER_SIZE = 1024; // 写缓冲区大小
    static const int FILENAME_LEN = 200;       // 资源文件路径缓冲区大小

    // HTTP 请求方法
    enum METHOD { GET = 0, POST, HEAD, PUT, DELETE, TRACE, OPTIONS, CONNECT, PATCH };
    // 主状态机状态：请求行、请求头、请求体
    enum CHECK_STATE { CHECK_STATE_REQUESTLINE = 0,
        CHECK_STATE_HEADER,
        CHECK_STATE_CONTENT };
    // HTTP 请求解析和处理结果
    enum HTTP_CODE { NO_REQUEST, GET_REQUEST, BAD_REQUEST, NO_RESOURCE, FORBIDDEN_REQUEST, FILE_REQUEST, METRICS_REQUEST, INTERNAL_ERROR, CLOSED_CONNECTION };
    // 从读缓冲区解析一行时的状态
    enum LINE_STATUS { LINE_OK = 0, LINE_BAD, LINE_OPEN };

public:
    static int m_epollfd;     // 所有连接共享的 epoll 文件描述符
    static int m_user_count;  // 当前活跃连接数
    static std::atomic<long long> m_total_requests;   // 已完成解析的请求总数
    static std::atomic<long long> m_success_requests; // 成功响应请求数
    static std::atomic<long long> m_failed_requests;  // 错误响应请求数
    static std::atomic<long long> m_bytes_sent;       // 已发送总字节数

public:
    http_conn() : m_sockfd(-1), m_timer_version(0) {}
    ~http_conn() {}
    // 重置连接状态，复用连接对象
    void init_state();
    // 初始化新接收的连接
    void init(int sockfd);
    // 关闭连接并从 epoll 中移除
    void close_conn();
    // 处理请求的入口（由线程调用）
    void process();
    // 循环读取直到无数据或报错
    bool read();
    // 非阻塞写
    bool write();
    // 刷新连接定时器版本，用于小根堆定时器的惰性删除
    void refresh_timer();
    // 获取当前连接的定时器版本
    int get_timer_version() const;
    // 判断当前连接是否仍然有效
    bool is_connected() const;
private:
    int m_sockfd;                         // 当前连接的 socket 文件描述符
    int m_timer_version;                  // 定时器版本号，用于过滤过期的旧定时器节点
    char m_read_buf[READ_BUFFER_SIZE];    // 读缓冲区
    int m_read_idx;                       // 读缓冲区中已写入数据的末尾位置
    int m_checked_index;                  // 当前已经解析到的位置
    int m_start_line;                     // 当前解析行在读缓冲区中的起始位置
    char m_write_buf[WRITE_BUFFER_SIZE];  // 写缓冲区
    int m_write_idx;                      // 写缓冲区中已写入数据的长度

    CHECK_STATE m_check_state; // 当前主状态机状态
    METHOD m_method;           // HTTP 请求方法
    char* m_url;               // 请求 URL，例如 /index.html
    char* m_version;           // HTTP 协议版本，例如 HTTP/1.1
    char* m_host;              // Host 请求头内容
    int m_content_length;      // 请求体长度
    bool m_linger;             // 是否保持长连接

    char m_real_file[FILENAME_LEN]; // 请求资源对应的本地文件路径
    struct stat m_file_stat;        // 文件状态信息
    char* m_file_address;           // mmap 映射后的文件起始地址
    const char* doc_root = "./root"; // 静态资源根目录

    struct iovec m_iv[2]; // 分散/聚集 I/O 缓冲区，用于 writev()
    int m_iv_count;       // m_iv 中实际使用的元素个数
    long bytes_to_send;   // 待发送字节数
    long bytes_have_send; // 已发送字节数

    void unmap();
    // 辅助生成 HTTP 响应的函数
    bool add_response(const char* format, ...);

    bool add_status_line(int status, const char* title);
    bool add_headers(int content_len, const char* content_type = "text/html");

    HTTP_CODE do_request();

    bool process_write(HTTP_CODE ret);
    // HTTP 请求解析状态机
    HTTP_CODE process_read();

    HTTP_CODE parse_request_line(char* text);

    HTTP_CODE parse_header(char* text);

    // 判断请求体是否已经完整读入缓冲区
    HTTP_CODE parse_content(char* text);

    LINE_STATUS parse_line(); // 从读缓冲区中解析一行

    // epoll 相关操作封装
    void setnonblocking(int fd);
    
    void addfd(int epollfd, int fd);
    void modfd(int epollfd, int fd, int ev);
    void removefd(int epollfd, int fd);
};

#endif
