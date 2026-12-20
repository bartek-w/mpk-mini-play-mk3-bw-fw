#!/usr/bin/env python3
"""Local synchronized Hardware-in-the-Loop (HIL) worker for Akai MPK mini Play mk3 (BW v00.31).

Runs directly on the USB/audio host (Linux or macOS). Imports and reuses
`hid_debug_worker.py` in the same directory for the 0xD0..0xD8 HID debug protocol,
while adding:
  - Generic cross-platform audio input capture (`auto` selects `arecord` on Linux,
    or `sounddevice` / `sox` / `ffmpeg` on macOS, Linux, and Windows) with exact
    `time.monotonic()` alignment of sample index 0 (`audio_start_offset_ms`).
  - Low-jitter USB MIDI capture via Linux rawmidi (`/dev/snd/midiC*D*`), `amidi`,
    or cross-platform `python-rtmidi` (CoreMIDI on macOS / WinMM / ALSA) with full
    MIDI 1.0 framing (running status, SysEx, interleaved Real-Time).
  - Sub-2 ms timeline execution (`sleep`, `wait_midi`, `button`, `key`, `pad`, `knob`,
    `encoder`, `volume`, `joystick`, `sustain`, `clear_overrides`, `snapshot`, `mark`).
  - Guaranteed `finally:` hardware override cleanup so the Akai is never left stuck.
"""

from __future__ import annotations

import argparse
from datetime import datetime, timezone
import json
import os
from pathlib import Path
import re
import select
import shutil
import signal
import subprocess
import sys
import threading
import time
import wave
from typing import Any, Callable

try:
    import hid_debug_worker  # type: ignore[import-not-found]
except ImportError:
    from tools import hid_debug_worker  # type: ignore[no-redef]


DEFAULT_AUDIO_BACKEND = "auto"
DEFAULT_AUDIO_DEV = "auto"
DEFAULT_SAMPLE_RATE = 48000
DEFAULT_CHANNELS = 2
DEFAULT_AUDIO_SETTLE_MS = 1100.0
DEFAULT_TAIL_MS = 300.0
DEFAULT_MIXER_CARD = 0
DEFAULT_LINE_BOOST = 1
DEFAULT_CAPTURE_LEVEL = 61
SUPPORTED_AUDIO_BACKENDS = ("auto", "sounddevice", "arecord", "sox", "ffmpeg")


def render_oled_ascii(vram: bytes) -> str:
    """Render 512-byte 128x32 SSD1306 VRAM as a bordered 16-row Unicode half-block display."""
    if len(vram) != 512:
        raise ValueError(f"Expected 512 B SSD1306 VRAM, got {len(vram)} B")
    pix = [[0] * 128 for _ in range(32)]
    for page in range(4):
        base = page * 128
        for x in range(128):
            col_byte = vram[base + x]
            for bit in range(8):
                pix[page * 8 + bit][x] = (col_byte >> bit) & 1
    border = "+" + "-" * 128 + "+"
    lines = [border]
    for y in range(0, 32, 2):
        top_row = pix[y]
        bot_row = pix[y + 1]
        row_chars = []
        for x in range(128):
            t, b = top_row[x], bot_row[x]
            if t and b:
                row_chars.append("█")
            elif t:
                row_chars.append("▀")
            elif b:
                row_chars.append("▄")
            else:
                row_chars.append(" ")
        lines.append("|" + "".join(row_chars) + "|")
    lines.append(border)
    return "\n".join(lines)


def _precise_sleep_until(target_mono: float) -> None:
    """Sleep until `target_mono` (time.monotonic()) with < 1-2 ms jitter."""
    while True:
        rem = target_mono - time.monotonic()
        if rem <= 0.0:
            return
        if rem > 0.004:
            time.sleep(rem - 0.0025)
        elif rem > 0.0008:
            time.sleep(0.0004)
        else:
            # Brief sub-ms spin for crisp edge accuracy.
            while time.monotonic() < target_mono:
                pass
            return


def _precise_sleep_ms(ms: float) -> None:
    if ms > 0.0:
        _precise_sleep_until(time.monotonic() + (ms / 1000.0))


def alsa_port_to_rawmidi_dev(alsa_port: str | None) -> str | None:
    """Convert ALSA rawmidi port string (e.g. 'hw:1,0,0') to '/dev/snd/midiC1D0'."""
    if not alsa_port:
        return None
    m = re.match(r"^(?:hw|plughw):(\d+),(\d+)(?:,(\d+))?$", alsa_port.strip())
    if not m:
        return None
    if m.group(3) is not None and int(m.group(3)) != 0:
        return None
    card, dev = int(m.group(1)), int(m.group(2))
    return f"/dev/snd/midiC{card}D{dev}"


def _expected_data_len(status: int) -> int:
    hi = status & 0xF0
    if hi in (0x80, 0x90, 0xA0, 0xB0, 0xE0):
        return 2
    if hi in (0xC0, 0xD0):
        return 1
    if status in (0xF1, 0xF3):
        return 1
    if status == 0xF2:
        return 2
    return 0


class MidiStreamParser:
    """Spec-compliant MIDI 1.0 byte-stream framer (Running Status, SysEx, Real-Time)."""

    def __init__(self) -> None:
        self._running_status: int | None = None
        self._cur_status: int | None = None
        self._expected_data: int = 0
        self._data: list[int] = []
        self._in_sysex: bool = False
        self._sysex_buf: bytearray = bytearray()

    @staticmethod
    def _make_event(msg_bytes: list[int], t_ms: float) -> dict[str, Any]:
        status = msg_bytes[0]
        is_ch = 0x80 <= status <= 0xEF
        d1 = msg_bytes[1] if len(msg_bytes) >= 2 and status != 0xF0 else None
        d2 = msg_bytes[2] if len(msg_bytes) >= 3 and status != 0xF0 else None
        return {
            "t_ms": round(t_ms, 3),
            "status": status,
            "status_hex": f"{status:02X}",
            "channel": (status & 0x0F) if is_ch else None,
            "data1": d1,
            "data2": d2,
            "bytes": msg_bytes,
            "hex": " ".join(f"{b:02X}" for b in msg_bytes),
        }

    def feed(self, raw: bytes, t_ms: float) -> list[dict[str, Any]]:
        out: list[dict[str, Any]] = []
        for b in raw:
            # 1. System Real-Time (0xF8..0xFF): 1 byte, may interleave anywhere
            if b >= 0xF8:
                out.append(self._make_event([b], t_ms))
                continue

            # 2. SysEx active
            if self._in_sysex:
                if b == 0xF7:
                    self._sysex_buf.append(0xF7)
                    out.append(self._make_event(list(self._sysex_buf), t_ms))
                    self._sysex_buf.clear()
                    self._in_sysex = False
                    continue
                if b & 0x80:
                    # Non-realtime status aborts incomplete SysEx cleanly
                    self._sysex_buf.clear()
                    self._in_sysex = False
                    # Fall through to handle this status byte
                else:
                    self._sysex_buf.append(b)
                    continue

            # 3. Status byte (0x80..0xF7)
            if b & 0x80:
                if b == 0xF0:
                    self._running_status = None
                    self._cur_status = None
                    self._data.clear()
                    self._in_sysex = True
                    self._sysex_buf = bytearray([0xF0])
                    continue
                if b == 0xF7:
                    # Stray EOX
                    self._running_status = None
                    self._cur_status = None
                    self._data.clear()
                    continue
                if 0x80 <= b <= 0xEF:
                    self._running_status = b
                    self._cur_status = b
                    self._expected_data = _expected_data_len(b)
                    self._data.clear()
                    continue
                # System Common (0xF1..0xF6) clears running status
                self._running_status = None
                exp = _expected_data_len(b)
                if exp == 0:
                    # e.g. 0xF6 Tune Request (or undefined F4/F5)
                    out.append(self._make_event([b], t_ms))
                    self._cur_status = None
                    self._data.clear()
                else:
                    self._cur_status = b
                    self._expected_data = exp
                    self._data.clear()
                continue

            # 4. Data byte (0x00..0x7F)
            if self._cur_status is None:
                if self._running_status is not None:
                    self._cur_status = self._running_status
                    self._expected_data = _expected_data_len(self._cur_status)
                    self._data.clear()
                else:
                    # Orphan data byte before any status; ignore
                    continue

            self._data.append(b)
            if len(self._data) >= self._expected_data:
                msg = [self._cur_status, *self._data[: self._expected_data]]
                out.append(self._make_event(msg, t_ms))
                self._data.clear()
                # Preserve running status only for channel voice messages
                if 0x80 <= self._cur_status <= 0xEF:
                    self._cur_status = self._running_status
                else:
                    self._cur_status = None
        return out


