@ =============================================================================
@ 04_oled_ui_and_sam2635.s — OLED UI menus/screens & Dream SAM2635 USART1 MIDI/SysEx driver
@ Stock range: 0x0800FBE0..0x080120FF (9504 bytes)
@ =============================================================================
.syntax unified
.cpu cortex-m4
.thumb
.include "hw_regs.inc"
.include "sram_map.inc"

.section .app_code.04, "ax", %progbits
    .p2align 2

@ [v31-audit] fn_0800fbe0: oled_draw_main_screen (20 B): v31 guard wrapper -> stock_fn_0800fbe0.
.global fn_0800fbe0
.thumb_func
fn_0800fbe0:
    push {r4, lr}
    bl mod_v31_oled_owns_screen
    cmp r0, #0
    beq.n .L_v31_fbe0_stock
    pop {r4, pc}
.L_v31_fbe0_stock:
    pop {r4, lr}
    b.w stock_fn_0800fbe0

@ [v31-audit] stock_fn_0800fbe0: stock_oled_draw_main_screen (388 B): idle screen (Controller preset name + BPM, or dispatch to fn_08010c04 if Internal Sounds ON). Contains dead marquee setup.
.global stock_fn_0800fbe0
.thumb_func
stock_fn_0800fbe0:
    push {r1, r2, r3, r4, r5, lr}        @ 0x0800FBE0
    add r0, sp, #4                       @ 0x0800FBE2
    ldr.w r1, .L_lit_08010308            @ 0x0800FBE4 | .rodata -> ro_str_bpm_ext_0801b98c (0x0801B98C)
    ldrd r2, r3, [r1]                    @ 0x0800FBE8
    strd r2, r3, [r0]                    @ 0x0800FBEC
    ldr.w r0, .L_lit_0801030c            @ 0x0800FBF0 | SRAM: Arp note gate ON/OFF flag (0x20003FD9)
    ldrb r0, [r0]                        @ 0x0800FBF4
    cmp r0, #1                           @ 0x0800FBF6
    beq.w .L_0800fd62                    @ 0x0800FBF8
    ldr.w r0, .L_lit_08010310            @ 0x0800FBFC | SRAM: 1 when Internal Sounds speaker/SAM2635 output is ON (0x20004003)
    ldrb r0, [r0]                        @ 0x0800FC00
    cmp r0, #0                           @ 0x0800FC02
    bne.w .L_0800fd2a                    @ 0x0800FC04
    ldr.w r4, .L_lit_08010314            @ 0x0800FC08 | SRAM: 1 when OLED needs full/section redraw (0x20003FBB)
    ldrb r0, [r4]                        @ 0x0800FC0C
    cmp r0, #1                           @ 0x0800FC0E
    beq.n .L_0800fc16                    @ 0x0800FC10
    bl oled_clear_vram                   @ 0x0800FC12 | Clear 512 B OLED framebuffer (RAM_OLED_VRAM)
.L_0800fc16:
    ldrb r0, [r4]                        @ 0x0800FC16
    cmp r0, #1                           @ 0x0800FC18
    bne.n .L_0800fc2c                    @ 0x0800FC1A
    ldr.w r0, .L_lit_08010318            @ 0x0800FC1C | SRAM: OLED idle/clock indicator flag (0x20003FBF)
    ldrb r0, [r0]                        @ 0x0800FC20
    ldr.w r1, .L_lit_0801031c            @ 0x0800FC22 | SRAM: Active preset modified / Favorites dirty flag (0x20003FFD)
    ldrb r1, [r1]                        @ 0x0800FC26
    cmp r0, r1                           @ 0x0800FC28
    beq.n .L_0800fca8                    @ 0x0800FC2A
