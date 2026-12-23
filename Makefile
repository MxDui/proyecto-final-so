CC         := gcc
CFLAGS     := -std=c11 -Wall -Wextra -Wpedantic -O2 -Iinclude
TEST_FLAGS := -Itests
DEPFLAGS   := -MMD -MP
SANFLAGS   := -g -O0 -fsanitize=address,undefined -fno-omit-frame-pointer

BUILD_DIR  := build
BIN_DIR    := bin

# Módulos fuente organizados por dominio
CORE_SRCS    := src/core/procfs.c \
                src/core/cli.c
METRICS_SRCS := src/metrics/cpu_parse.c \
                src/metrics/cpu_compute.c \
                src/metrics/mem.c
UI_SRCS      := src/ui/format.c \
                src/ui/input.c \
                src/ui/term.c

LIB_SRCS   := $(CORE_SRCS) $(METRICS_SRCS) $(UI_SRCS)
APP_SRCS   := src/main.c $(LIB_SRCS)

UNIT_TEST_SRCS := tests/unit/test_procfs.c \
                  tests/unit/test_cpu.c \
                  tests/unit/test_cpu_live.c \
                  tests/unit/test_mem.c
INT_TEST_SRCS  := tests/integration/test_cli.c \
                  tests/integration/test_pty.c
TEST_SRCS      := tests/runner.c $(UNIT_TEST_SRCS) $(INT_TEST_SRCS)

LIB_OBJS   := $(patsubst src/%.c,$(BUILD_DIR)/src/%.o,$(LIB_SRCS))
APP_OBJS   := $(patsubst src/%.c,$(BUILD_DIR)/src/%.o,$(APP_SRCS))
TEST_OBJS  := $(patsubst tests/%.c,$(BUILD_DIR)/tests/%.o,$(TEST_SRCS))
ALL_DEPS   := $(APP_OBJS:.o=.d) $(TEST_OBJS:.o=.d)

BIN        := $(BIN_DIR)/monigen
TEST_BIN   := $(BIN_DIR)/tests

.PHONY: all run once test debug clean help

all: $(BIN)

$(BIN): $(APP_OBJS) | $(BIN_DIR)
	$(CC) $(CFLAGS) -o $@ $(APP_OBJS)

$(BUILD_DIR)/src/%.o: src/%.c
	@mkdir -p $(dir $@)
	$(CC) $(CFLAGS) $(DEPFLAGS) -c -o $@ $<

$(BUILD_DIR)/tests/%.o: tests/%.c
	@mkdir -p $(dir $@)
	$(CC) $(CFLAGS) $(TEST_FLAGS) $(DEPFLAGS) -c -o $@ $<

$(BIN_DIR):
	mkdir -p $@

run: $(BIN)
	./$(BIN)

once: $(BIN)
	./$(BIN) -1 -p

test: $(BIN) $(TEST_BIN)
	./$(TEST_BIN)

$(TEST_BIN): $(TEST_OBJS) $(LIB_OBJS) | $(BIN_DIR)
	$(CC) $(CFLAGS) -o $@ $(TEST_OBJS) $(LIB_OBJS) -lm

debug: | $(BIN_DIR)
	$(CC) $(CFLAGS) $(SANFLAGS) -o $(BIN_DIR)/monigen-asan $(APP_SRCS)
	$(CC) $(CFLAGS) $(TEST_FLAGS) $(SANFLAGS) -o $(BIN_DIR)/tests-asan $(TEST_SRCS) $(LIB_SRCS) -lm
	MONIGEN_BIN=./$(BIN_DIR)/monigen-asan ./$(BIN_DIR)/tests-asan

clean:
	rm -rf $(BUILD_DIR) $(BIN_DIR)

help:
	@echo "Comandos disponibles:"
	@echo "  make          Compila $(BIN)"
	@echo "  make run      Ejecuta el monitor en tiempo real"
	@echo "  make once     Toma una sola muestra en texto plano"
	@echo "  make test     Compila y corre las pruebas por módulo"
	@echo "  make debug    Compila y prueba con AddressSanitizer + UBSan"
	@echo "  make clean    Borra binarios y archivos generados"

-include $(ALL_DEPS)
