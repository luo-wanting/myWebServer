# 日志模块

`log/` 模块提供同步和异步日志能力，用于记录服务器启动、错误、告警以及可选的访问日志。

## 模块文件

```text
log/
├── block_queue.h
├── log.h
└── log.cpp
```

## 模块职责

日志模块负责：

- 提供统一日志接口；
- 支持 debug、info、warn、error 多级日志；
- 支持同步写入和异步写入；
- 使用阻塞队列解耦业务线程和日志写线程；
- 支持按日期和行数切分日志文件；
- 通过编译期开关控制高频访问日志。

## 日志接口

模块提供以下宏：

```cpp
LOG_DEBUG(...)
LOG_INFO(...)
LOG_WARN(...)
LOG_ERROR(...)
LOG_ACCESS(...)
```

其中 `LOG_ACCESS` 用于请求级访问日志，默认关闭，仅在显式开启 `ENABLE_ACCESS_LOG` 时生效。

## 异步日志设计

异步模式下，业务线程将格式化后的日志写入阻塞队列，后台日志线程负责消费队列并写入文件：

```text
business thread
    ↓
format log
    ↓
push to blocking queue
    ↓
log thread
    ↓
write to file
```

该设计减少了请求处理线程直接执行文件 I/O 的时间，降低日志写入对请求处理路径的影响。

## 阻塞队列

`block_queue` 基于 `std::deque`、互斥锁和条件变量实现，提供：

```cpp
push()
pop()
full()
```

当队列为空时，日志线程阻塞等待；当业务线程写入日志后，通过条件变量唤醒日志线程。

## 访问日志开关

压测过程中发现，请求级日志会显著增加字符串格式化、锁竞争、队列操作和文件 I/O 开销。因此访问日志被独立封装为 `LOG_ACCESS`，默认构建中不启用。

开启访问日志：

```bash
cmake -DENABLE_ACCESS_LOG=ON ..
make
```

默认构建：

```bash
cmake ..
make
```

在默认构建中，`LOG_ACCESS` 会被编译为空操作。

## 性能影响

关闭高频访问日志后，压测结果显示 500 并发场景下 QPS 从约 1.49w 提升到约 2.41w，吞吐提升约 62%。该结果说明请求级日志在高并发场景下是显著性能瓶颈。

