#!/usr/bin/env python3
"""USB HID probe, image validator, and AT32F415 bootloader flasher for Akai MPK mini Play mk3.

Supports:
  - Linux natively via `/dev/hidraw*` (Python 3 standard library only, no pip packages required)
  - macOS / Windows / Linux via `hidapi` (`pip install hidapi`) when `/dev/hidraw*` is unavailable

Safety guarantees enforced before erasing or writing a single byte:
  1. Verifies exact 128 KiB image size, VID:PID (0x09E8:0x0050), layout marker (0x10), and BE sum16 trailer.
  2. Verifies all 7 immutable Flash regions (Active & Staged Bootloaders, App sentinel, User NVM,
     Last-Page defaults, trailer header/pad) against pinned SHA-256 digests.
  3. Verifies connected device bootloader reports MCU type `0x02` (`AT32F415`) — refuses STM32 or unknown MCUs.
  4. Writes the App-valid sentinel packet (`0x1CBF0`) LAST so any interrupted flash stays safely in bootloader mode.
"""

from __future__ import annotations

import argparse
from dataclasses import dataclass
import glob
import hashlib
import json
import os
from pathlib import Path
import re
import select
import struct
import subprocess
import sys
import time
from typing import Any

AKAI_VID = 0x09E8
AD21_PID = 0x0050
FLASH_SIZE = 0x20000
MCU_TYPE_AT32 = 0x02
SW_BOOTLOADER_MAGIC = b"AD21BOOT"


@dataclass(frozen=True)
class ImmutableRegion:
    name: str
    start: int
    end: int
    source_file: str
    expected_sha256: str
    description: str


IMMUTABLE_REGIONS: tuple[ImmutableRegion, ...] = (
    ImmutableRegion(
        name="active_bootloader",
        start=0x00000,
        end=0x05000,
        source_file="firmware/v00.31/src/immutable_bootloader.s",
        expected_sha256="d3aa57cb83e00632116af8dd48b9926b6c80846287bcd2cd11d535c44fa9409d",
        description="20 KiB Active Bootloader (KEYS + PADS A/B recovery & USB HID C1..C4)",
    ),
    ImmutableRegion(
        name="staged_bootloader",
        start=0x05000,
        end=0x0A000,
        source_file="firmware/v00.31/src/immutable_bootloader.s",
        expected_sha256="d3aa57cb83e00632116af8dd48b9926b6c80846287bcd2cd11d535c44fa9409d",
        description="20 KiB Staged Bootloader mirror (matches Active Bootloader)",
    ),
    ImmutableRegion(
        name="app_sentinel",
        start=0x1CBFE,
        end=0x1CC00,
        source_file="firmware/v00.31/src/immutable_nvm_and_last_page.s",
        expected_sha256="96a296d224f285c67bee93c30f8a309157f0daa35dc5b87e410b78630a09cfc7",
        description="2-byte App-valid sentinel (0x0000; flashed LAST in 0x1CBF0 packet)",
    ),
    ImmutableRegion(
        name="nvm_reserved_11k",
        start=0x1CC00,
        end=0x1F800,
        source_file="firmware/v00.31/src/immutable_nvm_and_last_page.s",
        expected_sha256="5309e677c79cffae49a65728c61b436d3cdc2a2bab4c81bf0038415f74a56880",
        description="11 KiB User Favorites & Settings NVM space (preserved across flashes)",
    ),
    ImmutableRegion(
        name="last_page_presets",
        start=0x1F800,
        end=0x1FFF0,
        source_file="firmware/v00.31/src/immutable_nvm_and_last_page.s",
        expected_sha256="eb56af802bd1d16d4bb82951d5ed53fb8c47dbe190e8a3f7bd20fb54d58c69c0",
        description="2032 B Last Page factory preset defaults template",
    ),
    ImmutableRegion(
        name="trailer_hdr",
        start=0x1FFF0,
        end=0x1FFF6,
        source_file="firmware/v00.31/src/immutable_nvm_and_last_page.s",
        expected_sha256="4be24135de005321fb54175765ba8c3068dd57cf63119ac15afb4484bdd9c454",
        description="6-byte fixed VID/PID header + 0x10 calibration-preserve layout marker",
    ),
    ImmutableRegion(
        name="trailer_pad",
        start=0x1FFF8,
        end=0x1FFFE,
        source_file="firmware/v00.31/src/immutable_nvm_and_last_page.s",
        expected_sha256="ce8bee525d6736e9825261b19a9b51719f9dc4bb728e95cf7067a2142b03b362",
        description="6-byte fixed 0xFF trailer pad preceding BE sum16",
    ),
)


