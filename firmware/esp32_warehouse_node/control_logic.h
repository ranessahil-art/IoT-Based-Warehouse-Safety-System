// Pure safety logic (no Arduino calls) so it can be unit-tested on a PC.
#pragma once
#include <stdint.h>
#include <stdbool.h>
#include <math.h>

typedef struct {
  float    temp_limit_c;     // alarm when temperature goes above this
  float    temp_hyst_c;      // ...and clears when it falls below (limit - hyst)
  float    hum_limit_pct;
  float    hum_hyst_pct;
  int      air_limit_raw;    // MQ-135 ADC counts (relative, needs calibration)
  int      air_hyst_raw;
  uint32_t air_warmup_ms;    // MQ-135 heater warm-up: ignore its reading until then
} Limits;

typedef struct {
  bool temp_hi;
  bool hum_hi;
  bool air_hi;
  bool alarm;                // any of the above -> fan + buzzer ON
} AlarmState;

// Update the alarm flags from the latest readings.
// temp/hum may be NaN when the SHT31 read failed: that flag then keeps its previous value.
static inline void alarm_update(AlarmState *s, const Limits *l, float temp, float hum,
                                int air_raw, uint32_t uptime_ms)
{
  if (!isnan(temp)) {
    if (temp > l->temp_limit_c)                      s->temp_hi = true;
    else if (temp < l->temp_limit_c - l->temp_hyst_c) s->temp_hi = false;
  }
  if (!isnan(hum)) {
    if (hum > l->hum_limit_pct)                       s->hum_hi = true;
    else if (hum < l->hum_limit_pct - l->hum_hyst_pct) s->hum_hi = false;
  }
  if (uptime_ms < l->air_warmup_ms) {
    s->air_hi = false;                                // still warming up
  } else if (air_raw > l->air_limit_raw) {
    s->air_hi = true;
  } else if (air_raw < l->air_limit_raw - l->air_hyst_raw) {
    s->air_hi = false;
  }
  s->alarm = s->temp_hi || s->hum_hi || s->air_hi;
}

// Safety first: an active alarm keeps the fan ON even if the dashboard says OFF.
static inline bool fan_decide(bool alarm, bool remote_on) { return alarm || remote_on; }

typedef struct {
  bool     open;
  uint32_t opened_at_ms;
} DoorState;

// Returns for how many seconds the door has been open (0 when closed).
static inline uint32_t door_update(DoorState *d, bool is_open, uint32_t now_ms)
{
  if (is_open && !d->open)  d->opened_at_ms = now_ms;
  d->open = is_open;
  return is_open ? (now_ms - d->opened_at_ms) / 1000U : 0U;
}
