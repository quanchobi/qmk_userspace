#include "quantum.h"
#include "tap_stats.h"

const uint16_t tap_limits[TAP_PAGE_COUNT][TAP_BINS - 1] = {
    [TAP_GAP]     = {20, 40, 60, 100},
    [TAP_OVERLAP] = {20, 40, 60, 80},
    [TAP_PAUSE]   = {150, 250, 350, TAP_PAUSE_LIMIT_MS},
};

static tap_summary_t summary;
static uint16_t      histogram[TAP_PAGE_COUNT - TAP_GAP][TAP_BINS][2];
static uint8_t       page;
static bool          collecting;
static bool          clearing;
static uint32_t      clear_start;

bool tap_stats_active(void) {
    return collecting;
}

void tap_stats_close(void) {
    page     = TAP_GUIDE;
    clearing = false;
}

static bool clear_ready(void) {
    return clearing && timer_elapsed32(clear_start) >= 1000;
}

bool tap_stats_control(uint16_t key, bool pressed) {
    if (pressed) {
        clearing = false;
    }
    switch (key) {
        case KC_T:
            if (pressed) {
                collecting = !collecting;
                page       = TAP_SUMMARY;
            }
            break;
        case KC_V:
            if (pressed) {
                page = (page + 1) % TAP_PAGE_COUNT;
            }
            break;
        case KC_X:
            if (pressed) {
                page        = TAP_SUMMARY;
                clearing    = !collecting;
                clear_start = timer_read32();
            } else {
                if (clear_ready()) {
                    summary = (tap_summary_t){0};
                    memset(histogram, 0, sizeof(histogram));
                }
                clearing = false;
            }
            break;
        default:
            return false;
    }
    return true;
}

static void increment(uint16_t *counter) {
    if (*counter < UINT16_MAX) {
        ++*counter;
    }
}

void tap_stats_pair(bool nested, bool shift, uint32_t gap, uint32_t overlap, uint8_t pause_ticks) {
    if (!collecting) {
        return;
    }
    increment(nested ? &summary.nested : &summary.rolls);
    if (shift) {
        increment(&summary.shift);
    }
    const uint32_t times[] = {gap, overlap, pause_ticks * 10u};
    for (uint8_t metric = 0; metric < ARRAY_SIZE(times); ++metric) {
        uint8_t bin = 0;
        while (bin < TAP_BINS - 1 && times[metric] >= tap_limits[TAP_GAP + metric][bin]) {
            ++bin;
        }
        increment(&histogram[metric][bin][nested]);
    }
}

void tap_stats_prediction(bool predicted, bool applied) {
    if (!collecting) {
        return;
    }
    increment(&summary.evaluated);
    if (predicted) {
        increment(&summary.predicted);
        if (applied) {
            increment(&summary.applied);
        }
    }
}

tap_stats_view_t tap_stats_view(void) {
    tap_stats_view_t view = {.page = page, .collecting = collecting, .clearing = clearing, .ready = clear_ready()};
    if (page == TAP_SUMMARY) {
        view.summary = summary;
    } else if (page >= TAP_GAP) {
        memcpy(view.bins, histogram[page - TAP_GAP], sizeof(view.bins));
    }
    return view;
}
