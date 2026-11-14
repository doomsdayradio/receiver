/*
  Doomsday Radio Receiver

  Spielt einen fest eingestellten Internetradio-Stream auf dem YB-ESP32-S3-DAC.
  Bedienung: Play/Stop und Lautstaerke ueber Home Assistant (MQTT), Play/Stop
  auch ueber den Taster "B" am Board oder einen externen Taster. Das Radio laeuft auch ohne Home Assistant;
  der letzte Zustand bleibt ueber einen Stromausfall erhalten.

  Einrichtung: Ohne gespeichertes WLAN oeffnet das Geraet einen Hotspot
  (SETUP_AP_NAME). Dort werden WLAN, MQTT-Broker und OTA-Passwort eingetragen.
  Taster "B" lange druecken oeffnet den Hotspot erneut. Lehnt das WLAN die
  Anmeldung ab (falsches Passwort), blinkt die LED hektisch; ein langer
  Tastendruck loescht dann die WLAN-Daten und startet die Einrichtung neu.

  Aufbau: Die Audiowiedergabe laeuft in einer eigenen Task, damit WLAN-, MQTT-
  oder OTA-Wartezeiten den Ton nicht unterbrechen.
*/

#include <Arduino.h>
#include <ArduinoOTA.h>
#include <Preferences.h>
#include <esp_system.h>
#include <PubSubClient.h>
#include <WiFi.h>
#include <WiFiManager.h>
#include <atomic>

#include "Audio.h"
#include "TLV320DAC3101.h"
#include "config.h"

enum class Status : uint8_t { Stopped, Connecting, Playing, Error };
static const char *const STATUS_TEXT[] = {"Gestoppt", "Verbindet", "Spielt", "Fehler"};
static const char NO_TITLE[] = "-";

static TLV320DAC3101 dac;
static Audio audio;
static Preferences prefs;
static WiFiClient net;
static PubSubClient mqtt(net);
static WiFiManager wm;

// Im Einrichtungsportal gesetzte Werte (in NVS gespeichert)
static char mqttHost[65] = "";
static char mqttPort[6] = "1883";
static char mqttUser[33] = "";
static char mqttPass[65] = "";
static char otaPass[33] = "";
static bool mqttEnabled = false;
static uint32_t g_restartAt = 0;         // != 0: Neustart zu diesem Zeitpunkt

// Zwischen Haupt-Loop und Audio-Task geteilter Zustand
static std::atomic<bool> g_wantPlay{false};
static std::atomic<uint8_t> g_volume{DEFAULT_VOLUME};   // 0 ... 100 %
static std::atomic<uint8_t> g_output{DEFAULT_OUTPUT};   // 0 Lautsprecher, 1 Klinke, 2 beide
static const char *const OUTPUT_TEXT[] = {"Lautsprecher", "Klinke", "Beide"};
static std::atomic<bool> g_otaActive{false};
static std::atomic<uint8_t> g_wifiAuthFails{0};          // aufeinanderfolgende abgelehnte Anmeldungen
static std::atomic<Status> g_status{Status::Stopped};
static std::atomic<bool> g_titleDirty{false};
static SemaphoreHandle_t g_titleMutex;
static char g_title[256] = "-";

static char g_id[8];            // sechsstellige Kennung, einmal erzeugt und in NVS gespeichert
static char g_hostname[40];     // doomsday-radio-<kennung>
static char g_apName[40];       // DoomsdayRadio-Setup-<kennung>
static char g_deviceName[48];   // Anzeigename inklusive Kennung
static char uid[32];            // doomsday_radio_<kennung>
static char base[40];           // MQTT-Basis-Topic doomsday-radio-<kennung>

// ---------------------------------------------------------------------------
// Audio
// ---------------------------------------------------------------------------

static void setTitle(const char *title) {
  xSemaphoreTake(g_titleMutex, portMAX_DELAY);
  strlcpy(g_title, (title && *title) ? title : NO_TITLE, sizeof(g_title));
  xSemaphoreGive(g_titleMutex);
  g_titleDirty = true;
}

