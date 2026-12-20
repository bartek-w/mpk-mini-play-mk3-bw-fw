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

Requires the **GNU Arm Embedded Toolchain** (`arm-none-eabi-gcc`, `arm-none-eabi-as`, `arm-none-eabi-ld`, `arm-none-eabi-objcopy`, `arm-none-eabi-nm`) and Python 3:

```bash
make -C firmware/v00.31
```

This runs `tools/build_firmware.py`, reproduces the bit-identical `firmware/v00.31/mpk_mini_play_mk3_v00.31_at32.bin`, and validates every immutable region against `firmware/v00.23/mpk_mini_play_mk3_v00.23_at32.bin`.
