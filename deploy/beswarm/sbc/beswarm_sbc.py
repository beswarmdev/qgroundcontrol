"""Helper that makes the onboard SBC (a Raspberry Pi) visible to the BeSwarm Vehicle GS.

The SBC shows up as MAVLink component 191 (MAV_COMP_ID_ONBOARD_COMPUTER) with the same MAV_SYSID as the drone. It
sends a heartbeat, its status and its identity to the ground station, and answers the commands that start, stop and
restart the script of the SBC and reboot the SBC.

pymavlink is imported only inside the functions that use it, so the helpers can be tested without it.
"""

from __future__ import annotations

import functools
import http.server
import logging
import os
import shutil
import socket
import subprocess
import threading
import time
from typing import TYPE_CHECKING, Any

if TYPE_CHECKING:
    from collections.abc import Callable

log = logging.getLogger("beswarm_sbc")

# MAVLink constants that the module needs, so that tests do not need pymavlink
MAV_COMP_ID_ONBOARD_COMPUTER = 191
MAV_TYPE_ONBOARD_CONTROLLER = 18
MAV_AUTOPILOT_INVALID = 8
MAV_STATE_STANDBY = 3
MAV_STATE_ACTIVE = 4
MAV_STATE_CRITICAL = 5
MAV_CMD_PREFLIGHT_REBOOT_SHUTDOWN = 246
MAV_CMD_REQUEST_MESSAGE = 512
MAV_CMD_USER_1 = 31010
MAV_CMD_USER_2 = 31011
MAV_CMD_USER_3 = 31012
MAV_RESULT_ACCEPTED = 0
MAV_RESULT_UNSUPPORTED = 3
MAV_RESULT_FAILED = 4
MAV_RESULT_IN_PROGRESS = 5
MAVLINK_MSG_ID_COMPONENT_INFORMATION_BASIC = 396

# "No value" markers of the fields of ONBOARD_COMPUTER_STATUS
_UINT8_INVALID = 255
_INT8_INVALID = 127
_UINT32_INVALID = 0xFFFFFFFF
_INT16_INVALID = 0x7FFF

_STATE_TO_MAV_STATE = {
    "idle": MAV_STATE_STANDBY,
    "running": MAV_STATE_ACTIVE,
    "error": MAV_STATE_CRITICAL,
}

_SCRIPT_COMMANDS = (MAV_CMD_USER_1, MAV_CMD_USER_2, MAV_CMD_USER_3)

HEARTBEAT_PERIOD_S = 1.0
STATUS_PERIOD_S = 2.0
INFO_PERIOD_S = 10.0
DEFAULT_GCS_PORT = 14550
DEFAULT_LOG_PORT = 25000

_BYTES_PER_MIB = 1024 * 1024


def state_to_mav_state(state: str) -> int:
    """Map the state of the script to the MAV_STATE of the heartbeat: idle 3, running 4, error 5."""
    try:
        return _STATE_TO_MAV_STATE[state]
    except KeyError:
        raise ValueError(
            f"unknown state {state!r}, expected one of {sorted(_STATE_TO_MAV_STATE)}"
        ) from None


def read_cpu_temperature(path: str = "/sys/class/thermal/thermal_zone0/temp") -> int | None:
    """CPU temperature in whole degrees Celsius, or None when the sensor cannot be read."""
    try:
        with open(path, encoding="ascii") as handle:
            return int(handle.read().strip()) // 1000
    except (OSError, ValueError):
        return None


def read_cpu_times(path: str = "/proc/stat") -> tuple[int, int] | None:
    """(idle, total) jiffies of all CPUs from the first line of /proc/stat, or None when unreadable."""
    try:
        with open(path, encoding="ascii") as handle:
            fields = [int(value) for value in handle.readline().split()[1:]]
    except (OSError, ValueError):
        return None
    if len(fields) < 4:
        return None
    idle = fields[3] + (fields[4] if len(fields) > 4 else 0)
    return idle, sum(fields)


def cpu_load_percent(previous: tuple[int, int], current: tuple[int, int]) -> int:
    """CPU load between two (idle, total) readings, in percent."""
    total = current[1] - previous[1]
    if total <= 0:
        return 0
    idle = current[0] - previous[0]
    return max(0, min(100, round(100 * (1 - idle / total))))


