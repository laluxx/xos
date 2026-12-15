#ifndef _GNU_SOURCE
#define _GNU_SOURCE
#endif
#include "mimg/control.h"

#include <errno.h>
#include <ctype.h>
#include <fcntl.h>
#include <poll.h>
#include <pthread.h>
#include <stdarg.h>
#include <stdatomic.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <sys/socket.h>
#include <sys/stat.h>
#include <sys/time.h>
#include <sys/types.h>
#include <sys/un.h>
#include <time.h>
#include <unistd.h>
#ifdef __linux__
#include <sys/random.h>
#endif

#define CONTROL_VERSION 1u
#define FRAME_SIZE 16u
#define MAX_PAYLOAD 262144u
#define OP_HELLO 1u
#define OP_STATUS 2u
#define OP_PAUSE 3u
#define OP_RESUME 4u
#define OP_THREADS 5u
#define OP_BINDINGS 6u
#define OP_EVALUATE 7u
#define OP_OUTPUT 8u
#define OP_RESPONSE 0x8000u
#ifndef MSG_NOSIGNAL
#define MSG_NOSIGNAL 0
#endif

struct MonadControlServer {
    int listener;
    pthread_t thread;
    pthread_mutex_t lock;
    pthread_cond_t changed;
    bool stopping;
    atomic_bool pause_requested;
    bool paused;
    bool resume_on_disconnect;
    int active_client;
    uint32_t timeout_ms;
    uint64_t pid;
    uint64_t start_identity;
    uint64_t epoch;
    char source_path[MONAD_CONTROL_PATH_MAX];
    MonadControlBindingsProvider bindings_provider;
    MonadControlThreadsProvider threads_provider;
    MonadControlWakeProvider wake_provider;
    MonadControlEvaluateProvider evaluate_provider;
    MonadControlOutputProvider output_provider;
    void *inspection_context;
    uid_t uid;
    unsigned char token[32];
    char socket_path[sizeof(((struct sockaddr_un *)0)->sun_path)];
    char record_path[512];
};

struct MonadControlClient {
    int fd;
    uint32_t request_id;
    uint64_t output_cursor;
    char source_path[MONAD_CONTROL_PATH_MAX];
};

static void fail(MonadControlError *error, MonadControlErrorCode code,
                 const char *format, ...) {
    if (!error) return;
    error->code = code;
    va_list args;
    va_start(args, format);
    vsnprintf(error->message, sizeof(error->message), format, args);
    va_end(args);
}

static void put16(unsigned char *p, uint16_t v) {
    p[0] = (unsigned char)v; p[1] = (unsigned char)(v >> 8);
}
static void put32(unsigned char *p, uint32_t v) {
    for (unsigned i = 0; i < 4; ++i) p[i] = (unsigned char)(v >> (8u * i));
}
static void put64(unsigned char *p, uint64_t v) {
    for (unsigned i = 0; i < 8; ++i) p[i] = (unsigned char)(v >> (8u * i));
}
static uint16_t get16(const unsigned char *p) {
    return (uint16_t)(p[0] | ((uint16_t)p[1] << 8));
}
static uint32_t get32(const unsigned char *p) {
    uint32_t v = 0; for (unsigned i = 0; i < 4; ++i) v |= (uint32_t)p[i] << (8u * i); return v;
}
static uint64_t get64(const unsigned char *p) {
    uint64_t v = 0; for (unsigned i = 0; i < 8; ++i) v |= (uint64_t)p[i] << (8u * i); return v;
}

static bool transfer(int fd, void *data, size_t size, bool writing) {
    unsigned char *p = data;
    while (size) {
        ssize_t n = writing ? send(fd, p, size, MSG_NOSIGNAL) : read(fd, p, size);
        if (n < 0 && errno == EINTR) continue;
        if (n <= 0) return false;
        p += (size_t)n; size -= (size_t)n;
    }
    return true;
}

static bool send_frame(int fd, uint16_t op, uint32_t id,
                       const void *payload, uint32_t length) {
    unsigned char header[FRAME_SIZE] = {'M','C','T','L'};
    put16(header + 4, CONTROL_VERSION); put16(header + 6, op);
    put32(header + 8, length); put32(header + 12, id);
    return transfer(fd, header, sizeof(header), true) &&
           (!length || transfer(fd, (void *)payload, length, true));
}

static bool recv_frame(int fd, uint16_t *op, uint32_t *id,
                       unsigned char *payload, uint32_t *length) {
    unsigned char header[FRAME_SIZE];
    if (!transfer(fd, header, sizeof(header), false)) return false;
    if (memcmp(header, "MCTL", 4) || get16(header + 4) != CONTROL_VERSION) return false;
    *op = get16(header + 6); *length = get32(header + 8); *id = get32(header + 12);
    if (*length > MAX_PAYLOAD) return false;
    return !*length || transfer(fd, payload, *length, false);
}