def midi_event_matches(msg: dict[str, Any], filt: dict[str, Any]) -> bool:
    """Check whether a parsed MIDI event satisfies a `wait_midi` filter spec."""
    status = int(msg["status"])

    # Status matching: status_hex (e.g. "9F", "9*"), status (int), or status_mask + status_match
    if "status_hex" in filt and filt["status_hex"] is not None:
        sh = str(filt["status_hex"]).strip().upper()
        if sh.startswith("0X"):
            sh = sh[2:]
        if len(sh) == 2 and sh[1] in ("*", "X"):
            want_hi = int(sh[0], 16) << 4
            if (status & 0xF0) != want_hi:
                return False
        else:
            want_st = int(sh, 16)
            if "status_mask" in filt and filt["status_mask"] is not None:
                mask = int(str(filt["status_mask"]), 0) if isinstance(filt["status_mask"], str) else int(filt["status_mask"])
                if (status & mask) != (want_st & mask):
                    return False
            elif status != want_st:
                return False
    elif "status" in filt and filt["status"] is not None:
        want_st = int(str(filt["status"]), 0) if isinstance(filt["status"], str) else int(filt["status"])
        if "status_mask" in filt and filt["status_mask"] is not None:
            mask = int(str(filt["status_mask"]), 0) if isinstance(filt["status_mask"], str) else int(filt["status_mask"])
            if (status & mask) != (want_st & mask):
                return False
        elif status != want_st:
            return False
    elif "status_mask" in filt and filt["status_mask"] is not None:
        mask = int(str(filt["status_mask"]), 0) if isinstance(filt["status_mask"], str) else int(filt["status_mask"])
        match = int(str(filt.get("status_match", mask)), 0) if isinstance(filt.get("status_match", mask), str) else int(filt.get("status_match", mask))
        if (status & mask) != match:
            return False

    if "channel" in filt and filt["channel"] is not None:
        if msg.get("channel") != int(filt["channel"]):
            return False

    if "data1" in filt and filt["data1"] is not None:
        d1 = msg.get("data1")
        if d1 is None:
            return False
        want_d1 = filt["data1"]
        if isinstance(want_d1, (list, tuple, set)):
            if int(d1) not in {int(x) for x in want_d1}:
                return False
        elif int(d1) != int(want_d1):
            return False

    min_vel = filt.get("min_vel", filt.get("min_data2"))
    if min_vel is not None:
        d2 = msg.get("data2")
        if d2 is None or int(d2) < int(min_vel):
            return False

    max_vel = filt.get("max_vel", filt.get("max_data2"))
    if max_vel is not None:
        d2 = msg.get("data2")
        if d2 is None or int(d2) > int(max_vel):
            return False

    return True


def _has_sounddevice() -> bool:
    try:
        import sounddevice  # type: ignore[import-not-found]  # noqa: F401
        return True
    except Exception:
        return False


def _has_rtmidi() -> bool:
    try:
        import rtmidi  # type: ignore[import-not-found]  # noqa: F401
        return True
    except Exception:
        return False


def parse_arecord_capture_devices(arecord_l_output: str) -> list[dict[str, Any]]:
    """Parse `arecord -l` output into structured ALSA capture devices."""
    devices: list[dict[str, Any]] = []
    rx = re.compile(r"^card\s+(\d+):\s*([^\[]+?)\s*\[([^\]]+)\],\s*device\s+(\d+):\s*([^\[]+?)\s*\[([^\]]+)\]")
    for line in arecord_l_output.splitlines():
        m = rx.match(line.strip())
        if not m:
            continue
        card, card_id, card_name, dev, dev_id, dev_name = m.groups()
        devices.append(
            {
                "dev": f"hw:{int(card)},{int(dev)}",
                "card": int(card),
                "device": int(dev),
                "card_id": card_id.strip(),
                "card_name": card_name.strip(),
                "dev_id": dev_id.strip(),
                "dev_name": dev_name.strip(),
            }
        )
    return devices


def find_default_alsa_capture_dev() -> str:
    """Pick the best default ALSA capture device on Linux (prefers Analog/Line, falls back to 'default')."""
    try:
        out = subprocess.check_output(["arecord", "-l"], stderr=subprocess.DEVNULL, text=True, timeout=5.0)
    except Exception:
        return "default"
    devs = parse_arecord_capture_devices(out)
    if not devs:
        return "default"
    for d in devs:
        desc = f"{d['dev_id']} {d['dev_name']}".lower()
        if "analog" in desc or "line" in desc:
            return str(d["dev"])
    return str(devs[0]["dev"])


def resolve_audio_backend(
    requested: str | None = None,
    *,
    platform: str | None = None,
    which_fn: Callable[[str], str | None] | None = None,
    has_sounddevice: bool | None = None,
) -> str:
    """Select the audio capture backend for Linux, macOS, or Windows."""
    req = (requested or DEFAULT_AUDIO_BACKEND).strip().lower()
    if req not in SUPPORTED_AUDIO_BACKENDS:
        raise ValueError(f"Unsupported audio backend {req!r}; expected one of {SUPPORTED_AUDIO_BACKENDS}")
    if req != "auto":
        return req

    plat = (platform or sys.platform).lower()
    which = which_fn or shutil.which
    has_sd = _has_sounddevice() if has_sounddevice is None else bool(has_sounddevice)
    has_arecord = bool(which("arecord"))
    has_sox = bool(which("sox") or which("rec"))
    has_ffmpeg = bool(which("ffmpeg"))

    if plat.startswith("linux"):
        if has_arecord:
            return "arecord"
        if has_sd:
            return "sounddevice"
        if has_sox:
            return "sox"
        if has_ffmpeg:
            return "ffmpeg"
    elif plat == "darwin":
        if has_sd:
            return "sounddevice"
        if has_sox:
            return "sox"
        if has_ffmpeg:
            return "ffmpeg"
    else:
        if has_sd:
            return "sounddevice"
        if has_ffmpeg:
            return "ffmpeg"
        if has_sox:
            return "sox"

    raise RuntimeError(
        f"No audio capture backend available on {plat!r}. "
        "Install `pip install sounddevice`, or install `sox` / `ffmpeg` (or `alsa-utils` on Linux)."
    )


