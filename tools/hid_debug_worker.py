#!/usr/bin/env python3
"""Local USB HID & MIDI debug driver for Akai MPK mini Play mk3 (BW v00.31).

Runs directly on the USB host:
  - Linux natively via `/dev/hidraw*` (Python 3 stdlib only)
  - macOS / Windows / fallback via `hidapi` (`pip install hidapi`)
Implements the host side of the firmware USB HID debug protocol (0xD0..0xD8).
"""

from __future__ import annotations

import argparse
import glob
import json
import os
from pathlib import Path
import re
import select
import signal
import struct
import subprocess
import sys
import time
from typing import Any

AKAI_VID = 0x09E8
AD21_PID = 0x0050
SRAM_BASE = 0x20000000
SRAM_SIZE = 0x8000
FLASH_SENTINEL_ADDR = 0x0801CBFE

BUTTON_IDS: dict[str, int] = {
    "knob_bank": 0,
    "knobs": 0,
    "knobs_a_b": 0,
    "pad_bank": 1,
    "pads": 1,
    "pads_a_b": 1,
    "internal_sounds": 2,
    "internal": 2,
    "favorites": 3,
    "fav": 3,
    "drums": 4,
    "keys": 5,
    "full_level": 6,
    "note_repeat": 7,
    "nr": 7,
    "oct_minus": 8,
    "oct-": 8,
    "oct_down": 8,
    "oct_plus": 9,
    "oct+": 9,
    "oct_up": 9,
    "arp": 10,
    "tap_tempo": 11,
    "tap": 11,
}

LED_NAMES: tuple[str, ...] = (
    "PAD_BANK_A",
    "PAD_BANK_B",
    "FAVORITES",
    "KEYS",
    "DRUMS",
    "INTERNAL_SOUNDS",
    "KNOB_BANK_A",
    "KNOB_BANK_B",
    "FULL_LEVEL",
    "OCT_MINUS",
    "ARP",
    "TAP_TEMPO",
    "OCT_PLUS",
    "NOTE_REPEAT",
    "UNUSED_14",
    "UNUSED_15",
)

PAD_LED_LUT: tuple[int, ...] = (17, 18, 19, 16, 20, 21, 22, 23)
PAD_ADC_LUT: tuple[int, ...] = (1, 3, 2, 0, 7, 4, 5, 6)
KNOB_ADC_LUT: tuple[int, ...] = (15, 10, 9, 8)
VOLUME_ADC_CH = 11
JOY_X_ADC_CH = 12
JOY_Y_ADC_CH = 14
POT_ADC_MAX = 0x0E65
JOY_ADC_CENTER = 0x0800


def parse_button_id(btn: str | int) -> int:
    if isinstance(btn, int):
        if 0 <= btn < 12:
            return btn
        raise ValueError(f"Button id out of range 0..11: {btn}")
    key = str(btn).strip().lower().replace(" ", "_")
    if key.isdigit():
        return parse_button_id(int(key))
    if key not in BUTTON_IDS:
        raise ValueError(f"Unknown button {btn!r}; valid names: {sorted(BUTTON_IDS)}")
    return BUTTON_IDS[key]


def clamp01(val: float) -> float:
    return max(0.0, min(1.0, float(val)))


def pad_pressure_to_adc(pressure: float) -> int:
    c = clamp01(pressure)
    if c <= 0.0:
        return 0
    return int(round(520.0 + c * (3900.0 - 520.0)))


def norm_pot_to_adc(norm: float) -> int:
    return int(round(clamp01(norm) * POT_ADC_MAX))


def joy_axis_to_adc(val: float) -> int:
    v = max(-1.0, min(1.0, float(val)))
    if v >= 0.0:
        return int(round(JOY_ADC_CENTER + v * (0x0FFF - JOY_ADC_CENTER)))
    return int(round(JOY_ADC_CENTER + v * JOY_ADC_CENTER))


def find_akai_hidraw() -> str | None:
    for uevent_path in sorted(glob.glob("/sys/class/hidraw/hidraw*/device/uevent")):
        try:
            txt = Path(uevent_path).read_text(encoding="utf-8", errors="replace")
        except OSError:
            continue
        if re.search(r"HID_ID=0003:000009[Ee]8:00000050\b", txt):
            return f"/dev/{Path(uevent_path).parent.parent.name}"
    return None


