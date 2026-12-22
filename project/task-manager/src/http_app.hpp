#pragma once

#include <string>

#include "task_store.hpp"

namespace taskmgr {

struct HttpResponse {
    int status = 200;
    std::string content_type = "application/json; charset=utf-8";
    std::string body;
};

// 纯函数式路由：不涉及 socket，便于单元测试。
HttpResponse handle_request(TaskStore& store, const std::string& method,
                            const std::string& target, const std::string& body);

// 把响应序列化为 HTTP/1.1 文本。
std::string to_http_string(const HttpResponse& response);

}  // namespace taskmgr