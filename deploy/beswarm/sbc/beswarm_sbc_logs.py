"""Log service of the onboard SBC: serves one folder read-only over HTTP to the BeSwarm Vehicle GS.

The station downloads the files of a flight from http://<IP of the SBC>:25000/ when the operator asks for the fleet
logs. Only the Python standard library is needed. Run as a service, see install-logs-service.sh.
"""

from __future__ import annotations

import argparse
import functools
import http.server
import logging
import os
import threading
from typing import TYPE_CHECKING, Any

if TYPE_CHECKING:
    from collections.abc import Sequence

log = logging.getLogger("beswarm_sbc_logs")

DEFAULT_LOG_PORT = 25000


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


def parse_args(argv: Sequence[str] | None = None) -> argparse.Namespace:
    """Options of the service; each one falls back to its BESWARM_* environment variable."""
    env = os.environ
    parser = argparse.ArgumentParser(description="BeSwarm SBC log service (read-only HTTP)")
    parser.add_argument(
        "--dir",
        default=env.get("BESWARM_LOG_DIR") or None,
        help="folder served read-only (BESWARM_LOG_DIR)",
    )
    parser.add_argument(
        "--port",
        type=int,
        default=env.get("BESWARM_LOG_PORT") or str(DEFAULT_LOG_PORT),
        help="TCP port (BESWARM_LOG_PORT, default 25000)",
    )
    args = parser.parse_args(argv)
    if not args.dir:
        parser.error("--dir (or BESWARM_LOG_DIR) is required")
    if not os.path.isdir(args.dir):
        parser.error(f"the folder {args.dir} does not exist")
    return args


def main(argv: Sequence[str] | None = None) -> int:
    logging.basicConfig(level=logging.INFO, format="%(levelname)s %(name)s: %(message)s")
    args = parse_args(argv)
    thread = serve_logs(args.dir, args.port)
    log.info("Serving %s read-only on port %d", args.dir, args.port)
    thread.join()
    return 0


if __name__ == "__main__":
    raise SystemExit(main())
