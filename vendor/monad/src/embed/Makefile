CC ?= cc
AR ?= ar

BASE_CFLAGS := -std=c11 -O2 -g -Wall -Wextra -Wpedantic -Werror
CFLAGS ?= $(BASE_CFLAGS)
CPPFLAGS ?= -Iinclude -D_POSIX_C_SOURCE=200809L
LDFLAGS ?=
LDLIBS ?= -pthread
BUILD_DIR ?= build

# The embedding runtime is split into five translation units along its
# subsystem boundaries: lifecycle, foreign types, the native binding
# registry, dynamic values, and the object space.
EMBED_SOURCES := runtime.c foreign.c registry.c value.c object_space.c
EMBED_HEADERS := include/monad/embed.h runtime_internal.h \
	registry_internal.h value_internal.h object_space_internal.h
RUNTIME_OBJS := $(addprefix $(BUILD_DIR)/,$(EMBED_SOURCES:.c=.o))
SURFACE_OBJ := $(BUILD_DIR)/monad.o
RUNTIME_LIB := $(BUILD_DIR)/libmonad-embed.a
SURFACE_LIB := $(BUILD_DIR)/libmonad-surface.a

TEST_NAMES := \
	runtime_contract_regression \
	runtime_regression \
	runtime_registry_index_regression \
	runtime_registry_concurrency_regression \
	module_descriptor_regression \
	module_init_concurrency_regression \
	editor_dynamic_regression \
	object_space_index_regression \
	value_release_regression \
	dynamic_value_release_regression \
	immediate_i64_regression \
	allocation_failure_regression \
	surface_generic_regression
TEST_BINS := $(addprefix $(BUILD_DIR)/tests/,$(TEST_NAMES))
BENCH_NAMES := editor_lookup_bench runtime_registry_bench registry_lookup_contention_bench
BENCH_BINS := $(addprefix $(BUILD_DIR)/bench/,$(BENCH_NAMES))
REGISTRY_AB_DIR := $(BUILD_DIR)/bench/registry-ab

.PHONY: all clean test check sanitize thread-sanitize bench bench-registry-ab integration-check bench-compare test-compare

all: $(RUNTIME_LIB) $(SURFACE_LIB)

$(BUILD_DIR):
	mkdir -p $@

$(BUILD_DIR)/tests $(BUILD_DIR)/bench:
	mkdir -p $@

$(BUILD_DIR)/%.o: %.c $(EMBED_HEADERS) | $(BUILD_DIR)
	$(CC) $(CPPFLAGS) -DMONAD_EMBED_BUILD $(CFLAGS) -pthread -c $< -o $@

$(SURFACE_OBJ): monad.c include/monad/monad.h include/monad/embed.h \
		runtime_internal.h surface_internal.h | $(BUILD_DIR)
	$(CC) $(CPPFLAGS) -DMONAD_EMBED_BUILD $(CFLAGS) -pthread -c $< -o $@

$(RUNTIME_LIB): $(RUNTIME_OBJS)
	rm -f $@
	$(AR) rcs $@ $^

$(SURFACE_LIB): $(RUNTIME_OBJS) $(SURFACE_OBJ)
	rm -f $@
	$(AR) rcs $@ $^

$(BUILD_DIR)/tests/runtime_contract_regression: tests/runtime_contract_regression.c $(RUNTIME_OBJS) | $(BUILD_DIR)/tests
	$(CC) $(CPPFLAGS) $(CFLAGS) -pthread $< $(RUNTIME_OBJS) $(LDFLAGS) $(LDLIBS) -o $@

$(BUILD_DIR)/tests/runtime_regression: tests/runtime_regression.c $(RUNTIME_OBJS) | $(BUILD_DIR)/tests
	$(CC) $(CPPFLAGS) $(CFLAGS) -pthread $< $(RUNTIME_OBJS) $(LDFLAGS) $(LDLIBS) -o $@

$(BUILD_DIR)/tests/runtime_registry_index_regression: tests/runtime_registry_index_regression.c $(RUNTIME_OBJS) | $(BUILD_DIR)/tests
	$(CC) $(CPPFLAGS) $(CFLAGS) -pthread $< $(RUNTIME_OBJS) $(LDFLAGS) $(LDLIBS) -o $@

$(BUILD_DIR)/tests/runtime_registry_concurrency_regression: tests/runtime_registry_concurrency_regression.c $(RUNTIME_OBJS) | $(BUILD_DIR)/tests
	$(CC) $(CPPFLAGS) $(CFLAGS) -pthread $< $(RUNTIME_OBJS) $(LDFLAGS) $(LDLIBS) -o $@