static bool process_start(uint64_t pid, uint64_t *identity) {
#ifdef __linux__
    char path[64], buffer[4096];
    snprintf(path, sizeof(path), "/proc/%llu/stat", (unsigned long long)pid);
    int fd = open(path, O_RDONLY | O_CLOEXEC);
    if (fd < 0) return false;
    ssize_t n = read(fd, buffer, sizeof(buffer) - 1); close(fd);
    if (n <= 0) return false;
    buffer[n] = 0;
    char *cursor = strrchr(buffer, ')');
    if (!cursor) return false;
    ++cursor;
    /* Tokens following comm begin at field 3; starttime is field 22. */
    for (unsigned field = 3; field <= 22; ++field) {
        while (*cursor == ' ') ++cursor;
        if (!*cursor) return false;
        char *end = cursor;
        while (*end && *end != ' ') ++end;
        if (field == 22) {
            char saved = *end; *end = 0; errno = 0;
            unsigned long long value = strtoull(cursor, NULL, 10); *end = saved;
            if (errno) return false;
            *identity = (uint64_t)value; return true;
        }
        cursor = end;
    }
#else
    (void)pid; (void)identity;
#endif
    return false;
}

static bool secure_directory(const char *path, MonadControlError *error) {
    struct stat st;
    if (mkdir(path, 0700) < 0 && errno != EEXIST) {
        fail(error, MONAD_CONTROL_IO, "cannot create runtime directory: %s", strerror(errno)); return false;
    }
    if (lstat(path, &st) < 0 || !S_ISDIR(st.st_mode) || st.st_uid != getuid() ||
        (st.st_mode & 077) != 0) {
        fail(error, MONAD_CONTROL_AUTH, "runtime directory must be private and owned by this user"); return false;
    }
    return true;
}

static bool random_token(unsigned char token[32]) {
#ifdef __linux__
    size_t done = 0;
    while (done < 32) {
        ssize_t n = getrandom(token + done, 32 - done, 0);
        if (n < 0 && errno == EINTR) continue;
        if (n <= 0) return false;
        done += (size_t)n;
    }
    return true;
#else
    int fd = open("/dev/urandom", O_RDONLY | O_CLOEXEC);
    bool ok = fd >= 0 && transfer(fd, token, 32, false);
    if (fd >= 0) close(fd);
    return ok;
#endif
}

static void encode_status(MonadControlServer *s, unsigned char out[32], uint32_t result) {
    memset(out, 0, 32); put32(out, result);
    pthread_mutex_lock(&s->lock);
    out[4] = s->pause_requested; out[5] = s->paused;
    put64(out + 8, s->pid); put64(out + 16, s->start_identity); put64(out + 24, s->epoch);
    pthread_mutex_unlock(&s->lock);
}

static int timed_wait(MonadControlServer *s, bool want_paused) {
    struct timespec until;
    clock_gettime(CLOCK_REALTIME, &until);
    until.tv_sec += s->timeout_ms / 1000u;
    until.tv_nsec += (long)(s->timeout_ms % 1000u) * 1000000L;
    if (until.tv_nsec >= 1000000000L) { ++until.tv_sec; until.tv_nsec -= 1000000000L; }
    while (!s->stopping && s->paused != want_paused) {
        int rc = pthread_cond_timedwait(&s->changed, &s->lock, &until);
        if (rc == ETIMEDOUT) return ETIMEDOUT;
    }
    return 0;
}

