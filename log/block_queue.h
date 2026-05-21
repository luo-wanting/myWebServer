#ifndef BLOCK_QUEUE_H
#define BLOCK_QUEUE_H

#include <cstddef>
#include <iostream>
#include <pthread.h>
#include <sys/time.h>
#include <deque>

template <typename T>
class block_queue {
public:
    block_queue(int max_size = 1000) {
        m_max_size = max_size;
        pthread_mutex_init(&m_mutex, NULL);
        pthread_cond_init(&m_cond, NULL);
    }

    ~block_queue() {
        pthread_mutex_destroy(&m_mutex);
        pthread_cond_destroy(&m_cond);
    }

    bool full() {
    pthread_mutex_lock(&m_mutex);
    if (m_deq.size() >=(size_t) m_max_size) {
        pthread_mutex_unlock(&m_mutex);
        return true;
    }
    pthread_mutex_unlock(&m_mutex);
    return false;
}
    // 向队列中写入一个元素
    bool push(const T &item) {
        pthread_mutex_lock(&m_mutex);
        if (m_deq.size() >= static_cast<size_t>(m_max_size)) {
            pthread_cond_broadcast(&m_cond);
            pthread_mutex_unlock(&m_mutex);
            return false;
        }
        m_deq.push_back(item);
        pthread_cond_broadcast(&m_cond); // 唤醒等待队列数据的线程
        pthread_mutex_unlock(&m_mutex);
        return true;
    }

    // 从队列中取出一个元素；队列为空时阻塞等待
    bool pop(T &item) {
        pthread_mutex_lock(&m_mutex);
        while (m_deq.size() <= 0) {
            // 队列为空时等待生产者唤醒
            if (0 != pthread_cond_wait(&m_cond, &m_mutex)) {
                pthread_mutex_unlock(&m_mutex);
                return false;
            }
        }
        item = m_deq.front();
        m_deq.pop_front();
        pthread_mutex_unlock(&m_mutex);
        return true;
    }

private:
    pthread_mutex_t m_mutex;
    pthread_cond_t m_cond;
    std::deque<T> m_deq;
    int m_max_size;
};

#endif
