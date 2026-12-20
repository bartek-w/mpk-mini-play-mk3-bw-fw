@ =============================================================================
@ 09_sam_tables_usb_str_and_crt.s — SAM FX table, 8x8/5x8 fonts, USB strings, LUTs, IAR LZ77/init CRT & Reset_Handler
@ Stock range: 0x0801A018..0x0801AF83 (3948 bytes)
@ =============================================================================
.syntax unified
.cpu cortex-m4
.thumb
.include "hw_regs.inc"
.include "sram_map.inc"

.section .app_code.09, "ax", %progbits
    .p2align 2

@ v00.31 (K7): ro_sam_default_fx_table (768 B) replaced by lossless 395 B RLE/sparse decoder in mod_v31.c
@ v00.31 (R3): ro_akai_splash_bitmap (20 B, burn-in test only) removed

@ --- Inline raw_blob: ro_font_5x8_bitmap (SSD1306 5x8 ASCII font) (0x0801A814..0x0801A9EF) ---
    .p2alignw 2, 0x0000         @ align inline data to 4 bytes
.global ro_font_5x8_bitmap
ro_font_5x8_bitmap:
    .byte 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x4F, 0x00, 0x00, 0x00, 0x07, 0x00, 0x07, 0x00, 0x14
    .byte 0x7F, 0x14, 0x7F, 0x14, 0x24, 0x2A, 0x7F, 0x2A, 0x12, 0x23, 0x13, 0x08, 0x64, 0x62, 0x36, 0x49
    .byte 0x55, 0x22, 0x20, 0x00, 0x05, 0x03, 0x00, 0x00, 0x00, 0x1C, 0x22, 0x41, 0x00, 0x00, 0x41, 0x22
    .byte 0x1C, 0x00, 0x14, 0x08, 0x3E, 0x08, 0x14, 0x08, 0x08, 0x3E, 0x08, 0x08, 0x50, 0x30, 0x00, 0x00
    .byte 0x00, 0x08, 0x08, 0x08, 0x08, 0x08, 0x00, 0x60, 0x60, 0x00, 0x00, 0x20, 0x10, 0x08, 0x04, 0x02
    .byte 0x3E, 0x51, 0x49, 0x45, 0x3E, 0x00, 0x42, 0x7F, 0x40, 0x00, 0x42, 0x61, 0x51, 0x49, 0x46, 0x21
    .byte 0x41, 0x45, 0x4B, 0x31, 0x18, 0x14, 0x12, 0x7F, 0x10, 0x27, 0x45, 0x45, 0x45, 0x39, 0x3C, 0x4A
    .byte 0x49, 0x49, 0x30, 0x01, 0x71, 0x09, 0x05, 0x03, 0x36, 0x49, 0x49, 0x49, 0x36, 0x06, 0x49, 0x49
    .byte 0x29, 0x1E, 0x00, 0x36, 0x36, 0x00, 0x00, 0x00, 0x56, 0x36, 0x00, 0x00, 0x08, 0x14, 0x22, 0x41
    .byte 0x00, 0x14, 0x14, 0x14, 0x14, 0x14, 0x00, 0x41, 0x22, 0x14, 0x08, 0x02, 0x01, 0x51, 0x09, 0x06
    .byte 0x3E, 0x41, 0x5D, 0x55, 0x1E, 0x7E, 0x11, 0x11, 0x11, 0x7E, 0x7F, 0x49, 0x49, 0x49, 0x36, 0x3E
    .byte 0x41, 0x41, 0x41, 0x22, 0x7F, 0x41, 0x41, 0x22, 0x1C, 0x7F, 0x49, 0x49, 0x49, 0x41, 0x7F, 0x09
    .byte 0x09, 0x09, 0x01, 0x3E, 0x41, 0x49, 0x49, 0x7A, 0x7F, 0x08, 0x08, 0x08, 0x7F, 0x00, 0x41, 0x7F
    .byte 0x41, 0x00, 0x20, 0x40, 0x41, 0x3F, 0x01, 0x7F, 0x08, 0x14, 0x22, 0x41, 0x7F, 0x40, 0x40, 0x40
    .byte 0x40, 0x7F, 0x02, 0x0C, 0x02, 0x7F, 0x7F, 0x04, 0x08, 0x10, 0x7F, 0x3E, 0x41, 0x41, 0x41, 0x3E
    .byte 0x7F, 0x09, 0x09, 0x09, 0x06, 0x3E, 0x41, 0x51, 0x21, 0x5E, 0x7F, 0x09, 0x19, 0x29, 0x46, 0x26
    .byte 0x49, 0x49, 0x49, 0x32, 0x01, 0x01, 0x7F, 0x01, 0x01, 0x3F, 0x40, 0x40, 0x40, 0x3F, 0x1F, 0x20
    .byte 0x40, 0x20, 0x1F, 0x3F, 0x40, 0x38, 0x40, 0x3F, 0x63, 0x14, 0x08, 0x14, 0x63, 0x07, 0x08, 0x70
    .byte 0x08, 0x07, 0x61, 0x51, 0x49, 0x45, 0x43, 0x00, 0x7F, 0x41, 0x41, 0x00, 0x02, 0x04, 0x08, 0x10
    .byte 0x20, 0x00, 0x41, 0x41, 0x7F, 0x00, 0x04, 0x02, 0x01, 0x02, 0x04, 0x40, 0x40, 0x40, 0x40, 0x40
    .byte 0x00, 0x00, 0x03, 0x05, 0x00, 0x20, 0x54, 0x54, 0x54, 0x78, 0x7F, 0x44, 0x44, 0x44, 0x38, 0x38
    .byte 0x44, 0x44, 0x44, 0x44, 0x38, 0x44, 0x44, 0x44, 0x7F, 0x38, 0x54, 0x54, 0x54, 0x18, 0x04, 0x04
    .byte 0x7E, 0x05, 0x05, 0x08, 0x54, 0x54, 0x54, 0x3C, 0x7F, 0x08, 0x04, 0x04, 0x78, 0x00, 0x44, 0x7D
    .byte 0x40, 0x00, 0x20, 0x40, 0x44, 0x3D, 0x00, 0x7F, 0x10, 0x28, 0x44, 0x00, 0x00, 0x41, 0x7F, 0x40
    .byte 0x00, 0x7C, 0x04, 0x7C, 0x04, 0x78, 0x7C, 0x08, 0x04, 0x04, 0x78, 0x38, 0x44, 0x44, 0x44, 0x38
    .byte 0x7C, 0x14, 0x14, 0x14, 0x08, 0x08, 0x14, 0x14, 0x14, 0x7C, 0x7C, 0x08, 0x04, 0x04, 0x00, 0x48
    .byte 0x54, 0x54, 0x54, 0x24, 0x04, 0x04, 0x3F, 0x44, 0x44, 0x3C, 0x40, 0x40, 0x20, 0x7C, 0x1C, 0x20
    .byte 0x40, 0x20, 0x1C, 0x3C, 0x40, 0x30, 0x40, 0x3C, 0x44, 0x28, 0x10, 0x28, 0x44, 0x0C, 0x50, 0x50
    .byte 0x50, 0x3C, 0x44, 0x64, 0x54, 0x4C, 0x44, 0x08, 0x36, 0x41, 0x41, 0x00, 0x00, 0x00, 0x77, 0x00
    .byte 0x00, 0x00, 0x41, 0x41, 0x36, 0x08, 0x08, 0x08, 0x2A, 0x1C, 0x08, 0x00


