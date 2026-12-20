#!/usr/bin/env python3
"""Unit tests for build and flashing tools (flash_mpk.py and iar_lz77.py)."""

from __future__ import annotations

import struct
import sys
import unittest
from pathlib import Path

_TOOLS_DIR = Path(__file__).resolve().parent
_REPO_ROOT = _TOOLS_DIR.parent
if str(_TOOLS_DIR) not in sys.path:
    sys.path.insert(0, str(_TOOLS_DIR))

import flash_mpk
import iar_lz77

STOCK_BIN = _REPO_ROOT / "firmware" / "v00.23" / "mpk_mini_play_mk3_v00.23_at32.bin"
V31_BIN = _REPO_ROOT / "firmware" / "v00.31" / "mpk_mini_play_mk3_v00.31_at32.bin"


class TestIarLz77(unittest.TestCase):
    def test_round_trip_patterns(self) -> None:
        samples = [
            b"",
            b"\x00" * 64,
            b"ABCD" * 128,
            bytes(range(256)) * 4,
            b"\x01\x02\x03" * 300 + b"XYZ" + b"\xFF" * 100,
        ]
        for raw in samples:
            comp = iar_lz77.compress(raw)
            self.assertEqual(iar_lz77.decompress(comp), raw)

    def test_stock_sram_lz77_round_trip(self) -> None:
        stock = STOCK_BIN.read_bytes()
        stock_lz77 = stock[0x1BD18:0x1C040]
        raw = iar_lz77.decompress(stock_lz77)
        self.assertEqual(len(raw), 1073)
        self.assertEqual(iar_lz77.compress(raw, stock_raw=raw, stock_lz77=stock_lz77), stock_lz77)
        recomp = iar_lz77.compress(raw)
        self.assertEqual(iar_lz77.decompress(recomp), raw)


class TestFlashSafety(unittest.TestCase):
    def test_validate_stock_and_v0031(self) -> None:
        stock = STOCK_BIN.read_bytes()
        v31 = V31_BIN.read_bytes()

        m23 = flash_mpk.validate_at32_image(stock)
        self.assertEqual(m23["version_str"], "v00.23")
        self.assertEqual(m23["layout"], "0x10")

        m31 = flash_mpk.validate_at32_image(v31, stock_image=stock)
        self.assertEqual(m31["version_str"], "v00.31")
        self.assertEqual(m31["layout"], "0x10")

    def test_rejects_immutable_region_tampering(self) -> None:
        v31 = V31_BIN.read_bytes()
        for reg in flash_mpk.IMMUTABLE_REGIONS:
            bad = bytearray(v31)
            bad[reg.start] ^= 0xFF
            csum = flash_mpk.compute_trailer_sum16(bytes(bad))
            struct.pack_into(">H", bad, flash_mpk.FLASH_SIZE - 2, csum)
            with self.assertRaises(ValueError, msg=f"Should reject tamper in {reg.name}"):
                flash_mpk.validate_at32_image(bytes(bad))

    def test_rejects_bad_checksum(self) -> None:
        bad = bytearray(V31_BIN.read_bytes())
        bad[-1] ^= 0x01
        with self.assertRaises(ValueError):
            flash_mpk.validate_at32_image(bytes(bad))

    def test_write_plan_safety_invariants(self) -> None:
        plan = flash_mpk.build_flash_write_plan(V31_BIN.read_bytes())
        self.assertGreater(len(plan), 6000)
        # App-valid sentinel packet MUST be written last
        self.assertEqual(plan[-1][0], 0x1CBF0)
        for off, pkt in plan:
            self.assertEqual(len(pkt), 32)
            self.assertEqual(pkt[0:3], b"\x55\x4F\xC2")
            # Never touch Active Bootloader or User Favorites NVM
            self.assertGreaterEqual(off, 0x05000)
            self.assertFalse(0x1CC00 <= off < 0x1F800)

    def test_enter_bootloader_packet(self) -> None:
        pkt = flash_mpk.make_enter_bootloader_packet()
        self.assertEqual(len(pkt), 32)
        self.assertEqual(pkt[:11], b"\x55\x4F\xB0AD21BOOT")


if __name__ == "__main__":
    unittest.main()
