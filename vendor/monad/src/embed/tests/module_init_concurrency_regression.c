#define _POSIX_C_SOURCE 200809L
#include <monad/embed.h>

#include <assert.h>
#include <pthread.h>
#include <stdint.h>
#include <stdio.h>
#include <time.h>

#define WORKER_COUNT 8

static unsigned initialization_count;
static pthread_mutex_t gate_lock = PTHREAD_MUTEX_INITIALIZER;
static pthread_cond_t gate_ready = PTHREAD_COND_INITIALIZER;
static unsigned ready_workers;
static int start_workers;

static int64_t identity(int64_t value) { return value; }

static const monad_abi_type_t i64_parameter[] = {MONAD_ABI_I64};
static const monad_abi_signature_t i64_signature = {
    sizeof(i64_signature), MONAD_NATIVE_ABI_VERSION, MONAD_ABI_C,
    MONAD_ABI_I64, i64_parameter, 1
};
static const monad_native_export_descriptor_t exports[] = {{
    "identity", &i64_signature, UINT64_C(0x1234),
    (monad_native_address_t)identity
}};

static void initialize_fixture(void) {
    __atomic_add_fetch(&initialization_count, 1u, __ATOMIC_RELAXED);
    const struct timespec delay = {.tv_sec = 0, .tv_nsec = 20000000};
    nanosleep(&delay, NULL);
}

struct worker_case {
    monad_runtime_t *runtime;
    const monad_module_descriptor_t *descriptor;
    monad_status_t status;
};

static void *worker_main(void *context) {
    struct worker_case *worker = context;
    monad_error_t error = {0};
    monad_thread_t *thread = NULL;
    worker->status = monad_thread_attach(worker->runtime, &thread, &error);
    if (worker->status != MONAD_OK) return NULL;

    pthread_mutex_lock(&gate_lock);
    ready_workers++;
    pthread_cond_broadcast(&gate_ready);
    while (!start_workers) pthread_cond_wait(&gate_ready, &gate_lock);
    pthread_mutex_unlock(&gate_lock);

    monad_module_t *module = NULL;
    worker->status = monad_module_bind(
        thread, worker->descriptor, worker->descriptor->artifact_fingerprint,
        &module, &error);
    if (worker->status == MONAD_OK)
        worker->status = monad_module_unload(module, &error);
    monad_status_t detach_status = monad_thread_detach(thread, &error);
    if (worker->status == MONAD_OK) worker->status = detach_status;
    return NULL;
}

int main(void) {
    monad_module_descriptor_t descriptor;
    monad_module_descriptor_init(&descriptor);
    descriptor.name = "module-init-concurrency";
    descriptor.artifact_fingerprint = UINT64_C(0xc0ffee);
    descriptor.initialize = initialize_fixture;
    descriptor.exports = exports;
    descriptor.export_count = sizeof(exports) / sizeof(exports[0]);

    monad_runtime_config_t config;
    monad_runtime_config_init(&config);
    monad_error_t error = {0};
    monad_runtime_t *runtime = NULL;
    assert(monad_runtime_create(&config, &runtime, &error) == MONAD_OK);

    pthread_t threads[WORKER_COUNT];
    struct worker_case workers[WORKER_COUNT];
    for (size_t i = 0; i < WORKER_COUNT; i++) {
        workers[i] = (struct worker_case){runtime, &descriptor, MONAD_ERROR_INTERNAL};
        assert(pthread_create(&threads[i], NULL, worker_main, &workers[i]) == 0);
    }

    pthread_mutex_lock(&gate_lock);
    while (ready_workers != WORKER_COUNT)
        pthread_cond_wait(&gate_ready, &gate_lock);
    start_workers = 1;
    pthread_cond_broadcast(&gate_ready);
    pthread_mutex_unlock(&gate_lock);

    for (size_t i = 0; i < WORKER_COUNT; i++) {
        assert(pthread_join(threads[i], NULL) == 0);
        assert(workers[i].status == MONAD_OK);
    }
    assert(__atomic_load_n(&initialization_count, __ATOMIC_RELAXED) == 1u);
    assert(monad_runtime_destroy(runtime, &error) == MONAD_OK);

    puts("module initialization concurrency regressions passed");
    return 0;
}