@ ---- usb_desc_get_device (stock 0x0801A9F0) ----
@ USBD descriptor callback: return RAM_USB_DEVICE_DESC (18 B)
.global usb_desc_get_device
.thumb_func
usb_desc_get_device:
    movs r0, #0x12                       @ 0x0801A9F0
    strh r0, [r1]                        @ 0x0801A9F2
    ldr.n r0, .L_lit_0801aa84            @ 0x0801A9F4 | SRAM: USB Device Descriptor (VID=0x09E8, PID=0x0050, bcdDevice @ +12/+13 = 0x200003E0) (0x200003D4)
    bx lr                                @ 0x0801A9F6

@ ---- usb_desc_get_langid (stock 0x0801A9F8) ----
@ USBD descriptor callback: return RAM_USB_LANGID_DESC (4 B)
.global usb_desc_get_langid
.thumb_func
usb_desc_get_langid:
    movs r0, #4                          @ 0x0801A9F8
    strh r0, [r1]                        @ 0x0801A9FA
    ldr.n r0, .L_lit_0801aa88            @ 0x0801A9FC | SRAM: USB String 0 LangID Descriptor (0x0409 en-US) (0x200003E8)
    bx lr                                @ 0x0801A9FE

@ ---- usb_desc_get_product (stock 0x0801AA00) ----
@ USBD descriptor callback: format 'MPK mini Play mk3' to UTF-16LE
.global usb_desc_get_product
.thumb_func
usb_desc_get_product:
    push {r4, lr}                        @ 0x0801AA00
    movs r2, r1                          @ 0x0801AA02
    ldr.n r4, .L_lit_0801aa8c            @ 0x0801AA04 | SRAM: Temporary UTF-16LE USB string descriptor formatting buffer (0x20003CA8)
    movs r1, r4                          @ 0x0801AA06
    ldr.n r0, .L_lit_0801aa90            @ 0x0801AA08 | .rodata -> ro_str_mpk_mini_play_mk3_0801b220 (0x0801B220)
    bl usb_desc_ascii_to_utf16le         @ 0x0801AA0A | Convert ASCII NUL-terminated string into USB UTF-16LE d
    movs r0, r4                          @ 0x0801AA0E
    pop {r4, pc}                         @ 0x0801AA10

