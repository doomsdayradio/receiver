// Feste Einstellungen des Radios. Aenderungen erfordern ein neues Flashen.
#pragma once

// --- Stream -----------------------------------------------------------------
// Feste Sender-URL. Format hier: MP3, 192 kbit/s, 44.1 kHz Stereo (Icecast),
// zuletzt geprueft am 2026-11-12.
#define STREAM_URL "https://stream.doomsday.radio/live"

// --- Geraet -----------------------------------------------------------------
#define DEVICE_NAME "Doomsday Radio"      // Anzeigename; die Kennung wird angehaengt
#define HOSTNAME    "doomsday-radio"      // plus -<nummer>, z.B. doomsday-radio-184293.local
#define FW_VERSION  "1.3.0"               // erscheint in HA Discovery und beim Startlog

// --- Audioausgaenge ---------------------------------------------------------
// SPEAKER_VOLUME / HEADPHONE_VOLUME: Pegel im DAC-Chip (0..127), nicht die
// Prozent-Lautstaerke in Home Assistant (siehe DEFAULT_VOLUME).
#define MONO_OUTPUT       true            // Stereo zu Mono mischen (ein Lautsprecher)
#define ENABLE_SPEAKER    true            // JST-Lautsprecherbuchsen (1,3 W / 8 Ohm je Kanal)
#define SPEAKER_VOLUME    127             // DAC-Pegel Lautsprecher, 0 (leise) ... 127 (laut, 0 dB Daempfung)
#define SPEAKER_GAIN_DB   12              // Endstufen-Verstaerkung: 6, 12, 18 oder 24 dB (hoeher = lauter, aber
                                          // frueher verzerrt; 18 dB reizt die 1,3 W der Endstufe voll aus)
#define ENABLE_HEADPHONE  true            // 3,5-mm-Klinke
#define HEADPHONE_LINEOUT true            // true = Line-Out fuer Aktivbox, false = Kopfhoerer
#define HEADPHONE_VOLUME  127             // DAC-Pegel Klinke, 0 (leise) ... 127 (laut); Line-Out braucht 127, bei Kopfhoerer ca. 60-80
#define DEFAULT_OUTPUT    2               // Startauswahl: 0 = Lautsprecher, 1 = Klinke, 2 = beide (danach in HA waehlbar)
#define DAC_GAIN_DB       0.0f            // digitale DAC-Verstaerkung, -63.5 ... +24 dB
#define DEFAULT_VOLUME    60              // Startlautstaerke 0..100 %, bis einmal gespeichert

// --- Verhalten --------------------------------------------------------------
// DEFAULT_ON gilt nur, solange noch kein Play/Stop in NVS liegt.
// Danach bleibt der letzte Zustand ueber Stromausfall erhalten.
#define DEFAULT_ON        true            // true = nach frischer Einrichtung sofort spielen
#define RECONNECT_MIN_MS  2000            // erste Pause vor Stream-Neuversuch
#define RECONNECT_MAX_MS  30000           // obere Grenze; Pause verdoppelt sich dazwischen
#define STALL_TIMEOUT_MS  10000           // keine Audiodaten so lange = Stream gilt als haengend

// --- Einrichtung ------------------------------------------------------------
#define SETUP_AP_NAME     "DoomsdayRadio-Setup"   // plus -<nummer>, z.B. DoomsdayRadio-Setup-184293
#define SETUP_TIMEOUT_S   300             // Timeout nur bei Hotspot per Taster (WLAN ok);
                                          // Ersteinrichtung bleibt offen bis WLAN gespeichert
#define WIFI_AUTH_FAIL_LIMIT 3            // abgelehnte Anmeldungen in Folge = Passwort falsch

// --- Bedienung am Geraet ----------------------------------------------------
#define BUTTON_PIN        0               // Taster "B" am Board (interner Pull-up)
#define LONG_PRESS_MS     5000            // lang: Einrichtung bzw. WLAN-Reset; kurz: Play/Stop
#define DOUBLE_PRESS_MS   350             // zwei Druecke innerhalb dieser Zeit: Ausgang wechseln
                                          // (Play/Stop wirkt deshalb erst nach dieser Zeit)

// --- Externe Bedienelemente (optional, z.B. im Gehaeuse) --------------------
// Drei benachbarte Pins oben rechts (Funkmodul oben, USB unten): GND, GPIO1, GPIO2.
// Taster: Schliesser zwischen EXT_BUTTON_PIN und GND (wie Taster "B", Pull-up intern).
// LED:    EXT_LED_PIN -> Vorwiderstand (220 Ohm) -> LED-Anode; Kathode an GND.
//         Stoermuster wie Status-LED; im Betrieb aus / Puls / Wabern.
#define EXT_BUTTON_PIN    2
#define EXT_LED_PIN       1
#define EXT_LED_PERIOD_MS 4000            // Dauer eines Wabern-Zyklus beim Spielen
#define EXT_LED_MIN       0.15f           // dunkelster Punkt beim Wabern (0.0 = ganz aus, 1.0 = voll)
#define EXT_LED_MAX_DUTY  4095            // PWM-Maximum (12 Bit: 0 ... 4095)
