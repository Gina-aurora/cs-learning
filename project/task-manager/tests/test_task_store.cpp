// 轻量测试：不依赖第三方框架，失败数非零时进程返回 1。
#include <chrono>
#include <filesystem>
#include <fstream>
#include <iostream>
#include <stdexcept>
#include <string>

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

#define CHECK_THROWS(expr, exception_type)                               \
    do {                                                                 \
        bool caught = false;                                             \
        try {                                                            \
            (void)(expr);                                                \
        } catch (const exception_type&) {                                \
            caught = true;                                               \
        } catch (...) {                                                  \
        }                                                                \
        if (!caught) {                                                   \
            std::cerr << "FAILED: expected " #exception_type " from " #expr \
                      << " (line " << __LINE__ << ")\n";                 \
            ++g_failures;                                                \
        }                                                                \
    } while (0)

std::string temp_path(const char* suffix) {
    const auto stamp = std::chrono::steady_clock::now().time_since_epoch().count();
    return (std::filesystem::temp_directory_path() /
            ("tm_test_" + std::to_string(stamp) + "_" + suffix + ".tsv"))
        .string();
}

void test_add_assigns_ids() {
    const std::string path = temp_path("add");
    std::filesystem::remove(path);

    taskmgr::TaskStore store(path);
    store.load();
    // 注意：add 返回的引用在后续 add 触发扩容后会失效，这里只取 id 副本
    const int first_id = store.add("买牛奶").id;
    const int second_id = store.add("写周报").id;

    CHECK(first_id == 1);
    CHECK(second_id == 2);
    CHECK(store.tasks().size() == 2);
    CHECK(store.find(1) != nullptr);
    CHECK(store.find(1)->title == "买牛奶");
    CHECK(store.find(3) == nullptr);

    std::filesystem::remove(path);
}

void test_persistence_round_trip() {
    const std::string path = temp_path("roundtrip");
    std::filesystem::remove(path);

    {
        taskmgr::TaskStore store(path);
        store.load();
        store.add("第一条");
        store.add("第二条");
        store.set_done(2, true);
    }

    taskmgr::TaskStore reloaded(path);
    reloaded.load();
    CHECK(reloaded.tasks().size() == 2);
    CHECK(reloaded.find(1) != nullptr && !reloaded.find(1)->done);
    CHECK(reloaded.find(2) != nullptr && reloaded.find(2)->done);
    CHECK(reloaded.find(2)->title == "第二条");

    // 重新加载后新 id 应继续递增，而不是从头开始
    const auto& third = reloaded.add("第三条");
    CHECK(third.id == 3);

    std::filesystem::remove(path);
}

void test_remove() {
    const std::string path = temp_path("remove");
    std::filesystem::remove(path);

    taskmgr::TaskStore store(path);
    store.load();
    store.add("保留");
    store.add("删除");
    store.remove(2);

    CHECK(store.tasks().size() == 1);
    CHECK(store.find(2) == nullptr);
    CHECK_THROWS(store.remove(99), std::out_of_range);

    std::filesystem::remove(path);
}

void test_toggle_done() {
    const std::string path = temp_path("toggle");
    std::filesystem::remove(path);

    taskmgr::TaskStore store(path);
    store.load();
    store.add("开关任务");
    store.set_done(1, true);
    CHECK(store.find(1)->done);
    store.set_done(1, false);
    CHECK(!store.find(1)->done);
    CHECK_THROWS(store.set_done(42, true), std::out_of_range);

    std::filesystem::remove(path);
}

void test_rename_and_validation() {
    const std::string path = temp_path("rename");
    std::filesystem::remove(path);

    taskmgr::TaskStore store(path);
    store.load();
    store.add("旧标题");
    store.rename(1, "  新标题  ");
    CHECK(store.find(1)->title == "新标题");

    CHECK_THROWS(store.add("   "), std::invalid_argument);
    CHECK_THROWS(store.rename(1, ""), std::invalid_argument);

    std::filesystem::remove(path);
}

void test_malformed_file_throws() {
    const std::string path = temp_path("malformed");
    {
        std::ofstream out(path);
        out << "1\t0\t正常\n";
        out << "这不是合法行\n";
    }

    taskmgr::TaskStore store(path);
    CHECK_THROWS(store.load(), std::runtime_error);

    std::filesystem::remove(path);
}

void test_title_sanitized() {
    const std::string path = temp_path("sanitize");
    std::filesystem::remove(path);

    taskmgr::TaskStore store(path);
    store.load();
    // 制表符会被替换为空格（标题校验发生在规范化之后）
    const auto& task = store.add("a\tb");
    CHECK(task.title == "a b");

    std::filesystem::remove(path);
}

}  // namespace

int main() {
    test_add_assigns_ids();
    test_persistence_round_trip();
    test_remove();
    test_toggle_done();
    test_rename_and_validation();
    test_malformed_file_throws();
    test_title_sanitized();

    if (g_failures == 0) {
        std::cout << "全部测试通过\n";
        return 0;
    }
    std::cerr << g_failures << " 个断言失败\n";
    return 1;
}