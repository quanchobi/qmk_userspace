#include "quantum.h"
#include "layers.h"
#include "tap_model.h"
#include "tap_stats.h"

bool    tap_model_enabled;
uint8_t tap_model_overrides;

typedef struct {
    keyevent_t event;
    uint32_t   time;
    uint8_t    pause_ticks;
    uint16_t   home_code;
} press_t;

static press_t  previous;
static press_t  latest;
static uint32_t last_release;
static bool     after_text;
static bool     pair_pending;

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

bool is_flow_tap_key(uint16_t keycode) {
    // Argos calls this for both keys. Only defer a fresh Ctrl/Shift press
    // after text. A typed D, F, J or K still provides context for the next key.
    if (tap_model_enabled && latest.event.pressed && latest.home_code && latest.home_code == keycode && latest.pause_ticks != UINT8_MAX) {
        uint8_t mods = QK_MOD_TAP_GET_MODS(keycode);
        if (mods == MOD_LCTL || mods == MOD_LSFT) {
            return false;
        }
    }
    // Match QMK's default eligibility. Argos still supplies the saved term.
    if (get_mods() & (MOD_MASK_CG | MOD_BIT_LALT)) {
        return false;
    }
    uint16_t tap = get_tap_keycode(keycode);
    return is_letter(tap) || tap == KC_SPC || tap == KC_DOT || tap == KC_COMM || tap == KC_SCLN || tap == KC_SLSH;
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
    if (layer == LAYER_MACROS && keycode == KC_NO) {
        uint16_t base = keymap_key_to_keycode(LAYER_BASE, event.key);
        if (base == KC_G || tap_stats_control(get_tap_keycode(base), event.pressed)) {
            if (event.pressed) {
                if (base == KC_G) {
                    tap_model_enabled = !tap_model_enabled;
                    tap_stats_close();
                }
                after_text   = false;
                last_release = 0;
                pair_pending = false;
                previous     = (press_t){0};
                latest       = (press_t){0};
            }
            return false;
        }
    }
    if (layer != LAYER_MACROS || keycode == LT(LAYER_MACROS, KC_DEL)) {
        tap_stats_close();
    }
    if (!tap_model_enabled && !tap_stats_active()) {
        return true;
    }
    if (event.pressed) {
        uint32_t now   = timer_read32();
        uint32_t pause = now - last_release;
        bool home      = layer == LAYER_BASE && is_home_mod(keycode) && !get_mods() && !get_weak_mods() && !get_oneshot_mods();
        previous       = latest;
        latest         = (press_t){
            .event       = event,
            .time        = now,
            .pause_ticks = after_text && pause < TAP_PAUSE_LIMIT_MS ? pause / 10 : UINT8_MAX,
            .home_code   = home ? keycode : KC_NO,
        };
        pair_pending = tap_stats_active() && previous.home_code && previous.event.pressed && layer == LAYER_BASE &&
                       is_letter(is_home_mod(keycode) ? get_tap_keycode(keycode) : keycode) &&
                       chordal_hold_handedness(previous.event.key) != chordal_hold_handedness(event.key);
        after_text = false;
    } else {
        bool second_up = KEYEQ(event.key, latest.event.key);
        if (pair_pending && (second_up || KEYEQ(event.key, previous.event.key))) {
            bool shift = QK_MOD_TAP_GET_MODS(previous.home_code) == MOD_LSFT;
            tap_stats_pair(second_up, shift, latest.time - previous.time, timer_elapsed32(latest.time), previous.pause_ticks);
            pair_pending = false;
        }
        if (second_up) {
            latest.event.pressed = false;
        }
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
    if ((!tap_model_enabled && !tap_stats_active()) || second->event.pressed || !IS_KEYEVENT(first->event) || !IS_KEYEVENT(second->event)) {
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
    uint16_t dwell = TIMER_DIFF_16(second->event.time, latest.event.time);
    // Preserve deliberate nested shortcuts even when the presses are nearly simultaneous.
    if ((mods == MOD_LCTL || mods == MOD_LSFT) && dwell >= 60) {
        return true;
    }
    uint16_t gap   = TIMER_DIFF_16(latest.event.time, first->event.time);
    bool predicted = predict_tap(gap, dwell, previous.pause_ticks, mods != MOD_LSFT);
    tap_stats_prediction(predicted, tap_model_enabled);
    if (!tap_model_enabled || !predicted) {
        return true;
    }
    if (tap_model_overrides < UINT8_MAX) {
        ++tap_model_overrides;
    }
    return false;
}
