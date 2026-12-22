CXX ?= g++
CC := gcc
CXXFLAGS ?= -std=c++17 -Wall -Wextra -Wpedantic -O2 -Isrc
BUILD_DIR := build

# SQLite：优先编译 third_party 下的 amalgamation 源码；
# 若未放置源码，则回退到 conda 自带的头文件/动态库。
CONDA_DIR ?= E:/APP/conda
SQLITE_SRC := third_party/sqlite3/sqlite3.c

ifeq ($(wildcard $(SQLITE_SRC)),)
  SQLITE_OBJ :=
  SQLITE_FLAGS := -I$(CONDA_DIR)/Library/include -L$(CONDA_DIR)/Library/lib
  SQLITE_LIBS := -lsqlite3
else
  SQLITE_OBJ := $(BUILD_DIR)/sqlite3.o
  SQLITE_FLAGS := -Ithird_party/sqlite3
  SQLITE_LIBS :=
endif

CORE_SRC := src/task_store.cpp src/http_app.cpp
CORE_HDR := src/task.hpp src/task_store.hpp src/http_app.hpp
WIN_LIBS := -lws2_32 -lshell32

.PHONY: all test clean

all: $(BUILD_DIR)/task_manager $(BUILD_DIR)/task_http

$(BUILD_DIR):
	mkdir -p $(BUILD_DIR)

$(BUILD_DIR)/sqlite3.o: $(SQLITE_SRC) | $(BUILD_DIR)
	$(CC) -O2 -c $< -o $@

$(BUILD_DIR)/task_manager: $(CORE_SRC) src/main.cpp $(CORE_HDR) $(SQLITE_OBJ) | $(BUILD_DIR)
	$(CXX) $(CXXFLAGS) $(SQLITE_FLAGS) $(CORE_SRC) src/main.cpp $(SQLITE_OBJ) -o $@ $(SQLITE_LIBS) $(WIN_LIBS)

$(BUILD_DIR)/task_http: $(CORE_SRC) src/http_server.cpp $(CORE_HDR) $(SQLITE_OBJ) | $(BUILD_DIR)
	$(CXX) $(CXXFLAGS) $(SQLITE_FLAGS) $(CORE_SRC) src/http_server.cpp $(SQLITE_OBJ) -o $@ $(SQLITE_LIBS) $(WIN_LIBS)

$(BUILD_DIR)/test_task_store: $(CORE_SRC) tests/test_task_store.cpp $(CORE_HDR) $(SQLITE_OBJ) | $(BUILD_DIR)
	$(CXX) $(CXXFLAGS) $(SQLITE_FLAGS) $(CORE_SRC) tests/test_task_store.cpp $(SQLITE_OBJ) -o $@ $(SQLITE_LIBS)

$(BUILD_DIR)/test_http: $(CORE_SRC) tests/test_http.cpp $(CORE_HDR) $(SQLITE_OBJ) | $(BUILD_DIR)
	$(CXX) $(CXXFLAGS) $(SQLITE_FLAGS) $(CORE_SRC) tests/test_http.cpp $(SQLITE_OBJ) -o $@ $(SQLITE_LIBS)

test: $(BUILD_DIR)/test_task_store $(BUILD_DIR)/test_http
	./$(BUILD_DIR)/test_task_store
	./$(BUILD_DIR)/test_http

clean:
	rm -rf $(BUILD_DIR)