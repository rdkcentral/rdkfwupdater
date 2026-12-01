# Copyright 2023 Comcast Cable Communications Management, LLC
# 
# Licensed under the Apache License, Version 2.0 (the "License");
# you may not use this file except in compliance with the License.
# You may obtain a copy of the License at
#
# http://www.apache.org/licenses/LICENSE-2.0
#
# Unless required by applicable law or agreed to in writing, software
# distributed under the License is distributed on an "AS IS" BASIS,
# WITHOUT WARRANTIES OR CONDITIONS OF ANY KIND, either express or implied.
# See the License for the specific language governing permissions and
# limitations under the License.
#
# SPDX-License-Identifier: Apache-2.0
#

import os
from pathlib import Path
import shutil
import pytest
import subprocess
import time
import dbus

from rdkfw_test_helper import *

MANAGER_DBUS_SERVICE = "org.rdkfwupdater.Service"
MANAGER_DBUS_OBJECT = "/org/rdkfwupdater/Service"
MANAGER_DBUS_INTERFACE = "org.rdkfwupdater.Interface"


@pytest.fixture(scope="session")
def peripheral_token_l2_probe(tmp_path_factory):
    source = Path(__file__).with_name("peripheral_token_l2_probe.c")
    output = tmp_path_factory.mktemp("rdkfw013-probe") / "peripheral_token_l2_probe.so"
    result = subprocess.run(
        ["cc", "-std=c11", "-Wall", "-Wextra", "-Werror", "-shared", "-fPIC",
         str(source), "-ldl", "-o", str(output)],
        capture_output=True, text=True, check=False,
    )
    assert result.returncode == 0, result.stdout + result.stderr
    return output


def _snapshot_l2_paths(paths):
    snapshots = {}
    for path in paths:
        assert not path.is_symlink(), f"Refusing test-state symlink: {path}"
        if path.exists():
            assert path.is_file(), f"Expected a regular test-state file: {path}"
            snapshots[path] = (path.read_bytes(), path.stat().st_mode & 0o777)
        else:
            snapshots[path] = None
    return snapshots


def _restore_l2_paths(snapshots):
    for path, state in snapshots.items():
        path.unlink(missing_ok=True)
        if state is not None:
            contents, mode = state
            path.write_bytes(contents)
            path.chmod(mode)


def _read_peripheral_l2_evidence():
    return "\n".join(
        path.read_text(errors="replace")
        for path in (Path("/opt/logs/swupdate.txt.0"), Path("/opt/logs/swupdate.txt"))
        if path.exists()
    )


def _manager_service_pid(bus):
    dbus_proxy = bus.get_object("org.freedesktop.DBus", "/org/freedesktop/DBus")
    dbus_api = dbus.Interface(dbus_proxy, "org.freedesktop.DBus")
    try:
        owner = dbus_api.GetNameOwner(MANAGER_DBUS_SERVICE)
    except dbus.DBusException:
        return None
    return int(dbus_api.GetConnectionUnixProcessID(owner))


