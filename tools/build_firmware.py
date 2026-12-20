#!/usr/bin/env python3
"""Standalone two-pass GNU ARM firmware builder for CUSTOM FIRMWARE BW v00.31 (AT32F415RBT7).

Requirements:
  - Python 3.10+ (standard library only)
  - GNU Arm Embedded Toolchain (`arm-none-eabi-as`, `arm-none-eabi-gcc`,
    `arm-none-eabi-ld`, `arm-none-eabi-objcopy`, `arm-none-eabi-nm`)
"""

from __future__ import annotations

import argparse
import hashlib
import shutil
import struct
import subprocess
import sys
from pathlib import Path

_TOOLS_DIR = Path(__file__).resolve().parent
if str(_TOOLS_DIR) not in sys.path:
    sys.path.insert(0, str(_TOOLS_DIR))

import flash_mpk
import iar_lz77

FULL_FW_SIZE = 0x20000
LZ77_OFFSET = 0x1BD18
LZ77_END = 0x1C040
HOOK_FLAGS_V31 = 0x0000010F  # SW_BOOTLOADER | NO_SNAKE | NO_FACTORY_TEST | REMOTE_DEBUG | V31_LOOPER

ASM_FILES_PASS1: tuple[str, ...] = (
    "immutable_bootloader.s",
    "00_vectors.s",
    "01_keybed_and_arp.s",
    "02_usb_midi_sysex_and_leds.s",
    "03_buttons_factory_and_snake.s",
    "04_oled_ui_and_sam2635.s",
    "05_timers_adc_pads_and_favs.s",
    "06_usb_class_pots_and_oled_drv.s",
    "07_bsp_clocks_flash_and_font12x16.s",
    "08_usb_core_and_main.s",
    "09_sam_tables_usb_str_and_crt.s",
    "10_rodata_and_irq_stubs.s",
    "11_sram_data_init.s",
    "immutable_nvm_and_last_page.s",
)

C_FILES: tuple[str, ...] = (
    "ad21_mod_crt.c",
    "ad21_sw_bootloader.c",
    "mod_debug.c",
    "v31_core.c",
    "mod_v31.c",
)

ASM_TAIL = "12_tail_and_trailer.s"


def _run(cmd: list[str], cwd: Path) -> None:
    proc = subprocess.run(cmd, cwd=str(cwd), capture_output=True, text=True)
    if proc.returncode != 0:
        raise RuntimeError(
            f"Command failed ({proc.returncode}): {' '.join(cmd)}\n"
            f"STDOUT:\n{proc.stdout}\nSTDERR:\n{proc.stderr}"
        )


def _parse_nm_symbols(elf_path: Path) -> dict[str, int]:
    out = subprocess.check_output(["arm-none-eabi-nm", "-n", str(elf_path)], text=True)
    syms: dict[str, int] = {}
    for line in out.splitlines():
        parts = line.split()
        if len(parts) >= 3:
            syms[parts[2]] = int(parts[0], 16)
    return syms


def _write_hooks_asm(hooks_s: Path, hook_flags: int) -> None:
    hooks_s.write_text(
        f"""@ Auto-generated AD21HOOK v1 discovery table
.syntax unified
.cpu cortex-m4
.thumb

.section .ad21_hooks, "a", %progbits
    .p2align 2
    .ascii "AD21HOOK"
    .word 1                         @ version = 1
.global ad21_hook_flags
ad21_hook_flags:
    .word 0x{hook_flags:08X}        @ capability flags
    .word main_loop_head
    .word usbd_init
    .word usbd_send_ep
    .word usbd_ept_recv
    .word main_boot_wait_0
    .word main_boot_wait_1
    .word main_boot_wait_2
    .word main_boot_wait_3
""",
        encoding="utf-8",
    )


