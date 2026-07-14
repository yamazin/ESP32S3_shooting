#include "config.h"
#include "system_control.h"
#include "points.h"
#include "sensor.h"

// ---- Per-target ISR state ----
// Each target has its own mutex and state variables so the three targets
// are completely independent. Arrays are indexed by target channel (0-2).

static portMUX_TYPE s_mux[3] = {
    portMUX_INITIALIZER_UNLOCKED,
    portMUX_INITIALIZER_UNLOCKED,
    portMUX_INITIALIZER_UNLOCKED
};

static volatile int64_t s_t1_us[3]        = {0, 0, 0};  // timestamp of S1 trigger
static volatile bool    s_t1_valid[3]      = {false, false, false};
static volatile bool    s_new_data[3]      = {false, false, false};
static volatile int64_t s_dt_us[3]         = {0, 0, 0};  // S1→S2 travel time
static volatile int64_t s_lockout_until[3] = {0, 0, 0};  // ignore both sensors until this time

// ---- ISR helpers (must be in IRAM) ----
// S1 handler: records timestamp when ball breaks the first beam.
static void IRAM_ATTR isr_s1_impl(uint8_t ch) {
    portENTER_CRITICAL_ISR(&s_mux[ch]);
    const int64_t now = esp_timer_get_time();

    if (now < s_lockout_until[ch]) {
        portEXIT_CRITICAL_ISR(&s_mux[ch]);
        return;
    }
    // S1 re-triggered while waiting for S2: allow only if prior S1 has timed out
    if (s_t1_valid[ch] && (now - s_t1_us[ch]) < DT_MAX_US) {
        portEXIT_CRITICAL_ISR(&s_mux[ch]);
        return;
    }
    // Electrical debounce
    if ((now - s_t1_us[ch]) < S1_DEBOUNCE_US) {
        portEXIT_CRITICAL_ISR(&s_mux[ch]);
        return;
    }

    s_t1_us[ch]    = now;
    s_t1_valid[ch] = true;
    portEXIT_CRITICAL_ISR(&s_mux[ch]);
}

// S2 handler: calculates travel time and signals a new measurement.
static void IRAM_ATTR isr_s2_impl(uint8_t ch) {
    portENTER_CRITICAL_ISR(&s_mux[ch]);
    const int64_t now = esp_timer_get_time();

    if (now < s_lockout_until[ch]) {
        portEXIT_CRITICAL_ISR(&s_mux[ch]);
        return;
    }

    if (s_t1_valid[ch]) {
        const int64_t dt = now - s_t1_us[ch];
        if (dt >= DT_MIN_US && dt <= DT_MAX_US) {
            s_dt_us[ch]          = dt;
            s_new_data[ch]       = true;
            s_t1_valid[ch]       = false;
            s_lockout_until[ch]  = now + LOCKOUT_US;
        } else if (dt > DT_MAX_US) {
            s_t1_valid[ch] = false;  // timed out: reset and wait for next S1
        }
    }
    portEXIT_CRITICAL_ISR(&s_mux[ch]);
}

// ---- 6 ISR wrappers (attachInterrupt requires plain functions) ----
void IRAM_ATTR isr_s1_0() { isr_s1_impl(0); }
void IRAM_ATTR isr_s2_0() { isr_s2_impl(0); }
void IRAM_ATTR isr_s1_1() { isr_s1_impl(1); }
void IRAM_ATTR isr_s2_1() { isr_s2_impl(1); }
void IRAM_ATTR isr_s1_2() { isr_s1_impl(2); }
void IRAM_ATTR isr_s2_2() { isr_s2_impl(2); }

// ---- Public API ----

void sensor_setup() {
    pinMode(PIN_S1_0, INPUT);  pinMode(PIN_S2_0, INPUT);
    pinMode(PIN_S1_1, INPUT);  pinMode(PIN_S2_1, INPUT);
    pinMode(PIN_S1_2, INPUT);  pinMode(PIN_S2_2, INPUT);

    attachInterrupt(digitalPinToInterrupt(PIN_S1_0), isr_s1_0, RISING);
    attachInterrupt(digitalPinToInterrupt(PIN_S2_0), isr_s2_0, RISING);
    attachInterrupt(digitalPinToInterrupt(PIN_S1_1), isr_s1_1, RISING);
    attachInterrupt(digitalPinToInterrupt(PIN_S2_1), isr_s2_1, RISING);
    attachInterrupt(digitalPinToInterrupt(PIN_S1_2), isr_s1_2, RISING);
    attachInterrupt(digitalPinToInterrupt(PIN_S2_2), isr_s2_2, RISING);
}

void sensor_idle() {
    if (!isHitScanEnabled()) return;
    if (isHitFlagSet()) return;  // previous hit not yet processed by game logic

    for (uint8_t ch = 0; ch < 3; ch++) {
        portENTER_CRITICAL(&s_mux[ch]);
        bool    has_data = s_new_data[ch];
        int64_t dt       = s_dt_us[ch];
        if (has_data) s_new_data[ch] = false;
        portEXIT_CRITICAL(&s_mux[ch]);

        if (has_data) {
            float speed_kmh = (SENSOR_DIST_M / (dt * 1.0e-6f)) * 3.6f;
            setSpeedKmh(speed_kmh);
            setHitTarget(ch);
            setHitFlag(true);
            Serial.printf("[HIT] ch:%d  %.1f km/h  (dt=%lld us)\n", ch, speed_kmh, dt);
            break;  // process one hit per loop iteration
        }
    }
}