@pytest.mark.run(order=19)
@pytest.mark.parametrize(
    ("tokens", "expected_record", "expected_error", "peripheral_call"),
    [
        ("bad,AB11-20_firmware_5103.3.4", "AB11-20_firmware_5103.3.4.tgz",
         "rejected incomplete peripheral token", True),
        ("bad,remote_firmware,remote__1,_firmware_1,remote_firmware_", "",
         "rejected incomplete peripheral token", True),
        ("A" * 255, "", "peripheral firmware list leaves no room for caller delimiter", False),
    ],
    ids=["malformed-then-valid", "malformed-only", "truncated-response-list"],
)
def test_peripheral_malformed_token_l2(
    tokens, expected_record, expected_error, peripheral_call, peripheral_token_l2_probe
):
    binary = shutil.which("rdkvfwupgrader")
    assert binary, "Required L2 binary not found: rdkvfwupgrader"

    artifact_name = "AB11-20_firmware_5103.3.4.tgz"
    marker = Path("/tmp/rdkfw013_peripheral_probe.marker")
    paths = [
        Path("/etc/device.properties"), Path(SWUPDATE_CONF_FILE),
        Path(BKUP_SWUPDATE_CONF_FILE), Path(ERR_SWUPDATE_CONF_FILE),
        Path(INVALID_SWUPDATE_CONF_FILE), Path(UNRESOLVED_SWUPDATE_CONF_FILE),
        Path(INVALIDPCI_SWUPDATE_CONF_FILE), Path(DELAYDWNL_SWUPDATE_CONF_FILE),
        Path(REBOOT_SWUPDATE_CONF_FILE), Path(PERIPHERAL_SWUPDATE_CONF_FILE),
        Path(PERIPHERAL_SWUPDATE_404CONF_FILE), Path(CERTBUNDLE_SWUPDATE_CONF_FILE),
        Path("/version.txt"),
        Path("/tmp/pdri_image_file"), Path("/tmp/downloaded_peripheral_versions.txt"),
        Path("/tmp/fw_preparing_to_reboot"), Path("/tmp/currently_running_image_name"),
        Path("/tmp/DIFD.pid"), Path("/opt/cdl_flashed_file_name"),
        Path("/tmp/device_initiated_rcdl_in_progress"),
        Path("/tmp/.lastdirectfail_cdl"), Path("/tmp/.lastcodebigfail_cdl"),
        Path("/tmp/.xconfssrdownloadurl"), Path("/tmp/.xconfRdmCatalogueVersion"),
        Path("/opt/xconf_curl_httpcode"), Path("/opt/.dnldURL"),
        Path("/opt/fwdnldstatus.txt"), Path("/opt/curl_progress"),
        Path("/tmp/route_available"), Path("/tmp/stt_received"),
        Path("/tmp/.GatewayIP_dfltroute"), Path("/tmp/.estb_mac"),
        Path("/opt/partnerid"), Path("/lib/rdk/imageFlasher.sh"),
        Path("/opt/CDL") / artifact_name, Path("/opt/CDL") / (artifact_name + ".header"),
        Path("/opt/CDL/bad.tgz"),
        Path("/opt/logs/swupdate.txt.0"), Path("/opt/logs/swupdate.txt"), marker,
    ]
    snapshots = _snapshot_l2_paths(paths)
    process = None
    try:
        initial_rdkfw_setup()
        Path(SWUPDATE_CONF_FILE).write_text(Path(PERIPHERAL_SWUPDATE_CONF_FILE).read_text())
        Path("/etc/device.properties").write_text(
            "DEVICE_NAME=DEV_CONTAINER\nDEVICE_TYPE=mediaclient\n"
            "DIFW_PATH=/opt/CDL\nENABLE_MAINTENANCE=false\nMODEL_NUM=ABCD\n"
            "ENABLE_SOFTWARE_OPTOUT=false\nBUILD_TYPE=VBN\n"
            "ESTB_INTERFACE=eth0\nPDRI_ENABLED=false\n"
        )
        Path("/version.txt").write_text("imagename:ABCD_firmware_test.bin\n")
        Path("/tmp/pdri_image_file").write_text("ABCD_PDRI_firmware_test.bin\n")
        Path("/tmp/downloaded_peripheral_versions.txt").unlink(missing_ok=True)
        Path("/tmp/fw_preparing_to_reboot").unlink(missing_ok=True)
        Path("/tmp/DIFD.pid").unlink(missing_ok=True)
        Path("/opt/CDL").mkdir(parents=True, exist_ok=True)
        marker.unlink(missing_ok=True)
        (Path("/opt/CDL") / artifact_name).unlink(missing_ok=True)
        (Path("/opt/CDL") / (artifact_name + ".header")).unlink(missing_ok=True)
        Path("/opt/CDL/bad.tgz").unlink(missing_ok=True)
        for path in (Path("/opt/logs/swupdate.txt.0"), Path("/opt/logs/swupdate.txt")):
            path.parent.mkdir(parents=True, exist_ok=True)
            path.write_text("")

        environment = os.environ.copy()
        environment.pop("RDKFW_FORCE_DIRECTCDN", None)
        previous_preload = environment.get("LD_PRELOAD")
        environment["LD_PRELOAD"] = str(peripheral_token_l2_probe) + (
            ":" + previous_preload if previous_preload else ""
        )
        environment["RDKFW013_PERIPHERAL_TOKENS"] = tokens
        environment["RDKFW013_PROBE_MARKER"] = str(marker)

        result = subprocess.run(
            [binary, "0", "1"], env=environment,
            capture_output=True, text=True, errors="replace", timeout=300, check=False,
        )
        assert result.returncode >= 0, result.stdout + result.stderr
        command_evidence = result.stdout + "\n" + result.stderr

        assert marker.is_file(), "The L2 probe did not replace the extracted XConf list"
        evidence = command_evidence + "\n" + _read_peripheral_l2_evidence()
        assert "RDKFW013_PROBE injected" in marker.read_text(), evidence
        assert expected_error in evidence, evidence
        if peripheral_call:
            assert "After Trigger Peripheral Download status=-1" in evidence, evidence
        else:
            assert "After Trigger Peripheral Download status=" not in evidence, evidence
        assert "Requesting upgrade to /opt/CDL/bad.tgz" not in evidence, evidence

        downloaded_list = Path("/tmp/downloaded_peripheral_versions.txt")
        if expected_record:
            assert downloaded_list.read_text() == expected_record, evidence
            assert (Path("/opt/CDL") / artifact_name).is_file(), evidence
        else:
            assert not downloaded_list.exists(), evidence
            assert not (Path("/opt/CDL") / artifact_name).exists(), evidence
    finally:
        _restore_l2_paths(snapshots)


