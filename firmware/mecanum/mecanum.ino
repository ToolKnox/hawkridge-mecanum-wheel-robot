// Mecanum Wheel Robot firmware - ESP32-S3-DevKitC-1 (FQBN esp32:esp32:esp32s3), docs/firmware-spec.md.
// Copyright (c) 2026 Hawkridge. MIT licence, see firmware/LICENSE.
//
// This file only maps pins, ADC, LEDC, Wi-Fi, the web server and NVS. Every decision is made in mecanum_logic.h
// (host-tested). Core 1 (loop): 5 ms control step + USB-UART console. Core 0 (web task): access point + web page.
#include <Arduino.h>
#include <Preferences.h>
#include <WebServer.h>
#include <WiFi.h>
#include <esp_random.h>
#include <esp_task_wdt.h>

#include "config.h"
#include "mecanum_logic.h"
#include "pins.h"
#include "web_page.h"

static mw::Robot robot;
static SemaphoreHandle_t robotLock;
static Preferences prefs;
static WebServer server(80);
static volatile bool apRestart = true;
static uint32_t nextUs;
static uint8_t lastRgb[3] = {1, 1, 1};

static const char* NVS_NS = "mecanum";

static void driveMotor(const int p[3], int16_t duty, bool brake) {
  if (brake) {
    digitalWrite(p[0], HIGH); digitalWrite(p[1], HIGH); ledcWrite(p[2], DUTY_FULL);
  } else if (duty > 0) {
    digitalWrite(p[0], HIGH); digitalWrite(p[1], LOW); ledcWrite(p[2], (uint32_t)duty);
  } else if (duty < 0) {
    digitalWrite(p[0], LOW); digitalWrite(p[1], HIGH); ledcWrite(p[2], (uint32_t)(-duty));
  } else {
    ledcWrite(p[2], 0); digitalWrite(p[0], LOW); digitalWrite(p[1], LOW);  // coast
  }
}

static void writeOutputs(const mw::Outputs& o) {
  if (!o.stby) digitalWrite(PIN_STBY, LOW);  // disable first, then set the bridges
  for (int i = 0; i < 4; i++) driveMotor(WHEEL_PINS[i], o.duty[i], o.brake[i]);
  if (o.stby) digitalWrite(PIN_STBY, HIGH);
  uint8_t c[3] = {(uint8_t)(o.r * RGB_BRIGHT / 255), (uint8_t)(o.g * RGB_BRIGHT / 255),
                  (uint8_t)(o.b * RGB_BRIGHT / 255)};
  if (memcmp(c, lastRgb, 3)) { rgbLedWrite(PIN_RGB, c[0], c[1], c[2]); memcpy(lastRgb, c, 3); }
}

static void loadStored() {
  prefs.begin(NVS_NS, true);
  mw::Settings s;
  if (prefs.getBytes("set", &s, sizeof(s)) == sizeof(s)) robot.loadSettings(s);  // checked, ignored if invalid
  robot.loadWifi(prefs.getString("wifi", "").c_str());
  prefs.end();
}

// Runs only after `save` or `wifi` (never in the control loop's normal path).
static void saveStored(uint8_t bits, const mw::Settings& s, const char* wifi) {
  prefs.begin(NVS_NS, false);
  if (bits & mw::SAVE_SETTINGS) prefs.putBytes("set", &s, sizeof(s));
  if (bits & mw::SAVE_WIFI) prefs.putString("wifi", wifi);
  prefs.end();
}

// ---- web (core 0)
static void api(const char* path, const String& query, const String& body) {
  static char reply[440];
  xSemaphoreTake(robotLock, portMAX_DELAY);
  const char* j = robot.api(millis(), path, query.c_str(), body.c_str(), esp_random());
  strncpy(reply, j, sizeof(reply) - 1);
  reply[sizeof(reply) - 1] = 0;
  xSemaphoreGive(robotLock);
  server.send(200, "application/json", reply);
}

static String args(const char* const* keys, int n) {
  String q;
  for (int i = 0; i < n; i++) {
    if (i) q += '&';
    q += keys[i];
    q += '=';
    q += server.arg(keys[i]);
  }
  return q;
}

static void restartAp(bool& apOn) {
  char pass[64];
  xSemaphoreTake(robotLock, portMAX_DELAY);
  strncpy(pass, robot.wifiPassword(), sizeof(pass) - 1);
  pass[sizeof(pass) - 1] = 0;
  xSemaphoreGive(robotLock);
  if (apOn) { server.stop(); WiFi.softAPdisconnect(true); WiFi.mode(WIFI_OFF); apOn = false; }
  if (pass[0]) {  // no default password: the access point runs only after "wifi <password>" on the console
    uint64_t mac = ESP.getEfuseMac();
    char ssid[16];
    snprintf(ssid, sizeof(ssid), "Mecanum-%02X%02X", (unsigned)((mac >> 32) & 0xff), (unsigned)((mac >> 40) & 0xff));
    WiFi.mode(WIFI_AP);
    if (WiFi.softAP(ssid, pass)) {
      server.begin();
      apOn = true;
      Serial.printf("wifi access point %s, page http://192.168.4.1/\n", ssid);  // never the password
    }
  } else {
    Serial.println("wifi off (set a password with: wifi <password>)");
  }
  memset(pass, 0, sizeof(pass));
}