$(BUILD_DIR)/tests/module_descriptor_regression: tests/module_descriptor_regression.c $(RUNTIME_OBJS) | $(BUILD_DIR)/tests
	$(CC) $(CPPFLAGS) $(CFLAGS) -pthread $< $(RUNTIME_OBJS) $(LDFLAGS) $(LDLIBS) -o $@

$(BUILD_DIR)/tests/module_init_concurrency_regression: tests/module_init_concurrency_regression.c $(RUNTIME_OBJS) | $(BUILD_DIR)/tests
	$(CC) $(CPPFLAGS) $(CFLAGS) -pthread $< $(RUNTIME_OBJS) $(LDFLAGS) $(LDLIBS) -o $@

$(BUILD_DIR)/tests/editor_dynamic_regression: tests/editor_dynamic_regression.c $(RUNTIME_OBJS) | $(BUILD_DIR)/tests
	$(CC) $(CPPFLAGS) $(CFLAGS) -pthread $< $(RUNTIME_OBJS) $(LDFLAGS) $(LDLIBS) -o $@

$(BUILD_DIR)/tests/object_space_index_regression: tests/object_space_index_regression.c $(RUNTIME_OBJS) | $(BUILD_DIR)/tests
	$(CC) $(CPPFLAGS) $(CFLAGS) -pthread $< $(RUNTIME_OBJS) $(LDFLAGS) $(LDLIBS) -o $@

$(BUILD_DIR)/tests/surface_generic_regression: tests/surface_generic_regression.c $(RUNTIME_OBJS) $(SURFACE_OBJ) | $(BUILD_DIR)/tests
	$(CC) $(CPPFLAGS) $(CFLAGS) -pthread $< $(RUNTIME_OBJS) $(SURFACE_OBJ) $(LDFLAGS) $(LDLIBS) -o $@

$(BUILD_DIR)/tests/allocation_failure_regression: tests/allocation_failure_regression.c $(RUNTIME_OBJS) $(SURFACE_OBJ) | $(BUILD_DIR)/tests
	$(CC) $(CPPFLAGS) $(CFLAGS) -pthread $< $(RUNTIME_OBJS) $(SURFACE_OBJ) \
		-Wl,--wrap=malloc -Wl,--wrap=calloc -Wl,--wrap=realloc -Wl,--wrap=free \
		$(LDFLAGS) $(LDLIBS) -o $@

$(BUILD_DIR)/tests/value_release_regression: tests/value_release_regression.c $(RUNTIME_OBJS) | $(BUILD_DIR)/tests
	$(CC) $(CPPFLAGS) $(CFLAGS) -pthread $< $(RUNTIME_OBJS) $(LDFLAGS) $(LDLIBS) -o $@

$(BUILD_DIR)/tests/dynamic_value_release_regression: tests/dynamic_value_release_regression.c $(RUNTIME_OBJS) | $(BUILD_DIR)/tests
	$(CC) $(CPPFLAGS) $(CFLAGS) -pthread $< $(RUNTIME_OBJS) $(LDFLAGS) $(LDLIBS) -o $@

$(BUILD_DIR)/tests/immediate_i64_regression: tests/immediate_i64_regression.c $(RUNTIME_OBJS) | $(BUILD_DIR)/tests
	$(CC) $(CPPFLAGS) $(CFLAGS) -pthread $< $(RUNTIME_OBJS) $(LDFLAGS) $(LDLIBS) -o $@

# Keep this subsystem test target runnable from an extracted embed archive.
# The parent-tree benchmark report contracts remain available as test-compare
# and are run explicitly by the repository's ./make front door.
check test: $(TEST_BINS)
	@set -e; for test in $(TEST_BINS); do \
		echo "==> $$test"; \
		$$test; \
	done

sanitize:
	$(MAKE) BUILD_DIR=$(BUILD_DIR)/sanitize \
		CFLAGS='-std=c11 -O1 -g -Wall -Wextra -Wpedantic -Werror -fno-omit-frame-pointer -fsanitize=address,undefined' \
		LDFLAGS='-fsanitize=address,undefined' test

thread-sanitize:
	$(MAKE) BUILD_DIR=$(BUILD_DIR)/thread-sanitize \
		CFLAGS='-std=c11 -O1 -g -Wall -Wextra -Wpedantic -Werror -fno-omit-frame-pointer -fsanitize=thread' \
		LDFLAGS='-fsanitize=thread' test

$(BUILD_DIR)/bench/%: bench/%.c $(RUNTIME_OBJS) | $(BUILD_DIR)/bench
	$(CC) $(CPPFLAGS) -std=c11 -O3 -g -Wall -Wextra -Wpedantic -Werror -pthread \
		$< $(RUNTIME_OBJS) $(LDFLAGS) $(LDLIBS) -o $@