@pytest.mark.run(order=20)
def test_manager_check_for_update_rejects_truncated_peripheral_list_l2(
    peripheral_token_l2_probe
):
    binary = shutil.which("rdkFwupdateMgr")
    assert binary, "Required L2 binary not found: rdkFwupdateMgr"
    bus = dbus.SystemBus()
    existing_pid = _manager_service_pid(bus)
    if existing_pid is not None:
        pytest.skip(f"Manager D-Bus service already owned by pid {existing_pid}; refusing to interfere")
    marker = Path("/tmp/rdkfw013_peripheral_probe.marker")
    paths = [
        Path("/etc/device.properties"), Path(SWUPDATE_CONF_FILE),
        Path(BKUP_SWUPDATE_CONF_FILE), Path(ERR_SWUPDATE_CONF_FILE),
        Path(INVALID_SWUPDATE_CONF_FILE), Path(UNRESOLVED_SWUPDATE_CONF_FILE),
        Path(INVALIDPCI_SWUPDATE_CONF_FILE), Path(DELAYDWNL_SWUPDATE_CONF_FILE),
        Path(REBOOT_SWUPDATE_CONF_FILE), Path(PERIPHERAL_SWUPDATE_CONF_FILE),
        Path(PERIPHERAL_SWUPDATE_404CONF_FILE), Path(CERTBUNDLE_SWUPDATE_CONF_FILE),
        Path("/tmp/DIFD.pid"), Path("/tmp/xconf_response_thunder.txt"),
        Path("/tmp/xconf_httpcode_thunder.txt"), Path("/tmp/.xconfssrdownloadurl"),
        Path("/tmp/.xconfRdmCatalogueVersion"), Path("/opt/xconf_curl_httpcode"),
        Path("/tmp/downloaded_peripheral_versions.txt"),
        Path("/tmp/device_initiated_rcdl_in_progress"),
        Path("/tmp/.lastdirectfail_cdl"), Path("/tmp/.lastcodebigfail_cdl"),
        Path("/tmp/route_available"), Path("/tmp/stt_received"),
        Path("/tmp/.GatewayIP_dfltroute"), Path("/tmp/.estb_mac"),
        Path("/opt/partnerid"), Path("/lib/rdk/imageFlasher.sh"),
        Path("/opt/logs/swupdate.txt.0"), Path("/opt/logs/swupdate.txt"), marker,
    ]
    snapshots = _snapshot_l2_paths(paths)
    process = None
    try:
        initial_rdkfw_setup()
        Path(SWUPDATE_CONF_FILE).write_text(Path(PERIPHERAL_SWUPDATE_CONF_FILE).read_text())
        Path("/etc/device.properties").write_text(
            "DEVICE_NAME=DEV_CONTAINER\nDEVICE_TYPE=mediaclient\n"
            "DIFW_PATH=/opt/CDL\nENABLE_MAINTENANCE=false\nMODEL_NUM=ABCD\n"
            "ENABLE_SOFTWARE_OPTOUT=false\nBUILD_TYPE=VBN\n"
            "ESTB_INTERFACE=eth0\nPDRI_ENABLED=false\n"
        )
        Path("/tmp/DIFD.pid").unlink(missing_ok=True)
        Path("/tmp/downloaded_peripheral_versions.txt").unlink(missing_ok=True)
        marker.unlink(missing_ok=True)
        for path in (Path("/opt/logs/swupdate.txt.0"), Path("/opt/logs/swupdate.txt")):
            path.parent.mkdir(parents=True, exist_ok=True)
            path.write_text("")

        environment = os.environ.copy()
        environment.pop("RDKFW_FORCE_DIRECTCDN", None)
        previous_preload = environment.get("LD_PRELOAD")
        environment["LD_PRELOAD"] = str(peripheral_token_l2_probe) + (
            ":" + previous_preload if previous_preload else ""
        )
        environment["RDKFW013_PERIPHERAL_TOKENS"] = "A" * 255
        environment["RDKFW013_PROBE_MARKER"] = str(marker)
        process = subprocess.Popen(
            [binary, "0", "1"], env=environment,
            stdout=subprocess.DEVNULL, stderr=subprocess.DEVNULL,
        )

        deadline = time.monotonic() + 30
        api = None
        handler_id = None
        while time.monotonic() < deadline:
            if process.poll() is not None:
                pytest.fail(f"{binary} exited before D-Bus startup: {process.returncode}")
            try:
                owner_pid = _manager_service_pid(bus)
                if owner_pid is None:
                    time.sleep(0.25)
                    continue
                assert owner_pid == process.pid, (
                    f"D-Bus service is owned by pid {owner_pid}, expected test process {process.pid}"
                )
                proxy = bus.get_object(MANAGER_DBUS_SERVICE, MANAGER_DBUS_OBJECT)
                api = dbus.Interface(proxy, MANAGER_DBUS_INTERFACE)
                registration = api.RegisterProcess("RDKFW013L2", "1.0")
                handler_id = registration[0] if isinstance(registration, (tuple, list)) else registration
                break
            except dbus.DBusException:
                time.sleep(0.25)
        assert api is not None and handler_id is not None, "Manager D-Bus service did not become available"

        api.CheckForUpdate(str(handler_id))

        deadline = time.monotonic() + 90
        evidence = ""
        expected_error = "peripheral firmware list leaves no room for caller delimiter"
        while time.monotonic() < deadline:
            evidence = _read_peripheral_l2_evidence()
            if marker.is_file() and expected_error in evidence:
                break
            if process.poll() is not None:
                pytest.fail(f"{binary} exited during CheckForUpdate: {process.returncode}\n{evidence}")
            time.sleep(0.25)
        assert marker.is_file(), "The probe did not reach the manager's XConf parser"
        evidence = _read_peripheral_l2_evidence()
        assert "RDKFW013_PROBE injected" in marker.read_text(), evidence
        assert expected_error in evidence, evidence
        assert "Triggering Peripheral Download" not in evidence, evidence
        assert not Path("/tmp/downloaded_peripheral_versions.txt").exists(), evidence
        assert process.poll() is None, f"Manager daemon exited after parser rejection: {process.returncode}\n{evidence}"
    finally:
        if process is not None and process.poll() is None:
            process.terminate()
            process.wait(timeout=15)
        _restore_l2_paths(snapshots)

