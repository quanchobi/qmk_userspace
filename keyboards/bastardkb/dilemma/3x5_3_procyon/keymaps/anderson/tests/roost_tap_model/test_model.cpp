#include "test_common.hpp"
#include <algorithm>
using testing::_;
extern "C" {
#include "tap_model.h"
#include "tap_stats.h"
#include "layers.h"
void advance_time(uint32_t ms);
}

class RoostTapModel : public TestFixture {
   protected:
    void SetUp() override {
        tap_model_enabled = false;
        tap_model_overrides = 0;
        if (tap_stats_active()) {
            tap_stats_control(KC_T, true);
        }
        tap_stats_control(KC_X, true);
        advance_time(1001);
        tap_stats_control(KC_X, false);
        tap_stats_close();
    }

    bool nested(uint16_t mod, uint16_t other, unsigned pause, unsigned gap, unsigned dwell, bool same_hand = false, uint16_t before = KC_Q) {
        TestDriver driver;
        bool right = mod == LCTL_T(KC_K) || mod == LSFT_T(KC_J);
        auto prefix = KeymapKey(0, 0, 0, before);
        auto first = KeymapKey(0, right ? 7 : 3, 1, mod);
        bool other_right = same_hand ? right : !right;
        auto second = KeymapKey(0, other_right ? 7 : 2, 0, other);
        set_keymap({prefix, first, second});
        idle_for(550);
        EXPECT_REPORT(driver, (get_tap_keycode(before)));
        EXPECT_EMPTY_REPORT(driver);
        tap_key(prefix, 35);
        VERIFY_AND_CLEAR(driver);
        idle_for(pause);

        std::vector<uint8_t> keys;
        report_keyboard_t last = {};
        uint8_t modifier = 0;
        uint8_t mods_on_other = 0;
        EXPECT_ANY_REPORT(driver).WillRepeatedly([&](report_keyboard_t &report) {
            for (auto key : report.keys) {
                if (key && std::find(std::begin(last.keys), std::end(last.keys), key) == std::end(last.keys)) {
                    keys.push_back(key);
                    if (key == get_tap_keycode(other)) {
                        mods_on_other = report.mods;
                    }
                }
            }
            modifier |= report.mods;
            last = report;
        });
        first.press();
        idle_for(gap);
        tap_key(second, dwell);
        idle_for(10);
        first.release();
        idle_for(10);
        EXPECT_EQ(get_mods(), 0);
        EXPECT_EQ(last.mods, 0);
        EXPECT_EQ(mods_on_other, modifier);
        EXPECT_THAT(last.keys, testing::Each(0));
        if (modifier) {
            EXPECT_EQ(modifier, QK_MOD_TAP_GET_MODS(mod));
            EXPECT_THAT(keys, testing::ElementsAre(get_tap_keycode(other)));
        } else {
            EXPECT_THAT(keys, testing::ElementsAre(get_tap_keycode(mod), get_tap_keycode(other)));
        }
        VERIFY_AND_CLEAR(driver);
        return modifier == 0;
    }
};

TEST_F(RoostTapModel, ShortcutsImmediatelyAfterText) {
    for (bool enabled : {false, true}) {
        tap_model_enabled = enabled;
        // Last letter of each word, 80 ms pause, then a nested chord.
        EXPECT_EQ(nested(LCTL_T(KC_K), KC_W, 80, 110, 70, false, LCTL_T(KC_D)), !enabled);
        EXPECT_EQ(nested(LCTL_T(KC_D), KC_U, 80, 110, 70, false, KC_T), !enabled);
        EXPECT_EQ(nested(LSFT_T(KC_F), KC_I, 80, 110, 70, false, KC_N), !enabled);
        EXPECT_EQ(nested(LSFT_T(KC_F), KC_O, 80, 110, 70, false, KC_Y), !enabled);
        EXPECT_EQ(nested(LCTL_T(KC_K), KC_B, 80, 110, 70, false, KC_G), !enabled);
        EXPECT_EQ(nested(LSFT_T(KC_J), KC_E, 80, 110, 70), !enabled);
        EXPECT_TRUE(nested(LCTL_T(KC_D), KC_B, 80, 110, 70, true, KC_G));
        EXPECT_TRUE(nested(LALT_T(KC_S), KC_I, 80, 110, 70, false, LCTL_T(KC_D)));
        EXPECT_TRUE(nested(LGUI_T(KC_A), KC_I, 80, 110, 70));
    }
}

