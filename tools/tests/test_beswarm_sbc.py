"""Tests for deploy/beswarm/sbc/beswarm_sbc.py (run without pymavlink)."""

from __future__ import annotations

import threading
import urllib.error
import urllib.request
from typing import TYPE_CHECKING, Any

import pytest

from ._helpers import load_script

if TYPE_CHECKING:
    from pathlib import Path
    from types import ModuleType


@pytest.fixture(scope="module")
def sbc() -> ModuleType:
    return load_script("deploy/beswarm/sbc/beswarm_sbc.py")


def test_read_cpu_temperature_converts_millidegrees(sbc: ModuleType, tmp_path: Path) -> None:
    sensor = tmp_path / "temp"
    sensor.write_text("54321\n")
    assert sbc.read_cpu_temperature(str(sensor)) == 54


def test_read_cpu_temperature_missing_file(sbc: ModuleType, tmp_path: Path) -> None:
    assert sbc.read_cpu_temperature(str(tmp_path / "missing")) is None


def test_read_cpu_temperature_garbage(sbc: ModuleType, tmp_path: Path) -> None:
    sensor = tmp_path / "temp"
    sensor.write_text("hot\n")
    assert sbc.read_cpu_temperature(str(sensor)) is None


def test_cpu_load_percent(sbc: ModuleType) -> None:
    assert sbc.cpu_load_percent((100, 1000), (150, 1100)) == 50


def test_cpu_load_percent_without_elapsed_time(sbc: ModuleType) -> None:
    assert sbc.cpu_load_percent((100, 1000), (100, 1000)) == 0


def test_read_cpu_times(sbc: ModuleType, tmp_path: Path) -> None:
    stat = tmp_path / "stat"
    stat.write_text("cpu  10 20 30 400 50 0 0 0 0 0\ncpu0 1 2 3 4 5 0 0 0 0 0\n")
    assert sbc.read_cpu_times(str(stat)) == (450, 510)


def test_read_memory_mib(sbc: ModuleType, tmp_path: Path) -> None:
    meminfo = tmp_path / "meminfo"
    meminfo.write_text("MemTotal:        4096000 kB\nMemFree: 1 kB\nMemAvailable:   1024000 kB\n")
    assert sbc.read_memory_mib(str(meminfo)) == (3000, 4000)


def test_read_serial_number(sbc: ModuleType, tmp_path: Path) -> None:
    cpuinfo = tmp_path / "cpuinfo"
    cpuinfo.write_text("processor\t: 0\nSerial\t\t: 10000000abcdef01\nModel\t\t: Raspberry Pi\n")
    assert sbc.read_serial_number(str(cpuinfo)) == "10000000abcdef01"
    assert sbc.read_serial_number(str(tmp_path / "missing")) == ""


@pytest.mark.parametrize(("state", "expected"), [("idle", 3), ("running", 4), ("error", 5)])
def test_state_to_mav_state(sbc: ModuleType, state: str, expected: int) -> None:
    assert sbc.state_to_mav_state(state) == expected


def test_state_to_mav_state_rejects_unknown_state(sbc: ModuleType) -> None:
    with pytest.raises(ValueError, match="unknown state"):
        sbc.state_to_mav_state("sleeping")


def test_set_state_rejects_unknown_state(sbc: ModuleType) -> None:
    helper = sbc.BeSwarmSbc("127.0.0.1", 1, "1.0", hostname="pi", serial="1")
    with pytest.raises(ValueError, match="unknown state"):
        helper.set_state("sleeping")


def _helper(sbc: ModuleType, calls: list[str]) -> Any:
    helper = sbc.BeSwarmSbc("127.0.0.1", 1, "1.0", hostname="pi", serial="1")

    def succeed(name: str):
        def callback() -> bool:
            calls.append(name)
            return True

        return callback

    def fail() -> bool:
        calls.append("stop")
        return False

    helper.on_commands(succeed("start"), fail, succeed("restart"))
    return helper


def test_user_commands_call_the_callbacks(sbc: ModuleType) -> None:
    calls: list[str] = []
    helper = _helper(sbc, calls)
    component = sbc.MAV_COMP_ID_ONBOARD_COMPUTER

    assert helper.handle_command(sbc.MAV_CMD_USER_1, component) == sbc.MAV_RESULT_ACCEPTED
    assert helper.handle_command(sbc.MAV_CMD_USER_2, component) == sbc.MAV_RESULT_FAILED
    assert helper.handle_command(sbc.MAV_CMD_USER_3, component) == sbc.MAV_RESULT_ACCEPTED
    assert calls == ["start", "stop", "restart"]


class _FakeMavlink:
    def __init__(self) -> None:
        self.acks: list[tuple[int, int]] = []
        self.acked = threading.Event()

    def command_ack_send(self, command: int, result: int, *_args: Any) -> None:
        self.acks.append((command, result))
        self.acked.set()


class _FakeMessage:
    target_system = 1
    target_component = 191
    param1 = 0.0
    param3 = 0.0

    def __init__(self, command: int) -> None:
        self.command = command

    @staticmethod
    def get_srcSystem() -> int:
        return 255

    @staticmethod
    def get_srcComponent() -> int:
        return 190


