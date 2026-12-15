import json
import os
from pathlib import Path
import shutil
import subprocess
import sys
import time

import pytest

from meminsight.capture import Supervisor, read_sample


pytest_plugins = ["pytester"]
pytestmark = pytest.mark.skipif(sys.platform != "linux", reason="Linux ELF and /proc required")
HERE = Path(__file__).parent


@pytest.fixture(scope="session")
def tools(tmp_path_factory):
    directory = tmp_path_factory.mktemp("meminsight-tools")
    subprocess.run(["sh", str(HERE / "build.sh"), str(directory)], check=True)
    target = directory / "component"
    source = directory / "component.c"
    source.write_text("""
#include <stdlib.h>
#include <string.h>
#include <unistd.h>
int main(int argc, char **argv) {
    char *buffer = malloc(2 * 1024 * 1024);
    if (!buffer) return 2;
    memset(buffer, 1, 2 * 1024 * 1024);
    if (argc > 1 && strcmp(argv[1], "daemon") == 0) for (;;) pause();
    if (argc > 1 && strcmp(argv[1], "abrupt") == 0) _exit(7);
    if (argc > 1 && strcmp(argv[1], "work") == 0) usleep(400000);
    free(buffer);
    return 0;
}
""")
    subprocess.run(["cc", "-std=c11", "-D_DEFAULT_SOURCE", "-Wall", "-Wextra", "-Werror",
                    str(source), "-o", str(target)], check=True)
    binary = os.environ.get("MEMINSIGHT_TEST_BIN")
    if not binary:
        source_directory = os.environ.get("MEMINSIGHT_TEST_SOURCE")
        if not source_directory:
            pytest.skip("Set MEMINSIGHT_TEST_SOURCE or MEMINSIGHT_TEST_BIN for real capture tests")
        build = directory / "source"
        shutil.copytree(source_directory, build, ignore=shutil.ignore_patterns(".git"))
        for command in (["autoreconf", "-fi"], ["./configure"], ["make", "-j2"]):
            result = subprocess.run(command, cwd=build, stdout=subprocess.PIPE,
                                    stderr=subprocess.STDOUT, text=True)
            assert result.returncode == 0, result.stdout
        binary = str(build / "meminsight")
    return Path(binary), directory / "libmeminsight_attach.so", target


def launch(supervisor, target, *arguments, environment=None):
    environment, token = supervisor.environment(str(target), environment or os.environ.copy())
    process = subprocess.Popen([str(target), *arguments], env=environment,
                               stdout=subprocess.PIPE, stderr=subprocess.PIPE)
    supervisor.wait_start(token)
    return process, token


def test_fast_exit_and_workload_are_captured_separately(tools, tmp_path):
    binary, library, target = tools
    supervisor = Supervisor(binary, library, tmp_path, interval=0.1)
    try:
        supervisor.test_id = "test_fast"
        fast, fast_token = launch(supervisor, target)
        assert fast.communicate(timeout=5) == (b"", b"")
        assert fast.returncode == 0
        supervisor.test_id = "test_work"
        work, work_token = launch(supervisor, target, "work")
        assert work.communicate(timeout=5) == (b"", b"")
        assert work.returncode == 0
    finally:
        errors = supervisor.close()
    assert errors == []
    first, second = supervisor.sessions[fast_token], supervisor.sessions[work_token]
    assert first["test_id"] == "test_fast"
    assert second["test_id"] == "test_work"
    assert [item["reason"] for item in first["attempts"]] == ["startup", "normal-exit"]
    assert "periodic" in [item["reason"] for item in second["attempts"]]
    assert all(item["values"]["RSS"] > 0 and item["values"]["PSS"] > 0
               for session in (first, second) for item in session["attempts"])
    assert all(session["final_capture"] for session in (first, second))
    assert (tmp_path / "summary.json").is_file()


def test_daemon_checkpoint_and_abrupt_exit(tools, tmp_path):
    binary, library, target = tools
    supervisor = Supervisor(binary, library, tmp_path, interval=0.1)
    daemon = None
    try:
        daemon, token = launch(supervisor, target, "daemon")
        supervisor.checkpoint(token)
        daemon.terminate()
        daemon.communicate(timeout=5)
        abrupt, abrupt_token = launch(supervisor, target, "abrupt")
        abrupt.communicate(timeout=5)
        assert abrupt.returncode == 7
    finally:
        if daemon and daemon.poll() is None:
            daemon.kill()
            daemon.wait()
        errors = supervisor.close()
    assert errors == []
    assert supervisor.sessions[token]["final_capture"]
    assert supervisor.sessions[token]["status"] == "exited-without-normal-hook"
    assert not supervisor.sessions[abrupt_token]["final_capture"]
    assert supervisor.sessions[abrupt_token]["status"] == "exited-without-normal-hook"


