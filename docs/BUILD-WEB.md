# Web-Flasher

Lokale Seite im Browser. Sie zeigt die Anleitungen aus diesem Ordner und flasht das angeschlossene Board per Knopfdruck. Dieselben Dateien stehen auch in der README.

Manuell bauen: [Windows](BUILD-WINDOWS.md), [Linux](BUILD-LINUX.md), [macOS](BUILD-MACOS.md). Dieselbe Erkennung ohne Browser: [Skript](BUILD-SCRIPT.md).

## Start

Im Projektverzeichnis:

```bash
python flasher/server.py
```

Der Browser öffnet `http://127.0.0.1:8765/`. Ohne Browserfenster:

```bash
python flasher/server.py --no-browser
```

Beenden mit Strg+C.

Unter Windows gilt bei zu langen Pfaden dasselbe kurze PlatformIO-Verzeichnis wie im [Windows-Guide](BUILD-WINDOWS.md).

## Bedienung

Die Seite hat drei Reiter. **Manuell** und **Skript** zeigen die Markdown-Dateien aus `docs/`. **Web-Flasher** ist diese Anleitung plus der Schalter.

- Das Board per USB-C anschließen. Erkannt wird der ESP32-S3 mit der Kennung `303A`. Ein CH343-Port am selben Board bleibt außen vor.
- Steht dort „Board bereit“, die Firmware flashen. Der erste Build lädt die Toolchain und kann mehrere Minuten dauern. Die Ausgabe erscheint unter dem Schalter.
- Geht das Board nicht in den Flash-Modus: Taster **B** halten, **R** kurz drücken, **B** loslassen.

## Nach dem Flashen

1. Hotspot `DoomsdayRadio-Setup-<nummer>` mit dem Handy verbinden (sonst `http://192.168.4.1`). Die Nummer steht in der seriellen Ausgabe.
2. Optional MQTT für Home Assistant eintragen.
3. Unter **Configure WiFi** WLAN wählen. Das Gerät startet neu und spielt.

LED-Bedeutung und Bedienung: siehe [README](../README.md).