def read_memory_mib(path: str = "/proc/meminfo") -> tuple[int, int] | None:
    """(used, total) RAM in MiB from /proc/meminfo, or None when unreadable."""
    values: dict[str, int] = {}
    try:
        with open(path, encoding="ascii") as handle:
            for line in handle:
                name, _, rest = line.partition(":")
                if name in ("MemTotal", "MemAvailable"):
                    values[name] = int(rest.split()[0]) // 1024
    except (OSError, ValueError, IndexError):
        return None
    if "MemTotal" not in values or "MemAvailable" not in values:
        return None
    return values["MemTotal"] - values["MemAvailable"], values["MemTotal"]


def read_uptime_ms(path: str = "/proc/uptime") -> int | None:
    """Time since the SBC booted, in milliseconds, or None when unreadable."""
    try:
        with open(path, encoding="ascii") as handle:
            return int(float(handle.read().split()[0]) * 1000)
    except (OSError, ValueError, IndexError):
        return None


def read_serial_number(path: str = "/proc/cpuinfo") -> str:
    """Serial number of the board from /proc/cpuinfo, or an empty string."""
    try:
        with open(path, encoding="ascii", errors="replace") as handle:
            for line in handle:
                name, _, value = line.partition(":")
                if name.strip() == "Serial":
                    return value.strip()
    except OSError:
        pass
    return ""


def _text_field(text: str, size: int) -> bytes:
    """The text as the char array of a MAVLink field, cut to leave room for the closing zero."""
    return text.encode("utf-8", errors="replace")[: size - 1]


