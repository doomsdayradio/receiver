# Build-Guide (macOS)

Kurzanleitung zum Bauen und Flashen der Doomsday-Radio-Firmware unter macOS für das Board **YB-ESP32-S3-DAC** (N16R8).

Allgemeine Produkt- und Einrichtungsinfos stehen in der [README](../README.md). Windows: [BUILD-WINDOWS.md](BUILD-WINDOWS.md). Linux: [BUILD-LINUX.md](BUILD-LINUX.md). Skript: [BUILD-SCRIPT.md](BUILD-SCRIPT.md). Web-Flasher: [BUILD-WEB.md](BUILD-WEB.md).

## Voraussetzungen

- [PlatformIO Core](https://platformio.org/install/cli)
- Python 3.x (mit Xcode Command Line Tools bzw. python.org / Homebrew)
- Board per USB-C
- Stromversorgung ausreichend (5 V / 1 A)

**Kein Extra-Treiber** für das native Espressif-USB nötig (USB-Serial/JTAG). Das gilt für den Upload-Port dieses Boards.

PlatformIO installieren:

```bash
curl -fsSL -o get-platformio.py https://raw.githubusercontent.com/platformio/platformio-core-installer/master/get-platformio.py
python3 get-platformio.py
```

Danach `pio` bzw. `~/.platformio/penv/bin/pio` im `PATH` haben (Installer weist darauf hin).

Unter macOS gibt es **kein** Windows-Pfadlängenproblem; `~/.platformio` reicht.

## Board finden

```bash
pio device list
# oder
ls /dev/cu.usbmodem* /dev/cu.usbserial* /dev/cu.wchusbserial* 2>/dev/null
```

Typisches Bild bei diesem Board:

| Gerät | Hinweis |
|-------|---------|
| `/dev/cu.usbmodem…` | Espressif native USB (VID `303A`, PID `1001`) — **Upload-Port** |
| `/dev/cu.wchusbserial…` / `cu.usbserial…` | CH340/CH343, oft zweiter UART; für den Upload meist nicht nötig |

Für den Upload immer den **`cu.*`-Knoten** nutzen (nicht `tty.*`): `cu` blockiert nicht und ist der übliche Port für esptool/PlatformIO.

## Bauen und flashen

Im Projektverzeichnis (`receiver`):

```bash
cd /pfad/zu/doomsday/receiver
pio run -t upload
```

Port explizit setzen, falls mehrere Geräte hängen:

```bash
pio run -t upload --upload-port /dev/cu.usbmodem14101
```

Den genauen Namen aus `pio device list` übernehmen.

- **Erster Lauf:** Toolchain-Download (mehrere GB) + Compile — oft mehrere Minuten bis ~10 Minuten, je nach Netz und CPU.
- **Weitere Läufe:** deutlich schneller.
- Das Board geht beim Flashen in der Regel selbst in den Download-Modus. Falls nicht: Taster **B** halten, **R** kurz drücken, **B** loslassen.

Erfolgreicher Upload endet mit:

```text
Hard resetting via RTS pin...
======================== [SUCCESS] ========================
```

Zielhardware (laut `platformio.ini` / Board-Profil):

- Chip: ESP32-S3, 240 MHz, 8 MB PSRAM (N16R8)
- Flash: 16 MB
- Environment: `usb`

## Serial-Monitor

```bash
pio device monitor
# oder
pio device monitor --port /dev/cu.usbmodem14101 --baud 115200
```

Baudrate: **115200**. Der Monitor braucht ein interaktives Terminal (Terminal.app, iTerm, Cursor-Terminal).

## Nach dem Flashen

1. Hotspot `DoomsdayRadio-Setup-<nummer>` mit dem Handy verbinden (sonst `http://192.168.4.1`). Die Nummer steht in der seriellen Ausgabe.
2. Optional MQTT für Home Assistant eintragen.
3. Unter **Configure WiFi** WLAN wählen — Gerät startet neu und spielt.

LED-Bedeutung und Bedienung: siehe [README](../README.md).

## Spätere Updates per WLAN (OTA)

Sobald im Einrichtungsportal ein OTA-Passwort vergeben ist:

```bash
DOOMSDAY_OTA_PASSWORD=meinpasswort pio run -e ota -t upload
```

Damit mDNS (`doomsday-radio-<nummer>.local`) zuverlässig auflöst, müssen Mac und Radio im selben 2,4-GHz-WLAN sein. Bei Problemen IP statt Hostname in `platformio.ini` unter `[env:ota]` / `upload_port` prüfen bzw. temporär die IP setzen:

```bash
DOOMSDAY_OTA_PASSWORD=meinpasswort pio run -e ota -t upload --upload-port 192.168.1.42
```

## Checkliste bei Problemen

| Symptom | Was tun |
|---------|---------|
| Port nicht gefunden | Anderes USB-C-Kabel/Port, `pio device list`, Eintrag mit VID `303A` wählen |
| Upload hängt / verbindet nicht | Flash-Modus manuell: B halten → R tippen → B loslassen |
| Falsche Flash-Größe / Board | Variante N16R8 ist Default in `platformio.ini`; für N8R2 Kommentar dort beachten |
| `cu.*` vs. `tty.*` | Immer `cu.usbmodem…` für Upload und Monitor |
| OTA findet Gerät nicht | Gleiches WLAN, 2,4 GHz, Hostname `doomsday-radio-<nummer>.local`, ggf. IP |
| Erster Build wirkt „hängend“ | Normal: großer Download; warten, bis Unpack bei 100 % ist |

## Kurzreferenz

```bash
pio device list
pio run -t upload --upload-port /dev/cu.usbmodemXXXX
pio device monitor --port /dev/cu.usbmodemXXXX --baud 115200
DOOMSDAY_OTA_PASSWORD=meinpasswort pio run -e ota -t upload
```
