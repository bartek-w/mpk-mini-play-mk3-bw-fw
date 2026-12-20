@ =============================================================================
@ 12_tail_and_trailer.s — Mutable LZ77 .data payload, BCD version & sum16.
@ Immutable regions live separately in immutable_bootloader.s and
@ immutable_nvm_and_last_page.s.
@ =============================================================================
.syntax unified
.cpu cortex-m4
.thumb

.section .lz77_data, "a", %progbits
    .incbin "sram_data.lz77"

.section .trailer_version, "a", %progbits
    .byte 0x00, 0x31                @ 0x0801FFF6..0x0801FFF7 BCD ver_maj, ver_min

.section .trailer_checksum, "a", %progbits
    .byte 0x00, 0x00                 @ 0x0801FFFE..0x0801FFFF BE sum16 patched by tools/build_firmware.py
