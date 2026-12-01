# BeSwarm SBC helper

`beswarm_sbc.py` makes the Raspberry Pi on a drone (the SBC) visible to the BeSwarm Vehicle GS. The SBC is MAVLink
component 191 (`MAV_COMP_ID_ONBOARD_COMPUTER`) with the same `MAV_SYSID` as the drone.

## Install

The module needs only the Python standard library and `pymavlink` (the module imports `pymavlink` when you call
`start()`, so the helpers also work without it):

```bash
python3 -m pip install pymavlink
```

`pymavlink` must be recent enough to know `ONBOARD_COMPUTER_STATUS` and `COMPONENT_INFORMATION_BASIC` (MAVLink common
dialect). Copy `beswarm_sbc.py` next to your script.

## Use in your script

```python
import beswarm_sbc

# Address of the ground station, the MAV_SYSID of the drone and the version of your script
sbc = beswarm_sbc.BeSwarmSbc("192.168.1.10", sysid=3, version="1.4.0")

# Each callback returns True on success
sbc.on_commands(start=my_start, stop=my_stop, restart=my_restart)

# Heartbeat, status and info go out from a background thread
sbc.start()

# Optional, see "Logs"
beswarm_sbc.serve_logs("/home/pi/logs", 25000)

# "idle", "running" or "error"
sbc.set_state("running")

# The last message shown by the station
sbc.send_text("calibration done")
```

The state goes out as the `system_status` of the heartbeat: `idle` is STANDBY, `running` is ACTIVE and `error` is
CRITICAL. The station shows the SBC as lost when no heartbeat arrives for 5 seconds.

## What the station shows

| Channel | Server (fixed port, waits) | Client (starts the conversation) | Transport |
| --- | --- | --- | --- |
| State and commands of the SBC | the station: the QGC UDP link on port 14550 | `BeSwarmSbc` on the SBC (`udpout`); the station answers the address of the first packet | MAVLink over UDP |
| Logs of the SBC | `serve_logs` on the SBC, port **25000** | `FleetLogDownloader` on the station, only when the operator asks | HTTP over TCP |

- Heartbeat every second, `ONBOARD_COMPUTER_STATUS` (uptime, CPU temperature and load, RAM, disk) every 2 seconds and
  `COMPONENT_INFORMATION_BASIC` (script version, host name, serial number) every 10 seconds. A value that cannot be
  read goes out as the MAVLink "invalid" value and shows as a dash.
- Commands to component 191: `MAV_CMD_USER_1`, `USER_2` and `USER_3` call the start, stop and restart callbacks and
  answer ACCEPTED or FAILED. `MAV_CMD_PREFLIGHT_REBOOT_SHUTDOWN` with `param3 = 1` answers ACCEPTED and runs
  `sudo reboot` (the user of the script needs passwordless `sudo` for it). `MAV_CMD_REQUEST_MESSAGE` for
  `COMPONENT_INFORMATION_BASIC` is answered at once. Any other command to component 191 answers UNSUPPORTED.
- Messages for other components are ignored without an answer: the station sends everything for the vehicle to the
  same address, including what belongs to the autopilot.

## Logs

`serve_logs(folder, port)` serves one folder read-only over HTTP in a daemon thread (`GET /` lists the folder,
`GET /<file>` returns a file, `HEAD` returns `Last-Modified` and `Content-Length`). It accepts no uploads or deletions,
and anything outside the folder is a 404. Accesses go to the `beswarm_sbc` logger, not the screen. If the port is
busy it raises `OSError` with the message of the system.

There is **no password**: anyone on the network can read the logs. Use an isolated network for the fleet.

The station builds the address from the template in the BeSwarm Fleet settings (`http://{hostname}.local:25000/` by
default), where `{hostname}` is the host name the SBC reports and `{sysid}` is the `MAV_SYSID`. It can be overridden for
each drone.

## Gravar o .bin no SBC durante o voo

The module does not record the `.bin`. With a remote logger on the Raspberry Pi the autopilot log is already on the SBC
when the drone lands, and the station downloads it over HTTP.

1. On each drone set `LOG_BACKEND_TYPE = 3` (SD card + MAVLink). It can go in the fleet parameter profile.
2. On the Raspberry Pi run a recorder of the ArduPilot remote log protocol (`REMOTE_LOG_DATA_BLOCK` /
   `REMOTE_LOG_BLOCK_STATUS`) connected to the serial port of the autopilot, writing **straight into the folder served
   on port 25000** (no subfolders): `mavlink-router` with `Log=<folder>` in its `[General]` section, or the
   `dataflash_logger` module of MAVProxy. This was not tested in this project: check it against the ArduPilot and
   recorder versions you use.
3. Cost: the log takes part of the serial link between the autopilot and the Raspberry during the flight. At 921600
   baud there is usually bandwidth left, at 57600 there is not.
4. Result: when the drone lands the `.bin` is already on the SBC and the station downloads it over HTTP in seconds
   ("via SBC"). Without it the station downloads over MAVLink, which is slower (about 90 KB/s on a 921600 serial link).
