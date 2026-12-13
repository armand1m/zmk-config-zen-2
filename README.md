# Corne-ish Zen V2 Custom Configuration

![Corne-ish Zen Logo](img/Zen_R3_sticker.png)

**NOTE: This code is currently merged into ZMK Main.**

This repo is the official configuration of the Corne-ish Zen V2 low profile wireless mechanical keyboard. Use it to develop your own keymap and easily build your own ZMK firmware to run on your Corne-ish Zen. These steps will get you using your keymap on your keyboard in the fastest time possible. It uses the GitHub Actions feature to build your firmware online, rather than setting up a complex tool chain on your local computer.

If you are looking to dig deeper into ZMK and develop new functionality, it is recommended to follow the steps of installing ZMK as found on the official ZMK documentation site (linked below).

V2 PCBs were only used in the 3rd GB round (R3). To confirm which version you need, remove the bottom from the keyboard and look beside the Corne-ish Zen logo for a version number. Group Buy rounds 1 and 2 have V1 PCBs and R3 has V2 PCBs. (Also V2 PCBs have white power switches... V1 PCBs have black ones.)

## Keymap manual

Everything this keymap does, layer by layer. The pictures are generated from `config/corneish_zen.keymap` by `python3 scripts/draw_keymap.py` (re-run it after changing the keymap). Symbols are macOS ones: ⌘ Command, ⌥ Option, ⌃ Control, ⇧ Shift, ⌫ Backspace.

How to read the pictures:

- **Blue keys** do one thing when tapped and another when held (the small text says what holding does).
- **Green keys** switch layers. A dark green key is the one you're holding to be on that layer.
- **Grey text** means the key isn't set on this layer and falls through to the layer underneath (it does what the grey label says).
- **Empty grey keys** do nothing on this layer.
- **Orange pills** between two keys are combos: press both keys at the same moment.

This keymap is used on both the Zen V1 and V2 (`corneish_zen_v1_*` / `corneish_zen_v2_*` firmware files; flash the pair matching each keyboard).

### Layers at a glance

| Layer | How to get there | What it's for |
| --- | --- | --- |
| DEFAULT | always on | letters, Space, Enter, modifiers |
| NUMBERS | hold the right **outer** thumb | digits, vim-style arrows, undo/cut/copy/paste/redo |
| SYMBOL | hold the right **middle** thumb | all the shifted symbols and brackets |
| COMMANDS | hold **both** right middle + outer thumbs | Bluetooth, media, zoom, bootloader, Studio unlock, jiggler |
| JIGGLER | on COMMANDS, tap **C** (it stays on); tap **C** again to leave | turning the mouse jiggler on and off |

The right thumbs, from the middle of the keyboard outwards: **Enter/Shift**, **SYMBOL**, **NUMBERS**. The left thumbs, from the outside in: **⌥**, **⌘Space**, **Space/⌘**.

### DEFAULT (base layer)

![DEFAULT layer](img/keymap/default.svg)

| Key | Tap | Hold | Notes |
| --- | --- | --- | --- |
| Left edge, home row | Esc | ⌃ Control | Balanced: hold it and press another key to get ⌃+key right away (⌃D, ⌃U, ⌃R…). If you tap it and roll into the next key, you still get Esc. Counts as held after 200 ms. |
| Left inner thumb | Space | ⌘ Command | Counts as held only after 300 ms, so fast typing always gives spaces. Tap and then hold again within 175 ms to keep repeating spaces instead of holding ⌘. |
| Right inner thumb | Enter | ⇧ Shift | Same timing as Space. |
| Left middle thumb | ⌘Space | | Spotlight (or whatever launcher uses ⌘Space). |
| Left outer thumb | ⌥ Option | | |
| Bottom corners | ⇧ Shift | | Left and right Shift. |
| Top corners | Tab, ⌫ Backspace | | |

**Combos** (DEFAULT layer only). Press the two keys at the same moment (within 40 ms of each other). They don't fire if you typed anything in the previous 150 ms, so normal fast typing never triggers them.

| Keys | Gives | Why there |
| --- | --- | --- |
| J + K | Esc | Under your resting fingers: leave vim insert mode without reaching. |
| K + L | ⌫ Backspace | Saves the pinky stretch to the top-right corner. |
| S + D | Tab | Saves the pinky stretch to the top-left corner. |

### NUMBERS (hold the right outer thumb)

![NUMBERS layer](img/keymap/numbers.svg)

| Keys | Give |
| --- | --- |
| Top row Q–P | 1 2 3 4 5 6 7 8 9 0 |
| H J K L | ← ↓ ↑ → (vim directions) |
| Z X C V B | ⌘Z undo, ⌘X cut, ⌘C copy, ⌘V paste, ⇧⌘Z redo |
| Top-right corner | ⌫ Backspace |
| D F G, N M | nothing |

Everything else (grey) works as on DEFAULT, so you can hold Shift or Esc/Ctrl with the arrows, e.g. ⇧ + arrows to select.

### SYMBOL (hold the right middle thumb)

