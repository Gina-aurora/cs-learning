#pragma once

#include <string>
#include <vector>

#include "task.hpp"

namespace taskmgr {

// 任务存储：内存中的任务列表 + 简单的文本文件持久化。
//
// 文件格式（每行一条任务，字段以制表符分隔）：
//   id <TAB> done(0/1) <TAB> title
class TaskStore {
public:
    explicit TaskStore(std::string path);

    const std::vector<Task>& tasks() const { return tasks_; }

    // 从文件加载；文件不存在视为空列表。
    // 文件内容损坏时抛出 std::runtime_error，并带上行号。
    void load();

    // 保存到文件；失败时抛出 std::runtime_error。
    void save() const;

    // 以下修改操作成功后会自动保存。add 返回值拷贝，避免调用方持有失效引用。
    Task add(const std::string& title);
    void remove(int id);
    void set_done(int id, bool done);
    void rename(int id, const std::string& title);

    // 找不到返回 nullptr。
    const Task* find(int id) const;

private:
    Task& require(int id);
    std::vector<Task>::iterator find_it(int id);

    static std::string normalize_title(const std::string& title);

    std::string path_;
    std::vector<Task> tasks_;
    int next_id_ = 1;
};

}  // namespace taskmgr