@ ---- usb_desc_get_mfr (stock 0x0801AA12) ----
@ USBD descriptor callback: format 'Akai Professional' to UTF-16LE
.global usb_desc_get_mfr
.thumb_func
usb_desc_get_mfr:
    push {r4, lr}                        @ 0x0801AA12
    movs r2, r1                          @ 0x0801AA14
    ldr.n r4, .L_lit_0801aa8c            @ 0x0801AA16 | SRAM: Temporary UTF-16LE USB string descriptor formatting buffer (0x20003CA8)
    movs r1, r4                          @ 0x0801AA18
    ldr.n r0, .L_lit_0801aa94            @ 0x0801AA1A | .rodata -> ro_str_akai_professional_0801b234 (0x0801B234)
    bl usb_desc_ascii_to_utf16le         @ 0x0801AA1C | Convert ASCII NUL-terminated string into USB UTF-16LE d
    movs r0, r4                          @ 0x0801AA20
    pop {r4, pc}                         @ 0x0801AA22

@ ---- usb_desc_get_serial (stock 0x0801AA24) ----
@ USBD descriptor callback: format MCU UID/serial to UTF-16LE
.global usb_desc_get_serial
.thumb_func
usb_desc_get_serial:
    push {r7, lr}                        @ 0x0801AA24
    movs r0, #0x1a                       @ 0x0801AA26
    strh r0, [r1]                        @ 0x0801AA28
    bl usb_build_uid_serial_desc         @ 0x0801AA2A | Read 96-bit AT32F415 UID & build UTF-16LE serial descri
    ldr.n r0, .L_lit_0801aa98            @ 0x0801AA2E | SRAM: USB Serial Number UTF-16LE string descriptor buffer (0x200003EC)
    pop {r1, pc}                         @ 0x0801AA30

@ ---- usb_desc_get_config_str (stock 0x0801AA32) ----
@ USBD descriptor callback: format 'Device Configuration' to UTF-16LE
.global usb_desc_get_config_str
.thumb_func
usb_desc_get_config_str:
    push {r4, lr}                        @ 0x0801AA32
    movs r2, r1                          @ 0x0801AA34
    ldr.n r4, .L_lit_0801aa8c            @ 0x0801AA36 | SRAM: Temporary UTF-16LE USB string descriptor formatting buffer (0x20003CA8)
    movs r1, r4                          @ 0x0801AA38
    ldr.n r0, .L_lit_0801aa9c            @ 0x0801AA3A | .rodata -> ro_str_device_configuration_0801af9c (0x0801AF9C)
    bl usb_desc_ascii_to_utf16le         @ 0x0801AA3C | Convert ASCII NUL-terminated string into USB UTF-16LE d
    movs r0, r4                          @ 0x0801AA40
    pop {r4, pc}                         @ 0x0801AA42

@ ---- usb_desc_get_interface (stock 0x0801AA44) ----
@ USBD descriptor callback: format 'Device Interface' to UTF-16LE
.global usb_desc_get_interface
.thumb_func
usb_desc_get_interface:
    push {r4, lr}                        @ 0x0801AA44
    movs r2, r1                          @ 0x0801AA46
    ldr.n r4, .L_lit_0801aa8c            @ 0x0801AA48 | SRAM: Temporary UTF-16LE USB string descriptor formatting buffer (0x20003CA8)
    movs r1, r4                          @ 0x0801AA4A
    ldr.n r0, .L_lit_0801aaa0            @ 0x0801AA4C | .rodata -> ro_str_device_interface_0801b248 (0x0801B248)
    bl usb_desc_ascii_to_utf16le         @ 0x0801AA4E | Convert ASCII NUL-terminated string into USB UTF-16LE d
    movs r0, r4                          @ 0x0801AA52
    pop {r4, pc}                         @ 0x0801AA54

