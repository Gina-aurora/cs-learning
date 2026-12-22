#include "task_store.hpp"

#include <cctype>
#include <stdexcept>
#include <utility>

#include "sqlite3.h"

namespace taskmgr {
namespace {

constexpr const char* kSchema = R"SQL(
CREATE TABLE IF NOT EXISTS tasks (
    id       INTEGER PRIMARY KEY AUTOINCREMENT,
    title    TEXT NOT NULL,
    done     INTEGER NOT NULL DEFAULT 0,
    due_date TEXT NOT NULL DEFAULT ''
);
CREATE INDEX IF NOT EXISTS idx_tasks_due_date ON tasks(due_date);
CREATE INDEX IF NOT EXISTS idx_tasks_done ON tasks(done);
)SQL";

std::string trim(const std::string& text) {
    const auto begin = text.find_first_not_of(" \t\r\n");
    if (begin == std::string::npos) {
        return {};
    }
    const auto end = text.find_last_not_of(" \t\r\n");
    return text.substr(begin, end - begin + 1);
}

// RAII 封装预编译语句，析构时自动 sqlite3_finalize。
class Statement {
public:
    Statement(sqlite3* db, const std::string& sql) : db_(db) {
        if (sqlite3_prepare_v2(db_, sql.c_str(), -1, &stmt_, nullptr) != SQLITE_OK) {
            throw std::runtime_error(std::string("SQL 准备失败: ") + sqlite3_errmsg(db_));
        }
    }

    ~Statement() {
        if (stmt_ != nullptr) {
            sqlite3_finalize(stmt_);
        }
    }

    Statement(const Statement&) = delete;
    Statement& operator=(const Statement&) = delete;

    void bind_text(int index, const std::string& value) {
        if (sqlite3_bind_text(stmt_, index, value.c_str(),
                              static_cast<int>(value.size()), SQLITE_TRANSIENT) != SQLITE_OK) {
            throw std::runtime_error(std::string("绑定文本参数失败: ") + sqlite3_errmsg(db_));
        }
    }

    void bind_int(int index, int value) {
        if (sqlite3_bind_int(stmt_, index, value) != SQLITE_OK) {
            throw std::runtime_error(std::string("绑定整数参数失败: ") + sqlite3_errmsg(db_));
        }
    }

    // 有下一行返回 true，执行完毕返回 false，出错抛异常。
    bool step() {
        const int rc = sqlite3_step(stmt_);
        if (rc == SQLITE_ROW) {
            return true;
        }
        if (rc == SQLITE_DONE) {
            return false;
        }
        throw std::runtime_error(std::string("SQL 执行失败: ") + sqlite3_errmsg(db_));
    }

    int column_int(int column) const { return sqlite3_column_int(stmt_, column); }

    std::string column_text(int column) const {
        const auto* text = sqlite3_column_text(stmt_, column);
        return text != nullptr ? reinterpret_cast<const char*>(text) : "";
    }

    int last_insert_rowid() const { return static_cast<int>(sqlite3_last_insert_rowid(db_)); }

private:
    sqlite3* db_;
    sqlite3_stmt* stmt_ = nullptr;
};

Task read_task(const Statement& statement) {
    Task task;
    task.id = statement.column_int(0);
    task.title = statement.column_text(1);
    task.done = statement.column_int(2) != 0;
    task.due_date = statement.column_text(3);
    return task;
}

std::string escape_like(const std::string& keyword) {
    std::string escaped;
    escaped.reserve(keyword.size());
    for (char ch : keyword) {
        if (ch == '\\' || ch == '%' || ch == '_') {
            escaped += '\\';
        }
        escaped += ch;
    }
    return escaped;
}

bool is_leap_year(int year) {
    return (year % 4 == 0 && year % 100 != 0) || year % 400 == 0;
}

int days_in_month(int year, int month) {
    static const int kDays[] = {31, 28, 31, 30, 31, 30, 31, 31, 30, 31, 30, 31};
    if (month == 2 && is_leap_year(year)) {
        return 29;
    }
    return kDays[month - 1];
}

}  // namespace

TaskStore::TaskStore(std::string db_path) : db_path_(std::move(db_path)) {}

TaskStore::~TaskStore() {
    if (db_ != nullptr) {
        sqlite3_close(db_);
        db_ = nullptr;
    }
}

void TaskStore::open() {
    if (db_ != nullptr) {
        return;
    }
    if (sqlite3_open(db_path_.c_str(), &db_) != SQLITE_OK) {
        const std::string message = db_ != nullptr ? sqlite3_errmsg(db_) : "无法打开数据库";
        if (db_ != nullptr) {
            sqlite3_close(db_);
            db_ = nullptr;
        }
        throw std::runtime_error("打开数据库失败 (" + db_path_ + "): " + message);
    }

    char* error = nullptr;
    if (sqlite3_exec(db_, kSchema, nullptr, nullptr, &error) != SQLITE_OK) {
        const std::string message = error != nullptr ? error : "未知错误";
        sqlite3_free(error);
        throw std::runtime_error("初始化表结构失败: " + message);
    }
    sqlite3_exec(db_, "PRAGMA journal_mode=WAL;", nullptr, nullptr, nullptr);
}