def build(fw_dir: Path, stock_bin: Path | None = None, clean_build: bool = False) -> Path:
    fw_dir = fw_dir.resolve()
    src_dir = fw_dir / "src"
    inc_dir = fw_dir / "inc"
    ld_script = fw_dir / "linker" / "ad21_mod.ld"
    out_bin = fw_dir / "mpk_mini_play_mk3_v00.31_at32.bin"

    bdir = fw_dir / "build"
    if bdir.exists():
        shutil.rmtree(bdir)
    obj_dir = bdir / "obj"
    obj_dir.mkdir(parents=True, exist_ok=True)

    obj_paths: list[Path] = []

    # 1. Assemble Cortex-M4 Thumb-2 base & immutable modules
    for name in ASM_FILES_PASS1:
        s_path = src_dir / name
        o_path = obj_dir / (s_path.stem + ".o")
        _run(
            [
                "arm-none-eabi-as",
                "-mcpu=cortex-m4",
                "-mthumb",
                "-I", str(inc_dir),
                "-I", str(src_dir),
                str(s_path),
                "-o", str(o_path),
            ],
            cwd=fw_dir,
        )
        obj_paths.append(o_path)

    # 2. Assemble AD21HOOK metadata table
    hooks_s = bdir / "ad21_hooks.s"
    hooks_o = obj_dir / "ad21_hooks.o"
    _write_hooks_asm(hooks_s, HOOK_FLAGS_V31)
    _run(
        [
            "arm-none-eabi-as",
            "-mcpu=cortex-m4",
            "-mthumb",
            str(hooks_s),
            "-o", str(hooks_o),
        ],
        cwd=fw_dir,
    )
    obj_paths.append(hooks_o)

    # 3. Compile freestanding Cortex-M4 C modules
    for name in C_FILES:
        c_path = src_dir / name
        c_obj = obj_dir / (c_path.stem + "_c.o")
        _run(
            [
                "arm-none-eabi-gcc",
                "-mcpu=cortex-m4",
                "-mthumb",
                "-Os",
                "-ffreestanding",
                "-fno-builtin",
                "-nostdlib",
                "-ffunction-sections",
                "-fdata-sections",
                "-Wall",
                "-Wextra",
                "-Werror",
                "-I", str(src_dir),
                "-c", str(c_path),
                "-o", str(c_obj),
            ],
            cwd=fw_dir,
        )
        obj_paths.append(c_obj)

    # 4. Pass 1 link with placeholder LZ77 -> extract & compress 1073 B .sram_data
    lz77_path = bdir / "sram_data.lz77"
    lz77_path.write_bytes(b"\x00" * 4)

    tail_s = src_dir / ASM_TAIL
    tail_o = obj_dir / (tail_s.stem + ".o")
    _run(
        [
            "arm-none-eabi-as",
            "-mcpu=cortex-m4",
            "-mthumb",
            "-I", str(bdir),
            "-I", str(src_dir),
            str(tail_s),
            "-o", str(tail_o),
        ],
        cwd=fw_dir,
    )

    pass1_elf = bdir / "pass1.elf"
    _run(
        [
            "arm-none-eabi-ld",
            "--no-warn-rwx-segments",
            "--gc-sections",
            "-T", str(ld_script),
            *[str(p) for p in obj_paths],
            str(tail_o),
            "-o", str(pass1_elf),
        ],
        cwd=fw_dir,
    )

    sram_data_bin = bdir / "sram_data.bin"
    _run(
        ["arm-none-eabi-objcopy", "-O", "binary", "-j", ".sram_data", str(pass1_elf), str(sram_data_bin)],
        cwd=fw_dir,
    )
    raw_sram_data = sram_data_bin.read_bytes()
    if len(raw_sram_data) != 1073:
        raise RuntimeError(f"Expected 1073 B .sram_data, got {len(raw_sram_data)} B")

    stock_fw = stock_bin.read_bytes() if (stock_bin is not None and stock_bin.is_file()) else None
    stock_raw = None
    stock_lz77 = None
    if stock_fw is not None:
        stock_lz77 = stock_fw[LZ77_OFFSET:LZ77_END]
        stock_raw = iar_lz77.decompress(stock_lz77)
    compressed_lz77 = iar_lz77.compress(raw_sram_data, stock_raw=stock_raw, stock_lz77=stock_lz77)
    lz77_path.write_bytes(compressed_lz77)

    # 5. Pass 2 link with real IAR LZ77 payload -> extract 128 KiB Flash image
    _run(
        [
            "arm-none-eabi-as",
            "-mcpu=cortex-m4",
            "-mthumb",
            "-I", str(bdir),
            "-I", str(src_dir),
            str(tail_s),
            "-o", str(tail_o),
        ],
        cwd=fw_dir,
    )

    pass2_elf = bdir / "pass2.elf"
    _run(
        [
            "arm-none-eabi-ld",
            "--no-warn-rwx-segments",
            "--gc-sections",
            "-T", str(ld_script),
            *[str(p) for p in obj_paths],
            str(tail_o),
            "-o", str(pass2_elf),
        ],
        cwd=fw_dir,
    )

    full_bin_path = bdir / "full.bin"
    _run(
        [
            "arm-none-eabi-objcopy",
            "-O", "binary",
            "-R", ".sram_data",
            "-R", ".mod_bss",
            "--gap-fill", "0x00",
            str(pass2_elf),
            str(full_bin_path),
        ],
        cwd=fw_dir,
    )

    full = bytearray(full_bin_path.read_bytes())
    if len(full) != FULL_FW_SIZE:
        raise RuntimeError(f"Expected 0x{FULL_FW_SIZE:X} B image, got 0x{len(full):X} B")

    csum = flash_mpk.compute_trailer_sum16(bytes(full))
    struct.pack_into(">H", full, FULL_FW_SIZE - 2, csum)

    # 6. Strict immutable bootloader/NVM & structural validation
    flash_mpk.validate_at32_image(bytes(full), stock_image=stock_fw)

    syms = _parse_nm_symbols(pass2_elf)
    flash_end = syms["__iar_lz77_end"]
    flash_free = 0x0801C800 - flash_end
    mod_bss_bytes = syms["__mod_bss_end"] - syms["__mod_bss_start"]
    sram_free = 0x20008000 - syms["__mod_bss_end"]

    out_bin.write_bytes(bytes(full))
    sha = hashlib.sha256(full).hexdigest()
    print(
        f"Built CUSTOM FIRMWARE BW v00.31 -> {out_bin}\n"
        f"  SHA-256:    {sha}\n"
        f"  Checksum:   0x{csum:04X}\n"
        f"  .sram_data: {len(raw_sram_data)} B -> lz77={len(compressed_lz77)} B\n"
        f"  Flash end:  0x{flash_end:08X} (free={flash_free} B)\n"
        f"  Mod .bss:   {mod_bss_bytes} B (free upper SRAM={sram_free} B)"
    )

    if clean_build:
        shutil.rmtree(bdir)
    return out_bin


def main(argv: list[str] | None = None) -> int:
    ap = argparse.ArgumentParser(description="Build CUSTOM FIRMWARE BW v00.31 from source")
    ap.add_argument(
        "fw_dir",
        type=Path,
        nargs="?",
        default=_TOOLS_DIR.parent / "firmware" / "v00.31",
        help="Path to firmware/v00.31 directory",
    )
    ap.add_argument(
        "--stock-bin",
        type=Path,
        default=_TOOLS_DIR.parent / "firmware" / "v00.23" / "mpk_mini_play_mk3_v00.23_at32.bin",
        help="Path to stock v00.23 binary for immutable-region cross-check",
    )
    ap.add_argument("--clean-build", action="store_true", help="Remove temporary build/ directory after build")
    args = ap.parse_args(argv)
    build(args.fw_dir, stock_bin=args.stock_bin, clean_build=args.clean_build)
    return 0


if __name__ == "__main__":
    raise SystemExit(main())
