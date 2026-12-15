#include "runtime.h"
#include "live_eval.h"

#include <stdbool.h>
#include <errno.h>
#include <stdio.h>
#include <stdatomic.h>
#include <stdlib.h>
#include <string.h>

#if !defined(_WIN32)
#include <pthread.h>
#include <signal.h>
#include <unistd.h>
#include "mimg/control.h"

static _Atomic(MonadControlServer *) runtime_control;
static pthread_mutex_t runtime_control_lock = PTHREAD_MUTEX_INITIALIZER;
static pthread_t runtime_main_thread;
/* Evaluation runs on the control-server thread while the program's main
 * thread is deliberately paused.  A target function called by the evaluator
 * must not enter the cooperative pause checkpoint: doing so would make the
 * evaluator wait for the resume that it is responsible for returning. */
static _Thread_local bool runtime_evaluating;
static struct sigaction runtime_previous_wake_action;
static bool runtime_wake_action_installed;
static MonadLiveEvaluator *runtime_evaluator;

#define RUNTIME_OUTPUT_CAPACITY (64u * 1024u)
static unsigned char runtime_output[RUNTIME_OUTPUT_CAPACITY];
static uint64_t runtime_output_total;
static pthread_mutex_t runtime_output_lock = PTHREAD_MUTEX_INITIALIZER;
static pthread_t runtime_output_thread;
static int runtime_output_read_fd = -1;
static int runtime_saved_stdout = -1;
static bool runtime_output_started;

static void runtime_output_append(const unsigned char *bytes, size_t length) {
    pthread_mutex_lock(&runtime_output_lock);
    for (size_t i = 0; i < length; ++i) {
        runtime_output[runtime_output_total % RUNTIME_OUTPUT_CAPACITY] = bytes[i];
        ++runtime_output_total;
    }
    pthread_mutex_unlock(&runtime_output_lock);
}

static void *runtime_output_main(void *unused) {
    (void)unused;
    unsigned char buffer[4096];
    for (;;) {
        ssize_t count = read(runtime_output_read_fd, buffer, sizeof(buffer));
        if (count < 0 && errno == EINTR) continue;
        if (count <= 0) break;
        runtime_output_append(buffer, (size_t)count);
        if (runtime_saved_stdout >= 0) {
            size_t offset = 0;
            while (offset < (size_t)count) {
                ssize_t written = write(runtime_saved_stdout, buffer + offset,
                                        (size_t)count - offset);
                if (written < 0 && errno == EINTR) continue;
                if (written <= 0) break;
                offset += (size_t)written;
            }
        }
    }
    return NULL;
}

static bool runtime_output_start(void) {
    int descriptors[2];
    fflush(stdout); fflush(stderr);
    if (pipe(descriptors) != 0) return false;
    runtime_saved_stdout = dup(STDOUT_FILENO);
    if (runtime_saved_stdout < 0 ||
        dup2(descriptors[1], STDOUT_FILENO) < 0) {
        close(descriptors[0]); close(descriptors[1]);
        return false;
    }
    close(descriptors[1]);
    runtime_output_read_fd = descriptors[0];
    /* A live program's stdout is now a pipe, which would otherwise become
     * block-buffered and hide fresh lines from an attached REPL. */
    setvbuf(stdout, NULL, _IOLBF, 0);
    if (pthread_create(&runtime_output_thread, NULL,
                       runtime_output_main, NULL) != 0) {
        dup2(runtime_saved_stdout, STDOUT_FILENO);
        close(runtime_saved_stdout);
        close(runtime_output_read_fd);
        runtime_saved_stdout = runtime_output_read_fd = -1;
        return false;
    }
    runtime_output_started = true;
    return true;
}

static void runtime_output_stop(void) {
    if (!runtime_output_started) return;
    fflush(stdout); fflush(stderr);
    dup2(runtime_saved_stdout, STDOUT_FILENO);
    pthread_join(runtime_output_thread, NULL);
    close(runtime_saved_stdout);
    runtime_saved_stdout = -1;
    close(runtime_output_read_fd);
    runtime_output_read_fd = -1;
    runtime_output_started = false;
}