def list_audio_inputs() -> dict[str, Any]:
    """Inspect available cross-platform audio input backends and devices."""
    info: dict[str, Any] = {
        "platform": sys.platform,
        "available_backends": {
            "sounddevice": _has_sounddevice(),
            "arecord": bool(shutil.which("arecord")),
            "sox": bool(shutil.which("sox") or shutil.which("rec")),
            "ffmpeg": bool(shutil.which("ffmpeg")),
        },
        "recommended_backend": None,
        "devices": [],
    }
    try:
        info["recommended_backend"] = resolve_audio_backend("auto")
    except RuntimeError as exc:
        info["error"] = str(exc)

    if info["available_backends"]["sounddevice"]:
        try:
            import sounddevice as sd  # type: ignore[import-not-found]

            try:
                default_in = sd.default.device[0]
            except (TypeError, IndexError):
                default_in = sd.default.device
            for idx, dev in enumerate(sd.query_devices()):
                if int(dev.get("max_input_channels", 0)) > 0:
                    info["devices"].append(
                        {
                            "backend": "sounddevice",
                            "id": idx,
                            "name": str(dev.get("name", "")),
                            "max_input_channels": int(dev.get("max_input_channels", 0)),
                            "default_samplerate": float(dev.get("default_samplerate", 0.0)),
                            "is_default": idx == default_in,
                        }
                    )
        except Exception as exc:
            info["sounddevice_error"] = str(exc)

    if info["available_backends"]["arecord"]:
        try:
            out = subprocess.check_output(["arecord", "-l"], stderr=subprocess.DEVNULL, text=True, timeout=5.0)
            for d in parse_arecord_capture_devices(out):
                info["devices"].append({"backend": "arecord", **d})
        except Exception as exc:
            info["arecord_error"] = str(exc)

    if sys.platform == "darwin" and info["available_backends"]["ffmpeg"] and not info["available_backends"]["sounddevice"]:
        try:
            proc = subprocess.run(
                ["ffmpeg", "-hide_banner", "-f", "avfoundation", "-list_devices", "true", "-i", ""],
                capture_output=True,
                text=True,
                timeout=5.0,
            )
            in_audio = False
            for line in proc.stderr.splitlines():
                if "AVFoundation audio devices:" in line:
                    in_audio = True
                    continue
                if "AVFoundation video devices:" in line:
                    in_audio = False
                    continue
                if in_audio:
                    m = re.search(r"\[(\d+)\]\s+(.+)$", line)
                    if m:
                        info["devices"].append(
                            {"backend": "ffmpeg", "id": m.group(1), "name": m.group(2).strip()}
                        )
        except Exception as exc:
            info["ffmpeg_error"] = str(exc)

    return info


def find_akai_rtmidi_port() -> str | None:
    """Find the Akai MPK mini Play mk3 input port via python-rtmidi (CoreMIDI / WinMM / ALSA)."""
    try:
        import rtmidi  # type: ignore[import-not-found]
    except ImportError:
        return None
    try:
        mi = rtmidi.MidiIn()
        ports = mi.get_ports()
        mi.delete()
    except Exception:
        return None
    for name in ports:
        if "MPK mini Play" in name:
            return str(name)
    return None


def find_akai_midi_port() -> tuple[str | None, str | None]:
    """Auto-discover Akai MIDI input port across Linux ALSA and macOS/Windows rtmidi."""
    alsa_port = hid_debug_worker.find_akai_alsa_port()
    if alsa_port:
        return ("alsa", alsa_port)
    rt_port = find_akai_rtmidi_port()
    if rt_port:
        return ("rtmidi", rt_port)
    return (None, None)


