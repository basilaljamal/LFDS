CC ?= cc
AR ?= ar
CFLAGS ?= -std=c11 -O2 -Wall -Wextra -Wpedantic
CPPFLAGS ?= -Iinclude

BIN_DIR = bin
TEST_BIN_DIR = $(BIN_DIR)/tests
LIB_DIR = lib
STATIC_LIB = $(LIB_DIR)/liblfds.a
SHARED_LIB = $(LIB_DIR)/liblfds.so
SOURCES = $(wildcard src/*.c)
OBJECTS = $(patsubst src/%.c,$(BIN_DIR)/%.o,$(SOURCES))
TESTS = $(TEST_BIN_DIR)/test_queue $(TEST_BIN_DIR)/test_stack \
	$(TEST_BIN_DIR)/test_spsc_queue $(TEST_BIN_DIR)/test_hashmap \
	$(TEST_BIN_DIR)/test_priority_queue $(TEST_BIN_DIR)/test_circular_buffer \
	$(TEST_BIN_DIR)/test_deque $(TEST_BIN_DIR)/test_linked_list \
	$(TEST_BIN_DIR)/test_lfds
THREAD_FLAGS ?= -pthread
PICFLAGS ?= -fPIC
SHARED_FLAGS ?= -shared
SPHINXBUILD ?= sphinx-build
DOCS_SOURCE = docs/source
DOCS_BUILD = docs/build
PREFIX ?= /usr
LIB_INSTALL_DIR ?= $(PREFIX)/lib
INCLUDE_INSTALL_DIR ?= $(PREFIX)/include
DOC_INSTALL_DIR ?= $(PREFIX)/share/doc/lfds

.PHONY: all test docs docs-pdf install package package-deb package-rpm clean

all: $(STATIC_LIB) $(SHARED_LIB) $(TESTS) docs docs-pdf

$(BIN_DIR):
	mkdir -p $@

$(TEST_BIN_DIR):
	mkdir -p $@

$(LIB_DIR):
	mkdir -p $@

$(STATIC_LIB): $(OBJECTS) | $(LIB_DIR)
	$(AR) rcs $@ $^

$(SHARED_LIB): $(OBJECTS) | $(LIB_DIR)
	$(CC) $(LDFLAGS) $(SHARED_FLAGS) -o $@ $^

$(BIN_DIR)/%.o: src/%.c include/lfds.h include/lfds_internal.h | $(BIN_DIR)
	$(CC) $(CPPFLAGS) $(CFLAGS) $(PICFLAGS) -c $< -o $@

$(TEST_BIN_DIR)/test_%: tests/test_%.c $(STATIC_LIB) include/lfds.h | $(TEST_BIN_DIR)
	$(CC) $(CPPFLAGS) $(CFLAGS) $(THREAD_FLAGS) $< $(STATIC_LIB) -o $@

test: $(TESTS)
	@set -e; for test in $(TESTS); do ./$$test; done

docs:
	sh docs/build.sh html

docs-pdf:
	sh docs/build.sh latexpdf

install: $(STATIC_LIB) $(SHARED_LIB)
	install -D -m 0644 $(STATIC_LIB) "$(DESTDIR)$(LIB_INSTALL_DIR)/liblfds.a"
	install -D -m 0755 $(SHARED_LIB) "$(DESTDIR)$(LIB_INSTALL_DIR)/liblfds.so"
	install -D -m 0644 include/lfds.h "$(DESTDIR)$(INCLUDE_INSTALL_DIR)/lfds.h"
	install -D -m 0644 README.md "$(DESTDIR)$(DOC_INSTALL_DIR)/README.md"
	install -D -m 0644 LICENSE "$(DESTDIR)$(DOC_INSTALL_DIR)/LICENSE"

package: package-deb package-rpm

package-deb:
	sh packages/build-deb.sh

package-rpm:
	sh packages/build-rpm.sh

clean:
	rm -f $(OBJECTS) $(STATIC_LIB) $(SHARED_LIB) $(TESTS)
	rm -rf $(DOCS_BUILD)
