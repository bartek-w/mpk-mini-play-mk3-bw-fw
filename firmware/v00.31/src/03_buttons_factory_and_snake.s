@ =============================================================================
@ 03_buttons_factory_and_snake.s — Front-panel buttons, Factory Test mode & OLED Snake Easter egg
@ Stock range: 0x0800E0E8..0x0800FBDF (6904 bytes)
@ =============================================================================
.syntax unified
.cpu cortex-m4
.thumb
.include "hw_regs.inc"
.include "sram_map.inc"

.section .app_code.03, "ax", %progbits
    .p2align 2


@ ---- btn_fsm_init (stock 0x0800E0E8) ----
@ Initialize 12 front-panel button debounce state structs
.global btn_fsm_init
.thumb_func
btn_fsm_init:
    movs r0, #0                          @ 0x0800E0E8
    ldr.w r1, .L_lit_0800e490            @ 0x0800E0EA | SRAM: 1 while ARP button is held (0x20003FAE)
    strb r0, [r1]                        @ 0x0800E0EE
    ldr.w r1, .L_lit_0800e494            @ 0x0800E0F2 | SRAM: 1 while FAVORITES button is held (select slot via Pad 1..8) (0x20003FB0)
    strb r0, [r1]                        @ 0x0800E0F6
    @ v00.31 (D3): dead stock held flags (0x20003FB1/FB3/FB4) already zeroed in .bss
    ldr.w r1, .L_lit_0800e4a4            @ 0x0800E112 | SRAM: 1 while FULL LEVEL is held (0x20003FB7)
    strb r0, [r1]                        @ 0x0800E116
    ldr.w r1, .L_lit_0800e4a8            @ 0x0800E11A | SRAM: Active Knob Bank (0 = Bank A, 1 = Bank B) (0x20003FB8)
    strb r0, [r1]                        @ 0x0800E11E
    bx lr                                @ 0x0800E120

@ ---- btn_on_press (stock 0x0800E122) ----
@ v00.31: Wrap button press through mod_v31_on_btn_press
.global btn_on_press
.thumb_func
btn_on_press:
    push {r4, lr}
    mov r4, r0
    bl mod_v31_on_btn_press
    cmp r0, #0
    beq.n .L_v31_btn_press_stock
    pop {r4, pc}
.L_v31_btn_press_stock:
    mov r0, r4
    pop {r4, lr}
    b.w stock_btn_on_press

.global stock_btn_on_press
.thumb_func
stock_btn_on_press:
    push {r4, lr}                        @ 0x0800E122
    movs r4, r0                          @ 0x0800E124
    ldr.w r0, .L_lit_0800e4ac            @ 0x0800E126 | SRAM: Active OLED screen/popup mode enum (0x20003FB9)
    ldrb r1, [r0]                        @ 0x0800E12A
    cmp r1, #3                           @ 0x0800E12C
    beq.n .L_0800e136                    @ 0x0800E12E
    ldrb r0, [r0]                        @ 0x0800E130
    cmp r0, #4                           @ 0x0800E132
    bne.n .L_0800e13a                    @ 0x0800E134
.L_0800e136:
    bl fn_0800fbe0                       @ 0x0800E136
.L_0800e13a:
    uxtb r4, r4                          @ 0x0800E13A
    cmp r4, #0                           @ 0x0800E13C
    beq.n .L_0800e1fe                    @ 0x0800E13E
    cmp r4, #2                           @ 0x0800E144
    beq.n .L_0800e242                    @ 0x0800E146
    cmp r4, #3                           @ 0x0800E148
    beq.n .L_0800e208                    @ 0x0800E14A
    cmp r4, #4                           @ 0x0800E14C
    beq.n .L_0800e282                    @ 0x0800E14E
    cmp r4, #5                           @ 0x0800E152
    beq.n .L_0800e260                    @ 0x0800E154
    cmp r4, #8                           @ 0x0800E158
    beq.n .L_0800e1d6                    @ 0x0800E15A
    cmp r4, #0xd                         @ 0x0800E16C
    beq.n .L_0800e18c                    @ 0x0800E16E
    b.n .L_0800e2a2                      @ 0x0800E170
