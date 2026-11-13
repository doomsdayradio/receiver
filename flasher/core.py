"""Board erkennen und per PlatformIO flashen."""

from __future__ import annotations

import os
import re
import shutil
import subprocess
import sys
import threading
import time
from pathlib import Path

# Natives USB des ESP32-S3 (USB-Serial/JTAG). Der CH343-UART am gleichen Board
# ist nicht der Upload-Port.
ESPRESSIF_VID = "303A"

PORT_RE = re.compile(r"^(COM\d+|/dev/tty\w+|/dev/cu\.\S+)$", re.IGNORECASE)
VID_RE = re.compile(r"VID:PID=([0-9A-Fa-f]{4}):([0-9A-Fa-f]{4})")
SER_RE = re.compile(r"SER=([0-9A-Fa-f:]+)")
FW_RE = re.compile(r'#define\s+FW_VERSION\s+"([^"]+)"')


def project_root() -> Path:
    return Path(__file__).resolve().parents[1]


def firmware_version(root: Path | None = None) -> str:
    text = (root or project_root()).joinpath("include", "config.h").read_text(encoding="utf-8")
    match = FW_RE.search(text)
    return match.group(1) if match else "unbekannt"


def pio_env() -> dict[str, str]:
    """Umgebung für pio. Unter Windows die kurze Toolchain nutzen, falls vorhanden."""
    env = os.environ.copy()
    if sys.platform == "win32" and not env.get("PLATFORMIO_CORE_DIR"):
        short = Path(r"C:\p")
        if (short / "penv").is_dir() or (short / "packages").is_dir():
            env["PLATFORMIO_CORE_DIR"] = str(short)
    return env


def pio_bin() -> str:
    found = shutil.which("pio")
    if not found:
        raise FileNotFoundError(
            "PlatformIO (pio) nicht im PATH. Installation: https://platformio.org/install/cli"
        )
    return found


def parse_device_list(text: str) -> list[dict[str, str]]:
    devices: list[dict[str, str]] = []
    current: dict[str, str] | None = None
    for raw in text.splitlines():
        line = raw.strip()
        if not line or set(line) <= {"-"}:
            continue
        if PORT_RE.match(line):
            if current:
                devices.append(current)
            current = {"port": line, "vid": "", "pid": "", "serial": "", "description": ""}
            continue
        if current is None:
            continue
        vid = VID_RE.search(line)
        if vid:
            current["vid"] = vid.group(1).upper()
            current["pid"] = vid.group(2).upper()
        serial = SER_RE.search(line)
        if serial:
            current["serial"] = serial.group(1)
        if line.lower().startswith("description:"):
            current["description"] = line.split(":", 1)[1].strip()
    if current:
        devices.append(current)
    return devices


def is_target_board(device: dict[str, str]) -> bool:
    return device.get("vid", "").upper() == ESPRESSIF_VID


def choose_port(devices: list[dict[str, str]], requested: str | None = None) -> str:
    if requested:
        known = {d["port"].lower(): d["port"] for d in devices}
        if requested.lower() not in known:
            ports = ", ".join(d["port"] for d in devices) or "keine"
            raise RuntimeError(f"Port {requested} nicht gefunden. Sichtbar: {ports}")
        return known[requested.lower()]

    boards = [d for d in devices if is_target_board(d)]
    if len(boards) == 1:
        return boards[0]["port"]
    if len(boards) > 1:
        ports = ", ".join(d["port"] for d in boards)
        raise RuntimeError(f"Mehrere ESP32 gefunden ({ports}). Port mit --port angeben.")
    others = ", ".join(d["port"] for d in devices) or "keine"
    raise RuntimeError(
        "Kein YB-ESP32-S3-DAC am USB erkannt (erwartet VID 303A). "
        f"Andere Ports: {others}"
    )


