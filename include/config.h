// Feste Einstellungen des Radios. Aenderungen erfordern ein neues Flashen.
#pragma once

// --- Stream -----------------------------------------------------------------
// MP3, 192 kbit/s, 44.1 kHz Stereo (Icecast), geprueft am 2026-11-12
#define STREAM_URL "https://stream.doomsday.radio/live"

// --- Geraet -----------------------------------------------------------------
#define DEVICE_NAME "Doomsday Radio"      // Anzeigename in Home Assistant
#define HOSTNAME    "doomsday-radio"      // Netzwerkname (doomsday-radio.local)
#define FW_VERSION  "1.2.0"

// --- Audioausgaenge ---------------------------------------------------------
#define MONO_OUTPUT       true            // Stereo zu Mono mischen (ein Lautsprecher)
#define ENABLE_SPEAKER    true            // JST-Lautsprecherbuchsen (1,3 W / 8 Ohm je Kanal)
#define SPEAKER_VOLUME    100             // 0 (leise) ... 127 (laut)
#define ENABLE_HEADPHONE  true            // 3,5-mm-Klinke
#define HEADPHONE_LINEOUT true            // true = Line-Out fuer Aktivbox, false = Kopfhoerer
#define HEADPHONE_VOLUME  80              // 0 (leise) ... 127 (laut)
#define DAC_GAIN_DB       0.0f            // digitale Verstaerkung, -63.5 ... +24 dB
#define DEFAULT_VOLUME    60              // Lautstaerke in %, bis sie in Home Assistant geaendert wird

// --- Verhalten --------------------------------------------------------------
// Zustand beim allerersten Start. Danach gilt der zuletzt gewaehlte Zustand
// (bleibt ueber Stromausfall erhalten).
#define DEFAULT_ON        true
#define RECONNECT_MIN_MS  2000            // Wartezeit nach erstem Fehlversuch
#define RECONNECT_MAX_MS  30000           // maximale Wartezeit zwischen Versuchen
#define STALL_TIMEOUT_MS  10000           // so lange ohne Daten = Stream gilt als haengend

// --- Einrichtung ------------------------------------------------------------
#define SETUP_AP_NAME     "DoomsdayRadio-Setup"   // Name des Einrichtungs-Hotspots
#define SETUP_TIMEOUT_S   300             // Hotspot schliesst nach dieser Zeit wieder
#define WIFI_AUTH_FAIL_LIMIT 3            // so viele abgelehnte Anmeldungen = Passwort gilt als falsch

// --- Bedienung am Geraet ----------------------------------------------------
#define BUTTON_PIN        0               // Taster "B": kurz = Play/Stop, lang = Einrichtung/WLAN-Reset
#define LONG_PRESS_MS     5000

// --- Externe Bedienelemente (optional, z.B. im Gehaeuse) --------------------
// Taster: Schliesser zwischen Pin und GND, Funktion wie Taster "B".
// LED:    Pin -> Vorwiderstand (220 Ohm) -> LED -> GND. Wabert, solange gespielt wird.
#define EXT_BUTTON_PIN    2
#define EXT_LED_PIN       1
#define EXT_LED_PERIOD_MS 4000            // Dauer eines Wabern-Zyklus
#define EXT_LED_MIN       0.15f           // dunkelster Punkt beim Wabern (0 = ganz aus)
#define EXT_LED_MAX_DUTY  4095            // maximale Helligkeit (0 ... 4095)