$(REGISTRY_AB_DIR):
	mkdir -p $@

$(REGISTRY_AB_DIR)/registry-rw.o: registry.c $(EMBED_HEADERS) | $(REGISTRY_AB_DIR)
	$(CC) $(CPPFLAGS) -DMONAD_EMBED_BUILD -std=c11 -O3 -g -Wall -Wextra -Wpedantic -Werror -pthread -c $< -o $@

$(REGISTRY_AB_DIR)/registry-mutex.o: registry.c $(EMBED_HEADERS) | $(REGISTRY_AB_DIR)
	$(CC) $(CPPFLAGS) -DMONAD_EMBED_BUILD -DMONAD_REGISTRY_MUTEX_READ -std=c11 -O3 -g -Wall -Wextra -Wpedantic -Werror -pthread -c $< -o $@

$(REGISTRY_AB_DIR)/rw: bench/registry_lookup_contention_bench.c $(RUNTIME_OBJS) $(REGISTRY_AB_DIR)/registry-rw.o
	$(CC) $(CPPFLAGS) -std=c11 -O3 -g -Wall -Wextra -Wpedantic -Werror -pthread $< \
		$(filter-out $(BUILD_DIR)/registry.o,$(RUNTIME_OBJS)) $(REGISTRY_AB_DIR)/registry-rw.o $(LDFLAGS) $(LDLIBS) -o $@

$(REGISTRY_AB_DIR)/mutex: bench/registry_lookup_contention_bench.c $(RUNTIME_OBJS) $(REGISTRY_AB_DIR)/registry-mutex.o
	$(CC) $(CPPFLAGS) -std=c11 -O3 -g -Wall -Wextra -Wpedantic -Werror -pthread $< \
		$(filter-out $(BUILD_DIR)/registry.o,$(RUNTIME_OBJS)) $(REGISTRY_AB_DIR)/registry-mutex.o $(LDFLAGS) $(LDLIBS) -o $@

bench: $(BENCH_BINS)
	@set -e; for bench in $(BENCH_BINS); do \
		echo "==> $$bench"; \
		if [ "$$bench" = "$(BUILD_DIR)/bench/registry_lookup_contention_bench" ]; then \
			for repeat in 1 2 3 4 5 6 7; do for threads in 1 2 4 8; do \
				$$bench $$threads 300000; done; done; \
		else $$bench; fi; \
		 done

bench-registry-ab: $(REGISTRY_AB_DIR)/rw $(REGISTRY_AB_DIR)/mutex
	@set -e; for repeat in 1 2 3 4 5 6 7; do \
		for threads in 1 2 4 8; do \
			if [ $$((repeat % 2)) -eq 1 ]; then \
				$(REGISTRY_AB_DIR)/rw $$threads 300000; \
				$(REGISTRY_AB_DIR)/mutex $$threads 300000; \
			else \
				$(REGISTRY_AB_DIR)/mutex $$threads 300000; \
				$(REGISTRY_AB_DIR)/rw $$threads 300000; \
			fi; \
		done; \
	done

# Opt-in three-runtime C boundary timings; missing dependencies fail closed.
# BENCH_COMPARE_ARGS supports case selectors, repeats and JSON output paths.
bench-compare:
	python3 bench/compare/compare.py $(BENCH_COMPARE_ARGS)

# Pure report contracts require no Guile/Emacs or timed performance threshold.
test-compare:
	python3 bench/compare/test_compare.py


# Compile the compiler-facing embedding files against the real Monad source
# tree. MONAD_SRC_ROOT is the directory containing infer.h, qtt/, effects/,
# codegen.h, etc. LLVM_CFLAGS may be supplied by the parent build.
integration-check:
	@test -n "$(MONAD_SRC_ROOT)" || { echo "set MONAD_SRC_ROOT=/path/to/monad/src" >&2; exit 2; }
	@tmp=$$(mktemp -d); trap 'rm -rf "$$tmp"' EXIT; \
	for source in compiler.c compiler_native.c frontend_transaction.c infer_support.c native_compile.c surface_compiler.c surface_load.c; do \
		echo "==> $$source"; \
		$(CC) $(CPPFLAGS) -I$(MONAD_SRC_ROOT)/embed -I$(MONAD_SRC_ROOT) $(LLVM_CFLAGS) $(CFLAGS) -pthread -c $$source -o $$tmp/$${source%.c}.o || exit $$?; \
	done

clean:
	rm -rf $(BUILD_DIR)