class MidiCaptureThread:
    """Background USB MIDI capture with exact monotonic timestamps and wait_midi signaling."""

    def __init__(self, midi_port: str | None, t0: float) -> None:
        self.alsa_port = midi_port
        self.midi_port = midi_port
        self.rawmidi_dev = alsa_port_to_rawmidi_dev(midi_port)
        self.t0 = t0
        self.backend = "none"
        self.events: list[dict[str, Any]] = []
        self.error: str | None = None

        self._cond = threading.Condition()
        self._stop_ev = threading.Event()
        self._ready_ev = threading.Event()
        self._thread: threading.Thread | None = None
        self._fd: int = -1
        self._proc: subprocess.Popen[str] | None = None
        self._rtmidi_in: Any = None

    def start(self) -> None:
        if not self.midi_port:
            self.backend = "disabled"
            self._ready_ev.set()
            return
        if self.rawmidi_dev and os.path.exists(self.rawmidi_dev):
            try:
                self._fd = os.open(self.rawmidi_dev, os.O_RDONLY | os.O_NONBLOCK)
                self.backend = "rawmidi"
            except OSError:
                self._fd = -1
        if self._fd >= 0:
            self._thread = threading.Thread(target=self._run_rawmidi, name="hil-rawmidi", daemon=True)
            self._thread.start()
        elif shutil.which("amidi") and re.match(r"^(?:hw|plughw):\d+,\d+", str(self.midi_port)):
            self.backend = "amidi"
            self._thread = threading.Thread(target=self._run_amidi, name="hil-amidi", daemon=True)
            self._thread.start()
        elif _has_rtmidi():
            self._start_rtmidi()
        else:
            self.backend = "disabled"
            self.error = (
                f"No MIDI capture backend available for port {self.midi_port!r} "
                "(install `pip install python-rtmidi` on macOS/Windows or `alsa-utils` on Linux)"
            )
            self._ready_ev.set()
            return
        self._ready_ev.wait(timeout=2.0)

    def _start_rtmidi(self) -> None:
        try:
            import rtmidi  # type: ignore[import-not-found]

            mi = rtmidi.MidiIn()
            ports = mi.get_ports()
            port_idx: int | None = None
            target = str(self.midi_port)
            if target.isdigit() and 0 <= int(target) < len(ports):
                port_idx = int(target)
            else:
                for idx, name in enumerate(ports):
                    if target == name or target.lower() in name.lower():
                        port_idx = idx
                        break
            if port_idx is None:
                mi.delete()
                self.backend = "disabled"
                self.error = f"rtmidi input port {target!r} not found (available: {ports})"
                self._ready_ev.set()
                return
            parser = MidiStreamParser()
            mi.ignore_types(sysex=False, timing=False, active_sense=False)

            def _cb(event: tuple[list[int], float], _data: Any = None) -> None:
                if self._stop_ev.is_set():
                    return
                msg_bytes = bytes(event[0])
                t_ms = (time.monotonic() - self.t0) * 1000.0
                evs = parser.feed(msg_bytes, t_ms)
                self._append_events(evs)

            mi.open_port(port_idx)
            mi.set_callback(_cb)
            self._rtmidi_in = mi
            self.backend = "rtmidi"
            self._ready_ev.set()
        except Exception as exc:
            self.backend = "disabled"
            self.error = f"rtmidi error: {exc}"
            self._ready_ev.set()

    def _append_events(self, evs: list[dict[str, Any]]) -> None:
        if not evs:
            return
        with self._cond:
            self.events.extend(evs)
            self._cond.notify_all()

    def _run_rawmidi(self) -> None:
        parser = MidiStreamParser()
        # Drain stale buffered bytes before marking ready
        while True:
            r, _, _ = select.select([self._fd], [], [], 0.0)
            if not r:
                break
            try:
                if not os.read(self._fd, 256):
                    break
            except BlockingIOError:
                break
        self._ready_ev.set()

        try:
            while not self._stop_ev.is_set():
                r, _, _ = select.select([self._fd], [], [], 0.01)
                if not r:
                    continue
                try:
                    chunk = os.read(self._fd, 256)
                except BlockingIOError:
                    continue
                if not chunk:
                    continue
                t_ms = (time.monotonic() - self.t0) * 1000.0
                evs = parser.feed(chunk, t_ms)
                self._append_events(evs)
        except Exception as exc:
            self.error = f"rawmidi error: {exc}"
        finally:
            if self._fd >= 0:
                try:
                    os.close(self._fd)
                except OSError:
                    pass
                self._fd = -1
            with self._cond:
                self._cond.notify_all()

    def _run_amidi(self) -> None:
        parser = MidiStreamParser()
        try:
            assert self.alsa_port is not None
            self._proc = subprocess.Popen(
                ["amidi", "-p", self.alsa_port, "-d"],
                stdout=subprocess.PIPE,
                stderr=subprocess.PIPE,
                text=True,
                bufsize=1,
            )
            self._ready_ev.set()
            assert self._proc.stdout is not None
            for line in self._proc.stdout:
                if self._stop_ev.is_set():
                    break
                toks = re.findall(r"\b([0-9A-Fa-f]{2})\b", line)
                if not toks:
                    continue
                raw = bytes(int(tok, 16) for tok in toks)
                t_ms = (time.monotonic() - self.t0) * 1000.0
                evs = parser.feed(raw, t_ms)
                self._append_events(evs)
        except Exception as exc:
            self.error = f"amidi error: {exc}"
            self._ready_ev.set()
        finally:
            with self._cond:
                self._cond.notify_all()

    def event_count(self) -> int:
        with self._cond:
            return len(self.events)

    def wait_for(
        self,
        filt: dict[str, Any],
        *,
        start_idx: int,
        min_count: int = 1,
        timeout_ms: float = 5000.0,
    ) -> list[dict[str, Any]] | None:
        """Wait until `min_count` events at/after `start_idx` match `filt`, or timeout."""
        deadline = time.monotonic() + (timeout_ms / 1000.0)
        matched: list[dict[str, Any]] = []
        cursor = max(0, int(start_idx))
        need = max(1, int(min_count))

        with self._cond:
            while True:
                while cursor < len(self.events):
                    ev = self.events[cursor]
                    cursor += 1
                    if midi_event_matches(ev, filt):
                        matched.append(ev)
                        if len(matched) >= need:
                            return matched
                rem = deadline - time.monotonic()
                if rem <= 0.0:
                    return None
                self._cond.wait(timeout=min(rem, 0.05))

    def stop(self) -> None:
        self._stop_ev.set()
        if self._rtmidi_in is not None:
            try:
                self._rtmidi_in.cancel_callback()
                self._rtmidi_in.close_port()
                self._rtmidi_in.delete()
            except Exception:
                pass
            self._rtmidi_in = None
        if self._proc is not None and self._proc.poll() is None:
            try:
                self._proc.send_signal(signal.SIGINT)
            except OSError:
                pass
        if self._thread is not None:
            self._thread.join(timeout=2.0)
        if self._proc is not None:
            try:
                self._proc.communicate(timeout=1.0)
            except subprocess.TimeoutExpired:
                self._proc.kill()
                self._proc.communicate()
            self._proc = None


