"""Lokale Web-Oberfläche zum Flashen des angeschlossenen Boards."""

from __future__ import annotations

import argparse
import json
import mimetypes
import sys
import threading
import webbrowser
from http.server import BaseHTTPRequestHandler, ThreadingHTTPServer
from pathlib import Path
from urllib.parse import parse_qs, urlparse

_ROOT = Path(__file__).resolve().parents[1]
if str(_ROOT) not in sys.path:
    sys.path.insert(0, str(_ROOT))

from flasher.core import DeviceCache, FlashSession, choose_port, firmware_version, is_target_board
from flasher.guides import guide_html, write_static_guides

STATIC = Path(__file__).resolve().parent / "static"
devices = DeviceCache()
session = FlashSession()


class Handler(BaseHTTPRequestHandler):
    server_version = "DoomsdayFlasher/1.0"

    def log_message(self, fmt: str, *args) -> None:
        if str(args[0]).startswith("GET /api/"):
            return
        super().log_message(fmt, *args)

    def do_GET(self) -> None:
        path = urlparse(self.path).path
        if path == "/api/status":
            self._status()
            return
        if path == "/api/log":
            self._log()
            return
        if path == "/api/guide":
            self._guide()
            return
        if path == "/":
            self._file(STATIC / "index.html")
            return
        rel = path.lstrip("/")
        target = (STATIC / rel).resolve()
        if STATIC.resolve() not in target.parents and target != STATIC.resolve():
            self._json(404, {"error": "nicht gefunden"})
            return
        if target.is_file():
            self._file(target)
            return
        self._json(404, {"error": "nicht gefunden"})

    def do_POST(self) -> None:
        path = urlparse(self.path).path
        if path != "/api/flash":
            self._json(404, {"error": "nicht gefunden"})
            return
        length = int(self.headers.get("Content-Length", "0") or "0")
        if length > 4096:
            self._json(400, {"error": "Anfrage zu groß"})
            return
        raw = self.rfile.read(length) if length else b"{}"
        try:
            body = json.loads(raw.decode("utf-8") or "{}")
        except json.JSONDecodeError:
            self._json(400, {"error": "ungültiges JSON"})
            return
        requested = body.get("port") or None
        found, error = devices.get(force=True)
        if error and not found:
            self._json(503, {"error": error})
            return
        try:
            port = choose_port(found, requested)
        except RuntimeError as exc:
            self._json(409, {"error": str(exc)})
            return
        try:
            session.start(port)
        except RuntimeError as exc:
            self._json(409, {"error": str(exc)})
            return
        self._json(202, {"port": port})

    def _status(self) -> None:
        found, error = devices.get()
        snap = session.snapshot(0)
        self._json(
            200,
            {
                "version": firmware_version(),
                "error": error,
                "devices": [
                    {**d, "target": is_target_board(d)} for d in found
                ],
                "flashing": snap["flashing"],
                "exitCode": snap["exitCode"],
                "port": snap["port"],
            },
        )

    def _guide(self) -> None:
        query = parse_qs(urlparse(self.path).query)
        guide_id = query.get("id", ["web"])[0]
        try:
            html = guide_html(guide_id)
        except KeyError:
            self._json(404, {"error": "unbekannte Anleitung"})
            return
        self._json(200, {"html": html})

    def _log(self) -> None:
        query = parse_qs(urlparse(self.path).query)
        try:
            start = int(query.get("from", ["0"])[0])
        except ValueError:
            start = 0
        if start < 0:
            start = 0
        self._json(200, session.snapshot(start))

    def _json(self, code: int, payload: dict) -> None:
        data = json.dumps(payload, ensure_ascii=False).encode("utf-8")
        self.send_response(code)
        self.send_header("Content-Type", "application/json; charset=utf-8")
        self.send_header("Content-Length", str(len(data)))
        self.send_header("Cache-Control", "no-store")
        self.end_headers()
        self.wfile.write(data)

    def _file(self, path: Path) -> None:
        data = path.read_bytes()
        mime = mimetypes.guess_type(path.name)[0] or "application/octet-stream"
        if mime.startswith("text/") or mime in {"application/javascript", "application/json"}:
            mime += "; charset=utf-8"
        self.send_response(200)
        self.send_header("Content-Type", mime)
        self.send_header("Content-Length", str(len(data)))
        self.send_header("Cache-Control", "no-store")
        self.end_headers()
        self.wfile.write(data)


def main(argv: list[str] | None = None) -> int:
    parser = argparse.ArgumentParser(description="Web-Flasher für Doomsday Radio starten.")
    parser.add_argument("--host", default="127.0.0.1")
    parser.add_argument("--port", type=int, default=8765)
    parser.add_argument("--no-browser", action="store_true")
    args = parser.parse_args(argv)
    write_static_guides()

    httpd = ThreadingHTTPServer((args.host, args.port), Handler)
    url = f"http://{args.host}:{args.port}/"
    print(f"Doomsday Radio Flasher: {url}", flush=True)
    print("Beenden mit Strg+C", flush=True)
    if not args.no_browser:
        threading.Timer(0.4, lambda: webbrowser.open(url)).start()
    try:
        httpd.serve_forever()
    except KeyboardInterrupt:
        print("\nStoppe …")
        session.stop()
    finally:
        httpd.server_close()
    return 0


if __name__ == "__main__":
    raise SystemExit(main())
