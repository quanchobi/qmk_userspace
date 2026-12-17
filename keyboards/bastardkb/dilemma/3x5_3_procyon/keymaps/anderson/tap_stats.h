#pragma once

#include <stdbool.h>
#include <stdint.h>

enum tap_stats_page {
    TAP_GUIDE,
    TAP_SUMMARY,
    TAP_GAP,
    TAP_OVERLAP,
    TAP_PAUSE,
    TAP_PAGE_COUNT
};

enum { TAP_BINS = 5, TAP_PAUSE_LIMIT_MS = 450 };

typedef struct {
    uint16_t rolls;
    uint16_t nested;
    uint16_t shift;
    uint16_t evaluated;
    uint16_t predicted;
    uint16_t applied;
} tap_summary_t;

typedef struct {
    uint8_t page;
    bool    collecting;
    bool    clearing;
    bool    ready;
    union {
        tap_summary_t summary;
        uint16_t      bins[TAP_BINS][2];
    };
} tap_stats_view_t;

extern const uint16_t tap_limits[TAP_PAGE_COUNT][TAP_BINS - 1];

bool             tap_stats_active(void);
bool             tap_stats_control(uint16_t key, bool pressed);
void             tap_stats_close(void);
void             tap_stats_pair(bool nested, bool shift, uint32_t gap, uint32_t overlap, uint8_t pause_ticks);
void             tap_stats_prediction(bool predicted, bool applied);
tap_stats_view_t tap_stats_view(void);
