#pragma once

#include <stdbool.h>
#include <stdint.h>
#include <string.h>

typedef enum { POWER_NORMAL, POWER_SAVE, POWER_OFF } power_profile_t;

static inline unsigned power_idle_seconds(power_profile_t profile) {
    return profile == POWER_SAVE ? 15u : profile == POWER_NORMAL ? 60u : 0u;
}

static inline const char *power_profile_name(power_profile_t profile) {
    return profile == POWER_SAVE ? "save" : profile == POWER_NORMAL ? "normal" : "off";
}

static inline bool power_profile_parse(const char *name, power_profile_t *out) {
    if (!strcmp(name, "normal")) *out = POWER_NORMAL;
    else if (!strcmp(name, "save"))
        *out = POWER_SAVE;
    else if (!strcmp(name, "off"))
        *out = POWER_OFF;
    else
        return false;
    return true;
}

static inline bool power_battery_low(int percent, bool charging) {
    return percent >= 0 && percent <= 15 && !charging;
}

static inline uint8_t idle_level(uint8_t current, bool low) {
    uint8_t target = low ? 16 : 48;
    return current < target ? current : target;
}

/* Unsigned subtraction handles the millisecond counter wrapping. */
static inline bool power_idle_due(power_profile_t profile, uint32_t now, uint32_t activity) {
    unsigned seconds = power_idle_seconds(profile);
    return seconds && (uint32_t)(now - activity) >= seconds * 1000u;
}

typedef struct {
    uint32_t activity_ms;
    bool checked;
    bool restore;
    uint8_t saved;
} power_idle_t;

static inline void power_idle_reset(power_idle_t *state, uint32_t now) {
    *state = (power_idle_t){.activity_ms = now};
}

/* At most one dim attempt per idle period. Never brighten a lower user
 * setting or issue a dim request when the controller reports a fault. */
static inline bool power_idle_plan(power_idle_t *state, power_profile_t profile, uint32_t now,
                                   bool controller_ok, uint8_t current, bool low, uint8_t *target) {
    if (state->checked || !power_idle_due(profile, now, state->activity_ms)) return false;
    state->checked = true;
    *target = idle_level(current, low);
    if (!controller_ok || *target == current) return false;
    state->saved = current;
    state->restore = true;
    return true;
}

/* Even if the LCD write failed, the keyboard backlight might have
 * changed. Restore the saved request once before handling input. */
static inline bool power_idle_wake(power_idle_t *state, uint32_t now, uint8_t *target) {
    bool restore = state->restore;
    *target = state->saved;
    power_idle_reset(state, now);
    return restore;
}
