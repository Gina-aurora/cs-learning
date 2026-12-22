cmake_minimum_required(VERSION 3.16)
project(task_manager LANGUAGES CXX)

set(CMAKE_CXX_STANDARD 17)
set(CMAKE_CXX_STANDARD_REQUIRED ON)
set(CMAKE_CXX_EXTENSIONS OFF)

if(NOT CMAKE_BUILD_TYPE)
    set(CMAKE_BUILD_TYPE Release)
endif()

add_library(task_store STATIC
    src/task_store.cpp
    src/task_store.hpp
    src/task.hpp
)
target_include_directories(task_store PUBLIC src)

add_executable(task_manager src/main.cpp)
target_link_libraries(task_manager PRIVATE task_store)
if(WIN32)
    # CommandLineToArgvW 用于把宽字符命令行转成 UTF-8 argv
    target_link_libraries(task_manager PRIVATE shell32)
endif()

enable_testing()

add_executable(test_task_store tests/test_task_store.cpp)
target_link_libraries(test_task_store PRIVATE task_store)
add_test(NAME test_task_store COMMAND test_task_store)