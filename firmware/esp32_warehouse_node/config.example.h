// Copy this file to config.h and fill in your values. config.h is git-ignored.
#pragma once

#define WIFI_SSID      "your-wifi-name"
#define WIFI_PASSWORD  "your-wifi-password"

#define MQTT_HOST      "192.168.1.10"   // PC / Raspberry Pi running Mosquitto
#define MQTT_PORT      1883
#define MQTT_USER      ""               // leave empty if the broker allows anonymous
#define MQTT_PASS      ""

#define DEVICE_ID      "wh01"           // topics: warehouse/<DEVICE_ID>/...

// ---- Pins (ESP32 DevKit) ----
#define PIN_SDA        21               // SHT31 + LCD share the I2C bus
#define PIN_SCL        22
#define PIN_MQ135      34               // analog input (ADC1, input only)
#define PIN_PIR        27
#define PIN_REED       26               // other side of reed switch to GND
#define PIN_RELAY      25               // fan relay
#define PIN_BUZZER     33

#define RELAY_ACTIVE_LOW   1            // most relay modules are active-LOW
#define LCD_I2C_ADDR       0x27         // try 0x3F if the LCD stays blank
#define SHT31_I2C_ADDR     0x44

// ---- Safety limits (tune for your demo) ----
#define TEMP_LIMIT_C       35.0f
#define TEMP_HYST_C        2.0f
#define HUM_LIMIT_PCT      80.0f
#define HUM_HYST_PCT       5.0f
#define AIR_LIMIT_RAW      2200         // MQ-135 raw ADC counts: calibrate in clean air first
#define AIR_HYST_RAW       200
#define AIR_WARMUP_MS      120000UL     // 2 minutes
