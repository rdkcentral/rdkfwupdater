import os
from pathlib import Path
import queue
import stat
import subprocess
import threading
import time

import pytest


def run_and_stream(arguments, environment, timeout):
    process = subprocess.Popen(
        arguments, env=environment, stdout=subprocess.PIPE,
        stderr=subprocess.STDOUT, text=True, errors="replace", bufsize=1,
    )
    output_lines = []
    output_queue = queue.Queue()

    def read_output():
        for line in process.stdout:
            output_queue.put(line)
        output_queue.put(None)

    reader = threading.Thread(target=read_output, daemon=True)
    reader.start()
    deadline = time.monotonic() + timeout
    while True:
        remaining = deadline - time.monotonic()
        if remaining <= 0:
            process.kill()
            process.wait()
            raise subprocess.TimeoutExpired(arguments, timeout)
        try:
            line = output_queue.get(timeout=min(remaining, 0.1))
        except queue.Empty:
            continue
        if line is None:
            break
        print(line, end="", flush=True)
        output_lines.append(line)

    try:
        return_code = process.wait(timeout=max(deadline - time.monotonic(), 0.001))
    except subprocess.TimeoutExpired:
        process.kill()
        process.wait()
        raise
    reader.join()
    process.stdout.close()
    return return_code, "".join(output_lines)


@pytest.mark.parametrize("directcdn", [False, True], ids=["standard", "directcdn"])
def test_real_cli_rejects_oversized_request_before_transport(directcdn, tmp_path):
    probe_name = os.environ.get("RDKFW_REQUEST_PROBE")
    assert probe_name, "Set RDKFW_REQUEST_PROBE to the compiled xconf_request_probe.so"
    probe = Path(probe_name).resolve()
    assert probe.is_file(), f"Probe not found: {probe}"
    binary = os.environ.get("RDKFW_REQUEST_BINARY", "/usr/local/bin/rdkvfwupgrader")
    assert Path(binary).is_file(), f"Updater not found: {binary}"
    environment = os.environ.copy()
    environment["LD_PRELOAD"] = str(probe)
    environment["RDKFW_REQUEST_DIRECTCDN"] = "1" if directcdn else "0"
    expected_route = "directcdn" if directcdn else "standard"

    validation_paths = (Path("/tmp/fw_preparing_to_reboot"), Path("/tmp/DIFD.pid"))
    original_state = {}
    for path in validation_paths:
        assert not path.is_symlink(), f"Refusing test state symlink: {path}"
        if path.exists():
            assert path.is_file(), f"Expected a regular test state file: {path}"
            original_state[path] = (path.read_bytes(), stat.S_IMODE(path.stat().st_mode))

    try:
        for case in ["normal", "overflow"]:
            for path in validation_paths:
                path.unlink(missing_ok=True)
            environment["RDKFW_REQUEST_CASE"] = case
            print(f"\n=== XCONF overflow test: {expected_route} / {case} ===", flush=True)
            return_code, output = run_and_stream([binary, "0", "1"], environment, 30)
            (tmp_path / f"{case}.log").write_text(output)
            assert return_code >= 0, output
            assert f"REQUEST_PROBE route={expected_route}" in output, output
            if case == "normal":
                assert "REQUEST_PROBE build_failed=0 empty=0" in output, output
                assert "REQUEST_PROBE xconf_transport url=" in output, output
            else:
                assert "REQUEST_PROBE build_failed=1 empty=1" in output, output
                assert "REQUEST_PROBE xconf_transport url=" not in output, output
                assert return_code != 0, output
    finally:
        for path in validation_paths:
            path.unlink(missing_ok=True)
            if path in original_state:
                contents, mode = original_state[path]
                path.write_bytes(contents)
                path.chmod(mode)