def verify_immutable_regions(image: bytes, stock_image: bytes | None = None) -> dict[str, str]:
    """Verify every immutable region matches its pinned SHA-256 (and optional stock reference)."""
    if len(image) != FLASH_SIZE:
        raise ValueError(f"Invalid image size {len(image)} (expected {FLASH_SIZE})")
    if stock_image is not None and len(stock_image) != FLASH_SIZE:
        raise ValueError(f"Invalid stock image size {len(stock_image)} (expected {FLASH_SIZE})")

    verified_hashes: dict[str, str] = {}
    for reg in IMMUTABLE_REGIONS:
        chunk = image[reg.start : reg.end]
        digest = hashlib.sha256(chunk).hexdigest()
        if digest != reg.expected_sha256:
            raise ValueError(
                f"Immutable region '{reg.name}' (0x{reg.start:05X}..0x{reg.end - 1:05X}, "
                f"{reg.source_file}) modified: sha256={digest} != expected {reg.expected_sha256}"
            )
        if stock_image is not None and chunk != stock_image[reg.start : reg.end]:
            raise ValueError(
                f"Immutable region '{reg.name}' (0x{reg.start:05X}..0x{reg.end - 1:05X}, "
                f"{reg.source_file}) differs from stock reference image"
            )
        verified_hashes[reg.name] = digest
    return verified_hashes


def compute_trailer_sum16(image: bytes) -> int:
    if len(image) != FLASH_SIZE:
        raise ValueError(f"Expected {FLASH_SIZE:#x} bytes, got {len(image):#x}")
    return sum(image[:0x1FFFE]) & 0xFFFF


def validate_at32_image(image: bytes, stock_image: bytes | None = None) -> dict[str, Any]:
    """Validate strict AD21 AT32F415RBT7 image invariants before touching hardware."""
    if len(image) != FLASH_SIZE:
        raise ValueError(f"Invalid image size {len(image)} (expected {FLASH_SIZE})")

    stored_sum = struct.unpack_from(">H", image, 0x1FFFE)[0]
    calc_sum = compute_trailer_sum16(image)
    if stored_sum != calc_sum:
        raise ValueError(
            f"Trailer checksum mismatch: stored 0x{stored_sum:04x} != computed 0x{calc_sum:04x}"
        )

    immutable_hashes = verify_immutable_regions(image, stock_image=stock_image)

    if image[0x00000:0x05000] != image[0x05000:0x0A000]:
        raise ValueError("Bootloader copy mismatch between 0x00000..0x04FFF and 0x05000..0x09FFF")
    if image[0x04FFF] != 0x06 or image[0x09FFF] != 0x06:
        raise ValueError(
            f"Unexpected bootloader markers 0x04FFF={image[0x04FFF]:#04x} 0x09FFF={image[0x09FFF]:#04x}"
        )
    if image[0x1CBFE:0x1CC00] == b"\xFF\xFF":
        raise ValueError("App-valid sentinel at 0x1CBFE..0x1CBFF must not be FF FF")

    app_sp = struct.unpack_from("<I", image, 0x0A000)[0]
    app_rst = struct.unpack_from("<I", image, 0x0A004)[0]
    if not (0x2000_0100 <= app_sp <= 0x2000_8000 and (app_sp & 3) == 0):
        raise ValueError(f"Invalid app initial SP {app_sp:#010x}")
    if not (0x0800_A000 <= (app_rst & ~1) < 0x0801_CBFE and (app_rst & 1) == 1):
        raise ValueError(f"Invalid app Reset_Handler vector {app_rst:#010x}")

    vid, pid, _, layout, ver_maj, ver_min = struct.unpack_from(">HHBBBB", image, 0x1FFF0)
    if vid != AKAI_VID or pid != AD21_PID:
        raise ValueError(f"Unexpected trailer VID:PID {vid:04x}:{pid:04x}")
    if layout != 0x10:
        raise ValueError(f"Unexpected settings layout byte 0x{layout:02x} (expected 0x10)")

    return {
        "sha256": hashlib.sha256(image).hexdigest(),
        "size": len(image),
        "vid": f"0x{vid:04x}",
        "pid": f"0x{pid:04x}",
        "layout": f"0x{layout:02x}",
        "ver_maj": ver_maj,
        "ver_min": ver_min,
        "version_str": f"v{ver_maj:02x}.{ver_min:02x}",
        "stored_sum16": f"0x{stored_sum:04x}",
        "immutable_region_sha256": immutable_hashes,
    }