class AudioCaptureThread:
    """Cross-platform background stereo PCM capture with exact sample-0 monotonic sync.

    Supports `sounddevice` (PortAudio: macOS CoreAudio / Linux / Windows), `arecord`
    (Linux ALSA stdlib-only), `sox` (macOS CoreAudio / Linux CLI), and `ffmpeg`
    (macOS AVFoundation / Linux ALSA CLI).
    """

    def __init__(
        self,
        audio_dev: str,
        sample_rate: int,
        channels: int,
        t0: float,
        out_wav: str | None,
        *,
        audio_backend: str = DEFAULT_AUDIO_BACKEND,
    ) -> None:
        self.audio_dev = audio_dev or DEFAULT_AUDIO_DEV
        self.requested_backend = audio_backend or DEFAULT_AUDIO_BACKEND
        self.backend: str = self.requested_backend
        self.resolved_audio_dev: str = self.audio_dev
        self.sample_rate = int(sample_rate)
        self.channels = int(channels)
        self.t0 = t0
        self.out_wav = out_wav
        self.frame_bytes = self.channels * 2  # S16_LE

        self.audio_first_byte_ms: float | None = None
        self.audio_start_offset_ms: float | None = None
        self.total_frames: int = 0
        self.error: str | None = None
        self.stderr_text: str = ""
        self.low_latency_alsa: bool = False
        self.alsa_fallback_reason: str | None = None

        self._started_ev = threading.Event()
        self._stop_ev = threading.Event()
        self._proc: subprocess.Popen[bytes] | None = None
        self._sd_stream: Any = None
        self._thread: threading.Thread | None = None
        self._pcm = bytearray()

    def _build_arecord_cmd(self, *, low_latency: bool, dev: str) -> list[str]:
        cmd = [
            "arecord",
            "-D",
            dev,
            "-f",
            "S16_LE",
            "-r",
            str(self.sample_rate),
            "-c",
            str(self.channels),
            "-t",
            "raw",
            "-q",
        ]
        if low_latency:
            cmd.extend(["--period-time=5000", "--buffer-time=20000"])
        return cmd

    def _build_sox_cmd(self, *, dev: str, platform: str | None = None) -> list[str]:
        plat = (platform or sys.platform).lower()
        sox_bin = shutil.which("sox") or "sox"
        if dev in ("", "auto", "default"):
            in_args = ["-d"]
        elif plat == "darwin":
            in_args = ["-t", "coreaudio", dev]
        elif plat.startswith("linux"):
            in_args = ["-t", "alsa", dev]
        else:
            in_args = ["-d"]
        return [
            sox_bin,
            "-q",
            *in_args,
            "-t",
            "raw",
            "-e",
            "signed-integer",
            "-b",
            "16",
            "-L",
            "-c",
            str(self.channels),
            "-r",
            str(self.sample_rate),
            "-",
        ]

    def _build_ffmpeg_cmd(self, *, dev: str, platform: str | None = None) -> list[str]:
        plat = (platform or sys.platform).lower()
        ff_bin = shutil.which("ffmpeg") or "ffmpeg"
        if plat == "darwin":
            if dev in ("", "auto", "default"):
                inp = ":default"
            elif dev.startswith(":"):
                inp = dev
            else:
                inp = f":{dev}"
            in_args = ["-f", "avfoundation", "-i", inp]
        elif plat.startswith("linux"):
            inp = "default" if dev in ("", "auto") else dev
            in_args = ["-f", "alsa", "-i", inp]
        else:
            inp = "default" if dev in ("", "auto") else dev
            in_args = ["-f", "dshow", "-i", f"audio={inp}"]
        return [
            ff_bin,
            "-hide_banner",
            "-loglevel",
            "error",
            *in_args,
            "-ac",
            str(self.channels),
            "-ar",
            str(self.sample_rate),
            "-f",
            "s16le",
            "pipe:1",
        ]

    def _record_first_chunk_time(self, n_bytes: int) -> None:
        if self.audio_first_byte_ms is None and n_bytes >= self.frame_bytes:
            t_now = time.monotonic()
            n_frames_first = n_bytes // self.frame_bytes
            self.audio_first_byte_ms = round((t_now - self.t0) * 1000.0, 3)
            # Back-calculate exact sample-0 timestamp by subtracting first chunk duration
            start_mono = t_now - (n_frames_first / float(self.sample_rate))
            self.audio_start_offset_ms = round((start_mono - self.t0) * 1000.0, 3)
            self._started_ev.set()

    def _start_subprocess_once(self, cmd: list[str], *, wait_timeout_s: float) -> bool:
        self.audio_first_byte_ms = None
        self.audio_start_offset_ms = None
        self.total_frames = 0
        self.error = None
        self.stderr_text = ""
        self._started_ev.clear()
        self._stop_ev.clear()
        self._pcm.clear()

        self._proc = subprocess.Popen(
            cmd,
            stdout=subprocess.PIPE,
            stderr=subprocess.PIPE,
            bufsize=0,
        )
        self._thread = threading.Thread(target=self._run_pipe, name="hil-audio", daemon=True)
        self._thread.start()
        if not self._started_ev.wait(timeout=wait_timeout_s):
            self.stop(write_wav=False)
            self.error = self.error or self.stderr_text or "timed out waiting for first audio byte"
            return False
        if self.error is not None:
            self.stop(write_wav=False)
            if self.stderr_text and self.stderr_text not in self.error:
                self.error = f"{self.error} ({self.stderr_text})"
            return False
        return True

    def _start_sounddevice(self, wait_timeout_s: float) -> None:
        import sounddevice as sd  # type: ignore[import-not-found]

        self.audio_first_byte_ms = None
        self.audio_start_offset_ms = None
        self.total_frames = 0
        self.error = None
        self._started_ev.clear()
        self._stop_ev.clear()
        self._pcm.clear()

        sd_dev: int | str | None
        if self.audio_dev in ("", "auto", "default"):
            sd_dev = None
            self.resolved_audio_dev = "default"
        elif str(self.audio_dev).isdigit():
            sd_dev = int(self.audio_dev)
            self.resolved_audio_dev = str(sd_dev)
        else:
            sd_dev = self.audio_dev
            self.resolved_audio_dev = str(sd_dev)

        blocksize = max(64, int(round(self.sample_rate * 0.005)))  # ~5 ms chunks

        def _callback(indata: Any, _frames: int, _time_info: Any, _status: Any) -> None:
            if self._stop_ev.is_set():
                return
            chunk = bytes(indata)
            if not chunk:
                return
            self._record_first_chunk_time(len(chunk))
            self._pcm.extend(chunk)

        stream = sd.RawInputStream(
            samplerate=self.sample_rate,
            channels=self.channels,
            dtype="int16",
            device=sd_dev,
            blocksize=blocksize,
            callback=_callback,
        )
        stream.start()
        self._sd_stream = stream
        if not self._started_ev.wait(timeout=wait_timeout_s):
            self.stop(write_wav=False)
            raise RuntimeError(f"Audio capture via sounddevice ({self.resolved_audio_dev}) timed out")
        self.low_latency_alsa = True

    def start(self, wait_timeout_s: float = 5.0) -> None:
        self.backend = resolve_audio_backend(self.requested_backend)

        if self.backend == "sounddevice":
            self._start_sounddevice(wait_timeout_s=wait_timeout_s)
            return

        if self.backend == "arecord":
            dev = find_default_alsa_capture_dev() if self.audio_dev == "auto" else self.audio_dev
            self.resolved_audio_dev = dev
            if self._start_subprocess_once(
                self._build_arecord_cmd(low_latency=True, dev=dev), wait_timeout_s=min(wait_timeout_s, 2.5)
            ):
                self.low_latency_alsa = True
                return
            self.alsa_fallback_reason = self.error or self.stderr_text or "low-latency ALSA flags rejected"
            if self._start_subprocess_once(
                self._build_arecord_cmd(low_latency=False, dev=dev), wait_timeout_s=wait_timeout_s
            ):
                self.low_latency_alsa = False
                return
            raise RuntimeError(
                f"Audio capture failed via arecord on {dev}: {self.error or self.stderr_text or 'no data'}"
            )

        if self.backend == "sox":
            dev = self.audio_dev
            self.resolved_audio_dev = "default" if dev in ("", "auto", "default") else dev
            if not self._start_subprocess_once(self._build_sox_cmd(dev=dev), wait_timeout_s=wait_timeout_s):
                raise RuntimeError(
                    f"Audio capture failed via sox ({self.resolved_audio_dev}): "
                    f"{self.error or self.stderr_text or 'no data'}"
                )
            return

        if self.backend == "ffmpeg":
            dev = self.audio_dev
            self.resolved_audio_dev = "default" if dev in ("", "auto", "default") else dev
            if self._start_subprocess_once(self._build_ffmpeg_cmd(dev=dev), wait_timeout_s=wait_timeout_s):
                return
            # On macOS, some ffmpeg builds expect ':0' instead of ':default'
            if sys.platform == "darwin" and dev in ("", "auto", "default"):
                self.resolved_audio_dev = ":0"
                if self._start_subprocess_once(self._build_ffmpeg_cmd(dev=":0"), wait_timeout_s=wait_timeout_s):
                    return
            raise RuntimeError(
                f"Audio capture failed via ffmpeg ({self.resolved_audio_dev}): "
                f"{self.error or self.stderr_text or 'no data'}"
            )

        raise RuntimeError(f"Unsupported audio backend: {self.backend!r}")

    def _run_pipe(self) -> None:
        assert self._proc is not None and self._proc.stdout is not None
        fd = self._proc.stdout.fileno()
        chunk_bytes = max(65536, self.frame_bytes)
        try:
            while True:
                r, _, _ = select.select([fd], [], [], 0.05)
                if not r:
                    if self._stop_ev.is_set() and self._proc.poll() is not None:
                        break
                    continue
                chunk = os.read(fd, chunk_bytes)
                if not chunk:
                    break
                self._record_first_chunk_time(len(chunk))
                self._pcm.extend(chunk)
        except Exception as exc:
            self.error = str(exc)
        finally:
            if not self._started_ev.is_set():
                if self.error is None:
                    self.error = f"{self.backend} exited before producing audio data"
                self._started_ev.set()

    def stop(self, *, write_wav: bool = True) -> None:
        self._stop_ev.set()
        if self._sd_stream is not None:
            try:
                self._sd_stream.stop()
                self._sd_stream.close()
            except Exception:
                pass
            self._sd_stream = None
        if self._proc is not None and self._proc.poll() is None:
            try:
                self._proc.send_signal(signal.SIGINT)
            except OSError:
                pass
        if self._thread is not None:
            self._thread.join(timeout=2.0)
            if self._thread.is_alive() and self._proc is not None and self._proc.poll() is None:
                try:
                    self._proc.kill()
                except OSError:
                    pass
                self._thread.join(timeout=1.5)
        if self._proc is not None:
            try:
                _, err_b = self._proc.communicate(timeout=2.0)
            except subprocess.TimeoutExpired:
                self._proc.kill()
                _, err_b = self._proc.communicate()
            self.stderr_text = err_b.decode("utf-8", errors="replace").strip()
            self._proc = None

        # Trim to whole frames
        rem = len(self._pcm) % self.frame_bytes
        if rem:
            del self._pcm[-rem:]
        self.total_frames = len(self._pcm) // self.frame_bytes

        if write_wav and self.out_wav and self.total_frames > 0:
            out_path = Path(self.out_wav)
            out_path.parent.mkdir(parents=True, exist_ok=True)
            with wave.open(str(out_path), "wb") as wf:
                wf.setnchannels(self.channels)
                wf.setsampwidth(2)
                wf.setframerate(self.sample_rate)
                wf.writeframes(self._pcm)


