#!/usr/bin/env bash
# Installs beswarm_sbc_logs.py on the drone's SBC as the systemd service beswarm-sbc-logs.
# Run it on the SBC with sudo, from the folder that has the two files; see README.md.
set -euo pipefail

SERVICE=beswarm-sbc-logs
PREFIX=/opt/beswarm
CONFIG=/etc/default/$SERVICE
UNIT_FILE=/etc/systemd/system/$SERVICE.service
HERE=$(cd "$(dirname "${BASH_SOURCE[0]}")" && pwd)

usage() {
    cat <<'EOF'
Usage: sudo ./install-logs-service.sh [--user <name>] [--dir <folder>] [--port <port>]

  --user  user the service runs as (default: the user that called sudo)
  --dir   folder served read-only to the station (default: the logs folder in that user's home)
  --port  TCP port (default 25000; the station uses http://<IP of the SBC>:25000/)
EOF
}

die() {
    echo "install-logs-service: $*" >&2
    exit 1
}

step() {
    echo "==> $*"
}

RUN_AS="${SUDO_USER:-}"
DIR=""
PORT=25000

while (($# > 0)); do
    case "$1" in
        --user)
            RUN_AS="${2:?--user needs a value}"
            shift 2
            ;;
        --dir)
            DIR="${2:?--dir needs a value}"
            shift 2
            ;;
        --port)
            PORT="${2:?--port needs a value}"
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
if [[ -z "$RUN_AS" || "$RUN_AS" == "root" ]]; then
    die "pass --user with the user that owns the logs (the service does not run as root)"
fi
id "$RUN_AS" >/dev/null 2>&1 || die "the user $RUN_AS does not exist"
if ! [[ "$PORT" =~ ^[0-9]+$ ]] || ((PORT < 1024 || PORT > 65535)); then
    die "--port must be 1024 to 65535 (the service does not run as root)"
fi
if [[ -z "$DIR" ]]; then
    DIR="$(getent passwd "$RUN_AS" | cut -d: -f6)/logs"
fi
[[ "$DIR" == /* ]] || die "--dir must be an absolute path: $DIR"
[[ "$DIR" != *[[:space:]]* ]] || die "--dir cannot have spaces: $DIR"

PYTHON=$(command -v python3) || die "python3 is missing: sudo apt install python3"

if [[ ! -d "$DIR" ]]; then
    step "Creating $DIR"
    install -d -m 755 -o "$RUN_AS" -g "$(id -gn "$RUN_AS")" "$DIR"
fi

step "Installing $PREFIX/beswarm_sbc_logs.py"
install -d -m 755 "$PREFIX"
install -m 644 "$HERE/beswarm_sbc_logs.py" "$PREFIX/beswarm_sbc_logs.py"

step "Writing $CONFIG"
cat >"$CONFIG" <<EOF
# Settings of $SERVICE, written by install-logs-service.sh.
# After a change: sudo systemctl restart $SERVICE
BESWARM_LOG_DIR=$DIR
BESWARM_LOG_PORT=$PORT
EOF

step "Writing $UNIT_FILE"
cat >"$UNIT_FILE" <<EOF
[Unit]
Description=BeSwarm SBC logs for the ground station (read-only HTTP on port $PORT)
Wants=network-online.target
After=network-online.target

[Service]
User=$RUN_AS
EnvironmentFile=$CONFIG
ExecStart=$PYTHON $PREFIX/beswarm_sbc_logs.py
Restart=always
RestartSec=2
NoNewPrivileges=yes
ProtectSystem=full

[Install]
WantedBy=multi-user.target
EOF

step "Starting $SERVICE"
systemctl daemon-reload
systemctl enable "$SERVICE"
systemctl restart "$SERVICE"
systemctl --no-pager --lines=0 status "$SERVICE" || true
echo "Done. Serving $DIR on port $PORT. Its log: journalctl -u $SERVICE -f"