def make_enter_bootloader_packet() -> bytes:
    """Build guarded 32-byte App->Bootloader reboot command (55 4F B0 AD21BOOT)."""
    pkt = bytearray(32)
    pkt[0:3] = b"\x55\x4F\xB0"
    pkt[3:11] = SW_BOOTLOADER_MAGIC
    return bytes(pkt)


def make_c2_packet(offset: int, chunk16: bytes, seq: int) -> bytes:
    """Build one 32-byte AD21 C2 write command (55 4F C2)."""
    if len(chunk16) != 16:
        raise ValueError(f"Chunk must be 16 bytes, got {len(chunk16)}")
    if not (0 <= offset <= FLASH_SIZE - 16 and (offset & 0xF) == 0):
        raise ValueError(f"Bad 16-byte aligned flash offset {offset:#x}")
    chk = sum(chunk16) & 0xFFFF
    pkt = bytearray(32)
    pkt[0:3] = b"\x55\x4F\xC2"
    struct.pack_into(">I", pkt, 3, offset)
    pkt[7] = 0x00
    pkt[8] = seq & 0x3F
    pkt[9:25] = chunk16
    struct.pack_into(">H", pkt, 30, chk)
    return bytes(pkt)


def build_flash_write_plan(image: bytes) -> list[tuple[int, bytes]]:
    """Order C2 offsets safely: app body -> last-page commit (0x1FFF0) -> sentinel 0x1CBF0 LAST."""
    validate_at32_image(image)
    offsets: list[int] = []
    # Main writable app + staged bootloader region (Active Bootloader 0x00000..0x04FFF untouched)
    for off in range(0x05000, 0x1CBF0, 16):
        offsets.append(off)
    # Upper preset/trailer page (0x1F800..0x1FFF0 commits on 0x1FFF0 while 0x1CBFE..F is still 0xFF)
    for off in range(0x1F800, 0x20000, 16):
        offsets.append(off)
    # App-valid sentinel packet LAST so interrupted flashes automatically remain in bootloader mode
    offsets.append(0x1CBF0)

    for off in offsets:
        if off < 0x05000:
            raise ValueError(f"Refusing C2 write inside Active Bootloader @ 0x{off:05X}")
        if 0x1CC00 <= off < 0x1F800:
            raise ValueError(f"Refusing C2 write inside User Favorites NVM @ 0x{off:05X}")
    if offsets[-1] != 0x1CBF0:
        raise ValueError("Write plan must commit 0x1CBF0 app sentinel LAST")

    return [
        (off, make_c2_packet(off, image[off : off + 16], i & 0x3F))
        for i, off in enumerate(offsets)
    ]


def _find_akai_hidraw() -> str | None:
    for uevent_path in sorted(glob.glob("/sys/class/hidraw/hidraw*/device/uevent")):
        try:
            txt = Path(uevent_path).read_text(encoding="utf-8", errors="replace")
        except OSError:
            continue
        if re.search(r"HID_ID=0003:000009[Ee]8:00000050\b", txt):
            dev_name = Path(uevent_path).parent.parent.name
            return f"/dev/{dev_name}"
    return None


def _read_lsusb_bcd_device() -> str | None:
    try:
        out = subprocess.check_output(
            ["lsusb", "-v", "-d", f"{AKAI_VID:04x}:{AD21_PID:04x}"],
            stderr=subprocess.DEVNULL,
            text=True,
            timeout=5.0,
        )
    except Exception:
        return None
    m = re.search(r"\bbcdDevice\s+([0-9A-Fa-f]+\.[0-9A-Fa-f]+)", out)
    return m.group(1) if m else None


class HidRawSession:
    """Native Linux /dev/hidraw* transport (Python stdlib only)."""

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
                if expected_cmd is None or (raw[2] & 0x0F) == (expected_cmd & 0x0F) or raw[2] == 0xE2:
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
                if expected_cmd is None or (raw[2] & 0x0F) == (expected_cmd & 0x0F) or raw[2] == 0xE2:
                    return raw[:32]
        raise TimeoutError(f"Timed out waiting for HID reply to cmd 0x{pkt32[2]:02X}")


def open_akai_hid() -> tuple[str, Any]:
    """Open the connected Akai MPK mini Play mk3 HID interface (Linux hidraw or hidapi)."""
    hid_path = _find_akai_hidraw()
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