.L_0800fc2c:
    movs r0, #0                          @ 0x0800FC2C
    bl fn_08016434                       @ 0x0800FC2E
    ldr.w r5, .L_lit_08010320            @ 0x0800FC32 | SRAM: Active 215-byte AD21 preset RAM mirror (+205=voice, +206=drum_kit) (0x20003740)
    movs r0, #0                          @ 0x0800FC36
    str r0, [sp]                         @ 0x0800FC38
    ldr.w r3, .L_lit_08010324            @ 0x0800FC3A | .rodata -> ro_oled_font_8x8_desc (0x0801B9E4)
    movs r2, r5                          @ 0x0800FC3E
    movs r1, #0                          @ 0x0800FC40
    movs r0, #0                          @ 0x0800FC42
    bl oled_draw_string                  @ 0x0800FC44 | Render NUL-terminated ASCII string on OLED (`r8` = 0x20
    ldr.w r0, .L_lit_08010328            @ 0x0800FC48 | SRAM: Monotonic 50 kHz (20 us) tick counter incremented in SysTick_Handler (0x20003F20)
    ldrd r2, r3, [r0]                    @ 0x0800FC4C
    ldr.w r1, .L_lit_0801032c            @ 0x0800FC50 | SRAM: Timestamp of last parameter change triggering temporary OLED popup (0x20003E58)
    strd r2, r3, [r1]                    @ 0x0800FC54
    movs r1, #1                          @ 0x0800FC58
    ldr.w r2, .L_lit_08010330            @ 0x0800FC5A | SRAM: Active OLED screen/popup mode enum (0x20003FB9)
    strb r1, [r2]                        @ 0x0800FC5E
@ v00.31 (D4): dead OLED marquee setup (RAM_OLED_PARAM_VAL/FAV_PROMPT_TICK_A/B/RAM_OLED_PARAM_ID) removed
.L_0800fca8:
    ldr.w r0, .L_lit_0801031c            @ 0x0800FCA8 | SRAM: Active preset modified / Favorites dirty flag (0x20003FFD)
    ldrb r0, [r0]                        @ 0x0800FCAC
    ldr.w r1, .L_lit_08010318            @ 0x0800FCAE | SRAM: OLED idle/clock indicator flag (0x20003FBF)
    strb r0, [r1]                        @ 0x0800FCB2
    movs r0, #1                          @ 0x0800FCB4
    strb r0, [r4]                        @ 0x0800FCB6
    ldr.w r0, .L_lit_08010904            @ 0x0800FCB8 | SRAM: Live Arp/NR parameters mirror (div @+2, mode @+3, oct @+4, swing @+5, latch @+6, clk @+7) (0x20003DD8)
    ldrh r1, [r0, #0x10]                 @ 0x0800FCBC
    ldrb r0, [r0, #7]                    @ 0x0800FCBE
    cmp r0, #0                           @ 0x0800FCC0
    bne.n .L_0800fd16                    @ 0x0800FCC2
    movs r0, r1                          @ 0x0800FCC4
    uxth r0, r0                          @ 0x0800FCC6
    movs r2, #0x64                       @ 0x0800FCC8
    sdiv r0, r0, r2                      @ 0x0800FCCA
    cmp r0, #0                           @ 0x0800FCCE
    bne.n .L_0800fcda                    @ 0x0800FCD0
    movs r0, #0x20                       @ 0x0800FCD2
    strb.w r0, [sp, #8]                  @ 0x0800FCD4
    b.n .L_0800fcea                      @ 0x0800FCD8
.L_0800fcda:
    movs r0, r1                          @ 0x0800FCDA
    uxth r0, r0                          @ 0x0800FCDC
    movs r2, #0x64                       @ 0x0800FCDE
    sdiv r0, r0, r2                      @ 0x0800FCE0
    adds r0, #0x30                       @ 0x0800FCE4
    strb.w r0, [sp, #8]                  @ 0x0800FCE6
.L_0800fcea:
    movs r0, r1                          @ 0x0800FCEA
    uxth r0, r0                          @ 0x0800FCEC
    movs r2, #0x64                       @ 0x0800FCEE
    sdiv r3, r0, r2                      @ 0x0800FCF0
    mls r0, r2, r3, r0                   @ 0x0800FCF4
    movs r2, #0xa                        @ 0x0800FCF8
    sdiv r0, r0, r2                      @ 0x0800FCFA
    adds r0, #0x30                       @ 0x0800FCFE
    strb.w r0, [sp, #9]                  @ 0x0800FD00
    uxth r1, r1                          @ 0x0800FD04
    movs r0, #0xa                        @ 0x0800FD06
    sdiv r2, r1, r0                      @ 0x0800FD08
    mls r1, r0, r2, r1                   @ 0x0800FD0C
    adds r1, #0x30                       @ 0x0800FD10
    strb.w r1, [sp, #0xa]                @ 0x0800FD12
.L_0800fd16:
    movs r0, #0                          @ 0x0800FD16
    str r0, [sp]                         @ 0x0800FD18
    ldr.w r3, .L_lit_08010324            @ 0x0800FD1A | .rodata -> ro_oled_font_8x8_desc (0x0801B9E4)
    add r2, sp, #4                       @ 0x0800FD1E
    movs r1, #0x10                       @ 0x0800FD20
    movs r0, #0x41                       @ 0x0800FD22
    bl oled_draw_string                  @ 0x0800FD24 | Render NUL-terminated ASCII string on OLED (`r8` = 0x20
    b.n .L_0800fd62                      @ 0x0800FD28
.L_0800fd2a:
    ldr.w r0, .L_lit_08010314            @ 0x0800FD2A | SRAM: 1 when OLED needs full/section redraw (0x20003FBB)
    ldrb r0, [r0]                        @ 0x0800FD2E
    cmp r0, #8                           @ 0x0800FD30
    beq.n .L_0800fd62                    @ 0x0800FD32
    bl oled_clear_vram                   @ 0x0800FD34 | Clear 512 B OLED framebuffer (RAM_OLED_VRAM)
    ldr.w r1, .L_lit_08010908            @ 0x0800FD38 | SRAM: Live edit focus (0=Keys melodic voice, 1=Drums kit) (0x20004004)
    ldrb r0, [r1]                        @ 0x0800FD3C
    cmp r0, #0                           @ 0x0800FD3E
    bne.n .L_0800fd50                    @ 0x0800FD40
    ldr.w r0, .L_lit_0801090c            @ 0x0800FD42 | SRAM: Live SAM2635 Keys GM voice index (0..127) (0x20004005)
    ldrb r1, [r0]                        @ 0x0800FD46
    movs r0, #0                          @ 0x0800FD48
    bl fn_08010c04                       @ 0x0800FD4A
    b.n .L_0800fd62                      @ 0x0800FD4E
.L_0800fd50:
    ldrb r0, [r1]                        @ 0x0800FD50
    cmp r0, #1                           @ 0x0800FD52
    bne.n .L_0800fd62                    @ 0x0800FD54
    ldr.w r0, .L_lit_08010ac8            @ 0x0800FD56 | SRAM: Live SAM2635 Drum kit index (0..9 -> LUT 0x0801B8FC) (0x20004006)
    ldrb r1, [r0]                        @ 0x0800FD5A
    movs r0, #1                          @ 0x0800FD5C
    bl fn_08010c04                       @ 0x0800FD5E
.L_0800fd62:
    pop {r0, r1, r2, r4, r5, pc}         @ 0x0800FD62
@ v00.31 (F-PAD, F5, F7): fn_0800fd64/fd8c/fda6, fn_0800ffbc, fn_0801025c removed
    .p2alignw 2, 0x0000         @ align literal pool to 4 bytes
.L_lit_08010308:
    .word ro_str_bpm_ext_0801b98c   @ .rodata -> ro_str_bpm_ext_0801b98c (0x0801B98C)
.L_lit_0801030c:
    .word RAM_ARP_GATE_ACTIVE       @ SRAM: Arp note gate ON/OFF flag (0x20003FD9)
.L_lit_08010310:
    .word RAM_INTERNAL_SOUNDS_ON    @ SRAM: 1 when Internal Sounds speaker/SAM2635 output is ON (0x20004003)
.L_lit_08010314:
    .word RAM_OLED_DIRTY_FLAG       @ SRAM: 1 when OLED needs full/section redraw (0x20003FBB)
.L_lit_08010318:
    .word RAM_OLED_BOOT_FLAG        @ SRAM: OLED idle/clock indicator flag (0x20003FBF)
.L_lit_0801031c:
    .word RAM_PRESET_DIRTY_OR_INIT  @ SRAM: Active preset modified / Favorites dirty flag (0x20003FFD)
.L_lit_08010320:
    .word RAM_ACTIVE_PRESET         @ SRAM: Active 215-byte AD21 preset RAM mirror (+205=voice, +206=drum_kit) (0x20003740)
.L_lit_08010324:
    .word ro_oled_font_5x8_desc     @ .rodata -> ro_oled_font_5x8_desc (K6 dedup from 8x8)
.L_lit_08010328:
    .word RAM_TICK_20US             @ SRAM: Monotonic 50 kHz (20 us) tick counter incremented in SysTick_Handler (0x20003F20)
.L_lit_0801032c:
    .word RAM_OLED_POPUP_TICK       @ SRAM: Timestamp of last parameter change triggering temporary OLED popup (0x20003E58)
.L_lit_08010330:
    .word RAM_UI_SCREEN_MODE        @ SRAM: Active OLED screen/popup mode enum (0x20003FB9)
@ v00.31 (F1): fn_08010344 (Controller-mode Joystick XY popup) removed
    .p2alignw 2, 0x0000         @ align pool/data to 4 bytes
.L_lit_08010904:
    .word RAM_LIVE_ARP_NR_CFG       @ SRAM: Live Arp/NR parameters mirror (div @+2, mode @+3, oct @+4, swing @+5, latch @+6, clk @+7) (0x20003DD8)
.L_lit_08010908:
    .word RAM_KEYS_DRUMS_MODE       @ SRAM: Live edit focus (0=Keys melodic voice, 1=Drums kit) (0x20004004)
.L_lit_0801090c:
    .word RAM_LIVE_VOICE            @ SRAM: Live SAM2635 Keys GM voice index (0..127) (0x20004005)
@ [v31-audit] fn_08010928: oled_draw_arp_cfg_popup (20 B): v31 guard wrapper -> stock_fn_08010928.
.global fn_08010928
.thumb_func
fn_08010928:
    push {r0, lr}
    bl mod_v31_oled_owns_screen
    cmp r0, #0
    beq.n .L_v31_10928_stock
    pop {r0, pc}
.L_v31_10928_stock:
    pop {r0, lr}
    b.w stock_fn_08010928

@ [v31-audit] stock_fn_08010928: stock_oled_draw_arp_cfg_popup (428 B): ARP config overlay (ARP On/Off, BPM, div, swing%, mode, OCT, LAT); actively used by mod_v31.c.
.global stock_fn_08010928
.thumb_func
stock_fn_08010928:
    push {r4, r5, r6, lr}                @ 0x08010928
    sub sp, #0x28                        @ 0x0801092A
    movs r5, r0                          @ 0x0801092C
    ldr.w r4, .L_lit_08010f1c            @ 0x0801092E | SRAM: 1 when OLED needs full/section redraw (0x20003FBB)
    ldrb r0, [r4]                        @ 0x08010932
    cmp r0, #6                           @ 0x08010934
    beq.n .L_0801093c                    @ 0x08010936
    bl oled_clear_vram                   @ 0x08010938 | Clear 512 B OLED framebuffer (RAM_OLED_VRAM)
.L_0801093c:
    movs r0, #6                          @ 0x0801093C
    strb r0, [r4]                        @ 0x0801093E
    add r0, sp, #0x20                    @ 0x08010940
    ldr.w r1, .L_lit_08011200            @ 0x08010942 | .rodata -> ro_str_arp_off_0801b9ac (0x0801B9AC)
    ldrd r2, r3, [r1]                    @ 0x08010946
    strd r2, r3, [r0]                    @ 0x0801094A
    ldrb r0, [r5]                        @ 0x0801094E
    cmp r0, #1                           @ 0x08010950
    bne.n .L_0801095e                    @ 0x08010952
    add r0, sp, #0x20                    @ 0x08010954
    movs r1, #0x6e                       @ 0x08010956
    strb r1, [r0, #5]                    @ 0x08010958
    movs r1, #0x20                       @ 0x0801095A
    strb r1, [r0, #6]                    @ 0x0801095C
.L_0801095e:
    ldr.w r4, .L_lit_08010f20            @ 0x0801095E | .rodata -> ro_oled_font_8x8_desc (0x0801B9E4)
    movs r0, #0                          @ 0x08010962
    str r0, [sp]                         @ 0x08010964
    movs r3, r4                          @ 0x08010966
    add r2, sp, #0x20                    @ 0x08010968
    movs r1, #0                          @ 0x0801096A
    movs r0, #0                          @ 0x0801096C
    bl oled_draw_string                  @ 0x0801096E | Render NUL-terminated ASCII string on OLED (`r8` = 0x20
    ldr.w r0, .L_lit_08011204            @ 0x08010972 | SRAM: Live Arp/NR parameters mirror (div @+2, mode @+3, oct @+4, swing @+5, latch @+6, clk @+7) (0x20003DD8)
    ldrh r1, [r0, #0x10]                 @ 0x08010976
    add r0, sp, #8                       @ 0x08010978
    ldr.w r2, .L_lit_08011208            @ 0x0801097A | .rodata -> ro_str_bpm_ext_0801b9b4 (0x0801B9B4)
    ldrd r3, r6, [r2]                    @ 0x0801097E
    strd r3, r6, [r0]                    @ 0x08010982
    ldrb r0, [r5, #7]                    @ 0x08010986
    cmp r0, #0                           @ 0x08010988
    bne.n .L_080109dc                    @ 0x0801098A
    movs r0, r1                          @ 0x0801098C
    uxth r0, r0                          @ 0x0801098E
    movs r2, #0x64                       @ 0x08010990
    sdiv r0, r0, r2                      @ 0x08010992
    cmp r0, #0                           @ 0x08010996
    bne.n .L_080109a2                    @ 0x08010998
    movs r0, #0x20                       @ 0x0801099A
    strb.w r0, [sp, #0xc]                @ 0x0801099C
    b.n .L_080109b2                      @ 0x080109A0
.L_080109a2:
    movs r0, r1                          @ 0x080109A2
    uxth r0, r0                          @ 0x080109A4
    movs r2, #0x64                       @ 0x080109A6
    sdiv r0, r0, r2                      @ 0x080109A8
    adds r0, #0x30                       @ 0x080109AC
    strb.w r0, [sp, #0xc]                @ 0x080109AE
.L_080109b2:
    movs r0, r1                          @ 0x080109B2
    uxth r0, r0                          @ 0x080109B4
    movs r2, #0x64                       @ 0x080109B6
    add r3, sp, #8                       @ 0x080109B8
    sdiv r6, r0, r2                      @ 0x080109BA
    mls r0, r2, r6, r0                   @ 0x080109BE
    movs r2, #0xa                        @ 0x080109C2
    sdiv r0, r0, r2                      @ 0x080109C4
    adds r0, #0x30                       @ 0x080109C8
    strb r0, [r3, #5]                    @ 0x080109CA
    uxth r1, r1                          @ 0x080109CC
    movs r0, #0xa                        @ 0x080109CE
    sdiv r2, r1, r0                      @ 0x080109D0
    mls r1, r0, r2, r1                   @ 0x080109D4
    adds r1, #0x30                       @ 0x080109D8
    strb r1, [r3, #6]                    @ 0x080109DA
.L_080109dc:
    movs r0, #0                          @ 0x080109DC
    str r0, [sp]                         @ 0x080109DE
    movs r3, r4                          @ 0x080109E0
    add r2, sp, #8                       @ 0x080109E2
    movs r1, #0                          @ 0x080109E4
    movs r0, #0x41                       @ 0x080109E6
    bl oled_draw_string                  @ 0x080109E8 | Render NUL-terminated ASCII string on OLED (`r8` = 0x20
    movs r0, #0                          @ 0x080109EC
    str r0, [sp]                         @ 0x080109EE
    movs r3, r4                          @ 0x080109F0
    ldr.w r0, .L_lit_0801120c            @ 0x080109F2 | SRAM: String pointer table for Arp/NR divisions ('1/4  '..'1/32T') (0x20000020)
    ldrb r1, [r5, #2]                    @ 0x080109F6
    ldr.w r2, [r0, r1, lsl #2]           @ 0x080109F8
    movs r1, #8                          @ 0x080109FC
    movs r0, #0                          @ 0x080109FE
    bl oled_draw_string                  @ 0x08010A00 | Render NUL-terminated ASCII string on OLED (`r8` = 0x20
    add r0, sp, #4                       @ 0x08010A04
    ldr.w r1, .L_lit_08011210            @ 0x08010A06 | .rodata -> ro_str_50_0801bc08 (0x0801BC08)
    ldr r2, [r1]                         @ 0x08010A0A
    str r2, [r0]                         @ 0x08010A0C
    ldrb r0, [r5, #5]                    @ 0x08010A0E
    adds r0, #0x32                       @ 0x08010A10
    movs r1, #0xa                        @ 0x08010A12
    sdiv r0, r0, r1                      @ 0x08010A14
    adds r0, #0x30                       @ 0x08010A18
    strb.w r0, [sp, #4]                  @ 0x08010A1A
    ldrb r0, [r5, #5]                    @ 0x08010A1E
    adds r0, #0x32                       @ 0x08010A20
    movs r1, #0xa                        @ 0x08010A22
    sdiv r2, r0, r1                      @ 0x08010A24
    mls r0, r1, r2, r0                   @ 0x08010A28
    adds r0, #0x30                       @ 0x08010A2C
    strb.w r0, [sp, #5]                  @ 0x08010A2E
    movs r0, #0                          @ 0x08010A32
    str r0, [sp]                         @ 0x08010A34
    movs r3, r4                          @ 0x08010A36
    add r2, sp, #4                       @ 0x08010A38
    movs r1, #8                          @ 0x08010A3A
    movs r0, #0x40                       @ 0x08010A3C
    bl oled_draw_string                  @ 0x08010A3E | Render NUL-terminated ASCII string on OLED (`r8` = 0x20
    movs r0, #0                          @ 0x08010A42
    str r0, [sp]                         @ 0x08010A44
    movs r3, r4                          @ 0x08010A46
    ldr.w r0, .L_lit_08011214            @ 0x08010A48 | SRAM: String pointer table for Arp modes ('UP '..'RND') (0x20000040)
    ldrb r1, [r5, #3]                    @ 0x08010A4C
    ldr.w r2, [r0, r1, lsl #2]           @ 0x08010A4E
    movs r1, #0x10                       @ 0x08010A52
    movs r0, #0                          @ 0x08010A54
    bl oled_draw_string                  @ 0x08010A56 | Render NUL-terminated ASCII string on OLED (`r8` = 0x20
    add r0, sp, #0x18                    @ 0x08010A5A
    ldr.w r1, .L_lit_08011218            @ 0x08010A5C | .rodata -> ro_str_oct_0_0801b9bc (0x0801B9BC)
    movs r2, #6                          @ 0x08010A60
    bl fn_0801655c                       @ 0x08010A62
    ldrb r0, [r5, #4]                    @ 0x08010A66
    adds r0, #0x31                       @ 0x08010A68
    strb.w r0, [sp, #0x1c]               @ 0x08010A6A
    movs r0, #0                          @ 0x08010A6E
    str r0, [sp]                         @ 0x08010A70
    movs r3, r4                          @ 0x08010A72
    add r2, sp, #0x18                    @ 0x08010A74
    movs r1, #0x10                       @ 0x08010A76
    movs r0, #0x40                       @ 0x08010A78
    bl oled_draw_string                  @ 0x08010A7A | Render NUL-terminated ASCII string on OLED (`r8` = 0x20
    add r0, sp, #0x10                    @ 0x08010A7E
    ldr.w r1, .L_lit_0801121c            @ 0x08010A80 | .rodata -> ro_str_lat_off_0801b9c4 (0x0801B9C4)
    ldrd r2, r3, [r1]                    @ 0x08010A84
    strd r2, r3, [r0]                    @ 0x08010A88
    ldrb r0, [r5, #6]                    @ 0x08010A8C
    cmp r0, #1                           @ 0x08010A8E
    bne.n .L_08010a9c                    @ 0x08010A90
    add r0, sp, #0x10                    @ 0x08010A92
    movs r1, #0x6e                       @ 0x08010A94
    strb r1, [r0, #5]                    @ 0x08010A96
    movs r1, #0x20                       @ 0x08010A98
    strb r1, [r0, #6]                    @ 0x08010A9A
.L_08010a9c:
    movs r0, #0                          @ 0x08010A9C
    str r0, [sp]                         @ 0x08010A9E
    movs r3, r4                          @ 0x08010AA0
    add r2, sp, #0x10                    @ 0x08010AA2
    movs r1, #0x18                       @ 0x08010AA4
    movs r0, #0                          @ 0x08010AA6
    bl oled_draw_string                  @ 0x08010AA8 | Render NUL-terminated ASCII string on OLED (`r8` = 0x20
    ldr.w r0, .L_lit_080111f8            @ 0x08010AAC | SRAM: Monotonic 50 kHz (20 us) tick counter incremented in SysTick_Handler (0x20003F20)
    ldrd r0, r1, [r0]                    @ 0x08010AB0
    ldr.w r2, .L_lit_080111fc            @ 0x08010AB4 | SRAM: Timestamp of last parameter change triggering temporary OLED popup (0x20003E58)
    strd r0, r1, [r2]                    @ 0x08010AB8
    movs r0, #1                          @ 0x08010ABC
    ldr.w r1, .L_lit_0801166c            @ 0x08010ABE | SRAM: Active OLED screen/popup mode enum (0x20003FB9)
    strb r0, [r1]                        @ 0x08010AC2
    add sp, #0x28                        @ 0x08010AC4
    pop {r4, r5, r6, pc}                 @ 0x08010AC6
    .p2alignw 2, 0x0000         @ align literal pool to 4 bytes
.L_lit_08010ac8:
    .word RAM_LIVE_DRUM_KIT         @ SRAM: Live SAM2635 Drum kit index (0..9 -> LUT 0x0801B8FC) (0x20004006)
@ [v31-audit] fn_08010ad4: oled_draw_nr_cfg_popup (304 B): Note Repeat config overlay (BPM, div, swing%); actively used by mod_v31.c.
.global fn_08010ad4
.thumb_func
fn_08010ad4:
    push {r3, r4, r5, lr}                @ 0x08010AD4
    sub sp, #0x10                        @ 0x08010AD6
    movs r5, r0                          @ 0x08010AD8
    ldr.w r4, .L_lit_08010f1c            @ 0x08010ADA | SRAM: 1 when OLED needs full/section redraw (0x20003FBB)
    ldrb r0, [r4]                        @ 0x08010ADE
    cmp r0, #7                           @ 0x08010AE0
    beq.n .L_08010ae8                    @ 0x08010AE2
    bl oled_clear_vram                   @ 0x08010AE4 | Clear 512 B OLED framebuffer (RAM_OLED_VRAM)
.L_08010ae8:
    movs r0, #7                          @ 0x08010AE8
    strb r0, [r4]                        @ 0x08010AEA
    ldr.w r4, .L_lit_08010f20            @ 0x08010AEC | .rodata -> ro_oled_font_8x8_desc (0x0801B9E4)
    movs r0, #0                          @ 0x08010AF0
    str r0, [sp]                         @ 0x08010AF2
    movs r3, r4                          @ 0x08010AF4
    ldr.w r2, .L_lit_08011220            @ 0x08010AF6 | .rodata -> ro_str_note_repeat_0801b5d8 (0x0801B5D8)
    movs r1, #0                          @ 0x08010AFA
    movs r0, #0                          @ 0x08010AFC
    bl oled_draw_string                  @ 0x08010AFE | Render NUL-terminated ASCII string on OLED (`r8` = 0x20
    add r0, sp, #8                       @ 0x08010B02
    ldr.w r1, .L_lit_08011208            @ 0x08010B04 | .rodata -> ro_str_bpm_ext_0801b98c (K6 dedup)
    ldrd r2, r3, [r1]                    @ 0x08010B08
    strd r2, r3, [r0]                    @ 0x08010B0C
    ldr.w r0, .L_lit_08011204            @ 0x08010B10 | SRAM: Live Arp/NR parameters mirror (div @+2, mode @+3, oct @+4, swing @+5, latch @+6, clk @+7) (0x20003DD8)
    ldrh r1, [r0, #0x10]                 @ 0x08010B14
    ldrb r0, [r5, #7]                    @ 0x08010B16
    cmp r0, #0                           @ 0x08010B18
    bne.n .L_08010b6e                    @ 0x08010B1A
    movs r0, r1                          @ 0x08010B1C
    uxth r0, r0                          @ 0x08010B1E
    movs r2, #0x64                       @ 0x08010B20
    sdiv r0, r0, r2                      @ 0x08010B22
    cmp r0, #0                           @ 0x08010B26
    bne.n .L_08010b32                    @ 0x08010B28
    movs r0, #0x20                       @ 0x08010B2A
    strb.w r0, [sp, #0xc]                @ 0x08010B2C
    b.n .L_08010b42                      @ 0x08010B30
.L_08010b32:
    movs r0, r1                          @ 0x08010B32
    uxth r0, r0                          @ 0x08010B34
    movs r2, #0x64                       @ 0x08010B36
    sdiv r0, r0, r2                      @ 0x08010B38
    adds r0, #0x30                       @ 0x08010B3C
    strb.w r0, [sp, #0xc]                @ 0x08010B3E
.L_08010b42:
    movs r0, r1                          @ 0x08010B42
    uxth r0, r0                          @ 0x08010B44
    movs r2, #0x64                       @ 0x08010B46
    sdiv r3, r0, r2                      @ 0x08010B48
    mls r0, r2, r3, r0                   @ 0x08010B4C
    movs r2, #0xa                        @ 0x08010B50
    sdiv r0, r0, r2                      @ 0x08010B52
    adds r0, #0x30                       @ 0x08010B56
    strb.w r0, [sp, #0xd]                @ 0x08010B58
    uxth r1, r1                          @ 0x08010B5C
    movs r0, #0xa                        @ 0x08010B5E
    sdiv r2, r1, r0                      @ 0x08010B60
    mls r1, r0, r2, r1                   @ 0x08010B64
    adds r1, #0x30                       @ 0x08010B68
    strb.w r1, [sp, #0xe]                @ 0x08010B6A
.L_08010b6e:
    movs r0, #0                          @ 0x08010B6E
    str r0, [sp]                         @ 0x08010B70
    movs r3, r4                          @ 0x08010B72
    add r2, sp, #8                       @ 0x08010B74
    movs r1, #8                          @ 0x08010B76
    movs r0, #0x41                       @ 0x08010B78
    bl oled_draw_string                  @ 0x08010B7A | Render NUL-terminated ASCII string on OLED (`r8` = 0x20
    movs r0, #0                          @ 0x08010B7E
    str r0, [sp]                         @ 0x08010B80
    movs r3, r4                          @ 0x08010B82
    ldr.w r0, .L_lit_0801120c            @ 0x08010B84 | SRAM: String pointer table for Arp/NR divisions ('1/4  '..'1/32T') (0x20000020)
    ldrb r1, [r5, #2]                    @ 0x08010B88
    ldr.w r2, [r0, r1, lsl #2]           @ 0x08010B8A
    movs r1, #0x10                       @ 0x08010B8E
    movs r0, #0                          @ 0x08010B90
    bl oled_draw_string                  @ 0x08010B92 | Render NUL-terminated ASCII string on OLED (`r8` = 0x20
    add r0, sp, #4                       @ 0x08010B96
    ldr.w r1, .L_lit_08011210            @ 0x08010B98 | .rodata -> ro_str_50_0801bc08 (K6 dedup)
    ldr r2, [r1]                         @ 0x08010B9C
    str r2, [r0]                         @ 0x08010B9E
    ldrb r0, [r5, #5]                    @ 0x08010BA0
    adds r0, #0x32                       @ 0x08010BA2
    movs r1, #0xa                        @ 0x08010BA4
    sdiv r0, r0, r1                      @ 0x08010BA6
    adds r0, #0x30                       @ 0x08010BAA
    strb.w r0, [sp, #4]                  @ 0x08010BAC
    ldrb r0, [r5, #5]                    @ 0x08010BB0
    adds r0, #0x32                       @ 0x08010BB2
    movs r1, #0xa                        @ 0x08010BB4
    sdiv r2, r0, r1                      @ 0x08010BB6
    mls r0, r1, r2, r0                   @ 0x08010BBA
    adds r0, #0x30                       @ 0x08010BBE
    strb.w r0, [sp, #5]                  @ 0x08010BC0
    movs r0, #0                          @ 0x08010BC4
    str r0, [sp]                         @ 0x08010BC6
    movs r3, r4                          @ 0x08010BC8
    add r2, sp, #4                       @ 0x08010BCA
    movs r1, #0x10                       @ 0x08010BCC
    movs r0, #0x40                       @ 0x08010BCE
    bl oled_draw_string                  @ 0x08010BD0 | Render NUL-terminated ASCII string on OLED (`r8` = 0x20
    ldr.w r0, .L_lit_080111f8            @ 0x08010BD4 | SRAM: Monotonic 50 kHz (20 us) tick counter incremented in SysTick_Handler (0x20003F20)
    ldrd r0, r1, [r0]                    @ 0x08010BD8
    ldr.w r2, .L_lit_080111fc            @ 0x08010BDC | SRAM: Timestamp of last parameter change triggering temporary OLED popup (0x20003E58)
    strd r0, r1, [r2]                    @ 0x08010BE0
    movs r0, #1                          @ 0x08010BE4
    ldr.w r1, .L_lit_080118c0            @ 0x08010BE6 | SRAM: Active OLED screen/popup mode enum (0x20003FB9)
    strb r0, [r1]                        @ 0x08010BEA
    add sp, #0x14                        @ 0x08010BEC
    pop {r4, r5, pc}                     @ 0x08010BEE
@ [v31-audit] fn_08010c04: oled_draw_voice_kit_screen (20 B): v31 guard wrapper -> stock_fn_08010c04.
.global fn_08010c04
.thumb_func
fn_08010c04:
    push {r0, r1, r4, lr}
    bl mod_v31_oled_owns_screen
    cmp r0, #0
    beq.n .L_v31_10c04_stock
    pop {r0, r1, r4, pc}
.L_v31_10c04_stock:
    pop {r0, r1, r4, lr}
    b.w stock_fn_08010c04

@ [v31-audit] stock_fn_08010c04: stock_oled_draw_voice_kit_screen (376 B): Internal Sounds idle screen (Keys/Drums index + GM voice/drum kit name). Contains dead marquee setup.
.global stock_fn_08010c04
.thumb_func
stock_fn_08010c04:
    push {r2, r3, r4, r5, r6, lr}        @ 0x08010C04
    movs r5, r0                          @ 0x08010C06
    movs r4, r1                          @ 0x08010C08
    add r0, sp, #4                       @ 0x08010C0A
    ldr.w r1, .L_lit_080116ec            @ 0x08010C0C | .rodata -> ro_str_000_0801bc10 (0x0801BC10)
    ldr r2, [r1]                         @ 0x08010C10
    str r2, [r0]                         @ 0x08010C12
    ldr.n r6, .L_lit_08010f1c            @ 0x08010C14 | SRAM: 1 when OLED needs full/section redraw (0x20003FBB)
    ldrb r0, [r6]                        @ 0x08010C16
    cmp r0, #8                           @ 0x08010C18
    beq.n .L_08010c20                    @ 0x08010C1A
    bl oled_clear_vram                   @ 0x08010C1C | Clear 512 B OLED framebuffer (RAM_OLED_VRAM)
.L_08010c20:
    movs r0, #8                          @ 0x08010C20
    strb r0, [r6]                        @ 0x08010C22
    movs r0, r5                          @ 0x08010C24
    uxtb r0, r0                          @ 0x08010C26
    cmp r0, #0                           @ 0x08010C28
    bne.n .L_08010c6a                    @ 0x08010C2A
@ v00.31: idle "Keys " top-left label removed (top-left reserved for unified quantize badge)
    movs r0, #0x10                       @ 0x08010C40
    bl fn_08016434                       @ 0x08010C42
    movs r0, #0x18                       @ 0x08010C46
    bl fn_08016434                       @ 0x08010C48
    movs r0, #0                          @ 0x08010C4C
    str r0, [sp]                         @ 0x08010C4E
    ldr.w r3, .L_lit_080116f0            @ 0x08010C50 | .rodata -> ro_oled_font_5x8_desc (K6 dedup)
    ldr.w r0, .L_lit_080116fc            @ 0x08010C54 | SRAM: Pointer table of 128 Roland GS / SAM2635 melodic voice names (0x20000064)
    movs r1, r4                          @ 0x08010C58
    uxtb r1, r1                          @ 0x08010C5A
    ldr.w r2, [r0, r1, lsl #2]           @ 0x08010C5C
    movs r1, #0x10                       @ 0x08010C60
    movs r0, #0                          @ 0x08010C62
    bl oled_draw_string                  @ 0x08010C64 | Render NUL-terminated ASCII string on OLED (`r8` = 0x20
    b.n .L_08010cac                      @ 0x08010C68
.L_08010c6a:
    uxtb r5, r5                          @ 0x08010C6A
    cmp r5, #1                           @ 0x08010C6C
    bne.n .L_08010cac                    @ 0x08010C6E
@ v00.31: idle "Drums" top-left label removed (top-left reserved for unified quantize badge)
    movs r0, #0x10                       @ 0x08010C84
    bl fn_08016434                       @ 0x08010C86
    movs r0, #0x18                       @ 0x08010C8A
    bl fn_08016434                       @ 0x08010C8C
    movs r0, #0                          @ 0x08010C90
    str r0, [sp]                         @ 0x08010C92
    ldr.w r3, .L_lit_080116f0            @ 0x08010C94 | .rodata -> ro_oled_font_5x8_desc (K6 dedup)
    ldr.w r0, .L_lit_08011704            @ 0x08010C98 | SRAM: Pointer table of 10 GM/GS drum kit names ('Std. Set'..'CM-64/32') (0x20000264)
    movs r1, r4                          @ 0x08010C9C
    uxtb r1, r1                          @ 0x08010C9E
    ldr.w r2, [r0, r1, lsl #2]           @ 0x08010CA0
    movs r1, #0x10                       @ 0x08010CA4
    movs r0, #0                          @ 0x08010CA6
    bl oled_draw_string                  @ 0x08010CA8 | Render NUL-terminated ASCII string on OLED (`r8` = 0x20
.L_08010cac:
    ldr.w r5, .L_lit_080111f8            @ 0x08010CB4 | SRAM: Monotonic 50 kHz (20 us) tick counter incremented in SysTick_Handler (0x20003F20)
@ v00.31 (D4): dead OLED marquee setup & strlen into RAM_OLED_PARAM_ID removed
.L_08010d10:
    .inst.n 0x1C64              @ adds r4, r4, #1                  ; 0x08010D10
    movs r0, r4                          @ 0x08010D12
    uxtb r0, r0                          @ 0x08010D14
    movs r1, #0x64                       @ 0x08010D16
    sdiv r0, r0, r1                      @ 0x08010D18
    adds r0, #0x30                       @ 0x08010D1C
    strb.w r0, [sp, #4]                  @ 0x08010D1E
    movs r0, r4                          @ 0x08010D22
    uxtb r0, r0                          @ 0x08010D24
    movs r1, #0x64                       @ 0x08010D26
    sdiv r2, r0, r1                      @ 0x08010D28
    mls r0, r1, r2, r0                   @ 0x08010D2C
    movs r1, #0xa                        @ 0x08010D30
    sdiv r0, r0, r1                      @ 0x08010D32
    adds r0, #0x30                       @ 0x08010D36
    strb.w r0, [sp, #5]                  @ 0x08010D38
    uxtb r4, r4                          @ 0x08010D3C
    movs r0, #0xa                        @ 0x08010D3E
    sdiv r1, r4, r0                      @ 0x08010D40
    mls r4, r0, r1, r4                   @ 0x08010D44
    adds r4, #0x30                       @ 0x08010D48
    strb.w r4, [sp, #6]                  @ 0x08010D4A
    movs r0, #0                          @ 0x08010D4E
    str r0, [sp]                         @ 0x08010D50
    ldr.n r3, .L_lit_08010f20            @ 0x08010D52 | .rodata -> ro_oled_font_8x8_desc (0x0801B9E4)
    add r2, sp, #4                       @ 0x08010D54
    movs r1, #0                          @ 0x08010D56
    movs r0, #0x6E                       @ 0x08010D58 | v00.31: x=110 flush top-right (128 - 18 = 110)
    bl oled_draw_string                  @ 0x08010D5A | Render NUL-terminated ASCII string on OLED (`r8` = 0x20
    ldrd r0, r1, [r5]                    @ 0x08010D5E
    ldr.w r2, .L_lit_080111fc            @ 0x08010D62 | SRAM: Timestamp of last parameter change triggering temporary OLED popup (0x20003E58)
    strd r0, r1, [r2]                    @ 0x08010D66
    movs r0, #1                          @ 0x08010D6A
    ldr.w r1, .L_lit_080118c0            @ 0x08010D6C | SRAM: Active OLED screen/popup mode enum (0x20003FB9)
    strb r0, [r1]                        @ 0x08010D70
    pop {r0, r1, r4, r5, r6, pc}         @ 0x08010D72
@ [v31-audit] fn_08010d7c: oled_draw_fx_knob_popup (20 B): v31 guard wrapper -> stock_fn_08010d7c.
.global fn_08010d7c
.thumb_func
fn_08010d7c:
    push {r0, r1, r2, lr}
    bl mod_v31_oled_owns_screen
    cmp r0, #0
    beq.n .L_v31_10d7c_stock
    pop {r0, r1, r2, pc}
.L_v31_10d7c_stock:
    pop {r0, r1, r2, lr}
    b.w stock_fn_08010d7c

@ [v31-audit] stock_fn_08010d7c: stock_oled_draw_fx_knob_popup (428 B): Internal-Sounds-ON FX knob popup (Filter/Reso/Reverb/Chorus/Atk/Rel/EQ + 64-px bar).
.global stock_fn_08010d7c
.thumb_func
stock_fn_08010d7c:
    push {r1, r2, r3, r4, r5, r6, r7, lr} @ 0x08010D7C
    movs r6, r0                          @ 0x08010D7E
    movs r4, r1                          @ 0x08010D80
    movs r5, r2                          @ 0x08010D82
    add r0, sp, #4                       @ 0x08010D84
    ldr.w r1, .L_lit_080116ec            @ 0x08010D86 | .rodata -> ro_str_000_0801bc10 (K6 dedup)
    ldr r2, [r1]                         @ 0x08010D8A
    str r2, [r0]                         @ 0x08010D8C
    ldr.n r7, .L_lit_08010f1c            @ 0x08010D8E | SRAM: 1 when OLED needs full/section redraw (0x20003FBB)
    ldrb r0, [r7]                        @ 0x08010D90
    cmp r0, #9                           @ 0x08010D92
    bne.n .L_08010da0                    @ 0x08010D94
    ldr.w r0, .L_lit_080118c8            @ 0x08010D96 | SRAM: Boot splash animation / phase counter (0x20003F40)
    ldr r0, [r0]                         @ 0x08010D9A
    cmp r0, r6                           @ 0x08010D9C
    beq.n .L_08010dac                    @ 0x08010D9E
.L_08010da0:
    bl oled_clear_vram                   @ 0x08010DA0 | Clear 512 B OLED framebuffer (RAM_OLED_VRAM)
    movs r0, #0                          @ 0x08010DA4
    ldr.w r1, .L_lit_080118cc            @ 0x08010DA6 | SRAM: OLED Favorites confirmation banner flag (0x20003FC2)
    strb r0, [r1]                        @ 0x08010DAA
.L_08010dac:
    ldr.w r0, .L_lit_080118c8            @ 0x08010DAC | SRAM: Boot splash animation / phase counter (0x20003F40)
    str r6, [r0]                         @ 0x08010DB0
    movs r0, #9                          @ 0x08010DB2
    strb r0, [r7]                        @ 0x08010DB4
    movs r0, #0                          @ 0x08010DB6
    str r0, [sp]                         @ 0x08010DB8
    ldr.w r3, .L_lit_080116f0            @ 0x08010DBA | .rodata -> ro_oled_font_5x8_desc (0x0801B9DC)
    movs r2, r6                          @ 0x08010DBE
    movs r1, #0                          @ 0x08010DC0
    movs r0, #0                          @ 0x08010DC2
    bl oled_draw_string                  @ 0x08010DC4 | Render NUL-terminated ASCII string on OLED (`r8` = 0x20
    movs r0, r4                          @ 0x08010DC8
    uxtb r0, r0                          @ 0x08010DCA
    movs r1, #0x64                       @ 0x08010DCC
    sdiv r0, r0, r1                      @ 0x08010DCE
    adds r0, #0x30                       @ 0x08010DD2
    strb.w r0, [sp, #4]                  @ 0x08010DD4
    movs r0, r4                          @ 0x08010DD8
    uxtb r0, r0                          @ 0x08010DDA
    movs r1, #0x64                       @ 0x08010DDC
    sdiv r2, r0, r1                      @ 0x08010DDE
    mls r0, r1, r2, r0                   @ 0x08010DE2
    movs r1, #0xa                        @ 0x08010DE6
    sdiv r0, r0, r1                      @ 0x08010DE8
    adds r0, #0x30                       @ 0x08010DEC
    strb.w r0, [sp, #5]                  @ 0x08010DEE
    movs r0, r4                          @ 0x08010DF2
    uxtb r0, r0                          @ 0x08010DF4
    movs r1, #0xa                        @ 0x08010DF6
    sdiv r2, r0, r1                      @ 0x08010DF8
    mls r0, r1, r2, r0                   @ 0x08010DFC
    adds r0, #0x30                       @ 0x08010E00
    strb.w r0, [sp, #6]                  @ 0x08010E02
    movs r0, #0                          @ 0x08010E06
    str r0, [sp]                         @ 0x08010E08
    ldr.w r3, .L_lit_080116f0            @ 0x08010E0A | .rodata -> ro_oled_font_5x8_desc (K6 dedup)
    add r2, sp, #4                       @ 0x08010E0E
    movs r1, #0x10                       @ 0x08010E10
    movs r0, #0                          @ 0x08010E12
    bl oled_draw_string                  @ 0x08010E14 | Render NUL-terminated ASCII string on OLED (`r8` = 0x20
    uxtb r5, r5                          @ 0x08010E18
    cmp r5, #1                           @ 0x08010E1A
    bne.n .L_08010e5a                    @ 0x08010E1C
    ldr.w r1, .L_lit_080118cc            @ 0x08010E1E | SRAM: OLED Favorites confirmation banner flag (0x20003FC2)
    ldrb r0, [r1]                        @ 0x08010E22
    cmp r0, #0                           @ 0x08010E24
    bne.n .L_08010ef6                    @ 0x08010E26
    movs r0, #1                          @ 0x08010E28
    strb r0, [r1]                        @ 0x08010E2A
    movs r0, #0x3e                       @ 0x08010E2C
    movs r1, #0                          @ 0x08010E2E
.L_08010e30:
    movs r2, r1                          @ 0x08010E30
    uxtb r2, r2                          @ 0x08010E32
    cmp r2, #0x42                        @ 0x08010E34
    bge.n .L_08010ef6                    @ 0x08010E36
    ldr.w r2, .L_lit_080118d0            @ 0x08010E38 | SRAM: SSD1306 128x32 OLED framebuffer (4 pages x 128 columns, LSB top) (0x20002DC0)
    movs r3, #0                          @ 0x08010E3C
    movs r4, r0                          @ 0x08010E3E
    uxtb r4, r4                          @ 0x08010E40
    add r4, r2                           @ 0x08010E42
    strb.w r3, [r4, #0x100]              @ 0x08010E44
    movs r3, #0                          @ 0x08010E48
    movs r4, r0                          @ 0x08010E4A
    uxtb r4, r4                          @ 0x08010E4C
    add r2, r4                           @ 0x08010E4E
    strb.w r3, [r2, #0x180]              @ 0x08010E50
    .inst.n 0x1C40              @ adds r0, r0, #1                  ; 0x08010E54
    .inst.n 0x1C49              @ adds r1, r1, #1                  ; 0x08010E56
    b.n .L_08010e30                      @ 0x08010E58
.L_08010e5a:
    movs r0, #0                          @ 0x08010E5A
    ldr.w r1, .L_lit_080118cc            @ 0x08010E5C | SRAM: OLED Favorites confirmation banner flag (0x20003FC2)
    strb r0, [r1]                        @ 0x08010E60
    movs r0, r4                          @ 0x08010E62
    uxtb r0, r0                          @ 0x08010E64
    cmp r0, #0x7f                        @ 0x08010E66
    bne.n .L_08010e6e                    @ 0x08010E68
    movs r4, #0x40                       @ 0x08010E6A
    b.n .L_08010e72                      @ 0x08010E6C
.L_08010e6e:
    uxtb r4, r4                          @ 0x08010E6E
    lsrs r4, r4, #1                      @ 0x08010E70
.L_08010e72:
    movs r1, #0x3e                       @ 0x08010E72
    ldr.w r0, .L_lit_080118d0            @ 0x08010E74 | SRAM: SSD1306 128x32 OLED framebuffer (4 pages x 128 columns, LSB top) (0x20002DC0)
    movs r2, #0xfc                       @ 0x08010E78
    movs r3, r1                          @ 0x08010E7A
    uxtb r3, r3                          @ 0x08010E7C
    add r3, r0                           @ 0x08010E7E
    strb.w r2, [r3, #0x100]              @ 0x08010E80
    movs r2, #0x3f                       @ 0x08010E84
    movs r3, r1                          @ 0x08010E86
    uxtb r3, r3                          @ 0x08010E88
    add r3, r0                           @ 0x08010E8A
    strb.w r2, [r3, #0x180]              @ 0x08010E8C
    .inst.n 0x1C49              @ adds r1, r1, #1                  ; 0x08010E90
    movs r2, #0                          @ 0x08010E92
    b.n .L_08010ed8                      @ 0x08010E94
.L_08010e96:
    movs r3, #4                          @ 0x08010E96
    movs r5, r1                          @ 0x08010E98
    uxtb r5, r5                          @ 0x08010E9A
    add r5, r0                           @ 0x08010E9C
    strb.w r3, [r5, #0x100]              @ 0x08010E9E
    movs r3, #0x20                       @ 0x08010EA2
    movs r5, r1                          @ 0x08010EA4
    uxtb r5, r5                          @ 0x08010EA6
    add r5, r0                           @ 0x08010EA8
    strb.w r3, [r5, #0x180]              @ 0x08010EAA
    b.n .L_08010ed4                      @ 0x08010EAE
.L_08010eb0:
    movs r3, r2                          @ 0x08010EB0
    movs r5, r4                          @ 0x08010EB2
    uxtb r3, r3                          @ 0x08010EB4
    uxtb r5, r5                          @ 0x08010EB6
    cmp r3, r5                           @ 0x08010EB8
    bhs.n .L_08010e96                    @ 0x08010EBA
    movs r3, #0xfc                       @ 0x08010EBC
    movs r5, r1                          @ 0x08010EBE
    uxtb r5, r5                          @ 0x08010EC0
    add r5, r0                           @ 0x08010EC2
    strb.w r3, [r5, #0x100]              @ 0x08010EC4
    movs r3, #0x3f                       @ 0x08010EC8
    movs r5, r1                          @ 0x08010ECA
    uxtb r5, r5                          @ 0x08010ECC
    add r5, r0                           @ 0x08010ECE
    strb.w r3, [r5, #0x180]              @ 0x08010ED0
.L_08010ed4:
    .inst.n 0x1C49              @ adds r1, r1, #1                  ; 0x08010ED4
    .inst.n 0x1C52              @ adds r2, r2, #1                  ; 0x08010ED6
.L_08010ed8:
    movs r3, r2                          @ 0x08010ED8
    uxtb r3, r3                          @ 0x08010EDA
    cmp r3, #0x40                        @ 0x08010EDC
    blt.n .L_08010eb0                    @ 0x08010EDE
    movs r2, #0xfc                       @ 0x08010EE0
    movs r3, r1                          @ 0x08010EE2
    uxtb r3, r3                          @ 0x08010EE4
    add r3, r0                           @ 0x08010EE6
    strb.w r2, [r3, #0x100]              @ 0x08010EE8
    movs r2, #0x3f                       @ 0x08010EEC
    uxtb r1, r1                          @ 0x08010EEE
    add r0, r1                           @ 0x08010EF0
    strb.w r2, [r0, #0x180]              @ 0x08010EF2
.L_08010ef6:
    ldr.n r0, .L_lit_080111f8            @ 0x08010EF6 | SRAM: Monotonic 50 kHz (20 us) tick counter incremented in SysTick_Handler (0x20003F20)
    ldrd r0, r1, [r0]                    @ 0x08010EF8
    ldr.n r2, .L_lit_080111fc            @ 0x08010EFC | SRAM: Timestamp of last parameter change triggering temporary OLED popup (0x20003E58)
    strd r0, r1, [r2]                    @ 0x08010EFE
    movs r0, #1                          @ 0x08010F02
    ldr.w r1, .L_lit_0801166c            @ 0x08010F04 | SRAM: Active OLED screen/popup mode enum (0x20003FB9)
    strb r0, [r1]                        @ 0x08010F08
    movs r0, #0                          @ 0x08010F0A
    ldr.w r1, .L_lit_080118d4            @ 0x08010F0C | SRAM: OLED voice/kit label refresh flag (0x20003FC1)
    strb r0, [r1]                        @ 0x08010F10
    pop {r0, r1, r2, r4, r5, r6, r7, pc} @ 0x08010F12
    .p2alignw 2, 0x0000         @ align literal pool to 4 bytes
.L_lit_08010f1c:
    .word RAM_OLED_DIRTY_FLAG       @ SRAM: 1 when OLED needs full/section redraw (0x20003FBB)
.L_lit_08010f20:
    .word ro_oled_font_5x8_desc     @ .rodata -> ro_oled_font_5x8_desc (K6 dedup)
@ v00.31 (F4): fn_08010f28 / stock_fn_08010f28 (Internal-Sounds-ON Joystick popup) removed
    .p2alignw 2, 0x0000         @ align literal pool to 4 bytes
.L_lit_080111f8:
    .word RAM_TICK_20US             @ SRAM: Monotonic 50 kHz (20 us) tick counter incremented in SysTick_Handler (0x20003F20)
.L_lit_080111fc:
    .word RAM_OLED_POPUP_TICK       @ SRAM: Timestamp of last parameter change triggering temporary OLED popup (0x20003E58)
.L_lit_08011200:
    .word ro_str_arp_off_0801b9ac   @ .rodata -> ro_str_arp_off_0801b9ac (0x0801B9AC)
.L_lit_08011204:
    .word RAM_LIVE_ARP_NR_CFG       @ SRAM: Live Arp/NR parameters mirror (div @+2, mode @+3, oct @+4, swing @+5, latch @+6, clk @+7) (0x20003DD8)
.L_lit_08011208:
    .word ro_str_bpm_ext_0801b98c   @ .rodata -> ro_str_bpm_ext_0801b98c (K6 dedup)
.L_lit_0801120c:
    .word RAM_TIME_DIV_STR_PTRS     @ SRAM: String pointer table for Arp/NR divisions ('1/4  '..'1/32T') (0x20000020)
.L_lit_08011210:
    .word ro_str_50_0801bc08        @ .rodata -> ro_str_50_0801bc08 (0x0801BC08)
.L_lit_08011214:
    .word RAM_ARP_MODE_STR_PTRS     @ SRAM: String pointer table for Arp modes ('UP '..'RND') (0x20000040)
.L_lit_08011218:
    .word ro_str_oct_0_0801b9bc     @ .rodata -> ro_str_oct_0_0801b9bc (0x0801B9BC)
.L_lit_0801121c:
    .word ro_str_lat_off_0801b9c4   @ .rodata -> ro_str_lat_off_0801b9c4 (0x0801B9C4)
.L_lit_08011220:
    .word ro_str_note_repeat_0801b5d8  @ .rodata -> ro_str_note_repeat_0801b5d8 (0x0801B5D8)
@ [v31-audit] fn_08011228: oled_popup_service_tick (20 B): v31 guard wrapper -> stock_fn_08011228.
.global fn_08011228
.thumb_func
fn_08011228:
    push {r4, lr}
    bl mod_v31_oled_owns_screen
    cmp r0, #0
    beq.n .L_v31_11228_stock
    pop {r4, pc}
.L_v31_11228_stock:
    pop {r4, lr}
    b.w stock_fn_08011228

@ [v31-audit] stock_fn_08011228: stock_oled_popup_service_tick (176 B): polls fn_0800fd64 and reverts popups to idle screen after 3.0s.
.global stock_fn_08011228
.thumb_func
stock_fn_08011228:
    push {r3, r4, r5, r6, r7, lr}        @ 0x08011228
    @ v00.31 (F-PAD): removed bl fn_0800fd64 (Pad AT OLED popup poll)
    ldr.w r0, .L_lit_08011c08            @ 0x0801122E | SRAM: 1 while NOTE REPEAT button is held (0x20003FB1)
    ldrb r0, [r0]                        @ 0x08011232
    cmp r0, #1                           @ 0x08011234
    beq.n .L_0801124c                    @ 0x08011236
    ldr.w r0, .L_lit_08011c0c            @ 0x08011238 | SRAM: 1 while ARP button is held (0x20003FAE)
    ldrb r0, [r0]                        @ 0x0801123C
    cmp r0, #1                           @ 0x0801123E
    beq.n .L_0801124c                    @ 0x08011240
    ldr.w r0, .L_lit_08011c10            @ 0x08011242 | SRAM: Arp note gate ON/OFF flag (0x20003FD9)
    ldrb r0, [r0]                        @ 0x08011246
    cmp r0, #1                           @ 0x08011248
    bne.n .L_0801124e                    @ 0x0801124A
.L_0801124c:
    b.n .L_0801166a                      @ 0x0801124C
.L_0801124e:
    ldr.w r5, .L_lit_0801166c            @ 0x0801124E | SRAM: Active OLED screen/popup mode enum (0x20003FB9)
    ldrb r0, [r5]                        @ 0x08011252
    cmp r0, #1                           @ 0x08011254
    bne.w .L_0801166a                    @ v00.31: Stock idle Akai screensaver (modes 2 & 3) removed to prevent 16x8 AKAI|s overwrite & save Flash
.L_08011268:
    ldr.w r6, .L_lit_08011c14            @ 0x08011268 | SRAM: Timestamp of last parameter change triggering temporary OLED popup (0x20003E58)
    ldrd r0, r1, [r6]                    @ 0x0801126C
    ldr.w r4, .L_lit_08011c18            @ 0x08011270 | SRAM: Monotonic 50 kHz (20 us) tick counter incremented in SysTick_Handler (0x20003F20)
    ldrd r2, r3, [r4]                    @ 0x08011274
    subs r0, r2, r0                      @ 0x08011278
    sbcs.w r1, r3, r1                    @ 0x0801127A
    ldr.w r2, .L_lit_08011c1c            @ 0x0801127E
    movs r3, #0                          @ 0x08011282
    cmp r1, r3                           @ 0x08011284
    blo.n .L_080112e0                    @ 0x08011286
    bhi.n .L_0801128e                    @ 0x08011288
    cmp r0, r2                           @ 0x0801128A
    blo.n .L_080112e0                    @ 0x0801128C
.L_0801128e:
    ldr.w r0, .L_lit_08011c20            @ 0x0801128E | SRAM: 1 when Internal Sounds speaker/SAM2635 output is ON (0x20004003)
    ldrb r0, [r0]                        @ 0x08011292
    cmp r0, #0                           @ 0x08011294
    bne.n .L_0801129e                    @ 0x08011296
    bl fn_0800fbe0                       @ 0x08011298
    b.n .L_080112d2                      @ 0x0801129C
.L_0801129e:
    ldr.w r0, .L_lit_080118e0            @ 0x0801129E | SRAM: 1 when OLED needs full/section redraw (0x20003FBB)
    ldrb r0, [r0]                        @ 0x080112A2
    cmp r0, #8                           @ 0x080112A4
    beq.n .L_080112d2                    @ 0x080112A6
    ldr.w r1, .L_lit_08011714            @ 0x080112A8 | SRAM: Live edit focus (0=Keys melodic voice, 1=Drums kit) (0x20004004)
    ldrb r0, [r1]                        @ 0x080112AC
    cmp r0, #0                           @ 0x080112AE
    bne.n .L_080112c0                    @ 0x080112B0
    ldr.w r0, .L_lit_08011c24            @ 0x080112B2 | SRAM: Live SAM2635 Keys GM voice index (0..127) (0x20004005)
    ldrb r1, [r0]                        @ 0x080112B6
    movs r0, #0                          @ 0x080112B8
    bl fn_08010c04                       @ 0x080112BA
    b.n .L_080112d2                      @ 0x080112BE
.L_080112c0:
    ldrb r0, [r1]                        @ 0x080112C0
    cmp r0, #1                           @ 0x080112C2
    bne.n .L_080112d2                    @ 0x080112C4
    ldr.w r0, .L_lit_08011c28            @ 0x080112C6 | SRAM: Live SAM2635 Drum kit index (0..9 -> LUT 0x0801B8FC) (0x20004006)
    ldrb r1, [r0]                        @ 0x080112CA
    movs r0, #1                          @ 0x080112CC
    bl fn_08010c04                       @ 0x080112CE
.L_080112d2:
    ldrd r0, r1, [r4]                    @ 0x080112D2
    strd r0, r1, [r6]                    @ 0x080112D6
    movs r0, #2                          @ 0x080112DA
    strb r0, [r5]                        @ 0x080112DC
    b.n .L_0801143c                      @ 0x080112DE
.L_080112e0:
    @ v00.31 (B1 / D-022): Legacy marquee horizontal scroll bypassed (5x8 font fits 128 px stationary)
    @ v00.31: Stock idle Akai screensaver (.L_0801143e / .L_080115e0, modes 2 & 3) removed
.L_0801143c:
.L_0801166a:
    pop {r0, r4, r5, r6, r7, pc}         @ 0x0801166A
    .p2alignw 2, 0x0000         @ align literal pool to 4 bytes
.L_lit_0801166c:
    .word RAM_UI_SCREEN_MODE        @ SRAM: Active OLED screen/popup mode enum (0x20003FB9)
@ [v31-audit] fn_08011670: oled_draw_fav_load_prompt (64 B): draws 'Press a pad / To load Favorite' while holding FAVORITES.
.global fn_08011670
.thumb_func
fn_08011670:
    push {r2, r3, r4, lr}                @ 0x08011670
    movs r0, #0                          @ 0x08011672
    ldr.n r1, .L_lit_080118e0            @ 0x08011674 | SRAM: 1 when OLED needs full/section redraw (0x20003FBB)
    strb r0, [r1]                        @ 0x08011676
    bl oled_clear_vram                   @ 0x08011678 | Clear 512 B OLED framebuffer (RAM_OLED_VRAM)
    ldr.n r4, .L_lit_080116f0            @ 0x0801167C | .rodata -> ro_oled_font_5x8_desc (0x0801B9DC)
    movs r0, #0                          @ 0x0801167E
    str r0, [sp]                         @ 0x08011680
    movs r3, r4                          @ 0x08011682
    ldr.w r2, .L_lit_08011c48            @ 0x08011684 | .rodata -> ro_str_press_a_pad_0801b5e4 (0x0801B5E4)
    movs r1, #0                          @ 0x08011688
    movs r0, #0                          @ 0x0801168A
    bl oled_draw_string                  @ 0x0801168C | Render NUL-terminated ASCII string on OLED (`r8` = 0x20
    movs r0, #0                          @ 0x08011690
    str r0, [sp]                         @ 0x08011692
    movs r3, r4                          @ 0x08011694
    ldr.w r2, .L_lit_08011c4c            @ 0x08011696 | .rodata -> ro_str_to_load_favorite_0801afb4 (0x0801AFB4)
    movs r1, #8                          @ 0x0801169A
    movs r0, #0                          @ 0x0801169C
    bl oled_draw_string                  @ 0x0801169E | Render NUL-terminated ASCII string on OLED (`r8` = 0x20
    movs r0, #0                          @ 0x080116A2
    ldr.n r1, .L_lit_080118c0            @ 0x080116A4 | SRAM: Active OLED screen/popup mode enum (0x20003FB9)
    strb r0, [r1]                        @ 0x080116A6
    pop {r0, r1, r4, pc}                 @ 0x080116A8
@ [v31-audit] fn_080116b0: oled_draw_fav_store_prompt (108 B): draws 'Press a pad / To store Favorite' while holding FAVORITES + INTERNAL SOUNDS.
.global fn_080116b0
.thumb_func
fn_080116b0:
    push {r2, r3, r4, lr}                @ 0x080116B0
    movs r0, #0                          @ 0x080116B2
    ldr.n r1, .L_lit_080118e0            @ 0x080116B4 | SRAM: 1 when OLED needs full/section redraw (0x20003FBB)
    strb r0, [r1]                        @ 0x080116B6
    bl oled_clear_vram                   @ 0x080116B8 | Clear 512 B OLED framebuffer (RAM_OLED_VRAM)
    ldr.n r4, .L_lit_080116f0            @ 0x080116BC | .rodata -> ro_oled_font_5x8_desc (0x0801B9DC)
    movs r0, #0                          @ 0x080116BE
    str r0, [sp]                         @ 0x080116C0
    movs r3, r4                          @ 0x080116C2
    ldr.w r2, .L_lit_08011c48            @ 0x080116C4 | .rodata -> ro_str_press_a_pad_0801b5e4 (0x0801B5E4)
    movs r1, #0                          @ 0x080116C8
    movs r0, #0                          @ 0x080116CA
    bl oled_draw_string                  @ 0x080116CC | Render NUL-terminated ASCII string on OLED (`r8` = 0x20
    movs r0, #0                          @ 0x080116D0
    str r0, [sp]                         @ 0x080116D2
    movs r3, r4                          @ 0x080116D4
    ldr.w r2, .L_lit_08011c50            @ 0x080116D6 | .rodata -> ro_str_to_store_favorite_0801afc8 (0x0801AFC8)
    movs r1, #8                          @ 0x080116DA
    movs r0, #0                          @ 0x080116DC
    bl oled_draw_string                  @ 0x080116DE | Render NUL-terminated ASCII string on OLED (`r8` = 0x20
    movs r0, #0                          @ 0x080116E2
    ldr.n r1, .L_lit_080118c0            @ 0x080116E4 | SRAM: Active OLED screen/popup mode enum (0x20003FB9)
    strb r0, [r1]                        @ 0x080116E6
    pop {r0, r1, r4, pc}                 @ 0x080116E8
    .p2alignw 2, 0x0000         @ align pool/data to 4 bytes
.L_lit_080116ec:
    .word ro_str_000_0801bc10       @ .rodata -> ro_str_000_0801bc10 (0x0801BC10)
.L_lit_080116f0:
    .word ro_oled_font_5x8_desc     @ .rodata -> ro_oled_font_5x8_desc (0x0801B9DC)
.L_lit_080116fc:
    .word RAM_GM_VOICE_STR_PTRS     @ SRAM: Pointer table of 128 Roland GS / SAM2635 melodic voice names (0x20000064)
.L_lit_08011704:
    .word RAM_DRUM_KIT_STR_PTRS     @ SRAM: Pointer table of 10 GM/GS drum kit names ('Std. Set'..'CM-64/32') (0x20000264)
.L_lit_08011714:
    .word RAM_KEYS_DRUMS_MODE       @ SRAM: Live edit focus (0=Keys melodic voice, 1=Drums kit) (0x20004004)
@ [v31-audit] fn_0801171c: oled_low_batt_blink_service (20 B): v31 guard wrapper -> stock_fn_0801171c.
.global fn_0801171c
.thumb_func
fn_0801171c:
    push {r0, r1, r4, lr}
    bl mod_v31_oled_owns_screen
    cmp r0, #0
    beq.n .L_v31_1171c_stock
    pop {r0, r1, r4, pc}
.L_v31_1171c_stock:
    pop {r0, r1, r4, lr}
    b.w stock_fn_0801171c

@ [v31-audit] stock_fn_0801171c: stock_oled_low_batt_blink_service (390 B): blinks 27x8 low-battery icon at top-right (contains ~170 B dead screensaver mode==3 branches).
.global stock_fn_0801171c
.thumb_func
stock_fn_0801171c:
    push {r3, r4, r5, lr}                @ 0x0801171C
    uxtb r0, r0                          @ 0x0801171E
    cmp r0, #1                           @ 0x08011720
    bne.n .L_0801180c                    @ 0x08011722
@ v00.31 (D4): dead screensaver mode==3 branch removed
.L_08011772:
    ldr.w r0, .L_lit_08011c58            @ 0x08011772 | SRAM: Idle Akai logo screensaver activation timer (0x20003E78)
    ldrd r2, r3, [r0]                    @ 0x08011776
    ldr.w r1, .L_lit_08011c18            @ 0x0801177A | SRAM: Monotonic 50 kHz (20 us) tick counter incremented in SysTick_Handler (0x20003F20)
    ldrd r4, r5, [r1]                    @ 0x0801177E
    subs r2, r4, r2                      @ 0x08011782
    sbcs.w r3, r5, r3                    @ 0x08011784
    ldr.w r4, .L_lit_08011c5c            @ 0x08011788
    movs r5, #0                          @ 0x0801178C
    cmp r3, r5                           @ 0x0801178E
    blo.w .L_080118a0                    @ 0x08011790
    bhi.n .L_0801179c                    @ 0x08011794
    cmp r2, r4                           @ 0x08011796
    blo.w .L_080118a0                    @ 0x08011798
.L_0801179c:
    ldrd r2, r3, [r1]                    @ 0x0801179C
    strd r2, r3, [r0]                    @ 0x080117A0
    ldr.n r1, .L_lit_080118d4            @ 0x080117A4 | SRAM: OLED voice/kit label refresh flag (0x20003FC1)
    ldrb r0, [r1]                        @ 0x080117A6
    cmp r0, #0                           @ 0x080117A8
    bne.n .L_080117f2                    @ 0x080117AA
    movs r0, #1                          @ 0x080117AC
    strb r0, [r1]                        @ 0x080117AE
    ldr.w r2, .L_lit_08011c54            @ 0x080117B0 | Inline RO data -> ro_oled_inline_icon (0x0801AEE4)
    ldrb r1, [r2]                        @ 0x080117B4
    rsbs.w r1, r1, #0x80                 @ 0x080117B6
    movs r0, #0                          @ 0x080117BA
    b.n .L_080117d6                      @ 0x080117BC
.L_080117be:
    ldr.n r3, .L_lit_080118d0            @ 0x080117BE | SRAM: SSD1306 128x32 OLED framebuffer (4 pages x 128 columns, LSB top) (0x20002DC0)
    movs r4, r1                          @ 0x080117C0
    uxtb r4, r4                          @ 0x080117C2
    ldrb r3, [r3, r4]                    @ 0x080117C4
    ldr.w r4, .L_lit_08011c60            @ 0x080117C6 | SRAM: Mutable 27x8 OLED status/battery glyph buffer initialized from Flash (identical to ro_oled_inline_icon 0x0801AEE4) (0x20000000)
    movs r5, r0                          @ 0x080117CA
    uxtb r5, r5                          @ 0x080117CC
    add r4, r5                           @ 0x080117CE
    strb r3, [r4, #2]                    @ 0x080117D0
    .inst.n 0x1C49              @ adds r1, r1, #1                  ; 0x080117D2
    .inst.n 0x1C40              @ adds r0, r0, #1                  ; 0x080117D4
.L_080117d6:
    movs r3, r0                          @ 0x080117D6
    ldrb r4, [r2]                        @ 0x080117D8
    uxtb r3, r3                          @ 0x080117DA
    cmp r3, r4                           @ 0x080117DC
    blo.n .L_080117be                    @ 0x080117DE
    movs r3, #0                          @ 0x080117E0
    movs r1, #0                          @ 0x080117E2
    ldrb r0, [r2]                        @ 0x080117E4
    rsbs.w r0, r0, #0x80                 @ 0x080117E6
    uxth r0, r0                          @ 0x080117EA
    bl oled_draw_bitmap                  @ 0x080117EC | Blit raw monochrome bitmap into SSD1306 OLED framebuffe
    b.n .L_080118a0                      @ 0x080117F0
.L_080117f2:
    movs r0, #0                          @ 0x080117F2
    strb r0, [r1]                        @ 0x080117F4
    ldr.w r2, .L_lit_08011c60            @ 0x080117F6 | SRAM: Mutable 27x8 OLED status/battery glyph buffer initialized from Flash (identical to ro_oled_inline_icon 0x0801AEE4) (0x20000000)
    movs r3, #0                          @ 0x080117FA
    movs r1, #0                          @ 0x080117FC
    ldrb r0, [r2]                        @ 0x080117FE
    rsbs.w r0, r0, #0x80                 @ 0x08011800
    uxth r0, r0                          @ 0x08011804
    bl oled_draw_bitmap                  @ 0x08011806 | Blit raw monochrome bitmap into SSD1306 OLED framebuffe
    b.n .L_080118a0                      @ 0x0801180A
.L_0801180c:
    movs r0, #0                          @ 0x0801180C
    movs r1, #0                          @ 0x0801180E
    ldr.w r2, .L_lit_08011c58            @ 0x08011810 | SRAM: Idle Akai logo screensaver activation timer (0x20003E78)
    strd r0, r1, [r2]                    @ 0x08011814
@ v00.31 (D4): dead screensaver mode==3 clear/fill branch removed
.L_08011880:
    ldr.n r0, .L_lit_080118d4            @ 0x08011880 | SRAM: OLED voice/kit label refresh flag (0x20003FC1)
    ldrb r1, [r0]                        @ 0x08011882
    cmp r1, #1                           @ 0x08011884
    bne.n .L_080118a0                    @ 0x08011886
    movs r1, #0                          @ 0x08011888
    strb r1, [r0]                        @ 0x0801188A
    ldr.w r2, .L_lit_08011c60            @ 0x0801188C | SRAM: Mutable 27x8 OLED status/battery glyph buffer initialized from Flash (identical to ro_oled_inline_icon 0x0801AEE4) (0x20000000)
    movs r3, #0                          @ 0x08011890
    movs r1, #0                          @ 0x08011892
    ldrb r0, [r2]                        @ 0x08011894
    rsbs.w r0, r0, #0x80                 @ 0x08011896
    uxth r0, r0                          @ 0x0801189A
    bl oled_draw_bitmap                  @ 0x0801189C | Blit raw monochrome bitmap into SSD1306 OLED framebuffe
.L_080118a0:
    pop {r0, r4, r5, pc}                 @ 0x080118A0
@ [v31-audit] fn_080118a2: oled_draw_crit_batt_icon (178 B): draws centered 16x8 critical-battery shutdown icon (ro_ui_icon_data).
.global fn_080118a2
.thumb_func
fn_080118a2:
    push {r7, lr}                        @ 0x080118A2
    bl oled_clear_vram                   @ 0x080118A4 | Clear 512 B OLED framebuffer (RAM_OLED_VRAM)
    ldr.w r2, .L_lit_08011c64            @ 0x080118A8 | Inline RO data -> ro_ui_icon_data (0x0801AB00)
    movs r3, #0                          @ 0x080118AC
    movs r1, #0                          @ 0x080118AE
    ldrb r0, [r2]                        @ 0x080118B0
    rsbs.w r0, r0, #0x80                 @ 0x080118B2
    asrs r0, r0, #1                      @ 0x080118B6
    uxth r0, r0                          @ 0x080118B8
    bl oled_draw_bitmap                  @ 0x080118BA | Blit raw monochrome bitmap into SSD1306 OLED framebuffe
    pop {r0, pc}                         @ 0x080118BE
    .p2alignw 2, 0x0000         @ align literal pool to 4 bytes
.L_lit_080118c0:
    .word RAM_UI_SCREEN_MODE        @ SRAM: Active OLED screen/popup mode enum (0x20003FB9)
.L_lit_080118c8:
    .word RAM_UI_SPLASH_STEP        @ SRAM: Boot splash animation / phase counter (0x20003F40)
.L_lit_080118cc:
    .word RAM_OLED_FAV_POPUP        @ SRAM: OLED Favorites confirmation banner flag (0x20003FC2)
.L_lit_080118d0:
    .word RAM_OLED_VRAM             @ SRAM: SSD1306 128x32 OLED framebuffer (4 pages x 128 columns, LSB top) (0x20002DC0)
.L_lit_080118d4:
    .word RAM_OLED_VOICE_CHG_FLAG   @ SRAM: OLED voice/kit label refresh flag (0x20003FC1)
.L_lit_080118e0:
    .word RAM_OLED_DIRTY_FLAG       @ SRAM: 1 when OLED needs full/section redraw (0x20003FBB)
@ fn_080118ec (dead 5s calibration OLED screen) removed in v00.31
    .p2alignw 2, 0x0000         @ align pool/data to 4 bytes
.L_lit_08011c08:
    .word RAM_NR_BTN_HELD           @ SRAM: 1 while NOTE REPEAT button is held (0x20003FB1)
.L_lit_08011c0c:
    .word RAM_ARP_BTN_HELD          @ SRAM: 1 while ARP button is held (0x20003FAE)
.L_lit_08011c10:
    .word RAM_ARP_GATE_ACTIVE       @ SRAM: Arp note gate ON/OFF flag (0x20003FD9)
.L_lit_08011c14:
    .word RAM_OLED_POPUP_TICK       @ SRAM: Timestamp of last parameter change triggering temporary OLED popup (0x20003E58)
.L_lit_08011c18:
    .word RAM_TICK_20US             @ SRAM: Monotonic 50 kHz (20 us) tick counter incremented in SysTick_Handler (0x20003F20)
.L_lit_08011c1c:
    .word 0x000249F1                @ 0x000249F1
.L_lit_08011c20:
    .word RAM_INTERNAL_SOUNDS_ON    @ SRAM: 1 when Internal Sounds speaker/SAM2635 output is ON (0x20004003)
.L_lit_08011c24:
    .word RAM_LIVE_VOICE            @ SRAM: Live SAM2635 Keys GM voice index (0..127) (0x20004005)
.L_lit_08011c28:
    .word RAM_LIVE_DRUM_KIT         @ SRAM: Live SAM2635 Drum kit index (0..9 -> LUT 0x0801B8FC) (0x20004006)
.L_lit_08011c48:
    .word ro_str_press_a_pad_0801b5e4  @ .rodata -> ro_str_press_a_pad_0801b5e4 (0x0801B5E4)
.L_lit_08011c4c:
    .word ro_str_to_load_favorite_0801afb4  @ .rodata -> ro_str_to_load_favorite_0801afb4 (0x0801AFB4)
.L_lit_08011c50:
    .word ro_str_to_store_favorite_0801afc8  @ .rodata -> ro_str_to_store_favorite_0801afc8 (0x0801AFC8)
.L_lit_08011c54:
    .word ro_oled_inline_icon       @ Inline RO data -> ro_oled_inline_icon (0x0801AEE4)
.L_lit_08011c58:
    .word RAM_SCREENSAVER_TICK      @ SRAM: Idle Akai logo screensaver activation timer (0x20003E78)
.L_lit_08011c5c:
    .word 0x000186A1                @ 0x000186A1
.L_lit_08011c60:
    .word RAM_FACTORY_CAL_CONSTS    @ SRAM: Mutable 27x8 OLED status/battery glyph buffer initialized from Flash (identical to ro_oled_inline_icon 0x0801AEE4) (0x20000000)
.L_lit_08011c64:
    .word ro_ui_icon_data           @ Inline RO data -> ro_ui_icon_data (0x0801AB00)
@ v00.31 (D4): orphaned calibration-screen .L_lit_08011c68..c7c removed

@ ---- sam_boot_init (stock 0x08011C80) ----
@ Send SAM2635 boot stream: CODEC Port 0x12=0x0079 (0 dB), Univ Vol 127, Ch1/Ch10 CC7=100 (D-026)
.global sam_boot_init
.thumb_func
sam_boot_init:
    push {r7, lr}                        @ 0x08011C80
    movs r0, #0                          @ 0x08011C82
    ldr.w r1, .L_lit_080120a8            @ 0x08011C84 | SRAM: 1 when Internal Sounds speaker/SAM2635 output is ON (0x20004003)
    strb r0, [r1]                        @ 0x08011C88
    bl fn_0800fbe0                       @ 0x08011C8A
    ldr.w r1, .L_lit_080120ac            @ 0x08011C8E | .rodata -> ro_sysex_sam_codec_vol_0db_boot (0x0801B58C)
    movs r0, #0x10                       @ 0x08011C92
    bl sam_uart_enqueue                  @ 0x08011C94 | Push MIDI bytes into RAM_SAM_UART_TX_RING under PRIMASK
    ldr.w r1, .L_lit_080120b0            @ 0x08011C98 | .rodata -> ro_sysex_univ_master_vol_127 (0x0801BBCC)
    movs r0, #8                          @ 0x08011C9C
    bl sam_uart_enqueue                  @ 0x08011C9E | Push MIDI bytes into RAM_SAM_UART_TX_RING under PRIMASK
    movs r2, #100                        @ v00.31 D-026: unified GM/GS CC 7 = 100 on Live Ch 1
    movs r1, #7                          @ 0x08011CA4
    movs r0, #0                          @ 0x08011CA6
    bl sam_send_cc                       @ 0x08011CA8 | Emit 3-byte CC/RPN/NRPN message to SAM2635 USART1
    movs r2, #100                        @ v00.31 D-026: unified GM/GS CC 7 = 100 on Live Ch 10
    movs r1, #7                          @ 0x08011CAE
    movs r0, #9                          @ 0x08011CB0
    bl sam_send_cc                       @ 0x08011CB2 | Emit 3-byte CC/RPN/NRPN message to SAM2635 USART1
    movs r1, #0x20                       @ 0x08011CB6
    movs r0, #3                          @ 0x08011CB8
    bl led_set_brightness                @ 0x08011CBA | Set LED brightness 0..32 (clamps backlit panel LEDs 2..
    movs r1, #0                          @ 0x08011CBE
    movs r0, #4                          @ 0x08011CC0
    bl led_set_brightness                @ 0x08011CC2 | Set LED brightness 0..32 (clamps backlit panel LEDs 2..
    movs r0, #0                          @ 0x08011CC6
    ldr.w r1, .L_lit_080120b4            @ 0x08011CC8 | SRAM: Live edit focus (0=Keys melodic voice, 1=Drums kit) (0x20004004)
    strb r0, [r1]                        @ 0x08011CCC
    pop {r0, pc}                         @ 0x08011CCE

@ ---- sam_set_internal_sounds (stock 0x08011CD0) ----
@ Toggle Internal Sounds: PA15 AMP_MUTE LOW/HIGH, LED 5, emit PCs & sync FX
.global sam_set_internal_sounds
.thumb_func
sam_set_internal_sounds:
    push {r4, lr}                        @ 0x08011CD0
    movs r4, r0                          @ 0x08011CD2
    movs r0, r4                          @ 0x08011CD4
    uxtb r0, r0                          @ 0x08011CD6
    cmp r0, #0                           @ 0x08011CD8
    bne.n .L_08011ce0                    @ 0x08011CDA
    bl fn_0800bcc2                       @ 0x08011CDC
.L_08011ce0:
    ldr.w r0, .L_lit_080120a8            @ 0x08011CE0 | SRAM: 1 when Internal Sounds speaker/SAM2635 output is ON (0x20004003)
    strb r4, [r0]                        @ 0x08011CE4
    uxtb r4, r4                          @ 0x08011CE6
    cmp r4, #1                           @ 0x08011CE8
    bne.n .L_08011d32                    @ 0x08011CEA
    mov.w r1, #0x8000                    @ 0x08011CEC
    ldr.w r0, .L_lit_080120b8            @ 0x08011CF0 | HW/Fixed: GPIOA (PA0..2 ADC muxes, PA3..4 Enc, PA5 Batt, PA6 Sust, PA15 AMP_MUTE) (0x40010800)
    bl fn_0800c448                       @ 0x08011CF4
    movs r1, #0x20                       @ 0x08011CF8
    movs r0, #5                          @ 0x08011CFA
    bl led_set_brightness                @ 0x08011CFC | Set LED brightness 0..32 (clamps backlit panel LEDs 2..
    ldr.w r1, .L_lit_080120b4            @ 0x08011D00 | SRAM: Live edit focus (0=Keys melodic voice, 1=Drums kit) (0x20004004)
    ldrb r0, [r1]                        @ 0x08011D04
    cmp r0, #0                           @ 0x08011D06
    bne.n .L_08011d18                    @ 0x08011D08
    ldr.w r0, .L_lit_080120bc            @ 0x08011D0A | SRAM: Live SAM2635 Keys GM voice index (0..127) (0x20004005)
    ldrb r1, [r0]                        @ 0x08011D0E
    movs r0, #0                          @ 0x08011D10
    bl fn_08010c04                       @ 0x08011D12
    b.n .L_08011d2a                      @ 0x08011D16
.L_08011d18:
    ldrb r0, [r1]                        @ 0x08011D18
    cmp r0, #1                           @ 0x08011D1A
    bne.n .L_08011d2a                    @ 0x08011D1C
    ldr.w r0, .L_lit_080120c0            @ 0x08011D1E | SRAM: Live SAM2635 Drum kit index (0..9 -> LUT 0x0801B8FC) (0x20004006)
    ldrb r1, [r0]                        @ 0x08011D22
    movs r0, #1                          @ 0x08011D24
    bl fn_08010c04                       @ 0x08011D26
.L_08011d2a:
    movs r0, #0                          @ 0x08011D2A
    bl sam_sync_preset_fx                @ 0x08011D2C | Load per-voice 6B default FX from 0x0801A018 (if flag=1
    b.n .L_08011d4a                      @ 0x08011D30
.L_08011d32:
    mov.w r1, #0x8000                    @ 0x08011D32
    ldr.w r0, .L_lit_080120b8            @ 0x08011D36 | HW/Fixed: GPIOA (PA0..2 ADC muxes, PA3..4 Enc, PA5 Batt, PA6 Sust, PA15 AMP_MUTE) (0x40010800)
    bl fn_0800c442                       @ 0x08011D3A
    movs r1, #0                          @ 0x08011D3E
    movs r0, #5                          @ 0x08011D40
    bl led_set_brightness                @ 0x08011D42 | Set LED brightness 0..32 (clamps backlit panel LEDs 2..
    bl fn_0800fbe0                       @ 0x08011D46
.L_08011d4a:
    mov r0, r4                           @ v00.31: notify mod_v31 of Internal Sounds toggle
    bl mod_v31_on_internal_sounds_changed
    pop {r4, pc}                         @ 0x08011D4A

@ ---- sam_select_voice_or_kit (stock 0x08011D4C) ----
@ Send Ch1 B0 00 00 C0 <pc> or Ch10 C9 <lut[kit]> (polls DMA1_Ch4 TC4!) + load FX
.global sam_select_voice_or_kit
.thumb_func
sam_select_voice_or_kit:
    push {r0, r1, r2, r3, r4, lr}        @ 0x08011D4C
    movs r2, r0                          @ 0x08011D4E
    uxtb r2, r2                          @ 0x08011D50
    cmp r2, #0                           @ 0x08011D52
    bne.n .L_08011d7a                    @ 0x08011D54
    ldr.w r0, .L_lit_080120bc            @ 0x08011D56 | SRAM: Live SAM2635 Keys GM voice index (0..127) (0x20004005)
    strb r1, [r0]                        @ 0x08011D5A
    add r1, sp, #4                       @ 0x08011D5C
    ldr.w r2, .L_lit_080120c4            @ 0x08011D5E | .rodata -> ro_midi_sam_pc_tmpl_a (0x0801BBBC)
    ldrd r3, r4, [r2]                    @ 0x08011D62
    strd r3, r4, [r1]                    @ 0x08011D66
    ldrb r0, [r0]                        @ 0x08011D6A
    strb.w r0, [sp, #8]                  @ 0x08011D6C
    add r1, sp, #4                       @ 0x08011D70
    movs r0, #5                          @ 0x08011D72
    bl sam_uart_enqueue                  @ 0x08011D74 | Push MIDI bytes into RAM_SAM_UART_TX_RING under PRIMASK
    b.n .L_08011dae                      @ 0x08011D78
.L_08011d7a:
    uxtb r0, r0                          @ 0x08011D7A
    cmp r0, #1                           @ 0x08011D7C
    bne.n .L_08011dae                    @ 0x08011D7E
    uxtb r1, r1                          @ v00.31: clamp drum kit strictly < 10 to prevent SAM2635 BusFault
    cmp r1, #10
    blo.n .L_v31_kit_ok
    movs r1, #9
.L_v31_kit_ok:
    ldr.n r4, .L_lit_080120c0            @ 0x08011D80 | SRAM: Live SAM2635 Drum kit index (0..9 -> LUT 0x0801B8FC) (0x20004006)
    strb r1, [r4]                        @ 0x08011D82
.L_08011d84:
    mov.w r0, #0x2000                    @ 0x08011D84
    bl fn_08015cc6                       @ 0x08011D88
    cmp r0, #0                           @ 0x08011D8C
    beq.n .L_08011d84                    @ 0x08011D8E
    ldr.n r0, .L_lit_080120c8            @ 0x08011D90 | Inline RO data -> ro_sam_ch10_pc_tmpl_a (0x08015B0E)
    ldrh r0, [r0]                        @ 0x08011D92
    strh.w r0, [sp]                      @ 0x08011D94
    ldr.n r0, .L_lit_080120cc            @ 0x08011D98 | .rodata -> ro_drum_kit_pc_lut (0x0801B8FC)
    ldrb r1, [r4]                        @ 0x08011D9A
    ldrb r0, [r0, r1]                    @ 0x08011D9C
    strb.w r0, [sp, #1]                  @ 0x08011D9E
    mov r1, sp                           @ 0x08011DA2
    movs r0, #2                          @ 0x08011DA4
    bl sam_uart_enqueue                  @ 0x08011DA6 | Push MIDI bytes into RAM_SAM_UART_TX_RING under PRIMASK
    bl fn_080136bc                       @ 0x08011DAA
.L_08011dae:
    movs r0, #1                          @ 0x08011DAE
    bl sam_sync_preset_fx                @ 0x08011DB0 | Load per-voice 6B default FX from 0x0801A018 (if flag=1
    bl sam_uart_dma_pump                 @ 0x08011DB4 | Flush up to 32 B from TX ring to USART1 via DMA1_Channe
    pop {r0, r1, r2, r3, r4, pc}         @ 0x08011DB8

@ ---- sam_browse_voice_or_kit (stock 0x08011DBA) ----
@ Step live Keys voice (0..127) or Drum kit (0..9) from encoder
.global sam_browse_voice_or_kit
.thumb_func
sam_browse_voice_or_kit:
    push {r1, r2, r3, r4, r5, lr}        @ 0x08011DBA
    ldr.n r2, .L_lit_080120b4            @ 0x08011DBC | SRAM: Live edit focus (0=Keys melodic voice, 1=Drums kit) (0x20004004)
    ldrb r1, [r2]                        @ 0x08011DBE
    cmp r1, #0                           @ 0x08011DC0
    bne.n .L_08011e08                    @ 0x08011DC2
    ldr.n r4, .L_lit_080120bc            @ 0x08011DC4 | SRAM: Live SAM2635 Keys GM voice index (0..127) (0x20004005)
    ldrb r1, [r4]                        @ 0x08011DC6
    sxtb r0, r0                          @ 0x08011DC8
    uxtab r0, r0, r1                     @ 0x08011DCA
    movs r1, r0                          @ 0x08011DCE
    sxth r1, r1                          @ 0x08011DD0
    cmp r1, #0x80                        @ 0x08011DD2
    blt.n .L_08011dd8                    @ 0x08011DD4
    subs r0, #0x80                       @ 0x08011DD6
.L_08011dd8:
    movs r1, r0                          @ 0x08011DD8
    sxth r1, r1                          @ 0x08011DDA
    cmp r1, #0                           @ 0x08011DDC
    bpl.n .L_08011de2                    @ 0x08011DDE
    adds r0, #0x80                       @ 0x08011DE0
.L_08011de2:
    strb r0, [r4]                        @ 0x08011DE2
    ldrb r1, [r4]                        @ 0x08011DE4
    movs r0, #0                          @ 0x08011DE6
    bl fn_08010c04                       @ 0x08011DE8
    add r0, sp, #4                       @ 0x08011DEC
    ldr.n r1, .L_lit_080120c4            @ 0x08011DEE | .rodata -> ro_midi_sam_pc_tmpl_a (K6 dedup)
    ldrd r2, r3, [r1]                    @ 0x08011DF0
    strd r2, r3, [r0]                    @ 0x08011DF4
    ldrb r0, [r4]                        @ 0x08011DF8
    strb.w r0, [sp, #8]                  @ 0x08011DFA
    add r1, sp, #4                       @ 0x08011DFE
    movs r0, #5                          @ 0x08011E00
    bl sam_uart_enqueue                  @ 0x08011E02 | Push MIDI bytes into RAM_SAM_UART_TX_RING under PRIMASK
    b.n .L_08011e58                      @ 0x08011E06
.L_08011e08:
    ldrb r1, [r2]                        @ 0x08011E08
    cmp r1, #1                           @ 0x08011E0A
    bne.n .L_08011e58                    @ 0x08011E0C
    ldr.n r4, .L_lit_080120c0            @ 0x08011E0E | SRAM: Live SAM2635 Drum kit index (0..9 -> LUT 0x0801B8FC) (0x20004006)
    ldrb r1, [r4]                        @ 0x08011E10
    sxtb r0, r0                          @ 0x08011E12
    uxtab r5, r0, r1                     @ 0x08011E14
    movs r0, r5                          @ 0x08011E18
    sxth r0, r0                          @ 0x08011E1A
    cmp r0, #0xa                         @ 0x08011E1C
    blt.n .L_08011e22                    @ 0x08011E1E
    subs r5, #0xa                        @ 0x08011E20
.L_08011e22:
    movs r0, r5                          @ 0x08011E22
    sxth r0, r0                          @ 0x08011E24
    cmp r0, #0                           @ 0x08011E26
    bpl.n .L_08011e2c                    @ 0x08011E28
    adds r5, #0xa                        @ 0x08011E2A
.L_08011e2c:
    bl fn_080136fa                       @ 0x08011E2C
    strb r5, [r4]                        @ 0x08011E30
    ldrb r1, [r4]                        @ 0x08011E32
    movs r0, #1                          @ 0x08011E34
    bl fn_08010c04                       @ 0x08011E36
    ldr.n r0, .L_lit_080120c8            @ 0x08011E3A | Inline RO data -> ro_sam_ch10_pc_tmpl_a (K6 dedup)
    ldrh r0, [r0]                        @ 0x08011E3C
    strh.w r0, [sp]                      @ 0x08011E3E
    ldr.n r0, .L_lit_080120cc            @ 0x08011E42 | .rodata -> ro_drum_kit_pc_lut (0x0801B8FC)
    ldrb r1, [r4]                        @ 0x08011E44
    ldrb r0, [r0, r1]                    @ 0x08011E46
    strb.w r0, [sp, #1]                  @ 0x08011E48
    mov r1, sp                           @ 0x08011E4C
    movs r0, #2                          @ 0x08011E4E
    bl sam_uart_enqueue                  @ 0x08011E50 | Push MIDI bytes into RAM_SAM_UART_TX_RING under PRIMASK
    bl fn_080136bc                       @ 0x08011E54
.L_08011e58:
    movs r0, #1                          @ 0x08011E58
    bl sam_sync_preset_fx                @ 0x08011E5A | Load per-voice 6B default FX from 0x0801A018 (if flag=1
    pop {r0, r1, r2, r4, r5, pc}         @ 0x08011E5E

@ ---- sam_send_note_on (stock 0x08011E60) ----
@ Emit NoteOn to SAM2635 USART1 (Ch1 scales velocity via 0x0801ADA4 floor LUT)
.global sam_send_note_on
.thumb_func
sam_send_note_on:
    push {r3, r4, r5, lr}                @ 0x08011E60
    movs r3, r1                          @ 0x08011E62
    sxth r3, r3                          @ 0x08011E64
    cmp r3, #0x80                        @ 0x08011E66
    blt.n .L_08011e6e                    @ 0x08011E68
    movs r1, #0x7f                       @ 0x08011E6A
    b.n .L_08011e78                      @ 0x08011E6C
.L_08011e6e:
    movs r3, r1                          @ 0x08011E6E
    sxth r3, r3                          @ 0x08011E70
    cmp r3, #0                           @ 0x08011E72
    bpl.n .L_08011e78                    @ 0x08011E74
    movs r1, #0                          @ 0x08011E76
.L_08011e78:
    movs r3, r0                          @ 0x08011E78
    uxtb r3, r3                          @ 0x08011E7A
    cmp r3, #0                           @ 0x08011E7C
    bne.n .L_08011e9c                    @ 0x08011E7E
    ldr.n r3, .L_lit_080120bc            @ 0x08011E80 | SRAM: Live SAM2635 Keys GM voice index (0..127) (0x20004005)
    ldr.n r4, .L_lit_080120d8            @ 0x08011E82 | Inline RO data -> ro_sam_voice_vel_floor_lut (0x0801ADA4)
    uxtb r2, r2                          @ 0x08011E84
    ldrb r5, [r3]                        @ 0x08011E86
    ldrb r5, [r4, r5]                    @ 0x08011E88
    rsbs.w r5, r5, #0x7f                 @ 0x08011E8A
    muls r2, r5, r2                      @ 0x08011E8E
    movs r5, #0x7f                       @ 0x08011E90
    sdiv r2, r2, r5                      @ 0x08011E92
    ldrb r3, [r3]                        @ 0x08011E96
    ldrb r3, [r4, r3]                    @ 0x08011E98
    adds r2, r3, r2                      @ 0x08011E9A
.L_08011e9c:
    orrs r0, r0, #0x90                   @ 0x08011E9C
    strb.w r0, [sp]                      @ 0x08011EA0
    strb.w r1, [sp, #1]                  @ 0x08011EA4
    strb.w r2, [sp, #2]                  @ 0x08011EA8
    mov r1, sp                           @ 0x08011EAC
    movs r0, #3                          @ 0x08011EAE
    bl sam_uart_enqueue                  @ 0x08011EB0 | Push MIDI bytes into RAM_SAM_UART_TX_RING under PRIMASK
    pop {r0, r4, r5, pc}                 @ 0x08011EB4

@ ---- sam_send_note_off (stock 0x08011EB6) ----
@ Emit NoteOff to SAM2635 USART1
.global sam_send_note_off
.thumb_func
sam_send_note_off:
    push {r7, lr}                        @ 0x08011EB6
    movs r3, r1                          @ 0x08011EB8
    sxth r3, r3                          @ 0x08011EBA
    cmp r3, #0x80                        @ 0x08011EBC
    blt.n .L_08011ec4                    @ 0x08011EBE
    movs r1, #0x7f                       @ 0x08011EC0
    b.n .L_08011ece                      @ 0x08011EC2
.L_08011ec4:
    movs r3, r1                          @ 0x08011EC4
    sxth r3, r3                          @ 0x08011EC6
    cmp r3, #0                           @ 0x08011EC8
    bpl.n .L_08011ece                    @ 0x08011ECA
    movs r1, #0                          @ 0x08011ECC
.L_08011ece:
    orrs r0, r0, #0x80                   @ 0x08011ECE
    strb.w r0, [sp]                      @ 0x08011ED2
    strb.w r1, [sp, #1]                  @ 0x08011ED6
    strb.w r2, [sp, #2]                  @ 0x08011EDA
    mov r1, sp                           @ 0x08011EDE
    movs r0, #3                          @ 0x08011EE0
    bl sam_uart_enqueue                  @ 0x08011EE2 | Push MIDI bytes into RAM_SAM_UART_TX_RING under PRIMASK
    pop {r0, pc}                         @ 0x08011EE6

@ ---- sam_send_cc (stock 0x08011EE8) ----
@ Emit 3-byte CC/RPN/NRPN message to SAM2635 USART1
.global sam_send_cc
.thumb_func
sam_send_cc:
    push {r7, lr}                        @ 0x08011EE8
    orrs r0, r0, #0xb0                   @ 0x08011EEA
    strb.w r0, [sp]                      @ 0x08011EEE
    strb.w r1, [sp, #1]                  @ 0x08011EF2
    strb.w r2, [sp, #2]                  @ 0x08011EF6
    mov r1, sp                           @ 0x08011EFA
    movs r0, #3                          @ 0x08011EFC
    bl sam_uart_enqueue                  @ 0x08011EFE | Push MIDI bytes into RAM_SAM_UART_TX_RING under PRIMASK
    pop {r0, pc}                         @ 0x08011F02

@ ---- sam_send_pb (stock 0x08011F04) ----
@ Emit 3-byte Pitch Bend to SAM2635 USART1
.global sam_send_pb
.thumb_func
sam_send_pb:
    push {r7, lr}                        @ 0x08011F04
    orrs r0, r0, #0xe0                   @ 0x08011F06
    strb.w r0, [sp]                      @ 0x08011F0A
    ands r0, r1, #0x7f                   @ 0x08011F0E
    strb.w r0, [sp, #1]                  @ 0x08011F12
    uxth r1, r1                          @ 0x08011F16
    asrs r1, r1, #7                      @ 0x08011F18
    ands r1, r1, #0x7f                   @ 0x08011F1A
    strb.w r1, [sp, #2]                  @ 0x08011F1E
    mov r1, sp                           @ 0x08011F22
    movs r0, #3                          @ 0x08011F24
    bl sam_uart_enqueue                  @ 0x08011F26 | Push MIDI bytes into RAM_SAM_UART_TX_RING under PRIMASK
    pop {r0, pc}                         @ 0x08011F2A

@ ---- sam_send_ch_at (stock 0x08011F2C) ----
@ Emit 2-byte Channel Aftertouch to SAM2635 USART1
.global sam_send_ch_at
.thumb_func
sam_send_ch_at:
    push {r7, lr}                        @ 0x08011F2C
    orrs r0, r0, #0xd0                   @ 0x08011F2E
    strb.w r0, [sp]                      @ 0x08011F32
    strb.w r1, [sp, #1]                  @ 0x08011F36
    mov r1, sp                           @ 0x08011F3A
    movs r0, #2                          @ 0x08011F3C
    bl sam_uart_enqueue                  @ 0x08011F3E | Push MIDI bytes into RAM_SAM_UART_TX_RING under PRIMASK
    pop {r0, pc}                         @ 0x08011F42

@ ---- sam_send_poly_at (stock 0x08011F44) ----
@ Emit 3-byte Poly Aftertouch to SAM2635 USART1
.global sam_send_poly_at
.thumb_func
sam_send_poly_at:
    push {r7, lr}                        @ 0x08011F44
    orrs r0, r0, #0xa0                   @ 0x08011F46
    strb.w r0, [sp]                      @ 0x08011F4A
    strb.w r1, [sp, #1]                  @ 0x08011F4E
    strb.w r2, [sp, #2]                  @ 0x08011F52
    mov r1, sp                           @ 0x08011F56
    movs r0, #3                          @ 0x08011F58
    bl sam_uart_enqueue                  @ 0x08011F5A | Push MIDI bytes into RAM_SAM_UART_TX_RING under PRIMASK
    pop {r0, pc}                         @ 0x08011F5E

@ ---- sam_uart_enqueue (stock 0x08011F60) ----
@ Push MIDI bytes into RAM_SAM_UART_TX_RING under PRIMASK critical section
.global sam_uart_enqueue
.thumb_func
sam_uart_enqueue:
    push {r4, r5}                        @ 0x08011F60
    cpsid i                              @ 0x08011F62
    b.n .L_08011f7a                      @ 0x08011F64
.L_08011f66:
    ldr.n r2, .L_lit_080120dc            @ 0x08011F66 | SRAM: USART1 SAM2635 TX ring write index (0x20004007)
    ldrb r3, [r1]                        @ 0x08011F68
    ldr.n r4, .L_lit_080120e0            @ 0x08011F6A | SRAM: SAM2635 USART1 raw MIDI TX ring buffer (0x20002FC0)
    ldrb r5, [r2]                        @ 0x08011F6C
    strb r3, [r4, r5]                    @ 0x08011F6E
    .inst.n 0x1C49              @ adds r1, r1, #1                  ; 0x08011F70
    ldrb r3, [r2]                        @ 0x08011F72
    .inst.n 0x1C5B              @ adds r3, r3, #1                  ; 0x08011F74
    strb r3, [r2]                        @ 0x08011F76
    .inst.n 0x1E40              @ subs r0, r0, #1                  ; 0x08011F78
.L_08011f7a:
    movs r2, r0                          @ 0x08011F7A
    uxtb r2, r2                          @ 0x08011F7C
    cmp r2, #0                           @ 0x08011F7E
    bne.n .L_08011f66                    @ 0x08011F80
    cpsie i                              @ 0x08011F82
    pop {r4, r5}                         @ 0x08011F84
    bx lr                                @ 0x08011F86

@ ---- sam_uart_dma_pump (stock 0x08011F88) ----
@ Flush up to 32 B from TX ring to USART1 via DMA1_Channel4
.global sam_uart_dma_pump
.thumb_func
sam_uart_dma_pump:
    push {r3, r4, r5, lr}                @ 0x08011F88
    mov.w r0, #0x2000                    @ 0x08011F8A
    bl fn_08015cc6                       @ 0x08011F8E
    cmp r0, #0                           @ 0x08011F92
    beq.n .L_08011ff8                    @ 0x08011F94
    movs r4, #0                          @ 0x08011F96
    b.n .L_08011fb0                      @ 0x08011F98
.L_08011f9a:
    ldr.n r1, .L_lit_080120e0            @ 0x08011F9A | SRAM: SAM2635 USART1 raw MIDI TX ring buffer (0x20002FC0)
    ldrb r2, [r0]                        @ 0x08011F9C
    ldrb r1, [r1, r2]                    @ 0x08011F9E
    ldr.n r2, .L_lit_080120e4            @ 0x08011FA0 | SRAM: 32 B USART1 DMA1_Ch4 TX transfer staging chunk (0x20003D58)
    movs r3, r4                          @ 0x08011FA2
    uxtb r3, r3                          @ 0x08011FA4
    strb r1, [r2, r3]                    @ 0x08011FA6
    .inst.n 0x1C64              @ adds r4, r4, #1                  ; 0x08011FA8
    ldrb r1, [r0]                        @ 0x08011FAA
    .inst.n 0x1C49              @ adds r1, r1, #1                  ; 0x08011FAC
    strb r1, [r0]                        @ 0x08011FAE
.L_08011fb0:
    ldr.n r0, .L_lit_080120e8            @ 0x08011FB0 | SRAM: USART1 SAM2635 TX ring read index (0x20004008)
    ldrb r1, [r0]                        @ 0x08011FB2
    ldr.n r2, .L_lit_080120dc            @ 0x08011FB4 | SRAM: USART1 SAM2635 TX ring write index (0x20004007)
    ldrb r2, [r2]                        @ 0x08011FB6
    cmp r1, r2                           @ 0x08011FB8
    beq.n .L_08011fc4                    @ 0x08011FBA
    movs r1, r4                          @ 0x08011FBC
    uxtb r1, r1                          @ 0x08011FBE
    cmp r1, #0x20                        @ 0x08011FC0
    blt.n .L_08011f9a                    @ 0x08011FC2
.L_08011fc4:
    movs r0, r4                          @ 0x08011FC4
    uxtb r0, r0                          @ 0x08011FC6
    cmp r0, #0                           @ 0x08011FC8
    beq.n .L_08011ff8                    @ 0x08011FCA
    mov.w r0, #0x2000                    @ 0x08011FCC
    bl fn_08015ce6                       @ 0x08011FD0
    ldr.n r5, .L_lit_080120ec            @ 0x08011FD4 | HW/Fixed: DMA1 Channel 4 CTRL (SAM2635 USART1 TX) (0x40020044)
    movs r1, #0                          @ 0x08011FD6
    movs r0, r5                          @ 0x08011FD8
    bl dma_channel_enable                @ 0x08011FDA | Enable or disable a DMA channel
    ldr.n r0, .L_lit_080120e4            @ 0x08011FDE | SRAM: 32 B USART1 DMA1_Ch4 TX transfer staging chunk (0x20003D58)
    ldr.n r1, .L_lit_080120f0            @ 0x08011FE0 | HW/Fixed: DMA1 Channel 4 CMADDR (0x40020050)
    str r0, [r1]                         @ 0x08011FE2
    uxtb r4, r4                          @ 0x08011FE4
    movs r1, r4                          @ 0x08011FE6
    uxth r1, r1                          @ 0x08011FE8
    movs r0, r5                          @ 0x08011FEA
    bl fn_08015cc0                       @ 0x08011FEC
    movs r1, #1                          @ 0x08011FF0
    movs r0, r5                          @ 0x08011FF2
    bl dma_channel_enable                @ 0x08011FF4 | Enable or disable a DMA channel
.L_08011ff8:
    pop {r0, r4, r5, pc}                 @ 0x08011FF8

@ ---- sam_set_master_volume (stock 0x08011FFA) ----
@ v00.31: Route VOLUME knob to Universal Master Volume SysEx (D-005)
.global sam_set_master_volume
.thumb_func
sam_set_master_volume:
    b.w mod_v31_set_master_volume

@ sam_snake_init & sam_factory_autotest removed in v00.26
    .p2alignw 2, 0x0000         @ align literal pool to 4 bytes
.L_lit_080120a8:
    .word RAM_INTERNAL_SOUNDS_ON    @ SRAM: 1 when Internal Sounds speaker/SAM2635 output is ON (0x20004003)
.L_lit_080120ac:
    .word ro_sysex_sam_codec_vol_0db_boot  @ .rodata -> ro_sysex_sam_codec_vol_0db_boot (0x0801B58C)
.L_lit_080120b0:
    .word ro_sysex_univ_master_vol_127  @ .rodata -> ro_sysex_univ_master_vol_127 (0x0801BBCC)
.L_lit_080120b4:
    .word RAM_KEYS_DRUMS_MODE       @ SRAM: Live edit focus (0=Keys melodic voice, 1=Drums kit) (0x20004004)
.L_lit_080120b8:
    .word HW_GPIOA_BASE             @ HW/Fixed: GPIOA (PA0..2 ADC muxes, PA3..4 Enc, PA5 Batt, PA6 Sust, PA15 AMP_MUTE) (0x40010800)
.L_lit_080120bc:
    .word RAM_LIVE_VOICE            @ SRAM: Live SAM2635 Keys GM voice index (0..127) (0x20004005)
.L_lit_080120c0:
    .word RAM_LIVE_DRUM_KIT         @ SRAM: Live SAM2635 Drum kit index (0..9 -> LUT 0x0801B8FC) (0x20004006)
.L_lit_080120c4:
    .word ro_midi_sam_pc_tmpl_a     @ .rodata -> ro_midi_sam_pc_tmpl_a (0x0801BBBC)
.L_lit_080120c8:
    .word ro_sam_ch10_pc_tmpl_a     @ Inline RO data -> ro_sam_ch10_pc_tmpl_a (0x08015B0E)
.L_lit_080120cc:
    .word ro_drum_kit_pc_lut        @ .rodata -> ro_drum_kit_pc_lut (0x0801B8FC)
.L_lit_080120d8:
    .word ro_sam_voice_vel_floor_lut  @ Inline RO data -> ro_sam_voice_vel_floor_lut (0x0801ADA4)
.L_lit_080120dc:
    .word RAM_SAM_UART_TX_WR        @ SRAM: USART1 SAM2635 TX ring write index (0x20004007)
.L_lit_080120e0:
    .word RAM_SAM_UART_TX_RING      @ SRAM: SAM2635 USART1 raw MIDI TX ring buffer (0x20002FC0)
.L_lit_080120e4:
    .word RAM_SAM_UART_DMA_BUF      @ SRAM: 32 B USART1 DMA1_Ch4 TX transfer staging chunk (0x20003D58)
.L_lit_080120e8:
    .word RAM_SAM_UART_TX_RD        @ SRAM: USART1 SAM2635 TX ring read index (0x20004008)
.L_lit_080120ec:
    .word HW_DMA1_CH4_CTRL          @ HW/Fixed: DMA1 Channel 4 CTRL (SAM2635 USART1 TX) (0x40020044)
.L_lit_080120f0:
    .word HW_DMA1_CH4_MADDR         @ HW/Fixed: DMA1 Channel 4 CMADDR (0x40020050)