static void serve_client(MonadControlServer *s, int fd) {
    unsigned char payload[MAX_PAYLOAD], reply[MAX_PAYLOAD]; uint16_t op; uint32_t id, length;
#ifdef __linux__
    struct ucred credentials; socklen_t credentials_size = sizeof(credentials);
    if (getsockopt(fd, SOL_SOCKET, SO_PEERCRED, &credentials, &credentials_size) < 0 ||
        credentials.uid != s->uid) return;
#endif
    if (!recv_frame(fd, &op, &id, payload, &length) || op != OP_HELLO || length != 48 ||
        memcmp(payload, s->token, 32) || get64(payload + 32) != s->pid ||
        get64(payload + 40) != s->start_identity) return;
    encode_status(s, reply, 0); if (!send_frame(fd, OP_HELLO | OP_RESPONSE, id, reply, 32)) return;
    while (recv_frame(fd, &op, &id, payload, &length)) {
        uint32_t result = 0;
        bool evaluate = op == OP_EVALUATE;
        bool output = op == OP_OUTPUT;
        if ((!evaluate && !output && length != 0) ||
            (evaluate && (length == 0 || length >= MAX_PAYLOAD)) ||
            (output && length != 8) ||
            (op != OP_STATUS && op != OP_PAUSE && op != OP_RESUME &&
             op != OP_THREADS && op != OP_BINDINGS && !evaluate && !output)) break;
        if (op == OP_PAUSE) {
            pthread_mutex_lock(&s->lock); s->pause_requested = true; ++s->epoch;
            pthread_cond_broadcast(&s->changed);
            pthread_mutex_unlock(&s->lock);
            if (s->wake_provider) s->wake_provider(s->inspection_context);
            pthread_mutex_lock(&s->lock);
            if (timed_wait(s, true) == ETIMEDOUT) {
                result = MONAD_CONTROL_TIMEOUT;
                s->pause_requested = false;
                pthread_cond_broadcast(&s->changed);
            }
            pthread_mutex_unlock(&s->lock);
        } else if (op == OP_RESUME) {
            pthread_mutex_lock(&s->lock); s->pause_requested = false; ++s->epoch;
            pthread_cond_broadcast(&s->changed);
            if (timed_wait(s, false) == ETIMEDOUT) result = MONAD_CONTROL_TIMEOUT;
            pthread_mutex_unlock(&s->lock);
        }
        if (op == OP_OUTPUT) {
            memset(reply, 0, sizeof(reply));
            uint32_t output_length = 0; uint64_t next_cursor = get64(payload);
            bool dropped = false;
            if (!s->output_provider ||
                !s->output_provider(s->inspection_context, next_cursor,
                                    (char *)reply + 16, MAX_PAYLOAD - 16,
                                    &output_length, &next_cursor, &dropped) ||
                output_length > MAX_PAYLOAD - 16) {
                put32(reply, MONAD_CONTROL_BUSY);
                output_length = 0;
            }
            reply[4] = dropped ? 1 : 0;
            put64(reply + 8, next_cursor);
            if (!send_frame(fd, op | OP_RESPONSE, id, reply,
                            16 + output_length)) break;
        } else if (op == OP_THREADS || op == OP_BINDINGS || op == OP_EVALUATE) {
            pthread_mutex_lock(&s->lock);
            bool paused = s->paused;
            pthread_mutex_unlock(&s->lock);
            if (!paused) {
                memset(reply, 0, 8); put32(reply, MONAD_CONTROL_BUSY);
                if (!send_frame(fd, op | OP_RESPONSE, id, reply, 8)) break;
                continue;
            }
            memset(reply, 0, sizeof(reply));
            uint32_t reply_size = 8;
            if (op == OP_EVALUATE) {
                if (!s->evaluate_provider || memchr(payload, 0, length)) {
                    put32(reply, MONAD_CONTROL_BUSY);
                } else {
                    payload[length] = 0;
                    uint32_t output_length = 0; bool succeeded = false;
                    if (!s->evaluate_provider(s->inspection_context,
                                              (const char *)payload,
                                              (char *)reply + 8,
                                              MAX_PAYLOAD - 8,
                                              &output_length, &succeeded) ||
                        output_length > MAX_PAYLOAD - 8) {
                        put32(reply, MONAD_CONTROL_PROTOCOL);
                    } else {
                        reply[4] = succeeded ? 1 : 0;
                        reply_size += output_length;
                    }
                }
            } else if (op == OP_THREADS) {
                if (!s->threads_provider) {
                    put32(reply, MONAD_CONTROL_BUSY);
                } else {
                    MonadControlThread records[MONAD_CONTROL_THREAD_MAX];
                    uint32_t count = 0; bool truncated = false;
                    if (!s->threads_provider(s->inspection_context, records,
                                             MONAD_CONTROL_THREAD_MAX, &count,
                                             &truncated) || count > MONAD_CONTROL_THREAD_MAX) {
                        put32(reply, MONAD_CONTROL_PROTOCOL);
                    } else {
                        reply[4] = truncated ? 1 : 0;
                        uint32_t emitted = 0;
                        for (uint32_t i = 0; i < count; ++i) {
                            size_t name_length = strnlen(records[i].name, MONAD_CONTROL_NAME_MAX);
                            uint32_t record_size = 10u + (uint32_t)name_length;
                            if (name_length >= MONAD_CONTROL_NAME_MAX ||
                                reply_size + record_size > MAX_PAYLOAD) { reply[4] = 1; break; }
                            put64(reply + reply_size, records[i].id);
                            reply[reply_size + 8] = records[i].paused ? 1 : 0;
                            reply[reply_size + 9] = (unsigned char)name_length;
                            memcpy(reply + reply_size + 10, records[i].name, name_length);
                            reply_size += record_size; ++emitted;
                        }
                        put16(reply + 6, (uint16_t)emitted);
                    }
                }
            } else if (!s->bindings_provider) {
                put32(reply, MONAD_CONTROL_BUSY);
            } else {
                MonadControlBinding *records = calloc(
                    MONAD_CONTROL_BINDING_MAX, sizeof(*records));
                uint32_t count = 0; bool truncated = false;
                if (!records || !s->bindings_provider(s->inspection_context, records,
                                          MONAD_CONTROL_BINDING_MAX, &count,
                                          &truncated) || count > MONAD_CONTROL_BINDING_MAX) {
                    put32(reply, MONAD_CONTROL_PROTOCOL);
                } else {
                    reply[4] = truncated ? 1 : 0;
                    uint32_t emitted = 0;
                    for (uint32_t i = 0; i < count; ++i) {
                        size_t name_length = strnlen(records[i].name, MONAD_CONTROL_NAME_MAX);
                        size_t type_length = strnlen(records[i].type, MONAD_CONTROL_TYPE_MAX);
                        size_t doc_length = strnlen(records[i].doc, MONAD_CONTROL_DOC_MAX);
                        uint32_t record_size = 6u + (uint32_t)name_length +
                            (uint32_t)type_length + (uint32_t)doc_length;
                        if (reply_size + record_size > MAX_PAYLOAD) { reply[4] = 1; break; }
                        reply[reply_size] = (unsigned char)records[i].kind;
                        reply[reply_size + 1] = (unsigned char)name_length;
                        put16(reply + reply_size + 2, (uint16_t)type_length);
                        put16(reply + reply_size + 4, (uint16_t)doc_length);
                        memcpy(reply + reply_size + 6, records[i].name, name_length);
                        memcpy(reply + reply_size + 6 + name_length,
                               records[i].type, type_length);
                        memcpy(reply + reply_size + 6 + name_length + type_length,
                               records[i].doc, doc_length);
                        reply_size += record_size; ++emitted;
                    }
                    put16(reply + 6, (uint16_t)emitted);
                }
                free(records);
            }
            if (!send_frame(fd, op | OP_RESPONSE, id, reply, reply_size)) break;
        } else {
            encode_status(s, reply, result);
            if (!send_frame(fd, op | OP_RESPONSE, id, reply, 32)) break;
        }
    }
    if (s->resume_on_disconnect) {
        pthread_mutex_lock(&s->lock); s->pause_requested = false;
        pthread_cond_broadcast(&s->changed); pthread_mutex_unlock(&s->lock);
    }
}

