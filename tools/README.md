# Build & Flashing Tools

All tools are written in Python 3 (`3.10+`) and require **no third-party Python packages on Linux** (native `/dev/hidraw*` support). On macOS or Windows, install `hidapi` (`pip install hidapi`) for USB HID access.

## 1. Verify Your CPU Variant (Read-Only)

1. Unplug the MPK mini Play mk3 from USB (and turn it off if on battery).
2. Hold **`KEYS` + `PADS A/B`** while plugging the USB cable back in. The unit starts in USB HID bootloader mode.
3. Run:
   ```bash
   python3 tools/flash_mpk.py --probe
   ```
4. Confirm `"at32f415_compatible": true` (`"mcu_type": 2`, `AT32F415`). **Stop immediately if a different MCU is reported.**

> **Linux permissions note:** Accessing `/dev/hidraw*` typically requires `sudo` or a udev rule granting access to USB VID `09e8` / PID `0050`.

## 2. Validate a Firmware Binary Offline

```bash
python3 tools/flash_mpk.py --verify firmware/v00.31/mpk_mini_play_mk3_v00.31_at32.bin
```

This checks image size (`128 KiB`), trailer checksum, vector table bounds, and SHA-256 hashes of all 7 immutable Flash regions (Active & Staged Bootloaders, App sentinel, User Favorites NVM, Last-Page defaults, and trailer markers).

## 3. Flash CUSTOM FIRMWARE BW v00.31 (or Revert to Stock `v00.23`)

With the controller in bootloader mode (`KEYS` + `PADS A/B` on USB plug-in):

```bash
# Flash CUSTOM FIRMWARE BW v00.31
python3 tools/flash_mpk.py --flash firmware/v00.31/mpk_mini_play_mk3_v00.31_at32.bin

# Revert to stock Akai v00.23
python3 tools/flash_mpk.py --flash firmware/v00.23/mpk_mini_play_mk3_v00.23_at32.bin
```

If the unit is already running **BW v00.31**, you can re-enter the bootloader automatically without unplugging USB by adding `--auto-enter-bootloader`:

```bash
python3 tools/flash_mpk.py --flash firmware/v00.31/mpk_mini_play_mk3_v00.31_at32.bin --auto-enter-bootloader
```

### Built-In Flash Safety
- Never writes to the Active Bootloader (`0x00000..0x04FFF`) or User Favorites NVM (`0x1CC00..0x1F7FF`).
- Refuses to flash unless `mcu_type == 2` (`AT32F415`) and all 7 immutable regions match stock SHA-256 hashes.
- Writes the App-valid sentinel (`0x1CBF0`) **last**, so an interrupted transfer leaves the unit safely in hardware bootloader mode (`KEYS` + `PADS A/B` always recovers).

## 4. Build `v00.31` From Source

Requires the **GNU Arm Embedded Toolchain** (`arm-none-eabi-gcc`, `arm-none-eabi-as`, `arm-none-eabi-ld`, `arm-none-eabi-objcopy`, `arm-none-eabi-nm`) and Python 3 (on macOS: `brew install arm-none-eabi-gcc`):

```bash
make -C firmware/v00.31
```

This runs `tools/build_firmware.py`, reproduces the bit-identical `firmware/v00.31/mpk_mini_play_mk3_v00.31_at32.bin`, and validates every immutable region against `firmware/v00.23/mpk_mini_play_mk3_v00.23_at32.bin`.

## 5. Local Hardware-in-the-Loop (HIL) Verification Suite

The repository includes a local, cross-platform HIL test suite (`tools/hil_v31_suite.py`, `tools/mpk_hil.py`, `tools/hil_worker.py`, `tools/hid_debug_worker.py`) that drives a real **MPK mini Play mk3** running **BW v00.31** over USB HID (`0xD0..0xD8`), captures live USB MIDI and stereo line-in audio in sync, and verifies 7 end-to-end scenarios (`HIL-01`..`HIL-07`: metronome timing, looper record/playback audio parity, drum note-repeat pressure, chord pads, knob FX filtering, and OLED/LED walkthrough).

### Hardware Setup
- Connect the MPK mini Play mk3 via **USB**.
- Connect the controller's **3.5 mm headphone/line output** to your computer's **line-in / audio interface input**.

### OS Dependencies
- **Linux:** No Python pip packages required (uses native `/dev/hidraw*`, `/dev/snd/midi*` / `amidi`, and `arecord`; optional `sounddevice`, `sox`, or `ffmpeg` also supported).
- **macOS:** Use Python `3.10+` (macOS's built-in `/usr/bin/python3` is `3.9`, so use Homebrew Python such as `python3.12` in a virtualenv) and install cross-platform HID, MIDI, and audio bindings (or use Homebrew `sox` / `ffmpeg` for audio):
  ```bash
  python3.12 -m venv .venv && source .venv/bin/activate
  pip install hidapi sounddevice python-rtmidi
  ```
  > **External USB sound card / macOS gain tip:** If your macOS default input is the built-in mono microphone, select your external stereo interface explicitly via `--audio-dev "<device name or id>"` (from `--list-audio`). On USB mic-in / audio dongles, turn the OS input gain down to minimum (`0 dB` / no mic boost) in **System Settings → Sound → Input** and optionally pass `--volume 0.95` to maximize synth SNR without clipping or amplifying USB ground-loop hum.

### Running HIL Tests Locally
```bash
# 1. Inspect detected HID/MIDI/audio backends and input devices
python3 tools/hil_v31_suite.py --list-audio
python3 tools/hil_v31_suite.py --probe

# 2. Run the full 7-scenario HIL suite (uses default OS audio input on macOS / auto ALSA on Linux)
python3 tools/hil_v31_suite.py

# 3. Run specific scenarios or select an explicit audio backend/device
python3 tools/hil_v31_suite.py --only HIL-01 HIL-02 --audio-backend sounddevice --audio-dev "Line"
```

Artifacts (`report.json`, `audio.wav`, `suite_summary.json`) are saved under `hil_runs/` (gitignored). Offline DSP and sync analyzer unit tests run automatically with `make -C native test` (`tools/test_mpk_hil_dsp.py`).
