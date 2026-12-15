"""End-to-end cooperative PID attachment contract."""

from pathlib import Path
import shutil
import subprocess
import tempfile
import unittest

ROOT = Path(__file__).resolve().parents[3]


class MonadControlContracts(unittest.TestCase):
    def test_authenticated_pause_checkpoint_resume_by_pid(self):
        cc = shutil.which("clang") or shutil.which("cc")
        if not cc:
            self.skipTest("C compiler unavailable")
        with tempfile.TemporaryDirectory(prefix="monad-control-") as td:
            work = Path(td)
            harness = work / "control.c"
            harness.write_text(r'''
#include "mimg/control.h"
#include <assert.h>
#include <signal.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <sys/wait.h>
#include <time.h>
#include <unistd.h>

static volatile sig_atomic_t running = 1;
static void stop_child(int signal_number) {
    (void)signal_number;
    running = 0;
}

static void toggle_record_field(const char *directory, pid_t pid, const char *field) {
    char path[512], bytes[1024];
    assert(snprintf(path, sizeof(path), "%s/%llu.ctl", directory,
                    (unsigned long long)pid) > 0);
    FILE *file = fopen(path, "r+"); assert(file);
    size_t length = fread(bytes, 1, sizeof(bytes) - 1, file); assert(length > 0);
    bytes[length] = 0;
    char *value = strstr(bytes, field); assert(value); value += strlen(field);
    long offset = (long)(value - bytes);
    *value = (char)(*value ^ 1);
    assert(fseek(file, offset, SEEK_SET) == 0);
    assert(fwrite(value, 1, 1, file) == 1);
    assert(fflush(file) == 0); assert(fsync(fileno(file)) == 0);
    assert(fclose(file) == 0);
}

int main(int argc, char **argv) {
    if (argc != 2) return 1;
    int ready[2]; assert(pipe(ready) == 0);
    pid_t child = fork(); assert(child >= 0);
    if (child == 0) {
        close(ready[0]);
        signal(SIGTERM, stop_child);
        MonadControlConfig config; monad_control_config_init(&config);
        config.runtime_directory = argv[1];
        config.pause_timeout_ms = 100;
        MonadControlError error = {0}; MonadControlServer *server = 0;
        if (!monad_control_server_start(&config, &server, &error)) _exit(2);
        assert(write(ready[1], "R", 1) == 1); close(ready[1]);
        while (running) monad_control_checkpoint(server);
        monad_control_server_stop(server);
        _exit(0);
    }
    close(ready[1]); char byte; assert(read(ready[0], &byte, 1) == 1); close(ready[0]);
    MonadControlError error = {0}; MonadControlClient *client = 0;
    toggle_record_field(argv[1], child, "token ");
    assert(!monad_control_attach(argv[1], (uint64_t)child, &client, &error));
    toggle_record_field(argv[1], child, "token ");
    toggle_record_field(argv[1], child, "start ");
    assert(!monad_control_attach(argv[1], (uint64_t)child, &client, &error));
    toggle_record_field(argv[1], child, "start ");
    assert(monad_control_attach(argv[1], (uint64_t)child, &client, &error));
    MonadControlStatus status;
    struct timespec idle = {0, 300000000L};
    assert(nanosleep(&idle, 0) == 0);
    assert(monad_control_status(client, &status, &error));
    assert(!status.pause_requested && !status.paused);
    assert(monad_control_pause(client, &status, &error));
    assert(status.pause_requested && status.paused);
    assert(monad_control_resume(client, &status, &error));
    assert(!status.pause_requested && !status.paused);
    monad_control_detach(client);
    kill(child, SIGTERM); assert(waitpid(child, 0, 0) == child);
    return 0;
}
''')
            binary = work / "control"
            subprocess.run(
                [cc, "-std=c11", "-Wall", "-Wextra", "-Werror", "-pthread",
                 str(harness), str(ROOT / "src/mimg/control.c"),
                 "-iquote", str(ROOT / "src"), "-o", str(binary)],
                check=True, capture_output=True, text=True,
            )
            subprocess.run([str(binary), str(work)], check=True, timeout=10)
            self.assertFalse(list(work.glob("*.ctl")))
            self.assertFalse(list(work.glob("*.sock")))


if __name__ == "__main__":
    unittest.main()
