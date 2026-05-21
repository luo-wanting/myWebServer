#ifndef THREADPOOL_H
#define THREADPOOL_H
#include<pthread.h>
#include<list>
#include<semaphore.h>
#include<exception>
#include <sys/types.h>
#include"log.h"
#include<stdio.h>
template <typename T>
class threadpool{
    private:
        pthread_t *m_threads;
        std::list<T*>m_workqueue;
        pthread_mutex_t m_qlock;
        sem_t m_queuestat;
        int m_thread_number;
        int m_max_requests;

        // 工作线程入口函数，转发到线程池实例的 run()
        static void* worker(void*arg)
        {
            threadpool *pool=(threadpool*)arg;
            pool->run();
            return pool;
        }

        // 工作线程循环：从任务队列中取出请求并处理
        void run()
        {
            while(true)
            {
                sem_wait(&m_queuestat);
                pthread_mutex_lock(&m_qlock);
                if(m_workqueue.empty())
                {
                    pthread_mutex_unlock(&m_qlock);
                    continue;
                }
                T *request=m_workqueue.front();
                m_workqueue.pop_front();
                pthread_mutex_unlock(&m_qlock);
                if(request)
                {
                    LOG_ACCESS("Threadpool: Thread %ld picked up task\n", pthread_self());
                    request->process();
                }
            }
        }
    public:
        // 创建固定大小线程池，并限制等待队列长度
        threadpool(int thread_number=8, int max_requests=10000)
            : m_threads(NULL), m_thread_number(thread_number), m_max_requests(max_requests) {
            if (thread_number <= 0 || max_requests <= 0) {
                throw std::exception();
            }
            m_threads=new pthread_t[thread_number];
            sem_init(&m_queuestat, 0, 0);
            pthread_mutex_init(&m_qlock,NULL);
            for(int i=0;i<thread_number;++i)
            {
                pthread_create(m_threads+i,NULL,worker,this);
                pthread_detach(m_threads[i]);
            }
        }

        // 向线程池提交任务；队列满时拒绝请求，避免内存无限增长
        bool append(T*request)
        {
            pthread_mutex_lock(&m_qlock);
            if (m_workqueue.size() >= static_cast<size_t>(m_max_requests)) {
                pthread_mutex_unlock(&m_qlock);
                LOG_WARN("Threadpool: work queue is full, reject task\n");
                return false;
            }
            m_workqueue.push_back(request);
            pthread_mutex_unlock(&m_qlock);
            sem_post(&m_queuestat);
            return true;
        }

        ~threadpool() {
            delete[] m_threads;
            pthread_mutex_destroy(&m_qlock);
            sem_destroy(&m_queuestat);
        }

};
#endif