def configure_alsa_mixer(mixer_cfg: dict[str, Any] | bool | None) -> list[str]:
    """Optionally configure Linux ALSA mixer gain when explicitly requested in `mixer_cfg`."""
    if not mixer_cfg or not sys.platform.startswith("linux") or not shutil.which("amixer"):
        return []
    if mixer_cfg is True:
        cfg: dict[str, Any] = {}
    else:
        cfg = dict(mixer_cfg)
    if cfg.get("enabled") is False:
        return []

    card = int(cfg.get("card", DEFAULT_MIXER_CARD))
    line_boost = cfg.get("line_boost", DEFAULT_LINE_BOOST)
    capture = cfg.get("capture", DEFAULT_CAPTURE_LEVEL)
    warnings: list[str] = []

    cmds: list[list[str]] = []
    if line_boost is not None:
        cmds.append(["amixer", "-c", str(card), "sset", "Line Boost", str(int(line_boost))])
    if capture is not None:
        cmds.append(["amixer", "-c", str(card), "sset", "Capture", str(int(capture))])
        cmds.append(["amixer", "-c", str(card), "sset", "Capture", "cap"])

    for cmd in cmds:
        try:
            proc = subprocess.run(cmd, capture_output=True, text=True, timeout=5.0)
            if proc.returncode != 0:
                warnings.append(f"{' '.join(cmd)} -> rc={proc.returncode}: {proc.stderr.strip()}")
        except Exception as exc:
            warnings.append(f"{' '.join(cmd)} -> {exc}")
    return warnings


def _pad_adc_from_step(step: dict[str, Any]) -> int:
    if "adc" in step and step["adc"] is not None:
        return max(0, min(4095, int(step["adc"])))
    return hid_debug_worker.pad_pressure_to_adc(float(step.get("pressure", 0.8)))


def _take_snapshot(
    client: hid_debug_worker.HidDebugClient,
    step: dict[str, Any],
    t0: float,
) -> dict[str, Any]:
    snap: dict[str, Any] = {
        "label": str(step.get("label", "snapshot")),
        "t_ms": round((time.monotonic() - t0) * 1000.0, 3),
    }
    if step.get("info", True):
        snap["info"] = client.info()
    if step.get("state", True):
        snap["state"] = client.state()
    if step.get("leds", True):
        snap["leds"] = client.leds()
    if step.get("screen", True):
        scr = client.screen()
        vram_hex = scr["vram_hex"]
        snap["screen"] = {
            "vram_hex": vram_hex,
            "ascii": render_oled_ascii(bytes.fromhex(vram_hex)),
        }
    return snap


