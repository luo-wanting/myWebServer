# 静态资源目录

`root/` 是服务器的静态资源根目录，用于存放可通过 HTTP 访问的文件。

## 目录内容

```text
root/
├── README.md
└── index.html
```

## 访问映射

请求路径与本地文件的映射关系如下：

```text
GET /              -> root/index.html
GET /index.html    -> root/index.html
```

服务器在处理静态资源请求时，会将 URL 拼接到 `doc_root` 后查找本地文件。

## 构建处理

CMake 构建完成后会将 `root/` 复制到可执行文件所在目录：

```text
root/ -> build/root/
```

因此在 `build/` 目录下运行服务器时，仍可以直接访问静态资源。

## 安全限制

HTTP 模块对包含 `..` 的路径进行拦截，避免直接访问静态资源目录之外的文件。非法路径会返回：

```text
403 Forbidden
```

该防护属于基础路径穿越检查，后续可以进一步引入路径规范化和目录边界校验。

