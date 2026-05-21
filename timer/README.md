# 定时器模块

`timer/` 模块基于小根堆实现空闲连接管理，用于关闭长时间无读写事件的客户端连接。

## 模块文件

```text
timer/
└── timer_heap.h
```

## 模块职责

定时器模块负责：

- 为新连接创建超时节点；
- 在连接发生读写事件时刷新过期时间；
- 计算 `epoll_wait` 的动态超时时间；
- 清理已经过期的空闲连接；
- 通过版本号机制过滤失效定时器节点。

## 数据结构

定时器节点定义如下：

```cpp
struct timer_node {
    int fd;
    time_t expire;
    int version;
};
```

字段说明：

- `fd`：客户端连接文件描述符；
- `expire`：连接过期时间；
- `version`：定时器版本号，用于惰性删除。

定时器集合使用 `std::priority_queue` 维护，按照过期时间构建小根堆，堆顶始终是最早过期的连接。

## 惰性删除机制

连接发生读写事件时，模块不会直接删除旧定时器节点，而是：

```text
increase timer version
    ↓
insert new timer node
    ↓
old node remains in heap
    ↓
discard old node during tick
```

`priority_queue` 不支持高效删除堆中任意节点，因此通过版本号过滤旧节点可以简化实现。清理时如果堆顶节点版本号与连接当前版本号不一致，则说明该节点已经失效，直接丢弃。

## 与 epoll 的配合

主循环通过定时器模块计算 `epoll_wait` 的 timeout：

```cpp
int timeout = timers.get_next_timeout(users);
int number = epoll_wait(epollfd, events, 1024, timeout);
```

`epoll_wait` 返回后调用：

```cpp
timers.tick(users);
```

如果堆顶连接已经过期，则关闭对应 fd，并继续处理后续过期节点。

## 超时策略

当前空闲超时时间在 `main.cpp` 中定义：

```cpp
#define TIMESLOT 30
```

即连接超过 30 秒没有读写事件时会被关闭。

## 方案选择

当前实现选择小根堆而不是时间轮，主要基于以下考虑：

- 实现复杂度较低；
- 定时精度较直观；
- 便于和 `epoll_wait` timeout 配合；
- 当前项目连接规模下性能足够。

时间轮适合更大规模、定时任务数量极高且允许一定时间粒度误差的场景，后续可以作为扩展方向。
