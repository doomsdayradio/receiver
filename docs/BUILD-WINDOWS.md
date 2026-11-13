# Build-Guide (Windows)

Kurzanleitung zum Bauen und Flashen der Doomsday-Radio-Firmware unter Windows, basierend auf einem erfolgreichen Erstflash auf dem Board **YB-ESP32-S3-DAC** (N16R8).

Allgemeine Produkt- und Einrichtungsinfos stehen in der [README](../README.md). Linux: [BUILD-LINUX.md](BUILD-LINUX.md). macOS: [BUILD-MACOS.md](BUILD-MACOS.md). Skript: [BUILD-SCRIPT.md](BUILD-SCRIPT.md). Web-Flasher: [BUILD-WEB.md](BUILD-WEB.md).

## Voraussetzungen

- [PlatformIO Core](https://platformio.org/install/cli) (getestet mit 6.2.0)
- Python 3.x (bei uns: 3.12)
- Board per USB-C am PC
- Stromversorgung ausreichend (5 V / 1 A)

## Bekanntes Windows-Problem: zu lange Pfade

Beim ersten Build lädt PlatformIO die Espressif-/Arduino-Toolchain (mehrere GB). Unter Windows scheitert das oft mit:

```text
FileNotFoundError: ... CameraAvSettingsUserLevelManagementCluster.h
*** WARNING: Windows Long Path Support is disabled ***
```

Ursache: Pfade in `esp32-arduino-libs` (u. a. Matter/CHIP) überschreiten die klassische 260-Zeichen-Grenze, solange Long Paths deaktiviert sind.

### Empfohlene Lösung: kurzes PlatformIO-Verzeichnis

Vor jedem `pio`-Befehl in PowerShell:

```powershell
$env:PLATFORMIO_CORE_DIR = "C:\p"
```

`C:\p` einmal anlegen, falls es noch nicht existiert:

```powershell
New-Item -ItemType Directory -Path "C:\p" -Force
```

Damit landen Cache, Toolchain und Packages unter `C:\p` statt unter `C:\Users\…\.platformio`, und die kritischen Pfade bleiben unter dem Limit.

Optional dauerhaft (Benutzer-Umgebungsvariable):

```powershell
[System.Environment]::SetEnvironmentVariable(
  "PLATFORMIO_CORE_DIR", "C:\p", "User")
```

PowerShell danach neu öffnen.

### Alternative: Windows Long Paths aktivieren

Als Administrator in PowerShell:

```powershell
New-ItemProperty `
  -Path "HKLM:\SYSTEM\CurrentControlSet\Control\FileSystem" `
  -Name "LongPathsEnabled" `
  -Value 1 `
  -PropertyType DWORD `
  -Force
```

Danach neu starten. Mit aktivierten Long Paths kann auch das Standardverzeichnis `%USERPROFILE%\.platformio` funktionieren; der kurze Pfad bleibt trotzdem robuster.

## Board finden

```powershell
$env:PLATFORMIO_CORE_DIR = "C:\p"
pio device list
```

Typisches Bild bei diesem Board:

| Port | Hinweis |
|------|---------|
| `COMx` mit `VID:PID=303A:1001` | Espressif native USB (USB-Serial/JTAG) — **Upload-Port** |
| weiterer Port mit CH340/CH343 | oft zweiter UART; nicht nötig für den Upload |

Beispiel aus dem Erstflash: Board auf **COM5** (`303A:1001`), MAC `80:b5:4e:e2:0d:30`.

## Bauen und flashen

Im Projektverzeichnis (`receiver`):

```powershell
$env:PLATFORMIO_CORE_DIR = "C:\p"
cd E:\Code\doomsday\receiver
pio run -t upload --upload-port COM5
```

`COM5` durch den Port aus `pio device list` ersetzen.

- **Erster Lauf:** Toolchain-Download + Unpack + Compile — bei uns ca. **10 Minuten**.
- **Weitere Läufe:** deutlich schneller (ca. eine Minute Build, Upload in Sekunden).
- Das Board geht beim Flashen in der Regel selbst in den Download-Modus. Falls nicht: Taster **B** halten, **R** kurz drücken, **B** loslassen.

Erfolgreicher Upload endet mit:

```text
Hard resetting via RTS pin...
======================== [SUCCESS] ========================
```

Geprüftes Zielhardware-Profil aus dem Log:

- Chip: ESP32-S3, 240 MHz, 8 MB PSRAM
- Flash: 16 MB
- Environment: `usb` (siehe `platformio.ini`)

## Serial-Monitor

Laut README:

```powershell
$env:PLATFORMIO_CORE_DIR = "C:\p"
pio device monitor --port COM5 --baud 115200
```

Hinweis: `pio device monitor` braucht ein **interaktives** Terminal (IDE-Terminal oder echte PowerShell). In rein umgeleiteten/skriptierten Sessions bricht er mit einer `UserSideException` ab.

Baudrate: **115200** (wie `monitor_speed` in `platformio.ini`).

## Nach dem Flashen

1. Hotspot `DoomsdayRadio-Setup-<nummer>` mit dem Handy verbinden (sonst `http://192.168.4.1`). Die Nummer steht in der seriellen Ausgabe.
2. Optional MQTT für Home Assistant eintragen.
3. Unter **Configure WiFi** WLAN wählen — Gerät startet neu und spielt.

LED-Bedeutung und Bedienung: siehe [README](../README.md).

## Spätere Updates per WLAN (OTA)

Sobald im Einrichtungsportal ein OTA-Passwort vergeben ist:

```powershell
$env:PLATFORMIO_CORE_DIR = "C:\p"
$env:DOOMSDAY_OTA_PASSWORD = "meinpasswort"
pio run -e ota -t upload
```

## Checkliste bei Problemen

| Symptom | Was tun |
|---------|---------|
| `FileNotFoundError` beim Entpacken langer Dateipfade | `PLATFORMIO_CORE_DIR=C:\p` setzen; ggf. Long Paths aktivieren |
| Port nicht gefunden | Kabel/USB-C prüfen, `pio device list`, Port mit `303A:1001` wählen |
| Upload hängt / verbindet nicht | Flash-Modus manuell: B halten → R tippen → B loslassen |
| Falsche Flash-Größe / Board | Variante N16R8 ist Default in `platformio.ini`; für N8R2 Kommentar dort beachten |
| Monitor startet nicht in Skripten | Interaktives Terminal nutzen |
| Erster Build wirkt „hängend“ | Normal: großer Download; warten, bis Unpack bei 100 % ist |

## Kurzreferenz

```powershell
$env:PLATFORMIO_CORE_DIR = "C:\p"
pio device list
pio run -t upload --upload-port COMx
pio device monitor --port COMx --baud 115200
```