TEST_F(RoostTapModel, FastTypingStillRolls) {
    tap_model_enabled = true;
    TestDriver driver;
    auto prefix = KeymapKey(0, 0, 0, KC_Q);
    auto first = KeymapKey(0, 3, 1, LSFT_T(KC_F));
    auto second = KeymapKey(0, 7, 0, KC_I);
    set_keymap({prefix, first, second});
    idle_for(550);
    EXPECT_REPORT(driver, (KC_Q));
    EXPECT_EMPTY_REPORT(driver);
    tap_key(prefix, 35);
    VERIFY_AND_CLEAR(driver);
    idle_for(80);
    EXPECT_REPORT(driver, (KC_F));
    EXPECT_REPORT(driver, (KC_F, KC_I));
    EXPECT_REPORT(driver, (KC_I));
    EXPECT_EMPTY_REPORT(driver);
    first.press();
    idle_for(75);
    second.press();
    idle_for(20);
    first.release();
    idle_for(50);
    second.release();
    run_one_scan_loop();
    VERIFY_AND_CLEAR(driver);
}

TEST_F(RoostTapModel, CompareNestedPairs) {
    for (bool enabled : {false, true}) {
        tap_model_enabled = enabled;
        EXPECT_EQ(nested(LSFT_T(KC_F), KC_I, 180, 20, 45), enabled);
        EXPECT_EQ(nested(LCTL_T(KC_D), KC_O, 190, 15, 40), enabled);
        EXPECT_EQ(nested(LGUI_T(KC_A), LALT_T(KC_L), 200, 15, 38), enabled);
        EXPECT_TRUE(nested(LSFT_T(KC_F), KC_I, 80, 30, 40));
        EXPECT_TRUE(nested(LSFT_T(KC_F), KC_E, 180, 20, 45, true));
        EXPECT_FALSE(nested(LSFT_T(KC_F), KC_I, 600, 20, 45));
        EXPECT_FALSE(nested(LSFT_T(KC_F), KC_I, 180, 70, 45));
        EXPECT_FALSE(nested(LSFT_T(KC_F), KC_I, 180, 20, 88));
        EXPECT_FALSE(nested(LSFT_T(KC_F), KC_I, 180, 210, 50));
        EXPECT_FALSE(nested(LCTL_T(KC_K), KC_C, 180, 10, 34));
        EXPECT_FALSE(nested(LCTL_T(KC_K), KC_B, 180, 10, 34));
        EXPECT_FALSE(nested(LCTL_T(KC_K), LCTL_T(KC_D), 180, 10, 34));
        EXPECT_FALSE(nested(LCTL_T(KC_K), LT(4, KC_Z), 180, 10, 34));
        EXPECT_FALSE(nested(LALT_T(KC_X), KC_O, 180, 10, 34));
        EXPECT_EQ(tap_model_overrides, enabled ? 4 : 0);
    }
}

