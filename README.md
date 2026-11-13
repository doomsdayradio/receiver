# Doomsday Radio Receiver

Firmware für das Board [YB-ESP32-S3-DAC](https://github.com/yellobyte/YB-ESP32-S3-DAC), die genau einen
fest eingestellten Internetradio-Stream spielt: [Doomsday Radio](https://doomsday.radio).
Bedient wird nur Play/Stop, über Home Assistant oder den Taster am Board.

![Doomsday Radio als Bereich in einem Home-Assistant-Dashboard](docs/home-assistant.png)

## Funktionen

- Fester Stream (`STREAM_URL` in [include/config.h](include/config.h)), MP3 über HTTPS
- Läuft ohne Home Assistant; nach der WLAN-Einrichtung spielt das Radio sofort (siehe `DEFAULT_ON`)
- Merkt sich Play/Stop und Lautstärke über einen Stromausfall hinweg
- Verbindet sich bei Stream- oder WLAN-Abbruch selbständig neu
- Home Assistant über MQTT Discovery: ein Gerät, das sich einem Raum zuordnen lässt
- Einrichtung von WLAN und MQTT über einen Hotspot, keine Zugangsdaten im Quellcode
- Erkennt ein falsches WLAN-Passwort, zeigt es per LED an und lässt sich per Taster neu einrichten
- Lautstärke in Home Assistant regelbar, Mono-Mischung für einen einzelnen Lautsprecher
- Endstufe ist nur aktiv, solange gespielt wird (kein Rauschen im Leerlauf)
- Zeigt den laufenden Titel an, wenn der Sender ihn mitschickt
- Optional: externer Taster und externe LED für den Einbau in ein Gehäuse; die LED wabert, solange gespielt wird
- Firmware-Updates per WLAN (OTA), wenn ein Passwort vergeben ist

### Entitäten in Home Assistant

| Entität | Typ | Beschreibung |
|---|---|---|
| Radio | Schalter | Play / Stop |
| Lautstärke | Zahl (Regler) | 0 bis 100 % |
| Status | Sensor | Gestoppt, Verbindet, Spielt, Fehler |
| Titel | Sensor | Laufender Titel, falls der Sender ihn mitschickt |
| WLAN-Signal | Sensor (Diagnose) | Empfangsstärke in dBm |

### Bedienung am Gerät

| Taster „B“ oder externer Taster | Wirkung |
|---|---|
| kurz drücken | Play / Stop |
| 5 Sekunden halten, WLAN verbunden | Einrichtungs-Hotspot öffnen, z. B. um MQTT zu ändern; die WLAN-Daten bleiben erhalten |
| 5 Sekunden halten, WLAN nicht verbunden | WLAN-Daten löschen und in die Ersteinrichtung neu starten |

| Status-LED | Bedeutung |
|---|---|
| aus | gestoppt |
| blinkt langsam | verbindet mit WLAN oder Stream |
| leuchtet | spielt |
| kurzer Blitz jede Sekunde | Einrichtungs-Hotspot aktiv |
| flackert hektisch | WLAN lehnt die Anmeldung ab, Passwort vermutlich falsch |
| Doppelblitz alle 1,5 Sekunden | Fehler: Audio-Chip nicht ansprechbar |

Die externe LED zeigt Einrichtung, WLAN-Ablehnung und Fehler mit denselben Blinkmustern an wie die Status-LED.
Im Normalbetrieb ist sie bei Stopp aus, pulsiert schnell beim Verbinden und wabert sanft beim Spielen.

## Hardware

- YB-ESP32-S3-DAC, Variante N16R8 (für N8R2 siehe Kommentar in [platformio.ini](platformio.ini))
- Lautsprecher 8 Ω an einer JST-Buchse; das Signal wird auf Mono gemischt
- Die 3,5-mm-Klinke ist als Line-Out für eine Aktivbox eingestellt
- Stromversorgung 5 V / 1 A über USB-C

Ausgänge, Pegel und Mono/Stereo stehen in [include/config.h](include/config.h).

### Externer Taster und externe LED (optional)

Beides hängt an drei benachbarten Pins oben rechts am Board (Funkmodul oben, USB-Buchse unten): GND, GPIO1, GPIO2.

```
GPIO1 ──[ 220 Ω ]──►|── GND        LED (Anode am Widerstand, Kathode an GND)
GPIO2 ──[ Taster ]───── GND        Schließer, kein rastender Schalter
```

- LED: 3 mm, Vorwiderstand 220 Ω für Rot, Gelb oder Grün; 68 bis 100 Ω für Blau oder Weiß
- Taster: kein Widerstand nötig, der Pull-up ist intern
- Pins, Wabern-Tempo und Helligkeit stehen in [include/config.h](include/config.h)

Ohne angeschlossene Bauteile bleibt alles beim Alten; die Pins dürfen offen bleiben.

## Bauen und Flashen

Voraussetzung ist [PlatformIO](https://platformio.org/install/cli). Der erste Build lädt Toolchain und Framework
herunter (mehrere GB) und dauert entsprechend; spätere Builds brauchen etwa eine Minute.

Plattformspezifische Hinweise:

- Windows: [docs/BUILD-WINDOWS.md](docs/BUILD-WINDOWS.md) (Pfadlängengrenze, COM-Port)
- Linux: [docs/BUILD-LINUX.md](docs/BUILD-LINUX.md) (udev, `dialout`, `/dev/ttyACM*`)
- macOS: [docs/BUILD-MACOS.md](docs/BUILD-MACOS.md) (kein Extra-Treiber, `/dev/cu.usbmodem*`)

Das Board per USB-C anschließen, ein Treiber ist unter macOS nicht nötig. Es geht beim Flashen von selbst in den
Flash-Modus. Falls nicht: Taster „B“ halten, „R“ kurz drücken, „B“ loslassen.

```bash
pio run -t upload
```

```bash
pio device monitor
```

Lokal im Browser, mit automatischer Erkennung des Boards (USB-Kennung `303A`):

```bash
python flasher/server.py
```

Dieselbe Erkennung als Skript, wenn das Board per USB hängt. Es sucht den Port und flasht ohne weitere Angaben:

```bash
python scripts/flash.py
```

`python scripts/flash.py --list` zeigt die Ports, `--port COMx` setzt einen Port fest.

Spätere Updates per WLAN, mit dem im Einrichtungsportal vergebenen Passwort:

```bash
DOOMSDAY_OTA_PASSWORD=meinpasswort pio run -e ota -t upload --upload-port doomsday-radio-<nummer>.local
```

Fertige Images liegen als [GitHub Release](https://github.com/doomsdayradio/receiver/releases). Ein Tag `v*` startet den Build und hängt zwei Dateien an:

- `doomsday-radio-<version>-factory.bin` — Bootloader, Partitionen und Programm, Flash ab Adresse 0
- `doomsday-radio-<version>.bin` — nur das Programm, Flash ab Adresse `0x10000`

```bash
esptool --chip esp32s3 --port COM7 write-flash 0x0 doomsday-radio-1.3.0-factory.bin
```

## Einrichtung

1. Nach dem ersten Start öffnet das Gerät den Hotspot `DoomsdayRadio-Setup-<nummer>`. Die sechsstellige Nummer steht auch in der seriellen Ausgabe. Mit dem Handy verbinden,
   die Einrichtungsseite öffnet sich (sonst `http://192.168.4.1` aufrufen).
2. Unter **Setup** den MQTT-Broker von Home Assistant eintragen (Adresse, Port, Benutzer, Passwort) und
   optional ein Passwort für Firmware-Updates. Ohne Broker läuft das Radio eigenständig.
3. Unter **Configure WiFi** das WLAN auswählen und das Passwort eingeben. Das Gerät startet neu und spielt.
4. In Home Assistant erscheint das Gerät „Doomsday Radio“ mit seiner Nummer unter *Einstellungen → Geräte & Dienste → MQTT*
   und kann dort einem Raum zugeordnet werden.

Home Assistant braucht dafür die MQTT-Integration mit einem Broker, zum Beispiel das Mosquitto-Add-on.

### WLAN-Probleme

- **WLAN nicht erreichbar** (Router aus, zu weit weg): Das Gerät versucht es dauerhaft weiter und öffnet den
  Hotspot nicht von selbst. So findet es nach einem Stromausfall wieder ins Netz, auch wenn der Router länger
  zum Starten braucht.
- **Falsches Passwort:** Lehnt das WLAN die Anmeldung dreimal in Folge ab, flackert die LED hektisch. Taster „B“
  5 Sekunden halten: Die WLAN-Daten werden gelöscht, das Gerät startet neu und öffnet den Hotspot
  `DoomsdayRadio-Setup-<nummer>` für eine neue Einrichtung. MQTT-Einstellungen, Lautstärke, Play/Stop und die Kennung bleiben erhalten.
- **Anderes WLAN, MQTT ändern:** Bei bestehender Verbindung den Taster 5 Sekunden halten und im Hotspot die
  neuen Daten eintragen.
- **Alles zurücksetzen** (auch MQTT und Lautstärke), per USB (löscht die NVS-Partition):

```bash
# Port anpassen: macOS /dev/cu.usbmodem…, Linux /dev/ttyACM…, Windows COMx
esptool --port /dev/cu.usbmodemXXXX erase-region 0x9000 0x5000
```

Das Board funkt nur im 2,4-GHz-Band.

## Home Assistant

Das Gerät meldet sich per MQTT Discovery selbst an; eine eigene Integration oder YAML ist nicht nötig. Nach dem
Zuordnen zu einem Raum lassen sich die Entitäten wie gewohnt auf Dashboards verwenden. Der Bereich aus dem
Bild oben ist ein Abschnitt (Section) mit dieser Konfiguration:

```yaml
type: grid
cards:
  - type: heading
    heading: Doomsday Radio
    icon: mdi:radio
  - type: picture
    image: https://doomsday.radio/ddd_radio_logo.png
    tap_action:
      action: perform-action
      perform_action: switch.toggle
      target:
        entity_id: switch.doomsday_radio_radio
    grid_options: {columns: 5, rows: 3}
  - type: tile
    entity: switch.doomsday_radio_radio
    tap_action: {action: toggle}
    grid_options: {columns: 7}
  - type: tile
    entity: number.doomsday_radio_lautstarke
    features:
      - type: numeric-input
        style: slider
    grid_options: {columns: 7}
  - type: tile
    entity: sensor.doomsday_radio_status
    grid_options: {columns: 6}
  - type: tile
    entity: sensor.doomsday_radio_wlan_signal
    grid_options: {columns: 6}
  - type: tile
    entity: sensor.doomsday_radio_titel
```

Beim ersten Start zieht das Gerät eine sechsstellige Zufallszahl und speichert sie. Dieselbe Zahl hängt am WLAN-Namen (`doomsday-radio-<nummer>`, auch `doomsday-radio-<nummer>.local`), am Einrichtungs-Hotspot, an den MQTT-Topics `doomsday-radio-<nummer>/…` und an der Home-Assistant-Geräte-ID. Sie bleibt über Neustart und Stromausfall erhalten, deshalb stören sich mehrere Geräte am selben Broker nicht. Die Entity-IDs im Beispiel oben können die Nummer enthalten; in Home Assistant die tatsächlichen IDs vom Gerät übernehmen. Für ein Firmware-Update per WLAN den Hostnamen mit Nummer als Port angeben.

## Verhalten im Betrieb

- **Start:** Solange noch kein Play/Stop gespeichert ist, startet die Wiedergabe automatisch
  (`DEFAULT_ON`). Danach gilt der zuletzt gewählte Zustand.
- **Stream-Abbruch:** Kommen 10 Sekunden lang keine Daten, verbindet sich das Radio neu, erst nach 2 Sekunden,
  dann mit wachsendem Abstand bis höchstens 30 Sekunden.
- **Home Assistant nicht erreichbar:** Das Radio spielt weiter und meldet sich wieder an, sobald der Broker da ist.
- **Firmware-Update per WLAN:** Die Wiedergabe pausiert während des Updates.

## Hinweise

- Das TLS-Zertifikat des Streams wird nicht geprüft (Standard der Audio-Bibliothek).
- Der Einrichtungs-Hotspot ist unverschlüsselt. Bei der Ersteinrichtung bleibt er offen, bis ein WLAN gespeichert
  ist; per Taster geöffnet schließt er nach 5 Minuten wieder.
- MQTT läuft unverschlüsselt (Port 1883) und ist für das eigene Heimnetz gedacht.
- Getestet mit der Board-Variante N16R8 unter Home Assistant mit Mosquitto-Broker.

## Lizenz

GPL-3.0, siehe [LICENSE](LICENSE). Die Wahl folgt aus der beiliegenden Bibliothek ESP32-audioI2S, die unter
derselben Lizenz steht.

## Verwendete Bibliotheken

- [ESP32-audioI2S](https://github.com/schreibfaul1/ESP32-audioI2S) 3.4.4 (GPL-3.0), liegt unter `lib/`
- [TLV320DAC3101](https://github.com/yellobyte/TLV320DAC3101) (MIT)
- [WiFiManager](https://github.com/tzapu/WiFiManager) (MIT)
- [PubSubClient](https://github.com/knolleary/pubsubclient) (MIT)
- [Adafruit TLV320 I2S](https://github.com/adafruit/Adafruit_TLV320_I2S) und
  [Adafruit BusIO](https://github.com/adafruit/Adafruit_BusIO), von der DAC-Bibliothek benötigt