def probe_device() -> dict[str, Any]:
    transport, session = open_akai_hid()
    bcd = _read_lsusb_bcd_device()
    res: dict[str, Any] = {
        "transport": transport or None,
        "bcdDevice": bcd,
        "connected": session is not None,
    }
    if session is None:
        return res

    req = b"\x55\x4F\xC4" + bytes(29)
    with session as dev:
        rep = dev.xfer(req, timeout_s=2.0, expected_cmd=0xC4)

    res["c4_reply_hex"] = " ".join(f"{b:02X}" for b in rep)
    if rep[2] == 0xF4:
        res["mode"] = "bootloader"
        res["ver_maj"] = rep[3]
        res["ver_min"] = rep[4]
        res["version_str"] = f"v{rep[3]:02x}.{rep[4]:02x}"
        res["mcu_type"] = rep[31]
        res["mcu_name"] = {1: "STM32 (NOT SUPPORTED)", 2: "AT32F415 (SUPPORTED)"}.get(
            rep[31], f"unknown(0x{rep[31]:02x})"
        )
        res["at32f415_compatible"] = rep[31] == MCU_TYPE_AT32
    elif rep[2] == 0xE4:
        res["mode"] = "app"
        res["note"] = (
            "Device is in normal App mode. To verify your CPU variant, hold KEYS + PADS A/B "
            "while plugging in USB (or run --enter-bootloader if already running BW v00.31), "
            "then run --probe again and confirm mcu_type == 2 (AT32F415)."
        )
    else:
        res["mode"] = f"unexpected(0x{rep[2]:02x})"
    return res


def enter_bootloader(timeout_s: float = 12.0) -> dict[str, Any]:
    """Request software entry into the stock USB HID bootloader (supported on BW v00.31)."""
    pre = probe_device()
    if not pre.get("connected"):
        raise RuntimeError("Akai MPK mini Play mk3 HID device (09e8:0050) not found")
    if pre.get("mode") == "bootloader":
        if pre.get("mcu_type") != MCU_TYPE_AT32:
            raise RuntimeError(
                f"MCU type mismatch in bootloader: got {pre.get('mcu_name')} "
                f"(expected AT32F415 / mcu_type={MCU_TYPE_AT32})"
            )
        return {"status": "ok", "already_in_bootloader": True, "post_probe": pre}
    if pre.get("mode") != "app":
        raise RuntimeError(f"Unexpected device mode {pre.get('mode')!r}")

    _, session = open_akai_hid()
    if session is None:
        raise RuntimeError("Lost HID connection before sending enter-bootloader packet")
    with session as dev:
        rep = dev.xfer(make_enter_bootloader_packet(), timeout_s=2.0, expected_cmd=0xB0)

    if rep[0:3] != b"\x55\x49\xF0" or rep[3:11] != SW_BOOTLOADER_MAGIC:
        raise RuntimeError(
            "Device did not acknowledge software Enter-Bootloader "
            "(stock firmware requires hardware entry: hold KEYS + PADS A/B while plugging in USB)"
        )

    time.sleep(1.5)
    deadline = time.monotonic() + timeout_s
    last: dict[str, Any] | None = None
    while time.monotonic() < deadline:
        try:
            info = probe_device()
            last = info
            if info.get("mode") == "bootloader":
                if info.get("mcu_type") != MCU_TYPE_AT32:
                    raise RuntimeError(
                        f"Unsupported MCU detected: {info.get('mcu_name')} (expected AT32F415)"
                    )
                return {"status": "ok", "already_in_bootloader": False, "post_probe": info}
        except RuntimeError:
            raise
        except Exception:
            pass
        time.sleep(0.35)

    raise RuntimeError(f"Timed out waiting for bootloader re-enumeration (last probe: {last})")