std::vector<Task> TaskStore::list() const {
    if (db_ == nullptr) {
        throw std::runtime_error("数据库未打开");
    }
    Statement statement(db_, "SELECT id, title, done, due_date FROM tasks ORDER BY id");
    std::vector<Task> result;
    while (statement.step()) {
        result.push_back(read_task(statement));
    }
    return result;
}

std::optional<Task> TaskStore::find(int id) const {
    if (db_ == nullptr) {
        throw std::runtime_error("数据库未打开");
    }
    Statement statement(db_, "SELECT id, title, done, due_date FROM tasks WHERE id = ?");
    statement.bind_int(1, id);
    if (statement.step()) {
        return read_task(statement);
    }
    return std::nullopt;
}

Task TaskStore::add(const std::string& title, const std::string& due_date) {
    if (db_ == nullptr) {
        throw std::runtime_error("数据库未打开");
    }
    const std::string normalized = normalize_title(title);
    const std::string due = validate_due_date(due_date);

    Statement statement(db_, "INSERT INTO tasks (title, done, due_date) VALUES (?, 0, ?)");
    statement.bind_text(1, normalized);
    statement.bind_text(2, due);
    statement.step();
    return Task{statement.last_insert_rowid(), false, normalized, due};
}

void TaskStore::remove(int id) {
    require(id);
    Statement statement(db_, "DELETE FROM tasks WHERE id = ?");
    statement.bind_int(1, id);
    statement.step();
}

void TaskStore::set_done(int id, bool done) {
    require(id);
    Statement statement(db_, "UPDATE tasks SET done = ? WHERE id = ?");
    statement.bind_int(1, done ? 1 : 0);
    statement.bind_int(2, id);
    statement.step();
}

void TaskStore::rename(int id, const std::string& title) {
    require(id);
    const std::string normalized = normalize_title(title);
    Statement statement(db_, "UPDATE tasks SET title = ? WHERE id = ?");
    statement.bind_text(1, normalized);
    statement.bind_int(2, id);
    statement.step();
}

void TaskStore::set_due(int id, const std::string& due_date) {
    require(id);
    const std::string due = validate_due_date(due_date);
    Statement statement(db_, "UPDATE tasks SET due_date = ? WHERE id = ?");
    statement.bind_text(1, due);
    statement.bind_int(2, id);
    statement.step();
}

std::vector<Task> TaskStore::search(const std::string& keyword) const {
    if (db_ == nullptr) {
        throw std::runtime_error("数据库未打开");
    }
    if (keyword.empty()) {
        return list();
    }
    const std::string pattern = "%" + escape_like(keyword) + "%";
    Statement statement(
        db_,
        "SELECT id, title, done, due_date FROM tasks "
        "WHERE title LIKE ? ESCAPE '\\' ORDER BY id");
    statement.bind_text(1, pattern);
    std::vector<Task> result;
    while (statement.step()) {
        result.push_back(read_task(statement));
    }
    return result;
}

std::string TaskStore::normalize_title(const std::string& title) {
    std::string normalized = title;
    for (char& ch : normalized) {
        if (ch == '\t' || ch == '\n' || ch == '\r') {
            ch = ' ';
        }
    }
    normalized = trim(normalized);
    if (normalized.empty()) {
        throw std::invalid_argument("任务标题不能为空");
    }
    return normalized;
}

std::string TaskStore::validate_due_date(const std::string& due_date) {
    if (due_date.empty()) {
        return {};
    }
    if (due_date.size() != 10 || due_date[4] != '-' || due_date[7] != '-') {
        throw std::invalid_argument("日期格式应为 YYYY-MM-DD: " + due_date);
    }
    for (std::size_t i = 0; i < due_date.size(); ++i) {
        if (i == 4 || i == 7) {
            continue;
        }
        if (!std::isdigit(static_cast<unsigned char>(due_date[i]))) {
            throw std::invalid_argument("日期格式应为 YYYY-MM-DD: " + due_date);
        }
    }
    const int year = std::stoi(due_date.substr(0, 4));
    const int month = std::stoi(due_date.substr(5, 2));
    const int day = std::stoi(due_date.substr(8, 2));
    if (year < 1970 || month < 1 || month > 12) {
        throw std::invalid_argument("无效的日期: " + due_date);
    }
    if (day < 1 || day > days_in_month(year, month)) {
        throw std::invalid_argument("无效的日期: " + due_date);
    }
    return due_date;
}

bool TaskStore::exists(int id) const {
    Statement statement(db_, "SELECT 1 FROM tasks WHERE id = ?");
    statement.bind_int(1, id);
    return statement.step();
}

void TaskStore::require(int id) const {
    if (!exists(id)) {
        throw std::out_of_range("找不到 id 为 " + std::to_string(id) + " 的任务");
    }
}

}  // namespace taskmgr