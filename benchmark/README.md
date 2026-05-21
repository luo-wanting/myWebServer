# 压测模块

`benchmark/` 目录存放项目压测脚本，用于快速执行固定场景的性能测试，并辅助记录吞吐、延迟和错误情况。

## 模块文件

```text
benchmark/
└── run_wrk.sh
```

## 脚本功能

`run_wrk.sh` 基于 `wrk` 执行三组默认压测：

```bash
wrk -t2 -c100 -d30s http://127.0.0.1:8080/
wrk -t4 -c500 -d30s http://127.0.0.1:8080/
wrk -t8 -c1000 -d30s http://127.0.0.1:8080/
```

压测结束后，脚本会请求 `/metrics`，输出服务端运行指标。

## 环境变量

脚本支持通过环境变量调整目标地址和持续时间：

```bash
HOST=127.0.0.1 PORT=8080 PATH_URL=/index.html DURATION=60s ./benchmark/run_wrk.sh
```

参数说明：

| 变量 | 默认值 | 说明 |
| --- | --- | --- |
| `HOST` | `127.0.0.1` | 目标服务器地址 |
| `PORT` | `8080` | 目标端口 |
| `PATH_URL` | `/` | 请求路径 |
| `DURATION` | `30s` | 单组压测持续时间 |

## 输出指标

压测结果主要关注：

- `Requests/sec`：每秒请求数；
- `Latency Avg`：平均延迟；
- `Latency Max`：最大延迟；
- `Socket errors`：连接、读写和超时错误；
- `Transfer/sec`：传输速率。

服务端 `/metrics` 用于补充观察：

- 活跃连接数；
- 请求总数；
- 成功请求数；
- 失败请求数；
- 累计发送字节数。

## 压测报告

完整压测环境、测试命令、结果记录和优化分析见：

```text
docs/benchmark.md
```

