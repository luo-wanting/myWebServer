# HTTP 模块

`http/` 模块封装客户端连接的生命周期管理、HTTP 请求解析、响应生成和静态资源返回逻辑，是服务器的核心业务处理模块。

## 模块文件

```text
http/
├── http_conn.h
└── http_conn.cpp
```

## 模块职责

`http_conn` 对象对应一个客户端连接，主要负责：

- 维护连接 fd、读写缓冲区和 HTTP 解析状态；
- 从非阻塞 socket 中读取请求数据；
- 解析 HTTP 请求行、请求头和请求体；
- 根据请求路径定位静态资源；
- 生成 HTTP 响应报文；
- 使用 `mmap + writev` 返回静态文件；
- 支持 HTTP Keep-Alive 连接复用；
- 提供 `/metrics` 监控接口；
- 配合定时器模块维护连接活跃状态。

## HTTP 解析设计

模块采用状态机解析 HTTP 请求。主状态机包含三个阶段：

```cpp
CHECK_STATE_REQUESTLINE
CHECK_STATE_HEADER
CHECK_STATE_CONTENT
```

处理流程如下：

```text
read socket
    ↓
parse request line
    ↓
parse headers
    ↓
parse body if needed
    ↓
dispatch request
    ↓
build response
```

请求行用于提取方法、URL 和协议版本；请求头用于识别 `Connection`、`Content-Length`、`Host` 等字段；请求体目前仅完成基础读取和完整性判断。

## 请求处理结果

模块通过 `HTTP_CODE` 描述请求解析和资源处理结果：

```cpp
NO_REQUEST
GET_REQUEST
BAD_REQUEST
NO_RESOURCE
FORBIDDEN_REQUEST
FILE_REQUEST
METRICS_REQUEST
INTERNAL_ERROR
CLOSED_CONNECTION
```

其中：

- `FILE_REQUEST` 表示静态资源命中；
- `METRICS_REQUEST` 表示命中内置监控接口；
- `NO_RESOURCE`、`FORBIDDEN_REQUEST`、`BAD_REQUEST` 会生成对应错误响应。

## 静态资源响应

静态资源根目录为：

```cpp
const char* doc_root = "./root";
```

访问 `/` 时会映射到 `/index.html`。模块会将请求路径拼接到静态资源根目录下，并通过 `stat` 判断文件是否存在、是否可读以及是否为目录。

为降低文件响应开销，静态文件使用：

- `mmap`：将文件映射到进程地址空间；
- `writev`：将响应头和文件内容作为两个缓冲区一次性写出。

该方案减少了显式文件读取和多次写调用，适合当前静态资源服务场景。

## Keep-Alive 处理

当响应发送完成后：

- 若请求包含 `Connection: keep-alive`，连接对象只重置请求解析状态，并重新监听 `EPOLLIN`；
- 若不保持连接，则返回失败状态，由主循环关闭 fd。

连接复用过程中不会重新执行 `init()`，避免对已注册 fd 重复执行 `EPOLL_CTL_ADD`，同时避免活跃连接数统计异常。

## 监控接口

模块内置 `/metrics` 接口，用于输出运行时指标：

```text
active_connections
total_requests
success_requests
failed_requests
bytes_sent
```

指标采用原子变量维护，便于在多线程请求处理场景下安全更新。

## 安全处理

当前实现加入了基础路径穿越防护：当 URL 中包含 `..` 时直接返回 `403 Forbidden`。该策略能够覆盖常见非法路径访问，但仍属于基础防护，后续可以进一步引入标准路径规范化逻辑。