static void onAudioInfo(Audio::msg_t m) {
  if (m.e == Audio::evt_streamtitle) setTitle(m.msg);
  Serial.printf("[audio] %s: %s\n", m.s ? m.s : "", m.msg ? m.msg : "");
}

// Welche Ausgaenge gerade benutzt werden: Auswahl in Home Assistant, begrenzt
// durch ENABLE_SPEAKER / ENABLE_HEADPHONE (was am Geraet ueberhaupt vorgesehen ist).
static bool usesSpeaker() {
  const uint8_t o = g_output;
  return ENABLE_SPEAKER && (o == 0 || o == 2);
}

static bool usesJack() {
  const uint8_t o = g_output;
  return ENABLE_HEADPHONE && (o == 1 || o == 2);
}

static bool initDac() {
  // Hardware-Reset stellt einen definierten Zustand des DAC sicher
  pinMode(TLV_RESET, OUTPUT);
  digitalWrite(TLV_RESET, LOW);
  delay(10);
  digitalWrite(TLV_RESET, HIGH);

  tlv320_init_config_t cfg;
  cfg.sample_frequency = 44100.0;   // von ESP32-audioI2S fest vorgegeben
  cfg.dac_gain_left = DAC_GAIN_DB;
  cfg.dac_gain_right = DAC_GAIN_DB;
  if (!dac.initDAC(&cfg)) {
    Serial.printf("[dac] Init fehlgeschlagen: %s\n", dac.getLastError().c_str());
    return false;
  }
  if (!dac.configHeadphoneOutput(usesJack(), HEADPHONE_LINEOUT, HEADPHONE_VOLUME)) {
    Serial.println("[dac] Kopfhoererausgang konnte nicht konfiguriert werden");
    return false;
  }
  if (!dac.configSpeakerOutput(ENABLE_SPEAKER, SPEAKER_VOLUME)) {
    Serial.println("[dac] Lautsprecherausgang konnte nicht konfiguriert werden");
    return false;
  }
  // Verstaerkung der Lautsprecher-Endstufe (die Bibliothek stellt immer 6 dB ein)
  const tlv320_spk_gain_t spkGain = SPEAKER_GAIN_DB >= 24 ? TLV320_SPK_GAIN_24DB
                                  : SPEAKER_GAIN_DB >= 18 ? TLV320_SPK_GAIN_18DB
                                  : SPEAKER_GAIN_DB >= 12 ? TLV320_SPK_GAIN_12DB
                                                          : TLV320_SPK_GAIN_6DB;
  if (!dac.configureSPK_PGA(spkGain, ENABLE_SPEAKER)) {
    Serial.println("[dac] Lautsprecher-Verstaerkung konnte nicht gesetzt werden");
    return false;
  }
  return true;
}

// Endstufe nur einschalten, solange gespielt wird (kein Rauschen im Leerlauf)
static void speakerAmp(bool on) {
  dac.enableSpeaker(on && usesSpeaker());
}