![SYMBOL layer](img/keymap/symbol.svg)

| Row | Keys → symbols |
| --- | --- |
| Top | Q `!` · W `@` · E `#` · R `$` · T `%` · Y `^` · U `&` · I `*` · O `(` · P `)` |
| Home | G `<` · H `-` · J `=` · K `[` · L `]` · ; `\` · ' `` ` `` |
| Bottom | B `>` · N `_` · M `+` · , `{` · . `}` · / `\|` · right Shift `~` |

Pairs sit next to each other: `( )` on O P, `[ ]` on K L, `{ }` on , and ., `< >` on G and B. The left home and bottom rows fall through to DEFAULT (letters and modifiers).

### COMMANDS (hold both right middle + outer thumbs)

![COMMANDS layer](img/keymap/commands.svg)

Holding SYMBOL and NUMBERS together switches to COMMANDS automatically. Keys that aren't set here fall through to SYMBOL, then NUMBERS, then DEFAULT; that's why V gives ⌘V (paste) here.

| Key | Does |
| --- | --- |
| Y | **BT Clear**: forgets the pairing of the *current* Bluetooth profile |
| U I O P ⌫ | Switch to Bluetooth profile **0 1 2 3 4** (left to right: index finger on U is profile 0) |
| R | ⌥⇧0 (an app shortcut) |
| J / K | ⌘- / ⌘+ (zoom out / in) |
| M | Mute |
| Left thumbs | ⏮ previous track, ⏭ next track, volume down |
| Right inner thumb | Volume up |
| ' | **Studio unlock** (needed before ZMK Studio can change the keymap) |
| C | Switch to the **JIGGLER** layer (stays on) |
| Bottom-left corner | **Bootloader** for the left half (update mode, see below) |
| Bottom-right corner | **Bootloader** for the right half |

### JIGGLER (on COMMANDS, tap C)

![JIGGLER layer](img/keymap/jiggler.svg)

- **F** turns the mouse jiggler on or off. While on, every 30 seconds it moves the pointer 2 pixels right and straight back, so the computer sees activity but the pointer doesn't drift. It also keeps the keyboard itself from going to sleep.
- **C** leaves the layer. The jiggler keeps running after you leave, until you come back and press F again.
- Every other key does nothing here, so you can't type by accident. If the keyboard seems dead, you're probably still on this layer: tap C.
- While the jiggler runs, the left screen shows **JIGGLER ON** where it normally says LAYERS.
- To change the timing or distance, edit `interval-ms` and `distance` in the `mjig` block of the keymap.

Full sequence to start it: hold both right middle + outer thumbs, tap **C**, let go, tap **F**, tap **C**.

### Bluetooth profiles

The keyboard remembers up to 5 computers (profiles 0–4). Switch with COMMANDS + U/I/O/P/⌫. To pair a new computer, switch to a free profile (or clear one with COMMANDS + Y) and pair from the computer's Bluetooth settings. The left screen shows the profile number: a plain Bluetooth icon with the number when connected, crossed out when that computer isn't connected, and a "searching" icon when the profile isn't paired yet. With USB plugged in, it types over USB and shows the USB logo.

### Left screen

From top to bottom: battery, connection (USB or Bluetooth profile), and the active layer. The layer name only changes once a layer has stayed on for half a second, so quick NUMBERS/SYMBOL taps don't make the screen redraw. The right half's screen shows the Zen logo.

## Firmware and screen details

**Flashing without the reset button (bootloader keys)**

The bootloader keys put a half into update mode, the same as double-tapping its reset button. Each one only affects the half it is on:

| Half  | Key (on COMMANDS)                                  |
| ----- | -------------------------------------------------- |
| Left  | bottom-left corner (where Left Shift is)           |
| Right | bottom-right corner (where Right Shift is)         |

1. Plug the half you want to flash into the computer with USB.
2. Hold the middle + outer right thumb keys (COMMANDS) and press that half's corner key.
3. The half shows up as a USB drive; copy its `.uf2` file onto it.

The right half's key only works while that half is running normal firmware and connected to the left half (the press travels through the left half). If a half is stuck and its reset button is broken, briefly bridging the button's two pads twice (tweezers or a wire) does the same as a double-tap.

**Which firmware is on the right half?** Plug it in over USB. It shows up as `Zen v2 R <commit>` (or `Zen v1 R <commit>`), where `<commit>` is the first 7 characters of the commit CI built it from. Check with `system_profiler SPUSBDataType | grep "Zen v"`. Firmware built before this change shows up as `ZMK Project` instead. If it shows up as a drive, the half is in update mode.

**Screen:** the layer name on the left screen only changes once a layer has stayed active for half a second, so quick SYMBOL/NUMBERS taps don't make the e-ink redraw (that kept it busy and delayed the battery and connection icons). Change the delay with `CONFIG_ZMK_ZEN_LAYER_STATUS_DELAY_MS` in `config/corneish_zen.conf`.

