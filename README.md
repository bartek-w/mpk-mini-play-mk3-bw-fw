# Akai MPK mini Play mk3 — CUSTOM FIRMWARE BW v00.31

> **USE AT YOUR OWN RISK**
>
> This repository contains **CUSTOM FIRMWARE BW v00.31** for the **Akai MPK mini Play mk3 (Artery AT32F415RBT7 CPU variant only)**.
>
> **Please note that custom firmware modifications are undertaken at your own risk and are not officially supported by Akai Professional.** Always verify your controller's CPU variant before flashing (see [firmware/v00.23/README.md](firmware/v00.23/README.md) and [tools/README.md](tools/README.md)).

## Demo Video

[![Akai MPK mini Play mk3 Custom Firmware: Looper & Metronome](https://img.youtube.com/vi/1sE_vnbfqY4/maxresdefault.jpg)](https://youtu.be/1sE_vnbfqY4)

Watch on YouTube: **[Akai MPK mini Play mk3 Custom Firmware: Looper & Metronome](https://youtu.be/1sE_vnbfqY4)** *(audio captured directly from the built-in Dream SAM2635 synth)*.

## Main Functions

- **Built-In Metronome** (3-tone Woodblock click & live OLED beat bars)
- **Shared Master Tempo Clock** (40–240 BPM)
- **8-Track Synchronized MIDI Looper** (USB MIDI & internal synth)
- **Looper Quantization** (Soft 50%, Soft 75%, Hard 100%)
- **Shared Groove Swing** (50%–64% across Looper, Arpeggiator & Drum Note Repeat)
- **Per-Loop & Global Looper Volume** (0–127% master multiplier)
- **Fast Retake & Bar-Aligned Recording** (automatic 1-bar count-in)
- **`KEYS` / `DRUMS` Focus Swap & Chord Pads** (Major & Smooth Voicing banks, live root selection)
- **Independent `KEYS` & `DRUMS` 6-Knob FX Routing**
- **Selectable Key & Pad Velocity Curves** (`NORM`, `SOFT`, `HARD`, `FLAT`)
- **Minimalistic OLED Interface** (stationary text, live beat & looper status)
- **Bootloader Safety & Software Bootloader Entry** (immutable hardware recovery preserved)

## Documentation

- **[End-User Guide (PDF)](docs/v00.31_USER_GUIDE.pdf)** — Minimalistic 4-page quick guide with exact OLED screens for everyday use.
- **[Complete Feature Reference (Markdown)](docs/v00.31_FEATURES.md)** — Full button/key map, MIDI channel routing, behavior reference, and technical specs.

## Flashing with an AI Agent

> **WARNING:** Custom firmware modifications are undertaken at your own risk and are not officially supported by Akai Professional. Always verify that your unit uses the **Artery AT32F415RBT7** CPU before flashing.

If you use an AI coding agent (e.g., Antigravity, Cursor, Codex, Claude Code), this repository includes step-by-step safety and flashing instructions in **[`AGENTS.md`](AGENTS.md)**. Open this repository in your agent and prompt it with:

```text
Read AGENTS.md and help me safely verify my Akai MPK mini Play mk3 CPU variant and flash CUSTOM FIRMWARE BW v00.31 (do not flash until you confirm my device is AT32F415 and I confirm).
```

To revert back to stock firmware later:

```text
Read AGENTS.md and help me revert my Akai MPK mini Play mk3 back to the original stock v00.23 firmware.
```

## Repository Structure

- [`AGENTS.md`](AGENTS.md) — Safety-first flashing instructions for AI agents.
- [`firmware/v00.23/`](firmware/v00.23/README.md) — Original stock Akai `v00.23` binary for AT32F415RBT7 (for reference and reverting).
- [`firmware/v00.31/`](firmware/v00.31/) — Ready-to-flash prebuilt binary ([`mpk_mini_play_mk3_v00.31_at32.bin`](firmware/v00.31/mpk_mini_play_mk3_v00.31_at32.bin), no compilation required) plus complete buildable source code for **CUSTOM FIRMWARE BW v00.31**.
- [`tools/`](tools/README.md) — Python scripts for CPU verification, image validation, USB HID flashing, reproducible builds from source, and local cross-platform Hardware-in-the-Loop (HIL) tests (`hil_v31_suite.py`).
- [`native/`](native/Makefile) — C++17 AT32F415 hardware emulator, 9 unit test suites (`23,053` assertions, Release + ASan/UBSan), 56 end-to-end CUJ tests, and 16 firmware/bootloader verification checks (`make -C native test`).
- [`docs/`](docs/) — End-user PDF guide and full Markdown feature documentation.

## Acknowledgments

A big thank you to **Akai Professional** and the **inMusic Support Team** for building such a fun, compact standalone instrument, providing the base stock `v00.23` firmware, and kindly allowing the original stock firmware file to be shared on GitHub as a safe factory recovery baseline for the community. All rights to the original hardware and stock firmware belong to Akai Professional / inMusic Brands, Inc.; custom firmware modifications in this repository are unofficial and not supported by Akai Professional.
