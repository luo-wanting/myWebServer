# 项目架构

本文档说明 `myWebServer` 的整体架构、请求处理流程和核心模块关系。

## 1. 总体架构

```mermaid
flowchart TD
    Client["Client / wrk / curl"] --> Listen["listen socket"]
    Listen --> Epoll["epoll event loop<br/>ET + non-blocking I/O"]
    Epoll --> Accept["accept new connection"]
    Accept --> Conn["http_conn<br/>connection object"]
    Conn --> Epoll

    Epoll -->|EPOLLIN| ThreadPool["thread pool"]
    ThreadPool --> Worker["worker thread"]
    Worker --> Read["read request"]
    Read --> Parser["HTTP parser<br/>request line / headers / body"]
    Parser --> Router{"URL route"}

    Router -->|static file| File["static resource<br/>root/"]
    File --> Mmap["mmap"]
    Mmap --> Writev["writev<br/>header + file"]

    Router -->|/metrics| Metrics["metrics response"]
    Metrics --> Writev

    Writev --> EpollOut["EPOLLOUT"]
    EpollOut --> Client

    Epoll --> Timer["timer heap<br/>idle connection timeout"]
    Timer --> Close["close idle fd"]

    Worker --> Log["async log"]
    Log --> Queue["blocking queue"]
    Queue --> LogThread["log thread"]
    LogThread --> LogFile["log file"]
```

## 2. 请求处理流程

```mermaid
sequenceDiagram
    participant C as Client
    participant E as epoll main loop
    participant P as thread pool
    participant H as http_conn
    participant T as timer heap

    C->>E: connect
    E->>H: accept and init connection
    E->>T: add idle timer
    C->>E: send HTTP request
    E->>T: refresh timer
    E->>P: append task
    P->>H: process request
    H->>H: read non-blocking socket
    H->>H: parse HTTP request
    H->>H: build response
    H->>E: switch to EPOLLOUT
    E->>H: write response by writev
    H->>C: HTTP response
    alt Keep-Alive
        H->>H: reset request state
        H->>E: listen EPOLLIN again
    else Connection close
        H->>E: close fd
    end
    T->>H: close idle connection when expired
```

## 3. 核心模块

### 3.1 epoll 主循环

主循环位于 `main.cpp`，主要职责：

- 创建监听 socket；
- 设置非阻塞模式；
- 创建 epoll 实例；
- 接收新连接；
- 分发读写事件；
- 配合定时器清理空闲连接。

### 3.2 HTTP 连接对象

`http/http_conn.h` 和 `http/http_conn.cpp` 封装单个客户端连接，主要职责：

- 读取请求数据；
- 使用状态机解析 HTTP 请求；
- 处理静态文件访问；
- 处理 `/metrics` 监控接口；
- 生成 HTTP 响应；
- 使用 `mmap + writev` 返回静态文件；
- 处理 Keep-Alive 连接复用。

### 3.3 线程池

`thread/threadpool.h` 实现固定大小线程池：

- 主线程只负责事件监听和任务分发；
- 工作线程负责请求读取、解析和响应生成；
- 任务队列设置最大长度，避免高并发下无限堆积。

### 3.4 小根堆定时器

`timer/timer_heap.h` 使用小根堆管理空闲连接：

- 新连接加入定时器；
- 连接发生读写事件时刷新定时器；
- `epoll_wait` 使用最近过期时间作为 timeout；
- 超时后关闭空闲连接；
- 使用版本号实现惰性删除旧定时器节点。

### 3.5 日志系统

`log/` 目录实现同步/异步日志：

- 使用阻塞队列缓存日志；
- 后台线程异步写入文件；
- 支持按日期和行数切分；
- 高频访问日志通过 `ENABLE_ACCESS_LOG` 编译选项控制，默认关闭。

## 4. 关键设计点

### EPOLLONESHOT

客户端连接使用 `EPOLLONESHOT`，避免同一个连接同时被多个工作线程处理。工作线程处理完成后，需要重新注册感兴趣事件。

### mmap + writev

静态文件使用 `mmap` 映射，响应头和文件内容通过 `writev` 一次性写出，减少数据拷贝和系统调用次数。

### 惰性删除定时器

定时器刷新时不直接删除旧节点，而是插入带有新版本号的节点。清理时如果发现堆顶节点版本号与连接当前版本号不一致，则说明是旧节点，直接丢弃。

### 访问日志开关

压测发现高频请求日志会带来明显锁竞争和 I/O 开销，因此将请求级日志封装为 `LOG_ACCESS`，默认关闭，必要时通过 CMake 选项开启。

