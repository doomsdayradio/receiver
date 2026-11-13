# Build-Guide (Linux)

Kurzanleitung zum Bauen und Flashen der Doomsday-Radio-Firmware unter Linux für das Board **YB-ESP32-S3-DAC** (N16R8).

Allgemeine Produkt- und Einrichtungsinfos stehen in der [README](../README.md). Windows: [BUILD-WINDOWS.md](BUILD-WINDOWS.md). macOS: [BUILD-MACOS.md](BUILD-MACOS.md). Skript: [BUILD-SCRIPT.md](BUILD-SCRIPT.md). Web-Flasher: [BUILD-WEB.md](BUILD-WEB.md).

## Voraussetzungen

- [PlatformIO Core](https://platformio.org/install/cli)
- Python 3.x und `pip` / `venv`
- Board per USB-C
- Stromversorgung ausreichend (5 V / 1 A)
- Benutzer in der Gruppe für Serielle Ports (meist `dialout` oder `uucp`)

PlatformIO installieren (empfohlen laut Upstream):

```bash
curl -fsSL -o get-platformio.py https://raw.githubusercontent.com/platformio/platformio-core-installer/master/get-platformio.py
python3 get-platformio.py
```

Oder per pip in einer venv. Danach `pio` bzw. `~/.platformio/penv/bin/pio` im `PATH` haben.

Unter Linux gibt es **kein** Windows-Pfadlängenproblem; das Standardverzeichnis `~/.platformio` reicht.

## Serielle Berechtigungen

Ohne Rechte auf dem USB-Gerät schlägt der Upload mit „Permission denied“ fehl.

```bash
# Debian/Ubuntu/Fedora (Gruppe dialout)
sudo usermod -aG dialout "$USER"

# Arch (oft uucp)
sudo usermod -aG uucp "$USER"
```

Abmelden und neu anmelden (oder neu starten), damit die Gruppe greift.

Optional udev-Regel für Espressif USB (`303A:1001`) und gängige USB-UART-Chips, damit das Gerät ohne Root nutzbar ist:

```bash
sudo tee /etc/udev/rules.d/99-platformio-udev.rules <<'EOF'
# Espressif USB-Serial/JTAG (ESP32-S3 native)
SUBSYSTEM=="tty", ATTRS{idVendor}=="303a", MODE="0666"
# CH340 / CH343
SUBSYSTEM=="tty", ATTRS{idVendor}=="1a86", MODE="0666"
EOF
sudo udevadm control --reload-rules
sudo udevadm trigger
```

PlatformIO liefert auch fertige Regeln: siehe [udev rules](https://docs.platformio.org/en/latest/core/installation/udev-rules.html).

Auf manchen Desktop-Distributionen blockiert **ModemManager** kurz den Port. Wenn der Upload sporadisch scheitert:

```bash
# nur zum Testen; dauerhaft besser per udev ignorieren
sudo systemctl stop ModemManager
```

## Board finden

```bash
pio device list
# oder
ls -l /dev/ttyACM* /dev/ttyUSB* 2>/dev/null
```

Typisches Bild bei diesem Board:

| Gerät | Hinweis |
|-------|---------|
| `/dev/ttyACM0` (VID `303A`, PID `1001`) | Espressif native USB — **Upload-Port** |
| `/dev/ttyUSB0` (CH340/CH343) | oft zweiter UART; für den Upload meist nicht nötig |

## Bauen und flashen

Im Projektverzeichnis (`receiver`):

```bash
cd /pfad/zu/doomsday/receiver
pio run -t upload
```

Port explizit setzen, falls mehrere Geräte hängen:

```bash
pio run -t upload --upload-port /dev/ttyACM0
```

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
pio device monitor --port /dev/ttyACM0 --baud 115200
```

Baudrate: **115200**. Der Monitor braucht ein interaktives Terminal.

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

## Checkliste bei Problemen

| Symptom | Was tun |
|---------|---------|
| `Permission denied` auf `/dev/tty…` | User zu `dialout`/`uucp` hinzufügen, neu anmelden; udev-Regeln |
| Port nicht gefunden | Kabel prüfen, `pio device list`, Gerät mit VID `303A` wählen |
| Upload hängt / verbindet nicht | Flash-Modus manuell: B halten → R tippen → B loslassen; ModemManager prüfen |
| Falsche Flash-Größe / Board | Variante N16R8 ist Default in `platformio.ini`; für N8R2 Kommentar dort beachten |
| Erster Build wirkt „hängend“ | Normal: großer Download; warten, bis Unpack bei 100 % ist |

## Kurzreferenz

```bash
pio device list
pio run -t upload --upload-port /dev/ttyACM0
pio device monitor --port /dev/ttyACM0 --baud 115200
DOOMSDAY_OTA_PASSWORD=meinpasswort pio run -e ota -t upload
```
