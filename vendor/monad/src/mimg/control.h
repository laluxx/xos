#ifndef MONAD_MIMG_CONTROL_H
#define MONAD_MIMG_CONTROL_H

#include <stdbool.h>
#include <stdint.h>

typedef struct MonadControlServer MonadControlServer;
typedef struct MonadControlClient MonadControlClient;

#define MONAD_CONTROL_NAME_MAX 96u
#define MONAD_CONTROL_TYPE_MAX 160u
#define MONAD_CONTROL_DOC_MAX 4096u
#define MONAD_CONTROL_BINDING_MAX 2048u
#define MONAD_CONTROL_THREAD_MAX 32u
#define MONAD_CONTROL_PATH_MAX 1024u

typedef enum {
    MONAD_CONTROL_BINDING_VAR = 1,
    MONAD_CONTROL_BINDING_FUNCTION = 2,
    MONAD_CONTROL_BINDING_TYPE = 3,
    MONAD_CONTROL_BINDING_CONSTRUCTOR = 4
} MonadControlBindingKind;

typedef struct {
    MonadControlBindingKind kind;
    char name[MONAD_CONTROL_NAME_MAX];
    char type[MONAD_CONTROL_TYPE_MAX];
    char doc[MONAD_CONTROL_DOC_MAX];
} MonadControlBinding;

typedef struct {
    uint64_t id;
    bool paused;
    char name[MONAD_CONTROL_NAME_MAX];
} MonadControlThread;

typedef bool (*MonadControlBindingsProvider)(
    void *context, MonadControlBinding *records, uint32_t capacity,
    uint32_t *count, bool *truncated);
typedef bool (*MonadControlThreadsProvider)(
    void *context, MonadControlThread *records, uint32_t capacity,
    uint32_t *count, bool *truncated);
typedef void (*MonadControlWakeProvider)(void *context);
typedef bool (*MonadControlEvaluateProvider)(
    void *context, const char *source, char *output, uint32_t capacity,
    uint32_t *length, bool *succeeded);
typedef bool (*MonadControlOutputProvider)(
    void *context, uint64_t cursor, char *output, uint32_t capacity,
    uint32_t *length, uint64_t *next_cursor, bool *dropped);

typedef struct {
    const char *runtime_directory;
    const char *source_path;
    bool resume_on_disconnect;
    uint32_t pause_timeout_ms;
    MonadControlBindingsProvider bindings_provider;
    MonadControlThreadsProvider threads_provider;
    MonadControlWakeProvider wake_provider;
    MonadControlEvaluateProvider evaluate_provider;
    MonadControlOutputProvider output_provider;
    void *inspection_context;
} MonadControlConfig;

typedef struct {
    uint64_t pid;
    uint64_t start_identity;
    uint64_t epoch;
    bool pause_requested;
    bool paused;
} MonadControlStatus;

typedef enum {
    MONAD_CONTROL_OK = 0,
    MONAD_CONTROL_INVALID,
    MONAD_CONTROL_IO,
    MONAD_CONTROL_AUTH,
    MONAD_CONTROL_STALE,
    MONAD_CONTROL_PROTOCOL,
    MONAD_CONTROL_TIMEOUT,
    MONAD_CONTROL_BUSY
} MonadControlErrorCode;

typedef struct {
    MonadControlErrorCode code;
    char message[192];
} MonadControlError;

void monad_control_config_init(MonadControlConfig *config);
bool monad_control_server_start(const MonadControlConfig *config,
                                MonadControlServer **server,
                                MonadControlError *error);
void monad_control_server_stop(MonadControlServer *server);
void monad_control_checkpoint(MonadControlServer *server);

bool monad_control_attach(const char *runtime_directory, uint64_t pid,
                          MonadControlClient **client,
                          MonadControlError *error);
bool monad_control_status(MonadControlClient *client,
                          MonadControlStatus *status,
                          MonadControlError *error);
bool monad_control_pause(MonadControlClient *client,
                         MonadControlStatus *status,
                         MonadControlError *error);
bool monad_control_resume(MonadControlClient *client,
                          MonadControlStatus *status,
                          MonadControlError *error);
bool monad_control_threads(MonadControlClient *client,
                           MonadControlThread *records, uint32_t capacity,
                           uint32_t *count, bool *truncated,
                           MonadControlError *error);
bool monad_control_bindings(MonadControlClient *client,
                            MonadControlBinding *records, uint32_t capacity,
                            uint32_t *count, bool *truncated,
                            MonadControlError *error);
bool monad_control_evaluate(MonadControlClient *client, const char *source,
                            char *output, uint32_t capacity, uint32_t *length,
                            bool *succeeded, MonadControlError *error);
bool monad_control_output(MonadControlClient *client, char *output,
                          uint32_t capacity, uint32_t *length, bool *dropped,
                          MonadControlError *error);
bool monad_control_peer_closed(MonadControlClient *client);
const char *monad_control_source_path(const MonadControlClient *client);
void monad_control_detach(MonadControlClient *client);

#endif