def find_akai_alsa_port() -> str | None:
    try:
        out = subprocess.check_output(["amidi", "-l"], stderr=subprocess.DEVNULL, text=True, timeout=5.0)
    except Exception:
        return None
    for line in out.splitlines():
        if "MPK mini Play" in line:
            parts = line.split()
            if len(parts) >= 2:
                return parts[1]
    return None


class HidRawSession:
    def __init__(self, dev_path: str) -> None:
        self.dev_path = dev_path
        self.fd = os.open(dev_path, os.O_RDWR | os.O_NONBLOCK)

    def close(self) -> None:
        if self.fd >= 0:
            os.close(self.fd)
            self.fd = -1

    def __enter__(self) -> "HidRawSession":
        return self

    def __exit__(self, *args: object) -> None:
        self.close()

    def drain(self) -> None:
        while True:
            r, _, _ = select.select([self.fd], [], [], 0.0)
            if not r:
                break
            try:
                os.read(self.fd, 64)
            except BlockingIOError:
                break

    def xfer(self, pkt32: bytes, timeout_s: float = 2.0, expected_cmd: int | None = None) -> bytes:
        if len(pkt32) != 32:
            raise ValueError(f"Expected 32-byte report, got {len(pkt32)}")
        self.drain()
        wire = b"\x00" + pkt32
        written = os.write(self.fd, wire)
        if written != len(wire):
            raise IOError(f"Short hidraw write: {written} != {len(wire)}")

        deadline = time.monotonic() + timeout_s
        while True:
            rem = deadline - time.monotonic()
            if rem <= 0:
                raise TimeoutError(f"Timed out waiting for HID reply to cmd 0x{pkt32[2]:02X}")
            r, _, _ = select.select([self.fd], [], [], rem)
            if not r:
                continue
            try:
                raw = os.read(self.fd, 64)
            except BlockingIOError:
                continue
            if len(raw) == 33 and raw[0] == 0x00:
                raw = raw[1:]
            if len(raw) >= 3 and raw[0] == 0x55 and raw[1] == 0x49:
                if len(raw) < 32:
                    raw = raw + bytes(32 - len(raw))
                if expected_cmd is None or raw[2] == expected_cmd:
                    return raw[:32]


class HidApiSession:
    """Optional cross-platform `hidapi` (`pip install hidapi`) transport for macOS / Windows / Linux."""

    def __init__(self, hid_mod: Any, path: bytes) -> None:
        self._dev = hid_mod.device()
        self._dev.open_path(path)
        self._dev.set_nonblocking(True)

    def close(self) -> None:
        if self._dev is not None:
            self._dev.close()
            self._dev = None

    def __enter__(self) -> "HidApiSession":
        return self

    def __exit__(self, *args: object) -> None:
        self.close()

    def drain(self) -> None:
        while self._dev.read(64):
            pass

    def xfer(self, pkt32: bytes, timeout_s: float = 2.0, expected_cmd: int | None = None) -> bytes:
        if len(pkt32) != 32:
            raise ValueError(f"Expected 32-byte report, got {len(pkt32)}")
        self.drain()
        wire = b"\x00" + pkt32
        written = self._dev.write(wire)
        if written < len(pkt32):
            raise IOError(f"Short hidapi write: {written}")

        deadline = time.monotonic() + timeout_s
        while time.monotonic() < deadline:
            data = self._dev.read(64)
            if not data:
                time.sleep(0.002)
                continue
            raw = bytes(data)
            if len(raw) == 33 and raw[0] == 0x00:
                raw = raw[1:]
            if len(raw) >= 3 and raw[0] == 0x55 and raw[1] == 0x49:
                if len(raw) < 32:
                    raw = raw + bytes(32 - len(raw))
                if expected_cmd is None or raw[2] == expected_cmd:
                    return raw[:32]
        raise TimeoutError(f"Timed out waiting for HID reply to cmd 0x{pkt32[2]:02X}")


def open_akai_hid() -> tuple[str, Any]:
    """Open the connected Akai MPK mini Play mk3 HID interface (Linux hidraw or cross-platform hidapi)."""
    hid_path = find_akai_hidraw()
    if hid_path is not None:
        return (f"hidraw:{hid_path}", HidRawSession(hid_path))

    try:
        import hid  # type: ignore[import-not-found]
    except ImportError:
        return ("", None)

    devices = hid.enumerate(AKAI_VID, AD21_PID)
    if not devices:
        return ("", None)
    path = devices[0]["path"]
    return (f"hidapi:{path!r}", HidApiSession(hid, path))


