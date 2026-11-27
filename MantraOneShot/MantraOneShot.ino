#include <ArduinoJson.h>
#include <AudioFileSourceLittleFS.h>
#include <AudioGeneratorMP3.h>
#include <AudioOutputI2S.h>
#include <ESP8266WebServer.h>
#include <ESP8266WiFi.h>
#include <LittleFS.h>
#include <sys/time.h>

constexpr char trackPath[] = "/mantra.mp3";
constexpr char settingsPath[] = "/schedule.json";
constexpr char setupPassword[] = "mantra-0720";
constexpr time_t validEpoch = 1700000000;

struct Schedule {
  int morning = 7 * 60;
  int evening = 19 * 60;
  int interval = 0;
  int utcOffset = 330;
  bool enabled = true;
};

Schedule schedule;
AudioFileSourceLittleFS track;
AudioGeneratorMP3 decoder;
AudioOutputI2S dac;
ESP8266WebServer web(80);
bool storageReady;
bool setupNetwork;
bool homeConnected;
unsigned long wifiStarted;
long lastPlayedMinute = -1;

bool validSchedule(const Schedule &value) {
  return value.morning >= 0 && value.morning < 1440 &&
         value.evening >= 0 && value.evening < 1440 &&
         value.interval >= 0 && value.interval <= 1440 &&
         value.utcOffset >= -720 && value.utcOffset <= 840;
}

void loadSchedule() {
  File file = LittleFS.open(settingsPath, "r");
  JsonDocument doc;
  if (!file || deserializeJson(doc, file)) return;
  Schedule saved;
  saved.morning = doc["morning"] | saved.morning;
  saved.evening = doc["evening"] | saved.evening;
  saved.interval = doc["interval"] | saved.interval;
  saved.utcOffset = doc["utcOffset"] | saved.utcOffset;
  saved.enabled = doc["enabled"] | saved.enabled;
  if (validSchedule(saved)) schedule = saved;
}

bool saveSchedule(const Schedule &value) {
  if (!storageReady) return false;
  File file = LittleFS.open("/schedule.tmp", "w");
  if (!file) return false;
  JsonDocument doc;
  doc["morning"] = value.morning;
  doc["evening"] = value.evening;
  doc["interval"] = value.interval;
  doc["utcOffset"] = value.utcOffset;
  doc["enabled"] = value.enabled;
  const size_t written = serializeJson(doc, file);
  file.close();
  return written == measureJson(doc) && LittleFS.rename("/schedule.tmp", settingsPath);
}

bool playTrack() {
  if (decoder.isRunning()) return true;
  if (!storageReady || !track.open(trackPath)) return false;
  if (!decoder.begin(&track, &dac)) {
    track.close();
    return false;
  }
  Serial.printf("Playback started (%lu bytes)\n", static_cast<unsigned long>(track.getSize()));
  return true;
}

void checkSchedule() {
  const time_t now = time(nullptr);
  if (!schedule.enabled || now < validEpoch) return;
  const long localMinute = now / 60 + schedule.utcOffset;
  const int minute = localMinute % 1440;
  const int elapsed = minute - schedule.morning;
  const bool due = schedule.interval == 0
      ? minute == schedule.morning || minute == schedule.evening
      : elapsed >= 0 && elapsed % schedule.interval == 0;
  if (!due || localMinute <= lastPlayedMinute || decoder.isRunning()) return;
  lastPlayedMinute = localMinute;
  if (!playTrack()) Serial.println("Scheduled playback could not open the track");
}

String formatMinute(int minute) {
  char text[6];
  snprintf(text, sizeof(text), "%02d:%02d", minute / 60, minute % 60);
  return text;
}

int parseMinute(const String &value) {
  if (value.length() != 5 || value[2] != ':') return -1;
  for (int position : {0, 1, 3, 4}) {
    if (!isDigit(value[position])) return -1;
  }
  const int hour = value.substring(0, 2).toInt();
  const int minute = value.substring(3).toInt();
  return hour < 24 && minute < 60 ? hour * 60 + minute : -1;
}

bool parseNumber(const String &text, long &value) {
  if (text.isEmpty() || text.length() > 10) return false;
  char *end;
  errno = 0;
  value = strtol(text.c_str(), &end, 10);
  return errno == 0 && end != text.c_str() && *end == '\0';
}

void redirectHome() {
  web.sendHeader("Location", "/");
  web.send(303);
}