static void *server_main(void *opaque) {
    MonadControlServer *s = opaque;
    while (true) {
        struct pollfd poll_fd = {s->listener, POLLIN, 0};
        int ready = poll(&poll_fd, 1, 100);
        pthread_mutex_lock(&s->lock); bool stopping = s->stopping; pthread_mutex_unlock(&s->lock);
        if (stopping) break;
        if (ready <= 0 || !(poll_fd.revents & POLLIN)) continue;
        int fd = accept4(s->listener, NULL, NULL, SOCK_CLOEXEC);
        if (fd >= 0) {
            struct timeval timeout = {(time_t)(s->timeout_ms / 1000u),
                                      (suseconds_t)(s->timeout_ms % 1000u) * 1000};
            /* An attach lease may sit at an interactive prompt indefinitely.
             * pause_timeout_ms bounds individual cooperative transitions, not
             * user think-time between frames. Server shutdown actively calls
             * shutdown(2), so a blocking frame read remains interruptible. */
            setsockopt(fd, SOL_SOCKET, SO_SNDTIMEO, &timeout, sizeof(timeout));
            pthread_mutex_lock(&s->lock); s->active_client = fd; pthread_mutex_unlock(&s->lock);
            serve_client(s, fd);
            pthread_mutex_lock(&s->lock); s->active_client = -1; pthread_mutex_unlock(&s->lock);
            close(fd);
        }
    }
    return NULL;
}

void monad_control_config_init(MonadControlConfig *config) {
    if (!config) return;
    config->runtime_directory = NULL; config->source_path = NULL;
    config->resume_on_disconnect = true; config->pause_timeout_ms = 5000;
    config->bindings_provider = NULL; config->inspection_context = NULL;
    config->threads_provider = NULL;
    config->wake_provider = NULL;
    config->evaluate_provider = NULL;
    config->output_provider = NULL;
}