class DeviceCache:
    def __init__(self, ttl_s: float = 8.0) -> None:
        self.ttl_s = ttl_s
        self._lock = threading.Lock()
        self._at = 0.0
        self._devices: list[dict[str, str]] = []
        self._error = ""

    def get(self, force: bool = False) -> tuple[list[dict[str, str]], str]:
        with self._lock:
            fresh = (time.monotonic() - self._at) < self.ttl_s
            if fresh and not force:
                return list(self._devices), self._error
            try:
                self._devices = list_devices()
                self._error = ""
            except (OSError, subprocess.CalledProcessError, FileNotFoundError) as exc:
                self._devices = []
                self._error = str(exc)
            self._at = time.monotonic()
            return list(self._devices), self._error


def list_devices() -> list[dict[str, str]]:
    result = subprocess.run(
        [pio_bin(), "device", "list"],
        cwd=project_root(),
        env=pio_env(),
        capture_output=True,
        text=True,
        encoding="utf-8",
        errors="replace",
        check=False,
    )
    if result.returncode != 0:
        detail = (result.stderr or result.stdout or "").strip()
        raise RuntimeError(detail or f"pio device list endete mit Code {result.returncode}")
    return parse_device_list(result.stdout)


def flash_port(port: str, on_line) -> int:
    """Baut die Firmware und flasht sie. on_line erhält jede Ausgabezeile."""
    cmd = [pio_bin(), "run", "-e", "usb", "-t", "upload", "--upload-port", port]
    on_line("$ " + " ".join(cmd))
    proc = subprocess.Popen(
        cmd,
        cwd=project_root(),
        env=pio_env(),
        stdout=subprocess.PIPE,
        stderr=subprocess.STDOUT,
        text=True,
        encoding="utf-8",
        errors="replace",
        bufsize=1,
    )
    assert proc.stdout is not None
    try:
        for line in proc.stdout:
            on_line(line.rstrip("\r\n"))
    finally:
        code = proc.wait()
    on_line(f"Beendet mit Code {code}")
    return code


class FlashSession:
    """Ein Flash-Lauf, Log für die Web-Oberfläche."""

    def __init__(self) -> None:
        self._lock = threading.Lock()
        self._lines: list[str] = []
        self._running = False
        self._exit: int | None = None
        self._port = ""
        self._proc: subprocess.Popen | None = None

    def snapshot(self, start: int = 0) -> dict:
        with self._lock:
            chunk = self._lines[start:]
            return {
                "lines": chunk,
                "next": start + len(chunk),
                "flashing": self._running,
                "exitCode": self._exit,
                "port": self._port,
            }

    @property
    def running(self) -> bool:
        with self._lock:
            return self._running

    def start(self, port: str) -> None:
        with self._lock:
            if self._running:
                raise RuntimeError("Es läuft bereits ein Flash-Vorgang.")
            self._lines = []
            self._running = True
            self._exit = None
            self._port = port
            thread = threading.Thread(target=self._run, args=(port,), daemon=True)
            thread.start()

    def stop(self) -> None:
        with self._lock:
            proc = self._proc
        if proc and proc.poll() is None:
            proc.terminate()

    def _append(self, line: str) -> None:
        with self._lock:
            self._lines.append(line)
            if len(self._lines) > 4000:
                self._lines = self._lines[-3000:]

    def _run(self, port: str) -> None:
        code = 1
        try:
            code = self._flash(port)
        except Exception as exc:
            self._append(f"Fehler: {exc}")
            code = 1
        with self._lock:
            self._running = False
            self._exit = code
            self._proc = None

    def _flash(self, port: str) -> int:
        cmd = [pio_bin(), "run", "-e", "usb", "-t", "upload", "--upload-port", port]
        self._append("$ " + " ".join(cmd))
        proc = subprocess.Popen(
            cmd,
            cwd=project_root(),
            env=pio_env(),
            stdout=subprocess.PIPE,
            stderr=subprocess.STDOUT,
            text=True,
            encoding="utf-8",
            errors="replace",
            bufsize=1,
        )
        with self._lock:
            self._proc = proc
        assert proc.stdout is not None
        try:
            for line in proc.stdout:
                self._append(line.rstrip("\r\n"))
        finally:
            code = proc.wait()
        self._append(f"Beendet mit Code {code}")
        return code