static void audioTask(void *) {
  bool active = false;
  uint8_t appliedVolume = 255;
  uint8_t appliedOutput = 255;
  uint32_t backoff = RECONNECT_MIN_MS;
  uint32_t nextAttempt = millis();
  uint32_t lastData = 0;

  auto dropConnection = [&]() {
    audio.stopSong();
    speakerAmp(false);
    setTitle(nullptr);
    active = false;
  };

  for (;;) {
    const uint8_t volume = g_volume;
    if (volume != appliedVolume) {
      audio.setVolume(volume);
      appliedVolume = volume;
    }

    const uint8_t output = g_output;
    if (output != appliedOutput) {           // Ausgang umgeschaltet (der DAC wird nur aus dieser Task angesprochen)
      dac.configHeadphoneOutput(usesJack(), HEADPHONE_LINEOUT, HEADPHONE_VOLUME);
      speakerAmp(active);
      appliedOutput = output;
    }

    if (!g_wantPlay || g_otaActive) {
      if (active) dropConnection();
      g_status = Status::Stopped;
      backoff = RECONNECT_MIN_MS;
      nextAttempt = millis();
      vTaskDelay(pdMS_TO_TICKS(20));
      continue;
    }

    if (!active) {
      g_status = Status::Connecting;
      if (WiFi.status() == WL_CONNECTED && (int32_t)(millis() - nextAttempt) >= 0) {
        Serial.printf("[radio] verbinde mit %s\n", STREAM_URL);
        if (audio.connecttohost(STREAM_URL)) {
          active = true;
          lastData = millis();
          speakerAmp(true);
        } else {
          Serial.printf("[radio] Verbindung fehlgeschlagen, neuer Versuch in %lu ms\n",
                        (unsigned long)backoff);
          nextAttempt = millis() + backoff;
          backoff = min<uint32_t>(backoff * 2, RECONNECT_MAX_MS);
        }
      } else {
        vTaskDelay(pdMS_TO_TICKS(20));
      }
      continue;
    }

    audio.loop();

    const uint32_t now = millis();
    if (audio.isRunning() && audio.inBufferFilled() > 0) {
      lastData = now;
      g_status = Status::Playing;
      backoff = RECONNECT_MIN_MS;
    } else if (now - lastData > STALL_TIMEOUT_MS) {
      Serial.println("[radio] Stream haengt oder ist abgebrochen, verbinde neu");
      dropConnection();
      g_status = Status::Connecting;
      nextAttempt = millis() + backoff;
      backoff = min<uint32_t>(backoff * 2, RECONNECT_MAX_MS);
    }
    vTaskDelay(1);   // von ESP32-audioI2S benoetigt
  }
}

// ---------------------------------------------------------------------------
// Bedienung
// ---------------------------------------------------------------------------

static void setWantPlay(bool on) {
  if (g_wantPlay == on) return;
  g_wantPlay = on;
  prefs.putBool("on", on);
  Serial.printf("[radio] %s\n", on ? "Play" : "Stop");
}

static void setOutput(uint8_t o) {
  if (o > 2 || g_output == o) return;
  g_output = o;
  prefs.putUChar("out", o);
  Serial.printf("[audio] Ausgang: %s\n", OUTPUT_TEXT[o]);
}

static void setVolume(int percent) {
  const uint8_t v = constrain(percent, 0, 100);
  if (g_volume == v) return;
  g_volume = v;
  prefs.putUChar("vol", v);
}

static void startSetupPortal(bool withTimeout) {
  if (wm.getConfigPortalActive()) return;
  Serial.printf("[setup] Hotspot \"%s\" geoeffnet\n", g_apName);
  wm.setConfigPortalTimeout(withTimeout ? SETUP_TIMEOUT_S : 0);
  wm.startConfigPortal(g_apName);
}

// Das WLAN lehnt die Anmeldung wiederholt ab: sehr wahrscheinlich falsches Passwort.
static bool wifiRejected() {
  return g_wifiAuthFails >= WIFI_AUTH_FAIL_LIMIT && WiFi.status() != WL_CONNECTED;
}

static void onWifiEvent(arduino_event_id_t event, arduino_event_info_t info) {
  if (event == ARDUINO_EVENT_WIFI_STA_GOT_IP) {
    g_wifiAuthFails = 0;
  } else if (event == ARDUINO_EVENT_WIFI_STA_DISCONNECTED) {
    switch (info.wifi_sta_disconnected.reason) {
      case WIFI_REASON_AUTH_FAIL:
      case WIFI_REASON_4WAY_HANDSHAKE_TIMEOUT:
      case WIFI_REASON_HANDSHAKE_TIMEOUT:
        if (g_wifiAuthFails < 255) g_wifiAuthFails++;
        break;
      default:
        break;   // Router nicht erreichbar o.ae.: einfach weiter versuchen
    }
  }
}

// Langer Druck: Einrichtung. Mit WLAN-Verbindung oeffnet sich nur der Hotspot
// (z.B. um MQTT zu aendern). Ohne Verbindung werden die WLAN-Daten geloescht
// und das Geraet startet in die Ersteinrichtung.
static void longPress() {
  if (WiFi.status() == WL_CONNECTED) {
    startSetupPortal(true);
    return;
  }
  Serial.println("[setup] WLAN-Daten geloescht, Neustart in die Einrichtung");
  wm.resetSettings();
  delay(500);
  ESP.restart();
}