TEST_F(RoostTapModel, MacroLayerToggle) {
    TestDriver driver;
    auto thumb = KeymapKey(0, 9, 3, LT(LAYER_MACROS, KC_DEL));
    auto toggle = KeymapKey(LAYER_MACROS, 4, 1, KC_NO);
    set_keymap({thumb, toggle, KeymapKey(0, 4, 1, KC_G), KeymapKey(LAYER_MACROS, 9, 3, KC_TRNS)});
    EXPECT_NO_REPORT(driver);
    thumb.press();
    idle_for(TAPPING_TERM + 1);
    expect_layer_state(LAYER_MACROS);
    tap_key(toggle);
    EXPECT_TRUE(tap_model_enabled);
    tap_key(toggle);
    EXPECT_FALSE(tap_model_enabled);
    thumb.release();
    run_one_scan_loop();
    expect_layer_state(0);
    VERIFY_AND_CLEAR(driver);
}

TEST_F(RoostTapModel, TimingSweep) {
    tap_stats_control(KC_T, true);
    for (auto mod : {LSFT_T(KC_F), LCTL_T(KC_D)}) {
        for (unsigned pause : {80, 180, 280, 380, 600}) {
            unsigned changed = 0;
            for (unsigned gap : {10, 20, 30, 40, 50, 60, 80}) {
                for (unsigned dwell : {30, 45, 60, 75}) {
                    SCOPED_TRACE(testing::Message() << mod << " pause=" << pause << " gap=" << gap << " dwell=" << dwell);
                    tap_model_enabled = false;
                    bool baseline = nested(mod, KC_I, pause, gap, dwell);
                    tap_model_enabled = true;
                    bool model = nested(mod, KC_I, pause, gap, dwell);
                    EXPECT_EQ(baseline, pause < FLOW_TAP_TERM);
                    if (pause >= TAP_PAUSE_LIMIT_MS || gap >= 50 || dwell >= 60) {
                        EXPECT_FALSE(model);
                    }
                    changed += model != baseline;
                }
            }
            printf("%s pause %u ms, %u/28 changed\n", mod == LSFT_T(KC_F) ? "Shift" : "Ctrl", pause, changed);
            if (pause == 80) {
                EXPECT_EQ(changed, mod == LSFT_T(KC_F) ? 22 : 23);
            }
        }
    }
    tap_stats_control(KC_T, true);
    auto totals = tap_stats_view().summary;
    EXPECT_EQ(totals.nested, 560);
    EXPECT_EQ(totals.shift, 280);
    EXPECT_EQ(totals.predicted, 39);
    EXPECT_EQ(totals.applied, 25);
}

TEST_F(RoostTapModel, ObserveWithoutChangingReports) {
    EXPECT_FALSE(nested(LSFT_T(KC_F), KC_I, 180, 20, 45));
    tap_stats_control(KC_T, true);
    EXPECT_EQ(tap_stats_view().summary.nested, 0);
    EXPECT_FALSE(nested(LSFT_T(KC_F), KC_I, 180, 20, 45));
    EXPECT_TRUE(nested(LSFT_T(KC_F), KC_I, 80, 30, 40));
    EXPECT_FALSE(nested(LCTL_T(KC_K), KC_C, 180, 10, 34));
    EXPECT_TRUE(nested(LSFT_T(KC_F), KC_E, 180, 20, 45, true));
    EXPECT_FALSE(nested(LSFT_T(KC_F), KC_I, 600, 20, 45));
    EXPECT_FALSE(nested(LALT_T(KC_X), KC_O, 180, 10, 34));
    tap_stats_control(KC_V, true);
    auto totals = tap_stats_view().summary;
    EXPECT_EQ(totals.nested, 4);
    EXPECT_EQ(totals.rolls, 0);
    EXPECT_EQ(totals.shift, 3);
    EXPECT_EQ(totals.evaluated, 1);
    EXPECT_EQ(totals.predicted, 1);
    EXPECT_EQ(totals.applied, 0);
    EXPECT_EQ(tap_model_overrides, 0);
    tap_stats_control(KC_V, true);
    EXPECT_EQ(tap_stats_view().bins[0][1], 1);
    EXPECT_EQ(tap_stats_view().bins[1][1], 3);
    tap_stats_control(KC_V, true);
    EXPECT_EQ(tap_stats_view().bins[1][1], 1);
    EXPECT_EQ(tap_stats_view().bins[2][1], 3);
    tap_stats_control(KC_V, true);
    EXPECT_EQ(tap_stats_view().bins[0][1], 1);
    EXPECT_EQ(tap_stats_view().bins[1][1], 2);
    EXPECT_EQ(tap_stats_view().bins[4][1], 1);
    tap_model_enabled = true;
    EXPECT_TRUE(nested(LSFT_T(KC_F), KC_I, 180, 20, 45));
    tap_stats_control(KC_T, true);
    EXPECT_EQ(tap_stats_view().summary.predicted, 2);
    EXPECT_EQ(tap_stats_view().summary.applied, 1);
    EXPECT_TRUE(nested(LSFT_T(KC_F), KC_I, 180, 20, 45));
    tap_stats_control(KC_V, true);
    EXPECT_EQ(tap_stats_view().summary.nested, 5);
    EXPECT_EQ(tap_stats_view().summary.applied, 1);
    EXPECT_EQ(tap_model_overrides, 2);
}

