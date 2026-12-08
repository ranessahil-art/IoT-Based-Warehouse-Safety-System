# IoT-Based Warehouse Safety Monitoring

An ESP32 monitoring node that tracks **temperature, humidity, air quality, door status and motion**, switches a
**fan and buzzer automatically** when readings cross safe limits (even without internet), and reports to a
low-code **Node-RED** dashboard over **MQTT**, with PostgreSQL storage and email alerts.

> Lab prototype built to demonstrate the concept on a breadboard. It is not a certified safety system.

## Architecture

```
 SHT31 ─ I2C ┐
 MQ-135 ─ ADC┤                       ┌───────────────────────────┐
 PIR ─ GPIO  ├──▶ ESP32 firmware ────┤ local safety logic        │──▶ relay + fan, buzzer, LCD
 Reed ─ GPIO ┘   (Arduino C++)       └───────────────────────────┘
                     │  Wi-Fi / MQTT
               ┌─────▼─────┐      ┌───────────────────────────────┐      ┌────────────┐
               │ Mosquitto │─────▶│ Node-RED (low-code)           │─────▶│ PostgreSQL │
               └─────▲─────┘      │ dashboard, alert rules, email │      └────────────┘
                     └────────────│ fan switch (MQTT command)     │
                                  └───────────────────────────────┘
```

| Layer | Written in | Role |
|---|---|---|
| ESP32 firmware | Arduino C++ | sensor interfacing, local fan/buzzer logic, LCD, MQTT, online/offline status |
| Backend + dashboard | **Node-RED (low-code)** | MQTT in, PostgreSQL storage, live gauges and trends, alert rules, email, fan switch |

## Features

- **Sensors:** SHT31 (temperature, humidity, I2C), MQ-135 (air quality, ADC), PIR (motion), reed switch (door).
- **Local safety logic:** fan and buzzer turn on when temperature > 35 C, humidity > 80 % or air value above the
  limit. Hysteresis prevents on/off chattering, the MQ-135 is ignored during its warm-up, and a failed sensor read
  never clears an active alarm.
- **Safety first:** the dashboard can switch the fan ON, but cannot switch it OFF while an alarm is active; the
  device reports that in its acknowledgement.
- **MQTT:** telemetry every 2 s (and immediately on change), command topic with acknowledgement, retained
  `online`/`offline` status using Last Will and Testament.
- **Node-RED dashboard:** live gauges, door / motion / safety status, fan switch that follows the real fan
  state, trend charts reloaded from PostgreSQL on startup.
- **Alerts:** email for high temperature, humidity, poor air quality and door open > 30 s (10-minute cooldown per
  alert type), plus an alert log table.

## Repository layout

```
firmware/esp32_warehouse_node/   Arduino sketch + control_logic.h (testable safety logic) + config.example.h
node-red/flows.json              importable dashboard, storage and alert flow
database/schema.sql              PostgreSQL tables
mosquitto/mosquitto.conf         development broker config
tools/simulate_warehouse.py      hardware-free simulator (normal / heat / gas / door scenarios)
tests/test_control_logic.c       PC test of the safety logic
docs/wiring.md                   wiring table and sensor notes
docs/demo-script.md              step-by-step demo and what to say
```

## Quick start without hardware (about 10 minutes)

Prerequisites: Mosquitto, PostgreSQL, Node.js, Python 3.

```bash
# 1. Database
createdb iot            # or: psql -c "CREATE DATABASE iot;"
psql -d iot -f database/schema.sql

# 2. Broker
mosquitto -c mosquitto/mosquitto.conf

# 3. Node-RED + the nodes this flow uses
npm install -g node-red
cd ~/.node-red
npm install @flowfuse/node-red-dashboard node-red-contrib-postgresql node-red-node-email
export PG_USER=your_db_user PG_PASSWORD=your_db_password      # read by the PostgreSQL node
export ALERT_EMAIL_TO=you@example.com
node-red
```

4. Open `http://localhost:1880`, menu -> **Import** -> `node-red/flows.json` -> **Deploy**.
5. Double-click the **e-mail** node and enter your SMTP login (for Gmail use an **app password**, never your real
   password). Credentials stay in Node-RED's encrypted store, not in `flows.json`.
6. Run the simulator and open `http://localhost:1880/dashboard/warehouse`:

```bash
pip install paho-mqtt
python tools/simulate_warehouse.py --host localhost --scenario heat    # also: normal, gas, door
```

## Running on real hardware

1. Wire the parts as in `docs/wiring.md`.
2. In `firmware/esp32_warehouse_node/`, copy `config.example.h` to `config.h` and set Wi-Fi, broker address, pins and limits.
3. Arduino IDE -> install the ESP32 board package and the libraries listed at the top of the `.ino`
   (PubSubClient, Adafruit SHT31 + BusIO, LiquidCrystal I2C, ArduinoJson v7). Select your ESP32 board and upload.
4. Calibrate: read the MQ-135 value in clean air and set `AIR_LIMIT_RAW` a little above it.
5. Follow `docs/demo-script.md`.

## MQTT topics (`DEVICE_ID = wh01`)

| Topic | Direction | Payload |
|---|---|---|
| `warehouse/wh01/telemetry` | device -> broker | JSON: temp, humidity, air, door, motion, fan, alarm flags |
| `warehouse/wh01/status` | device -> broker (retained, Last Will) | `online` / `offline` |
| `warehouse/wh01/cmd/fan` | broker -> device | `ON` / `OFF` |
| `warehouse/wh01/ack` | device -> broker | `{"fan":"ON","source":"remote","locked_by_alarm":false}` |

## Tests

```bash
gcc -Wall -Wextra -I firmware/esp32_warehouse_node tests/test_control_logic.c -o test_logic -lm && ./test_logic
```

Checks the alarm thresholds, hysteresis, MQ-135 warm-up, NaN handling, the fan-vs-alarm rule and the door timer.

## Honest limitations

- The MQ-135 gives a **relative** air-quality value, not a calibrated concentration or a leak detector.
- The fan is a small demo load with on/off control. A real warehouse needs proper contactors and enclosures.
- Development broker settings allow anonymous access. Use authentication and TLS beyond a lab.
- The sketch was syntax-checked against stub libraries and the logic is unit-tested on a PC; pin assignments,
  I2C addresses and sensor behaviour must be verified on your hardware.

## License

MIT - see `LICENSE`.
