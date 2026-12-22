#include <cstdio>
#include <cstdlib>
#include <ctime>
#include <cwchar>
#include <iostream>
#include <sstream>
#include <string>
#include <vector>

#ifdef _WIN32
#include <windows.h>
#endif

#include "task_store.hpp"

namespace {

constexpr const char* kDefaultDb = "tasks.db";

// 统一用 UTF-8 处理输入：Windows 下 argv 默认被转成 ANSI（GBK），
// 这里改为从宽字符命令行读取再转 UTF-8，保证中文标题存取一致。
std::vector<std::string> collect_args(int argc, char** argv) {
#ifdef _WIN32
    (void)argc;
    (void)argv;
    int wide_argc = 0;
    LPWSTR* wide_argv = CommandLineToArgvW(GetCommandLineW(), &wide_argc);
    std::vector<std::string> args;
    if (wide_argv == nullptr) {
        return {"task_manager"};
    }
    args.reserve(static_cast<std::size_t>(wide_argc));
    for (int i = 0; i < wide_argc; ++i) {
        const int length = static_cast<int>(std::wcslen(wide_argv[i]));
        int size = WideCharToMultiByte(CP_UTF8, 0, wide_argv[i], length, nullptr, 0,
                                       nullptr, nullptr);
        std::string item(static_cast<std::size_t>(size), '\0');
        if (size > 0) {
            WideCharToMultiByte(CP_UTF8, 0, wide_argv[i], length, item.data(), size,
                                nullptr, nullptr);
        }
        args.push_back(item);
    }
    LocalFree(wide_argv);
    return args;
#else
    return std::vector<std::string>(argv, argv + argc);
#endif
}

std::string today_string() {
    const std::time_t now = std::time(nullptr);
    std::tm local{};
#ifdef _WIN32
    localtime_s(&local, &now);
#else
    localtime_r(&now, &local);
#endif
    char buffer[11];
    std::snprintf(buffer, sizeof(buffer), "%04d-%02d-%02d", local.tm_year + 1900,
                  local.tm_mon + 1, local.tm_mday);
    return buffer;
}

void print_usage() {
    std::cout << "用法: task_manager [命令]\n"
              << "  不带命令时进入交互模式\n\n"
              << "命令:\n"
              << "  list                         列出全部任务\n"
              << "  add <标题> [--due YYYY-MM-DD] 新增任务（可带截止日期）\n"
              << "  done <id>                    标记完成\n"
              << "  undo <id>                    标记未完成\n"
              << "  rm <id>                      删除任务\n"
              << "  edit <id> <新标题>           修改标题\n"
              << "  due <id> <YYYY-MM-DD|none>   设置/清除截止日期\n"
              << "  search <关键词>              按标题搜索\n"
              << "  help                         显示帮助\n\n"
              << "环境变量 TASK_DB 可指定数据库文件（默认 tasks.db）。\n";
}

std::string due_note(const taskmgr::Task& task, const std::string& today) {
    if (task.due_date.empty()) {
        return {};
    }
    if (task.done) {
        return "（截止 " + task.due_date + "）";
    }
    if (task.due_date < today) {
        return "【已过期 " + task.due_date + "】";
    }
    if (task.due_date == today) {
        return "【今天截止】";
    }
    return "（截止 " + task.due_date + "）";
}

void print_tasks(const std::vector<taskmgr::Task>& tasks) {
    if (tasks.empty()) {
        std::cout << "（没有任务）\n";
        return;
    }
    const std::string today = today_string();
    for (const auto& task : tasks) {
        std::cout << (task.done ? "[x] " : "[ ] ") << task.id << ". " << task.title;
        const std::string note = due_note(task, today);
        if (!note.empty()) {
            std::cout << ' ' << note;
        }
        std::cout << '\n';
    }
}

int parse_id(const std::string& text) {
    std::size_t consumed = 0;
    int id = 0;
    try {
        id = std::stoi(text, &consumed);
    } catch (const std::exception&) {
        throw std::invalid_argument("id 必须是数字: " + text);
    }
    if (consumed != text.size() || id <= 0) {
        throw std::invalid_argument("id 必须是正整数: " + text);
    }
    return id;
}

std::string join_from(const std::vector<std::string>& args, std::size_t start) {
    std::string joined;
    for (std::size_t i = start; i < args.size(); ++i) {
        if (!joined.empty()) {
            joined += ' ';
        }
        joined += args[i];
    }
    return joined;
}

// 解析 add 参数：标题 + 可选 --due <日期>
void parse_add_args(const std::vector<std::string>& args, std::string& title,
                    std::string& due_date) {
    std::vector<std::string> title_parts;
    due_date.clear();
    for (std::size_t i = 1; i < args.size(); ++i) {
        if (args[i] == "--due") {
            if (i + 1 >= args.size()) {
                throw std::invalid_argument("--due 后面需要日期 YYYY-MM-DD");
            }
            due_date = args[++i];
        } else {
            title_parts.push_back(args[i]);
        }
    }
    std::string joined;
    for (const auto& part : title_parts) {
        if (!joined.empty()) {
            joined += ' ';
        }
        joined += part;
    }
    title = joined;
}

int run_command(taskmgr::TaskStore& store, const std::vector<std::string>& args) {
    if (args.empty()) {
        print_tasks(store.list());
        return 0;
    }

    const std::string& command = args[0];
    if (command == "list" || command == "ls") {
        print_tasks(store.list());
    } else if (command == "add") {
        std::string title;
        std::string due_date;
        parse_add_args(args, title, due_date);
        if (title.empty()) {
            std::cerr << "错误: add 需要标题\n";
            return 1;
        }
        const auto task = store.add(title, due_date);
        std::cout << "已添加 #" << task.id << ": " << task.title;
        if (!task.due_date.empty()) {
            std::cout << "（截止 " << task.due_date << "）";
        }
        std::cout << '\n';
    } else if (command == "done" || command == "undo") {
        if (args.size() < 2) {
            std::cerr << "错误: " << command << " 需要 id\n";
            return 1;
        }
        const int id = parse_id(args[1]);
        store.set_done(id, command == "done");
        std::cout << (command == "done" ? "已完成 #" : "已恢复 #") << id << '\n';
    } else if (command == "rm") {
        if (args.size() < 2) {
            std::cerr << "错误: rm 需要 id\n";
            return 1;
        }
        const int id = parse_id(args[1]);
        store.remove(id);
        std::cout << "已删除 #" << id << '\n';
    } else if (command == "edit") {
        if (args.size() < 3) {
            std::cerr << "错误: edit 需要 id 和新标题\n";
            return 1;
        }
        const int id = parse_id(args[1]);
        store.rename(id, join_from(args, 2));
        std::cout << "已更新 #" << id << '\n';
    } else if (command == "due") {
        if (args.size() < 3) {
            std::cerr << "错误: due 需要 id 和日期（YYYY-MM-DD 或 none）\n";
            return 1;
        }
        const int id = parse_id(args[1]);
        const std::string date = (args[2] == "none" || args[2] == "-") ? "" : args[2];
        store.set_due(id, date);
        std::cout << "已更新 #" << id << " 的截止日期为 " << (date.empty() ? "无" : date)
                  << '\n';
    } else if (command == "search") {
        if (args.size() < 2) {
            std::cerr << "错误: search 需要关键词\n";
            return 1;
        }
        print_tasks(store.search(join_from(args, 1)));
    } else if (command == "help" || command == "-h" || command == "--help") {
        print_usage();
    } else {
        std::cerr << "未知命令: " << command << '\n';
        print_usage();
        return 1;
    }
    return 0;
}

int run_interactive(taskmgr::TaskStore& store) {
    std::cout << "任务管理器（输入 help 查看命令，quit 退出）\n";
    std::string line;
    while (true) {
        print_tasks(store.list());
        std::cout << "> " << std::flush;
        if (!std::getline(std::cin, line)) {
            std::cout << '\n';
            break;
        }

        std::istringstream input(line);
        std::vector<std::string> args;
        std::string word;
        while (input >> word) {
            args.push_back(word);
        }
        if (args.empty()) {
            continue;
        }
        const std::string& command = args[0];
        if (command == "quit" || command == "exit" || command == "q" || command == "0") {
            break;
        }

        try {
            run_command(store, args);
        } catch (const std::exception& e) {
            std::cerr << "错误: " << e.what() << '\n';
        }
        std::cout << '\n';
    }
    return 0;
}

}  // namespace

int main(int argc, char** argv) {
#ifdef _WIN32
    SetConsoleOutputCP(CP_UTF8);
    SetConsoleCP(CP_UTF8);
#endif

    const std::vector<std::string> args = collect_args(argc, argv);
    const char* from_env = std::getenv("TASK_DB");
    const std::string path = from_env != nullptr ? from_env : kDefaultDb;

    try {
        taskmgr::TaskStore store(path);
        store.open();

        if (args.size() <= 1) {
            return run_interactive(store);
        }
        const std::vector<std::string> command_args(args.begin() + 1, args.end());
        return run_command(store, command_args);
    } catch (const std::exception& e) {
        std::cerr << "错误: " << e.what() << '\n';
        return 1;
    }
}