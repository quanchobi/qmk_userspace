#include "test_common.hpp"
#include <algorithm>
using testing::_;
extern "C" {
#include "tap_model.h"
#include "layers.h"
}

class RoostTapModel : public TestFixture {
   protected:
    void SetUp() override {
        tap_model_enabled = false;
        tap_model_overrides = 0;
    }

    bool nested(uint16_t mod, uint16_t other, unsigned pause, unsigned gap, unsigned dwell, bool same_hand = false) {
        TestDriver driver;
        auto prefix = KeymapKey(0, 0, 0, KC_Q);
        auto first = KeymapKey(0, 3, 1, mod);
        auto second = KeymapKey(0, same_hand ? 2 : 7, 0, other);
        set_keymap({prefix, first, second});
        idle_for(550);
        EXPECT_REPORT(driver, (KC_Q));
        EXPECT_EMPTY_REPORT(driver);
        tap_key(prefix, 35);
        VERIFY_AND_CLEAR(driver);
        idle_for(pause);

        std::vector<uint8_t> keys;
        report_keyboard_t last = {};
        uint8_t modifier = 0;
        EXPECT_ANY_REPORT(driver).WillRepeatedly([&](report_keyboard_t &report) {
            for (auto key : report.keys) {
                if (key && std::find(std::begin(last.keys), std::end(last.keys), key) == std::end(last.keys)) {
                    keys.push_back(key);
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
        EXPECT_EQ(tap_model_overrides, enabled ? 3 : 0);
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
                    if (baseline || pause >= 450 || gap >= 50 || dwell >= 75) {
                        EXPECT_EQ(baseline, model);
                    }
                    changed += model != baseline;
                }
            }
            printf("%s pause %u ms, %u/28 changed\n", mod == LSFT_T(KC_F) ? "Shift" : "Ctrl", pause, changed);
        }
    }
}
