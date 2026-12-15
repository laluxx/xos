"""Public compile/run boundary for Core's Vulkan ownership layer."""

from pathlib import Path
import os
import subprocess


from src.testing.monad_binary import find_test_asset, resolve_monad_binary
ROOT = Path(__file__).resolve().parents[3]
FIXTURE = find_test_asset("core_graphics_vulkan.mon")


def test_core_vulkan_module_imports_and_runs(tmp_path: Path) -> None:
    executable = tmp_path / "core-graphics-vulkan"
    environment = os.environ.copy()
    environment["HOME"] = str(tmp_path / "home")
    (tmp_path / "home").mkdir()
    subprocess.run(
        [str(resolve_monad_binary()), str(FIXTURE), "-o", str(executable)],
        cwd=ROOT,
        env=environment,
        check=True,
        capture_output=True,
        text=True,
    )
    result = subprocess.run(
        [str(executable)],
        check=True,
        capture_output=True,
        text=True,
    )
    assert result.stdout == "True\n-7\n"