static bool runtime_read_output(void *context, uint64_t cursor, char *output,
                                uint32_t capacity, uint32_t *length,
                                uint64_t *next_cursor, bool *dropped) {
    (void)context;
    if (!output || !length || !next_cursor || !dropped) return false;
    pthread_mutex_lock(&runtime_output_lock);
    uint64_t oldest = runtime_output_total > RUNTIME_OUTPUT_CAPACITY
        ? runtime_output_total - RUNTIME_OUTPUT_CAPACITY : 0;
    *dropped = cursor < oldest;
    if (cursor < oldest) cursor = oldest;
    if (cursor > runtime_output_total) cursor = runtime_output_total;
    uint64_t available = runtime_output_total - cursor;
    uint32_t count = available < capacity ? (uint32_t)available : capacity;
    for (uint32_t i = 0; i < count; ++i)
        output[i] = (char)runtime_output[(cursor + i) % RUNTIME_OUTPUT_CAPACITY];
    *length = count;
    *next_cursor = cursor + count;
    pthread_mutex_unlock(&runtime_output_lock);
    return true;
}

typedef struct {
    char *header;
    bool system_include;
} RuntimeLiveInclude;

typedef struct {
    char *name;
    char *symbol;
    char *type;
    void *address;
} RuntimeLiveGlobal;

typedef struct {
    char *name;
    char *symbol;
    char *scheme;
    void *address;
    bool closure_abi;
} RuntimeLiveFunction;

static RuntimeLiveInclude *runtime_includes;
static size_t runtime_include_count;
static RuntimeLiveGlobal *runtime_globals;
static size_t runtime_global_count;
static RuntimeLiveFunction *runtime_functions;
static size_t runtime_function_count;
static char *runtime_source_path;

void __monad_live_register_include(const char *header, int system_include) {
    if (!header || !*header) return;
    RuntimeLiveInclude *grown = realloc(
        runtime_includes, sizeof(*grown) * (runtime_include_count + 1));
    if (!grown) return;
    runtime_includes = grown;
    runtime_includes[runtime_include_count++] = (RuntimeLiveInclude){
        strdup(header), system_include != 0
    };
}

void __monad_live_register_global(const char *name, const char *symbol,
                                  const char *type, void *address) {
    if (!name || !symbol || !type || !address) return;
    RuntimeLiveGlobal *grown = realloc(
        runtime_globals, sizeof(*grown) * (runtime_global_count + 1));
    if (!grown) return;
    runtime_globals = grown;
    runtime_globals[runtime_global_count++] = (RuntimeLiveGlobal){
        strdup(name), strdup(symbol), strdup(type), address
    };
}

void __monad_live_register_function(const char *name, const char *symbol,
                                    const char *scheme, void *address,
                                    int closure_abi) {
    if (!name || !*name || !symbol || !*symbol || !scheme || !*scheme ||
        !address)
        return;
    RuntimeLiveFunction *grown = realloc(
        runtime_functions, sizeof(*grown) * (runtime_function_count + 1));
    if (!grown) return;
    runtime_functions = grown;
    runtime_functions[runtime_function_count++] = (RuntimeLiveFunction){
        strdup(name), strdup(symbol), strdup(scheme), address,
        closure_abi != 0
    };
}

void __monad_live_register_source(const char *source_path) {
    if (!source_path || !*source_path) return;
    char resolved[4096];
    const char *chosen = realpath(source_path, resolved);
    char *copy = strdup(chosen ? chosen : source_path);
    if (!copy) return;
    free(runtime_source_path);
    runtime_source_path = copy;
}