// Kurzer Druck: Play/Stop. Langer Druck: Einrichtung (siehe longPress).
// Gilt fuer den Taster "B" am Board und den externen Taster.
struct Button {
  uint8_t pin;
  bool pressed = false;
  bool longHandled = false;
  uint8_t clicks = 0;            // kurze Druecke in Folge, wird nach DOUBLE_PRESS_MS ausgewertet
  uint32_t pressedAt = 0;
  uint32_t releasedAt = 0;
};

// Rueckmeldung am Geraet nach dem Umschalten des Ausgangs: die LEDs blinken
// 1x (Lautsprecher), 2x (Klinke) oder 3x (beide).
static uint32_t g_indicateStart = 0;
static uint8_t g_indicateCount = 0;

static void indicateOutput() {
  g_indicateStart = millis();
  g_indicateCount = g_output + 1;
}

// Naechsten nutzbaren Ausgang waehlen (Lautsprecher -> Klinke -> beide -> ...)
static void cycleOutput() {
  for (uint8_t i = 1; i <= 3; i++) {
    const uint8_t o = (g_output + i) % 3;
    const bool usable = (o == 0 && ENABLE_SPEAKER) || (o == 1 && ENABLE_HEADPHONE) ||
                        (o == 2 && ENABLE_SPEAKER && ENABLE_HEADPHONE);
    if (!usable) continue;
    setOutput(o);
    break;
  }
  indicateOutput();
}

// Ein Druck: Play/Stop. Zwei Druecke kurz nacheinander: Ausgang wechseln.
// Lang halten: Einrichtung bzw. WLAN-Reset. Damit ein Doppeldruck erkannt werden
// kann, wird Play/Stop erst nach DOUBLE_PRESS_MS ausgefuehrt.
static void pollButton(Button &b) {
  const bool down = digitalRead(b.pin) == LOW;
  const uint32_t now = millis();

  if (down && !b.pressed) {
    b.pressed = true;
    b.longHandled = false;
    b.pressedAt = now;
  } else if (down && !b.longHandled && now - b.pressedAt >= LONG_PRESS_MS) {
    b.longHandled = true;
    b.clicks = 0;
    longPress();
  } else if (!down && b.pressed) {
    b.pressed = false;
    if (!b.longHandled && now - b.pressedAt > 50) {
      b.clicks++;
      b.releasedAt = now;
    }
  }

  if (b.clicks && !b.pressed && now - b.releasedAt >= DOUBLE_PRESS_MS) {
    if (b.clicks == 1) setWantPlay(!g_wantPlay);
    else cycleOutput();
    b.clicks = 0;
  }
}

static void handleButtons() {
  static Button boardButton{BUTTON_PIN};
  static Button extButton{EXT_BUTTON_PIN};
  pollButton(boardButton);
  pollButton(extButton);
}

// Helligkeit 0..1 einer weichen Schwingung mit der Periode periodMs
static float breathe(uint32_t periodMs) {
  const float phase = (millis() % periodMs) / (float)periodMs;
  return 0.5f - 0.5f * cosf(phase * 2.0f * PI);
}

