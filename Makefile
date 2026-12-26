.POSIX:

CXX :::= c++
CXXFLAGS :::= -std=c++23 -O2 -Wall -Wextra -Werror -Wpedantic
PYTHON :::= python3
BUILD_DIR :::= build
STAGE0_BIN :::= $(BUILD_DIR)/stage0/valiant
PREFIX :::= /usr/local
BINDIR :::= $(PREFIX)/bin
INCLUDEDIR :::= $(PREFIX)/include
DESTDIR :::=

HEADERS :::= \
	include/valiant/ast/ast.hpp \
	include/valiant/ast/visitor.hpp \
	include/valiant/ast/serializer.hpp \
	include/valiant/parser/parser.hpp \
	include/valiant/model/script_expressions.hpp \
	include/valiant/model/script_evaluator.hpp \
	include/valiant/model/host_discovery.hpp \
	include/valiant/model/project_types.hpp \
	include/valiant/model/target_handlers.hpp \
	include/valiant/model/host_handlers.hpp \
	include/valiant/model/project_model.hpp \
	include/valiant/codegen/makefile_paths.hpp \
	include/valiant/codegen/makefile_generator.hpp

all: bootstrap $(BUILD_DIR)/Doxyfile
	$(MAKE) -C $(BUILD_DIR) CXX="$(CXX)"

$(STAGE0_BIN): src/cli/main.cpp $(HEADERS)
	@mkdir -p $(@D)
	$(CXX) $(CXXFLAGS) -Iinclude src/cli/main.cpp -o $@

$(BUILD_DIR)/Makefile: $(STAGE0_BIN) CMakeLists.txt $(HEADERS)
	rm -rf $(BUILD_DIR)/build
	$(STAGE0_BIN) -S . -B $(BUILD_DIR)

bootstrap: $(BUILD_DIR)/Makefile

$(BUILD_DIR)/Doxyfile: docs/Doxyfile.in
	@mkdir -p $(@D)
	sed \
		-e 's|@PROJECT_NAME@|Valiant|g' \
		-e 's|@PROJECT_BRIEF@|Model-driven, formally modelled C++23 build system for POSIX.1-2024|g' \
		-e "s|@CMAKE_SOURCE_DIR@|$$PWD|g" \
		-e "s|@CMAKE_BINARY_DIR@|$$PWD/$(BUILD_DIR)|g" \
		docs/Doxyfile.in > $@

install: all
	mkdir -p "$(DESTDIR)$(BINDIR)"
	cp $(BUILD_DIR)/valiant "$(DESTDIR)$(BINDIR)/valiant"
	chmod 755 "$(DESTDIR)$(BINDIR)/valiant"
	set -e; for hdr in $(HEADERS); do \
		rel=$${hdr#include/}; \
		dir="$${rel%/*}"; \
		mkdir -p "$(DESTDIR)$(INCLUDEDIR)/$$dir"; \
		cp "$$hdr" "$(DESTDIR)$(INCLUDEDIR)/$$rel"; \
		chmod 644 "$(DESTDIR)$(INCLUDEDIR)/$$rel"; \
	done

uninstall:
	rm -f "$(DESTDIR)$(BINDIR)/valiant"
	set -e; for hdr in $(HEADERS); do \
		rel=$${hdr#include/}; \
		rm -f "$(DESTDIR)$(INCLUDEDIR)/$$rel"; \
	done
	rmdir "$(DESTDIR)$(INCLUDEDIR)/valiant/ast" \
		"$(DESTDIR)$(INCLUDEDIR)/valiant/parser" \
		"$(DESTDIR)$(INCLUDEDIR)/valiant/model" \
		"$(DESTDIR)$(INCLUDEDIR)/valiant/codegen" \
		"$(DESTDIR)$(INCLUDEDIR)/valiant" 2>/dev/null || true

test: all
	cp $(BUILD_DIR)/Makefile $(BUILD_DIR)/stage0.mk
	$(BUILD_DIR)/valiant -S . -B $(BUILD_DIR)
	cmp -s $(BUILD_DIR)/stage0.mk $(BUILD_DIR)/Makefile
	rm -f $(BUILD_DIR)/stage0.mk
	$(BUILD_DIR)/test_phase1_parser
	$(BUILD_DIR)/test_phase2_model
	$(BUILD_DIR)/test_phase3_makefile

verify: test
	$(PYTHON) tools/vanguard/vanguard.py format .
	$(PYTHON) tools/vanguard/vanguard.py dag .
	$(PYTHON) tools/vanguard/vanguard.py code-standards .
	$(PYTHON) tools/vanguard/vanguard.py doxygen . $(BUILD_DIR)
	$(PYTHON) tools/vanguard/vanguard.py ste100 . $(BUILD_DIR)
	$(PYTHON) tools/vanguard/vanguard.py commit-report . --rev HEAD
	$(PYTHON) tools/vanguard/vanguard.py sysml-verify . $(BUILD_DIR)

clean:
	rm -rf $(BUILD_DIR)

.PHONY: all bootstrap install uninstall test verify clean
