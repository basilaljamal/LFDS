CC ?= cc
AR ?= ar
CFLAGS ?= -std=c11 -O2 -Wall -Wextra -Wpedantic
CPPFLAGS ?= -Iinclude

BIN_DIR = bin
LIB_DIR = lib
STATIC_LIB = $(LIB_DIR)/liblfds.a
SHARED_LIB = $(LIB_DIR)/liblfds.so
OBJECTS = $(BIN_DIR)/lfds.o
TESTS = $(BIN_DIR)/test_queue $(BIN_DIR)/test_stack $(BIN_DIR)/test_spsc_queue \
	$(BIN_DIR)/test_hashmap $(BIN_DIR)/test_priority_queue \
	$(BIN_DIR)/test_circular_buffer $(BIN_DIR)/test_deque \
	$(BIN_DIR)/test_linked_list $(BIN_DIR)/test_lfds
THREAD_FLAGS ?= -pthread
PICFLAGS ?= -fPIC
SHARED_FLAGS ?= -shared

.PHONY: all test clean

all: $(STATIC_LIB) $(SHARED_LIB) $(TESTS)

$(BIN_DIR):
	mkdir -p $@

$(LIB_DIR):
	mkdir -p $@

$(STATIC_LIB): $(OBJECTS) | $(LIB_DIR)
	$(AR) rcs $@ $^

$(SHARED_LIB): $(OBJECTS) | $(LIB_DIR)
	$(CC) $(LDFLAGS) $(SHARED_FLAGS) -o $@ $^

$(BIN_DIR)/lfds.o: src/lfds.c include/lfds.h | $(BIN_DIR)
	$(CC) $(CPPFLAGS) $(CFLAGS) $(PICFLAGS) -c $< -o $@

$(BIN_DIR)/test_%: tests/test_%.c $(STATIC_LIB) include/lfds.h | $(BIN_DIR)
	$(CC) $(CPPFLAGS) $(CFLAGS) $(THREAD_FLAGS) $< $(STATIC_LIB) -o $@

test: $(TESTS)
	@set -e; for test in $(TESTS); do ./$$test; done

clean:
	rm -f $(OBJECTS) $(STATIC_LIB) $(SHARED_LIB) $(TESTS)