def make_dbg_packet(cmd: int, payload: bytes = b"") -> bytes:
    if not (0xD0 <= cmd <= 0xD8):
        raise ValueError(f"Debug command 0x{cmd:02X} outside 0xD0..0xD8")
    if len(payload) > 29:
        raise ValueError(f"Payload too long ({len(payload)} > 29)")
    pkt = bytearray(32)
    pkt[0:3] = bytes((0x55, 0x4F, cmd))
    pkt[3 : 3 + len(payload)] = payload
    return bytes(pkt)


def _check_reply_ok(rep: bytes, cmd: int) -> None:
    if len(rep) != 32 or rep[0] != 0x55 or rep[1] != 0x49 or rep[2] != cmd:
        raise RuntimeError(f"Unexpected HID reply header for 0x{cmd:02X}: {rep[:8].hex(' ')}")
    if rep[3] != 0:
        err_names = {1: "ERR_ARG", 2: "ERR_FULL"}
        raise RuntimeError(f"AD21 debug cmd 0x{cmd:02X} failed: {err_names.get(rep[3], f'status={rep[3]}')}")


def parse_info_reply(rep: bytes) -> dict[str, Any]:
    _check_reply_ok(rep, 0xD0)
    ver_maj, ver_min = rep[4], rep[5]
    hook_flags, flash_end, bss_end, adc_mask = struct.unpack_from("<IIII", rep, 6)
    sust_ovr = rep[22]
    tick_20us = struct.unpack_from("<Q", rep, 23)[0]
    return {
        "ver_maj": ver_maj,
        "ver_min": ver_min,
        "version_str": f"v{ver_maj:02x}.{ver_min:02x}",
        "hook_flags": hook_flags,
        "hook_flags_hex": f"0x{hook_flags:08X}",
        "flash_end": flash_end,
        "flash_end_hex": f"0x{flash_end:08X}",
        "flash_free_bytes": max(0, FLASH_SENTINEL_ADDR - flash_end),
        "mod_bss_end": bss_end,
        "mod_bss_end_hex": f"0x{bss_end:08X}",
        "sram_free_bytes": max(0, (SRAM_BASE + SRAM_SIZE) - bss_end),
        "adc_override_mask": adc_mask,
        "sustain_override": sust_ovr,
        "tick_20us": tick_20us,
    }


def parse_leds_reply(rep: bytes) -> dict[str, Any]:
    _check_reply_ok(rep, 0xD2)
    levels = list(rep[4:28])
    named: dict[str, int] = {}
    for idx, name in enumerate(LED_NAMES):
        if not name.startswith("UNUSED_"):
            named[name] = levels[idx]
    for pad_idx, led_idx in enumerate(PAD_LED_LUT):
        named[f"PAD_{pad_idx + 1}"] = levels[led_idx]
    return {
        "srclr_n": rep[28],
        "levels": levels,
        "named": named,
    }


def _decode_vel4(v4: int) -> int:
    if v4 == 0:
        return 0
    return 127 if v4 >= 15 else ((v4 << 3) | 7)


def _decode_seq_step(raw7: bytes) -> dict[str, Any]:
    notes: list[dict[str, Any]] = []
    vel_nibbles = (
        raw7[4] & 0x0F,
        (raw7[4] >> 4) & 0x0F,
        raw7[5] & 0x0F,
        (raw7[5] >> 4) & 0x0F,
    )
    for idx, (nbyte, v4) in enumerate(zip(raw7[:4], vel_nibbles)):
        if v4 > 0:
            notes.append({
                "voice": idx,
                "note": nbyte & 0x7F,
                "tied": bool(nbyte & 0x80),
                "vel4": v4,
                "vel": _decode_vel4(v4),
            })
    return {
        "notes": notes,
        "gate": raw7[6],
        "raw_hex": bytes(raw7).hex(),
    }


