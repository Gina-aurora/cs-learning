CXX ?= g++
CXXFLAGS ?= -std=c++17 -Wall -Wextra -Wpedantic -O2 -Isrc
BUILD_DIR := build
LIB_SRC := src/task_store.cpp
LIB_HDR := src/task.hpp src/task_store.hpp

.PHONY: all test clean

all: $(BUILD_DIR)/task_manager

$(BUILD_DIR):
	mkdir -p $(BUILD_DIR)

$(BUILD_DIR)/task_manager: $(LIB_SRC) src/main.cpp $(LIB_HDR) | $(BUILD_DIR)
	$(CXX) $(CXXFLAGS) $(LIB_SRC) src/main.cpp -o $@ -lshell32

$(BUILD_DIR)/test_task_store: $(LIB_SRC) tests/test_task_store.cpp $(LIB_HDR) | $(BUILD_DIR)
	$(CXX) $(CXXFLAGS) $(LIB_SRC) tests/test_task_store.cpp -o $@

test: $(BUILD_DIR)/test_task_store
	./$(BUILD_DIR)/test_task_store

clean:
	rm -rf $(BUILD_DIR)