// Status-LED am Board (an/aus) und externe LED (gedimmt).
// Stoerungen zeigen beide gleich an; im Normalbetrieb wabert die externe LED.
static void updateLeds() {
  bool on = false;
  float level = -1.0f;                           // < 0: externe LED folgt "on"

  const uint32_t sinceIndicate = millis() - g_indicateStart;
  if (g_indicateCount && sinceIndicate < g_indicateCount * 400UL) {
    on = (sinceIndicate % 400) < 200;            // Ausgang gewechselt: 1x, 2x oder 3x blinken
    level = on ? 1.0f : 0.0f;
  } else if (wm.getConfigPortalActive()) {
    on = (millis() % 1000) < 100;                // kurzer Blitz: Einrichtung aktiv
  } else if (wifiRejected()) {
    on = ((millis() / 40) * 7 % 5) < 2;          // hektisches Flackern: WLAN-Passwort falsch
  } else {
    switch (g_status.load()) {
      case Status::Stopped:
        on = false;
        break;
      case Status::Connecting:
        on = (millis() / 500) % 2;
        level = breathe(700);                    // schnelles Pulsieren
        break;
      case Status::Playing:
        on = true;
        level = EXT_LED_MIN + (1.0f - EXT_LED_MIN) * breathe(EXT_LED_PERIOD_MS);   // sanftes Wabern
        break;
      case Status::Error:                        // Doppelblitz
        on = (millis() % 1500) < 100 || ((millis() % 1500) > 250 && (millis() % 1500) < 350);
        break;
    }
  }
  digitalWrite(LED_BUILTIN, on ? HIGH : LOW);

  if (level < 0.0f) level = on ? 1.0f : 0.0f;
  // Quadrieren gleicht die Helligkeitswahrnehmung des Auges aus
  ledcWrite(EXT_LED_PIN, (uint32_t)(level * level * EXT_LED_MAX_DUTY));
}

// ---------------------------------------------------------------------------
// Home Assistant (MQTT Discovery)
// ---------------------------------------------------------------------------

static bool g_publishAll = false;        // nach (Re-)Connect alles neu senden
static bool g_publishDiscovery = false;

static void topic(char *out, size_t len, const char *suffix) {
  snprintf(out, len, "%s/%s", base, suffix);
}

static void publishEntity(const char *component, const char *key, const char *extra) {
  char cfgTopic[96];
  char payload[768];
  snprintf(cfgTopic, sizeof(cfgTopic), "homeassistant/%s/%s/%s/config", component, uid, key);
  snprintf(payload, sizeof(payload),
           "{\"uniq_id\":\"%s_%s\",\"avty_t\":\"%s/availability\",%s,"
           "\"dev\":{\"ids\":[\"%s\"],\"name\":\"%s\",\"mf\":\"yellobyte\","
           "\"mdl\":\"YB-ESP32-S3-DAC\",\"sw\":\"" FW_VERSION "\"}}",
           uid, key, base, extra, uid, g_deviceName);
  mqtt.publish(cfgTopic, payload, true);
}

static void publishDiscovery() {
  char extra[384];

  snprintf(extra, sizeof(extra),
           "\"name\":\"Radio\",\"ic\":\"mdi:radio\","
           "\"cmd_t\":\"%s/radio/set\",\"stat_t\":\"%s/radio/state\"", base, base);
  publishEntity("switch", "radio", extra);

  snprintf(extra, sizeof(extra),
           "\"name\":\"Lautst\u00e4rke\",\"ic\":\"mdi:volume-high\",\"min\":0,\"max\":100,\"step\":1,"
           "\"unit_of_meas\":\"%%\",\"mode\":\"slider\","
           "\"cmd_t\":\"%s/volume/set\",\"stat_t\":\"%s/volume/state\"", base, base);
  publishEntity("number", "volume", extra);

  snprintf(extra, sizeof(extra),
           "\"name\":\"Ausgang\",\"ic\":\"mdi:speaker-multiple\","
           "\"ops\":[\"%s\",\"%s\",\"%s\"],"
           "\"cmd_t\":\"%s/output/set\",\"stat_t\":\"%s/output/state\"",
           OUTPUT_TEXT[0], OUTPUT_TEXT[1], OUTPUT_TEXT[2], base, base);
  publishEntity("select", "output", extra);

  snprintf(extra, sizeof(extra),
           "\"name\":\"Status\",\"ic\":\"mdi:radio-tower\",\"dev_cla\":\"enum\","
           "\"ops\":[\"%s\",\"%s\",\"%s\",\"%s\"],\"stat_t\":\"%s/status\"",
           STATUS_TEXT[0], STATUS_TEXT[1], STATUS_TEXT[2], STATUS_TEXT[3], base);
  publishEntity("sensor", "status", extra);

  snprintf(extra, sizeof(extra),
           "\"name\":\"Titel\",\"ic\":\"mdi:music-note\",\"stat_t\":\"%s/title\"", base);
  publishEntity("sensor", "title", extra);

  snprintf(extra, sizeof(extra),
           "\"name\":\"WLAN-Signal\",\"dev_cla\":\"signal_strength\",\"unit_of_meas\":\"dBm\","
           "\"stat_cla\":\"measurement\",\"ent_cat\":\"diagnostic\",\"stat_t\":\"%s/rssi\"", base);
  publishEntity("sensor", "rssi", extra);
}

