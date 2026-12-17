VIA_ENABLE = yes
DYNAMIC_MACRO_ENABLE = yes
ENCODER_ENABLE = no
MAXTOUCH_DEBUG = no
SPLIT_KEYBOARD = yes

OLED_ENABLE = yes
OLED_DRIVER = ssd1306
ifeq ($(OLED_ENABLE),yes)
    SRC += oled/roost.c
endif

WPM_ENABLE = yes
CAPS_WORD_ENABLE = yes
LAYER_LOCK_ENABLE = yes

ifeq ($(TAP_MODEL),yes)
    OPT_DEFS += -DTAP_MODEL_ENABLE
    SRC += tap_model.c tap_stats.c
endif