class BeSwarmSbc:
    """The SBC side of the link to the ground station (MAVLink component 191 over UDP)."""

    def __init__(
        self,
        gcs_address: str,
        sysid: int,
        version: str,
        *,
        hostname: str | None = None,
        serial: str | None = None,
        port: int = DEFAULT_GCS_PORT,
    ) -> None:
        self._gcs_address = gcs_address
        self._sysid = sysid
        self._version = version
        self._hostname = hostname if hostname is not None else socket.gethostname()
        self._serial = serial if serial is not None else read_serial_number()
        self._port = port
        self._state = "idle"
        self._state_lock = threading.Lock()
        self._send_lock = threading.Lock()
        self._script_lock = threading.Lock()
        self._script_thread: threading.Thread | None = None
        self._start: Callable[[], bool] | None = None
        self._stop: Callable[[], bool] | None = None
        self._restart: Callable[[], bool] | None = None
        self._connection: Any = None
        self._thread: threading.Thread | None = None
        self._stop_event = threading.Event()
        self._cpu_times = read_cpu_times()
        self._cpu_load = _UINT8_INVALID

    def set_state(self, state: str) -> None:
        """State of the script: "idle", "running" or "error"; it goes out with the next heartbeat."""
        state_to_mav_state(state)
        with self._state_lock:
            self._state = state

    def send_text(self, text: str, severity: int = 6) -> None:
        """Send a status text (the ground station shows it as the last message of the SBC)."""
        if self._connection is None:
            raise RuntimeError("the SBC link is not started")
        with self._send_lock:
            self._connection.mav.statustext_send(severity, _text_field(text, 50))

    def on_commands(
        self, start: Callable[[], bool], stop: Callable[[], bool], restart: Callable[[], bool]
    ) -> None:
        """Callbacks for MAV_CMD_USER_1 (start), USER_2 (stop) and USER_3 (restart); each returns success."""
        self._start, self._stop, self._restart = start, stop, restart

    def start(self) -> None:
        """Open the link and run the heartbeat, status and command loop in a background thread."""
        if self._thread is not None:
            return
        from pymavlink import mavutil  # type: ignore[import-not-found]

        self._connection = mavutil.mavlink_connection(
            f"udpout:{self._gcs_address}:{self._port}",
            source_system=self._sysid,
            source_component=MAV_COMP_ID_ONBOARD_COMPUTER,
        )
        self._stop_event.clear()
        self._thread = threading.Thread(target=self._run, name="beswarm-sbc", daemon=True)
        self._thread.start()

    def stop(self) -> None:
        """Stop the background thread and close the link."""
        self._stop_event.set()
        if self._thread is not None:
            self._thread.join(timeout=5)
            self._thread = None
        if self._connection is not None:
            self._connection.close()
            self._connection = None

    def _run(self) -> None:
        next_heartbeat = next_status = next_info = 0.0
        while not self._stop_event.is_set():
            now = time.monotonic()
            try:
                if now >= next_heartbeat:
                    self._send_heartbeat()
                    next_heartbeat = now + HEARTBEAT_PERIOD_S
                if now >= next_status:
                    self._send_status()
                    next_status = now + STATUS_PERIOD_S
                if now >= next_info:
                    self._send_info()
                    next_info = now + INFO_PERIOD_S
                message = self._connection.recv_match(
                    type="COMMAND_LONG", blocking=True, timeout=0.1
                )
                if message is not None:
                    self._handle_command_long(message)
            except OSError as error:
                log.warning("SBC link error: %s", error)
                self._stop_event.wait(HEARTBEAT_PERIOD_S)

    def _send_heartbeat(self) -> None:
        with self._state_lock:
            state = self._state
        with self._send_lock:
            self._connection.mav.heartbeat_send(
                MAV_TYPE_ONBOARD_CONTROLLER, MAV_AUTOPILOT_INVALID, 0, 0, state_to_mav_state(state)
            )

    def _send_status(self) -> None:
        times = read_cpu_times()
        if times is not None and self._cpu_times is not None:
            self._cpu_load = cpu_load_percent(self._cpu_times, times)
        self._cpu_times = times

        uptime = read_uptime_ms()
        temperature = read_cpu_temperature()
        memory = read_memory_mib()
        try:
            disk = shutil.disk_usage("/")
            disk_used, disk_total = disk.used // _BYTES_PER_MIB, disk.total // _BYTES_PER_MIB
        except OSError:
            disk_used = disk_total = _UINT32_INVALID

        cpu_cores = [self._cpu_load] + [_UINT8_INVALID] * 7
        temperature_core = [_INT8_INVALID if temperature is None else temperature] + [
            _INT8_INVALID
        ] * 7
        with self._send_lock:
            self._connection.mav.onboard_computer_status_send(
                time_usec=int(time.time() * 1_000_000),
                uptime=_UINT32_INVALID if uptime is None else uptime,
                type=0,
                cpu_cores=cpu_cores,
                cpu_combined=[_UINT8_INVALID] * 10,
                gpu_cores=[_UINT8_INVALID] * 4,
                gpu_combined=[_UINT8_INVALID] * 10,
                temperature_board=_INT8_INVALID,
                temperature_core=temperature_core,
                fan_speed=[_INT16_INVALID] * 4,
                ram_usage=_UINT32_INVALID if memory is None else memory[0],
                ram_total=_UINT32_INVALID if memory is None else memory[1],
                storage_type=[_UINT32_INVALID] * 4,
                storage_usage=[disk_used] + [_UINT32_INVALID] * 3,
                storage_total=[disk_total] + [_UINT32_INVALID] * 3,
                link_type=[_UINT32_INVALID] * 6,
                link_tx_rate=[_UINT32_INVALID] * 6,
                link_rx_rate=[_UINT32_INVALID] * 6,
                link_tx_max=[_UINT32_INVALID] * 6,
                link_rx_max=[_UINT32_INVALID] * 6,
            )

    def _send_info(self) -> None:
        with self._send_lock:
            self._connection.mav.component_information_basic_send(
                time_boot_ms=int(time.monotonic() * 1000) & 0xFFFFFFFF,
                capabilities=0,
                time_manufacture_s=0,
                vendor_name=b"",
                model_name=_text_field(self._hostname, 32),
                software_version=_text_field(self._version, 24),
                hardware_version=b"",
                serial_number=_text_field(self._serial, 32),
            )

    def _send_ack(self, message: Any, result: int) -> None:
        with self._send_lock:
            self._connection.mav.command_ack_send(
                message.command,
                result,
                0,
                0,
                message.get_srcSystem(),
                message.get_srcComponent(),
            )

    def _handle_command_long(self, message: Any) -> None:
        if message.target_system not in (0, self._sysid):
            return
        if message.command in _SCRIPT_COMMANDS and (
            message.target_component == MAV_COMP_ID_ONBOARD_COMPUTER
        ):
            self._start_script_command(message)
            return
        result = self.handle_command(
            message.command, message.target_component, message.param1, message.param3
        )
        if result is None:
            return
        self._send_ack(message, result)
        if result == MAV_RESULT_ACCEPTED and message.command == MAV_CMD_REQUEST_MESSAGE:
            self._send_info()

    def _start_script_command(self, message: Any) -> None:
        """Run start, stop or restart of the script away from the loop, so that the heartbeat keeps going.

        A callback that takes longer than the ground station waits for the heartbeat would make it report the
        SBC as lost. While one runs, the same command sent again is answered with IN_PROGRESS.
        """
        with self._script_lock:
            if self._script_thread is not None and self._script_thread.is_alive():
                busy = True
            else:
                busy = False
                self._script_thread = threading.Thread(
                    target=self._run_script_command,
                    args=(message,),
                    name="beswarm-sbc-command",
                    daemon=True,
                )
                self._script_thread.start()
        if busy:
            self._send_ack(message, MAV_RESULT_IN_PROGRESS)

    def _run_script_command(self, message: Any) -> None:
        try:
            result = self.handle_command(
                message.command, message.target_component, message.param1, message.param3
            )
            if result is not None:
                self._send_ack(message, result)
        except Exception:
            log.exception("Command %s failed", message.command)

    def handle_command(
        self, command: int, target_component: int, param1: float = 0.0, param3: float = 0.0
    ) -> int | None:
        """MAV_RESULT of a command, or None when the command is not for the SBC and gets no answer."""
        if command == MAV_CMD_REQUEST_MESSAGE:
            if target_component not in (0, MAV_COMP_ID_ONBOARD_COMPUTER):
                return None
            if int(param1) == MAVLINK_MSG_ID_COMPONENT_INFORMATION_BASIC:
                return MAV_RESULT_ACCEPTED
            return (
                MAV_RESULT_UNSUPPORTED if target_component == MAV_COMP_ID_ONBOARD_COMPUTER else None
            )

        if target_component != MAV_COMP_ID_ONBOARD_COMPUTER:
            return None

        callbacks = {
            MAV_CMD_USER_1: self._start,
            MAV_CMD_USER_2: self._stop,
            MAV_CMD_USER_3: self._restart,
        }
        if command in callbacks:
            return self._run_callback(callbacks[command])
        if command == MAV_CMD_PREFLIGHT_REBOOT_SHUTDOWN and int(param3) == 1:
            log.info("Rebooting the SBC")
            try:
                subprocess.Popen(["sudo", "reboot"])
            except OSError as error:
                log.error("Could not reboot: %s", error)
                return MAV_RESULT_FAILED
            return MAV_RESULT_ACCEPTED
        return MAV_RESULT_UNSUPPORTED

    @staticmethod
    def _run_callback(callback: Callable[[], bool] | None) -> int:
        if callback is None:
            return MAV_RESULT_FAILED
        try:
            return MAV_RESULT_ACCEPTED if callback() else MAV_RESULT_FAILED
        except Exception:
            log.exception("Command callback failed")
            return MAV_RESULT_FAILED