static void onMqttMessage(char *msgTopic, byte *payload, unsigned int len) {
  char value[16];
  const size_t n = min<size_t>(len, sizeof(value) - 1);
  memcpy(value, payload, n);
  value[n] = '\0';

  if (strcmp(msgTopic, "homeassistant/status") == 0) {
    // Home Assistant wurde neu gestartet: Geraet erneut bekannt machen
    if (strcmp(value, "online") == 0) g_publishDiscovery = g_publishAll = true;
    return;
  }
  if (strstr(msgTopic, "/output/set")) {
    for (uint8_t i = 0; i < 3; i++) {
      if (strcmp(value, OUTPUT_TEXT[i]) == 0) { setOutput(i); break; }
    }
    return;
  }
  if (strstr(msgTopic, "/volume/set")) {
    setVolume(atoi(value));
    return;
  }
  if (strcmp(value, "ON") == 0) setWantPlay(true);
  else if (strcmp(value, "OFF") == 0) setWantPlay(false);
}

static void mqttConnect() {
  static uint32_t lastAttempt = 0;
  if (millis() - lastAttempt < 10000 && lastAttempt != 0) return;
  lastAttempt = millis();

  char will[64], cmd[64], vol[64], out[64];
  topic(will, sizeof(will), "availability");
  topic(cmd, sizeof(cmd), "radio/set");
  topic(vol, sizeof(vol), "volume/set");
  topic(out, sizeof(out), "output/set");
  const char *user = strlen(mqttUser) ? mqttUser : nullptr;
  const char *pass = strlen(mqttUser) ? mqttPass : nullptr;

  if (mqtt.connect(uid, user, pass, will, 0, true, "offline")) {
    Serial.println("[mqtt] verbunden");
    mqtt.publish(will, "online", true);
    mqtt.subscribe(cmd);
    mqtt.subscribe(vol);
    mqtt.subscribe(out);
    mqtt.subscribe("homeassistant/status");
    g_publishDiscovery = g_publishAll = true;
  } else {
    Serial.printf("[mqtt] Verbindung fehlgeschlagen (rc=%d)\n", mqtt.state());
  }
}

static void handleMqtt() {
  static bool sentWant = false;
  static uint8_t sentVolume = 0;
  static uint8_t sentOutput = 255;
  static Status sentStatus = Status::Stopped;
  static uint32_t lastRssi = 0;
  char t[64];

  if (!mqtt.connected()) {
    mqttConnect();
    return;
  }
  mqtt.loop();

  if (g_publishDiscovery) {
    g_publishDiscovery = false;
    publishDiscovery();
  }

  const bool want = g_wantPlay;
  if (g_publishAll || want != sentWant) {
    topic(t, sizeof(t), "radio/state");
    mqtt.publish(t, want ? "ON" : "OFF", true);
    sentWant = want;
  }

  const uint8_t volume = g_volume;
  if (g_publishAll || volume != sentVolume) {
    char v[4];
    snprintf(v, sizeof(v), "%u", volume);
    topic(t, sizeof(t), "volume/state");
    mqtt.publish(t, v, true);
    sentVolume = volume;
  }

  const uint8_t output = g_output;
  if (g_publishAll || output != sentOutput) {
    topic(t, sizeof(t), "output/state");
    mqtt.publish(t, OUTPUT_TEXT[output], true);
    sentOutput = output;
  }

  const Status status = g_status;
  if (g_publishAll || status != sentStatus) {
    topic(t, sizeof(t), "status");
    mqtt.publish(t, STATUS_TEXT[(uint8_t)status], true);
    sentStatus = status;
  }

  if (g_publishAll || g_titleDirty.exchange(false)) {
    char title[sizeof(g_title)];
    xSemaphoreTake(g_titleMutex, portMAX_DELAY);
    strlcpy(title, g_title, sizeof(title));
    xSemaphoreGive(g_titleMutex);
    topic(t, sizeof(t), "title");
    mqtt.publish(t, title, true);
  }

  if (g_publishAll || millis() - lastRssi > 60000) {
    char rssi[8];
    snprintf(rssi, sizeof(rssi), "%d", (int)WiFi.RSSI());
    topic(t, sizeof(t), "rssi");
    mqtt.publish(t, rssi);
    lastRssi = millis();
  }

  g_publishAll = false;
}

