/* Host-side test of the safety logic (no ESP32 needed).
 *   gcc -Wall -Wextra -I firmware/esp32_warehouse_node tests/test_control_logic.c -o test_logic -lm && ./test_logic
 */
#include <stdio.h>
#include "control_logic.h"

static int failures;
#define CHECK(cond, msg) do { int ok_ = (cond); printf("  [%s] %s\n", ok_ ? "PASS" : "FAIL", msg); if (!ok_) failures++; } while (0)

int main(void)
{
    const Limits L = {35.0f, 2.0f, 80.0f, 5.0f, 2200, 200, 120000UL};
    AlarmState a = {0};

    printf("1. Temperature alarm with hysteresis\n");
    alarm_update(&a, &L, 28.0f, 50.0f, 1000, 200000);
    CHECK(!a.alarm, "28 C, normal -> no alarm");
    alarm_update(&a, &L, 36.0f, 50.0f, 1000, 200000);
    CHECK(a.temp_hi && a.alarm, "36 C (> 35) -> temperature alarm");
    alarm_update(&a, &L, 34.0f, 50.0f, 1000, 200000);
    CHECK(a.temp_hi, "34 C (inside hysteresis band) -> alarm stays ON (no chattering)");
    alarm_update(&a, &L, 32.5f, 50.0f, 1000, 200000);
    CHECK(!a.temp_hi && !a.alarm, "32.5 C (< 35 - 2) -> alarm clears");

    printf("2. Humidity alarm\n");
    alarm_update(&a, &L, 25.0f, 85.0f, 1000, 200000);
    CHECK(a.hum_hi && a.alarm, "85 % RH -> humidity alarm");
    alarm_update(&a, &L, 25.0f, 70.0f, 1000, 200000);
    CHECK(!a.hum_hi, "70 % RH -> clears");

    printf("3. Air-quality alarm and MQ-135 warm-up\n");
    AlarmState b = {0};
    alarm_update(&b, &L, 25.0f, 50.0f, 3000, 30000);
    CHECK(!b.air_hi, "high reading during warm-up (30 s) is ignored");
    alarm_update(&b, &L, 25.0f, 50.0f, 3000, 130000);
    CHECK(b.air_hi && b.alarm, "high reading after warm-up -> air alarm");
    alarm_update(&b, &L, 25.0f, 50.0f, 2100, 130000);
    CHECK(b.air_hi, "2100 (inside band) -> still ON");
    alarm_update(&b, &L, 25.0f, 50.0f, 1500, 130000);
    CHECK(!b.air_hi, "1500 -> clears");

    printf("4. Failed SHT31 read (NaN) keeps previous state\n");
    AlarmState c = {0};
    alarm_update(&c, &L, 40.0f, 50.0f, 1000, 200000);
    alarm_update(&c, &L, NAN, NAN, 1000, 200000);
    CHECK(c.temp_hi && c.alarm, "NaN reading does not clear an active temperature alarm");

    printf("5. Fan decision (safety first)\n");
    CHECK(fan_decide(false, false) == false, "no alarm, no command -> fan OFF");
    CHECK(fan_decide(false, true)  == true,  "dashboard ON -> fan ON");
    CHECK(fan_decide(true,  false) == true,  "alarm -> fan ON");
    CHECK(fan_decide(true,  false) == true,  "dashboard OFF cannot override an active alarm");

    printf("6. Door-open timer\n");
    DoorState d = {0, 0};
    CHECK(door_update(&d, false, 1000) == 0, "closed -> 0 s");
    CHECK(door_update(&d, true, 5000) == 0, "just opened -> 0 s");
    CHECK(door_update(&d, true, 15000) == 10, "open for 10 s -> 10");
    CHECK(door_update(&d, false, 16000) == 0, "closed again -> 0");
    CHECK(door_update(&d, true, 20000) == 0, "re-open restarts the timer");

    printf(failures ? "\n%d check(s) FAILED\n" : "\nAll checks passed\n", failures);
    return failures ? 1 : 0;
}
