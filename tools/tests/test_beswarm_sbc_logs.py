"""Tests for deploy/beswarm/sbc/beswarm_sbc_logs.py."""

from __future__ import annotations

import urllib.error
import urllib.request
from typing import TYPE_CHECKING

import pytest

from ._helpers import load_script

if TYPE_CHECKING:
    from pathlib import Path
    from types import ModuleType


@pytest.fixture(scope="module")
def logs() -> ModuleType:
    return load_script("deploy/beswarm/sbc/beswarm_sbc_logs.py")


def test_serve_logs_is_read_only_and_limited_to_the_folder(
    logs: ModuleType, tmp_path: Path
) -> None:
    folder = tmp_path / "logs"
    folder.mkdir()
    (folder / "flight.bin").write_bytes(b"0123456789")
    (tmp_path / "secret.txt").write_text("secret")

    thread = logs.serve_logs(str(folder), 0)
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


def test_serve_logs_reports_a_busy_port(logs: ModuleType, tmp_path: Path) -> None:
    thread = logs.serve_logs(str(tmp_path), 0)
    try:
        port = thread.server.server_address[1]
        with pytest.raises(OSError):
            logs.serve_logs(str(tmp_path), port)
    finally:
        thread.server.shutdown()
        thread.server.server_close()


def test_parse_args_reads_the_environment(
    logs: ModuleType, tmp_path: Path, monkeypatch: pytest.MonkeyPatch
) -> None:
    monkeypatch.setenv("BESWARM_LOG_DIR", str(tmp_path))
    monkeypatch.delenv("BESWARM_LOG_PORT", raising=False)

    args = logs.parse_args([])
    assert (args.dir, args.port) == (str(tmp_path), 25000)

    args = logs.parse_args(["--port", "25001"])
    assert args.port == 25001


def test_parse_args_rejects_a_missing_folder(
    logs: ModuleType, tmp_path: Path, monkeypatch: pytest.MonkeyPatch
) -> None:
    monkeypatch.delenv("BESWARM_LOG_DIR", raising=False)
    with pytest.raises(SystemExit):
        logs.parse_args([])
    with pytest.raises(SystemExit):
        logs.parse_args(["--dir", str(tmp_path / "missing")])
