# 命令行任务管理器（C++17 + SQLite）

C++ 主语言练习项目：用标准库和 SQLite 实现一个可持久化的任务管理器（CLI + HTTP 接口），练习 STL、RAII、异常处理、数据库与构建流程。

## 功能（v2）

- 任务增删改查：`add` / `list` / `rm` / `edit`
- 完成状态切换：`done` / `undo`
- 截止日期：`add --due` / `due`，列表自动标记「已过期」「今天截止」
- 按标题搜索：`search <关键词>`（LIKE 子串匹配，通配符按字面处理）
- SQLite 持久化（带索引），`TASK_DB` 可指定数据库文件
- HTTP 接口：列表、创建、搜索、完成、删除、单条查询
- 输入校验与异常处理：空标题、非法日期、非法 id、参数错误都有明确错误信息
- 统一 UTF-8（Windows 下 argv 宽字符转换 + 控制台 UTF-8）

## 目录结构

```text
task-manager/
├─ src/
│  ├─ task.hpp              # Task 结构体
│  ├─ task_store.hpp/.cpp   # SQLite 存储层（校验、搜索、截止日期）
│  ├─ http_app.hpp/.cpp     # HTTP 路由与 JSON（纯函数，可单测）
│  ├─ http_server.cpp       # 极简 HTTP 服务（socket accept 循环）
│  └─ main.cpp              # CLI（单次命令 + 交互模式）
├─ tests/
│  ├─ test_task_store.cpp   # 存储层测试（7 组）
│  └─ test_http.cpp         # HTTP 路由测试
├─ third_party/sqlite3/     # SQLite 3.50.4 amalgamation（公开领域源码）
├─ Makefile
├─ CMakeLists.txt
└─ README.md
```

## 构建

需要 g++（C++17）、gcc 与 MinGW make。SQLite 源码已随仓库提供（`third_party/sqlite3/`），无需额外安装。

### Make

```bash
cd project/task-manager
mingw32-make          # 生成 build/task_manager 与 build/task_http
mingw32-make test     # 编译并运行全部测试
```

> Linux/macOS 下把 `mingw32-make` 换成 `make`。
> 若没有 `third_party/sqlite3/sqlite3.c`，Makefile 会回退链接 conda 的 sqlite3（见 `CONDA_DIR`）。

### CMake（已用 CMake 4.5.2 验证）

```bash
cd project/task-manager
cmake -S . -B build-cmake -G "MinGW Makefiles"
cmake --build build-cmake
ctest --test-dir build-cmake --output-on-failure
```

## CLI 使用

```bash
./build/task_manager                                    # 交互模式
./build/task_manager add "买牛奶" --due 2026-12-31      # 新增（可带截止日期）
./build/task_manager list                               # 列出（自动标记过期/今天截止）
./build/task_manager done 1                             # 标记完成
./build/task_manager undo 1
./build/task_manager edit 1 "买酸奶"                    # 修改标题
./build/task_manager due 1 2027-01-15                   # 修改截止日期（none 清除）
./build/task_manager search 牛奶                        # 搜索
./build/task_manager rm 1                               # 删除
```

数据库文件默认是当前目录的 `tasks.db`，可用环境变量 `TASK_DB` 指定。

## HTTP 服务

```bash
TASK_DB=tasks.db ./build/task_http --port 8080
# 默认只监听 127.0.0.1；需要对外提供时显式加 --host 0.0.0.0
```

### 端点

| 方法 | 路径 | 说明 |
|---|---|---|
| GET | `/health` | 健康检查 |
| GET | `/tasks` | 任务列表 |
| POST | `/tasks` | 创建任务，body：`{"title":"...","due_date":"YYYY-MM-DD"}`（due_date 可选） |
| GET | `/tasks/search?q=关键词` | 按标题搜索（URL 编码） |
| GET | `/tasks/{id}` | 单条查询 |
| POST | `/tasks/{id}/done` | 标记完成 |
| DELETE | `/tasks/{id}` | 删除任务 |

状态码约定：200 成功、201 创建成功、400 参数/校验错误、404 任务或路由不存在、405 方法不支持、500 内部错误。

示例：

```bash
curl http://127.0.0.1:8080/health
curl -X POST http://127.0.0.1:8080/tasks -H "Content-Type: application/json" \
     -d '{"title":"buy milk","due_date":"2026-12-31"}'
curl http://127.0.0.1:8080/tasks
curl "http://127.0.0.1:8080/tasks/search?q=milk"
curl -X POST http://127.0.0.1:8080/tasks/1/done
curl -X DELETE http://127.0.0.1:8080/tasks/1
```

## 数据库

```sql
CREATE TABLE IF NOT EXISTS tasks (
    id       INTEGER PRIMARY KEY AUTOINCREMENT,
    title    TEXT NOT NULL,
    done     INTEGER NOT NULL DEFAULT 0,
    due_date TEXT NOT NULL DEFAULT ''
);
CREATE INDEX IF NOT EXISTS idx_tasks_due_date ON tasks(due_date);
CREATE INDEX IF NOT EXISTS idx_tasks_done ON tasks(done);
```

- 使用参数绑定（`sqlite3_bind_*`）防止 SQL 注入
- 搜索时转义 `%` `_` `\`，通配符按字面匹配
- 日期校验包含格式、范围与大小月/闰年判断

## 测试

- `tests/test_task_store.cpp`：id 分配、重新打开后的持久化、删除、完成切换、标题校验、日期校验、搜索（共 7 组）
- `tests/test_http.cpp`：健康检查、创建/校验失败、列表、搜索、完成、单条查询、删除、404、JSON 转义、响应序列化

## 设计说明

- 存储层用 RAII 管理 `sqlite3*` 与预编译语句（`Statement` 析构自动 finalize）
- HTTP 路由 `handle_request` 是纯函数（请求文本 → 响应），不依赖 socket，便于测试
- 服务端单线程串行处理，适合学习与小规模使用；默认仅绑定本机地址
- 无第三方 JSON 库：请求体用简单字段提取，响应用转义函数手工拼接

## 后续可做

- 任务标签/优先级
- 截止日期排序与筛选（`/tasks?due_before=...`）
- 多线程或线程池处理请求
- 基本的 Token 鉴权