static bool runtime_create_evaluator(void) {
    runtime_evaluator = monad_live_evaluator_create();
    if (!runtime_evaluator) return false;
    for (size_t i = 0; i < runtime_include_count; ++i)
        if (!monad_live_evaluator_include(runtime_evaluator,
                                          runtime_includes[i].header,
                                          runtime_includes[i].system_include))
            return false;
    for (size_t i = 0; i < runtime_global_count; ++i) {
        RuntimeLiveGlobal *global = &runtime_globals[i];
        if (!monad_live_evaluator_global(runtime_evaluator, global->name,
                                         global->symbol, global->type,
                                         global->address))
            return false;
    }
    for (size_t i = 0; i < runtime_function_count; ++i) {
        RuntimeLiveFunction *function = &runtime_functions[i];
        if (!monad_live_evaluator_function(
                runtime_evaluator, function->name, function->symbol,
                function->scheme, function->address, function->closure_abi))
            return false;
    }
    return true;
}

static void runtime_wake_signal(int signal_number) {
    (void)signal_number;
}

static void runtime_wake(void *context) {
    (void)context;
    pthread_kill(runtime_main_thread, SIGUSR2);
}

static bool runtime_evaluate(void *context, const char *source,
                             char *output, uint32_t capacity,
                             uint32_t *length, bool *succeeded) {
    (void)context;
    if (!source || !output || !capacity || !length || !succeeded) return false;
    if (!runtime_evaluator && !runtime_create_evaluator()) return false;
    FILE *capture = tmpfile();
    if (!capture) return false;
    fflush(stdout); fflush(stderr);
    int saved_stdout = dup(STDOUT_FILENO), saved_stderr = dup(STDERR_FILENO);
    if (saved_stdout < 0 || saved_stderr < 0 ||
        dup2(fileno(capture), STDOUT_FILENO) < 0 ||
        dup2(fileno(capture), STDERR_FILENO) < 0) {
        if (saved_stdout >= 0) close(saved_stdout);
        if (saved_stderr >= 0) close(saved_stderr);
        fclose(capture); return false;
    }
    bool previous_evaluating = runtime_evaluating;
    runtime_evaluating = true;
    *succeeded = monad_live_evaluator_run(runtime_evaluator, source);
    runtime_evaluating = previous_evaluating;
    fflush(stdout); fflush(stderr);
    bool restored = dup2(saved_stdout, STDOUT_FILENO) >= 0 &&
                    dup2(saved_stderr, STDERR_FILENO) >= 0;
    close(saved_stdout); close(saved_stderr);
    if (!restored || fseek(capture, 0, SEEK_SET) != 0) {
        fclose(capture); return false;
    }
    size_t read_count = fread(output, 1, capacity, capture);
    fclose(capture); *length = (uint32_t)read_count;
    return true;
}

static bool runtime_bindings(void *context, MonadControlBinding *records,
                             uint32_t capacity, uint32_t *count,
                             bool *truncated) {
    (void)context;
    if (!runtime_evaluator && !runtime_create_evaluator()) return false;
    return monad_live_evaluator_bindings(runtime_evaluator, records, capacity,
                                         count, truncated);
}

static bool runtime_threads(void *context, MonadControlThread *records,
                            uint32_t capacity, uint32_t *count,
                            bool *truncated) {
    (void)context;
    if (!records || !count || !truncated) return false;
    *count = 0; *truncated = capacity == 0;
    if (!capacity) return true;
    records[0].id = 1; records[0].paused = true;
    snprintf(records[0].name, sizeof(records[0].name), "program-main");
    *count = 1;
    return true;
}

static bool runtime_directory(char *path, size_t size) {
    const char *override = getenv("MONAD_RUNTIME_DIR");
    if (override && *override) {
        int written = snprintf(path, size, "%s", override);
        return written > 0 && (size_t)written < size;
    }
    const char *xdg = getenv("XDG_RUNTIME_DIR");
    int written = xdg && *xdg
        ? snprintf(path, size, "%s/monad", xdg)
        : snprintf(path, size, "/tmp/monad-%llu", (unsigned long long)getuid());
    return written > 0 && (size_t)written < size;
}