bool monad_control_server_start(const MonadControlConfig *config,
                                MonadControlServer **out, MonadControlError *error) {
    if (!config || !config->runtime_directory || !out) {
        fail(error, MONAD_CONTROL_INVALID, "invalid control server configuration"); return false;
    }
    *out = NULL;
    if (!secure_directory(config->runtime_directory, error)) return false;
    MonadControlServer *s = calloc(1, sizeof(*s));
    if (!s) { fail(error, MONAD_CONTROL_IO, "out of memory"); return false; }
    s->listener = -1; s->active_client = -1; s->pid = (uint64_t)getpid(); s->uid = getuid();
    s->resume_on_disconnect = config->resume_on_disconnect;
    if (config->source_path)
        snprintf(s->source_path, sizeof(s->source_path), "%s", config->source_path);
    s->timeout_ms = config->pause_timeout_ms ? config->pause_timeout_ms : 5000;
    s->bindings_provider = config->bindings_provider;
    s->threads_provider = config->threads_provider;
    s->wake_provider = config->wake_provider;
    s->evaluate_provider = config->evaluate_provider;
    s->output_provider = config->output_provider;
    s->inspection_context = config->inspection_context;
    pthread_mutex_init(&s->lock, NULL); pthread_cond_init(&s->changed, NULL);
    if (!process_start(s->pid, &s->start_identity) || !random_token(s->token)) {
        fail(error, MONAD_CONTROL_IO, "cannot establish process identity"); goto bad;
    }
    int n1 = snprintf(s->socket_path, sizeof(s->socket_path), "%s/%llu.sock",
                      config->runtime_directory, (unsigned long long)s->pid);
    int n2 = snprintf(s->record_path, sizeof(s->record_path), "%s/%llu.ctl",
                      config->runtime_directory, (unsigned long long)s->pid);
    if (n1 < 0 || (size_t)n1 >= sizeof(s->socket_path) || n2 < 0 || (size_t)n2 >= sizeof(s->record_path)) {
        fail(error, MONAD_CONTROL_INVALID, "runtime path is too long"); goto bad;
    }
    s->listener = socket(AF_UNIX, SOCK_STREAM | SOCK_CLOEXEC, 0);
    if (s->listener < 0) { fail(error, MONAD_CONTROL_IO, "socket: %s", strerror(errno)); goto bad; }
    struct sockaddr_un address; memset(&address, 0, sizeof(address)); address.sun_family = AF_UNIX;
    memcpy(address.sun_path, s->socket_path, strlen(s->socket_path) + 1);
    unlink(s->socket_path);
    if (bind(s->listener, (struct sockaddr *)&address, sizeof(address)) < 0 ||
        chmod(s->socket_path, 0600) < 0 || listen(s->listener, 4) < 0) {
        fail(error, MONAD_CONTROL_IO, "cannot publish control socket: %s", strerror(errno)); goto bad;
    }
    char temporary[560]; snprintf(temporary, sizeof(temporary), "%s.tmp.%llu", s->record_path,
                                   (unsigned long long)s->start_identity);
    int record = open(temporary, O_WRONLY | O_CREAT | O_EXCL | O_CLOEXEC, 0600);
    if (record < 0) { fail(error, MONAD_CONTROL_IO, "cannot create discovery record: %s", strerror(errno)); goto bad; }
    char hex[65]; for (unsigned i = 0; i < 32; ++i) snprintf(hex + i * 2, 3, "%02x", s->token[i]);
    int written = dprintf(record, "MCTL 1\npid %llu\nstart %llu\nuid %llu\nsocket %s\ntoken %s\n%s",
                          (unsigned long long)s->pid, (unsigned long long)s->start_identity,
                          (unsigned long long)s->uid, s->socket_path, hex,
                          s->source_path[0] ? "source " : "");
    if (written > 0 && s->source_path[0]) {
        int extra = dprintf(record, "%s\n", s->source_path);
        if (extra < 0) written = -1;
    }
    bool record_ok = written > 0 && fsync(record) == 0;
    if (close(record) != 0) record_ok = false;
    if (record_ok && rename(temporary, s->record_path) != 0) record_ok = false;
    if (!record_ok) { unlink(temporary); fail(error, MONAD_CONTROL_IO, "cannot publish discovery record: %s", strerror(errno)); goto bad; }
    if (pthread_create(&s->thread, NULL, server_main, s) != 0) {
        fail(error, MONAD_CONTROL_IO, "cannot start control thread"); unlink(s->record_path); goto bad;
    }
    *out = s; if (error) { error->code = MONAD_CONTROL_OK; error->message[0] = 0; } return true;
bad:
    if (s->listener >= 0) close(s->listener);
    if (s->socket_path[0]) unlink(s->socket_path);
    pthread_cond_destroy(&s->changed); pthread_mutex_destroy(&s->lock); free(s); return false;
}

void monad_control_checkpoint(MonadControlServer *s) {
    if (!s) return;
    if (!atomic_load_explicit(&s->pause_requested, memory_order_acquire)) return;
    pthread_mutex_lock(&s->lock);
    if (s->pause_requested) {
        s->paused = true; pthread_cond_broadcast(&s->changed);
        while (s->pause_requested && !s->stopping) pthread_cond_wait(&s->changed, &s->lock);
        s->paused = false; pthread_cond_broadcast(&s->changed);
    }
    pthread_mutex_unlock(&s->lock);
}

void monad_control_server_stop(MonadControlServer *s) {
    if (!s) return;
    pthread_mutex_lock(&s->lock); s->stopping = true; s->pause_requested = false;
    if (s->active_client >= 0) shutdown(s->active_client, SHUT_RDWR);
    shutdown(s->listener, SHUT_RDWR);
    pthread_cond_broadcast(&s->changed); pthread_mutex_unlock(&s->lock);
    pthread_join(s->thread, NULL); close(s->listener);
    unlink(s->record_path); unlink(s->socket_path);
    pthread_cond_destroy(&s->changed); pthread_mutex_destroy(&s->lock); free(s);
}

