# 线程池模块

`thread/` 模块实现固定大小线程池，用于承接主线程分发的 HTTP 请求任务，降低高并发场景下频繁创建线程带来的开销。

## 模块文件

```text
thread/
└── threadpool.h
```

线程池以模板类形式实现，当前项目中实例化为：

```cpp
threadpool<http_conn>
```

## 模块职责

线程池模块负责：

- 创建固定数量的工作线程；
- 维护请求任务队列；
- 接收主线程投递的 `http_conn` 任务；
- 唤醒工作线程处理请求；
- 控制任务队列长度，避免请求无限堆积。

## 并发模型

服务器采用主线程 + 工作线程池的模型：

```text
main thread
    ├── epoll_wait
    ├── accept
    └── append task to thread pool

worker threads
    ├── read request
    ├── parse HTTP
    └── build response
```

主线程专注于 I/O 事件监听和任务分发，工作线程负责具体请求处理，从而降低主循环阻塞风险。

## 核心数据结构

```cpp
pthread_t *m_threads;
std::list<T*> m_workqueue;
pthread_mutex_t m_qlock;
sem_t m_queuestat;
int m_max_requests;
```

说明：

- `m_threads`：工作线程数组；
- `m_workqueue`：待处理任务队列；
- `m_qlock`：保护任务队列的互斥锁；
- `m_queuestat`：记录可处理任务数量的信号量；
- `m_max_requests`：任务队列容量上限。

## 任务提交

主线程在客户端 fd 触发读事件后，将对应连接对象提交到线程池：

```cpp
pool->append(users + sockfd);
```

`append()` 会先检查队列容量。若队列已满，则拒绝任务并返回 `false`，主线程随后关闭连接。该策略避免了过载时请求无限堆积导致内存持续增长。

## 工作线程流程

工作线程启动后进入循环：

```text
sem_wait
    ↓
lock queue
    ↓
pop task
    ↓
unlock queue
    ↓
request->process()
```

信号量用于避免工作线程忙等，互斥锁用于保证任务队列并发访问安全。

## 日志策略

线程池取任务属于高频路径。相关访问日志通过 `LOG_ACCESS` 封装，并由 `ENABLE_ACCESS_LOG` 编译选项控制。默认构建中关闭该类日志，以减少压测场景下的锁竞争和 I/O 开销。

