"""Exercise the history files on flash (include/line_log.h) on the host.

Covers appending after a torn write, trimming to whole rows, and recovery after a power loss mid-trim.
"""

import os
from pathlib import Path
import subprocess

import pytest

ROOT = Path(__file__).resolve().parents[1]


@pytest.fixture(scope="session")
def native(tmp_path_factory):
    binary = tmp_path_factory.mktemp("line_log") / "native"
    subprocess.run([
        os.environ.get("CXX", "g++"), "-std=c++11", "-Wall", "-Wextra", "-Werror",
        "-fsanitize=undefined", "-fsanitize-undefined-trap-on-error", "-g",
        "-I", str(ROOT / "include"), str(ROOT / "tests/line_log_native.cpp"), "-o", str(binary),
    ], check=True)
    return binary


def test_line_log_invariants(native, tmp_path):
    """The assertions live in C++ so they run against the very code the firmware compiles."""
    result = subprocess.run([str(native), str(tmp_path)], capture_output=True, text=True)
    assert result.returncode == 0, result.stdout + result.stderr
    assert "all invariants hold" in result.stdout