static bool read_record(const char *directory, uint64_t pid, unsigned char token[32],
                        char socket_path[108], uint64_t *start,
                        char source_path[MONAD_CONTROL_PATH_MAX],
                        MonadControlError *error) {
    char path[512], magic[8], socket_value[108], hex[65]; unsigned version;
    unsigned long long file_pid, file_start, file_uid;
    int n = snprintf(path, sizeof(path), "%s/%llu.ctl", directory, (unsigned long long)pid);
    if (n < 0 || (size_t)n >= sizeof(path)) { fail(error, MONAD_CONTROL_INVALID, "discovery path too long"); return false; }
    struct stat st;
    if (lstat(path, &st) < 0 || !S_ISREG(st.st_mode) || st.st_uid != getuid() || (st.st_mode & 077) != 0) {
        fail(error, MONAD_CONTROL_AUTH, "untrusted or missing discovery record"); return false;
    }
    int record_fd = open(path, O_RDONLY | O_CLOEXEC | O_NOFOLLOW);
    if (record_fd < 0 || fstat(record_fd, &st) < 0 || !S_ISREG(st.st_mode) ||
        st.st_uid != getuid() || (st.st_mode & 077) != 0) {
        if (record_fd >= 0) close(record_fd);
        fail(error, MONAD_CONTROL_AUTH, "discovery record changed during validation"); return false;
    }
    FILE *file = fdopen(record_fd, "r"); if (!file) { close(record_fd); fail(error, MONAD_CONTROL_IO, "cannot read discovery record"); return false; }
    int fields = fscanf(file, "%7s %u\npid %llu\nstart %llu\nuid %llu\nsocket %107s\ntoken %64s",
                        magic, &version, &file_pid, &file_start, &file_uid, socket_value, hex);
    source_path[0] = '\0';
    char line[MONAD_CONTROL_PATH_MAX + 16];
    if (fields == 7 && fgets(line, sizeof(line), file) &&
        fgets(line, sizeof(line), file) && strncmp(line, "source ", 7) == 0) {
        line[strcspn(line, "\r\n")] = '\0';
        size_t src_len = strlen(line + 7);
        if (src_len >= (size_t)MONAD_CONTROL_PATH_MAX) src_len = (size_t)MONAD_CONTROL_PATH_MAX - 1;
        memcpy(source_path, line + 7, src_len);
        source_path[src_len] = '\0';
    }
    fclose(file);
    if (fields != 7 || strcmp(magic, "MCTL") || version != 1 || file_pid != pid || file_uid != getuid() || strlen(hex) != 64) {
        fail(error, MONAD_CONTROL_PROTOCOL, "invalid discovery record"); return false;
    }
    char expected[108]; n = snprintf(expected, sizeof(expected), "%s/%llu.sock", directory, (unsigned long long)pid);
    if (n < 0 || (size_t)n >= sizeof(expected) || strcmp(expected, socket_value)) {
        fail(error, MONAD_CONTROL_AUTH, "discovery socket escaped runtime directory"); return false;
    }
    for (unsigned i = 0; i < 64; ++i) if (!isxdigit((unsigned char)hex[i])) {
        fail(error, MONAD_CONTROL_PROTOCOL, "invalid capability token"); return false;
    }
    for (unsigned i = 0; i < 32; ++i) {
        unsigned value; if (sscanf(hex + i * 2, "%2x", &value) != 1) return false; token[i] = (unsigned char)value;
    }
    *start = (uint64_t)file_start; memcpy(socket_path, socket_value, strlen(socket_value) + 1); return true;
}

static bool request(MonadControlClient *c, uint16_t op, const void *payload, uint32_t length,
                    MonadControlStatus *status, MonadControlError *error) {
    uint32_t id = ++c->request_id, reply_id, reply_length; uint16_t reply_op; unsigned char reply[MAX_PAYLOAD];
    if (!send_frame(c->fd, op, id, payload, length) || !recv_frame(c->fd, &reply_op, &reply_id, reply, &reply_length) ||
        reply_op != (uint16_t)(op | OP_RESPONSE) || reply_id != id || reply_length != 32) {
        fail(error, MONAD_CONTROL_PROTOCOL, "control connection failed"); return false;
    }
    uint32_t result = get32(reply);
    if (result) { fail(error, (MonadControlErrorCode)result, "control request failed (%u)", result); return false; }
    if (status) {
        status->pause_requested = reply[4] != 0; status->paused = reply[5] != 0;
        status->pid = get64(reply + 8); status->start_identity = get64(reply + 16); status->epoch = get64(reply + 24);
    }
    return true;
}