@ v00.31 (D3): shadowed cases 1 (PADS A/B), 9 (NR), 10 (OCT-), 11 (OCT+), 12 (ARP) removed
.L_0800e18c:
    movs r0, #1                          @ 0x0800E18C
    ldr.w r1, .L_lit_0800e4a8            @ 0x0800E18E | SRAM: Active Knob Bank (0 = Bank A, 1 = Bank B) (0x20003FB8)
    strb r0, [r1]                        @ 0x0800E192
    bl tap_tempo_press                   @ 0x0800E194 | Tap Tempo beat estimator (250..1000 ms across 2..4 taps
    bl mod_v31_on_tap_tempo              @ v00.31: sync tapped BPM & show minimalistic BPM toast
    b.n .L_0800e2a2                      @ 0x0800E198
.L_0800e1d6:
    movs r0, #0                          @ 0x0800E1D6
    ldr.w r1, .L_lit_0800e4a4            @ 0x0800E1D8 | SRAM: 1 while FULL LEVEL is held (0x20003FB7)
    strb r0, [r1]                        @ 0x0800E1DC
    b.n .L_0800e2a2                      @ 0x0800E1DE
.L_0800e1fe:
    bl fn_08014ed0                       @ 0x0800E1FE
    bl fn_08014f7c                       @ 0x0800E202
    b.n .L_0800e2a2                      @ 0x0800E206
.L_0800e208:
    movs r0, #1                          @ 0x0800E208
    ldr.n r1, .L_lit_0800e494            @ 0x0800E20A | SRAM: 1 while FAVORITES button is held (select slot via Pad 1..8) (0x20003FB0)
    strb r0, [r1]                        @ 0x0800E20C
    bl fn_08013778                       @ 0x0800E20E
    movs r1, #0x20                       @ 0x0800E212
    movs r0, #2                          @ 0x0800E214
    bl led_set_brightness                @ 0x0800E216 | Set LED brightness 0..32 (clamps backlit panel LEDs 2..
    movs r1, #0x20                       @ 0x0800E21A
    ldr.n r0, .L_lit_0800e4bc            @ 0x0800E21C | .rodata -> ro_pad_led_lut (0x0801BADC)
    ldr.n r2, .L_lit_0800e4c0            @ 0x0800E21E | SRAM: Active preset modified / Favorites dirty flag (0x20003FFD)
    ldrb r2, [r2]                        @ 0x0800E220
    ldrb r0, [r0, r2]                    @ 0x0800E222
    bl led_set_brightness                @ 0x0800E224 | Set LED brightness 0..32 (clamps backlit panel LEDs 2..
    ldr.n r0, .L_lit_0800e4c4            @ 0x0800E228 | SRAM: 1 while PAD BANK A/B is held (0x20003FB5)
    ldrb r0, [r0]                        @ 0x0800E22A
    cmp r0, #0                           @ 0x0800E22C
    bne.n .L_0800e236                    @ 0x0800E22E
    bl fn_08011670                       @ 0x0800E230
    b.n .L_0800e240                      @ 0x0800E234
.L_0800e236:
    movs r0, #1                          @ 0x0800E236
    ldr.n r1, .L_lit_0800e4c8            @ 0x0800E238 | SRAM: Active Pad Bank (0 = Bank A, 1 = Bank B) (0x20003FB6)
    strb r0, [r1]                        @ 0x0800E23A
    bl fn_080116b0                       @ 0x0800E23C
.L_0800e240:
    b.n .L_0800e2a2                      @ 0x0800E240
.L_0800e242:
    movs r0, #1                          @ 0x0800E242
    ldr.n r1, .L_lit_0800e4c4            @ 0x0800E244 | SRAM: 1 while PAD BANK A/B is held (0x20003FB5)
    strb r0, [r1]                        @ 0x0800E246
    ldr.n r0, .L_lit_0800e4c8            @ 0x0800E248 | SRAM: Active Pad Bank (0 = Bank A, 1 = Bank B) (0x20003FB6)
    movs r1, #0                          @ 0x0800E24A
    strb r1, [r0]                        @ 0x0800E24C
    ldr.n r1, .L_lit_0800e494            @ 0x0800E24E | SRAM: 1 while FAVORITES button is held (select slot via Pad 1..8) (0x20003FB0)
    ldrb r1, [r1]                        @ 0x0800E250
    cmp r1, #1                           @ 0x0800E252
    bne.n .L_0800e25e                    @ 0x0800E254
    movs r1, #1                          @ 0x0800E256
    strb r1, [r0]                        @ 0x0800E258
    bl fn_080116b0                       @ 0x0800E25A
.L_0800e25e:
    b.n .L_0800e2a2                      @ 0x0800E25E
.L_0800e260:
    movs r0, #0                          @ 0x0800E260
    ldr.n r1, .L_lit_0800e4cc            @ 0x0800E262 | SRAM: Live edit focus (0=Keys melodic voice, 1=Drums kit) (0x20004004)
    strb r0, [r1]                        @ 0x0800E264
    movs r1, #0x20                       @ 0x0800E266
    movs r0, #3                          @ 0x0800E268
    bl led_set_brightness                @ 0x0800E26A | Set LED brightness 0..32 (clamps backlit panel LEDs 2..
    movs r1, #0                          @ 0x0800E26E
    movs r0, #4                          @ 0x0800E270
    bl led_set_brightness                @ 0x0800E272 | Set LED brightness 0..32 (clamps backlit panel LEDs 2..
    ldr.n r0, .L_lit_0800e4d0            @ 0x0800E276 | SRAM: Live SAM2635 Keys GM voice index (0..127) (0x20004005)
    ldrb r1, [r0]                        @ 0x0800E278
    movs r0, #0                          @ 0x0800E27A
    bl fn_08010c04                       @ 0x0800E27C
    b.n .L_0800e2a2                      @ 0x0800E280
.L_0800e282:
    movs r0, #1                          @ 0x0800E282
    ldr.n r1, .L_lit_0800e4cc            @ 0x0800E284 | SRAM: Live edit focus (0=Keys melodic voice, 1=Drums kit) (0x20004004)
    strb r0, [r1]                        @ 0x0800E286
    movs r1, #0                          @ 0x0800E288
    movs r0, #3                          @ 0x0800E28A
    bl led_set_brightness                @ 0x0800E28C | Set LED brightness 0..32 (clamps backlit panel LEDs 2..
    movs r1, #0x20                       @ 0x0800E290
    movs r0, #4                          @ 0x0800E292
    bl led_set_brightness                @ 0x0800E294 | Set LED brightness 0..32 (clamps backlit panel LEDs 2..
    ldr.n r0, .L_lit_0800e4d4            @ 0x0800E298 | SRAM: Live SAM2635 Drum kit index (0..9 -> LUT 0x0801B8FC) (0x20004006)
    ldrb r1, [r0]                        @ 0x0800E29A
    movs r0, #1                          @ 0x0800E29C
    bl fn_08010c04                       @ 0x0800E29E
.L_0800e2a2:
    pop {r4, pc}                         @ 0x0800E2A2

@ btn_on_hold_2s and btn_on_long_hold_5s (dead no-ops) removed in v00.31 (D6)

@ ---- btn_on_release (stock 0x0800E324) ----
@ v00.31: Wrap button release through mod_v31_on_btn_release + FAVORITES post-release LED repaint
.global btn_on_release
.thumb_func
btn_on_release:
    push {r4, lr}
    mov r4, r0
    bl mod_v31_on_btn_release
    cmp r0, #0
    bne.n .L_v31_btn_rel_done
    mov r0, r4
    bl stock_btn_on_release
    cmp r4, #3
    bne.n .L_v31_btn_rel_done
    bl mod_v31_on_post_fav_release
.L_v31_btn_rel_done:
    pop {r4, pc}

.global stock_btn_on_release
.thumb_func
stock_btn_on_release:
    push {r4, lr}                        @ 0x0800E324
    uxtb r0, r0                          @ 0x0800E326
    cmp r0, #2                           @ 0x0800E330
    beq.n .L_0800e478                    @ v00.31 (D3): mod_v31_on_btn_release sets RAM_INT_SOUNDS_SUPPRESS=1
    cmp r0, #3                           @ 0x0800E336
    beq.n .L_0800e3d8                    @ 0x0800E338
    cmp r0, #8                           @ 0x0800E346
    beq.n .L_0800e3a6                    @ 0x0800E348
    cmp r0, #0xd                         @ 0x0800E35A
    beq.n .L_0800e38e                    @ 0x0800E35C
    b.n .L_0800e48e                      @ 0x0800E35E
@ v00.31 (D3): shadowed cases 1, 9, 10, 11, 12 and no-op cases 0, 4, 5 removed
.L_0800e38e:
    movs r0, #0                          @ 0x0800E38E
    ldr.n r1, .L_lit_0800e4a8            @ 0x0800E390 | SRAM: Active Knob Bank (0 = Bank A, 1 = Bank B) (0x20003FB8)
    strb r0, [r1]                        @ 0x0800E392
    b.n .L_0800e48e                      @ 0x0800E394
.L_0800e3a6:
    ldr.n r4, .L_lit_0800e4a4            @ 0x0800E3A6 | SRAM: 1 while FULL LEVEL is held (0x20003FB7)
    ldrb r0, [r4]                        @ 0x0800E3A8
    cmp r0, #0                           @ 0x0800E3AA
    bne.n .L_0800e3b2                    @ 0x0800E3AC
    bl fn_0801372c                       @ 0x0800E3AE
.L_0800e3b2:
    movs r0, #0                          @ 0x0800E3B2
    strb r0, [r4]                        @ 0x0800E3B4
    b.n .L_0800e48e                      @ 0x0800E3B6
.L_0800e3d8:
    movs r0, #0                          @ 0x0800E3D8
    ldr.n r1, .L_lit_0800e494            @ 0x0800E3DA | SRAM: 1 while FAVORITES button is held (select slot via Pad 1..8) (0x20003FB0)
    strb r0, [r1]                        @ 0x0800E3DC
    ldr.n r0, .L_lit_0800e4dc            @ 0x0800E3DE | SRAM: 1 when Internal Sounds speaker/SAM2635 output is ON (0x20004003)
    ldrb r0, [r0]                        @ 0x0800E3E0
    cmp r0, #1                           @ 0x0800E3E2
    bne.n .L_0800e414                    @ 0x0800E3E4
    movs r1, #0x20                       @ 0x0800E3E6
    movs r0, #5                          @ 0x0800E3E8
    bl led_set_brightness                @ 0x0800E3EA | Set LED brightness 0..32 (clamps backlit panel LEDs 2..
    ldr.n r1, .L_lit_0800e4cc            @ 0x0800E3EE | SRAM: Live edit focus (0=Keys melodic voice, 1=Drums kit) (0x20004004)
    ldrb r0, [r1]                        @ 0x0800E3F0
    cmp r0, #0                           @ 0x0800E3F2
    bne.n .L_0800e402                    @ 0x0800E3F4
    ldr.n r0, .L_lit_0800e4d0            @ 0x0800E3F6 | SRAM: Live SAM2635 Keys GM voice index (0..127) (0x20004005)
    ldrb r1, [r0]                        @ 0x0800E3F8
    movs r0, #0                          @ 0x0800E3FA
    bl fn_08010c04                       @ 0x0800E3FC
    b.n .L_0800e420                      @ 0x0800E400
.L_0800e402:
    ldrb r0, [r1]                        @ 0x0800E402
    cmp r0, #1                           @ 0x0800E404
    bne.n .L_0800e420                    @ 0x0800E406
    ldr.n r0, .L_lit_0800e4d4            @ 0x0800E408 | SRAM: Live SAM2635 Drum kit index (0..9 -> LUT 0x0801B8FC) (0x20004006)
    ldrb r1, [r0]                        @ 0x0800E40A
    movs r0, #1                          @ 0x0800E40C
    bl fn_08010c04                       @ 0x0800E40E
    b.n .L_0800e420                      @ 0x0800E412
.L_0800e414:
    movs r1, #0                          @ 0x0800E414
    movs r0, #5                          @ 0x0800E416
    bl led_set_brightness                @ 0x0800E418 | Set LED brightness 0..32 (clamps backlit panel LEDs 2..
    bl fn_0800fbe0                       @ 0x0800E41C
.L_0800e420:
    movs r1, #0                          @ 0x0800E420
    movs r0, #2                          @ 0x0800E422
    bl led_set_brightness                @ 0x0800E424 | Set LED brightness 0..32 (clamps backlit panel LEDs 2..
    movs r4, #0                          @ 0x0800E428
    b.n .L_0800e43c                      @ 0x0800E42A
.L_0800e42c:
    movs r1, #0                          @ 0x0800E42C
    ldr.n r0, .L_lit_0800e4bc            @ 0x0800E42E | .rodata -> ro_pad_led_lut (0x0801BADC)
    movs r2, r4                          @ 0x0800E430
    uxtb r2, r2                          @ 0x0800E432
    ldrb r0, [r0, r2]                    @ 0x0800E434
    bl fn_0800e09e                       @ 0x0800E436
    .inst.n 0x1C64              @ adds r4, r4, #1                  ; 0x0800E43A
.L_0800e43c:
    movs r0, r4                          @ 0x0800E43C
    uxtb r0, r0                          @ 0x0800E43E
    cmp r0, #8                           @ 0x0800E440
    blt.n .L_0800e42c                    @ 0x0800E442
    b.n .L_0800e48e                      @ 0x0800E444
@ v00.31 (D3): unreachable stock case 2 (INTERNAL SOUNDS) toggle body removed (RAM_INT_SOUNDS_SUPPRESS always 1)
.L_0800e478:
    ldr.n r0, .L_lit_0800e494            @ 0x0800E478 | SRAM: 1 while FAVORITES button is held (select slot via Pad 1..8) (0x20003FB0)
    ldrb r0, [r0]                        @ 0x0800E47A
    cmp r0, #1                           @ 0x0800E47C
    bne.n .L_0800e484                    @ 0x0800E47E
    bl fn_080116b0                       @ 0x0800E480
.L_0800e484:
    movs r0, #0                          @ 0x0800E484
    ldr.n r1, .L_lit_0800e4c4            @ 0x0800E486 | SRAM: 1 while PAD BANK A/B is held (0x20003FB5)
    strb r0, [r1]                        @ 0x0800E488
.L_0800e48e:
    pop {r4, pc}                         @ 0x0800E48E
    .p2alignw 2, 0x0000         @ align literal pool to 4 bytes
.L_lit_0800e490:
    .word RAM_ARP_BTN_HELD          @ SRAM: 1 while ARP button is held (0x20003FAE)
.L_lit_0800e494:
    .word RAM_FAV_BTN_HELD          @ SRAM: 1 while FAVORITES button is held (select slot via Pad 1..8) (0x20003FB0)
.L_lit_0800e4a4:
    .word RAM_FULL_LEVEL_HELD       @ SRAM: 1 while FULL LEVEL is held (0x20003FB7)
.L_lit_0800e4a8:
    .word RAM_KNOB_BANK_CUR         @ SRAM: Active Knob Bank (0 = Bank A, 1 = Bank B) (0x20003FB8)
.L_lit_0800e4ac:
    .word RAM_UI_SCREEN_MODE        @ SRAM: Active OLED screen/popup mode enum (0x20003FB9)
.L_lit_0800e4bc:
    .word ro_pad_led_lut            @ .rodata -> ro_pad_led_lut (0x0801BADC)
.L_lit_0800e4c0:
    .word RAM_PRESET_DIRTY_OR_INIT  @ SRAM: Active preset modified / Favorites dirty flag (0x20003FFD)
.L_lit_0800e4c4:
    .word RAM_PAD_BANK_BTN_HELD     @ SRAM: 1 while PAD BANK A/B is held (0x20003FB5)
.L_lit_0800e4c8:
    .word RAM_PAD_BANK_CUR          @ SRAM: Active Pad Bank (0 = Bank A, 1 = Bank B) (0x20003FB6)
.L_lit_0800e4cc:
    .word RAM_KEYS_DRUMS_MODE       @ SRAM: Live edit focus (0=Keys melodic voice, 1=Drums kit) (0x20004004)
.L_lit_0800e4d0:
    .word RAM_LIVE_VOICE            @ SRAM: Live SAM2635 Keys GM voice index (0..127) (0x20004005)
.L_lit_0800e4d4:
    .word RAM_LIVE_DRUM_KIT         @ SRAM: Live SAM2635 Drum kit index (0..9 -> LUT 0x0801B8FC) (0x20004006)
.L_lit_0800e4dc:
    .word RAM_INTERNAL_SOUNDS_ON    @ SRAM: 1 when Internal Sounds speaker/SAM2635 output is ON (0x20004003)
@ fn_0800e4e0 (__aeabi_uldivmod, 560 B) removed in v00.31 (K3): all 4 callers converted to 32-bit hardware udiv
@ Factory Test (0x0800E710..0x0800F3D7) & Snake mini-game (0x0800F3D8..0x0800FBDF) removed in v00.26
