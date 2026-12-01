# BeSwarm SBC services

Two services make the Raspberry Pi on a drone (the SBC) visible to the BeSwarm Vehicle GS. They do not depend on each
other: the station downloads the logs even when the status service is stopped, and the other way round.

| Service | Script | What it does | Who starts the conversation | Transport |
| --- | --- | --- | --- | --- |
| `beswarm-sbc-status` | `beswarm_sbc_status.py` | State and health of the SBC; start, stop and restart of the drone's script; reboot of the SBC | The SBC sends to the station, which listens on UDP 14550 and answers the address of the first packet | MAVLink, component 191 on the drone's MAV_SYSID |
| `beswarm-sbc-logs` | `beswarm_sbc_logs.py` | Serves one folder read-only | The station, only when the operator downloads the fleet logs | HTTP on port 25000 |

## Fleet addresses

The last part of each SBC's IP is **100 + MAV_SYSID**: the SBC of MAV_SYSID 3 is `192.168.1.103`. The rule covers
MAV_SYSID 1 to 154.

- The station builds the log address with it. The BeSwarm Fleet settings hold the template, by default
  `http://192.168.1.{100+sysid}:25000/`. Change the network part there if the fleet uses another one; a drone can also
  have an address of its own.
- `install-status-service.sh` reads the MAV_SYSID from the SBC's own IP when `--sysid` is not given.

## Install on the SBC

Copy this folder to the SBC and run the installers there, with `sudo`:

```bash
scp -r deploy/beswarm/sbc pi@192.168.1.103:beswarm-sbc
ssh pi@192.168.1.103
cd beswarm-sbc
sudo ./install-status-service.sh --gcs 192.168.1.10 --unit drone-script.service --script-version 1.4.0
sudo ./install-logs-service.sh
```

`install-status-service.sh`:

| Option | Meaning |
| --- | --- |
| `--gcs <ip>` | IP of the ground station (required) |
| `--sysid <n>` | MAV_SYSID of the drone; by default the last number of the SBC's IP minus 100 |
| `--unit <name>` | systemd unit of the drone's script, which the station starts, stops and restarts |
| `--script-version <text>` | Version of that script, shown by the station |
| `--gcs-port <port>` | UDP port of the station (default 14550) |

`install-logs-service.sh`:

| Option | Meaning |
| --- | --- |
| `--user <name>` | User the service runs as (default: the user that called `sudo`) |
| `--dir <folder>` | Folder served to the station (default: `logs` in that user's home, created if missing) |
| `--port <port>` | TCP port (default 25000) |

The installers put the scripts in `/opt/beswarm`, the settings in `/etc/default/beswarm-sbc-status` and
`/etc/default/beswarm-sbc-logs`, and the units in `/etc/systemd/system`; then they enable and start the services.
Running an installer again updates the script and the settings. The status service needs `pymavlink`: the installer
makes a Python environment in `/opt/beswarm/venv` that reuses a `pymavlink` already installed on the SBC, or installs
it (the SBC needs internet that one time). The log service needs only Python.

The status service runs as root, because it starts and stops the script's unit and reboots the SBC. The log service
runs as the user given to the installer and cannot write to the folder it serves.

Check and follow them:

```bash
systemctl status beswarm-sbc-status beswarm-sbc-logs
journalctl -u beswarm-sbc-status -f
```

Remove them:

```bash
sudo systemctl disable --now beswarm-sbc-status beswarm-sbc-logs
sudo rm /etc/systemd/system/beswarm-sbc-status.service /etc/systemd/system/beswarm-sbc-logs.service
sudo rm /etc/default/beswarm-sbc-status /etc/default/beswarm-sbc-logs
sudo rm -r /opt/beswarm
sudo systemctl daemon-reload
```

## The status service

The SBC is MAVLink component **191**, `MAV_COMP_ID_ONBOARD_COMPUTER`, the standard id of a companion computer, with
the same MAV_SYSID as the drone. Both sides use the standard name: the constant `MAV_COMP_ID_ONBOARD_COMPUTER` in
`beswarm_sbc_status.py`, and the MAVLink enum of the same name in the station.

- Heartbeat every second. Its `system_status` carries the state of the script's unit: running (`active`) is ACTIVE,
  stopped is STANDBY and `failed` is CRITICAL; without `--unit` it is always STANDBY. The station shows the SBC as lost
  when no heartbeat arrives for 5 seconds.
- `ONBOARD_COMPUTER_STATUS` (uptime, CPU temperature and load, RAM, disk) every 2 seconds and
  `COMPONENT_INFORMATION_BASIC` (script version, host name, serial number) every 10 seconds. A value that cannot be
  read goes out as the MAVLink "invalid" value and shows as a dash.
- Commands to component 191: `MAV_CMD_USER_1`, `USER_2` and `USER_3` run `systemctl start`, `stop` and `restart` on
  the unit and answer ACCEPTED or FAILED (FAILED without `--unit`). `MAV_CMD_PREFLIGHT_REBOOT_SHUTDOWN` with
  `param3 = 1` answers ACCEPTED and reboots the SBC. `MAV_CMD_REQUEST_MESSAGE` for `COMPONENT_INFORMATION_BASIC` is
  answered at once. Any other command to component 191 answers UNSUPPORTED.
- Messages for other components are ignored without an answer: the station sends everything for the vehicle to the
  same address, including what belongs to the autopilot.

A script can also use the module instead of the service, with its own callbacks, `set_state()` and `send_text()`:

```python
import beswarm_sbc_status

sbc = beswarm_sbc_status.BeSwarmSbc("192.168.1.10", sysid=3, version="1.4.0")
sbc.on_commands(start=my_start, stop=my_stop, restart=my_restart)
sbc.start()
sbc.set_state("running")
```

Do not run both on one SBC: the station would see two senders as the same component.

## The log service

It answers `GET /` with the list of the folder, `GET /<file>` with a file and `HEAD` with `Last-Modified` and
`Content-Length`. It accepts no uploads or deletions, and anything outside the folder is a 404. Accesses go to the
service's log.

There is **no password**: anyone on the network can read the logs. Use an isolated network for the fleet.

## Record the .bin on the SBC during the flight

The services do not record the `.bin`. With a remote logger on the Raspberry Pi the autopilot log is already on the
SBC when the drone lands, and the station downloads it over HTTP.

1. On each drone set `LOG_BACKEND_TYPE = 3` (SD card + MAVLink). It can go in the fleet parameter profile.
2. On the Raspberry Pi run a recorder of the ArduPilot remote log protocol (`REMOTE_LOG_DATA_BLOCK` /
   `REMOTE_LOG_BLOCK_STATUS`) connected to the serial port of the autopilot, writing **straight into the folder of the
   log service** (no subfolders): `mavlink-router` with `Log=<folder>` in its `[General]` section, or the
   `dataflash_logger` module of MAVProxy. This was not tested in this project: check it against the ArduPilot and
   recorder versions you use.
3. Cost: the log takes part of the serial link between the autopilot and the Raspberry during the flight. At 921600
   baud there is usually bandwidth left, at 57600 there is not.
4. Result: when the drone lands the `.bin` is already on the SBC and the station downloads it over HTTP in seconds
   ("via SBC"). Without it the station downloads over MAVLink, which is slower (about 90 KB/s on a 921600 serial link).
