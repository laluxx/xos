CC ?= cc
BUILD ?= build
CFLAGS ?= -std=c11 -O2 -g -Wall -Wextra -Wpedantic -Werror
CPPFLAGS ?= -Iinclude -Isrc

SRC := \
	src/hir_util.c \
	src/hir_sha256.c \
	src/hir_hash.c \
	src/hir_schema.c \
	src/hir_builder.c \
	src/hir_seal.c \
	src/hir_verify.c \
	src/hir_diagnostic.c \
	src/hir_qtt_import.c \
	src/hir_render.c
OBJ := $(patsubst src/%.c,$(BUILD)/%.o,$(SRC))
LIBRARY := $(BUILD)/libmonad_hir_graph.a

.PHONY: all clean test qtt-native-check

all: $(LIBRARY)

$(LIBRARY): $(OBJ)
	mkdir -p $(BUILD)
	ar rcs $@ $^

$(BUILD)/%.o: src/%.c include/HIR/graph.h src/hir_internal.h
	mkdir -p $(dir $@)
	$(CC) $(CPPFLAGS) $(CFLAGS) -MMD -MP -c $< -o $@

$(BUILD)/test_hir_kernel: tests/test_hir_kernel.c $(LIBRARY)
	$(CC) $(CPPFLAGS) $(CFLAGS) -DHIR_GRAPH_TESTING $< $(LIBRARY) -o $@

$(BUILD)/test_hir_qtt_import: tests/test_hir_qtt_import.c $(LIBRARY)
	$(CC) $(CPPFLAGS) $(CFLAGS) -DHIR_GRAPH_TESTING $< $(LIBRARY) -o $@

$(BUILD)/test_hir_render: tests/test_hir_render.c $(LIBRARY)
	$(CC) $(CPPFLAGS) $(CFLAGS) -DHIR_GRAPH_TESTING $< $(LIBRARY) -o $@

$(BUILD)/test_hir_instance_schema: tests/test_hir_instance_schema.c $(LIBRARY)
	$(CC) $(CPPFLAGS) $(CFLAGS) -DHIR_GRAPH_TESTING $< $(LIBRARY) -o $@

$(BUILD)/hir_qtt_native_mock.o: integration/hir_qtt_native.c include/HIR/qtt_native.h include/HIR/graph.h tests/qtt_mock/qtt/semantic_ir.h
	mkdir -p $(dir $@)
	$(CC) -Itests/qtt_mock -Iinclude $(CFLAGS) -MMD -MP -c integration/hir_qtt_native.c -o $@

$(BUILD)/test_hir_qtt_native: tests/test_hir_qtt_native.c $(BUILD)/hir_qtt_native_mock.o $(LIBRARY)
	$(CC) -Itests/qtt_mock -Iinclude -Isrc $(CFLAGS) $< $(BUILD)/hir_qtt_native_mock.o $(LIBRARY) -o $@

# Compile the production bridge against the real Monad source tree. QTT_ROOT is
# the directory that contains qtt/, reader.h, types.h and effects/.
qtt-native-check: $(LIBRARY)
	@test -n "$(QTT_ROOT)" || { echo "set QTT_ROOT=/path/to/monad/src" >&2; exit 2; }
	$(CC) -Iinclude -I$(QTT_ROOT) $(CFLAGS) -c integration/hir_qtt_native.c -o /tmp/hir-native-qtt-check.o
	rm -f /tmp/hir-native-qtt-check.o

test: $(BUILD)/test_hir_kernel $(BUILD)/test_hir_qtt_import $(BUILD)/test_hir_render $(BUILD)/test_hir_instance_schema $(BUILD)/test_hir_qtt_native
	./$(BUILD)/test_hir_kernel
	./$(BUILD)/test_hir_qtt_import
	./$(BUILD)/test_hir_render
	./$(BUILD)/test_hir_instance_schema
	./$(BUILD)/test_hir_qtt_native

clean:
	rm -f $(OBJ) $(LIBRARY) \
		$(BUILD)/test_hir_kernel $(BUILD)/test_hir_qtt_import \
		$(BUILD)/test_hir_render $(BUILD)/test_hir_instance_schema \
		$(BUILD)/hir_qtt_native_mock.o $(BUILD)/hir_qtt_native_mock.d \
		$(BUILD)/test_hir_qtt_native $(BUILD)/test_hir_kernel.d \
		$(BUILD)/test_hir_qtt_import.d $(BUILD)/test_hir_render.d \
		$(BUILD)/test_hir_instance_schema.d $(BUILD)/test_hir_qtt_native.d

-include $(OBJ:.o=.d) $(BUILD)/hir_qtt_native_mock.d
