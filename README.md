# Doomsday Radio Receiver

Firmware für das Board [YB-ESP32-S3-DAC](https://github.com/yellobyte/YB-ESP32-S3-DAC), die genau einen
fest eingestellten Internetradio-Stream spielt: [Doomsday Radio](https://doomsday.radio).
Bedient wird nur Play/Stop, über Home Assistant oder den Taster am Board.

## Funktionen

- Fester Stream (`STREAM_URL` in [include/config.h](include/config.h)), MP3 über HTTPS
- Läuft ohne Home Assistant; nach dem ersten Einschalten spielt das Radio sofort
- Merkt sich Play/Stop und Lautstärke über einen Stromausfall hinweg
- Verbindet sich bei Stream- oder WLAN-Abbruch selbständig neu
- Home Assistant über MQTT Discovery: ein Gerät, das sich einem Raum zuordnen lässt
- Einrichtung von WLAN und MQTT über einen Hotspot, keine Zugangsdaten im Quellcode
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

| Taster „B“ | Wirkung |
|---|---|
| kurz drücken | Play / Stop |
| 5 Sekunden halten | Einrichtungs-Hotspot öffnen |

| Status-LED | Bedeutung |
|---|---|
| aus | gestoppt |
| blinkt langsam | verbindet |
| leuchtet | spielt |
| kurzer Blitz jede Sekunde | Einrichtungs-Hotspot aktiv |
| blinkt schnell | Fehler (Audio-Chip nicht ansprechbar) |

## Hardware

- YB-ESP32-S3-DAC, Variante N16R8 (für N8R2 siehe Kommentar in [platformio.ini](platformio.ini))
- Lautsprecher 8 Ω an einer JST-Buchse; das Signal wird auf Mono gemischt
- Die 3,5-mm-Klinke ist als Line-Out für eine Aktivbox eingestellt
- Stromversorgung 5 V / 1 A über USB-C

Ausgänge, Pegel und Mono/Stereo stehen in [include/config.h](include/config.h).

## Bauen und Flashen

Voraussetzung ist [PlatformIO](https://platformio.org/install/cli).

```bash
pio run -t upload
```

```bash
pio device monitor
```

Spätere Updates per WLAN, mit dem im Einrichtungsportal vergebenen Passwort:

```bash
DOOMSDAY_OTA_PASSWORD=meinpasswort pio run -e ota -t upload
```

## Einrichtung

1. Nach dem ersten Start öffnet das Gerät den Hotspot `DoomsdayRadio-Setup`. Mit dem Handy verbinden,
   die Einrichtungsseite öffnet sich (sonst `http://192.168.4.1` aufrufen).
2. Unter **Setup** den MQTT-Broker von Home Assistant eintragen (Adresse, Port, Benutzer, Passwort) und
   optional ein Passwort für Firmware-Updates. Ohne Broker läuft das Radio eigenständig.
3. Unter **Configure WiFi** das WLAN auswählen und das Passwort eingeben. Das Gerät startet neu und spielt.
4. In Home Assistant erscheint das Gerät „Doomsday Radio“ unter *Einstellungen → Geräte & Dienste → MQTT*
   und kann dort einem Raum zugeordnet werden.

Home Assistant braucht dafür die MQTT-Integration mit einem Broker, zum Beispiel das Mosquitto-Add-on.

Ist das gespeicherte WLAN nicht erreichbar, versucht das Gerät es dauerhaft weiter und öffnet den Hotspot
nicht von selbst. Für ein anderes WLAN den Taster 5 Sekunden halten.

## Hinweise

- Das TLS-Zertifikat des Streams wird nicht geprüft (Standard der Audio-Bibliothek).
- Der Einrichtungs-Hotspot ist unverschlüsselt und schließt nach 5 Minuten wieder.

## Verwendete Bibliotheken

- [ESP32-audioI2S](https://github.com/schreibfaul1/ESP32-audioI2S) 3.4.4 (GPL-3.0), liegt unter `lib/` bei
- [TLV320DAC3101](https://github.com/yellobyte/TLV320DAC3101) (MIT)
- [WiFiManager](https://github.com/tzapu/WiFiManager) (MIT)
- [PubSubClient](https://github.com/knolleary/pubsubclient) (MIT)