def execute_timeline_plan(plan: dict[str, Any], out_wav_override: str | None = None) -> dict[str, Any]:
    """Execute a full synchronized HIL timeline plan and return structured JSON report."""
    hid_transport, hid_session = hid_debug_worker.open_akai_hid()
    if hid_session is None:
        raise RuntimeError(
            "Akai MPK mini Play mk3 HID device (09e8:0050) not found "
            "(on macOS/Windows install `pip install hidapi`; on Linux check `/dev/hidraw*` permissions)"
        )

    midi_port = plan.get("midi_port")
    if not midi_port:
        _, midi_port = find_akai_midi_port()
    record_audio = bool(plan.get("record_audio", True))
    audio_backend = str(plan.get("audio_backend", DEFAULT_AUDIO_BACKEND))
    audio_dev = str(plan.get("audio_dev", DEFAULT_AUDIO_DEV))
    sample_rate = int(plan.get("sample_rate", DEFAULT_SAMPLE_RATE))
    channels = int(plan.get("channels", DEFAULT_CHANNELS))
    audio_settle_ms = float(plan.get("audio_settle_ms", DEFAULT_AUDIO_SETTLE_MS if record_audio else 0.0))
    tail_ms = float(plan.get("tail_ms", DEFAULT_TAIL_MS if record_audio else 50.0))
    out_wav = out_wav_override or plan.get("out_wav")

    mixer_warnings = configure_alsa_mixer(plan.get("mixer")) if record_audio else []

    t0 = time.monotonic()
    started_utc = datetime.now(timezone.utc).isoformat()

    midi_cap = MidiCaptureThread(midi_port, t0)
    audio_cap: AudioCaptureThread | None = None
    if record_audio:
        audio_cap = AudioCaptureThread(
            audio_dev, sample_rate, channels, t0, out_wav, audio_backend=audio_backend
        )

    events: list[dict[str, Any]] = []
    snapshots: list[dict[str, Any]] = []
    marks: dict[str, float] = {}
    info_start: dict[str, Any] | None = None
    status = "ok"
    err_msg: str | None = None
    cleanup_error: str | None = None

    with hid_session as dev:
        client = hid_debug_worker.HidDebugClient(dev)
        try:
            info_start = client.info()
            midi_cap.start()
            if audio_cap is not None:
                audio_cap.start()

            if audio_settle_ms > 0.0:
                t_settle_start = time.monotonic()
                marks["audio_settle_start"] = round((t_settle_start - t0) * 1000.0, 3)
                _precise_sleep_until(t_settle_start + audio_settle_ms / 1000.0)
                marks["audio_settle_end"] = round((time.monotonic() - t0) * 1000.0, 3)

            actions = plan.get("actions")
            if actions is None:
                actions = plan.get("timeline", [])

            for idx, step in enumerate(actions):
                op = str(step.get("op", step.get("action", ""))).strip().lower()
                t_start = time.monotonic()
                t_start_ms = round((t_start - t0) * 1000.0, 3)
                result: Any = None

                if op in ("sleep", "sleep_ms"):
                    ms = float(step.get("ms", 0.0))
                    _precise_sleep_until(t_start + ms / 1000.0)
                    result = {"slept_ms": ms}

                elif op == "mark":
                    label = str(step["label"])
                    marks[label] = t_start_ms
                    result = {"label": label, "t_ms": t_start_ms}

                elif op == "wait_midi":
                    start_idx = midi_cap.event_count()
                    min_count = int(step.get("min_count", 1))
                    timeout_ms = float(step.get("timeout_ms", 5000.0))
                    matched = midi_cap.wait_for(
                        step,
                        start_idx=start_idx,
                        min_count=min_count,
                        timeout_ms=timeout_ms,
                    )
                    if matched is None:
                        if str(step.get("on_timeout", "error")).lower() == "continue":
                            result = {"matched": False, "timeout_ms": timeout_ms}
                        else:
                            raise TimeoutError(
                                f"wait_midi timed out after {timeout_ms} ms at step #{idx}: {step}"
                            )
                    else:
                        t_match_mono = time.monotonic()
                        after_ms = float(step.get("after_ms", 0.0))
                        if after_ms > 0.0:
                            _precise_sleep_until(t_match_mono + after_ms / 1000.0)
                        result = {
                            "matched": True,
                            "count": len(matched),
                            "first": matched[0],
                            "last": matched[-1],
                        }

                elif op == "button":
                    btn_name = step.get("name", step.get("button"))
                    btn_id = hid_debug_worker.parse_button_id(btn_name)
                    mode = str(step.get("mode", "tap")).lower()
                    if mode == "press":
                        result = client.matrix(1, btn_id)
                    elif mode == "release":
                        result = client.matrix(2, btn_id)
                    elif mode == "tap":
                        hold_ms = float(step.get("hold_ms", 35.0))
                        r1 = client.matrix(1, btn_id)
                        _precise_sleep_ms(max(15.0, hold_ms))
                        r2 = client.matrix(2, btn_id)
                        result = {"press": r1, "release": r2}
                    else:
                        raise ValueError(f"Unsupported button mode {mode!r}")
                    after_ms = float(step.get("after_ms", 0.0))
                    if after_ms > 0.0:
                        _precise_sleep_ms(after_ms)

                elif op == "key":
                    key_idx = int(step.get("idx", step.get("key")))
                    vel = int(step.get("vel", 100))
                    mode = str(step.get("mode", "tap")).lower()
                    if mode == "press":
                        result = client.matrix(3, key_idx, vel)
                    elif mode == "release":
                        result = client.matrix(4, key_idx)
                    elif mode == "tap":
                        hold_ms = float(step.get("hold_ms", 80.0))
                        r1 = client.matrix(3, key_idx, vel)
                        _precise_sleep_ms(max(10.0, hold_ms))
                        r2 = client.matrix(4, key_idx)
                        result = {"press": r1, "release": r2}
                    else:
                        raise ValueError(f"Unsupported key mode {mode!r}")
                    after_ms = float(step.get("after_ms", 0.0))
                    if after_ms > 0.0:
                        _precise_sleep_ms(after_ms)

                elif op == "pad":
                    pad_idx = int(step.get("idx", step.get("pad")))
                    if not (0 <= pad_idx < 8):
                        raise ValueError(f"Pad idx out of range 0..7: {pad_idx}")
                    ch = hid_debug_worker.PAD_ADC_LUT[pad_idx]
                    mode = str(step.get("mode", "tap")).lower()
                    if mode in ("press", "hold", "pressure"):
                        adc_val = _pad_adc_from_step(step)
                        result = client.adc(1, ch, adc_val)
                    elif mode == "release":
                        result = client.adc(0, ch, 0)
                    elif mode in ("tap", "strike"):
                        adc_val = _pad_adc_from_step(step)
                        hold_ms = float(step.get("hold_ms", 40.0))
                        r1 = client.adc(1, ch, adc_val)
                        _precise_sleep_ms(max(25.0, hold_ms))
                        r2 = client.adc(0, ch, 0)
                        result = {"press": r1, "release": r2}
                    else:
                        raise ValueError(f"Unsupported pad mode {mode!r}")
                    after_ms = float(step.get("after_ms", 0.0))
                    if after_ms > 0.0:
                        _precise_sleep_ms(after_ms)

                elif op == "knob":
                    knob_idx = int(step.get("idx", step.get("knob")))
                    if not (0 <= knob_idx < 4):
                        raise ValueError(f"Knob idx out of range 0..3: {knob_idx}")
                    ch = hid_debug_worker.KNOB_ADC_LUT[knob_idx]
                    val = float(step.get("val", step.get("value")))
                    result = client.adc(1, ch, hid_debug_worker.norm_pot_to_adc(val))
                    settle_ms = float(step.get("settle_ms", 12.0))
                    if settle_ms > 0.0:
                        _precise_sleep_ms(settle_ms)

                elif op == "encoder":
                    steps = int(step.get("steps", 0))
                    result = client.encoder(steps)
                    settle_ms = float(step.get("settle_ms", 20.0))
                    if settle_ms > 0.0:
                        _precise_sleep_ms(settle_ms)

                elif op == "volume":
                    val = float(step.get("val", step.get("value")))
                    result = client.adc(
                        1, hid_debug_worker.VOLUME_ADC_CH, hid_debug_worker.norm_pot_to_adc(val)
                    )
                    settle_ms = float(step.get("settle_ms", 12.0))
                    if settle_ms > 0.0:
                        _precise_sleep_ms(settle_ms)

                elif op == "joystick":
                    rx = client.adc(
                        1, hid_debug_worker.JOY_X_ADC_CH, hid_debug_worker.joy_axis_to_adc(float(step["x"]))
                    )
                    ry = client.adc(
                        1, hid_debug_worker.JOY_Y_ADC_CH, hid_debug_worker.joy_axis_to_adc(float(step["y"]))
                    )
                    result = {"x": rx, "y": ry}
                    settle_ms = float(step.get("settle_ms", 12.0))
                    if settle_ms > 0.0:
                        _precise_sleep_ms(settle_ms)

                elif op == "sustain":
                    result = client.sustain(step["mode"])
                    settle_ms = float(step.get("settle_ms", 15.0))
                    if settle_ms > 0.0:
                        _precise_sleep_ms(settle_ms)

                elif op == "clear_overrides":
                    result = client.run_op({"op": "clear_overrides"})

                elif op == "snapshot":
                    snap = _take_snapshot(client, step, t0)
                    snapshots.append(snap)
                    result = {"label": snap["label"], "t_ms": snap["t_ms"]}

                else:
                    raise ValueError(f"Unsupported HIL timeline op at step #{idx}: {op!r}")

                t_end_ms = round((time.monotonic() - t0) * 1000.0, 3)
                events.append(
                    {
                        "idx": idx,
                        "op": op,
                        "t_start_ms": t_start_ms,
                        "t_end_ms": t_end_ms,
                        "params": {k: v for k, v in step.items() if k not in ("op", "action")},
                        "result": result,
                    }
                )

            if tail_ms > 0.0:
                _precise_sleep_ms(tail_ms)

        except Exception as exc:
            status = "error"
            err_msg = f"{type(exc).__name__}: {exc}"
        finally:
            # Always release virtual overrides so hardware is NEVER left stuck
            try:
                client.run_op({"op": "clear_overrides"})
            except Exception as exc:
                cleanup_error = str(exc)
            midi_cap.stop()
            if audio_cap is not None:
                audio_cap.stop()

    audio_dur_ms = (
        round(1000.0 * audio_cap.total_frames / float(sample_rate), 3)
        if audio_cap is not None and audio_cap.total_frames > 0
        else 0.0
    )
    audio_start_offset_ms = (
        audio_cap.audio_start_offset_ms if audio_cap is not None else None
    )

    report: dict[str, Any] = {
        "status": status,
        "error": err_msg,
        "audio_start_offset_ms": audio_start_offset_ms,
        "meta": {
            "started_utc": started_utc,
            "platform": sys.platform,
            "hid_transport": hid_transport,
            "midi_port": midi_port,
            "rawmidi_dev": midi_cap.rawmidi_dev,
            "midi_backend": midi_cap.backend,
            "midi_error": midi_cap.error,
            "record_audio": record_audio,
            "audio_backend": audio_cap.backend if audio_cap is not None else None,
            "audio_dev": audio_cap.resolved_audio_dev if audio_cap is not None else None,
            "sample_rate": sample_rate if record_audio else None,
            "channels": channels if record_audio else None,
            "audio_frames": audio_cap.total_frames if audio_cap is not None else 0,
            "audio_duration_ms": audio_dur_ms,
            "audio_first_byte_ms": audio_cap.audio_first_byte_ms if audio_cap is not None else None,
            "audio_start_offset_ms": audio_start_offset_ms,
            "audio_low_latency_alsa": audio_cap.low_latency_alsa if audio_cap is not None else None,
            "audio_alsa_fallback_reason": audio_cap.alsa_fallback_reason if audio_cap is not None else None,
            "audio_error": audio_cap.error if audio_cap is not None else None,
            "audio_stderr": audio_cap.stderr_text if audio_cap is not None else "",
            "audio_settle_ms": audio_settle_ms,
            "tail_ms": tail_ms,
            "wav_path": out_wav if record_audio else None,
            "mixer_warnings": mixer_warnings,
            "cleanup_error": cleanup_error,
            "info_start": info_start,
        },
        "marks": marks,
        "events": events,
        "midi": midi_cap.events,
        "snapshots": snapshots,
    }
    return report


