@ =============================================================================
@ DO NOT MODIFY — IMMUTABLE BOOTLOADER & STAGED COPY
@ immutable_bootloader.s — Active Bootloader (0x08000000..0x08004FFF)
@                        & Staged Bootloader (0x08005000..0x08009FFF).
@
@ Safety rationale (see docs/BOOTLOADER_SAFETY.md):
@   1. Cold-boot gate @ 0x08004024 samples KEYS + PADS A/B (PC13+PC9 on PB8=0)
@      before jumping to App *(0x0800A004). Any change could lock out USB HID
@      recovery (`C1/C2/C3/C4` handler @ 0x08002730).
@   2. Staged copy MUST remain bit-identical to Active Bootloader ([0x08004FFF]=
@      [0x08009FFF]=0x06), otherwise App main() -> app_bootloader_self_update
@      (0x08019D4A) erases and rewrites 0x08000000..0x08004FFF on first boot!
@ Enforced at build & upload time via pinned SHA-256 checks.
@ =============================================================================
.syntax unified
.cpu cortex-m4
.thumb

.section .immutable_bl_active, "ax", %progbits
.global __immutable_bl_active_start
__immutable_bl_active_start:
    .incbin "../data/bootloader_00000_09fff.bin", 0, 0x5000

.section .immutable_bl_staged, "ax", %progbits
.global __immutable_bl_staged_start
__immutable_bl_staged_start:
    .incbin "../data/bootloader_00000_09fff.bin", 0x5000, 0x5000
