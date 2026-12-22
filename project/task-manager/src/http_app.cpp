#include "http_app.hpp"

#include <cctype>
#include <cstdio>
#include <stdexcept>
#include <string>
#include <utility>
#include <vector>

namespace taskmgr {
namespace {

std::string json_escape(const std::string& text) {
    std::string out;
    out.reserve(text.size() + 8);
    for (char ch : text) {
        switch (ch) {
            case '"':
                out += "\\\"";
                break;
            case '\\':
                out += "\\\\";
                break;
            case '\n':
                out += "\\n";
                break;
            case '\r':
                out += "\\r";
                break;
            case '\t':
                out += "\\t";
                break;
            default:
                if (static_cast<unsigned char>(ch) < 0x20) {
                    char buffer[8];
                    std::snprintf(buffer, sizeof(buffer), "\\u%04x",
                                  static_cast<unsigned char>(ch));
                    out += buffer;
                } else {
                    out += ch;
                }
        }
    }
    return out;
}

std::string task_to_json(const Task& task) {
    return "{\"id\":" + std::to_string(task.id) +
           ",\"title\":\"" + json_escape(task.title) + "\"" +
           ",\"done\":" + (task.done ? "true" : "false") +
           ",\"due_date\":\"" + json_escape(task.due_date) + "\"}";
}

std::string tasks_to_json(const std::vector<Task>& tasks) {
    std::string out = "[";
    for (std::size_t i = 0; i < tasks.size(); ++i) {
        if (i > 0) {
            out += ',';
        }
        out += task_to_json(tasks[i]);
    }
    out += ']';
    return out;
}

HttpResponse error_response(int status, const std::string& message) {
    return HttpResponse{status, "application/json; charset=utf-8",
                        "{\"error\":\"" + json_escape(message) + "\"}"};
}

std::string url_decode(const std::string& text) {
    std::string out;
    out.reserve(text.size());
    for (std::size_t i = 0; i < text.size(); ++i) {
        const char ch = text[i];
        if (ch == '%' && i + 2 < text.size() &&
            std::isxdigit(static_cast<unsigned char>(text[i + 1])) &&
            std::isxdigit(static_cast<unsigned char>(text[i + 2]))) {
            const std::string hex = text.substr(i + 1, 2);
            out += static_cast<char>(std::stoi(hex, nullptr, 16));
            i += 2;
        } else if (ch == '+') {
            out += ' ';
        } else {
            out += ch;
        }
    }
    return out;
}

// 很朴素的 JSON 字符串字段提取：在 body 中找到 "key" : "value"。
bool json_get_string(const std::string& json, const std::string& key, std::string& out) {
    const std::string pattern = "\"" + key + "\"";
    std::size_t pos = json.find(pattern);
    if (pos == std::string::npos) {
        return false;
    }
    pos += pattern.size();
    while (pos < json.size() && std::isspace(static_cast<unsigned char>(json[pos]))) {
        ++pos;
    }
    if (pos >= json.size() || json[pos] != ':') {
        return false;
    }
    ++pos;
    while (pos < json.size() && std::isspace(static_cast<unsigned char>(json[pos]))) {
        ++pos;
    }
    if (pos >= json.size() || json[pos] != '"') {
        return false;
    }
    ++pos;
    out.clear();
    while (pos < json.size() && json[pos] != '"') {
        char ch = json[pos++];
        if (ch == '\\' && pos < json.size()) {
            const char escaped = json[pos++];
            switch (escaped) {
                case 'n':
                    out += '\n';
                    break;
                case 't':
                    out += '\t';
                    break;
                case 'r':
                    out += '\r';
                    break;
                default:
                    out += escaped;
                    break;
            }
        } else {
            out += ch;
        }
    }
    return pos < json.size();  // 找到结束引号才算完整
}

// 解析 /tasks/{id}[/action]，返回 id 和 action；失败返回 false。
bool parse_task_path(const std::string& path, int& id, std::string& action) {
    // path 形如 /tasks/12 或 /tasks/12/done
    if (path.rfind("/tasks/", 0) != 0) {
        return false;
    }
    const std::string rest = path.substr(7);
    const auto slash = rest.find('/');
    const std::string id_text = slash == std::string::npos ? rest : rest.substr(0, slash);
    action = slash == std::string::npos ? "" : rest.substr(slash + 1);
    if (id_text.empty()) {
        return false;
    }
    try {
        std::size_t consumed = 0;
        id = std::stoi(id_text, &consumed);
        return consumed == id_text.size() && id > 0;
    } catch (const std::exception&) {
        return false;
    }
}

std::vector<std::pair<std::string, std::string>> parse_query(const std::string& query) {
    std::vector<std::pair<std::string, std::string>> params;
    std::size_t start = 0;
    while (start <= query.size()) {
        const auto amp = query.find('&', start);
        const std::string item =
            amp == std::string::npos ? query.substr(start) : query.substr(start, amp - start);
        if (!item.empty()) {
            const auto eq = item.find('=');
            if (eq == std::string::npos) {
                params.emplace_back(url_decode(item), "");
            } else {
                params.emplace_back(url_decode(item.substr(0, eq)),
                                     url_decode(item.substr(eq + 1)));
            }
        }
        if (amp == std::string::npos) {
            break;
        }
        start = amp + 1;
    }
    return params;
}

}  // namespace

HttpResponse handle_request(TaskStore& store, const std::string& method,
                            const std::string& target, const std::string& body) {
    const auto question = target.find('?');
    const std::string path = question == std::string::npos ? target : target.substr(0, question);
    const std::string query = question == std::string::npos ? "" : target.substr(question + 1);

    try {
        if (method == "GET" && path == "/health") {
            return HttpResponse{200, "application/json; charset=utf-8",
                                "{\"status\":\"ok\",\"version\":\"v2\"}"};
        }

        if (method == "GET" && path == "/tasks") {
            return HttpResponse{200, "application/json; charset=utf-8",
                                tasks_to_json(store.list())};
        }

        if (method == "GET" && path == "/tasks/search") {
            std::string keyword;
            for (const auto& [key, value] : parse_query(query)) {
                if (key == "q") {
                    keyword = value;
                }
            }
            if (keyword.empty()) {
                return error_response(400, "缺少查询参数 q");
            }
            return HttpResponse{200, "application/json; charset=utf-8",
                                tasks_to_json(store.search(keyword))};
        }

        if (method == "POST" && path == "/tasks") {
            std::string title;
            std::string due_date;
            if (!json_get_string(body, "title", title)) {
                return error_response(400, "请求体需要 JSON 字段 title");
            }
            json_get_string(body, "due_date", due_date);  // 可选
            const Task task = store.add(title, due_date);
            return HttpResponse{201, "application/json; charset=utf-8", task_to_json(task)};
        }

        int id = 0;
        std::string action;
        if (parse_task_path(path, id, action)) {
            if (method == "GET" && action.empty()) {
                const auto task = store.find(id);
                if (!task) {
                    return error_response(404, "找不到 id 为 " + std::to_string(id) + " 的任务");
                }
                return HttpResponse{200, "application/json; charset=utf-8", task_to_json(*task)};
            }
            if (method == "POST" && action == "done") {
                store.set_done(id, true);
                const auto task = store.find(id);
                return HttpResponse{200, "application/json; charset=utf-8",
                                    task ? task_to_json(*task) : "{}"};
            }
            if (method == "DELETE" && action.empty()) {
                store.remove(id);
                return HttpResponse{200, "application/json; charset=utf-8",
                                    "{\"deleted\":" + std::to_string(id) + "}"};
            }
            return error_response(405, "不支持的方法或操作");
        }

        return error_response(404, "未找到路由: " + method + " " + path);
    } catch (const std::invalid_argument& e) {
        return error_response(400, e.what());
    } catch (const std::out_of_range& e) {
        return error_response(404, e.what());
    } catch (const std::exception& e) {
        return error_response(500, e.what());
    }
}

std::string to_http_string(const HttpResponse& response) {
    const char* reason = "OK";
    switch (response.status) {
        case 200:
            reason = "OK";
            break;
        case 201:
            reason = "Created";
            break;
        case 400:
            reason = "Bad Request";
            break;
        case 404:
            reason = "Not Found";
            break;
        case 405:
            reason = "Method Not Allowed";
            break;
        case 500:
            reason = "Internal Server Error";
            break;
        default:
            reason = "Unknown";
            break;
    }
    return "HTTP/1.1 " + std::to_string(response.status) + " " + reason + "\r\n" +
           "Content-Type: " + response.content_type + "\r\n" +
           "Content-Length: " + std::to_string(response.body.size()) + "\r\n" +
           "Connection: close\r\n\r\n" + response.body;
}

}  // namespace taskmgr