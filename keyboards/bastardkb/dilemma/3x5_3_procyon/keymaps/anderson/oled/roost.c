#include QMK_KEYBOARD_H
#include "bk_pointing_modes.h"
#include "layers.h"
#include "transactions.h"
#include "roost_frames.h"
#ifdef TAP_MODEL_ENABLE
#    include "tap_model.h"
#    include "tap_stats.h"
#endif
#include OLED_FONT_H

_Static_assert(OLED_DISPLAY_WIDTH == 128 && OLED_DISPLAY_HEIGHT == 128, "Roost requires a 128x128 OLED");
_Static_assert(ARRAY_SIZE(roost_guides) == LAYER_MACROS, "Missing layer guide");

typedef struct {
    uint16_t dpi;
    uint8_t  mode;
    bool     sniping : 1;
    bool     caps_word : 1;
    uint8_t  locks;
    uint8_t  recording;
#ifdef TAP_MODEL_ENABLE
    bool     model_enabled;
    uint8_t  overrides;
    tap_stats_view_t stats;
#endif
} roost_status_t;

_Static_assert(sizeof(roost_status_t) <= RPC_M2S_BUFFER_SIZE, "OLED status exceeds the split RPC buffer");

static roost_status_t remote_status;
static uint8_t        screen[OLED_MATRIX_SIZE];
static uint8_t        recording_slot;

bool dynamic_macro_record_start_user(int8_t direction) {
    recording_slot = direction > 0 ? 1 : 2;
    return true;
}

bool dynamic_macro_record_end_user(int8_t direction) {
    recording_slot = 0;
    return true;
}

static roost_status_t local_status(void) {
    roost_status_t status = {
        .dpi       = pointing_device_get_cpi(),
        .mode      = bkpd_mode_get_active_id(),
        .sniping   = bkpd_mode_is_sniping(),
        .caps_word = is_caps_word_on(),
        .recording = recording_slot,
#ifdef TAP_MODEL_ENABLE
        .model_enabled = tap_model_enabled,
        .overrides     = tap_model_overrides,
        .stats         = tap_stats_view(),
#endif
    };
    for (uint8_t layer = 1; layer <= LAYER_MACROS; ++layer) {
        if (is_layer_locked(layer)) {
            status.locks |= 1u << layer;
        }
    }
    return status;
}

static void receive_status(uint8_t size, const void *data, uint8_t response_size, void *response) {
    if (size == sizeof(remote_status)) {
        memcpy(&remote_status, data, size);
    }
}

void keyboard_post_init_user(void) {
    transaction_register_rpc(ROOST_SYNC, receive_status);
}

void housekeeping_task_user(void) {
    static uint32_t checked;
    static uint32_t sent;
    if (is_keyboard_left() || !is_keyboard_master() || timer_elapsed32(checked) < 50) {
        return;
    }

    checked = timer_read32();
    roost_status_t status = local_status();
    if (memcmp(&status, &remote_status, sizeof(status)) != 0 || timer_elapsed32(sent) >= 1000) {
        if (transaction_rpc_send(ROOST_SYNC, sizeof(status), &status)) {
            remote_status = status;
            sent          = checked;
        }
    }
}

static void flip_pixel(uint8_t col, uint8_t row) {
    if (col < OLED_DISPLAY_WIDTH && row < OLED_DISPLAY_HEIGHT) {
        screen[(row / 8) * OLED_DISPLAY_WIDTH + col] ^= 1u << (row % 8);
    }
}

static void label(uint8_t left, uint8_t top, const char *text) {
    while (*text) {
        const uint8_t *glyph = &font[(*text++ - OLED_FONT_START) * OLED_FONT_WIDTH];
        for (uint8_t col = 0; col < 5; ++col) {
            uint8_t bits = pgm_read_byte(glyph + col);
            for (uint8_t row = 0; row < 7; ++row) {
                if (bits & (1u << row)) {
                    flip_pixel(left + col, top + row);
                }
            }
        }
        left += 6;
    }
}

