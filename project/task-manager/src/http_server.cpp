// 极简 HTTP 服务：单线程 accept 循环，默认只监听 127.0.0.1。
#include <cctype>
#include <cstdlib>
#include <cstring>
#include <iostream>
#include <sstream>
#include <string>

#include "http_app.hpp"

#ifdef _WIN32
#include <winsock2.h>
#include <ws2tcpip.h>
#else
#include <arpa/inet.h>
#include <netinet/in.h>
#include <sys/socket.h>
#include <unistd.h>
#endif

namespace {

#ifdef _WIN32
using Socket = SOCKET;
constexpr Socket kInvalidSocket = INVALID_SOCKET;
void close_socket(Socket s) { closesocket(s); }
#else
using Socket = int;
constexpr Socket kInvalidSocket = -1;
void close_socket(Socket s) { close(s); }
#endif

struct RequestText {
    std::string method;
    std::string target;
    std::string body;
};

std::string trim(const std::string& text) {
    const auto begin = text.find_first_not_of(" \t\r\n");
    if (begin == std::string::npos) {
        return {};
    }
    const auto end = text.find_last_not_of(" \t\r\n");
    return text.substr(begin, end - begin + 1);
}

// 读取一个完整的 HTTP 请求（头部 + Content-Length 指定长度的 body）。
bool read_request(Socket client, RequestText& request) {
    std::string raw;
    char buffer[4096];
    constexpr std::size_t kMaxRequest = 1u << 20;

    while (raw.find("\r\n\r\n") == std::string::npos) {
        const int n = recv(client, buffer, sizeof(buffer), 0);
        if (n <= 0) {
            return false;
        }
        raw.append(buffer, static_cast<std::size_t>(n));
        if (raw.size() > kMaxRequest) {
            return false;
        }
    }

    const auto header_end = raw.find("\r\n\r\n") + 4;
    const std::string headers = raw.substr(0, header_end);
    std::string lower = headers;
    for (char& ch : lower) {
        ch = static_cast<char>(std::tolower(static_cast<unsigned char>(ch)));
    }

    std::size_t content_length = 0;
    const auto length_pos = lower.find("content-length:");
    if (length_pos != std::string::npos) {
        const auto line_end = lower.find("\r\n", length_pos);
        const std::string value =
            trim(lower.substr(length_pos + 15, line_end - length_pos - 15));
        try {
            content_length = static_cast<std::size_t>(std::stoul(value));
        } catch (const std::exception&) {
            content_length = 0;
        }
    }
    if (content_length > kMaxRequest) {
        return false;
    }

    while (raw.size() < header_end + content_length) {
        const int n = recv(client, buffer, sizeof(buffer), 0);
        if (n <= 0) {
            break;
        }
        raw.append(buffer, static_cast<std::size_t>(n));
    }

    const auto line_end = headers.find("\r\n");
    std::istringstream request_line(headers.substr(0, line_end));
    std::string version;
    if (!(request_line >> request.method >> request.target >> version)) {
        return false;
    }
    request.body = raw.substr(header_end, content_length);
    return true;
}

bool send_all(Socket client, const std::string& data) {
    std::size_t sent = 0;
    while (sent < data.size()) {
        const int n = send(client, data.data() + sent,
                           static_cast<int>(data.size() - sent), 0);
        if (n <= 0) {
            return false;
        }
        sent += static_cast<std::size_t>(n);
    }
    return true;
}

void print_usage() {
    std::cout << "用法: task_http [--host 127.0.0.1] [--port 8080]\n"
              << "环境变量 TASK_DB 可指定数据库文件（默认 tasks.db）。\n";
}

}  // namespace

int main(int argc, char** argv) {
    std::string host = "127.0.0.1";
    int port = 8080;

    try {
        for (int i = 1; i < argc; ++i) {
            const std::string arg = argv[i];
            if (arg == "--port" && i + 1 < argc) {
                port = std::stoi(argv[++i]);
            } else if (arg == "--host" && i + 1 < argc) {
                host = argv[++i];
            } else if (arg == "--help" || arg == "-h") {
                print_usage();
                return 0;
            } else {
                std::cerr << "未知参数: " << arg << '\n';
                print_usage();
                return 1;
            }
        }
        if (port <= 0 || port > 65535) {
            throw std::invalid_argument("端口必须在 1-65535 之间");
        }
    } catch (const std::exception& e) {
        std::cerr << "错误: " << e.what() << '\n';
        return 1;
    }

    const char* db_env = std::getenv("TASK_DB");
    const std::string db_path = db_env != nullptr ? db_env : "tasks.db";

    try {
        taskmgr::TaskStore store(db_path);
        store.open();

#ifdef _WIN32
        WSADATA wsa_data;
        if (WSAStartup(MAKEWORD(2, 2), &wsa_data) != 0) {
            std::cerr << "WSAStartup 失败\n";
            return 1;
        }
#endif

        const Socket server = socket(AF_INET, SOCK_STREAM, 0);
        if (server == kInvalidSocket) {
            std::cerr << "创建 socket 失败\n";
            return 1;
        }

        int reuse = 1;
        setsockopt(server, SOL_SOCKET, SO_REUSEADDR,
                   reinterpret_cast<const char*>(&reuse), sizeof(reuse));

        sockaddr_in address{};
        address.sin_family = AF_INET;
        address.sin_port = htons(static_cast<unsigned short>(port));
        if (inet_pton(AF_INET, host.c_str(), &address.sin_addr) != 1) {
            std::cerr << "无效的监听地址: " << host << '\n';
            close_socket(server);
            return 1;
        }
        if (bind(server, reinterpret_cast<sockaddr*>(&address), sizeof(address)) != 0) {
            std::cerr << "绑定端口失败: " << host << ":" << port << '\n';
            close_socket(server);
            return 1;
        }
        if (listen(server, 16) != 0) {
            std::cerr << "监听失败\n";
            close_socket(server);
            return 1;
        }

        std::cout << "任务管理器 HTTP 服务: http://" << host << ":" << port
                  << "（数据库 " << db_path << "，Ctrl+C 退出）\n";

        while (true) {
            const Socket client = accept(server, nullptr, nullptr);
            if (client == kInvalidSocket) {
                continue;
            }
            RequestText request;
            if (read_request(client, request)) {
                const auto response = taskmgr::handle_request(
                    store, request.method, request.target, request.body);
                send_all(client, taskmgr::to_http_string(response));
            }
            close_socket(client);
        }
    } catch (const std::exception& e) {
        std::cerr << "错误: " << e.what() << '\n';
        return 1;
    }
    return 0;
}