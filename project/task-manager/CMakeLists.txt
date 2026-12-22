cmake_minimum_required(VERSION 3.16)
project(task_manager LANGUAGES C CXX)

set(CMAKE_CXX_STANDARD 17)
set(CMAKE_CXX_STANDARD_REQUIRED ON)
set(CMAKE_CXX_EXTENSIONS OFF)

if(NOT CMAKE_BUILD_TYPE)
    set(CMAKE_BUILD_TYPE Release)
endif()

# SQLite：优先使用 third_party 下的 amalgamation；否则用 find_package 查找系统库
if(EXISTS ${CMAKE_CURRENT_SOURCE_DIR}/third_party/sqlite3/sqlite3.c)
    add_library(sqlite3_vendor STATIC third_party/sqlite3/sqlite3.c)
    target_include_directories(sqlite3_vendor PUBLIC third_party/sqlite3)
    set(SQLITE_TARGET sqlite3_vendor)
else()
    find_package(SQLite3 REQUIRED)
    set(SQLITE_TARGET SQLite::SQLite3)
endif()

add_library(task_core STATIC
    src/task_store.cpp
    src/http_app.cpp
    src/task_store.hpp
    src/task.hpp
    src/http_app.hpp
)
target_include_directories(task_core PUBLIC src)
target_link_libraries(task_core PUBLIC ${SQLITE_TARGET})

add_executable(task_manager src/main.cpp)
target_link_libraries(task_manager PRIVATE task_core)
if(WIN32)
    target_link_libraries(task_manager PRIVATE shell32)
endif()

add_executable(task_http src/http_server.cpp)
target_link_libraries(task_http PRIVATE task_core)
if(WIN32)
    target_link_libraries(task_http PRIVATE ws2_32)
endif()

enable_testing()

add_executable(test_task_store tests/test_task_store.cpp)
target_link_libraries(test_task_store PRIVATE task_core)

add_executable(test_http tests/test_http.cpp)
target_link_libraries(test_http PRIVATE task_core)

add_test(NAME test_task_store COMMAND test_task_store)
add_test(NAME test_http COMMAND test_http)