static void badge(uint8_t left, uint8_t top, const char *text, bool active, bool border) {
    uint8_t width  = border ? 29 : strlen(text) * 6 + 3;
    uint8_t height = border ? 11 : 9;
    if (active || border) {
        for (uint8_t row = 0; row < height; ++row) {
            uint8_t edge  = MIN(row, height - 1 - row);
            uint8_t inset = edge < 2 ? 2 - edge : 0;
            for (uint8_t col = inset; col < width - inset; ++col) {
                if (active || !edge || col == inset || col == width - inset - 1) {
                    flip_pixel(left + col, top + row);
                }
            }
        }
    }
    label(left + (border ? 6 : 2), top + (border ? 2 : 1), text);
}

#ifdef TAP_MODEL_ENABLE
static void draw_timings(const tap_stats_view_t *view) {
    static const char *const headings[] = {"", "TIMING", "GAP", "OVERLAP", "PAUSE"};
    char text[24];
    memset(screen, 0, sizeof(screen));
    snprintf(text, sizeof(text), "%s %u/4", headings[view->page], (unsigned)view->page);
    label(4, 5, text);
    badge(85, 4, view->collecting ? "LIVE" : "PAUSED", view->collecting, false);
    memset(screen + 2 * OLED_DISPLAY_WIDTH + 3, 1, 122);
    if (view->page == TAP_SUMMARY) {
        const tap_summary_t *summary = &view->summary;
        const uint16_t counts[] = {summary->rolls, summary->nested, summary->shift, summary->evaluated, summary->predicted, summary->applied};
        static const char *const labels[] = {"ROLLS", "NESTED", "SHIFT PAIRS", "EVALUATED", "WOULD TAP", "APPLIED"};
        for (uint8_t row = 0; row < ARRAY_SIZE(counts); ++row) {
            uint8_t top = 23 + row * 12 + (row >= 3 ? 5 : 0);
            label(4, top, labels[row]);
            snprintf(text, sizeof(text), "%5u", (unsigned)counts[row]);
            label(94, top, text);
        }
    } else {
        const uint16_t *limits = tap_limits[view->page];
        label(4, 23, "MS        ROLL  NEST");
        for (uint8_t bin = 0; bin < TAP_BINS; ++bin) {
            uint8_t top = 36 + bin * 12;
            unsigned low = bin ? limits[bin - 1] : 0;
            if (bin < TAP_BINS - 1) {
                snprintf(text, sizeof(text), "%u-%u", low, (unsigned)limits[bin] - 1);
            } else if (view->page == TAP_PAUSE) {
                snprintf(text, sizeof(text), "OTHER");
            } else {
                snprintf(text, sizeof(text), "%u+", low);
            }
            label(4, top, text);
            snprintf(text, sizeof(text), "%5u %5u", (unsigned)view->bins[bin][0], (unsigned)view->bins[bin][1]);
            label(58, top, text);
        }
    }
    memset(screen + 12 * OLED_DISPLAY_WIDTH + 3, 0x20, 122);
    if (view->clearing) {
        badge(3, 111, view->ready ? "RELEASE X TO CLEAR" : "HOLD X FOR 1 SEC", true, false);
    } else {
        label(4, 107, view->collecting ? "T PAUSE" : "T START");
        label(82, 107, view->page == TAP_PAUSE ? "V GUIDE" : "V NEXT");
        label(4, 118, view->collecting ? "PAUSE BEFORE CLEAR" : "HOLD X 1S TO CLEAR");
    }
}
#endif

static const char *mode_name(roost_status_t status) {
    static const char names[MODE_LAST][5] = {
        [MODE_NORMAL] = "MOVE", [MODE_SNIPING] = "SNIP", [MODE_DRAGSCROLL] = "DRAG", [MODE_CURSOR] = "CURS",
        [MODE_BRIGHTNESS] = "BRIT", [MODE_ZOOM] = "ZOOM", [MODE_VOLUME] = "VOL", [MODE_TAB_SWITCH] = "TABS",
        [MODE_HISTORY] = "HIST", [MODE_CUSTOM1] = "CUS1", [MODE_CUSTOM2] = "CUS2", [MODE_CUSTOM3] = "CUS3",
        [MODE_CUSTOM4] = "CUS4", [MODE_CUSTOM5] = "CUS5",
    };
    if (status.mode == MODE_NORMAL && status.sniping) {
        return "SNIP";
    }
    return status.mode < MODE_LAST ? names[status.mode] : "MOVE";
}