bool monad_control_attach(const char *directory, uint64_t pid, MonadControlClient **out,
                          MonadControlError *error) {
    if (!directory || !out || !secure_directory(directory, error)) return false;
    *out = NULL; unsigned char hello[48]; char socket_path[108];
    char source_path[MONAD_CONTROL_PATH_MAX]; uint64_t start, current;
    if (!read_record(directory, pid, hello, socket_path, &start, source_path, error)) return false;
    if (!process_start(pid, &current) || current != start) { fail(error, MONAD_CONTROL_STALE, "stale process identity"); return false; }
    put64(hello + 32, pid); put64(hello + 40, start);
    MonadControlClient *c = calloc(1, sizeof(*c));
    if (!c) { fail(error, MONAD_CONTROL_IO, "out of memory"); return false; }
    c->fd = socket(AF_UNIX, SOCK_STREAM | SOCK_CLOEXEC, 0);
    if (c->fd >= 0) {
        struct timeval timeout = {5, 0};
        setsockopt(c->fd, SOL_SOCKET, SO_RCVTIMEO, &timeout, sizeof(timeout));
        setsockopt(c->fd, SOL_SOCKET, SO_SNDTIMEO, &timeout, sizeof(timeout));
    }
    struct sockaddr_un address; memset(&address, 0, sizeof(address)); address.sun_family = AF_UNIX;
    memcpy(address.sun_path, socket_path, strlen(socket_path) + 1);
    if (c->fd < 0 || connect(c->fd, (struct sockaddr *)&address, sizeof(address)) < 0 ||
        !request(c, OP_HELLO, hello, sizeof(hello), NULL, error)) {
        if (c->fd >= 0) close(c->fd);
        free(c);
        return false;
    }
    snprintf(c->source_path, sizeof(c->source_path), "%s", source_path);
    *out = c; return true;
}

bool monad_control_status(MonadControlClient *c, MonadControlStatus *s, MonadControlError *e) { return c && s && request(c, OP_STATUS, NULL, 0, s, e); }
bool monad_control_pause(MonadControlClient *c, MonadControlStatus *s, MonadControlError *e) { return c && s && request(c, OP_PAUSE, NULL, 0, s, e); }
bool monad_control_resume(MonadControlClient *c, MonadControlStatus *s, MonadControlError *e) { return c && s && request(c, OP_RESUME, NULL, 0, s, e); }

static bool inspect_request(MonadControlClient *c, uint16_t op,
                            unsigned char reply[MAX_PAYLOAD], uint32_t *reply_length,
                            MonadControlError *error) {
    uint32_t id = ++c->request_id, reply_id; uint16_t reply_op;
    if (!send_frame(c->fd, op, id, NULL, 0) ||
        !recv_frame(c->fd, &reply_op, &reply_id, reply, reply_length) ||
        reply_op != (uint16_t)(op | OP_RESPONSE) || reply_id != id || *reply_length < 8) {
        fail(error, MONAD_CONTROL_PROTOCOL, "invalid inspection response"); return false;
    }
    uint32_t result = get32(reply);
    if (result) { fail(error, (MonadControlErrorCode)result, "inspection request failed (%u)", result); return false; }
    return true;
}

bool monad_control_threads(MonadControlClient *c, MonadControlThread *records,
                           uint32_t capacity, uint32_t *count, bool *truncated,
                           MonadControlError *error) {
    if (!c || (!records && capacity) || !count || !truncated) return false;
    unsigned char reply[MAX_PAYLOAD]; uint32_t length;
    if (!inspect_request(c, OP_THREADS, reply, &length, error)) return false;
    uint32_t available = get16(reply + 6), offset = 8, emitted = 0;
    *truncated = reply[4] != 0 || available > capacity;
    for (uint32_t i = 0; i < available; ++i) {
        if (offset + 10 > length) goto malformed;
        uint8_t name_length = reply[offset + 9];
        if (name_length >= MONAD_CONTROL_NAME_MAX || offset + 10u + name_length > length) goto malformed;
        if (emitted < capacity) {
            records[emitted].id = get64(reply + offset);
            records[emitted].paused = reply[offset + 8] != 0;
            memcpy(records[emitted].name, reply + offset + 10, name_length);
            records[emitted].name[name_length] = 0; ++emitted;
        }
        offset += 10u + name_length;
    }
    if (offset != length) goto malformed;
    *count = emitted; return true;
malformed:
    fail(error, MONAD_CONTROL_PROTOCOL, "malformed thread inspection response"); return false;
}

