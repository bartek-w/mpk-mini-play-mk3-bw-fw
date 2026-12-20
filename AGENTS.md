# Agent Flashing Guide — Akai MPK mini Play mk3 (CUSTOM FIRMWARE BW v00.31)

This file provides step-by-step instructions for AI coding agents helping a user verify and flash **CUSTOM FIRMWARE BW v00.31** (or revert to stock `v00.23`) onto an **Akai MPK mini Play mk3**.

## Mandatory Safety Rules

1. **Always warn the user before flashing:** Custom firmware modifications are undertaken at the user's own risk and are **not** officially supported by Akai Professional. Obtain explicit user confirmation before executing `--flash`.
2. **Never skip CPU verification:** Multiple hardware revisions of the MPK mini Play mk3 exist with different microcontrollers (e.g., STM32 vs. Artery AT32F415). You **must** confirm `"mode": "bootloader"`, `"mcu_type": 2`, and `"at32f415_compatible": true` via `tools/flash_mpk.py --probe` before flashing. If `mcu_type` is `1` (`STM32`) or anything other than `2` (`AT32F415`), **STOP IMMEDIATELY and refuse to flash**.
3. **Always use `tools/flash_mpk.py` as-is:** Do not bypass its offline image validation, immutable bootloader/NVM SHA-256 guards, or safe write ordering (`0x1CBF0` app-valid sentinel written last).
4. **Do not recompile unless asked:** The prebuilt ready-to-flash image is already at `firmware/v00.31/mpk_mini_play_mk3_v00.31_at32.bin`.

## Step-by-Step Flashing Procedure

### Step 1: Check Host Environment
- Ensure Python `3.10+` is available (`python3 --version`).
- **Linux:** `tools/flash_mpk.py` uses `/dev/hidraw*` directly with the Python standard library (no pip packages required). If opening `/dev/hidraw*` fails with a permission error, run with `sudo` or ask the user to grant access to USB VID `09e8` / PID `0050`.
- **macOS / Windows:** Check `python3 -c "import hid"`. If missing, install `hidapi` (`pip install hidapi`) before probing.

### Step 2: Validate the Firmware Binary Offline
Verify the target binary before touching the device:

```bash
python3 tools/flash_mpk.py --verify firmware/v00.31/mpk_mini_play_mk3_v00.31_at32.bin
```

Confirm `"status": "valid"`, `"version_str": "v00.31"`, `"stored_sum16": "0xbeb8"`, and `"sha256": "8114139488427bd9c3386cb6472784d12a763527fe6087806778ad505f21d658"`.

### Step 3: Probe Device & Enter Bootloader Mode (CPU Check)
Run a read-only probe first:

```bash
python3 tools/flash_mpk.py --probe
```

- **If `"connected": false`:** Ask the user to connect the MPK mini Play mk3 directly via USB (avoid unpowered hubs) and ensure it is switched to USB/ON, then probe again.
- **If `"mode": "app"`:**
  - Ask the user to put the unit into hardware bootloader mode:
    1. Unplug the USB cable (and turn the power switch off if using batteries).
    2. **Hold `KEYS` + `PADS A/B`** together.
    3. While holding both buttons, plug the USB cable back in, then release.
  - *(If the unit is already running `BW v00.31`, you may instead run `python3 tools/flash_mpk.py --enter-bootloader`.)*
  - Re-run `python3 tools/flash_mpk.py --probe`.
- **Verify CPU variant in bootloader output:**
  - **Required:** `"mode": "bootloader"`, `"mcu_type": 2`, `"mcu_name": "AT32F415 (SUPPORTED)"`, `"at32f415_compatible": true`.
  - **If `mcu_type != 2`:** Report the detected MCU to the user and **abort immediately**.

### Step 4: Confirm Risk Warning & Flash
1. Explicitly remind the user that flashing custom firmware is at their own risk and not officially supported by Akai Professional, and ask for confirmation to flash `CUSTOM FIRMWARE BW v00.31`.
2. Once confirmed, run:

```bash
python3 tools/flash_mpk.py --flash firmware/v00.31/mpk_mini_play_mk3_v00.31_at32.bin
```

3. Verify the JSON result reports:
   - `"status": "ok"`
   - `"post_write_c4_hex"` beginning with `55 49 F4 00 31`
   - `"post_reset_probe": { ..., "mode": "app" }`
4. Report completion (flash duration, retries, version) and point the user to `docs/v00.31_USER_GUIDE.pdf`.

## Reverting to Stock `v00.23` or Recovering an Interrupted Flash

The hardware bootloader (`0x00000..0x04FFF`) is never erased or overwritten, and the app-valid sentinel (`0x1CBF0`) is flashed last. If a flash is interrupted or the user wants to return to stock Akai firmware:

1. Enter hardware bootloader mode (hold **`KEYS` + `PADS A/B`** while plugging in USB) and verify with `python3 tools/flash_mpk.py --probe` (`mcu_type == 2`).
2. Flash the stock AT32F415 image:

```bash
python3 tools/flash_mpk.py --flash firmware/v00.23/mpk_mini_play_mk3_v00.23_at32.bin
```

## Optional: Rebuilding From Source

Only if the user asks to rebuild or modify the firmware (requires `arm-none-eabi-gcc` / `binutils-arm-none-eabi`):

```bash
make -C firmware/v00.31
```