@pytest.mark.run(order=15)
def test_dwnl_peripheral_firmware_test():
    remove_file("/tmp/fw_preparing_to_reboot")
    remove_file("/tmp/pdri_image_file")
    pdri_file = Path("/tmp/pdri_image_file")
    pdri_file.touch(exist_ok=True)
    write_on_file("/tmp/pdri_image_file", "ABCD_PDRI_firmware_test.bin")
    rename_file("/version.txt", "/bk_version.txt")
    version_file = Path("/version.txt")
    version_file.touch(exist_ok=True)
    write_on_file("/version.txt", "imagename:ABCD_firmware_test.bin")
    rename_file(SWUPDATE_CONF_FILE, BKUP_SWUPDATE_CONF_FILE)
    rename_file(PERIPHERAL_SWUPDATE_CONF_FILE, SWUPDATE_CONF_FILE)
    result = subprocess.run(['rdkvfwupgrader', '0', '1'], stdout=subprocess.PIPE)
    rename_file(SWUPDATE_CONF_FILE, PERIPHERAL_SWUPDATE_CONF_FILE)
    rename_file(BKUP_SWUPDATE_CONF_FILE, SWUPDATE_CONF_FILE)
    remove_file("/tmp/fw_preparing_to_reboot")
    remove_file("/tmp/currently_running_image_name")
    remove_file("/opt/cdl_flashed_file_name")
    rename_file("/bk_version.txt", "/version.txt")
    assert result.returncode == 0

