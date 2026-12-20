# Original Stock Firmware `v00.23` (AT32F415RBT7)

This directory contains the original Akai MPK mini Play mk3 firmware binary (`mpk_mini_play_mk3_v00.23_at32.bin`) provided for reference, build verification, and reverting a controller back to stock firmware.

## Hardware & CPU Compatibility Warning

- **Supported CPU ONLY:** **Artery `AT32F415RBT7`** (ARM Cortex-M4, 128 KiB Flash, 32 KiB SRAM).
- **Other Hardware Variants Exist:** Akai manufactured multiple hardware revisions of the MPK mini Play mk3 using **different microcontrollers** (for example, STM32-based variants). **Do NOT flash this binary (or BW v00.31) onto a different CPU variant.**
- **Verify Your CPU First:** Before flashing anything, put your device into bootloader mode (hold `KEYS` + `PADS A/B` while plugging in USB) and run the read-only probe tool:
  ```bash
  python3 tools/flash_mpk.py --probe
  ```
  Confirm the output reports:
  ```json
  "mode": "bootloader",
  "mcu_type": 2,
  "mcu_name": "AT32F415 (SUPPORTED)",
  "at32f415_compatible": true
  ```
  If `mcu_type` is `1` (`STM32`) or anything other than `2` (`AT32F415`), **do not flash** any firmware from this repository.

## Legal & Provenance Notice

This stock firmware binary (`mpk_mini_play_mk3_v00.23_at32.bin`, SHA-256 `24861d7cd7753b47deac9725c63593238b1172a6fa9276d894ca5de2758bf1d5`) was provided **"as is" by Akai Professional / inMusic Support**, who confirmed no objection to sharing the original firmware file on GitHub for community reference and recovery. All rights to the original firmware and hardware belong to Akai Professional / inMusic Brands, Inc.

For official Akai Professional software and firmware downloads, please also check the official Akai download page:
[https://www.akaipro.com/downloads-and-support/downloads/?product=MPK%20Mini%20Play/](https://www.akaipro.com/downloads-and-support/downloads/?product=MPK%20Mini%20Play/)

Custom firmware modifications in this repository are **unofficial**, undertaken strictly at your own risk, and **not officially supported by Akai Professional**.