bool monad_control_bindings(MonadControlClient *c, MonadControlBinding *records,
                            uint32_t capacity, uint32_t *count, bool *truncated,
                            MonadControlError *error) {
    if (!c || (!records && capacity) || !count || !truncated) return false;
    unsigned char reply[MAX_PAYLOAD]; uint32_t length;
    if (!inspect_request(c, OP_BINDINGS, reply, &length, error)) return false;
    uint32_t available = get16(reply + 6), offset = 8, emitted = 0;
    *truncated = reply[4] != 0 || available > capacity;
    for (uint32_t i = 0; i < available; ++i) {
        if (offset + 6 > length) goto malformed;
        uint8_t name_length = reply[offset + 1];
        uint16_t type_length = get16(reply + offset + 2);
        uint16_t doc_length = get16(reply + offset + 4);
        if (name_length >= MONAD_CONTROL_NAME_MAX ||
            type_length >= MONAD_CONTROL_TYPE_MAX ||
            doc_length >= MONAD_CONTROL_DOC_MAX ||
            offset + 6u + name_length + type_length + doc_length > length)
            goto malformed;
        if (emitted < capacity) {
            records[emitted].kind = (MonadControlBindingKind)reply[offset];
            memcpy(records[emitted].name, reply + offset + 6, name_length);
            records[emitted].name[name_length] = 0;
            memcpy(records[emitted].type, reply + offset + 6 + name_length, type_length);
            records[emitted].type[type_length] = 0; ++emitted;
            memcpy(records[emitted - 1].doc,
                   reply + offset + 6 + name_length + type_length, doc_length);
            records[emitted - 1].doc[doc_length] = 0;
        }
        offset += 6u + name_length + type_length + doc_length;
    }
    if (offset != length) goto malformed;
    *count = emitted; return true;
malformed:
    fail(error, MONAD_CONTROL_PROTOCOL, "malformed binding inspection response"); return false;
}

bool monad_control_evaluate(MonadControlClient *c, const char *source,
                            char *output, uint32_t capacity, uint32_t *length,
                            bool *succeeded, MonadControlError *error) {
    if (!c || !source || !output || !capacity || !length || !succeeded) return false;
    size_t source_length = strlen(source);
    if (!source_length || source_length >= MAX_PAYLOAD) {
        fail(error, MONAD_CONTROL_INVALID, "evaluation input is empty or too large");
        return false;
    }
    unsigned char reply[MAX_PAYLOAD]; uint32_t reply_length;
    uint32_t id = ++c->request_id, reply_id; uint16_t reply_op;
    if (!send_frame(c->fd, OP_EVALUATE, id, source, (uint32_t)source_length) ||
        !recv_frame(c->fd, &reply_op, &reply_id, reply, &reply_length) ||
        reply_op != (OP_EVALUATE | OP_RESPONSE) || reply_id != id ||
        reply_length < 8) {
        fail(error, MONAD_CONTROL_PROTOCOL, "invalid evaluation response"); return false;
    }
    uint32_t result = get32(reply);
    if (result) {
        fail(error, (MonadControlErrorCode)result,
             "evaluation request failed (%u)", result); return false;
    }
    uint32_t available = reply_length - 8;
    uint32_t copied = available < capacity - 1 ? available : capacity - 1;
    memcpy(output, reply + 8, copied); output[copied] = 0;
    *length = copied; *succeeded = reply[4] != 0;
    return true;
}

bool monad_control_output(MonadControlClient *c, char *output,
                          uint32_t capacity, uint32_t *length, bool *dropped,
                          MonadControlError *error) {
    if (!c || !output || !capacity || !length || !dropped) return false;
    unsigned char request_payload[8], reply[MAX_PAYLOAD];
    put64(request_payload, c->output_cursor);
    uint32_t id = ++c->request_id, reply_id, reply_length;
    uint16_t reply_op;
    if (!send_frame(c->fd, OP_OUTPUT, id, request_payload, 8) ||
        !recv_frame(c->fd, &reply_op, &reply_id, reply, &reply_length) ||
        reply_op != (OP_OUTPUT | OP_RESPONSE) || reply_id != id ||
        reply_length < 16) {
        fail(error, MONAD_CONTROL_PROTOCOL, "invalid output response");
        return false;
    }
    uint32_t result = get32(reply);
    if (result) {
        fail(error, (MonadControlErrorCode)result,
             "output request failed (%u)", result);
        return false;
    }
    uint32_t available = reply_length - 16;
    uint32_t copied = available < capacity ? available : capacity;
    memcpy(output, reply + 16, copied);
    c->output_cursor = get64(reply + 8);
    *length = copied; *dropped = reply[4] != 0;
    return true;
}

bool monad_control_peer_closed(MonadControlClient *c) {
    if (!c || c->fd < 0) return true;
    struct pollfd descriptor = {c->fd, POLLIN | POLLHUP | POLLERR, 0};
    int ready;
    do ready = poll(&descriptor, 1, 0); while (ready < 0 && errno == EINTR);
    if (ready <= 0) return false;
    if (descriptor.revents & (POLLHUP | POLLERR | POLLNVAL)) return true;
    if (descriptor.revents & POLLIN) {
        unsigned char byte;
        ssize_t count = recv(c->fd, &byte, 1, MSG_PEEK | MSG_DONTWAIT);
        return count == 0;
    }
    return false;
}

const char *monad_control_source_path(const MonadControlClient *c) {
    return c && c->source_path[0] ? c->source_path : NULL;
}

void monad_control_detach(MonadControlClient *c) { if (c) { close(c->fd); free(c); } }
