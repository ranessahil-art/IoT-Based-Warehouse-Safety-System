/*
 * IoT-Based Warehouse Safety Monitoring - ESP32 node (lab prototype)
 *
 * Sensors : SHT31 (temp/humidity, I2C), MQ-135 (air quality, analog), PIR (motion),
 *           reed switch + magnet (door)
 * Outputs : relay -> exhaust fan, buzzer, 16x2 I2C LCD
 *
 * Safety actions run LOCALLY on the ESP32, so the fan and buzzer still work when
 * Wi-Fi or the MQTT broker is down. MQTT is used for reporting and remote control.
 *
 * Topics (DEVICE_ID = wh01):
 *   warehouse/wh01/telemetry   JSON readings + state            (published every 2 s and on change)
 *   warehouse/wh01/status      "online" / "offline"             (retained, Last Will)
 *   warehouse/wh01/cmd/fan     ON | OFF                         (subscribed)
 *   warehouse/wh01/ack         JSON confirmation of fan state   (published)
 *
 * Libraries (Library Manager):
 *   PubSubClient (Nick O'Leary), Adafruit SHT31 Library (+ Adafruit BusIO),
 *   LiquidCrystal I2C (Frank de Brabander), ArduinoJson (v7)
 */
#include <WiFi.h>
#include <Wire.h>
#include <PubSubClient.h>
#include <Adafruit_SHT31.h>
#include <LiquidCrystal_I2C.h>
#include <ArduinoJson.h>
#include "config.h"
#include "control_logic.h"

// ---------- topics ----------
static const char *T_TELEMETRY = "warehouse/" DEVICE_ID "/telemetry";
static const char *T_STATUS    = "warehouse/" DEVICE_ID "/status";
static const char *T_CMD_FAN   = "warehouse/" DEVICE_ID "/cmd/fan";
static const char *T_ACK       = "warehouse/" DEVICE_ID "/ack";

// ---------- objects ----------
WiFiClient          wifiClient;
PubSubClient        mqtt(wifiClient);
Adafruit_SHT31      sht31;
LiquidCrystal_I2C   lcd(LCD_I2C_ADDR, 16, 2);

// ---------- state ----------
static const Limits LIMITS = {
  TEMP_LIMIT_C, TEMP_HYST_C, HUM_LIMIT_PCT, HUM_HYST_PCT, AIR_LIMIT_RAW, AIR_HYST_RAW, AIR_WARMUP_MS
};
static AlarmState alarmState = {false, false, false, false};
static DoorState  doorState  = {false, 0};

static float    temperature = NAN, humidity = NAN;
static int      airRaw = 0;
static bool     doorOpen = false, motion = false;
static bool     fanOn = false, buzzerOn = false, remoteFan = false, shtOk = false;
static uint32_t doorOpenSec = 0;

static uint32_t lastSense = 0, lastPublish = 0, lastLcd = 0, lastWifiTry = 0, lastMqttTry = 0;
static bool     publishNow = false;

// ---------- helpers ----------
static void setRelay(bool on)
{
  digitalWrite(PIN_RELAY, (RELAY_ACTIVE_LOW ? !on : on) ? HIGH : LOW);
}

static int readAirAveraged()
{
  long sum = 0;
  for (int i = 0; i < 16; i++) { sum += analogRead(PIN_MQ135); delay(2); }
  return (int)(sum / 16);
}

static void publishAck(const char *source)
{
  if (!mqtt.connected()) return;
  JsonDocument d;
  d["fan"] = fanOn ? "ON" : "OFF";
  d["source"] = source;                              // "remote" or "auto"
  d["locked_by_alarm"] = alarmState.alarm && !remoteFan;
  char buf[128];
  serializeJson(d, buf, sizeof buf);
  mqtt.publish(T_ACK, buf);
}

static void applyOutputs(const char *ackSource)
{
  bool newFan = fan_decide(alarmState.alarm, remoteFan);
  bool changed = (newFan != fanOn);
  fanOn = newFan;
  buzzerOn = alarmState.alarm;
  setRelay(fanOn);
  digitalWrite(PIN_BUZZER, buzzerOn ? HIGH : LOW);
  if (changed) { publishNow = true; publishAck(ackSource); }
}

// ---------- MQTT ----------
static void onMqttMessage(char *topic, byte *payload, unsigned int len)
{
  if (strcmp(topic, T_CMD_FAN) != 0) return;
  String cmd;
  for (unsigned int i = 0; i < len; i++) cmd += (char)payload[i];
  cmd.trim(); cmd.toUpperCase();

  if (cmd == "ON" || cmd == "1")       remoteFan = true;
  else if (cmd == "OFF" || cmd == "0") remoteFan = false;
  else { Serial.printf("[MQTT] ignored command: %s\n", cmd.c_str()); return; }

  Serial.printf("[MQTT] fan command: %s\n", cmd.c_str());
  bool before = fanOn;
  applyOutputs("remote");
  if (fanOn == before) publishAck("remote");          // state unchanged (e.g. OFF blocked by alarm): still confirm
}

static void ensureWifi()
{
  if (WiFi.status() == WL_CONNECTED) return;
  if (lastWifiTry != 0 && millis() - lastWifiTry < 5000) return;
  lastWifiTry = millis();
  Serial.println("[WiFi] connecting...");
  WiFi.mode(WIFI_STA);
  WiFi.begin(WIFI_SSID, WIFI_PASSWORD);
}