def flash_image(bin_path: Path, auto_enter_bootloader: bool = False) -> dict[str, Any]:
    image = bin_path.read_bytes()
    meta = validate_at32_image(image)
    plan = build_flash_write_plan(image)

    pre = probe_device()
    if not pre.get("connected"):
        raise RuntimeError("Akai MPK mini Play mk3 HID device (09e8:0050) not found")
    if pre.get("mode") == "app" and auto_enter_bootloader:
        enter_bootloader()
        pre = probe_device()
    if pre.get("mode") != "bootloader":
        raise RuntimeError(
            "Device is not in bootloader mode. Hold KEYS + PADS A/B while plugging in USB "
            "(or pass --auto-enter-bootloader if already running BW v00.31)."
        )
    if pre.get("mcu_type") != MCU_TYPE_AT32:
        raise RuntimeError(
            f"REFUSING TO FLASH: detected {pre.get('mcu_name')} (mcu_type={pre.get('mcu_type')}). "
            "This firmware is ONLY for the Artery AT32F415RBT7 variant (mcu_type=2)."
        )

    _, session = open_akai_hid()
    if session is None:
        raise RuntimeError("Lost HID connection before flashing")

    t0 = time.monotonic()
    retries = 0
    with session as dev:
        # 1. C1 Erase (0x08005000..0x0801CBFF; preserves Active Bootloader & User Favorites NVM)
        c1 = b"\x55\x4F\xC1" + bytes(29)
        r1 = dev.xfer(c1, timeout_s=6.0, expected_cmd=0xC1)
        if r1[2] != 0xF1:
            raise RuntimeError(f"Erase C1 failed with status 0x{r1[2]:02X}: {r1.hex(' ')}")

        # 2. C2 Write packets (safe order ending at App-valid sentinel 0x1CBF0)
        for off, pkt in plan:
            acked = False
            for _ in range(3):
                try:
                    r2 = dev.xfer(pkt, timeout_s=2.0, expected_cmd=0xC2)
                    if r2[2] == 0xF2:
                        acked = True
                        break
                    retries += 1
                except TimeoutError:
                    retries += 1
            if not acked:
                raise RuntimeError(
                    f"C2 write failed at offset 0x{off:05X} (device remains safely in bootloader mode)"
                )

        # 3. C4 Post-write version & MCU verification BEFORE C3 reset
        c4 = b"\x55\x4F\xC4" + bytes(29)
        r4 = dev.xfer(c4, timeout_s=2.0, expected_cmd=0xC4)
        exp_maj = int(meta["ver_maj"])
        exp_min = int(meta["ver_min"])
        if r4[2] != 0xF4 or r4[3] != exp_maj or r4[4] != exp_min or r4[31] != MCU_TYPE_AT32:
            raise RuntimeError(
                f"Post-write C4 verify failed BEFORE reset: reply={r4.hex(' ')} "
                f"expected=55 49 F4 {exp_maj:02X} {exp_min:02X} ... {MCU_TYPE_AT32:02X}"
            )

        # 4. C3 Finish + reboot into new firmware
        c3 = b"\x55\x4F\xC3" + bytes(29)
        r3 = dev.xfer(c3, timeout_s=2.0, expected_cmd=0xC3)
        if r3[2] != 0xF3:
            raise RuntimeError(f"Finish C3 failed with status 0x{r3[2]:02X}")

    elapsed_s = time.monotonic() - t0
    time.sleep(3.5)
    deadline = time.monotonic() + 12.0
    post: dict[str, Any] = {"connected": False}
    while time.monotonic() < deadline:
        try:
            post = probe_device()
            if post.get("mode") == "app":
                break
        except Exception:
            pass
        time.sleep(0.35)

    return {
        "status": "ok" if post.get("mode") == "app" else "warn_not_app",
        "image": meta,
        "packets_sent": len(plan),
        "retries": retries,
        "flash_duration_s": round(elapsed_s, 3),
        "pre_probe": pre,
        "post_write_c4_hex": " ".join(f"{b:02X}" for b in r4),
        "post_reset_probe": post,
    }


def main(argv: list[str] | None = None) -> int:
    ap = argparse.ArgumentParser(
        description="USB HID probe, validator, and AT32F415 flasher for Akai MPK mini Play mk3"
    )
    g = ap.add_mutually_exclusive_group(required=True)
    g.add_argument("--probe", action="store_true", help="Probe connected device and check CPU variant (read-only)")
    g.add_argument("--verify", type=Path, metavar="FW_BIN", help="Validate a 128 KiB firmware binary offline")
    g.add_argument(
        "--enter-bootloader",
        action="store_true",
        help="Switch running BW v00.31 App into USB HID Bootloader (stock firmware requires KEYS + PADS A/B)",
    )
    g.add_argument("--flash", type=Path, metavar="FW_BIN", help="Flash a validated 128 KiB AT32F415 firmware image")
    ap.add_argument(
        "--auto-enter-bootloader",
        action="store_true",
        help="If device is in BW v00.31 App mode during --flash, enter bootloader automatically first",
    )
    args = ap.parse_args(argv)

    try:
        if args.probe:
            out = probe_device()
            print(json.dumps(out, indent=2))
            return 0 if out.get("connected") else 1
        if args.verify:
            meta = validate_at32_image(args.verify.read_bytes())
            print(json.dumps({"status": "valid", "image": meta}, indent=2))
            return 0
        if args.enter_bootloader:
            out = enter_bootloader()
            print(json.dumps(out, indent=2))
            return 0
        out = flash_image(args.flash, auto_enter_bootloader=args.auto_enter_bootloader)
        print(json.dumps(out, indent=2))
        return 0 if out.get("status") == "ok" else 2
    except Exception as exc:
        print(json.dumps({"status": "error", "error": str(exc)}, indent=2), file=sys.stderr)
        return 1


if __name__ == "__main__":
    raise SystemExit(main())