@pytest.mark.run(order=16)
def test_dwnl_peripheral_firmware404_test():
    remove_file("/tmp/fw_preparing_to_reboot")
    remove_file("/tmp/pdri_image_file")
    pdri_file = Path("/tmp/pdri_image_file")
    pdri_file.touch(exist_ok=True)
    write_on_file("/tmp/pdri_image_file", "ABCD_PDRI_firmware_test.bin")
    rename_file("/version.txt", "/bk_version.txt")
    version_file = Path("/version.txt")
    version_file.touch(exist_ok=True)
    write_on_file("/version.txt", "imagename:ABCD_firmware_test.bin")
    rename_file(SWUPDATE_CONF_FILE, BKUP_SWUPDATE_CONF_FILE)
    rename_file(PERIPHERAL_SWUPDATE_404CONF_FILE, SWUPDATE_CONF_FILE)
    result = subprocess.run(['rdkvfwupgrader', '0', '1'], stdout=subprocess.PIPE)
    rename_file(SWUPDATE_CONF_FILE, PERIPHERAL_SWUPDATE_404CONF_FILE)
    rename_file(BKUP_SWUPDATE_CONF_FILE, SWUPDATE_CONF_FILE)
    remove_file("/tmp/fw_preparing_to_reboot")
    remove_file("/tmp/currently_running_image_name")
    remove_file("/opt/cdl_flashed_file_name")
    rename_file("/bk_version.txt", "/version.txt")
    assert result.returncode == 0

@pytest.mark.run(order=17)
def test_dwnl_all_firmware_test():
    remove_file("/tmp/fw_preparing_to_reboot")
    remove_file("/tmp/pdri_image_file")
    remove_file("/tmp/downloaded_peripheral_versions.txt")
    remove_file("/opt/CDL/AB11-20_firmware_5103.3.4.tgz")
    pdri_file = Path("/tmp/pdri_image_file")
    pdri_file.touch(exist_ok=True)
    write_on_file("/tmp/pdri_image_file", "ABCD_PDRI_fir_test.bin")
    rename_file(SWUPDATE_CONF_FILE, BKUP_SWUPDATE_CONF_FILE)
    rename_file(PERIPHERAL_SWUPDATE_CONF_FILE, SWUPDATE_CONF_FILE)
    result = subprocess.run(['rdkvfwupgrader', '0', '1'], stdout=subprocess.PIPE)
    rename_file(SWUPDATE_CONF_FILE, PERIPHERAL_SWUPDATE_CONF_FILE)
    rename_file(BKUP_SWUPDATE_CONF_FILE, SWUPDATE_CONF_FILE)
    remove_file("/tmp/fw_preparing_to_reboot")
    remove_file("/tmp/currently_running_image_name")
    remove_file("/opt/cdl_flashed_file_name")
    remove_file("/tmp/downloaded_peripheral_versions.txt")
    remove_file("/opt/CDL/AB11-20_firmware_5103.3.4.tgz")
    assert result.returncode == 0

@pytest.mark.run(order=18)
def test_dwnl_all_firmware_test_verify():
    ERROR_MSG1 = "Image Flashing is success"
    assert grep_log_file("/opt/logs/swupdate.txt.0", ERROR_MSG1), f"Expected '{ERROR_MSG1}' in log file."
