"""One resource policy for XOS workers; honor affinity and Linux cgroup quotas."""
import math
import os
from pathlib import Path


def _limit(name, default):
    value = os.environ.get(name, 'auto')
    if value == 'auto':
        return default
    try:
        number = int(value)
        if number < 1:
            raise ValueError
        return number
    except ValueError as error:
        raise ValueError(f'{name} must be auto or a positive integer') from error


def _cgroups():
    root = Path('/sys/fs/cgroup')
    try:
        relative = next(line.split(':', 2)[2] for line in Path('/proc/self/cgroup').read_text().splitlines() if line.startswith('0::'))
        current = root / relative.lstrip('/')
        if current.is_dir() and current.is_relative_to(root):
            yield current
            while current != root:
                current = current.parent
                yield current
            return
    except (OSError, StopIteration):
        pass
    yield root


def available_cpus():
    count = len(os.sched_getaffinity(0)) if hasattr(os, 'sched_getaffinity') else (os.cpu_count() or 1)
    for group in _cgroups():
        try:
            quota, period = (group/'cpu.max').read_text().split()
            if quota != 'max':
                count = min(count, max(1, math.ceil(int(quota)/int(period))))
        except (OSError, ValueError, ZeroDivisionError):
            pass
    return max(1, count)


def available_memory_mib():
    """Available physical memory, bounded by finite cgroup limits; excludes swap."""
    available = None
    try:
        available = int(next(line.split()[1] for line in Path('/proc/meminfo').read_text().splitlines() if line.startswith('MemAvailable:'))) // 1024
    except (OSError, ValueError, StopIteration):
        pass
    for group in _cgroups():
        try:
            limit = (group/'memory.max').read_text().strip()
            if limit != 'max':
                remaining = max(0, int(limit) - int((group/'memory.current').read_text())) // 1048576
                available = remaining if available is None else min(available, remaining)
        except (OSError, ValueError):
            pass
    return available


def budget():
    cpus = available_cpus()
    memory = available_memory_mib()
    per_job = _limit('XOS_MEMORY_PER_JOB_MIB', 1024)
    automatic = cpus if memory is None else min(cpus, max(1, (memory - 1024)//per_job))
    return _limit('XOS_JOBS', automatic)


def nix_parallel_args():
    total = budget()
    # Favor a few threads per derivation, with the remaining capacity for independent builds.
    cores = _limit('XOS_CORES', min(4, total))
    jobs = _limit('XOS_NIX_JOBS', max(1, total // cores))
    return ['--max-jobs', str(jobs), '--cores', str(cores)]


def builder_memory_mib():
    """Hard container admission budget; preserve host RAM and never use swap."""
    memory = available_memory_mib()
    if memory is None:
        raise ValueError('cannot determine available memory for the builder')
    maximum = min(3072, memory // 2, memory - 1024)
    if maximum < 512:
        raise ValueError('insufficient available memory; preserving the host memory reserve')
    requested = _limit('XOS_BUILDER_MEMORY_MIB', maximum)
    if requested > maximum:
        raise ValueError(f'builder memory request exceeds the safe {maximum} MiB budget')
    return requested