@ ---- usb_build_uid_serial_desc (stock 0x0801AA56) ----
@ Read 96-bit AT32F415 UID & build UTF-16LE serial descriptor in RAM_USB_SERIAL_STR_WIDE
.global usb_build_uid_serial_desc
.thumb_func
usb_build_uid_serial_desc:
    push {r3, r4, r5, lr}                @ 0x0801AA56
    ldr.n r0, .L_lit_0801aaa4            @ 0x0801AA58 | HW/Fixed: 96-bit AT32F415 Unique Device ID word 0 (0x1FFFF7E8)
    ldr r0, [r0]                         @ 0x0801AA5A
    ldr.n r1, .L_lit_0801aaa8            @ 0x0801AA5C | HW/Fixed: Unique Device ID +2 (unaligned read) (0x1FFFF7EA)
    ldr r4, [r1]                         @ 0x0801AA5E
    ldr.n r1, .L_lit_0801aaac            @ 0x0801AA60 | HW/Fixed: Unique Device ID word 1 (0x1FFFF7EC)
    ldr r1, [r1]                         @ 0x0801AA62
    adds r0, r1, r0                      @ 0x0801AA64
    cmp r0, #0                           @ 0x0801AA66
    beq.n .L_0801aa80                    @ 0x0801AA68
    ldr.n r5, .L_lit_0801aa98            @ 0x0801AA6A | SRAM: USB Serial Number UTF-16LE string descriptor buffer (0x200003EC)
    movs r2, #8                          @ 0x0801AA6C
    adds r1, r5, #2                      @ 0x0801AA6E
    bl usb_format_uid_hex                @ 0x0801AA70 | Format AT32F415 96-bit UID nibbles into UTF-16LE serial
    movs r2, #4                          @ 0x0801AA74
    adds.w r1, r5, #0x12                 @ 0x0801AA76
    movs r0, r4                          @ 0x0801AA7A
    bl usb_format_uid_hex                @ 0x0801AA7C | Format AT32F415 96-bit UID nibbles into UTF-16LE serial
.L_0801aa80:
    pop {r0, r4, r5, pc}                 @ 0x0801AA80
    .p2alignw 2, 0x0000         @ align pool/data to 4 bytes
.L_lit_0801aa84:
    .word RAM_USB_DEVICE_DESC       @ SRAM: USB Device Descriptor (VID=0x09E8, PID=0x0050, bcdDevice @ +12/+13 = 0x200003E0) (0x200003D4)
.L_lit_0801aa88:
    .word RAM_USB_LANGID_DESC       @ SRAM: USB String 0 LangID Descriptor (0x0409 en-US) (0x200003E8)
.L_lit_0801aa8c:
    .word RAM_USB_STRING_BUF        @ SRAM: Temporary UTF-16LE USB string descriptor formatting buffer (0x20003CA8)
.L_lit_0801aa90:
    .word ro_str_mpk_mini_play_mk3_0801b220  @ .rodata -> ro_str_mpk_mini_play_mk3_0801b220 (0x0801B220)
.L_lit_0801aa94:
    .word ro_str_akai_professional_0801b234  @ .rodata -> ro_str_akai_professional_0801b234 (0x0801B234)
.L_lit_0801aa98:
    .word RAM_USB_SERIAL_STR_WIDE   @ SRAM: USB Serial Number UTF-16LE string descriptor buffer (0x200003EC)
.L_lit_0801aa9c:
    .word ro_str_device_configuration_0801af9c  @ .rodata -> ro_str_device_configuration_0801af9c (0x0801AF9C)
.L_lit_0801aaa0:
    .word ro_str_device_interface_0801b248  @ .rodata -> ro_str_device_interface_0801b248 (0x0801B248)
.L_lit_0801aaa4:
    .word SYSMEM_UID_BASE           @ HW/Fixed: 96-bit AT32F415 Unique Device ID word 0 (0x1FFFF7E8)
.L_lit_0801aaa8:
    .word SYSMEM_UID_W0_HI          @ HW/Fixed: Unique Device ID +2 (unaligned read) (0x1FFFF7EA)
.L_lit_0801aaac:
    .word SYSMEM_UID_W1             @ HW/Fixed: Unique Device ID word 1 (0x1FFFF7EC)

@ ---- usb_format_uid_hex (stock 0x0801AAB0) ----
@ Format AT32F415 96-bit UID nibbles into UTF-16LE serial string
.global usb_format_uid_hex
.thumb_func
usb_format_uid_hex:
    push {r4, r5}                        @ 0x0801AAB0
    movs r3, #0                          @ 0x0801AAB2
    movs r3, #0                          @ 0x0801AAB4
    b.n .L_0801aaee                      @ 0x0801AAB6