// ---------------------------------------------------------------------------
// Setup / Loop
// ---------------------------------------------------------------------------

static WiFiManagerParameter pHost("host", "MQTT-Broker (leer = ohne Home Assistant)", "", 64);
static WiFiManagerParameter pPort("port", "MQTT-Port", "1883", 5);
static WiFiManagerParameter pUser("user", "MQTT-Benutzer", "", 32);
static WiFiManagerParameter pPass("pass", "MQTT-Passwort", "", 64, "type=\"password\"");
static WiFiManagerParameter pOta("ota", "Passwort f&uuml;r Firmware-Updates per WLAN (leer = aus)", "", 32,
                                 "type=\"password\"");

static void loadString(const char *key, char *out, size_t len) {
  if (prefs.isKey(key)) prefs.getString(key, out, len);
}

static void loadSettings() {
  loadString("mqttHost", mqttHost, sizeof(mqttHost));
  loadString("mqttPort", mqttPort, sizeof(mqttPort));
  loadString("mqttUser", mqttUser, sizeof(mqttUser));
  loadString("mqttPass", mqttPass, sizeof(mqttPass));
  loadString("otaPass", otaPass, sizeof(otaPass));
  if (!strlen(mqttPort)) strlcpy(mqttPort, "1883", sizeof(mqttPort));
  mqttEnabled = strlen(mqttHost) > 0;
}

static void setupPortal() {
  pHost.setValue(mqttHost, 64);
  pPort.setValue(mqttPort, 5);
  pUser.setValue(mqttUser, 32);
  pPass.setValue(mqttPass, 64);
  pOta.setValue(otaPass, 32);
  wm.addParameter(&pHost);
  wm.addParameter(&pPort);
  wm.addParameter(&pUser);
  wm.addParameter(&pPass);
  wm.addParameter(&pOta);

  wm.setTitle(g_deviceName);
  wm.setHostname(g_hostname);
  wm.setConfigPortalBlocking(false);
  wm.setParamsPage(true);                        // MQTT/OTA auf eigener Seite "Setup"
  static std::vector<const char *> menu = {"wifi", "param", "sep", "exit"};
  wm.setMenu(menu);
  wm.setSaveParamsCallback([]() {
    prefs.putString("mqttHost", pHost.getValue());
    prefs.putString("mqttPort", pPort.getValue());
    prefs.putString("mqttUser", pUser.getValue());
    prefs.putString("mqttPass", pPass.getValue());
    prefs.putString("otaPass", pOta.getValue());
    // Bei der Ersteinrichtung folgt noch das WLAN; sonst gleich neu starten
    if (wm.getWiFiIsSaved()) g_restartAt = millis() + 2000;
  });
  wm.setSaveConfigCallback([]() { g_restartAt = millis() + 2000; });   // WLAN gespeichert
}

// Sechsstellige Kennung, einmal pro Geraet und dauerhaft gespeichert.
// Haengt an WLAN-Name, Einrichtungs-Hotspot, MQTT und Home Assistant.
static void loadIdentity() {
  uint32_t n = prefs.getUInt("devid", 0);
  if (n < 100000 || n > 999999) {
    n = 100000 + (esp_random() % 900000);
    prefs.putUInt("devid", n);
  }
  snprintf(g_id, sizeof(g_id), "%lu", static_cast<unsigned long>(n));
  snprintf(g_hostname, sizeof(g_hostname), HOSTNAME "-%s", g_id);
  snprintf(g_apName, sizeof(g_apName), SETUP_AP_NAME "-%s", g_id);
  snprintf(g_deviceName, sizeof(g_deviceName), DEVICE_NAME " %s", g_id);
  snprintf(uid, sizeof(uid), "doomsday_radio_%s", g_id);
  snprintf(base, sizeof(base), HOSTNAME "-%s", g_id);
}