static void draw_status(uint8_t layer, roost_status_t status) {
#ifdef TAP_MODEL_ENABLE
    if (layer == LAYER_MACROS && status.stats.page > TAP_GUIDE && status.stats.page < TAP_PAGE_COUNT) {
        draw_timings(&status.stats);
        return;
    }
#endif
    bool    base    = layer == LAYER_BASE;
    bool    locked  = status.locks & (1u << layer);
    bool    stacked = status.sniping && status.mode != MODE_NORMAL && status.mode != MODE_SNIPING;
    uint8_t mods    = get_mods() | get_oneshot_mods();
    led_t   leds    = host_keyboard_led_state();
    uint8_t wpm     = get_current_wpm();
    char    text[16];
    if (status.recording) {
        badge(base ? 2 : 91, base ? 19 : 5, status.recording == 1 ? "REC 1" : "REC 2", true, false);
    } else {
        snprintf(text, sizeof(text), "%u WPM", (unsigned)wpm);
#ifdef TAP_MODEL_ENABLE
        if (base && status.stats.collecting) {
            badge(1, 19, text, true, false);
        } else
#endif
        {
            label(base ? 4 : 125 - strlen(text) * 6, base ? 20 : 6, text);
        }
    }
    if (base) {
        snprintf(text, sizeof(text), "%u%s", (unsigned)status.dpi, status.dpi < 10000 ? "DPI" : "D");
        label(4, 30, text);
        if (status.mode != MODE_NORMAL || status.sniping) {
            snprintf(text, sizeof(text), "%s%s", mode_name(status), stacked ? "+" : "");
            label(3, 93, text);
            if (status.caps_word || leds.caps_lock) {
                label(35, 93, status.caps_word ? "CW" : "CL");
            }
        } else {
            badge(1, 92, "CW", status.caps_word, false);
            badge(23, 92, leds.caps_lock ? "CAP" : "LK", leds.caps_lock || status.locks, false);
        }
    } else {
        for (uint8_t bar = 0; bar < 4; ++bar) {
            if (wpm > bar * 25) {
                for (uint8_t row = 12 - bar * 2; row < 14; ++row) {
                    flip_pixel(69 + bar * 3, row);
                    flip_pixel(70 + bar * 3, row);
                }
            }
        }
        snprintf(text, sizeof(text), "%u DPI", (unsigned)status.dpi);
        label(4, 105, text);
        badge(59, 104, "CW", status.caps_word, false);
        badge(79, 104, "CAP", leds.caps_lock, false);
        badge(104, 104, "LK", locked, false);

        if (layer == LAYER_POINTER) {
            snprintf(text, sizeof(text), "MODE %s%s", mode_name(status), stacked ? "+" : "");
#ifdef TAP_MODEL_ENABLE
        } else if (layer == LAYER_MACROS) {
            snprintf(text, sizeof(text), "G %s %u", status.model_enabled ? "ON" : "OFF", (unsigned)status.overrides);
            memset(screen + 9 * OLED_DISPLAY_WIDTH, 0, 2 * OLED_DISPLAY_WIDTH);
            badge(1, 74, status.stats.collecting ? "T STOP" : "T RUN", status.stats.collecting, false);
            label(46, 75, "V VIEW");
            label(94, 75, "X CLR");
#endif
        } else if (layer == LAYER_MEDIA || layer == LAYER_MACROS) {
            snprintf(text, sizeof(text), "HOLD %s", layer == LAYER_MEDIA ? "ESC" : "DEL");
        } else {
            char key = (layer == LAYER_FUNCTION || layer == LAYER_NAVIGATION) ? 'G' : 'H';
            snprintf(text, sizeof(text), "%c %sLOCK", key, locked ? "UN" : "");
        }
        label(50, 35, text);
    }

    static const uint8_t masks[]    = {MOD_MASK_SHIFT, MOD_MASK_CTRL, MOD_MASK_ALT, MOD_MASK_GUI};
    static const char    names[][4] = {"SFT", "CTL", "ALT", "GUI"};
    for (uint8_t index = 0; index < ARRAY_SIZE(masks); ++index) {
        uint8_t left = base ? 1 + (index % 2) * 24 : 3 + index * 31;
        uint8_t top  = base ? 106 + (index / 2) * 10 : 115;
        badge(left, top, names[index], mods & masks[index], !base);
    }
    if (leds.num_lock) {
        label(base ? 48 : 112, base ? 107 : 35, "N");
    }
    if (leds.scroll_lock) {
        label(base ? 48 : 120, base ? 117 : 35, "S");
    }
}