static void ensureMqtt()
{
  if (WiFi.status() != WL_CONNECTED || mqtt.connected()) return;
  if (lastMqttTry != 0 && millis() - lastMqttTry < 3000) return;
  lastMqttTry = millis();

  String id = String("esp32-") + DEVICE_ID + "-" + String((uint32_t)ESP.getEfuseMac(), HEX);
  bool ok = (strlen(MQTT_USER) > 0)
      ? mqtt.connect(id.c_str(), MQTT_USER, MQTT_PASS, T_STATUS, 1, true, "offline")
      : mqtt.connect(id.c_str(), nullptr, nullptr, T_STATUS, 1, true, "offline");
  if (ok) {
    Serial.println("[MQTT] connected");
    mqtt.publish(T_STATUS, "online", true);           // retained
    mqtt.subscribe(T_CMD_FAN, 1);
    publishNow = true;
  } else {
    Serial.printf("[MQTT] failed rc=%d\n", mqtt.state());
  }
}

static void publishTelemetry()
{
  if (!mqtt.connected()) return;
  JsonDocument d;
  if (isnan(temperature)) d["temp_c"] = nullptr; else d["temp_c"] = roundf(temperature * 10) / 10;
  if (isnan(humidity))    d["humidity"] = nullptr; else d["humidity"] = roundf(humidity * 10) / 10;
  d["air_raw"]       = airRaw;
  d["door_open"]     = doorOpen;
  d["door_open_sec"] = doorOpenSec;
  d["motion"]        = motion;
  d["fan"]           = fanOn;
  d["buzzer"]        = buzzerOn;
  d["alarm"]         = alarmState.alarm;
  d["alarm_temp"]    = alarmState.temp_hi;
  d["alarm_hum"]     = alarmState.hum_hi;
  d["alarm_air"]     = alarmState.air_hi;
  d["uptime_s"]      = millis() / 1000;
  char buf[320];
  size_t n = serializeJson(d, buf, sizeof buf);
  mqtt.publish(T_TELEMETRY, (const uint8_t *)buf, n, false);
}

// ---------- LCD (two pages, switches every 3 s) ----------
static void updateLcd()
{
  char l1[17], l2[17];
  bool page2 = (millis() / 3000) % 2;
  if (!page2) {
    if (isnan(temperature)) snprintf(l1, sizeof l1, "T:--.-C H:--%%");
    else snprintf(l1, sizeof l1, "T:%.1fC H:%.0f%%", temperature, humidity);
    snprintf(l2, sizeof l2, "Air:%d", airRaw);
  } else {
    snprintf(l1, sizeof l1, "Door:%s Mot:%s", doorOpen ? "OPEN" : "SHUT", motion ? "Y" : "N");
    snprintf(l2, sizeof l2, "Fan:%s %s", fanOn ? "ON " : "OFF", alarmState.alarm ? "ALARM" : "OK");
  }
  lcd.setCursor(0, 0); lcd.printf("%-16s", l1);
  lcd.setCursor(0, 1); lcd.printf("%-16s", l2);
}

// ---------- setup / loop ----------
void setup()
{
  Serial.begin(115200);

  pinMode(PIN_PIR, INPUT);
  pinMode(PIN_REED, INPUT_PULLUP);                    // reed closes to GND when magnet is near
  pinMode(PIN_RELAY, OUTPUT);
  pinMode(PIN_BUZZER, OUTPUT);
  setRelay(false);
  digitalWrite(PIN_BUZZER, LOW);
  analogReadResolution(12);                           // 0..4095

  Wire.begin(PIN_SDA, PIN_SCL);
  lcd.init(); lcd.backlight();
  lcd.setCursor(0, 0); lcd.print("Warehouse node");
  lcd.setCursor(0, 1); lcd.print("Starting...");

  shtOk = sht31.begin(SHT31_I2C_ADDR);
  if (!shtOk) Serial.println("[SHT31] not found - check wiring");

  mqtt.setServer(MQTT_HOST, MQTT_PORT);
  mqtt.setCallback(onMqttMessage);
  mqtt.setBufferSize(512);
  mqtt.setKeepAlive(15);
  ensureWifi();
}

void loop()
{
  ensureWifi();                                       // non-blocking: safety logic below keeps running offline
  ensureMqtt();
  mqtt.loop();

  uint32_t now = millis();

  if (now - lastSense >= 1000) {
    lastSense = now;

    float t = shtOk ? sht31.readTemperature() : NAN;
    float h = shtOk ? sht31.readHumidity() : NAN;
    temperature = t; humidity = h;                    // NaN if the read failed
    airRaw = readAirAveraged();

    bool prevDoor = doorOpen, prevMotion = motion, prevAlarm = alarmState.alarm;
    doorOpen = (digitalRead(PIN_REED) == HIGH);       // HIGH = contacts open = door open
    motion   = (digitalRead(PIN_PIR) == HIGH);
    doorOpenSec = door_update(&doorState, doorOpen, now);

    alarm_update(&alarmState, &LIMITS, temperature, humidity, airRaw, now);
    applyOutputs("auto");

    if (doorOpen != prevDoor || motion != prevMotion || alarmState.alarm != prevAlarm) publishNow = true;
    updateLcd();
  }

  if (publishNow || now - lastPublish >= 2000) {
    lastPublish = now;
    publishNow = false;
    publishTelemetry();
  }
}
