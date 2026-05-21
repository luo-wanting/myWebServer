# myWebServer

一个基于 C++ 实现的轻量级 HTTP 服务器，使用 `epoll`、非阻塞 I/O、线程池、HTTP 状态机、`mmap`、`writev` 和异步日志等技术实现静态资源访问。

> 当前项目面向 Linux C++ 后端开发场景，重点展示网络编程、并发处理、连接管理、日志系统和性能优化等能力。

## 项目特点

- 基于 `epoll` 的 I/O 多路复用模型
- 使用 ET 边缘触发模式和非阻塞 socket
- 使用 `EPOLLONESHOT` 避免同一连接被多个线程同时处理
- 基于线程池处理客户端请求
- 使用主从状态机解析 HTTP 请求
- 支持 HTTP Keep-Alive
- 支持静态资源访问
- 使用 `mmap + writev` 发送文件响应
- 支持异步日志系统
- 支持 400、403、404、500 错误响应
- 增加线程池任务队列上限，避免请求无限堆积
- 增加简单路径穿越防护
- 支持 `/metrics` 监控接口，输出运行时基础指标
- 基于小根堆实现空闲连接定时器，自动关闭超时连接
- 优化 Keep-Alive 连接复用逻辑，避免重复注册 epoll 事件
- 请求级访问日志支持编译期开关，默认关闭以降低压测时的锁竞争和 I/O 开销
- 使用 CMake 构建项目

## 项目结构

```text
myWebServer/
├── .gitignore
├── CMakeLists.txt
├── LICENSE
├── README.md
├── main.cpp
├── benchmark/
│   └── run_wrk.sh
├── docs/
│   ├── architecture.md
│   └── benchmark.md
├── http/
│   ├── http_conn.h
│   └── http_conn.cpp
├── log/
│   ├── block_queue.h
│   ├── log.h
│   └── log.cpp
├── thread/
│   └── threadpool.h
├── timer/
│   └── timer_heap.h
└── root/
    └── index.html
```

## 文档

- [项目架构说明](docs/architecture.md)
- [压测报告](docs/benchmark.md)

## 模块文档

每个核心模块都包含独立说明文档，用于描述模块职责、设计方案和当前限制：

- [HTTP 模块说明](http/README.md)
- [线程池模块说明](thread/README.md)
- [日志模块说明](log/README.md)
- [定时器模块说明](timer/README.md)
- [压测模块说明](benchmark/README.md)
- [静态资源目录说明](root/README.md)

## 核心模块

### 1. 主循环模块

`main.cpp` 负责：

- 创建监听 socket
- 设置端口复用
- 设置非阻塞模式
- 创建 epoll 实例
- 监听客户端连接
- 分发读写事件
- 将读事件任务投递给线程池

### 2. HTTP 连接模块

`http/http_conn.h` 和 `http/http_conn.cpp` 负责：

- 管理单个客户端连接
- 读取 HTTP 请求数据
- 解析请求行、请求头和请求体
- 根据请求路径查找静态资源
- 生成 HTTP 响应
- 通过 `mmap + writev` 返回静态文件
- 处理连接关闭和 Keep-Alive
- 提供 `/metrics` 接口输出运行时指标

### 3. 线程池模块

`thread/threadpool.h` 负责：

- 创建固定数量工作线程
- 维护请求任务队列
- 使用信号量通知工作线程处理任务
- 使用互斥锁保护任务队列
- 限制任务队列最大长度，避免高并发下内存无限增长

### 4. 日志模块

`log/` 目录负责：

- 支持同步日志和异步日志
- 使用阻塞队列缓存日志任务
- 后台线程异步写入日志文件
- 支持按日期和行数切分日志文件

### 5. 定时器模块

`timer/timer_heap.h` 负责：

- 使用小根堆维护连接过期时间
- 为新连接和活跃连接刷新过期时间
- 结合 `epoll_wait` 的 timeout 定期触发超时检查
- 使用版本号实现惰性删除，避免直接从堆中删除旧定时器节点
- 自动关闭超过指定时间没有读写事件的空闲连接

## 构建环境

项目依赖 Linux 系统调用，例如：

- `epoll`
- `socket`
- `mmap`
- `writev`
- `pthread`

推荐环境：

- Ubuntu 20.04 / 22.04
- g++ 9 或更高版本
- CMake 3.10 或更高版本

## 编译方式

```bash
mkdir build
cd build
cmake ..
make
```

编译成功后会生成：

```text
build/myWebServer
```

CMake 会自动将 `root/` 静态资源目录复制到 `build/root/`，因此可以直接在 `build/` 目录下运行程序。

如果需要开启请求级访问日志，可以在 CMake 配置时打开：

```bash
cmake -DENABLE_ACCESS_LOG=ON ..
make
```

默认情况下该选项关闭，以减少高并发压测时的日志锁竞争和文件 I/O 开销。

## 运行方式

```bash
cd build
./myWebServer 8080
```

其中 `8080` 是监听端口，可以按需修改。

## 访问测试

另开一个终端，执行：

```bash
curl -v http://127.0.0.1:8080/
```

或者：

```bash
curl -v http://127.0.0.1:8080/index.html
```

测试不存在的资源：

```bash
curl -v http://127.0.0.1:8080/not_exist.html
```

预期返回：

```text
HTTP/1.1 404 Not Found
```

测试路径穿越防护：

```bash
curl -v http://127.0.0.1:8080/../../etc/passwd
```

