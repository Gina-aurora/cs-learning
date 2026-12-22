// HTTP 路由测试：直接调用 handle_request，不涉及 socket。
#include <chrono>
#include <filesystem>
#include <iostream>
#include <string>

#include "http_app.hpp"
#include "task_store.hpp"

namespace {

int g_failures = 0;

#define CHECK(cond)                                                      \
    do {                                                                 \
        if (!(cond)) {                                                   \
            std::cerr << "FAILED: " #cond " (line " << __LINE__ << ")\n"; \
            ++g_failures;                                                \
        }                                                                \
    } while (0)

std::string temp_db(const char* suffix) {
    const auto stamp = std::chrono::steady_clock::now().time_since_epoch().count();
    return (std::filesystem::temp_directory_path() /
            ("tm_http_test_" + std::to_string(stamp) + "_" + suffix + ".db"))
        .string();
}

void cleanup(const std::string& path) {
    std::filesystem::remove(path);
    std::filesystem::remove(path + "-wal");
    std::filesystem::remove(path + "-shm");
}

void test_routes() {
    const std::string path = temp_db("routes");
    cleanup(path);
    {
        taskmgr::TaskStore store(path);
        store.open();

        // 健康检查
        auto response = taskmgr::handle_request(store, "GET", "/health", "");
        CHECK(response.status == 200);
        CHECK(response.body.find("ok") != std::string::npos);

        // 创建任务（带截止日期）
        response = taskmgr::handle_request(
            store, "POST", "/tasks",
            "{\"title\":\"买牛奶\",\"due_date\":\"2026-12-31\"}");
        CHECK(response.status == 201);
        CHECK(response.body.find("\"id\":1") != std::string::npos);
        CHECK(response.body.find("买牛奶") != std::string::npos);

        // 缺 title → 400
        response = taskmgr::handle_request(store, "POST", "/tasks", "{}");
        CHECK(response.status == 400);

        // 空标题 → 400
        response = taskmgr::handle_request(store, "POST", "/tasks", "{\"title\":\"  \"}");
        CHECK(response.status == 400);

        // 非法日期 → 400
        response = taskmgr::handle_request(
            store, "POST", "/tasks", "{\"title\":\"坏日期\",\"due_date\":\"2026-02-30\"}");
        CHECK(response.status == 400);

        // 列表
        response = taskmgr::handle_request(store, "GET", "/tasks", "");
        CHECK(response.status == 200);
        CHECK(response.body.find("买牛奶") != std::string::npos);

        // 搜索（URL 编码的“牛奶”）
        response = taskmgr::handle_request(
            store, "GET", "/tasks/search?q=%E7%89%9B%E5%A5%B6", "");
        CHECK(response.status == 200);
        CHECK(response.body.find("买牛奶") != std::string::npos);

        // 搜索无参数 → 400
        response = taskmgr::handle_request(store, "GET", "/tasks/search", "");
        CHECK(response.status == 400);

        // 完成
        response = taskmgr::handle_request(store, "POST", "/tasks/1/done", "");
        CHECK(response.status == 200);
        CHECK(response.body.find("\"done\":true") != std::string::npos);

        // 单条查询
        response = taskmgr::handle_request(store, "GET", "/tasks/1", "");
        CHECK(response.status == 200);
        response = taskmgr::handle_request(store, "GET", "/tasks/99", "");
        CHECK(response.status == 404);

        // 删除
        response = taskmgr::handle_request(store, "DELETE", "/tasks/1", "");
        CHECK(response.status == 200);
        response = taskmgr::handle_request(store, "DELETE", "/tasks/1", "");
        CHECK(response.status == 404);

        // 未知路由
        response = taskmgr::handle_request(store, "GET", "/nope", "");
        CHECK(response.status == 404);

        // JSON 转义：标题里的引号不会破坏输出
        response = taskmgr::handle_request(
            store, "POST", "/tasks", "{\"title\":\"带\\\"引号\\\"的标题\"}");
        CHECK(response.status == 201);
        CHECK(response.body.find("\\\"") != std::string::npos);

        // 响应序列化包含状态行与 Content-Length
        const std::string raw = taskmgr::to_http_string(response);
        CHECK(raw.rfind("HTTP/1.1 201 Created\r\n", 0) == 0);
        CHECK(raw.find("Content-Length: ") != std::string::npos);
    }
    cleanup(path);
}

}  // namespace

int main() {
    test_routes();
    if (g_failures == 0) {
        std::cout << "HTTP 测试全部通过\n";
        return 0;
    }
    std::cerr << g_failures << " 个断言失败\n";
    return 1;
}