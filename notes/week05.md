# Week 05 学习记录

日期：2026-12-22 ～ 2026-12-28

## 本周目标（对照《学习计划-2026-12》第 5 周）

- [x] C++ 主语言：STL 容器、RAII、异常处理、CMake（动手实践）
- [x] 完成任务管理器 v1：
  - [x] 增删改查任务
  - [x] 文件保存与加载
  - [x] 输入校验与异常处理
  - [x] 至少 5 个单元测试（实际 7 组断言测试）
- [x] 项目代码放入 `project/task-manager/`，附 README
- [x] 安装 CMake 并验证 CMake 构建
- [x] 操作系统课：程序与内存部分笔记（`notes/OS-程序与内存.md`）
- [ ] 数据结构：线性表、栈、队列；Hot 100 完成 15–20 道（待自己练习）
- [x] 提前完成第 6 周核心内容：任务管理器 v2（SQLite + 截止日期 + 搜索 + HTTP 接口）

## 做了什么

### 1. 命令行任务管理器 v1

- 位置：`project/task-manager/`
- 存储：TSV 文本文件（每行 `id<TAB>done<TAB>title`），每次修改自动保存
- 命令：`list / add / done / undo / rm / edit`，支持单次命令与交互模式
- 校验：空标题拒绝、id 必须正整数、损坏文件报出行号
- 测试：`tests/test_task_store.cpp` 7 组断言，全部通过

### 2. CMake 安装与验证

- winget 安装 CMake 4.5.2（`Kitware.CMake`），PATH 需新开终端生效
- 同时提供 Makefile（`mingw32-make`）与 CMakeLists.txt 两种构建方式
- CMake 配置命令：`cmake -S . -B build-cmake -G "MinGW Makefiles"`
- 验证结果：configure → build → ctest 全部通过

### 3. 操作系统课笔记

- 文件：`notes/OS-程序与内存.md`
- 来源：蒋炎岩《操作系统原理》2026 虚拟化部分 lect5–lect7、lect9–lect11
- 要点：状态机视角的程序与进程、fork/execve、地址空间与虚拟内存、mmap、Everything is a File、C 标准库、ELF 链接与加载
- 结合项目写了「字节与编码」「悬垂引用」等联系

### 4. 任务管理器 v2（第 6 周内容提前完成）

- 存储迁移到 SQLite（3.50.4 amalgamation 内置源码，参数绑定、`LIKE` 通配符转义、索引）
- 截止日期：`add --due` / `due`，格式与闰年校验，列表自动标「已过期」「今天截止」
- 搜索：`search <关键词>`
- HTTP 服务 `task_http`：
  - `GET /health`
  - `GET /tasks`、`POST /tasks`、`GET /tasks/{id}`、`DELETE /tasks/{id}`
  - `GET /tasks/search?q=`
  - `POST /tasks/{id}/done`
  - 默认只监听 127.0.0.1，状态码 200/201/400/404/405/500
- 测试：`test_task_store` 7 组 + `test_http` 路由测试；Make、CMake 均 2/2 通过
- 冒烟：CLI 与 curl 实测全部端点

## 验证结果

| 检查项 | 结果 |
|---|---|
| `mingw32-make test` | 全部通过（2 个测试程序） |
| `ctest --test-dir build-cmake` | 2/2 passed |
| CLI 冒烟（过期/今天/搜索/改期） | 正常 |
| HTTP 冒烟（health/create/list/search/done/delete/404/400） | 正常 |
| GitHub Actions CI | 通过 |

## 问题与经验

### 命名空间 `tm` 与 C 的 `struct tm` 冲突

- 现象：编译报 `namespace tm` 与 `struct tm` 冲突
- 原因：`<chrono>` 间接包含的 C 头文件声明了 `struct tm`，同一作用域下命名空间和结构体不能同名
- 解决：改名为 `taskmgr`

### 悬垂引用（测试抓到的真实 bug）

- 现象：`add()` 返回 `vector` 元素引用，连续两次 `add` 触发扩容后，第一个引用指向已释放内存，`first.id` 断言失败
- 解决：`add()` 改为按值返回 `Task`，从设计上避免悬垂引用
- 经验：容器扩容会使元素引用/迭代器失效；接口不要轻易暴露内部元素引用

### Windows 下中文编码（GBK vs UTF-8）

- 现象：中文标题存入文件后是 GBK 字节，终端和跨工具显示乱码
- 原因：CRT 把 argv 转成了 ANSI（GBK）；文件流默认文本模式产生 CRLF
- 解决：`CommandLineToArgvW` 取宽字符命令行再转 UTF-8；`SetConsoleCP/OutputCP(CP_UTF8)`；文件以 binary 模式读写保留 LF
- 补充：Windows 原生 curl 的 `-d` 参数同样会被转成 GBK，测试中文 JSON 请求应使用 UTF-8 文件体 `--data-binary @file`

### 构建工具链细节

- `make` 不在 PATH，MinGW 环境用 `mingw32-make`
- Makefile 在 Windows 下给 g++ 传路径要写 `E:/APP/conda` 风格，`/e/APP/...` 在 cmd recipe 中不识别
- `CC` 内置默认值 `cc` 不可用，显式设为 `gcc` 编译 SQLite C 源码
- CMake 在 Windows + MinGW 需 `-G "MinGW Makefiles"`

### SQLite 依赖处理

- sqlite.org 下载 amalgamation 很慢（2.8MB 耗时数分钟），改用长超时后台下载
- 期间用本机 conda 的 sqlite3.h + sqlite3.lib 验证了 MinGW 可以直接链接（版本 3.45.3）
- 最终把 SQLite 3.50.4 源码放入 `third_party/sqlite3/`，仓库增加约 9.6MB，换取「克隆即构建」

### 手写 HTTP 与 JSON 的取舍

- 不引入第三方库：Winsock2/POSIX socket 做极简 HTTP，JSON 用字段提取 + 转义函数
- 路由处理抽成纯函数 `handle_request`，不依赖 socket，测试直接调用即可
- 局限性：单线程、无 HTTPS、无鉴权；请求体解析只支持字符串字段

## 下周（第 6 周）计划

- [ ] 数据结构：树、查找、排序；Hot 100 再完成 15–20 道
- [ ] 任务管理器 v2 周总结与文档收尾（可补：标签/优先级、按日期筛选）
- [ ] Docker 验证（如安装 Docker Desktop 后补做第 4 周待办）
- [ ] 开始准备第 7–8 周：简历 LaTeX 与项目打磨

> 数据统计：本周新增 C++ 源码与测试约 1500 行（不含 SQLite 第三方源码），2 个可执行程序，2 组测试程序。
