# /// Makefile — Monad Emit and sealed graph HIR build/release contract
# //// Toolchain and build graph
CC ?= cc
AR ?= ar
PYTHON ?= python3
BUILD ?= build
JOBS ?= 8
CFLAGS ?= -std=gnu11 -O2 -g -Wall -Wextra -Werror
CPPFLAGS ?= -I. -I../HIR/include -idirafter ..
LDLIBS ?= -lm -ldl -pthread
ARFLAGS = rcsD

SOURCES := $(sort $(wildcard *.c))
HIR_BUILD := $(abspath $(BUILD)/hir_graph)
HIR_LIBRARY := $(HIR_BUILD)/libmonad_hir_graph.a
HIR_KERNEL_SOURCES := $(sort $(wildcard ../HIR/src/*.c))
HIR_KERNEL_HEADERS := $(sort $(wildcard ../HIR/include/HIR/*.h)) \
	../HIR/src/hir_internal.h
HIR_ADAPTER_SOURCES := integration/hir_graph_emit.c \
	integration/hir_graph_emit_artifact.c
HIR_ADAPTER_OBJECTS := $(patsubst integration/%.c,$(BUILD)/integration/%.o,\
	$(HIR_ADAPTER_SOURCES))
DIAGNOSTIC_OBJECT := $(BUILD)/compiler_diagnostic.o
OBJECTS := $(patsubst %.c,$(BUILD)/%.o,$(SOURCES)) $(DIAGNOSTIC_OBJECT) \
	$(HIR_ADAPTER_OBJECTS)
DEPS := $(OBJECTS:.o=.d)
HIR_GRAPH_TEST_DEPS := $(BUILD)/hir_qtt_native_mock.d $(BUILD)/hir_qtt_native_stubs.d
LIBRARY := $(BUILD)/libmonad_emit.a
HIR_GRAPH_TEST_SOURCES := tests/test_emit_hir_graph.c tests/test_emit_hir_graph_artifact.c
TEST_SOURCES := $(filter-out $(HIR_GRAPH_TEST_SOURCES),$(sort $(wildcard tests/test_*.c)))
TEST_BINS := $(patsubst tests/%.c,$(BUILD)/%,$(TEST_SOURCES))
HIR_GRAPH_TEST_BINS := $(patsubst tests/%.c,$(BUILD)/%,$(HIR_GRAPH_TEST_SOURCES))
TEST_ENV ?=
ORACLE := $(BUILD)/oracle_driver
ANALYZE_SOURCES ?= binary.c runtime_abi.c opt_pipeline.c opt_sroa.c \
	opt_facts.c opt_algebraic.c opt_loop_unroll.c opt_profile_layout.c \
	verify.c machine.c integration/hir_graph_emit.c \
	integration/hir_graph_emit_artifact.c

.PHONY: all test check syntax tests audit oracle analyze analyze-all \
	check-gcc check-clang sanitize coverage fuzz-mdir release-check \
	hir-native-acceptance hir-patterns-acceptance hir-contracts \
	hir-lisp-acceptance hir-context-acceptance hir-a64-acceptance \
	hir-c-a64-acceptance hir-typed-acceptance hir-graph-acceptance clean

all: $(LIBRARY) $(HIR_LIBRARY)

$(BUILD):
	mkdir -p $@

$(BUILD)/%.o: %.c | $(BUILD)
	$(CC) $(CPPFLAGS) $(CFLAGS) -MMD -MP -c $< -o $@

$(DIAGNOSTIC_OBJECT): ../compiler_diagnostic.c ../compiler_diagnostic.h \
		../compiler_diagnostic.def | $(BUILD)
	$(CC) $(CPPFLAGS) $(CFLAGS) -MMD -MP -c $< -o $@

$(HIR_LIBRARY): ../HIR/Makefile $(HIR_KERNEL_SOURCES) $(HIR_KERNEL_HEADERS)
	$(MAKE) -C ../HIR BUILD=$(HIR_BUILD) all

$(BUILD)/integration/%.o: integration/%.c $(HIR_LIBRARY)
	mkdir -p $(dir $@)
	$(CC) $(CPPFLAGS) $(CFLAGS) -MMD -MP -c $< -o $@

$(LIBRARY): $(OBJECTS)
	$(AR) $(ARFLAGS) $@ $^

-include $(DEPS) $(HIR_GRAPH_TEST_DEPS)

# //// Fast local contracts
syntax:
	@set -e; for f in $(SOURCES) ../compiler_diagnostic.c \
	  $(HIR_ADAPTER_SOURCES) $(TEST_SOURCES) \
	  $(HIR_GRAPH_TEST_SOURCES) tests/hir_graph_native_caller.c tests/oracle_driver.c; do \
	  $(CC) $(CPPFLAGS) -std=gnu11 -Wall -Wextra -Werror -fsyntax-only $$f; \
	done

$(BUILD)/test_%: tests/test_%.c $(LIBRARY)
	$(CC) $(CPPFLAGS) $(CFLAGS) $< $(LIBRARY) $(LDLIBS) -o $@

$(BUILD)/test_emit_cli: tests/test_emit_cli.c $(LIBRARY) ../compiler_diagnostic.c \
		../compiler_diagnostic.h ../compiler_diagnostic.def
	$(CC) $(CPPFLAGS) $(CFLAGS) $< ../compiler_diagnostic.c $(LIBRARY) \
	  $(LDLIBS) -o $@

tests: $(TEST_BINS)
	@set -e; for t in $(TEST_BINS); do $(TEST_ENV) ./$$t; done

audit:
	$(PYTHON) tests/audit_tree.py

# //// Sealed graph HIR -> Emit native acceptance
$(BUILD)/test_emit_hir_graph: tests/test_emit_hir_graph.c $(LIBRARY) $(HIR_LIBRARY)
	$(CC) $(CPPFLAGS) $(CFLAGS) $< $(LIBRARY) $(HIR_LIBRARY) $(LDLIBS) -o $@

$(BUILD)/hir_qtt_native_mock.o: ../HIR/integration/hir_qtt_native.c ../HIR/include/HIR/qtt_native.h ../HIR/tests/qtt_mock/qtt/semantic_ir.h
	mkdir -p $(dir $@)
	$(CC) $(CPPFLAGS) -I../HIR/tests/qtt_mock $(CFLAGS) -MMD -MP -c $< -o $@

$(BUILD)/hir_qtt_native_stubs.o: ../HIR/tests/test_hir_qtt_native.c ../HIR/tests/qtt_mock/qtt/semantic_ir.h
	mkdir -p $(dir $@)
	$(CC) $(CPPFLAGS) -I../HIR/tests/qtt_mock -I../HIR/src $(CFLAGS) \
	  -Dmain=hir_qtt_fixture_main -MMD -MP -c $< -o $@

$(BUILD)/test_emit_hir_graph_artifact: tests/test_emit_hir_graph_artifact.c \
		$(BUILD)/hir_qtt_native_mock.o $(BUILD)/hir_qtt_native_stubs.o \
		$(LIBRARY) $(HIR_LIBRARY)
	$(CC) $(CPPFLAGS) -I../HIR/tests/qtt_mock $(CFLAGS) $< \
	  $(BUILD)/hir_qtt_native_mock.o $(BUILD)/hir_qtt_native_stubs.o \
	  $(LIBRARY) $(HIR_LIBRARY) $(LDLIBS) -o $@

hir-graph-acceptance: $(HIR_GRAPH_TEST_BINS)
	@mkdir -p $(BUILD)
	MONAD_EMIT_BUILD_DIR='$(abspath $(BUILD))' $(TEST_ENV) ./$(BUILD)/test_emit_hir_graph
	MONAD_EMIT_BUILD_DIR='$(abspath $(BUILD))' $(TEST_ENV) ./$(BUILD)/test_emit_hir_graph_artifact
	$(CC) -no-pie tests/hir_graph_native_caller.c \
	  $(BUILD)/hir_graph_entry.o $(BUILD)/hir_qtt_artifact_entry.o \
	  -o $(BUILD)/hir_graph_native
	./$(BUILD)/hir_graph_native
	$(CC) -no-pie tests/hir_graph_native_caller.c \
	  $(BUILD)/hir_graph_entry_o2.o $(BUILD)/hir_qtt_artifact_entry_o2.o \
	  -o $(BUILD)/hir_graph_native_o2
	./$(BUILD)/hir_graph_native_o2

test check: syntax audit tests hir-graph-acceptance

# //// Cycle 08: guarded AArch64 PHIs and shared C/Monad frontend boundary
hir-c-a64-acceptance: $(BUILD)/test_emit_hir_a64_phi
	./$(BUILD)/test_emit_hir_a64_phi
	$(PYTHON) -m unittest discover -s contrats -p 'test_hir_c_a64_phi.py' -v

# //// Cycle 10: persistent typed HIR, scalar ABI planning and bitvector oracle
hir-typed-acceptance: $(BUILD)/test_emit_hir_typed $(BUILD)/test_emit_hir_bitvector
	./$(BUILD)/test_emit_hir_typed
	./$(BUILD)/test_emit_hir_bitvector
	$(PYTHON) -m unittest discover -s contrats -p 'test_hir_typed.py' -v

# //// Native semantic oracle
$(ORACLE): tests/oracle_driver.c $(LIBRARY)
	$(CC) $(CPPFLAGS) $(CFLAGS) $< $(LIBRARY) $(LDLIBS) -o $@

oracle: $(ORACLE)
	./$(ORACLE)

# //// Independent compiler and sanitizer gates
check-gcc:
	$(MAKE) BUILD=build/gcc CC=gcc \
	  CFLAGS='-std=gnu11 -O2 -g -Wall -Wextra -Werror' check

check-clang:
	$(MAKE) BUILD=build/clang CC=clang \
	  CFLAGS='-std=gnu11 -O2 -g -Wall -Wextra -Wpedantic -Werror' check

sanitize:
	$(MAKE) BUILD=build/sanitize CC=clang \
	  CFLAGS='-std=gnu11 -O1 -g -Wall -Wextra -Wpedantic -Werror -fno-omit-frame-pointer -fno-sanitize-recover=all -fsanitize=address,undefined' \
	  TEST_ENV='MONAD_EMIT_TEST_PROGRAMS=8 MONAD_EMIT_TEST_INPUTS=8' check

# //// Cross-component native acceptance: the same HIR module object is
# linked and called both before and after module-level optimization.
hir-native-acceptance: $(BUILD)/test_emit_hir_native
	./$(BUILD)/test_emit_hir_native
	$(CC) -no-pie tests/hir_entry_driver.c $(BUILD)/hir_entry.o -o $(BUILD)/hir_entry_driver
	./$(BUILD)/hir_entry_driver
	$(CC) -no-pie tests/hir_entry_driver.c $(BUILD)/hir_entry_optimized.o -o $(BUILD)/hir_entry_optimized_driver
	./$(BUILD)/hir_entry_optimized_driver

# //// Portable Python behavioral contracts (user-requested contrats/)
hir-contracts:
	$(PYTHON) -m unittest discover -s contrats -p 'test_*.py' -v

# //// Cycle 05: independently linked exhaustive tagged-pattern corpus.
# Python contracts also run this; the Make target enables CI without Python.
hir-patterns-acceptance: $(BUILD)/test_emit_hir_patterns
	./$(BUILD)/test_emit_hir_patterns
	./$(BUILD)/test_emit_hir_patterns --objects
	$(CC) -no-pie tests/hir_patterns_native_caller.c \
	  $(BUILD)/hir_option_case.o $(BUILD)/hir_result_case.o \
	  $(BUILD)/hir_option_safe_div.o $(BUILD)/hir_extreme_payload.o \
	  $(BUILD)/hir_nested_tags_case.o \
	  -o $(BUILD)/hir_patterns_native
	./$(BUILD)/hir_patterns_native
	$(CC) -no-pie tests/hir_patterns_native_caller.c \
	  $(BUILD)/hir_option_case_opt.o $(BUILD)/hir_result_case_opt.o \
	  $(BUILD)/hir_option_safe_div_opt.o $(BUILD)/hir_extreme_payload_opt.o \
	  $(BUILD)/hir_nested_tags_case_opt.o \
	  -o $(BUILD)/hir_patterns_native_opt
	./$(BUILD)/hir_patterns_native_opt

# //// Cycle 06: canonical Lisp/HIR and isolated compilation acceptance
hir-lisp-acceptance: $(BUILD)/test_emit_hir_sexp
	./$(BUILD)/test_emit_hir_sexp

# The context test includes a deliberately failing per-pass callback; the
# expected diagnostic on stderr is a checked rollback, not a suite failure.
hir-context-acceptance: $(BUILD)/test_emit_hir_context
	./$(BUILD)/test_emit_hir_context

# //// Cycle 07: cross-target AArch64 object/relocation acceptance
hir-a64-acceptance: $(BUILD)/test_emit_hir_a64
	mkdir -p build
	./$(BUILD)/test_emit_hir_a64
	./$(BUILD)/test_emit_hir_a64 --negative
	$(PYTHON) -m unittest discover -s contrats -p 'test_hir_a64.py' -v

# //// Static analysis
analyze:
	@set -e; for f in $(ANALYZE_SOURCES); do \
	  echo "ANALYZE $$f"; \
	  clang --analyze $(CPPFLAGS) -std=gnu11 -Wall -Wextra -Wpedantic -Werror $$f; \
	done

analyze-all:
	@set -e; for f in $(SOURCES) $(HIR_ADAPTER_SOURCES); do \
	  echo "ANALYZE $$f"; \
	  clang --analyze $(CPPFLAGS) -std=gnu11 -Wall -Wextra -Wpedantic -Werror $$f; \
	done

# //// Coverage and hostile-input fuzzing
coverage:
	$(MAKE) BUILD=build/coverage CC=gcc \
	  CFLAGS='-std=gnu11 -O0 -g -Wall -Wextra -Werror --coverage' \
	  LDLIBS='$(LDLIBS) --coverage' check
	@echo 'coverage data written under build/coverage'

fuzz-mdir:
	$(MAKE) BUILD=build/fuzz CC=clang \
	  CFLAGS='-std=gnu11 -O1 -g -Wall -Wextra -Wpedantic -Werror -fno-omit-frame-pointer -fno-sanitize-recover=all -fsanitize=fuzzer-no-link,address,undefined' all
	clang $(CPPFLAGS) -std=gnu11 -O1 -g -fno-omit-frame-pointer \
	  -fsanitize=fuzzer,address,undefined tests/fuzz_mdir.c \
	  build/fuzz/libmonad_emit.a $(LDLIBS) -o build/fuzz/fuzz_mdir
	@echo 'run with: build/fuzz/fuzz_mdir -max_total_time=30'

# //// Release handoff gate
# Keep each configuration in an independent build directory so release checks do
# not race through shared objects or silently reuse incompatible instrumentation.
release-check: audit check-gcc check-clang sanitize analyze hir-native-acceptance
	$(MAKE) BUILD=build/release CC=gcc \
	  CFLAGS='-std=gnu11 -O2 -g -Wall -Wextra -Werror' check oracle

clean:
	rm -rf build