def parse_seq_state_reply(rep2: bytes) -> dict[str, Any]:
    _check_reply_ok(rep2, 0xD3)
    if rep2[4] != 2:
        raise RuntimeError(f"Unexpected seq state page id: {rep2[4]}")
    f5, f6, f7 = rep2[5], rep2[6], rep2[7]
    bpm = struct.unpack_from("<H", rep2, 8)[0]
    views = ("GRID", "STEP_EDIT", "MIX")
    tracks = ("DRUMS", "M1", "M2", "M3", "M4")
    sel_track = f7 & 0x07
    ui_view = f6 & 0x0F
    return {
        "active": bool(f5 & 0x01),
        "playing": bool(f5 & 0x02),
        "rec_live": bool(f5 & 0x04),
        "step_edit": bool(f5 & 0x08),
        "paused": bool(f5 & 0x10),
        "metronome": bool(f5 & 0x20),
        "ext_clk": bool(f5 & 0x40),
        "auto_follow": bool(f5 & 0x80),
        "ui_view": ui_view,
        "ui_view_name": views[ui_view] if ui_view < len(views) else f"VIEW_{ui_view}",
        "active_pat": "B" if (f6 & 0x10) else "A",
        "queued_pat_pending": bool(f6 & 0x20),
        "queued_pat": "B" if (f6 & 0x40) else "A",
        "sel_track": sel_track,
        "sel_track_name": tracks[sel_track] if sel_track < len(tracks) else f"T{sel_track}",
        "pad_mode": "B" if (f7 & 0x10) else "A",
        "knob_mode": "B" if (f7 & 0x20) else "A",
        "shift_held": bool(f7 & 0x40),
        "full_level": bool(f7 & 0x80),
        "bpm": bpm,
        "mute_mask": rep2[10],
        "solo_mask": rep2[11],
        "active_notes_cnt": rep2[12],
        "track": {
            "len": rep2[13],
            "play_step": rep2[14],
            "edit_step": rep2[15],
            "page": rep2[16],
            "div": rep2[17],
            "swing": rep2[18],
            "program": rep2[19],
            "vol": rep2[20],
            "default_gate": rep2[21],
            "cutoff": rep2[22],
            "reverb": rep2[23],
        },
        "edit_step_data": _decode_seq_step(rep2[24:31]),
        "beat_in_bar": rep2[31] & 0x03,
        "drum_brush_idx": (rep2[31] >> 4) & 0x0F,
    }


def parse_seq_step_reply(rep3: bytes) -> dict[str, Any]:
    _check_reply_ok(rep3, 0xD3)
    if rep3[4] != 3:
        raise RuntimeError(f"Unexpected seq step page id: {rep3[4]}")
    return {
        "play_steps": list(rep3[5:10]),
        "lens": list(rep3[10:15]),
        "programs": list(rep3[15:20]),
        "divs": list(rep3[20:25]),
        "step": _decode_seq_step(rep3[25:32]),
    }


def parse_state_replies(rep0: bytes, rep1: bytes) -> dict[str, Any]:
    _check_reply_ok(rep0, 0xD3)
    _check_reply_ok(rep1, 0xD3)
    if rep0[4] != 0 or rep1[4] != 1:
        raise RuntimeError(f"Unexpected state page ids: {rep0[4]}, {rep1[4]}")
    bpm = struct.unpack_from("<H", rep0, 11)[0]
    preset_raw = rep1[5:21].split(b"\x00", 1)[0]
    preset_name = preset_raw.decode("ascii", errors="replace")
    return {
        "keys_drums_mode": "drums" if rep0[5] == 1 else "keys",
        "keys_drums_mode_raw": rep0[5],
        "live_voice": rep0[6],
        "live_drum_kit": rep0[7],
        "internal_sounds_on": bool(rep0[8]),
        "amp_muted": bool(rep0[9]),
        "sam_reset_n": bool(rep0[10]),
        "bpm": bpm,
        "octave_raw": rep0[13],
        "octave_offset": rep0[13] - 4,
        "pad_bank": "B" if rep0[14] else "A",
        "knob_bank": "B" if rep0[15] else "A",
        "full_level": bool(rep0[16]),
        "arp_on": bool(rep0[17]),
        "nr_on": bool(rep0[18]),
        "fav_slot": rep0[19],
        "ui_screen_mode": rep0[20],
        "held_keys_cnt": rep0[21],
        "sustain_state": rep0[22],
        "volume_cc7": rep0[23],
        "batt_low_shutdown": rep0[24],
        "usb_conn_state": rep0[25],
        "seq_active": bool(rep0[26]),
        "preset_name": preset_name,
        "fx": {
            "filter": rep1[21],
            "resonance": rep1[22],
            "reverb": rep1[23],
            "chorus": rep1[24],
            "attack": rep1[25],
            "release": rep1[26],
        },
    }