static void setupOta() {
  ArduinoOTA.setHostname(g_hostname);
  if (!strlen(otaPass)) return;                  // ohne Passwort kein OTA
  ArduinoOTA.setPassword(otaPass);
  ArduinoOTA.onStart([]() { g_otaActive = true; });   // Wiedergabe pausiert waehrend des Updates
  ArduinoOTA.onError([](ota_error_t) { g_otaActive = false; });
  ArduinoOTA.begin();
}

void setup() {
  pinMode(LED_BUILTIN, OUTPUT);
  digitalWrite(LED_BUILTIN, LOW);
  pinMode(BUTTON_PIN, INPUT_PULLUP);
  pinMode(EXT_BUTTON_PIN, INPUT_PULLUP);
  ledcAttach(EXT_LED_PIN, 5000, 12);   // 5 kHz, 12 Bit: flimmerfrei und fein abgestuft

  Serial.begin(115200);

  g_titleMutex = xSemaphoreCreateMutex();

  prefs.begin("radio");
  g_wantPlay = prefs.getBool("on", DEFAULT_ON);
  g_volume = prefs.getUChar("vol", DEFAULT_VOLUME);
  g_output = min<uint8_t>(prefs.getUChar("out", DEFAULT_OUTPUT), 2);
  loadSettings();
  loadIdentity();
  Serial.printf("\n%s, Firmware %s\n", g_deviceName, FW_VERSION);
  Serial.printf("[id] %s, WLAN %s, Hotspot %s\n", g_id, g_hostname, g_apName);

  WiFi.mode(WIFI_STA);
  setupPortal();
  WiFi.onEvent(onWifiEvent);
  WiFi.setHostname(g_hostname);
  WiFi.setSleep(false);            // stabileres Streaming
  WiFi.setAutoReconnect(true);
  if (wm.getWiFiIsSaved()) {
    // Bekanntes WLAN: immer wieder verbinden, nie von selbst in den Hotspot
    // wechseln (z.B. wenn der Router nach einem Stromausfall laenger braucht).
    WiFi.begin();
  } else {
    startSetupPortal(false);
  }

  if (mqttEnabled) {
    mqtt.setServer(mqttHost, atoi(mqttPort));
    mqtt.setCallback(onMqttMessage);
    mqtt.setBufferSize(1024);      // Discovery-Nachrichten sind groesser als der Standardpuffer
    mqtt.setSocketTimeout(3);
    net.setConnectionTimeout(3000);
  }

  if (!psramFound()) Serial.println("[warn] kein PSRAM gefunden, Audio-Puffer evtl. zu klein");

  if (initDac()) {
    speakerAmp(false);
    Audio::audio_info_callback = onAudioInfo;
    audio.setPinout(I2S_BCLK, I2S_LRCLK, I2S_DOUT);
    audio.setVolumeSteps(100);     // Lautstaerke in Prozent
    audio.forceMono(MONO_OUTPUT);
    audio.setConnectionTimeout(2000, 5000);
    xTaskCreatePinnedToCore(audioTask, "radio", 16384, nullptr, 2, nullptr, 1);
  } else {
    g_status = Status::Error;      // LED: Doppelblitz, Status in HA: "Fehler"
  }
}

void loop() {
  static bool otaReady = false;

  handleButtons();
  updateLeds();
  wm.process();

  if (g_restartAt && (int32_t)(millis() - g_restartAt) >= 0) {
    Serial.println("[setup] Einstellungen gespeichert, Neustart");
    ESP.restart();
  }

  if (WiFi.status() == WL_CONNECTED) {
    if (!otaReady) {
      Serial.printf("[wifi] verbunden, IP %s\n", WiFi.localIP().toString().c_str());
      setupOta();
      otaReady = true;
    }
    if (strlen(otaPass)) ArduinoOTA.handle();
    if (mqttEnabled) handleMqtt();
  }
  delay(5);
}
