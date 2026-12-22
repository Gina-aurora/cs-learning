# 命令行任务管理器（C++17）

第 5 周 C++ 主语言练习项目：用标准库实现一个可持久化的任务管理器，练习 STL 容器、异常处理、RAII 与构建流程。

## 功能（v1）

- 任务增删改查：`add` / `list` / `rm` / `edit`
- 完成状态切换：`done` / `undo`
- 文件持久化：每次修改自动保存，启动时自动加载
- 输入校验与异常处理：标题非空、id 必须是正整数、数据文件损坏时报出行号
- 交互模式与单次命令两种用法

## 构建

需要 g++（C++17）。两种方式任选：

### Make（本机已验证）

```bash
cd project/task-manager
make          # 生成 build/task_manager
make test     # 编译并运行测试
```

### CMake（已安装 CMake 4.5.2 并验证）

```bash
cd project/task-manager
cmake -S . -B build-cmake -G "MinGW Makefiles"
cmake --build build-cmake
ctest --test-dir build-cmake --output-on-failure
```

> Windows 下使用 MinGW 工具链时需显式指定 `-G "MinGW Makefiles"`；
> 安装 CMake 后新开终端或重新加载 PATH 才能直接使用 `cmake` 命令。

## 使用

```bash
./build/task_manager                   # 交互模式
./build/task_manager add "买牛奶"      # 新增
./build/task_manager list              # 列出
./build/task_manager done 1            # 标记完成
./build/task_manager undo 1            # 取消完成
./build/task_manager edit 1 "买酸奶"   # 修改标题
./build/task_manager rm 1              # 删除
```

数据文件默认是当前目录的 `tasks.tsv`，可用环境变量 `TASK_FILE` 指定：

```bash
TASK_FILE=/tmp/my-tasks.tsv ./build/task_manager add "测试"
```

## 数据格式

每行一条任务，字段以制表符分隔：

```text
id<TAB>done(0/1)<TAB>title
```

- 标题中的制表符与换行会被替换为空格，首尾空白会被去掉
- 文件损坏（字段缺失、id 非正整数、状态非 0/1）时加载失败，并提示具体行号
- 编码统一为 UTF-8（Windows 下通过宽字符命令行转换，避免中文被存成 GBK），换行为 LF

## 测试

`tests/test_task_store.cpp` 使用断言宏，无第三方依赖，覆盖：

1. 新增任务自动分配递增 id
2. 保存后重新加载的字段一致性（含 done 状态）
3. 删除任务与删除不存在 id 的异常
4. 完成状态切换与异常
5. 修改标题、空标题校验
6. 损坏文件的解析异常（带行号）
7. 标题中制表符的规范化

## 设计说明

- `TaskStore` 持有任务列表与文件路径；修改成功后立即 `save()`，保证崩溃前数据已落盘
- `load()` 对每行做严格校验，错误信息带行号，便于定位坏数据
- 文件流使用 RAII，析构自动关闭；异常以标准异常类型抛出（`invalid_argument` / `out_of_range` / `runtime_error`）

## 后续（v2）

- 任务截止日期与简单提醒
- 按标题/日期搜索
- 标签或优先级
- 迁移到 SQLite + HTTP 接口（第 6 周计划）