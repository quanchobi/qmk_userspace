#include "quantum.h"
#include "layers.h"
#include "tap_model.h"

bool    tap_model_enabled;
uint8_t tap_model_overrides;

typedef struct {
    keyevent_t event;
    uint8_t    pause_ticks;
} press_t;

static press_t  previous;
static press_t  latest;
static uint32_t last_release;
static bool     after_text;

static bool is_letter(uint16_t keycode) {
    return keycode >= KC_A && keycode <= KC_Z;
}

static bool is_home_mod(uint16_t code) {
    switch (code) {
        case LGUI_T(KC_A):
        case LALT_T(KC_S):
        case LCTL_T(KC_D):
        case LSFT_T(KC_F):
        case LSFT_T(KC_J):
        case LCTL_T(KC_K):
        case LALT_T(KC_L):
        case LGUI_T(KC_QUOT):
            return true;
        default:
            return false;
    }
}

static bool predict_tap(uint16_t gap_ms, uint16_t dwell_ms, uint8_t pause_ticks, bool shortcut) {
    static const int8_t hidden[4][5] = {
        {-2, -1, -1, -16, 118},
        {-1,  0, -2,   0,  72},
        { 0,  1,  0,   0, -58},
        { 1,  0,  0,   0, -28},
    };
    static const int8_t output[5] = {2, 1, -2, -3, -24};
    const int32_t inputs[] = {gap_ms, dwell_ms, pause_ticks, shortcut};
    int32_t score = output[4];
    for (uint8_t unit = 0; unit < 4; ++unit) {
        int32_t activation = hidden[unit][4];
        for (uint8_t feature = 0; feature < 4; ++feature) {
            activation += hidden[unit][feature] * inputs[feature];
        }
        if (activation > 0) {
            score += output[unit] * activation;
        }
    }
    return score > 0;
}

bool pre_process_record_user(uint16_t keycode, keyrecord_t *record) {
    keyevent_t event = record->event;
    if (!IS_KEYEVENT(event)) {
        return true;
    }
    uint8_t layer = get_highest_layer(layer_state);
    if (layer == LAYER_MACROS && keycode == KC_NO && keymap_key_to_keycode(LAYER_BASE, event.key) == KC_G) {
        if (event.pressed) {
            tap_model_enabled = !tap_model_enabled;
            after_text        = false;
        }
        return false;
    }
    if (!tap_model_enabled) {
        return true;
    }
    if (event.pressed) {
        uint32_t pause = timer_elapsed32(last_release);
        previous       = latest;
        latest         = (press_t){event, after_text && pause < 450 ? pause / 10 : UINT8_MAX};
        after_text     = false;
    } else {
        uint16_t tap = get_tap_keycode(keycode);
        after_text   = (is_letter(tap) || tap == KC_SPC) && !get_mods() && layer == LAYER_BASE;
        last_release = timer_read32();
    }
    return true;
}

bool get_chordal_hold(uint16_t code, keyrecord_t *first, uint16_t other, keyrecord_t *second) {
    if (IS_QK_LAYER_TAP(code)) {
        return true;
    }
    if (!get_chordal_hold_default(first, second)) {
        return false;
    }
    if (!tap_model_enabled || second->event.pressed || !IS_KEYEVENT(first->event) || !IS_KEYEVENT(second->event)) {
        return true;
    }
    if (previous.pause_ticks == UINT8_MAX || !KEYEQ(previous.event.key, first->event.key) ||
        previous.event.time != first->event.time || !KEYEQ(latest.event.key, second->event.key)) {
        return true;
    }
    if (get_highest_layer(layer_state) || get_mods() || get_weak_mods() || get_oneshot_mods() || !is_home_mod(code)) {
        return true;
    }
    uint16_t letter = is_home_mod(other) ? get_tap_keycode(other) : other;
    if (!is_letter(letter)) {
        return true;
    }
    uint8_t mods = QK_MOD_TAP_GET_MODS(code);
    if (mods == MOD_LCTL) {
        switch (letter) {
            case KC_B:
            case KC_C:
            case KC_D:
            case KC_Z:
                return true;
        }
    }
    uint16_t gap   = TIMER_DIFF_16(latest.event.time, first->event.time);
    uint16_t dwell = TIMER_DIFF_16(second->event.time, latest.event.time);
    bool predicted = predict_tap(gap, dwell, previous.pause_ticks, mods != MOD_LSFT);
    if (!predicted) {
        return true;
    }
    if (tap_model_overrides < UINT8_MAX) {
        ++tap_model_overrides;
    }
    return false;
}
