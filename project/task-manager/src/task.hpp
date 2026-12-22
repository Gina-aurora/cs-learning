#pragma once

#include <string>

namespace taskmgr {

struct Task {
    int id = 0;
    bool done = false;
    std::string title;
    std::string due_date;  // YYYY-MM-DD，空字符串表示未设置
};

}  // namespace taskmgr