预期返回：

```text
HTTP/1.1 403 Forbidden
```

查看运行时监控指标：

```bash
curl http://127.0.0.1:8080/metrics
```

返回示例：

```text
active_connections 1
total_requests 3
success_requests 2
failed_requests 1
bytes_sent 512
```

## 压测方式

项目提供 `wrk` 压测脚本：

```bash
chmod +x benchmark/run_wrk.sh
./benchmark/run_wrk.sh
```

默认会对以下地址进行压测：

```text
http://127.0.0.1:8080/
```

脚本默认执行三组测试：

```bash
wrk -t2 -c100 -d30s http://127.0.0.1:8080/
wrk -t4 -c500 -d30s http://127.0.0.1:8080/
wrk -t8 -c1000 -d30s http://127.0.0.1:8080/
```

详细压测记录模板见：

```text
docs/benchmark.md
```

## 压测结果摘要

在本地 Ubuntu 虚拟机环境中，使用 `wrk` 对 `/` 进行 30 秒压测。关闭高频请求级访问日志后，结果如下：

```text
100  并发：23729.33 Requests/sec，平均延迟 6.72ms
500  并发：24113.59 Requests/sec，平均延迟 17.14ms
1000 并发：22911.68 Requests/sec，平均延迟 30.02ms
```

优化前后对比：

```text
100  并发：14792.07 -> 23729.33 Requests/sec
500  并发：14882.40 -> 24113.59 Requests/sec
1000 并发：14837.37 -> 22911.68 Requests/sec
```

其中 500 并发场景下 QPS 从约 1.49w 提升到约 2.41w，提升约 62%。详细数据见 [压测报告](docs/benchmark.md)。

## 请求处理流程

```text
客户端连接
    ↓
listenfd 触发 EPOLLIN
    ↓
accept 接收新连接
    ↓
注册客户端 fd 到 epoll
    ↓
客户端 fd 触发读事件
    ↓
主线程将任务加入线程池
    ↓
工作线程读取并解析 HTTP 请求
    ↓
查找静态资源并生成响应
    ↓
切换 fd 为写事件
    ↓
通过 writev 返回响应数据
    ↓
根据 Connection 头决定保持连接或关闭连接
```

## 技术点说明

### Reactor 模型

主线程负责监听 socket 事件和分发任务，工作线程负责实际的请求读取、HTTP 解析和响应生成。

### epoll ET 模式

项目使用边缘触发模式，读写 socket 时需要循环读取或写入，直到返回 `EAGAIN` 或 `EWOULDBLOCK`。

### EPOLLONESHOT

客户端连接注册时使用 `EPOLLONESHOT`，保证同一时刻一个连接只会被一个线程处理。工作线程处理完后，需要重新通过 `epoll_ctl` 修改监听事件。

### mmap + writev

静态文件通过 `mmap` 映射到内存，然后使用 `writev` 将响应头和文件内容一次性写出，减少数据拷贝和系统调用次数。

### 异步日志

业务线程将日志写入阻塞队列，后台日志线程从队列中取出日志并写入文件，减少日志 I/O 对请求处理线程的阻塞。

项目将高频请求级访问日志封装为 `LOG_ACCESS`，并通过 `ENABLE_ACCESS_LOG` 编译选项控制。压测和默认运行场景下关闭访问日志，只保留启动、错误、线程池队列满、定时器关闭连接等关键日志。

### 监控接口

服务器提供 `/metrics` 接口，用于输出当前运行状态，便于后续压测时观察服务行为。当前支持的指标包括：

- `active_connections`：当前活跃连接数
- `total_requests`：已处理请求总数
- `success_requests`：成功响应请求数
- `failed_requests`：错误响应请求数
- `bytes_sent`：累计发送字节数

### 空闲连接定时器

项目使用小根堆实现空闲连接定时器。每个连接被创建或发生读写事件时，都会刷新定时器版本并向堆中插入新的过期节点。

为了避免在堆中直接删除旧节点，项目采用惰性删除机制：

```text
连接活跃
    ↓
timer_version 自增
    ↓
插入新的定时器节点
    ↓
旧节点留在堆中
    ↓
tick 时发现版本不一致，直接丢弃旧节点
```

服务器主循环会根据最近一个定时器的过期时间设置 `epoll_wait` 的超时时间。当 `epoll_wait` 返回后，会调用定时器的 `tick()` 方法清理超时连接，避免大量空闲长连接占用 fd 资源。

## 后续优化计划

- [x] 增加 `/metrics` 监控接口，统计活跃连接数、请求数和错误数
- [x] 增加空闲连接定时器，自动关闭长时间无事件连接
- [ ] 增加压测脚本和压测报告
- [x] 优化 Keep-Alive 连接复用逻辑
- [ ] 增加配置文件，支持端口、线程数、日志参数配置
- [ ] 增加更完善的单元测试和错误处理

## License

本项目使用 [MIT License](LICENSE)。

## 简历描述参考

```text
基于 C++ 实现轻量级 HTTP 服务器，采用 epoll ET、非阻塞 I/O、线程池和 EPOLLONESHOT 处理并发连接；使用主从状态机解析 HTTP 请求，支持静态资源访问、HTTP Keep-Alive、mmap + writev 文件传输、异步日志和 /metrics 监控接口；基于小根堆实现空闲连接定时器，并通过版本号惰性删除旧定时器节点；补充错误响应、路径穿越防护和线程池队列上限，提升服务稳定性。
```
