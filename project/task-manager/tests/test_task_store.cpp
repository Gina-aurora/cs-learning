// 轻量测试：不依赖第三方框架，失败数非零时进程返回 1。
#include <chrono>
#include <filesystem>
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

std::string temp_db(const char* suffix) {
    const auto stamp = std::chrono::steady_clock::now().time_since_epoch().count();
    return (std::filesystem::temp_directory_path() /
            ("tm_v2_test_" + std::to_string(stamp) + "_" + suffix + ".db"))
        .string();
}

void cleanup(const std::string& path) {
    std::filesystem::remove(path);
    std::filesystem::remove(path + "-wal");
    std::filesystem::remove(path + "-shm");
}

void test_add_assigns_ids() {
    const std::string path = temp_db("add");
    cleanup(path);
    {
        taskmgr::TaskStore store(path);
        store.open();
        const auto first = store.add("买牛奶");
        const auto second = store.add("写周报", "2026-12-31");

        CHECK(first.id == 1);
        CHECK(second.id == 2);
        CHECK(second.due_date == "2026-12-31");
        CHECK(store.list().size() == 2);
        CHECK(store.find(first.id).has_value());
        CHECK(store.find(first.id)->title == "买牛奶");
        CHECK(!store.find(3).has_value());
    }
    cleanup(path);
}

void test_persistence_round_trip() {
    const std::string path = temp_db("roundtrip");
    cleanup(path);
    {
        taskmgr::TaskStore store(path);
        store.open();
        store.add("第一条");
        store.add("第二条", "2026-12-24");
        store.set_done(2, true);
    }
    {
        taskmgr::TaskStore reloaded(path);
        reloaded.open();
        CHECK(reloaded.list().size() == 2);
        CHECK(reloaded.find(1).has_value() && !reloaded.find(1)->done);
        CHECK(reloaded.find(2).has_value() && reloaded.find(2)->done);
        CHECK(reloaded.find(2)->due_date == "2026-12-24");

        // 重新打开后新 id 应继续递增
        const auto third = reloaded.add("第三条");
        CHECK(third.id == 3);
    }
    cleanup(path);
}

void test_remove() {
    const std::string path = temp_db("remove");
    cleanup(path);
    {
        taskmgr::TaskStore store(path);
        store.open();
        store.add("保留");
        store.add("删除");
        store.remove(2);

        CHECK(store.list().size() == 1);
        CHECK(!store.find(2).has_value());
        CHECK_THROWS(store.remove(99), std::out_of_range);
    }
    cleanup(path);
}

void test_toggle_done() {
    const std::string path = temp_db("toggle");
    cleanup(path);
    {
        taskmgr::TaskStore store(path);
        store.open();
        store.add("开关任务");
        store.set_done(1, true);
        CHECK(store.find(1)->done);
        store.set_done(1, false);
        CHECK(!store.find(1)->done);
        CHECK_THROWS(store.set_done(42, true), std::out_of_range);
    }
    cleanup(path);
}

void test_rename_and_validation() {
    const std::string path = temp_db("rename");
    cleanup(path);
    {
        taskmgr::TaskStore store(path);
        store.open();
        store.add("旧标题");
        store.rename(1, "  新标题  ");
        CHECK(store.find(1)->title == "新标题");

        CHECK_THROWS(store.add("   "), std::invalid_argument);
        CHECK_THROWS(store.rename(1, ""), std::invalid_argument);
    }
    cleanup(path);
}

void test_due_date_validation() {
    CHECK(taskmgr::TaskStore::validate_due_date("") == "");
    CHECK(taskmgr::TaskStore::validate_due_date("2026-12-31") == "2026-12-31");
    CHECK(taskmgr::TaskStore::validate_due_date("2024-02-29") == "2024-02-29");

    CHECK_THROWS(taskmgr::TaskStore::validate_due_date("2026-02-30"),
                 std::invalid_argument);
    CHECK_THROWS(taskmgr::TaskStore::validate_due_date("2025-02-29"),
                 std::invalid_argument);
    CHECK_THROWS(taskmgr::TaskStore::validate_due_date("2026-13-01"),
                 std::invalid_argument);
    CHECK_THROWS(taskmgr::TaskStore::validate_due_date("2026/12/31"),
                 std::invalid_argument);
    CHECK_THROWS(taskmgr::TaskStore::validate_due_date("2026-12-1"),
                 std::invalid_argument);

    const std::string path = temp_db("due");
    cleanup(path);
    {
        taskmgr::TaskStore store(path);
        store.open();
        store.add("带截止日期", "2026-12-31");
        store.set_due(1, "2027-01-15");
        CHECK(store.find(1)->due_date == "2027-01-15");
        store.set_due(1, "");
        CHECK(store.find(1)->due_date.empty());
        CHECK_THROWS(store.set_due(1, "bad-date"), std::invalid_argument);
    }
    cleanup(path);
}

void test_search() {
    const std::string path = temp_db("search");
    cleanup(path);
    {
        taskmgr::TaskStore store(path);
        store.open();
        store.add("买牛奶");
        store.add("写周报");
        store.add("100% 完成");

        CHECK(store.search("牛奶").size() == 1);
        CHECK(store.search("牛奶")[0].title == "买牛奶");
        CHECK(store.search("周报").size() == 1);
        CHECK(store.search("不存在").empty());
        // 空关键词返回全部
        CHECK(store.search("").size() == 3);
        // LIKE 通配符按字面匹配
        CHECK(store.search("%").size() == 1);
        CHECK(store.search("_").empty());
    }
    cleanup(path);
}

}  // namespace

int main() {
    test_add_assigns_ids();
    test_persistence_round_trip();
    test_remove();
    test_toggle_done();
    test_rename_and_validation();
    test_due_date_validation();
    test_search();

    if (g_failures == 0) {
        std::cout << "全部测试通过\n";
        return 0;
    }
    std::cerr << g_failures << " 个断言失败\n";
    return 1;
}