#include "task_store.hpp"

#include <algorithm>
#include <fstream>
#include <sstream>
#include <stdexcept>
#include <utility>

namespace taskmgr {
namespace {

std::string trim(const std::string& text) {
    const auto begin = text.find_first_not_of(" \t\r\n");
    if (begin == std::string::npos) {
        return {};
    }
    const auto end = text.find_last_not_of(" \t\r\n");
    return text.substr(begin, end - begin + 1);
}

}  // namespace

TaskStore::TaskStore(std::string path) : path_(std::move(path)) {}

void TaskStore::load() {
    tasks_.clear();
    next_id_ = 1;

    std::ifstream in(path_, std::ios::binary);
    if (!in) {
        return;  // 文件不存在视为空列表
    }

    std::string line;
    int line_no = 0;
    while (std::getline(in, line)) {
        ++line_no;
        if (line.empty()) {
            continue;
        }

        std::istringstream fields(line);
        std::string id_text;
        std::string done_text;
        std::string title;
        if (!std::getline(fields, id_text, '\t') ||
            !std::getline(fields, done_text, '\t') ||
            !std::getline(fields, title)) {
            throw std::runtime_error("任务文件第 " + std::to_string(line_no) +
                                     " 行格式错误，应为 id<TAB>done<TAB>title");
        }

        int id = 0;
        try {
            id = std::stoi(id_text);
        } catch (const std::exception&) {
            throw std::runtime_error("任务文件第 " + std::to_string(line_no) +
                                     " 行 id 无效: " + id_text);
        }
        if (id <= 0) {
            throw std::runtime_error("任务文件第 " + std::to_string(line_no) +
                                     " 行 id 必须为正整数");
        }
        if (done_text != "0" && done_text != "1") {
            throw std::runtime_error("任务文件第 " + std::to_string(line_no) +
                                     " 行状态字段无效: " + done_text);
        }

        tasks_.push_back(Task{id, done_text == "1", title});
        next_id_ = std::max(next_id_, id + 1);
    }
}

void TaskStore::save() const {
    std::ofstream out(path_, std::ios::binary);
    if (!out) {
        throw std::runtime_error("无法写入任务文件: " + path_);
    }
    for (const auto& task : tasks_) {
        out << task.id << '\t' << (task.done ? 1 : 0) << '\t' << task.title << '\n';
    }
    if (!out) {
        throw std::runtime_error("写入任务文件失败: " + path_);
    }
}

Task TaskStore::add(const std::string& title) {
    Task task{next_id_++, false, normalize_title(title)};
    tasks_.push_back(task);
    save();
    return tasks_.back();  // 返回值拷贝，调用方不持有内部引用
}

void TaskStore::remove(int id) {
    tasks_.erase(find_it(id));
    save();
}

void TaskStore::set_done(int id, bool done) {
    require(id).done = done;
    save();
}

void TaskStore::rename(int id, const std::string& title) {
    require(id).title = normalize_title(title);
    save();
}

const Task* TaskStore::find(int id) const {
    const auto it = std::find_if(tasks_.begin(), tasks_.end(),
                                 [id](const Task& task) { return task.id == id; });
    return it == tasks_.end() ? nullptr : &*it;
}

Task& TaskStore::require(int id) {
    return *find_it(id);
}

std::vector<Task>::iterator TaskStore::find_it(int id) {
    const auto it = std::find_if(tasks_.begin(), tasks_.end(),
                                 [id](const Task& task) { return task.id == id; });
    if (it == tasks_.end()) {
        throw std::out_of_range("找不到 id 为 " + std::to_string(id) + " 的任务");
    }
    return it;
}

std::string TaskStore::normalize_title(const std::string& title) {
    std::string normalized = title;
    std::replace(normalized.begin(), normalized.end(), '\t', ' ');
    std::replace(normalized.begin(), normalized.end(), '\n', ' ');
    std::replace(normalized.begin(), normalized.end(), '\r', ' ');
    normalized = trim(normalized);
    if (normalized.empty()) {
        throw std::invalid_argument("任务标题不能为空");
    }
    return normalized;
}

}  // namespace taskmgr