#!/usr/bin/env bash
# Installs beswarm_sbc_status.py on the drone's SBC as the systemd service beswarm-sbc-status.
# Run it on the SBC with sudo, from the folder that has the two files; see README.md.
set -euo pipefail

SERVICE=beswarm-sbc-status
PREFIX=/opt/beswarm
CONFIG=/etc/default/$SERVICE
UNIT_FILE=/etc/systemd/system/$SERVICE.service
HERE=$(cd "$(dirname "${BASH_SOURCE[0]}")" && pwd)

usage() {
    cat <<'EOF'
Usage: sudo ./install-status-service.sh --gcs <ip> [--sysid <n>] [--unit <name>] [--script-version <text>]
                                        [--gcs-port <port>]

  --gcs             IP of the ground station, which listens on UDP 14550
  --sysid           MAV_SYSID of the drone; by default the last number of this SBC's IP minus 100
  --unit            systemd unit of the drone's script, which the station starts, stops and restarts
  --script-version  version of that script, shown by the station
  --gcs-port        UDP port of the ground station (default 14550)
EOF
}

die() {
    echo "install-status-service: $*" >&2
    exit 1
}

step() {
    echo "==> $*"
}

GCS=""
SYSID=""
UNIT=""
SCRIPT_VERSION=""
GCS_PORT=14550

while (($# > 0)); do
    case "$1" in
        --gcs)
            GCS="${2:?--gcs needs a value}"
            shift 2
            ;;
        --sysid)
            SYSID="${2:?--sysid needs a value}"
            shift 2
            ;;
        --unit)
            UNIT="${2:?--unit needs a value}"
            shift 2
            ;;
        --script-version)
            SCRIPT_VERSION="${2:?--script-version needs a value}"
            shift 2
            ;;
        --gcs-port)
            GCS_PORT="${2:?--gcs-port needs a value}"
            shift 2
            ;;
        -h | --help)
            usage
            exit 0
            ;;
        *)
            usage >&2
            die "unknown option: $1"
            ;;
    esac
done

((EUID == 0)) || die "run it with sudo"
[[ -n "$GCS" ]] || {
    usage >&2
    die "--gcs is required"
}
[[ "$GCS" =~ ^[0-9]{1,3}(\.[0-9]{1,3}){3}$ ]] || die "--gcs must be an IPv4 address: $GCS"
if ! [[ "$GCS_PORT" =~ ^[0-9]+$ ]] || ((GCS_PORT < 1 || GCS_PORT > 65535)); then
    die "--gcs-port must be 1 to 65535"
fi
[[ "$UNIT" =~ ^[A-Za-z0-9@._:-]*$ ]] || die "--unit has characters a systemd unit name cannot have: $UNIT"
[[ "$SCRIPT_VERSION" =~ ^[A-Za-z0-9._+-]*$ ]] || die "--script-version may only have letters, digits and ._+-"

# IPs of the fleet follow 100 + MAV_SYSID (MAV_SYSID 3 is x.x.x.103)
if [[ -z "$SYSID" ]]; then
    own_ip=$(ip -4 route get "$GCS" 2>/dev/null | sed -n 's/.* src \([0-9.]*\).*/\1/p')
    [[ -n "$own_ip" ]] || die "no route to $GCS; pass --sysid"
    SYSID=$((${own_ip##*.} - 100))
    ((SYSID >= 1)) || die "the IP $own_ip does not follow 100 + MAV_SYSID; pass --sysid"
    echo "MAV_SYSID $SYSID, from this SBC's IP $own_ip (100 + MAV_SYSID)"
fi
if ! [[ "$SYSID" =~ ^[0-9]+$ ]] || ((SYSID < 1 || SYSID > 255)); then
    die "--sysid must be 1 to 255: $SYSID"
fi

if [[ -n "$UNIT" ]] && ! systemctl cat "$UNIT" >/dev/null 2>&1; then
    echo "Warning: the unit $UNIT does not exist yet; the station shows the script as stopped until it does"
fi

command -v python3 >/dev/null || die "python3 is missing: sudo apt install python3"

step "Python environment in $PREFIX/venv"
install -d -m 755 "$PREFIX"
if [[ ! -x "$PREFIX/venv/bin/python" ]]; then
    # --system-site-packages reuses a pymavlink that is already installed on the SBC
    python3 -m venv --system-site-packages "$PREFIX/venv" || die "python3 -m venv failed: sudo apt install python3-venv"
fi
if ! "$PREFIX/venv/bin/python" -c "import pymavlink" 2>/dev/null; then
    step "Installing pymavlink (needs internet once)"
    "$PREFIX/venv/bin/python" -m pip install --quiet pymavlink || die "could not install pymavlink"
fi

step "Installing $PREFIX/beswarm_sbc_status.py"
install -m 644 "$HERE/beswarm_sbc_status.py" "$PREFIX/beswarm_sbc_status.py"

step "Writing $CONFIG"
cat >"$CONFIG" <<EOF
# Settings of $SERVICE, written by install-status-service.sh.
# After a change: sudo systemctl restart $SERVICE
BESWARM_GCS_ADDRESS=$GCS
BESWARM_GCS_PORT=$GCS_PORT
BESWARM_SYSID=$SYSID
BESWARM_UNIT=$UNIT
BESWARM_SCRIPT_VERSION=$SCRIPT_VERSION
EOF

step "Writing $UNIT_FILE"
# Runs as root: it starts and stops the script's unit and reboots the SBC when the station asks
cat >"$UNIT_FILE" <<EOF
[Unit]
Description=BeSwarm SBC status for the ground station (MAVLink component 191)
Wants=network-online.target
After=network-online.target

[Service]
EnvironmentFile=$CONFIG
ExecStart=$PREFIX/venv/bin/python $PREFIX/beswarm_sbc_status.py
Restart=always
RestartSec=2

[Install]
WantedBy=multi-user.target
EOF

step "Starting $SERVICE"
systemctl daemon-reload
systemctl enable "$SERVICE"
systemctl restart "$SERVICE"
systemctl --no-pager --lines=0 status "$SERVICE" || true
echo "Done. Its log: journalctl -u $SERVICE -f"
