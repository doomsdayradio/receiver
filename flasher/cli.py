"""Kommandozeile: angeschlossenes Board finden und flashen."""

from __future__ import annotations

import argparse
import sys

from flasher.core import choose_port, firmware_version, flash_port, list_devices


def main(argv: list[str] | None = None) -> int:
    parser = argparse.ArgumentParser(
        description="Doomsday Radio auf ein per USB angeschlossenes YB-ESP32-S3-DAC flashen."
    )
    parser.add_argument("--port", help="Serieller Port (sonst das Board mit VID 303A)")
    parser.add_argument("--list", action="store_true", help="Ports anzeigen und beenden")
    args = parser.parse_args(argv)

    print(f"Doomsday Radio {firmware_version()}")
    try:
        devices = list_devices()
    except (OSError, RuntimeError, FileNotFoundError) as exc:
        print(f"Ports konnten nicht gelesen werden: {exc}", file=sys.stderr)
        return 1

    if args.list:
        if not devices:
            print("Keine seriellen Geräte gefunden.")
            return 0
        for device in devices:
            mark = "Board" if device["vid"] == "303A" else "anderer Port"
            ident = f"{device['vid']}:{device['pid']}" if device["vid"] else "unbekannt"
            print(f"  {device['port']:24} {ident:12} {mark}  {device['description']}")
        return 0

    if not devices:
        print("Keine seriellen Geräte gefunden.", file=sys.stderr)
        return 1

    try:
        port = choose_port(devices, args.port)
    except RuntimeError as exc:
        print(exc, file=sys.stderr)
        return 2

    print(f"Flashe auf {port} …")
    try:
        code = flash_port(port, print)
    except (OSError, RuntimeError, FileNotFoundError) as exc:
        print(f"Flashen fehlgeschlagen: {exc}", file=sys.stderr)
        return 1
    if code == 0:
        print("Fertig. Hotspot: DoomsdayRadio-Setup-<Nummer> (sonst http://192.168.4.1)")
    return code


if __name__ == "__main__":
    raise SystemExit(main())