void showHome() {
  String page;
  page.reserve(2700);
  page += F("<!doctype html><html lang='en'><meta charset='utf-8'>"
            "<meta name='viewport' content='width=device-width,initial-scale=1'>"
            "<title>Mantra player</title><style>"
            "body{font:1rem system-ui;max-width:36rem;margin:2rem auto;padding:0 1rem}"
            "label{display:block;margin:1rem 0}button,input{font:inherit}"
            "</style><h1>Mantra player</h1><p>Playback: ");
  page += decoder.isRunning() ? "Playing" : "Idle";
  page += F(" · Local time: ");
  const time_t now = time(nullptr);
  page += now >= validEpoch ? formatMinute((now / 60 + schedule.utcOffset) % 1440)
                            : String("Waiting for clock");
  page += F("</p><form method='post'><button formaction='/play'>Play once</button> "
            "<button formaction='/stop'>Stop</button></form>"
            "<h2>Schedule</h2><form method='post' action='/schedule'>"
            "<label><input type='checkbox' name='enabled' ");
  if (schedule.enabled) page += F("checked");
  page += F("> Enable automatic playback</label>"
            "<label>First time <input required type='time' name='morning' value='");
  page += formatMinute(schedule.morning);
  page += F("'></label><label>Second time <input required type='time' name='evening' value='");
  page += formatMinute(schedule.evening);
  page += F("'></label><label>Repeat interval in minutes (0 uses both times) "
            "<input required type='number' min='0' max='1440' name='interval' value='");
  page += schedule.interval;
  page += F("'></label><label>UTC offset in minutes "
            "<input required type='number' min='-720' max='840' name='offset' value='");
  page += schedule.utcOffset;
  page += F("'></label><button>Save schedule</button></form>"
            "<form method='post' action='/clock' "
            "onsubmit='this.elements.epoch.value=Math.floor(Date.now()/1000)'>"
            "<input type='hidden' name='epoch'><p><button>Set clock from this device</button></p></form>");
  if (setupNetwork) {
    page += F("<h2>Home Wi-Fi</h2><form method='post' action='/wifi'>"
              "<label>Network name <input required name='ssid' maxlength='32'></label>"
              "<label>Password <input type='password' name='password' maxlength='63'></label>"
              "<button>Connect</button></form>");
  }
  page += F("</html>");
  web.send(200, "text/html; charset=utf-8", page);
}

void updateSchedule() {
  Schedule edited;
  edited.morning = parseMinute(web.arg("morning"));
  edited.evening = parseMinute(web.arg("evening"));
  long interval, offset;
  if (!parseNumber(web.arg("interval"), interval) || !parseNumber(web.arg("offset"), offset)) {
    web.send(400, "text/plain", "Invalid interval or UTC offset.");
    return;
  }
  edited.interval = interval;
  edited.utcOffset = offset;
  edited.enabled = web.hasArg("enabled");
  if (!validSchedule(edited)) {
    web.send(400, "text/plain", "Schedule values out of range.");
  } else if (!saveSchedule(edited)) {
    web.send(500, "text/plain", "Could not save schedule to flash.");
  } else {
    schedule = edited;
    redirectHome();
  }
}

void startSetupNetwork() {
  WiFi.mode(WIFI_AP_STA);
  setupNetwork = WiFi.softAP("Mantra-OneShot", setupPassword);
  if (setupNetwork) Serial.println("Setup Wi-Fi: Mantra-OneShot, http://192.168.4.1");
}

void checkWiFi() {
  const bool connected = WiFi.status() == WL_CONNECTED;
  if (connected && !homeConnected) {
    configTime(0, 0, "pool.ntp.org", "time.nist.gov");
    Serial.printf("Home Wi-Fi: http://%s\n", WiFi.localIP().toString().c_str());
    if (setupNetwork) {
      WiFi.softAPdisconnect(true);
      setupNetwork = false;
    }
  } else if (!connected && !setupNetwork && millis() - wifiStarted >= 15000) {
    startSetupNetwork();
    wifiStarted = millis();
  }
  homeConnected = connected;
}

void setup() {
  Serial.begin(115200);
  Serial.printf("\nMantra OneShot boot: %s\n", ESP.getResetReason().c_str());
  LittleFSConfig config;
  config.setAutoFormat(false);
  LittleFS.setConfig(config);
  storageReady = LittleFS.begin();
  if (storageReady) loadSchedule();
  Serial.printf("Track: %s\n", storageReady && LittleFS.exists(trackPath) ? "ready" : "missing");
  WiFi.persistent(false);
  WiFi.mode(WIFI_STA);
  WiFi.setAutoReconnect(true);
  if (WiFi.SSID().isEmpty()) {
    startSetupNetwork();
  } else {
    WiFi.begin();
  }
  wifiStarted = millis();

  web.on("/", HTTP_GET, showHome);
  web.on("/schedule", HTTP_POST, updateSchedule);
  web.on("/clock", HTTP_POST, [] {
    long epoch;
    if (!parseNumber(web.arg("epoch"), epoch) || epoch < validEpoch) {
      web.send(400, "text/plain", "Invalid clock value.");
      return;
    }
    const timeval clock = {epoch, 0};
    settimeofday(&clock, nullptr);
    redirectHome();
  });
  web.on("/play", HTTP_POST, [] {
    if (playTrack()) redirectHome();
    else web.send(503, "text/plain", "Unable to start the MP3.");
  });
  web.on("/stop", HTTP_POST, [] {
    if (decoder.isRunning()) {
      decoder.stop();
      Serial.println("Playback stopped");
    }
    redirectHome();
  });
  web.on("/wifi", HTTP_POST, [] {
    const String ssid = web.arg("ssid");
    const String password = web.arg("password");
    if (!setupNetwork || web.client().localIP() != WiFi.softAPIP()) {
      web.send(403, "text/plain", "Use the setup Wi-Fi to change networks.");
      return;
    }
    if (ssid.isEmpty() || ssid.length() > 32 || password.length() > 63 ||
        (!password.isEmpty() && password.length() < 8)) {
      web.send(400, "text/plain", "Invalid Wi-Fi name or password length.");
      return;
    }
    web.send(200, "text/plain", "Connecting. Rejoin your home Wi-Fi and use the player IP shown on serial or in your router.");
    WiFi.persistent(true);
    WiFi.begin(ssid.c_str(), password.c_str());
    WiFi.persistent(false);
  });
  web.begin();
}

void loop() {
  if (decoder.isRunning() && !decoder.loop()) {
    if (decoder.isRunning()) decoder.stop();
    Serial.println("Playback ended");
  }
  web.handleClient();
  checkWiFi();
  checkSchedule();
}