void __monad_live_stop(void) {
    pthread_mutex_lock(&runtime_control_lock);
    MonadControlServer *server = atomic_exchange_explicit(
        &runtime_control, NULL, memory_order_acq_rel);
    pthread_mutex_unlock(&runtime_control_lock);
    monad_control_server_stop(server);
    runtime_output_stop();
    monad_live_evaluator_destroy(runtime_evaluator);
    runtime_evaluator = NULL;
    for (size_t i = 0; i < runtime_include_count; ++i)
        free(runtime_includes[i].header);
    free(runtime_includes);
    runtime_includes = NULL;
    runtime_include_count = 0;
    for (size_t i = 0; i < runtime_global_count; ++i) {
        free(runtime_globals[i].name);
        free(runtime_globals[i].symbol);
        free(runtime_globals[i].type);
    }
    free(runtime_globals);
    runtime_globals = NULL;
    runtime_global_count = 0;
    for (size_t i = 0; i < runtime_function_count; ++i) {
        free(runtime_functions[i].name);
        free(runtime_functions[i].symbol);
        free(runtime_functions[i].scheme);
    }
    free(runtime_functions);
    runtime_functions = NULL;
    runtime_function_count = 0;
    free(runtime_source_path);
    runtime_source_path = NULL;
    if (runtime_wake_action_installed) {
        sigaction(SIGUSR2, &runtime_previous_wake_action, NULL);
        runtime_wake_action_installed = false;
    }
}

int __monad_live_start(void) {
    const char *disabled = getenv("MONAD_LIVE_DISABLE");
    if (disabled && *disabled && strcmp(disabled, "0") != 0) return 0;
    pthread_mutex_lock(&runtime_control_lock);
    if (atomic_load_explicit(&runtime_control, memory_order_acquire)) {
        pthread_mutex_unlock(&runtime_control_lock); return 0;
    }
    char directory[512];
    if (!runtime_directory(directory, sizeof(directory))) {
        pthread_mutex_unlock(&runtime_control_lock); return -1;
    }
    MonadControlConfig config; monad_control_config_init(&config);
    runtime_main_thread = pthread_self();
    struct sigaction wake_action;
    memset(&wake_action, 0, sizeof(wake_action));
    wake_action.sa_handler = runtime_wake_signal;
    sigemptyset(&wake_action.sa_mask);
    wake_action.sa_flags = 0;
    if (sigaction(SIGUSR2, &wake_action, &runtime_previous_wake_action) == 0)
        runtime_wake_action_installed = true;
    config.runtime_directory = directory;
    config.source_path = runtime_source_path;
    config.threads_provider = runtime_threads;
    config.bindings_provider = runtime_bindings;
    config.wake_provider = runtime_wake;
    config.evaluate_provider = runtime_evaluate;
    config.output_provider = runtime_read_output;
    MonadControlError error = {0};
    MonadControlServer *server = NULL;
    bool capture_started = runtime_output_start();
    bool started = capture_started &&
        monad_control_server_start(&config, &server, &error);
    if (!started && capture_started) runtime_output_stop();
    if (started)
        atomic_store_explicit(&runtime_control, server, memory_order_release);
    pthread_mutex_unlock(&runtime_control_lock);
    if (!started && runtime_wake_action_installed) {
        sigaction(SIGUSR2, &runtime_previous_wake_action, NULL);
        runtime_wake_action_installed = false;
    }
    if (started) atexit(__monad_live_stop);
    return started ? 0 : -1;
}

void __monad_live_checkpoint(void) {
    if (runtime_evaluating) return;
    MonadControlServer *server = atomic_load_explicit(
        &runtime_control, memory_order_acquire);
    monad_control_checkpoint(server);
}

#else
int __monad_live_start(void) { return 0; }
void __monad_live_checkpoint(void) {}
void __monad_live_stop(void) {}
void __monad_live_register_include(const char *header, int system_include) {
    (void)header; (void)system_include;
}
void __monad_live_register_global(const char *name, const char *symbol,
                                  const char *type, void *address) {
    (void)name; (void)symbol; (void)type; (void)address;
}
void __monad_live_register_function(const char *name, const char *symbol,
                                    const char *scheme, void *address,
                                    int closure_abi) {
    (void)name; (void)symbol; (void)scheme; (void)address;
    (void)closure_abi;
}
void __monad_live_register_source(const char *source_path) {
    (void)source_path;
}
#endif
