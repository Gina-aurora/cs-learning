#pragma once

#include <optional>
#include <string>
#include <vector>

#include "task.hpp"

struct sqlite3;  // 前向声明，避免头文件暴露 sqlite3.h

namespace taskmgr {

// 任务存储（v2）：基于 SQLite 的持久化。
//
// 表结构见 task_store.cpp 中的 SCHEMA：
//   tasks(id INTEGER PRIMARY KEY AUTOINCREMENT,
//         title TEXT NOT NULL, done INTEGER NOT NULL DEFAULT 0,
//         due_date TEXT NOT NULL DEFAULT '')
class TaskStore {
public:
    explicit TaskStore(std::string db_path);
    ~TaskStore();

    TaskStore(const TaskStore&) = delete;
    TaskStore& operator=(const TaskStore&) = delete;

    // 打开数据库并建表（文件不存在则创建）；失败抛 runtime_error。
    void open();

    std::vector<Task> list() const;
    std::optional<Task> find(int id) const;

    // 修改操作；失败时抛异常（invalid_argument / out_of_range / runtime_error）。
    Task add(const std::string& title, const std::string& due_date = "");
    void remove(int id);
    void set_done(int id, bool done);
    void rename(int id, const std::string& title);
    void set_due(int id, const std::string& due_date);

    // 按标题子串搜索（大小写对 ASCII 不敏感；通配符按字面匹配）。
    std::vector<Task> search(const std::string& keyword) const;

    // 校验与规范化（也供 HTTP 层复用）。
    static std::string normalize_title(const std::string& title);
    static std::string validate_due_date(const std::string& due_date);

private:
    bool exists(int id) const;
    void require(int id) const;

    std::string db_path_;
    sqlite3* db_ = nullptr;
};

}  // namespace taskmgr