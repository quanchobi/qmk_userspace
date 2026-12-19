# Dilemma 3x5+3 Procyon `anderson` keymap

QWERTY with [home row mods](https://precondition.github.io/home-row-mods) and
[Miryoku-inspired layers](https://github.com/manna-harbour/miryoku), plus a
128x128 SH1107 OLED that shows a guide for the active layer.

Builds against [`bastardkb/bastardkb-qmk`](https://github.com/bastardkb/bastardkb-qmk)
`main` with the `bastardkb/bk_pointing_device` and `bastardkb/argos` modules
(see `keymap.json`). Argos uses VIA's USB protocol and dynamic keymap
storage. The keyboard works without opening a configurator.

## Layers

| Layer      | Reached by                                      | Contents                                     |
| ---------- | ----------------------------------------------- | -------------------------------------------- |
| Base       | —                                               | QWERTY, GUI/Alt/Ctrl/Shift on the home row   |
| Function   | hold `Tab`                                      | F1–F12, Print Screen, Scroll Lock, Pause     |
| Navigation | hold `Space`                                    | Arrows on HJKL, Home/PgDn/PgUp/End, Insert, Caps Lock, Print Screen |
| Media      | hold `Esc`                                      | Volume, track, play/stop, RGB effect/toggle  |
| Pointer    | hold `Z` or `/`, or move the trackpad           | Mouse buttons, scroll, pointing modes, DPI   |
| Numeral    | hold `Backspace`                                | Numpad on the left hand                      |
| Symbols    | hold `Enter`                                    | Shifted symbols on the left hand             |
| Macros     | hold `Delete`                                   | Record, stop and replay two QMK macros       |

The pointer layer is also the auto mouse layer (`AUTO_MOUSE_DEFAULT_LAYER 4`):
touching the trackpad activates it.

## Typing and layer shortcuts

- Chordal Hold treats quick same-hand rolls on mod-taps as letters. For a
  shortcut, use the modifier on the opposite hand (e.g. hold `K` and tap `C`
  for Ctrl+C), or wait out the tapping term before a same-hand shortcut.
  Permissive Hold recognizes a nested tap rather than activating a modifier
  immediately on the next key press. Layer-taps, including `Z` and `/`, still
  accept either hand.
- Hold `Space` and tap `P` for Caps Word (`CWD`). Type an identifier like
  `MAX_RETRIES`, then tap Space to return to normal typing. The regular
  Caps Lock key is still on Navigation.
- Hold `Tab` or `Space` and tap `G` to lock Function or Navigation. Hold
  `Backspace` or `Enter` and tap `H` to lock Numeral or Symbols. Release the
  thumb, then tap the same `G` or `H` again to unlock.

## Optional home-row experiment

Build with `qmk compile -kb bastardkb/dilemma/3x5_3_procyon -km anderson -e TAP_MODEL=yes`
and flash both halves. Ordinary builds omit the model. The experimental
build starts with normal Chordal Hold. Hold Delete until the Macros guide
appears, then tap the unused G position to switch the model on or off.
The guide shows `G ON` or `G OFF` and a count of holds changed to taps
since power-up (maximum 255). Rebooting turns it off and clears the count.

With `G OFF`, Flow Tap can send a letter immediately when you start a
shortcut within its configured window (150 ms by default). With `G ON`,
an unmodified D, K, F or J on Base after a letter or Space can wait for
release order. This can delay the letter until release. The G counter
only counts holds changed to taps, so a recovered shortcut adds nothing.

In a scratch buffer, compare words like `file`, `do` and `also` with
shortcuts immediately after text. Hold K and tap W for Ctrl+W, D and U
for Ctrl+U, F and I or O for capitals, and K and B for Ctrl+B. Release
the second key first. Quick same-hand D+B still types letters.

### How the model decides

[tap_model.c](tap_model.c) uses a 4-input, 4-ReLU, 1-output network with
25 hand-written signed 8-bit weights and biases. It uses 32-bit integer
accumulators. Each hidden row contains the weights for the following inputs
in order, followed by its bias.

1. Milliseconds between the two key presses.
2. Milliseconds the second key was held.
3. Time from the preceding letter or Space release to the first press,
   in 10 ms units.
4. A flag for Ctrl, Alt or GUI on the first key. Shift gets zero.

Only a positive score changes a hold to a tap. The decision runs on the
second key's release, while the first is still held. It adds no timeout.
The model looks at opposite-hand home-row mod taps followed by letters on
Base, within 450 ms of recent typing. For Ctrl and Shift, a nested tap
lasting at least 60 ms keeps the hold even if the presses were close
together. Shorter nested taps can still produce two letters. The model
also skips Ctrl+B/C/D/Z. Layer taps and same-hand rolls keep QMK's rules.
There is no training, persistent typing history or host software.

### Collecting timing statistics

Collection and the model both start off. For a baseline, leave `G OFF` and
hold Delete until the Macros guide appears. Tap `T`, release Delete and
type normally. A highlighted WPM readout on Base means collection is live.
The model scores eligible pairs in the background while `G OFF` keeps
the usual QMK decisions. Pairs settled early by Flow Tap never reach
the model, so the number evaluated can differ between settings.

| While holding Delete | Action |
| --- | --- |
| Tap `T` | Start, pause or resume collection and show totals |
| Tap `V` | Cycle through totals, gap, overlap, pause and the guide |
| Hold `X` for one second while paused | Release `X` before Delete to clear the statistics |
| Tap `G` | Toggle model decisions independently of collection |

![Timing screens with simulated counts](oled/timing-guide.png)

The collector counts consecutive overlapping presses on Base that start
with an unmodified home-row mod and continue with an opposite-hand letter.
A third press before either release replaces the pending pair. A **roll**
releases the first key first. A **nested** pair releases the second key
first. This includes fast pairs that Flow Tap handles before the model.

- **Gap** measures the time between presses in milliseconds.
- **Overlap** measures how long both keys were down. For nested pairs this
  is the second key's entire dwell time.
- **Pause** measures from the preceding letter or Space release to the
  first press. `OTHER` includes pauses of 450 ms or more and missing context.

`SHIFT PAIRS` counts pairs that started on a Shift mod-tap. `EVALUATED`
counts model decisions, `WOULD TAP` counts positive predictions and
`APPLIED` counts those that changed a hold into a tap. These counts cannot
tell which action you intended. To compare intentional shortcuts with fast
typing, run separate sessions and note the four screens before clearing.

Only aggregate counts are kept in RAM. The collector saves no text, key
identities or event history and sends no statistics to the computer.
Each count stops at 65,535. Pausing preserves the counts until you clear
them or power down. The separate G override counter resets on reboot.

### Replaying the experiment

From this keymap directory, use a disposable BastardKB QMK checkout with
its test dependencies installed. The commands assume the test directory
doesn't exist yet.

```sh
cp -R tests/roost_tap_model "$QMK_HOME/tests/" &&
cp tap_model.c tap_model.h tap_stats.c tap_stats.h layers.h "$QMK_HOME/tests/roost_tap_model/" &&
make -C "$QMK_HOME" test:roost_tap_model
```

The host tests replay key events through QMK with Chordal Hold, Permissive
Hold and the default 150 ms Flow Tap term. They check USB reports with the
model off and on. With QMK revision `74f820a6`, the sweep changed 59 of 280
synthetic nested pairs. At an 80 ms pause, 45 taps became holds. At
180–380 ms, 14 holds became taps. Nothing changed at 600 ms. The sweep
measures behavior, not accuracy. Separate tests check the mixed shortcuts
and a rolling `fi` after an 80 ms pause.

## Dynamic macros

Hold `Delete` with your right thumb and tap a key on the left.

| Action | Slot 1 | Slot 2 |
| ------ | ------ | ------ |
| Record | `W` | `E` |
| Play | `S` | `D` |
| Stop recording | `F` | `F` |

Release both keys after starting a recording. The keyboard returns to Base
and the OLED replaces WPM with `REC 1` or `REC 2`. Type the sequence, then
hold `Delete` and tap `F`. For example, record `git status` without Enter
to insert it at the shell prompt whenever you hold `Delete` and tap `S`.

[QMK dynamic macros](https://docs.qmk.fm/features/dynamic_macros) share
256 key events (about 128 ordinary taps). Recording replaces that slot.
Playback is disabled during recording to prevent recursion. Both slots
live in RAM and clear on reset or power loss.

## Pointer layer

```
 BOOT  CLR   TABS  DPI   SDPI    SDPI  WHL↓  WHL↑  CLR   BOOT
 GUI   ALT   CTL   SFT   HIST    ←     ↓     ↑     →     ZOOM⇄
 ___   DRAG  SNIP  BTN3  BRIT    CUR⇄  BTN3  SNIP  DRAG  ___
             BTN3  BTN2  BTN1    BTN1  BTN2  BTN3
```

- `MS_WHLD` / `MS_WHLU` on U / I scroll down / up.
- `DPI_MOD` cycles the DPI of the active mode, `S_D_MOD` the sniping DPI. Hold
  Shift to step backward.
- Hold-to-activate modes, active while held: `SNIPING` (lower DPI),
  `DRGSCRL` (trackpad scrolls), `PTABS` (Ctrl+Tab / Ctrl+Shift+Tab),
  `PHIST` (undo / redo: Ctrl+Z / Ctrl+Shift+Z), `PBRIGHT` (keyboard RGB
  brightness).
- Toggle modes, tap to turn on and tap again to turn off: `CUR_TOG`
  (trackpad sends arrow keys), `PZOOM_TOG` (vertical swipes send Ctrl+`+` /
  Ctrl+`-`).
- `EE_CLR` resets the persisted keymap and pointing settings; `QK_BOOT`
  enters the bootloader.

Sniping can be enabled automatically whenever the pointer layer is active.
This is a runtime setting stored in EEPROM (`auto_precision_on_mouse_layer_enabled`),
changed through the Argos protocol, not a compile-time define.

Other module keycodes not mapped here: `DPI_RMOD`, `S_D_RMOD`, `SNP_TOG`,
`DRG_TOG`, `CURSOR`, `PZOOM`, `PVOLUME`/`PVOLUME_TOG`, `PTABS_TOG`,
`PHIST_TOG`, `PBRIGHT_TOG`, `INVX`, `INVY`, `PCUSTOM1`–`PCUSTOM5` (and their
`_TOG` variants). See `modules/bastardkb/bk_pointing_device/introspection.h`.

## Roost OLED

On the base layer the bat sways three pixels each way over 3.34 seconds.
The branch, feet and readouts stay fixed. The [seven layer guides](oled/roost-guides.png)
show the default keys for the highlighted hand. VIA remaps do not change
the artwork.

QMK draws the WPM, DPI, active modifiers and lock indicators live. `CW`
means Caps Word, `CAP` means Caps Lock and `LK` means Layer Lock. The
Pointer guide shows the current pointing mode. A trailing `+` means
sniping is active alongside that mode.

![Sleeping fruit bat holding a fig](oled/roost.gif)

After 30 seconds without keyboard or trackpad input, the readouts give
way to falling leaves. The display turns off at 60 seconds of inactivity.
Input restores the current layer, including any layer you locked. Adjust
`ROOST_IDLE_MS` and `OLED_TIMEOUT` in [config.h](config.h) in milliseconds.

![Idle animation rendered from the firmware display buffer](oled/roost-idle.gif)

### Updating the artwork

The [Aseprite source](oled/roost.aseprite) contains the 12-frame `Sway`
loop and seven guides. After editing it, run this command from `oled/`
to regenerate the bitmaps. The exporter removes the sample values and
stores each distinct pose once. The firmware draws the leaves separately.

```sh
aseprite -b roost.aseprite --script export.lua > roost_frames.h.tmp && mv roost_frames.h.tmp roost_frames.h
```

### Canopy mockup

The [Canopy Aseprite project](oled/canopy.aseprite) uses a vertical banking
pose, a fig in the bat's mouth and a fruiting branch beside the readouts.
The `Bank` tag holds the eight-frame loop. The [seven other layer guides](oled/canopy-guides.png)
use a small profile portrait. This is a 128×128 monochrome preview, not part
of the firmware.

![Banking fruit bat](oled/canopy.gif)

### Nightshift mockups

These are design previews, not compiled into the firmware. The
[Aseprite source](oled/nightshift.aseprite) has two six-frame flight loops
and seven layer guides per pet. Each screen is 128×128, black and white.
The small split keyboard marks which hand the guide shows. Inverted status
labels show sample states: Ctrl on Navigation, Layer Lock on Numeral and
Caps Word on Symbols.

![Fig bat flight loop](oled/fig-bat.gif)

[Fig bat layers](oled/bat-guides.png) · [Compare both pets](oled/nightshift.gif) · [Anurognathus layers](oled/anuro-guides.png)

## Building

```sh
qmk compile -kb bastardkb/dilemma/3x5_3_procyon -km anderson
```

with `QMK_HOME` pointing at a `bastardkb-qmk` checkout and this repository as
the userspace (`git submodule update --init` for `modules/bastardkb`).

Back up any VIA remaps and macros before flashing. This firmware fork can
reset them when the build date changes. Flash the same UF2 to both halves
so they agree on how to sync input activity and OLED status.
For same-day upgrades from Roost, the firmware fills the five new keys
only if the saved Macros layer still matches the previous default.
If VIA keeps an older layout, assign
`CW_TOGG` (`0x7C73`) and `QK_LLCK` (`0x7C7B`) at the positions above.
