# Installation per Skript

Das Skript sucht das per USB angeschlossene YB-ESP32-S3-DAC (Kennung `303A`) und flasht die Firmware, ohne dass ein Port angegeben werden muss.

Manuell bauen: [Windows](BUILD-WINDOWS.md), [Linux](BUILD-LINUX.md), [macOS](BUILD-MACOS.md). Dieselbe Erkennung im Browser: [Web-Flasher](BUILD-WEB.md).

## Voraussetzungen

- Python 3 und [PlatformIO](https://platformio.org/install/cli) (`pio` im PATH)
- Dieses Repository lokal ausgecheckt
- Board per USB-C am Rechner
- Unter Windows das kurze PlatformIO-Verzeichnis aus dem [Windows-Guide](BUILD-WINDOWS.md), falls lange Pfade scheitern

## Flashen

Im Projektverzeichnis:

```bash
python scripts/flash.py
```

Das Skript baut die Firmware und schreibt sie auf den Port mit der Kennung `303A`. Ein CH343-UART am selben Board wird ausgelassen.

Ports nur anzeigen, oder einen Port fest setzen:

```bash
python scripts/flash.py --list
python scripts/flash.py --port COM5
```

Unter Linux und macOS den Gerätenamen aus `--list` verwenden, zum Beispiel `/dev/ttyACM0` oder `/dev/cu.usbmodem1101`.

## Nach dem Flashen

1. Hotspot `DoomsdayRadio-Setup-<nummer>` mit dem Handy verbinden (sonst `http://192.168.4.1`). Die Nummer steht in der seriellen Ausgabe.
2. Optional MQTT für Home Assistant eintragen.
3. Unter **Configure WiFi** WLAN wählen. Das Gerät startet neu und spielt.

LED-Bedeutung und Bedienung: siehe [README](../README.md).

## Kurzreferenz

```bash
python scripts/flash.py --list
python scripts/flash.py
python scripts/flash.py --port COMx
```