TEST_F(RoostTapModel, RollAndClearFromMacroLayer) {
    TestDriver driver;
    auto thumb = KeymapKey(0, 9, 3, LT(LAYER_MACROS, KC_DEL));
    auto toggle = KeymapKey(LAYER_MACROS, 4, 0, KC_NO);
    auto view = KeymapKey(LAYER_MACROS, 3, 2, KC_NO);
    auto clear = KeymapKey(LAYER_MACROS, 1, 2, KC_NO);
    auto first = KeymapKey(0, 3, 1, LSFT_T(KC_F));
    auto second = KeymapKey(0, 7, 0, KC_I);
    set_keymap({thumb, toggle, view, clear, first, second, KeymapKey(0, 4, 0, KC_T), KeymapKey(0, 3, 2, KC_V),
                KeymapKey(0, 1, 2, RALT_T(KC_X)), KeymapKey(LAYER_MACROS, 9, 3, KC_TRNS)});
    EXPECT_NO_REPORT(driver);
    thumb.press();
    idle_for(TAPPING_TERM + 1);
    tap_key(toggle);
    ASSERT_TRUE(tap_stats_active());
    EXPECT_FALSE(tap_model_enabled);
    thumb.release();
    run_one_scan_loop();
    VERIFY_AND_CLEAR(driver);

    EXPECT_ANY_REPORT(driver).Times(testing::AtLeast(2));
    first.press();
    idle_for(50);
    second.press();
    idle_for(25);
    first.release();
    idle_for(30);
    second.release();
    run_one_scan_loop();
    VERIFY_AND_CLEAR(driver);

    EXPECT_NO_REPORT(driver);
    thumb.press();
    idle_for(TAPPING_TERM + 1);
    tap_key(view);
    EXPECT_EQ(tap_stats_view().summary.rolls, 1);
    EXPECT_EQ(tap_stats_view().summary.nested, 0);
    tap_key(view);
    EXPECT_EQ(tap_stats_view().bins[2][0], 1);
    tap_key(view);
    EXPECT_EQ(tap_stats_view().bins[1][0], 1);
    tap_key(clear, 1100);
    EXPECT_EQ(tap_stats_view().summary.rolls, 1);
    tap_key(toggle);
    ASSERT_FALSE(tap_stats_active());
    tap_key(clear, 400);
    EXPECT_EQ(tap_stats_view().summary.rolls, 1);
    tap_key(clear, 1100);
    EXPECT_EQ(tap_stats_view().summary.rolls, 0);
    tap_key(view);
    EXPECT_EQ(tap_stats_view().bins[2][0], 0);
    thumb.release();
    run_one_scan_loop();
    EXPECT_EQ(tap_stats_view().page, TAP_GUIDE);
    VERIFY_AND_CLEAR(driver);
}