**Connection icon:** also drawn by `src/zen_status.c`, with the board's icons. Unlike the board's version, it doesn't stay on the USB logo after you unplug USB before Bluetooth has connected: it then shows the active Bluetooth profile's state (crossed out while disconnected, or the advertising icon if that profile isn't paired yet), and switches to the connected icon once Bluetooth connects.

**No-flash screen updates:** this repo drives the e-ink with its own driver (`src/display/zen_epd.c`, switched on in `config/corneish_zen.overlay`). Normal updates only change the pixels that differ, without the black/white flashing. To clear the faint ghosting this leaves, it does one flashing full refresh at startup, after every 25 updates, and when the keyboard goes idle. Tune it in `config/corneish_zen.conf` (`CONFIG_ZEN_EPD_FULL_REFRESH_EVERY`, `CONFIG_ZEN_EPD_FULL_REFRESH_ON_IDLE`), or set `CONFIG_ZEN_EPD_PARTIAL=n` to go back to flashing updates only.

## Debugging the screen

`corneish_zen_v2_left_debug` is the normal V2 left firmware plus USB logging. Every 10 seconds it reports how much of the screen's memory pool (LVGL) is in use. To read it, flash it to the left half, plug the left half in over USB, and run `screen /dev/tty.usbmodem* 115200` (quit with Ctrl-A then K). Look for lines like `LVGL heap: 3100 used, 4900 free, 3600 peak (pool 8192)`. A peak near the pool size means the screen is running out of memory. It also logs each screen refresh with how long it took, `Panel still busy … will reset it` if the panel stops responding (the driver then resets it and redraws), and `Display queue blocked for N s` if the screen task itself is stuck.

## ZMK Studio (live keymap editing)

Flash `corneish_zen_v2_left_with_studio` (or `corneish_zen_v1_left_with_studio`) to the left half instead of the plain left firmware; the right half uses its normal file.

1. Plug the left half in over USB and open https://zmk.studio in Chrome or Edge (or the desktop app).
2. Unlock it: hold both right thumbs (COMMANDS) and press the `'` key.
3. Edit; changes apply immediately and are saved on the keyboard.

Studio changes live on the keyboard and override `config/corneish_zen.keymap`. To keep this repo the source of truth, copy changes back here, and use "Restore Stock Settings" in Studio to drop them.

## Zen V1: connection fixes and settings reset

The V1 builds add (via `cmake-args` in `build.yaml`) a stronger Bluetooth signal (`TX_PWR_PLUS_8`) and deep sleep after 4 hours instead of 1.

If the V1 still drops or the halves stop talking to each other, reset its stored pairings (this erases all Bluetooth profiles):

1. Put the left half in bootloader mode and flash `settings_reset-corneish_zen_v1_left`.
2. Do the same on the right half with `settings_reset-corneish_zen_v1_right`.
3. Flash the normal `corneish_zen_v1_left` / `corneish_zen_v1_right` firmware.
4. Press reset on both halves at the same time so they pair with each other.
5. Remove the keyboard from the Mac's Bluetooth settings and pair it again.

The reset firmware has Bluetooth off, so the keyboard won't show up until step 3 is done.

> **Warning: the V1 right half has a broken reset button.** Don't flash `settings_reset` to a half whose reset button doesn't work. The reset firmware has no keymap and no Bluetooth, so the bootloader key can't reach that half anymore, and the only way back into update mode is the reset button (or bridging its pads, see above). Fix the button first.

## Resources

- The [official ZMK Firmware GitHub](https://github.com/zmkfirmware/zmk) repository. View the keymaps for other boards and shields as a starting point for your keymap.
- The [official ZMK Documentation](https://zmk.dev/docs) web site. Find the answers to many of your questions about ZMK Firmware.
- The [official ZMK Discord Server](https://discord.gg/8cfMkQksSB). Instant conversations with other ZMK developers and users. Great technical resource!

## Instructions

1. Log into, or sign up for, your personal GitHub account.
2. Fork this repository to your local computer, and then push it to your GitHub personal account. ([instructions](https://docs.github.com/en/get-started/quickstart/fork-a-repo))
3. Edit the keymap file(s) to suit your needs
4. Commit and push your changes to your personal repo. Upon pushing it, GitHub Actions will start building a new version of your firmware with the updated keymap.

## Firmware Files

To locate your firmware files...

1. log into GitHub and navigate to your personal config repository you just uploaded your keymap changes to.
2. Click "Actions" in the main navigation, and in the left navigation click the "Build" link.
3. Select the desired workflow run in the centre area of the page (based on date and time of the build you wish to use). You can also start a new build from this page by clicking the "Run workflow" button.
4. After clicking the desired workflow run, you should be presented with a section at the bottom of the page called "Artifacts". This section contains the results of your build, in a file called "firmware.zip"
5. Download the firmware zip archive and extract the two .uf2 files. They are named according to which side they need to be flashed to.
6. Flash the firmware to your keyboard by double-clicking the reset button to put the it in bootloader mode. A window should pop up showing the contents of the storage on the keyboard. Drag and drop the correct .uf2 file into the window. When the upload is complete the window will close and the keyboard will exit bootloader mode.

Your keyboard is now ready to use.
