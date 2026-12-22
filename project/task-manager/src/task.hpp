#pragma once

#include <string>

namespace taskmgr {

struct Task {
    int id = 0;
    bool done = false;
    std::string title;
};

}  // namespace taskmgr