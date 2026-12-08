# Demo script (about 3 minutes)

Opening line:
> "This is a lab prototype of a warehouse monitoring system. The ESP32 reads the sensors, protects the space by
> itself, and sends everything to a Node-RED dashboard."

Setup: ESP32 node, laptop running Mosquitto + PostgreSQL + Node-RED, dashboard open at
`http://localhost:1880/dashboard/warehouse`. Let the MQ-135 warm up for a few minutes first.

| Step | What you do | What to say / what happens |
|---|---|---|
| 1. Normal | Point at the LCD, then the dashboard | Same values on both: local display and network dashboard |
| 2. Door | Move the magnet away from the reed switch | "Reed switch on the frame, magnet on the door. Pin changes, dashboard shows Door OPEN and a timer." |
| 3. Motion | Wave a hand in front of the PIR | "PIR detects movement, like intrusion detection." |
| 4. Safety action | Warm the SHT31 with your hand, or hold an alcohol swab near the MQ-135 | Value crosses the limit -> fan and buzzer switch on **by themselves**; alert email arrives |
| 5. No internet | Turn off the Wi-Fi hotspot, repeat step 4 | Fan and buzzer still work: the safety logic runs on the ESP32 |
| 6. Remote switch | Reconnect, press the fan switch on the dashboard | MQTT command -> relay -> device confirms the state. It is an on/off switch for a small demo fan |
| 7. Offline | Unplug the ESP32 | Broker publishes the Last Will message -> dashboard shows **offline** |
| 8. History | Show the trend charts | Every reading is stored in PostgreSQL |

Closing line:
> "In a real warehouse this would need multiple nodes, calibrated industrial sensors, a secured broker and a proper
> contactor for large fans. The prototype shows the full path from sensor to alert to control."

Be accurate in the interview:
- The MQ-135 gives an air-quality **trend**, not a calibrated gas leak reading.
- The fan is a small demo load with **on/off** control only.
- If you did not build a feature (for example email alerts), skip that step and do not claim it.
