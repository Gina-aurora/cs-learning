#include <cstdlib>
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

constexpr const char* kDefaultFile = "tasks.tsv";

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

void print_usage(const char* program) {
    std::cout << "用法: " << program << " [命令]\n"
              << "  不带命令时进入交互模式\n\n"
              << "命令:\n"
              << "  list                列出全部任务\n"
              << "  add <标题>          新增任务\n"
              << "  done <id>           标记完成\n"
              << "  undo <id>           标记未完成\n"
              << "  rm <id>             删除任务\n"
              << "  edit <id> <新标题>  修改标题\n"
              << "  help                显示帮助\n\n"
              << "环境变量 TASK_FILE 可指定数据文件（默认 tasks.tsv）。\n";
}

void print_tasks(const taskmgr::TaskStore& store) {
    if (store.tasks().empty()) {
        std::cout << "（暂无任务）\n";
        return;
    }
    for (const auto& task : store.tasks()) {
        std::cout << (task.done ? "[x] " : "[ ] ") << task.id << ". " << task.title
                  << '\n';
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

int run_command(taskmgr::TaskStore& store, const std::vector<std::string>& args) {
    if (args.empty()) {
        print_tasks(store);
        return 0;
    }

    const std::string& command = args[0];
    if (command == "list" || command == "ls") {
        print_tasks(store);
    } else if (command == "add") {
        if (args.size() < 2) {
            std::cerr << "错误: add 需要标题\n";
            return 1;
        }
        const auto& task = store.add(join_from(args, 1));
        std::cout << "已添加 #" << task.id << ": " << task.title << '\n';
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
    } else if (command == "help" || command == "-h" || command == "--help") {
        print_usage("task_manager");
    } else {
        std::cerr << "未知命令: " << command << '\n';
        print_usage("task_manager");
        return 1;
    }
    return 0;
}

int run_interactive(taskmgr::TaskStore& store) {
    std::cout << "任务管理器（输入 help 查看命令，quit 退出）\n";
    std::string line;
    while (true) {
        print_tasks(store);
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
            // 交互模式下 add/edit 的标题取整行剩余部分，允许空格。
            if (command == "add") {
                const auto pos = line.find(args[0]) + args[0].size();
                std::string title = line.substr(pos);
                std::istringstream tail(title);
                std::vector<std::string> with_title{"add"};
                std::string part;
                while (tail >> part) {
                    with_title.push_back(part);
                }
                if (with_title.size() >= 2) {
                    run_command(store, with_title);
                } else {
                    std::cerr << "错误: add 需要标题\n";
                }
            } else if (command == "edit") {
                const auto pos = line.find(args[0]) + args[0].size();
                std::istringstream tail(line.substr(pos));
                std::vector<std::string> with_title{"edit"};
                std::string part;
                while (tail >> part) {
                    with_title.push_back(part);
                }
                run_command(store, with_title);
            } else {
                run_command(store, args);
            }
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
    const char* from_env = std::getenv("TASK_FILE");
    const std::string path = from_env != nullptr ? from_env : kDefaultFile;

    taskmgr::TaskStore store(path);
    try {
        store.load();
    } catch (const std::exception& e) {
        std::cerr << "加载任务失败: " << e.what() << '\n';
        return 1;
    }

    if (args.size() <= 1) {
        return run_interactive(store);
    }

    const std::vector<std::string> command_args(args.begin() + 1, args.end());
    try {
        return run_command(store, command_args);
    } catch (const std::exception& e) {
        std::cerr << "错误: " << e.what() << '\n';
        return 1;
    }
}