static void falling_leaf(uint32_t tick, uint8_t left, int16_t top, int16_t bottom) {
    static const int8_t drift[] = {0, 2, 4, 5, 6, 5, 4, 2, 0, -2, -4, -5, -6, -5, -4, -2};
    static const uint8_t leaves[][8] = {
        {0x01, 0x0e, 0x36, 0x5e, 0x3e, 0x7c, 0x78, 0x40},
        {0x00, 0x00, 0x07, 0x3e, 0x7c, 0x60, 0x00, 0x00},
        {0x40, 0x78, 0x7c, 0x3e, 0x5e, 0x36, 0x0e, 0x01},
        {0x00, 0x00, 0x60, 0x7c, 0x3e, 0x07, 0x00, 0x00},
    };
    int16_t        phase = tick % 48;
    int16_t        row   = top + phase * 2;
    int16_t        col   = left + drift[phase % ARRAY_SIZE(drift)] - phase / 4;
    const uint8_t *leaf = leaves[(tick / 3) % ARRAY_SIZE(leaves)];
    for (uint8_t across = 0; across < 8; ++across) {
        int16_t column = col + across;
        if (column < 0 || column >= OLED_DISPLAY_WIDTH) {
            continue;
        }
        for (uint8_t down = 0; down < 8; ++down) {
            int16_t line = row + down;
            if (line >= 0 && line < bottom && line < OLED_DISPLAY_HEIGHT && (leaf[across] & (1u << down))) {
                screen[(line / 8) * OLED_DISPLAY_WIDTH + column] |= 1u << (line % 8);
            }
        }
    }
}

static void draw_roost(uint32_t inactive) {
    uint16_t phase = timer_read32() % roost_timing[ARRAY_SIZE(roost_timing) - 1].until_ms;
    uint8_t  frame = 0;
    while (phase >= roost_timing[frame].until_ms) {
        ++frame;
    }
    memcpy(screen, roost_poses[roost_timing[frame].pose], sizeof(screen));

    if (inactive >= ROOST_IDLE_MS) {
        memset(screen, 0, 48);
        memset(screen + OLED_DISPLAY_WIDTH, 0, 48);
        uint32_t tick = (inactive - ROOST_IDLE_MS) / 100;
        falling_leaf(tick, 42, 49, OLED_DISPLAY_HEIGHT);
        falling_leaf(tick + 12, 16, -8, 48);
        falling_leaf(tick + 20, 21, 83, OLED_DISPLAY_HEIGHT);
        falling_leaf(tick + 36, 14, 65, OLED_DISPLAY_HEIGHT);
    }
}

bool oled_task_user(void) {
    if (!is_keyboard_left()) {
        return false;
    }
    uint32_t inactive = last_input_activity_elapsed();
    if (OLED_TIMEOUT && inactive >= OLED_TIMEOUT) {
        oled_off();
        return false;
    }
    if (!is_oled_on()) {
        oled_on();
    }

    uint8_t layer = get_highest_layer(layer_state);
    if (layer > LAYER_MACROS) {
        layer = LAYER_BASE;
    }
    if (layer == LAYER_BASE || inactive >= ROOST_IDLE_MS) {
        draw_roost(inactive);
    } else {
        memcpy(screen, roost_guides[layer - 1], sizeof(screen));
    }
    if (inactive < ROOST_IDLE_MS) {
        draw_status(layer, is_keyboard_master() ? local_status() : remote_status);
    }
    oled_write_raw((const char *)screen, sizeof(screen));
    return false;
}