class HidDebugClient:
    def __init__(self, session: Any) -> None:
        self.session = session

    def _xfer_ok(self, cmd: int, payload: bytes = b"") -> bytes:
        rep = self.session.xfer(make_dbg_packet(cmd, payload), timeout_s=2.0, expected_cmd=cmd)
        _check_reply_ok(rep, cmd)
        return rep

    def info(self) -> dict[str, Any]:
        return parse_info_reply(self._xfer_ok(0xD0))

    def screen(self) -> dict[str, Any]:
        buf = bytearray(512)
        for off in range(0, 512, 24):
            n = min(24, 512 - off)
            rep = self._xfer_ok(0xD1, struct.pack("<HB", off, n))
            if rep[6] != n:
                raise RuntimeError(f"Short OLED chunk length {rep[6]} != {n}")
            buf[off : off + n] = rep[7 : 7 + n]
        return {"vram_hex": buf.hex()}

    def leds(self) -> dict[str, Any]:
        return parse_leds_reply(self._xfer_ok(0xD2))

    def state(self) -> dict[str, Any]:
        r0 = self._xfer_ok(0xD3, b"\x00")
        r1 = self._xfer_ok(0xD3, b"\x01")
        return parse_state_replies(r0, r1)

    def seq_state(self) -> dict[str, Any]:
        return parse_seq_state_reply(self._xfer_ok(0xD3, b"\x02"))

    def seq_step(self, track: int, step: int, pat: int = 0) -> dict[str, Any]:
        if not (0 <= track < 5 and 0 <= step < 128 and 0 <= pat < 2):
            raise ValueError(f"Invalid seq_step args track={track} step={step} pat={pat}")
        res = parse_seq_step_reply(self._xfer_ok(0xD3, bytes((3, track, step, pat))))
        res.update({"req_track": track, "req_step": step, "req_pat": pat})
        return res

    def peek(self, addr_or_off: int, length: int) -> dict[str, Any]:
        off = addr_or_off - SRAM_BASE if addr_or_off >= SRAM_BASE else addr_or_off
        if off < 0 or length < 1 or off + length > SRAM_SIZE:
            raise ValueError(f"Invalid SRAM range offset=0x{off:X}, length={length}")
        out = bytearray()
        cur = off
        rem = length
        while rem > 0:
            n = min(24, rem)
            rep = self._xfer_ok(0xD4, struct.pack("<HB", cur, n))
            if rep[6] != n:
                raise RuntimeError(f"Short SRAM peek len {rep[6]} != {n}")
            out.extend(rep[7 : 7 + n])
            cur += n
            rem -= n
        return {"addr_hex": f"0x{SRAM_BASE + off:08X}", "length": length, "data_hex": out.hex()}

    def matrix(self, action: int, p0: int = 0, p1: int = 0, p2: int = 0) -> dict[str, Any]:
        rep = self._xfer_ok(0xD5, bytes((action & 0xFF, p0 & 0xFF, p1 & 0xFF, p2 & 0xFF)))
        return {"action": rep[4], "p0": rep[5], "p1": rep[6], "free_slots": rep[7]}

    def adc(self, mode: int, ch: int = 0, val: int = 0) -> dict[str, Any]:
        rep = self._xfer_ok(0xD6, struct.pack("<BBH", mode & 0xFF, ch & 0xFF, val & 0x0FFF))
        eff, mask = struct.unpack_from("<HI", rep, 6)
        return {"mode": rep[4], "ch": rep[5], "effective_val": eff, "override_mask": mask}

    def encoder(self, delta: int) -> dict[str, Any]:
        if delta == 0:
            return {"delta": 0, "accum": 0}
        rem = int(delta)
        last_acc = 0
        while rem != 0:
            step = max(-64, min(64, rem))
            rep = self._xfer_ok(0xD7, struct.pack("<b", step))
            last_acc = struct.unpack_from("<b", rep, 4)[0]
            rem -= step
        return {"delta": int(delta), "accum": last_acc}

    def sustain(self, mode: str | int) -> dict[str, Any]:
        if isinstance(mode, str):
            m = {"hw": 0, "auto": 0, "0": 0, "on": 1, "down": 1, "1": 1, "off": 2, "up": 2, "2": 2}.get(
                mode.strip().lower()
            )
            if m is None:
                raise ValueError(f"Unknown sustain mode {mode!r}")
        else:
            m = int(mode)
        rep = self._xfer_ok(0xD8, bytes((m & 0xFF,)))
        return {"sustain_override": rep[4]}

    def run_op(self, spec: dict[str, Any]) -> Any:
        op = str(spec["op"])
        if op == "info":
            return self.info()
        if op == "screen":
            return self.screen()
        if op == "leds":
            return self.leds()
        if op == "state":
            return self.state()
        if op == "seq_state":
            return self.seq_state()
        if op == "seq_step":
            return self.seq_step(int(spec["track"]), int(spec["step"]), int(spec.get("pat", 0)))
        if op == "snapshot":
            return {
                "info": self.info(),
                "state": self.state(),
                "leds": self.leds(),
                "screen": self.screen(),
            }
        if op == "peek":
            addr = int(str(spec["addr"]), 0)
            return self.peek(addr, int(spec["len"]))
        if op == "button":
            btn = parse_button_id(spec["button"])
            mode = str(spec.get("mode", "tap")).lower()
            if mode == "press":
                return self.matrix(1, btn)
            if mode == "release":
                return self.matrix(2, btn)
            hold_ms = float(spec.get("hold_ms", 25.0))
            after_ms = float(spec.get("after_ms", 20.0))
            r1 = self.matrix(1, btn)
            time.sleep(max(0.015, hold_ms / 1000.0))
            r2 = self.matrix(2, btn)
            if after_ms > 0:
                time.sleep(after_ms / 1000.0)
            return {"press": r1, "release": r2}
        if op == "key":
            key_idx = int(spec["key"])
            vel = int(spec.get("vel", 100))
            mode = str(spec.get("mode", "tap")).lower()
            if mode == "press":
                return self.matrix(3, key_idx, vel)
            if mode == "release":
                return self.matrix(4, key_idx)
            hold_ms = float(spec.get("hold_ms", 80.0))
            after_ms = float(spec.get("after_ms", 25.0))
            r1 = self.matrix(3, key_idx, vel)
            time.sleep(max(0.01, hold_ms / 1000.0))
            r2 = self.matrix(4, key_idx)
            if after_ms > 0:
                time.sleep(after_ms / 1000.0)
            return {"press": r1, "release": r2}
        if op == "pad":
            pad_idx = int(spec["pad"])
            if not (0 <= pad_idx < 8):
                raise ValueError(f"Pad index must be 0..7, got {pad_idx}")
            ch = PAD_ADC_LUT[pad_idx]
            pressure = float(spec.get("pressure", 0.8))
            mode = str(spec.get("mode", "strike")).lower()
            if mode == "hold":
                return self.adc(1, ch, pad_pressure_to_adc(pressure))
            if mode == "release":
                return self.adc(0, ch, 0)
            hold_ms = float(spec.get("hold_ms", 35.0))
            after_ms = float(spec.get("after_ms", 30.0))
            r1 = self.adc(1, ch, pad_pressure_to_adc(pressure))
            time.sleep(max(0.025, hold_ms / 1000.0))
            r2 = self.adc(0, ch, 0)
            if after_ms > 0:
                time.sleep(after_ms / 1000.0)
            return {"strike": r1, "release": r2}
        if op == "knob":
            knob_idx = int(spec["knob"])
            if not (0 <= knob_idx < 4):
                raise ValueError(f"Knob index must be 0..3, got {knob_idx}")
            ch = KNOB_ADC_LUT[knob_idx]
            res = self.adc(1, ch, norm_pot_to_adc(float(spec["value"])))
            time.sleep(float(spec.get("settle_ms", 12.0)) / 1000.0)
            return res
        if op == "volume":
            res = self.adc(1, VOLUME_ADC_CH, norm_pot_to_adc(float(spec["value"])))
            time.sleep(float(spec.get("settle_ms", 12.0)) / 1000.0)
            return res
        if op == "joystick":
            rx = self.adc(1, JOY_X_ADC_CH, joy_axis_to_adc(float(spec["x"])))
            ry = self.adc(1, JOY_Y_ADC_CH, joy_axis_to_adc(float(spec["y"])))
            time.sleep(float(spec.get("settle_ms", 12.0)) / 1000.0)
            return {"x": rx, "y": ry}
        if op == "encoder":
            res = self.encoder(int(spec["steps"]))
            time.sleep(float(spec.get("settle_ms", 20.0)) / 1000.0)
            return res
        if op == "sustain":
            res = self.sustain(spec["mode"])
            time.sleep(float(spec.get("settle_ms", 15.0)) / 1000.0)
            return res
        if op == "release_all":
            return self.matrix(5)
        if op == "clear_adc":
            return self.adc(2)
        if op == "clear_overrides":
            r_adc = self.adc(2)
            r_sust = self.sustain(0)
            r_mat = self.matrix(5)
            return {"adc": r_adc, "sustain": r_sust, "matrix": r_mat}
        if op == "sleep_ms":
            ms = float(spec["ms"])
            time.sleep(max(0.0, ms / 1000.0))
            return {"slept_ms": ms}
        if op == "raw_matrix":
            return self.matrix(6, int(spec["col"]), int(spec["row"]), int(spec["down"]))
        raise ValueError(f"Unsupported debug op: {op!r}")


