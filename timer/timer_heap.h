#ifndef TIMER_HEAP_H
#define TIMER_HEAP_H

#include <ctime>
#include <queue>
#include <vector>
#include <functional>
#include "http_conn.h"
#include "log.h"

// 定时器节点。version 用于惰性删除旧定时器：
// 同一个 fd 每次刷新都会生成新版本，堆中的旧版本在 tick 时被跳过。
struct timer_node {
    int fd;
    time_t expire;
    int version;

    bool operator>(const timer_node& other) const {
        return expire > other.expire;
    }
};

class timer_heap {
public:
    explicit timer_heap(int timeout_seconds = 30)
        : m_timeout_seconds(timeout_seconds) {}

    // 为指定 fd 添加一个新的过期时间。旧定时器不立即删除，后续通过 version 惰性过滤。
    void add_timer(int fd, int version) {
        timer_node node;
        node.fd = fd;
        node.expire = time(NULL) + m_timeout_seconds;
        node.version = version;
        m_heap.push(node);
    }

    // 返回距离最近一个定时器过期还需要等待的毫秒数，用作 epoll_wait 的 timeout。
    // 计算前会先清理失效的旧定时器节点，避免旧节点影响 epoll_wait 的等待时间。
    // 返回 -1 表示当前没有定时器，可以无限等待。
    int get_next_timeout(http_conn* users) {
        clear_invalid(users);

        if (m_heap.empty()) {
            return -1;
        }

        time_t now = time(NULL);
        time_t diff = m_heap.top().expire - now;
        if (diff <= 0) {
            return 0;
        }

        return static_cast<int>(diff * 1000);
    }

    // 清理已过期连接，同时跳过已经失效的旧定时器节点。
    void tick(http_conn* users) {
        time_t now = time(NULL);

        while (!m_heap.empty()) {
            const timer_node node = m_heap.top();

            if (!users[node.fd].is_connected() ||
                users[node.fd].get_timer_version() != node.version) {
                m_heap.pop();
                continue;
            }

            if (node.expire > now) {
                break;
            }

            users[node.fd].close_conn();
            LOG_INFO("Timer: close idle connection fd %d", node.fd);
            m_heap.pop();
        }
    }

private:
    void clear_invalid(http_conn* users) {
        while (!m_heap.empty()) {
            const timer_node node = m_heap.top();

            if (!users[node.fd].is_connected() ||
                users[node.fd].get_timer_version() != node.version) {
                m_heap.pop();
                continue;
            }

            break;
        }
    }

    int m_timeout_seconds;
    std::priority_queue<
        timer_node,
        std::vector<timer_node>,
        std::greater<timer_node>
    > m_heap;
};

#endif