.L_0801aab8:
    movs r4, r0                          @ 0x0801AAB8
    lsrs r4, r4, #0x1c                   @ 0x0801AABA
    adds r4, #0x37                       @ 0x0801AABC
    movs r5, r3                          @ 0x0801AABE
    uxtb r5, r5                          @ 0x0801AAC0
    strb.w r4, [r1, r5, lsl #1]          @ 0x0801AAC2
    b.n .L_0801aade                      @ 0x0801AAC6
.L_0801aac8:
    movs r4, r0                          @ 0x0801AAC8
    lsrs r4, r4, #0x1c                   @ 0x0801AACA
    cmp r4, #0xa                         @ 0x0801AACC
    bhs.n .L_0801aab8                    @ 0x0801AACE
    movs r4, r0                          @ 0x0801AAD0
    lsrs r4, r4, #0x1c                   @ 0x0801AAD2
    adds r4, #0x30                       @ 0x0801AAD4
    movs r5, r3                          @ 0x0801AAD6
    uxtb r5, r5                          @ 0x0801AAD8
    strb.w r4, [r1, r5, lsl #1]          @ 0x0801AADA
.L_0801aade:
    lsls r0, r0, #4                      @ 0x0801AADE
    movs r4, #0                          @ 0x0801AAE0
    movs r5, r3                          @ 0x0801AAE2
    uxtb r5, r5                          @ 0x0801AAE4
    add.w r5, r1, r5, lsl #1             @ 0x0801AAE6
    strb r4, [r5, #1]                    @ 0x0801AAEA
    .inst.n 0x1C5B              @ adds r3, r3, #1                  ; 0x0801AAEC
.L_0801aaee:
    movs r4, r3                          @ 0x0801AAEE
    movs r5, r2                          @ 0x0801AAF0
    uxtb r4, r4                          @ 0x0801AAF2
    uxtb r5, r5                          @ 0x0801AAF4
    cmp r4, r5                           @ 0x0801AAF6
    blo.n .L_0801aac8                    @ 0x0801AAF8
    pop {r4, r5}                         @ 0x0801AAFA
    bx lr                                @ 0x0801AAFC
    .p2alignw 2, 0x0000
@ Compact 16x8 battery icon bitmap (20 B); ro_pad_curve_aux_lut follows untouched
.global ro_ui_icon_data
ro_ui_icon_data:
    .byte 0x10, 0x08
    .byte 0x7E, 0x42, 0x5A, 0x5A, 0x42, 0x5A, 0x5A, 0x42
    .byte 0x42, 0x42, 0x42, 0x42, 0x7E, 0x18, 0x18, 0x00
    .byte 0x00, 0x00
@ [v31-audit] ro_pad_curve_aux_lut: NOTE [misnamed]: NOT a velocity curve — actually ro_drum_kit_pad_note_lut[10][16] (160 B: 10 drum kits x 16 pad GM MIDI notes; actively used by mod_v31.c).
.global ro_pad_curve_aux_lut
ro_pad_curve_aux_lut:  @ Pad curve / auxiliary table inside ro_ui_icon_data (0x080138B0)
    .byte 0x24, 0x26, 0x2A, 0x2E, 0x30, 0x2D, 0x33, 0x31, 0x3C, 0x3E, 0x3F, 0x40, 0x3A, 0x4B, 0x38, 0x4D
    .byte 0x24, 0x26, 0x2A, 0x2E, 0x30, 0x2D, 0x3B, 0x31, 0x3C, 0x3E, 0x3F, 0x40, 0x3A, 0x4B, 0x38, 0x4D
    .byte 0x24, 0x26, 0x2A, 0x2E, 0x2F, 0x29, 0x33, 0x31, 0x3C, 0x3E, 0x3F, 0x40, 0x3A, 0x4B, 0x38, 0x4D
    .byte 0x24, 0x26, 0x2A, 0x2E, 0x30, 0x2F, 0x33, 0x34, 0x3C, 0x3E, 0x3F, 0x40, 0x3A, 0x4B, 0x38, 0x4D
    .byte 0x24, 0x26, 0x2A, 0x2E, 0x32, 0x2F, 0x27, 0x31, 0x3C, 0x3E, 0x3F, 0x40, 0x3A, 0x4B, 0x38, 0x46
    .byte 0x24, 0x26, 0x2A, 0x2E, 0x30, 0x2D, 0x33, 0x31, 0x3C, 0x3E, 0x3F, 0x40, 0x3A, 0x4B, 0x38, 0x4D
    .byte 0x24, 0x27, 0x2A, 0x2E, 0x28, 0x26, 0x33, 0x31, 0x3C, 0x3E, 0x3F, 0x40, 0x3A, 0x4B, 0x38, 0x4D
    .byte 0x24, 0x26, 0x3B, 0x39, 0x29, 0x2B, 0x30, 0x32, 0x27, 0x4C, 0x4D, 0x51, 0x3A, 0x53, 0x38, 0x58
    .byte 0x34, 0x35, 0x36, 0x37, 0x3E, 0x43, 0x44, 0x40, 0x4C, 0x4D, 0x4E, 0x54, 0x4F, 0x50, 0x51, 0x53
    .byte 0x24, 0x26, 0x2A, 0x2E, 0x2D, 0x2F, 0x30, 0x2C, 0x3C, 0x3E, 0x3F, 0x40, 0x31, 0x33, 0x27, 0x25

@ --- Inline raw_blob: ro_pad_vel_lut (128 B pad FSR velocity curve) (0x0801ACA4..0x0801AD23) ---
    .p2alignw 2, 0x0000         @ align inline data to 4 bytes
.global ro_pad_vel_lut
ro_pad_vel_lut:
    .byte 0x00, 0x01, 0x01, 0x02, 0x02, 0x03, 0x03, 0x04, 0x04, 0x05, 0x05, 0x06, 0x06, 0x07, 0x07, 0x08
    .byte 0x08, 0x09, 0x09, 0x0A, 0x0A, 0x0B, 0x0B, 0x0C, 0x0C, 0x0D, 0x0D, 0x0E, 0x0E, 0x0F, 0x0F, 0x10
    .byte 0x10, 0x11, 0x11, 0x12, 0x12, 0x13, 0x13, 0x14, 0x14, 0x15, 0x15, 0x16, 0x16, 0x17, 0x17, 0x18
    .byte 0x18, 0x19, 0x19, 0x1A, 0x1A, 0x1B, 0x1B, 0x1C, 0x1C, 0x1D, 0x1D, 0x1E, 0x1E, 0x1F, 0x1F, 0x20
    .byte 0x20, 0x21, 0x21, 0x22, 0x22, 0x23, 0x23, 0x24, 0x24, 0x25, 0x25, 0x26, 0x26, 0x27, 0x27, 0x28
    .byte 0x28, 0x29, 0x29, 0x2A, 0x2A, 0x2C, 0x2E, 0x30, 0x32, 0x34, 0x36, 0x38, 0x3A, 0x3C, 0x3E, 0x40
    .byte 0x41, 0x43, 0x45, 0x47, 0x49, 0x4B, 0x4D, 0x4F, 0x51, 0x53, 0x55, 0x57, 0x59, 0x5B, 0x5D, 0x5F
    .byte 0x61, 0x63, 0x65, 0x67, 0x69, 0x6B, 0x6D, 0x6F, 0x71, 0x73, 0x75, 0x77, 0x79, 0x7B, 0x7D, 0x7F

@ ro_sam_voice_vol_scale_lut (128 B, 0x0801AD24..0x0801ADA3) removed in v00.31 (unused after D-005 Universal Master Volume SysEx)

@ --- Inline raw_blob: ro_sam_voice_vel_floor_lut (128 B Ch1 min vel floor) (0x0801ADA4..0x0801AE23) ---
    .p2alignw 2, 0x0000         @ align inline data to 4 bytes
.global ro_sam_voice_vel_floor_lut
ro_sam_voice_vel_floor_lut:
    .byte 0x10, 0x08, 0x08, 0x40, 0x40, 0x30, 0x10, 0x08, 0x08, 0x08, 0x08, 0x08, 0x10, 0x08, 0x15, 0x08
    .byte 0x08, 0x20, 0x08, 0x08, 0x08, 0x08, 0x08, 0x08, 0x08, 0x08, 0x08, 0x20, 0x08, 0x08, 0x08, 0x08
    .byte 0x08, 0x15, 0x08, 0x08, 0x20, 0x08, 0x08, 0x08, 0x08, 0x08, 0x08, 0x08, 0x08, 0x15, 0x08, 0x08
    .byte 0x08, 0x08, 0x15, 0x30, 0x08, 0x20, 0x40, 0x08, 0x20, 0x08, 0x08, 0x08, 0x08, 0x08, 0x08, 0x20
    .byte 0x08, 0x10, 0x08, 0x08, 0x08, 0x08, 0x08, 0x08, 0x10, 0x08, 0x40, 0x15, 0x15, 0x15, 0x20, 0x20
    .byte 0x15, 0x08, 0x08, 0x15, 0x08, 0x08, 0x15, 0x10, 0x20, 0x20, 0x08, 0x08, 0x20, 0x20, 0x40, 0x40
    .byte 0x15, 0x08, 0x08, 0x15, 0x08, 0x40, 0x08, 0x10, 0x08, 0x08, 0x08, 0x08, 0x15, 0x08, 0x08, 0x08
    .byte 0x08, 0x08, 0x08, 0x08, 0x10, 0x10, 0x15, 0x15, 0x08, 0x40, 0x20, 0x08, 0x08, 0x15, 0x08, 0x08


@ ---- __iar_lz77_init_single3 (stock 0x0801AE24) ----
@ IAR CRT LZ77 decompressor (unpacks 808 B -> 1073 B .data @ 0x20000000)
.global __iar_lz77_init_single3
.thumb_func
__iar_lz77_init_single3:
    push {r4, r5, r6, r7}                @ 0x0801AE24
    mov r2, r0                           @ 0x0801AE26
    ldr r0, [r2]                         @ 0x0801AE28
    ldr r5, [r2, #8]                     @ 0x0801AE2A
    adds r3, r2, r0                      @ 0x0801AE2C
    ldr r0, [r2, #4]                     @ 0x0801AE2E
    add.w r4, r3, r0, lsr #1             @ 0x0801AE30
    lsls r0, r0, #0x1f                   @ 0x0801AE34
    bpl.n .L_0801ae72                    @ 0x0801AE36
    add r5, sb                           @ 0x0801AE38
    b.n .L_0801ae72                      @ 0x0801AE3A
.L_0801ae3c:
    ldrb r7, [r3], #1                    @ 0x0801AE3C
    strb r7, [r5], #1                    @ 0x0801AE40
.L_0801ae44:
    .inst.n 0x1E49              @ subs r1, r1, #1                  ; 0x0801AE44
    bne.n .L_0801ae3c                    @ 0x0801AE46
    cbz r0, .L_0801ae72                  @ 0x0801AE48
    ldrb r1, [r3], #1                    @ 0x0801AE4A
    ubfx r6, r6, #2, #2                  @ 0x0801AE4E
    cmp r6, #3                           @ 0x0801AE52
    it eq                                @ 0x0801AE54
    ldrbeq r6, [r3], #1                  @ 0x0801AE56
    add.w r1, r1, r6, lsl #8             @ 0x0801AE5A
    rsbs r1, r1, #0                      @ 0x0801AE5E
    .inst.n 0x1C80              @ adds r0, r0, #2                  ; 0x0801AE60
    add r1, r5                           @ 0x0801AE62
    beq.n .L_0801ae72                    @ 0x0801AE64
.L_0801ae66:
    ldrb r6, [r1], #1                    @ 0x0801AE66
    strb r6, [r5], #1                    @ 0x0801AE6A
    .inst.n 0x1E40              @ subs r0, r0, #1                  ; 0x0801AE6E
    bne.n .L_0801ae66                    @ 0x0801AE70
.L_0801ae72:
    cmp r3, r4                           @ 0x0801AE72
    beq.n .L_0801ae94                    @ 0x0801AE74
    ldrb r6, [r3], #1                    @ 0x0801AE76
    ands r1, r6, #3                      @ 0x0801AE7A
    itt eq                               @ 0x0801AE7E
    ldrbeq r1, [r3], #1                  @ 0x0801AE80
    .inst.n 0x1CC9              @ addeq r1, r1, #3                 ; 0x0801AE84
    lsrs r0, r6, #4                      @ 0x0801AE86
    cmp r0, #0xf                         @ 0x0801AE88
    bne.n .L_0801ae44                    @ 0x0801AE8A
    ldrb r0, [r3], #1                    @ 0x0801AE8C
    adds r0, #0xf                        @ 0x0801AE90
    b.n .L_0801ae44                      @ 0x0801AE92
.L_0801ae94:
    pop {r4, r5, r6, r7}                 @ 0x0801AE94
    add.w r0, r2, #0xc                   @ 0x0801AE96
    bx lr                                @ 0x0801AE9A

@ ---- __iar_data_init3 (stock 0x0801AE9C) ----
@ IAR CRT region$$Table initializer loop (runs __iar_zero_init3 & __iar_lz77_init_single3)
.global __iar_data_init3
.thumb_func
__iar_data_init3:
    push {r4, lr}                        @ 0x0801AE9C
    ldr.n r1, .L_lit_0801aebc            @ 0x0801AE9E
.L_init3_pc1:
    add r1, pc                           @ 0x0801AEA0
    adds r1, #0x18                       @ 0x0801AEA2
    ldr.n r4, .L_lit_0801aec0            @ 0x0801AEA4
.L_init3_pc2:
    add r4, pc                           @ 0x0801AEA6
    adds r4, #0x16                       @ 0x0801AEA8
    b.n .L_0801aeb6                      @ 0x0801AEAA
.L_0801aeac:
    ldr r2, [r1]                         @ 0x0801AEAC
    adds r0, r1, #4                      @ 0x0801AEAE
    add r1, r2                           @ 0x0801AEB0
    blx r1                               @ 0x0801AEB2
    mov r1, r0                           @ 0x0801AEB4
.L_0801aeb6:
    cmp r1, r4                           @ 0x0801AEB6
    bne.n .L_0801aeac                    @ 0x0801AEB8
    pop {r4, pc}                         @ 0x0801AEBA
    .p2alignw 2, 0x0000         @ align literal pool to 4 bytes
.L_lit_0801aebc:
    .word __iar_region_table_start - (.L_init3_pc1 + 4 + 0x18)  @ 0x08000008 rel
.L_lit_0801aec0:
    .word __iar_region_table_end - (.L_init3_pc2 + 4 + 0x16)    @ 0x08000024 rel
@ --- Inline region_table: IAR region$$Table (BSS zero + LZ77 .data init) (0x0801AEC4..0x0801AEE3) ---
    .p2alignw 2, 0x0000         @ align inline data to 4 bytes
.global __iar_region_table_start
.global __iar_region_table_end
__iar_region_table_start:
    .word __iar_zero_init3 - .       @ +0x00: Thumb BSS zero-initializer rel offset
    .word RAM_BSS_SIZE               @ +0x04: 0x3BE8 bytes (.bss 0x20000434..0x2000401B)
    .word RAM_USBD_UDEV              @ +0x08: 0x20000434 destination
    .word 0                          @ +0x0C: unused
    .word __iar_lz77_init_single3 - . @ +0x10: Thumb LZ77 unpacker rel offset
    .word __iar_lz77_src - .         @ +0x14: rel offset to compressed .data blob
    .word __iar_lz77_len_x2          @ +0x18: packed byte length << 1 (from linker)
    .word RAM_FACTORY_CAL_CONSTS     @ +0x1C: 0x20000000 .data destination
__iar_region_table_end:

@ --- Inline raw_blob: ro_oled_inline_icon (32 B SSD1306 status/battery bitmap) (0x0801AEE4..0x0801AF03) ---
    .p2alignw 2, 0x0000         @ align inline data to 4 bytes
.global ro_oled_inline_icon
ro_oled_inline_icon:
    .byte 0x1B, 0x08, 0x00, 0xFF, 0x81, 0xBD, 0x81, 0x81, 0x81, 0x81, 0x81, 0x81, 0x81, 0x81, 0x81, 0x81
    .byte 0x81, 0x81, 0x81, 0x81, 0x81, 0x81, 0x81, 0x81, 0x81, 0xFF, 0x7E, 0x7E, 0x00, 0x00, 0x00, 0x00

@ [v31-audit] fn_0801af04: IAR CRT __cmain (v00.31 D7: __low_level_init always returned 1; _exit/semihosting unreachable)
.global fn_0801af04
.thumb_func
fn_0801af04:
    bl __iar_data_init3                  @ 0x0801AF0C | IAR CRT region$$Table initializer loop (runs __iar_zero
    movs r0, #0                          @ 0x0801AF14
    b.w main                             @ 0x0801AF1A | Application main(): never returns

@ ---- Reset_Handler (stock 0x0801AF4C) ----
@ Cortex-M4 Reset vector handler: load Initial SP, call SystemInit, branch to __iar_program_start
.global Reset_Handler
.thumb_func
Reset_Handler:
    ldr.n r0, .L_lit_0801af5c            @ 0x0801AF4C | SRAM: Initial MSP top loaded from vector[0] (0x20005020); 0x20005020..0x20007FFF unused (0x20005020)
    msr msp, r0                          @ 0x0801AF4E
    ldr.n r0, .L_lit_0801af60            @ 0x0801AF52 | Thumb fn ptr -> SystemInit (0x08016699)
    blx r0                               @ 0x0801AF54
    ldr.n r0, .L_lit_0801af64            @ 0x0801AF56 | Thumb fn ptr -> __iar_program_start (0x0801AF69)
    bx r0                                @ 0x0801AF58
    .p2alignw 2, 0x0000         @ align pool/data to 4 bytes
.L_lit_0801af5c:
    .word RAM_STACK_TOP             @ SRAM: Initial MSP top loaded from vector[0] (0x20005020); 0x20005020..0x20007FFF unused (0x20005020)
.L_lit_0801af60:
    .word SystemInit                @ Thumb fn ptr -> SystemInit (0x08016699)
.L_lit_0801af64:
    .word __iar_program_start       @ Thumb fn ptr -> __iar_program_start (0x0801AF69)

@ ---- __iar_program_start (stock 0x0801AF68) ----
@ IAR CRT entry: call __iar_data_init3, branch to main()
.global __iar_program_start
.thumb_func
__iar_program_start:
    ldr.n r0, .L_lit_0801af80            @ 0x0801AF68
    mov r1, r0                           @ 0x0801AF6A
    push {r0, r1}                        @ 0x0801AF6C
    mov r0, sp                           @ 0x0801AF6E
    msr psp, r0                          @ 0x0801AF70
    nop.w                                @ 0x0801AF74
    nop.w                                @ 0x0801AF78
    bl fn_0801af04                       @ 0x0801AF7C
    .p2alignw 2, 0x0000         @ align literal pool to 4 bytes
.L_lit_0801af80:
    .word 0xFEF5EDA5                @ 0xFEF5EDA5