def test_slow_script_command_does_not_hold_the_loop(sbc: ModuleType) -> None:
    helper = sbc.BeSwarmSbc("127.0.0.1", 1, "1.0", hostname="pi", serial="1")
    mavlink = _FakeMavlink()
    helper._connection = type("Connection", (), {"mav": mavlink})()
    release = threading.Event()
    helper.on_commands(lambda: True, lambda: release.wait(10) or True, lambda: True)

    # The stop takes long: the call returns at once, which is what keeps the heartbeat going
    helper._handle_command_long(_FakeMessage(sbc.MAV_CMD_USER_2))
    assert mavlink.acks == []

    # The station asks again while it waits: it is told that the stop is going on
    helper._handle_command_long(_FakeMessage(sbc.MAV_CMD_USER_2))
    assert mavlink.acks == [(sbc.MAV_CMD_USER_2, sbc.MAV_RESULT_IN_PROGRESS)]

    mavlink.acked.clear()
    release.set()
    assert mavlink.acked.wait(5)
    assert mavlink.acks[-1] == (sbc.MAV_CMD_USER_2, sbc.MAV_RESULT_ACCEPTED)


def test_commands_for_the_autopilot_are_ignored(sbc: ModuleType) -> None:
    calls: list[str] = []
    helper = _helper(sbc, calls)

    assert helper.handle_command(sbc.MAV_CMD_USER_1, 1) is None
    assert helper.handle_command(sbc.MAV_CMD_PREFLIGHT_REBOOT_SHUTDOWN, 1, 1.0, 0.0) is None
    assert calls == []


def test_unknown_command_for_the_sbc_is_unsupported(sbc: ModuleType) -> None:
    helper = _helper(sbc, [])
    component = sbc.MAV_COMP_ID_ONBOARD_COMPUTER

    assert helper.handle_command(400, component) == sbc.MAV_RESULT_UNSUPPORTED
    # A reboot of the autopilot (param3 = 0) is not a reboot of the SBC
    assert helper.handle_command(sbc.MAV_CMD_PREFLIGHT_REBOOT_SHUTDOWN, component, 1.0, 0.0) == (
        sbc.MAV_RESULT_UNSUPPORTED
    )


def test_request_message_answers_the_component_information(sbc: ModuleType) -> None:
    helper = _helper(sbc, [])
    basic = float(sbc.MAVLINK_MSG_ID_COMPONENT_INFORMATION_BASIC)

    for component in (0, sbc.MAV_COMP_ID_ONBOARD_COMPUTER):
        assert (
            helper.handle_command(sbc.MAV_CMD_REQUEST_MESSAGE, component, basic)
            == sbc.MAV_RESULT_ACCEPTED
        )
    assert helper.handle_command(sbc.MAV_CMD_REQUEST_MESSAGE, 1, basic) is None
    assert helper.handle_command(sbc.MAV_CMD_REQUEST_MESSAGE, 0, 148.0) is None
    assert (
        helper.handle_command(sbc.MAV_CMD_REQUEST_MESSAGE, sbc.MAV_COMP_ID_ONBOARD_COMPUTER, 148.0)
        == sbc.MAV_RESULT_UNSUPPORTED
    )


def test_serve_logs_is_read_only_and_limited_to_the_folder(sbc: ModuleType, tmp_path: Path) -> None:
    folder = tmp_path / "logs"
    folder.mkdir()
    (folder / "flight.bin").write_bytes(b"0123456789")
    (tmp_path / "secret.txt").write_text("secret")

    thread = sbc.serve_logs(str(folder), 0)
    try:
        port = thread.server.server_address[1]
        base = f"http://127.0.0.1:{port}/"

        with urllib.request.urlopen(base, timeout=5) as response:
            assert b"flight.bin" in response.read()
        with urllib.request.urlopen(base + "flight.bin", timeout=5) as response:
            assert response.read() == b"0123456789"
        head = urllib.request.Request(base + "flight.bin", method="HEAD")
        with urllib.request.urlopen(head, timeout=5) as response:
            assert response.headers["Content-Length"] == "10"
            assert response.headers["Last-Modified"]

        for request in (
            urllib.request.Request(base + "../secret.txt"),
            urllib.request.Request(base + "missing.bin"),
        ):
            with pytest.raises(urllib.error.HTTPError) as error:
                urllib.request.urlopen(request, timeout=5)
            assert error.value.code == 404

        upload = urllib.request.Request(base + "new.bin", data=b"x", method="POST")
        with pytest.raises(urllib.error.HTTPError) as error:
            urllib.request.urlopen(upload, timeout=5)
        assert error.value.code in (405, 501)
        assert not (folder / "new.bin").exists()
    finally:
        thread.server.shutdown()
        thread.server.server_close()


def test_serve_logs_reports_a_busy_port(sbc: ModuleType, tmp_path: Path) -> None:
    thread = sbc.serve_logs(str(tmp_path), 0)
    try:
        port = thread.server.server_address[1]
        with pytest.raises(OSError):
            sbc.serve_logs(str(tmp_path), port)
    finally:
        thread.server.shutdown()
        thread.server.server_close()
