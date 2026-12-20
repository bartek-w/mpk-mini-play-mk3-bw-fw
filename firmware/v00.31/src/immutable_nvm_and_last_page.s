@ =============================================================================
@ DO NOT MODIFY — IMMUTABLE APP SENTINEL, 11 KiB NVM, LAST PAGE & FIXED TRAILER
@ immutable_nvm_and_last_page.s — Fixed flash safety & calibration invariants.
@
@ Safety rationale (see docs/BOOTLOADER_SAFETY.md):
@   - 0x0801CBFE..0x0801CBFF (.immutable_sentinel = 0x0000): Must be written
@     LAST during HID upload; != 0xFFFF marks valid App to Bootloader 0x08004038.
@   - 0x0801CC00..0x0801F7FF (.immutable_nvm_reserved): 11 KiB zero-filled NVM
@     region skipped by C1 erase and C2 writes so User Favorites survive updates.
@   - 0x0801F800..0x0801FFEF (.immutable_last_page): Serials/cal/factory presets.
@   - 0x0801FFF0..0x0801FFF5 (.immutable_trailer_hdr): VID=09E8, PID=0050,
@     layout=0x10 (required by C2 0x08002800+ to preserve unit serials/cal!).
@   - 0x0801FFF8..0x0801FFFD (.immutable_trailer_pad): Fixed 6 x 0xFF pad.
@ Enforced at build & upload time via pinned SHA-256 checks.
@ =============================================================================
.syntax unified
.cpu cortex-m4
.thumb

.section .immutable_sentinel, "a", %progbits
    .hword 0x0000                    @ 0x0801CBFE..0x0801CBFF valid-app sentinel

.section .immutable_nvm_reserved, "a", %progbits
    .space 0x2C00, 0x00              @ 0x0801CC00..0x0801F7FF 11 KiB Favorites + Settings Backup

.section .immutable_last_page, "a", %progbits
    .incbin "../data/last_page_presets_1f800_1ffef.bin"

.section .immutable_trailer_hdr, "a", %progbits
    .byte 0x09, 0xE8, 0x00, 0x50, 0xFF, 0x10  @ 0x0801FFF0..0x0801FFF5 VID:PID + layout 0x10

.section .immutable_trailer_pad, "a", %progbits
    .byte 0xFF, 0xFF, 0xFF, 0xFF, 0xFF, 0xFF  @ 0x0801FFF8..0x0801FFFD fixed pad
