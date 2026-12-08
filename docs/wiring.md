# Wiring (ESP32 DevKit) - lab prototype

> Low-voltage DC only (5 V / 12 V fan). Do **not** connect mains voltage for the demo.
> Pins match `firmware/esp32_warehouse_node/config.example.h`; change them there if you wire differently.

| Component | Part pin | ESP32 pin | Notes |
|---|---|---|---|
| SHT31 (temp/humidity) | SDA / SCL | GPIO21 / GPIO22 | I2C address 0x44, 3.3 V |
| 16x2 I2C LCD | SDA / SCL | GPIO21 / GPIO22 | same I2C bus, address 0x27 (or 0x3F), usually 5 V |
| MQ-135 (air quality) | AO | GPIO34 | analog input; module powered from 5 V. Use a voltage divider on AO if your module outputs above 3.3 V |
| PIR sensor | OUT | GPIO27 | 5 V supply, 3.3 V logic output on most modules |
| Reed switch | one leg | GPIO26 | other leg to GND; firmware enables the internal pull-up |
| Relay module | IN | GPIO25 | active-LOW by default (`RELAY_ACTIVE_LOW`) |
| Buzzer (active) | + | GPIO33 | - to GND (use a transistor if it draws more than ~20 mA) |
| All grounds | GND | GND | common ground, including the fan supply |

## Reed switch and magnet (door sensor)

- Fix the **reed switch** on the fixed door frame and the **magnet** on the door (a cardboard flap works for a demo).
- Door **closed**: magnet near -> contacts closed -> pin reads LOW.
- Door **open**: magnet away -> contacts open -> pin reads HIGH (internal pull-up).

## Fan and relay

- Relay **COM** to the positive of the fan supply, relay **NO** to the fan, fan negative to supply negative.
- Add a flyback diode across a DC motor/fan.
- Place the fan next to the board, not on the breadboard.

## Notes on the MQ-135

- Needs a warm-up of a few minutes (firmware ignores it for the first 2 minutes).
- It gives a **relative** air-quality value, not a calibrated gas concentration. Read a clean-air baseline and set
  `AIR_LIMIT_RAW` a bit above it. Do not describe it as a gas-leak detector.
- For the demo, hold an alcohol swab a few centimetres away. No flames.
