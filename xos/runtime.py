"""Coordinate cleanup with the workspace's builds, tests, and servers."""
import contextlib
import fcntl

from .backend import state_dir


@contextlib.contextmanager
def workspace_guard(exclusive=False, cleanup=False):
    state = state_dir()
    locks = state.parent / ".locks"
    locks.mkdir(parents=True, exist_ok=True)
    with (locks / f"{state.name}.lock").open("a") as lock:
        mode = fcntl.LOCK_EX if cleanup else fcntl.LOCK_SH
        try:
            fcntl.flock(lock.fileno(), mode | fcntl.LOCK_NB)
        except BlockingIOError as error:
            raise ValueError("an XOS build, test, server or clean is active; stop it before deep cleaning") from error
        try:
            if exclusive and not cleanup:
                with (locks / f"{state.name}.mutation.lock").open("a") as mutation:
                    try:
                        fcntl.flock(mutation.fileno(), fcntl.LOCK_EX | fcntl.LOCK_NB)
                    except BlockingIOError as error:
                        raise ValueError("another XOS mutation is active; wait for it to finish") from error
                    try:
                        yield
                    finally:
                        fcntl.flock(mutation.fileno(), fcntl.LOCK_UN)
            else:
                yield
        finally:
            fcntl.flock(lock.fileno(), fcntl.LOCK_UN)
