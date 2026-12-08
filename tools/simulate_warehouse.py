#!/usr/bin/env python3
"""
Simulates the ESP32 warehouse node so you can test Node-RED WITHOUT hardware.

It publishes the same JSON as the firmware to  warehouse/wh01/telemetry, obeys
warehouse/wh01/cmd/fan (with an ack), and reproduces the same safety rules as the
firmware (limits, hysteresis, fan stays ON while an alarm is active).

Scenario keys while it runs are not needed: use --scenario to pick a story.
    normal   steady conditions
    heat     temperature rises above the limit, then recovers
    gas      air-quality value rises (like holding an alcohol swab near the MQ-135)
    door     door opens and stays open for 40 s (triggers the door alert)

Usage:
    pip install paho-mqtt
    python tools/simulate_warehouse.py --host localhost --scenario heat
"""
import argparse, json, random, time
import paho.mqtt.client as mqtt

p = argparse.ArgumentParser()
p.add_argument("--host", default="localhost")
p.add_argument("--port", type=int, default=1883)
p.add_argument("--device", default="wh01")
p.add_argument("--interval", type=float, default=2.0)
p.add_argument("--scenario", choices=["normal", "heat", "gas", "door"], default="normal")
a = p.parse_args()

T = f"warehouse/{a.device}"
TEMP_LIMIT, TEMP_HYST, AIR_LIMIT, AIR_HYST = 35.0, 2.0, 2200, 200
s = dict(remote_fan=False, fan=False, temp_hi=False, air_hi=False)
t0 = time.time()

def publish_ack(c, source):
    c.publish(f"{T}/ack", json.dumps({"fan": "ON" if s["fan"] else "OFF", "source": source,
                                      "locked_by_alarm": (s["temp_hi"] or s["air_hi"]) and not s["remote_fan"]}))

def on_message(c, _u, msg):
    cmd = msg.payload.decode().strip().upper()
    if cmd in ("ON", "1"): s["remote_fan"] = True
    elif cmd in ("OFF", "0"): s["remote_fan"] = False
    else: return
    s["fan"] = s["temp_hi"] or s["air_hi"] or s["remote_fan"]
    print("fan command:", cmd, "-> fan", "ON" if s["fan"] else "OFF")
    publish_ack(c, "remote")

c = mqtt.Client(mqtt.CallbackAPIVersion.VERSION2) if hasattr(mqtt, "CallbackAPIVersion") else mqtt.Client()
c.will_set(f"{T}/status", "offline", qos=1, retain=True)
c.on_message = on_message
c.connect(a.host, a.port, 60)
c.subscribe(f"{T}/cmd/fan", 1)
c.publish(f"{T}/status", "online", qos=1, retain=True)
c.loop_start()

try:
    while True:
        el = time.time() - t0
        temp, hum, air = 26 + random.uniform(-.3, .3), 55 + random.uniform(-1, 1), 1200 + random.randint(-40, 40)
        door, door_sec, motion = False, 0, False

        if a.scenario == "heat":
            temp = 26 + min(el, 30) * 0.4 if el < 40 else max(26, 38 - (el - 40) * 0.5)   # up to 38 C, then cools
        elif a.scenario == "gas":
            air = 1200 + (2200 if 10 < el < 40 else 0) + random.randint(-40, 40)
        elif a.scenario == "door":
            if 10 < el < 60: door, door_sec = True, int(el - 10); motion = (int(el) % 7 < 3)

        if temp > TEMP_LIMIT: s["temp_hi"] = True
        elif temp < TEMP_LIMIT - TEMP_HYST: s["temp_hi"] = False
        if air > AIR_LIMIT: s["air_hi"] = True
        elif air < AIR_LIMIT - AIR_HYST: s["air_hi"] = False
        alarm = s["temp_hi"] or s["air_hi"]
        was = s["fan"]; s["fan"] = alarm or s["remote_fan"]
        if s["fan"] != was: publish_ack(c, "auto")

        tele = {"temp_c": round(temp, 1), "humidity": round(hum, 1), "air_raw": int(air), "door_open": door,
                "door_open_sec": door_sec, "motion": motion, "fan": s["fan"], "buzzer": alarm, "alarm": alarm,
                "alarm_temp": s["temp_hi"], "alarm_hum": False, "alarm_air": s["air_hi"], "uptime_s": int(el)}
        c.publish(f"{T}/telemetry", json.dumps(tele))
        print(json.dumps(tele))
        time.sleep(a.interval)
except KeyboardInterrupt:
    c.publish(f"{T}/status", "offline", qos=1, retain=True)
    c.loop_stop(); c.disconnect()