def _stop_amidi_capture(proc: subprocess.Popen[str]) -> tuple[str, str]:
    if proc.poll() is None:
        proc.send_signal(signal.SIGINT)
    try:
        return proc.communicate(timeout=2.0)
    except subprocess.TimeoutExpired:
        proc.kill()
        return proc.communicate()


def execute_batch(batch: dict[str, Any]) -> dict[str, Any]:
    hid_transport, session = open_akai_hid()
    if session is None:
        raise RuntimeError(
            "Akai MPK mini Play mk3 HID device (09e8:0050) not found "
            "(on macOS/Windows install `pip install hidapi`; on Linux check `/dev/hidraw*` permissions)"
        )

    listen_s = float(batch.get("midi_listen_s", 0.0))
    amidi_proc: subprocess.Popen[str] | None = None
    midi_deadline = 0.0
    alsa_port = find_akai_alsa_port() if listen_s > 0.0 else None
    if listen_s > 0.0 and alsa_port:
        amidi_proc = subprocess.Popen(
            ["amidi", "-p", alsa_port, "-d"],
            stdout=subprocess.PIPE,
            stderr=subprocess.PIPE,
            text=True,
        )
        time.sleep(0.15)
        midi_deadline = time.monotonic() + listen_s

    results: list[Any] = []
    try:
        with session as dev:
            client = HidDebugClient(dev)
            for spec in batch.get("ops", []):
                results.append({"op": spec.get("op"), "result": client.run_op(spec)})
    except Exception:
        if amidi_proc is not None:
            _stop_amidi_capture(amidi_proc)
        raise

    midi_out: dict[str, Any] | None = None
    if amidi_proc is not None:
        rem = midi_deadline - time.monotonic()
        if rem > 0.0:
            time.sleep(rem)
        stdout, stderr = _stop_amidi_capture(amidi_proc)
        hex_bytes = [tok.upper() for tok in re.findall(r"\b([0-9A-Fa-f]{2})\b", stdout)]
        midi_out = {
            "alsa_port": alsa_port,
            "raw_lines": [ln.strip() for ln in stdout.splitlines() if ln.strip()],
            "hex_bytes": hex_bytes,
            "stderr": stderr.strip(),
        }

    out: dict[str, Any] = {"status": "ok", "hid_transport": hid_transport, "results": results}
    if midi_out is not None:
        out["midi_capture"] = midi_out
    return out


def main(argv: list[str] | None = None) -> int:
    ap = argparse.ArgumentParser(description=__doc__)
    ap.add_argument("--batch-json", type=str, help="JSON batch payload (reads stdin if '-')")
    args = ap.parse_args(argv)

    try:
        raw_txt = sys.stdin.read() if (args.batch_json in (None, "-")) else args.batch_json
        batch = json.loads(raw_txt)
        out = execute_batch(batch)
        print(json.dumps(out, indent=2))
        return 0
    except Exception as exc:
        print(json.dumps({"status": "error", "error": str(exc)}, indent=2))
        return 1


if __name__ == "__main__":
    raise SystemExit(main())