def test_collector_failure_preserves_application_exit_status(tools, tmp_path):
    _binary, library, target = tools
    supervisor = Supervisor("/bin/false", library, tmp_path, timeout=0.5)
    try:
        process, token = launch(supervisor, target)
        _stdout, stderr = process.communicate(timeout=5)
        assert process.returncode == 0
        assert b"startup capture failed" in stderr
    finally:
        errors = supervisor.close()
    assert errors
    assert all(item["status"] == "failed" for item in supervisor.sessions[token]["attempts"])
    assert json.loads((tmp_path / "summary.json").read_text())["errors"]


def test_collector_timeout_is_bounded_and_reaped(tools, tmp_path):
    _binary, library, target = tools
    collector = tmp_path / "slow-collector"
    collector.write_text("#!/usr/bin/python3\nimport time\ntime.sleep(30)\n")
    collector.chmod(0o755)
    supervisor = Supervisor(collector, library, tmp_path / "reports", timeout=0.5)
    started = time.monotonic()
    try:
        process, token = launch(supervisor, target)
        process.communicate(timeout=5)
    finally:
        errors = supervisor.close()
    assert time.monotonic() - started < 4
    assert errors
    assert len(supervisor.sessions[token]["attempts"]) == 2


def test_report_without_target_row_is_rejected(tmp_path):
    (tmp_path / "report.csv").write_text(
        "RUN_ID,REPORT_VERSION\nrun,1.4.0\n\nProcesses:\n"
        "PID,EXE,RSS,PSS\n0,Total,0,0\n")
    with pytest.raises(ValueError, match="exactly one"):
        read_sample(tmp_path, 123)


def test_pytest_injects_explicit_environment_and_checkpoints_daemon(tools, pytester):
    binary, library, target = tools
    other = pytester.path / "other.so"
    source = pytester.path / "other.c"
    source.write_text("""
#include <stdio.h>
#include <stdlib.h>
__attribute__((constructor)) static void marker(void) {
    const char *path = getenv("OTHER_MARKER");
    if (path) { FILE *file = fopen(path, "a"); if (file) { fputs("loaded\\n", file); fclose(file); } }
}
""")
    subprocess.run(["cc", "-shared", "-fPIC", str(source), "-o", str(other)], check=True)
    pytester.makeconftest(
        "import sys\nsys.path.insert(0, " + repr(str(HERE.parent)) + ")\n" +
        (HERE.parent / "conftest.py").read_text())
    pytester.makepyfile(f"""
import os
import subprocess
from pathlib import Path

def test_short_lived():
    environment = os.environ.copy()
    environment["LD_PRELOAD"] = {str(other)!r}
    environment["OTHER_MARKER"] = str(Path.cwd() / "marker")
    result = subprocess.run([{str(target)!r}], env=environment, capture_output=True)
    assert result.returncode == 0, result.stderr

def test_daemon():
    process = subprocess.Popen([{str(target)!r}, "daemon"], stdout=subprocess.PIPE)
    try:
        assert process.poll() is None
    finally:
        process.terminate()
        process.communicate(timeout=5)

def test_abrupt():
    assert subprocess.run([{str(target)!r}, "abrupt"]).returncode == 7
""")
    output = pytester.path / "reports"
    result = pytester.runpytest_subprocess(
        "--meminsight", "--meminsight-bin", str(binary),
        "--meminsight-library", str(library), "--meminsight-target", str(target),
        "--meminsight-output", str(output), "-q", ".")
    result.assert_outcomes(passed=3)
    assert result.ret == 0
    summary = json.loads(next(output.glob("run-*/summary.json")).read_text())
    assert not summary["errors"]
    assert len(summary["sessions"]) == 3
    assert sum(session["final_capture"] for session in summary["sessions"]) == 2
    assert (pytester.path / "marker").read_text() == "loaded\n"


def test_pytest_fails_profiling_when_library_cannot_attach(tools, pytester):
    binary, _library, target = tools
    invalid = pytester.path / "invalid.so"
    invalid.write_text("not an ELF library")
    pytester.makeconftest(
        "import sys\nsys.path.insert(0, " + repr(str(HERE.parent)) + ")\n" +
        (HERE.parent / "conftest.py").read_text())
    pytester.makepyfile(f"""
import subprocess
def test_component():
    assert subprocess.run([{str(target)!r}]).returncode == 0
""")
    result = pytester.runpytest_subprocess(
        "--meminsight", "--meminsight-bin", str(binary),
        "--meminsight-library", str(invalid), "--meminsight-target", str(target),
        "--meminsight-output", str(pytester.path / "reports"),
        "--meminsight-timeout", "0.5", "-q", ".")
    result.assert_outcomes(passed=1)
    assert result.ret == pytest.ExitCode.TESTS_FAILED