static void webTask(void*) {
  static const char* const DRIVE_KEYS[] = {"f", "r", "t", "s", "k"};
  static const char* const TOKEN_KEY[] = {"k"};
  bool apOn = false;
  server.on("/", HTTP_GET, [] { server.send(200, "text/html", WEB_PAGE); });
  server.on("/api/status", HTTP_GET, [] { api("/api/status", "", ""); });
  server.on("/api/arm", HTTP_POST, [] { api("/api/arm", "", ""); });
  server.on("/api/drive", HTTP_GET, [] { api("/api/drive", args(DRIVE_KEYS, 5), ""); });
  server.on("/api/disarm", HTTP_POST, [] { api("/api/disarm", args(TOKEN_KEY, 1), ""); });
  server.on("/api/stop", HTTP_POST, [] { api("/api/stop", "", ""); });
  server.on("/api/cmd", HTTP_POST, [] { api("/api/cmd", "", server.arg("plain")); });
  server.on("/api/set", HTTP_POST, [] { api("/api/set", "", server.arg("plain")); });
  server.onNotFound([] { server.send(404, "text/plain", "not found"); });
  for (;;) {
    if (apRestart) { apRestart = false; restartAp(apOn); }
    if (apOn) server.handleClient();
    vTaskDelay(pdMS_TO_TICKS(2));
  }
}

// ---- setup / loop (core 1)
void setup() {
  // Safe state first (spec section 2): both drivers disabled, all INx LOW, PWM attached at duty 0.
  pinMode(PIN_STBY, OUTPUT);
  digitalWrite(PIN_STBY, LOW);
  for (int i = 0; i < 4; i++) {
    for (int k = 0; k < 3; k++) { pinMode(WHEEL_PINS[i][k], OUTPUT); digitalWrite(WHEEL_PINS[i][k], LOW); }
    ledcAttach(WHEEL_PINS[i][2], PWM_HZ, PWM_BITS);
    ledcWrite(WHEEL_PINS[i][2], 0);
  }
  rgbLedWrite(PIN_RGB, 0, 0, 0);

  Serial.setTxBufferSize(1024);
  Serial.begin(115200);
  analogReadResolution(12);
  analogSetPinAttenuation(PIN_VBAT, ADC_11db);

  robotLock = xSemaphoreCreateMutex();
  robot.begin(millis());
  loadStored();
  Serial.println("mecanum-wheel-robot ready, type help");

  xTaskCreatePinnedToCore(webTask, "web", 6144, nullptr, 1, nullptr, 0);

  // Task watchdog on the loop task: 1 s, panic = reset (the robot then boots disarmed in IDLE).
  esp_task_wdt_config_t wdt = {.timeout_ms = 1000, .idle_core_mask = 0, .trigger_panic = true};
  if (esp_task_wdt_reconfigure(&wdt) != ESP_OK) esp_task_wdt_init(&wdt);
  esp_task_wdt_add(nullptr);
  nextUs = micros();
}

void loop() {
  uint32_t us = micros();
  if ((int32_t)(us - nextUs) < 0) return;
  nextUs += LOOP_MS * 1000u;
  if ((uint32_t)(us - nextUs) > 20000u) nextUs = us + LOOP_MS * 1000u;  // resync after a long stall

  mw::Inputs in;
  in.vbatPinMv = (uint16_t)analogReadMilliVolts(PIN_VBAT);

  char reply[140] = "", event[40] = "";
  static mw::Settings set;
  static char wifi[64];

  xSemaphoreTake(robotLock, portMAX_DELAY);
  uint32_t now = millis();
  mw::Outputs o = robot.tick(now, in);
  while (Serial.available() > 0) {
    robot.feed(now, (char)Serial.read());
    if (robot.reply()) {  // one reply per line; print it before the next line is parsed
      strncpy(reply, robot.reply(), sizeof(reply) - 1);
      robot.clearReply();
      xSemaphoreGive(robotLock);
      Serial.println(reply);
      reply[0] = 0;
      xSemaphoreTake(robotLock, portMAX_DELAY);
    }
  }
  if (robot.event()) { strncpy(event, robot.event(), sizeof(event) - 1); robot.clearEvent(); }
  uint8_t bits = robot.takeSave();
  if (bits) {
    set = robot.settings();
    strncpy(wifi, robot.wifiPassword(), sizeof(wifi) - 1);
  }
  xSemaphoreGive(robotLock);

  writeOutputs(o);
  if (event[0]) Serial.println(event);
  if (bits) {
    saveStored(bits, set, wifi);
    memset(wifi, 0, sizeof(wifi));
    if (bits & mw::SAVE_WIFI) apRestart = true;
  }
  esp_task_wdt_reset();
}