def run_probe() -> dict[str, Any]:
    """Quick local hardware health probe (HID + MIDI + audio capture backend check)."""
    hid_transport, hid_session = hid_debug_worker.open_akai_hid()
    midi_hint, midi_port = find_akai_midi_port()
    rawmidi_dev = alsa_port_to_rawmidi_dev(midi_port)
    audio_info = list_audio_inputs()
    out: dict[str, Any] = {
        "status": "ok",
        "platform": sys.platform,
        "hid_transport": hid_transport or None,
        "midi_backend_hint": midi_hint,
        "midi_port": midi_port,
        "rawmidi_dev": rawmidi_dev,
        "rawmidi_exists": bool(rawmidi_dev and os.path.exists(rawmidi_dev)),
        "audio_backend": audio_info.get("recommended_backend"),
        "available_audio_backends": audio_info.get("available_backends"),
    }
    if hid_session is None:
        out["status"] = "error"
        out["error"] = (
            "Akai MPK mini Play mk3 HID device (09e8:0050) not found "
            "(on macOS/Windows install `pip install hidapi`; on Linux check `/dev/hidraw*` permissions)"
        )
        return out
    with hid_session as dev:
        client = hid_debug_worker.HidDebugClient(dev)
        out["info"] = client.info()
        out["state"] = client.state()
        out["leds"] = client.leds()
    return out


def main(argv: list[str] | None = None) -> int:
    def _term_handler(signum: int, _frame: Any) -> None:
        raise SystemExit(128 + signum)

    for _sig in (signal.SIGTERM, signal.SIGHUP):
        try:
            signal.signal(_sig, _term_handler)
        except (OSError, ValueError):
            pass

    ap = argparse.ArgumentParser(description=__doc__)
    ap.add_argument("--plan", default="-", help="Path to JSON timeline plan file (or '-' for stdin)")
    ap.add_argument("--out-wav", default=None, help="Output stereo WAV path (overrides plan['out_wav'])")
    ap.add_argument("--out-json", default=None, help="Write full JSON report to this path")
    ap.add_argument("--probe", action="store_true", help="Probe local Akai HID/MIDI/audio health and exit")
    ap.add_argument("--list-audio", action="store_true", help="List available local audio input backends/devices and exit")
    args = ap.parse_args(argv)

    if args.list_audio:
        print(json.dumps(list_audio_inputs(), indent=2))
        return 0

    if args.probe:
        rep = run_probe()
        txt = json.dumps(rep, indent=2)
        if args.out_json:
            Path(args.out_json).parent.mkdir(parents=True, exist_ok=True)
            Path(args.out_json).write_text(txt, encoding="utf-8")
        print(txt)
        return 0 if rep.get("status") == "ok" else 1

    try:
        if args.plan == "-":
            raw_plan = sys.stdin.read()
        else:
            raw_plan = Path(args.plan).read_text(encoding="utf-8")
        plan = json.loads(raw_plan)
        report = execute_timeline_plan(plan, out_wav_override=args.out_wav)
        txt = json.dumps(report, indent=2)
        if args.out_json:
            p = Path(args.out_json)
            p.parent.mkdir(parents=True, exist_ok=True)
            p.write_text(txt, encoding="utf-8")
            print(
                json.dumps(
                    {
                        "status": report["status"],
                        "error": report["error"],
                        "out_json": str(p),
                        "out_wav": report["meta"].get("wav_path"),
                        "audio_frames": report["meta"].get("audio_frames"),
                        "midi_count": len(report["midi"]),
                        "snapshot_count": len(report["snapshots"]),
                    }
                )
            )
        else:
            print(txt)
        return 0 if report.get("status") == "ok" else 1
    except Exception as exc:
        err = {"status": "error", "error": f"{type(exc).__name__}: {exc}"}
        print(json.dumps(err, indent=2))
        return 1


if __name__ == "__main__":
    raise SystemExit(main())