class _LogRequestHandler(http.server.SimpleHTTPRequestHandler):
    """Read-only file server: GET and HEAD only, limited to one folder, accesses go to the log."""

    def log_message(self, format: str, *args: Any) -> None:
        log.info("%s - %s", self.address_string(), format % args)


class _LogServer(http.server.ThreadingHTTPServer):
    # On Windows SO_REUSEADDR lets a second server take over a port that is in use
    allow_reuse_address = os.name != "nt"


class _LogServerThread(threading.Thread):
    def __init__(self, server: http.server.ThreadingHTTPServer) -> None:
        super().__init__(name="beswarm-sbc-logs", daemon=True)
        self.server = server

    def run(self) -> None:
        self.server.serve_forever()


def serve_logs(folder: str, port: int = DEFAULT_LOG_PORT) -> threading.Thread:
    """Serve the folder read-only over HTTP in a daemon thread; raises OSError when the port is busy.

    There is no password: anyone on the network can read the logs, so use an isolated network. The server of the
    returned thread is in its ``server`` attribute (``server.shutdown()`` ends it).
    """
    handler = functools.partial(_LogRequestHandler, directory=os.fspath(folder))
    server = _LogServer(("0.0.0.0", port), handler)
    thread = _LogServerThread(server)
    thread.start()
    return thread
