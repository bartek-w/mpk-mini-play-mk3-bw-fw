@ =============================================================================
@ 01_keybed_and_arp.s — Keybed 10x8 scan, velocity curve, sustain pedal & Arpeggiator
@ Stock range: 0x0800A170..0x0800C453 (8932 bytes)
@ =============================================================================
.syntax unified
.cpu cortex-m4
.thumb
.include "hw_regs.inc"
.include "sram_map.inc"

.section .app_code.01, "ax", %progbits
    .p2align 2

@ fn_0800a170 (dead duplicate NVIC_SystemReset) removed in v00.31 (D7)

@ ---- keybed_hw_init_vars (stock 0x0800A18E) ----
@ Initialize keybed scan state & timing variables
.global keybed_hw_init_vars
.thumb_func
keybed_hw_init_vars:
    push {r7, lr}                        @ 0x0800A18E
    movs r0, #0                          @ 0x0800A190
    ldr.w r1, .L_lit_0800a9a8            @ 0x0800A192 | SRAM: Active 10x8 scan matrix column (0..9) in SysTick MatrixScan (0x20003FCD)
    strb r0, [r1]                        @ 0x0800A196
    movs r0, #0                          @ 0x0800A198
    b.n .L_0800a1aa                      @ 0x0800A19A
.L_0800a19c:
    movs r1, #0xff                       @ 0x0800A19C
    ldr.w r2, .L_lit_0800a9ac            @ 0x0800A19E | SRAM: 10-col previous GPIOC>>8 row snapshot for debounced edge detect (0x20003E1C)
    movs r3, r0                          @ 0x0800A1A2
    uxtb r3, r3                          @ 0x0800A1A4
    strb r1, [r2, r3]                    @ 0x0800A1A6
    .inst.n 0x1C40              @ adds r0, r0, #1                  ; 0x0800A1A8
.L_0800a1aa:
    movs r1, r0                          @ 0x0800A1AA
    uxtb r1, r1                          @ 0x0800A1AC
    cmp r1, #0xa                         @ 0x0800A1AE
    blt.n .L_0800a19c                    @ 0x0800A1B0
    movs r0, #0                          @ 0x0800A1B2
    ldr.w r1, .L_lit_0800a9b0            @ 0x0800A1B4 | SRAM: Key/button scan event ring read pointer (0..31) (0x20003FCF)
    strb r0, [r1]                        @ 0x0800A1B8
    movs r0, #0                          @ 0x0800A1BA
    ldr.w r1, .L_lit_0800a9b4            @ 0x0800A1BC | SRAM: Key/button scan event ring write pointer (0..31) (0x20003FCE)
    strb r0, [r1]                        @ 0x0800A1C0
    movs r0, #0                          @ 0x0800A1C2
    b.n .L_0800a1dc                      @ 0x0800A1C4
.L_0800a1c6:
    ldr.w r1, .L_lit_0800a9b8            @ 0x0800A1C6 | SRAM: Per-key timing/velocity/note state array (break/make ticks + latched notes) (0x20002380)
    movs r2, r0                          @ 0x0800A1CA
    uxtb r2, r2                          @ 0x0800A1CC
    lsls r2, r2, #5                      @ 0x0800A1CE
    add r1, r2                           @ 0x0800A1D0
    movs r2, #0                          @ 0x0800A1D2
    strb r2, [r1]                        @ 0x0800A1D4
    movs r2, #0                          @ 0x0800A1D6
    strb r2, [r1, #0x1a]                 @ 0x0800A1D8
    .inst.n 0x1C40              @ adds r0, r0, #1                  ; 0x0800A1DA
.L_0800a1dc:
    movs r1, r0                          @ 0x0800A1DC
    uxtb r1, r1                          @ 0x0800A1DE
    cmp r1, #0x20                        @ 0x0800A1E0
    blt.n .L_0800a1c6                    @ 0x0800A1E2
    movs r0, #0                          @ 0x0800A1E4
    ldr.w r1, .L_lit_0800a9bc            @ 0x0800A1E6 | SRAM: Count of physically depressed piano keys (0x20003FD4)
    strb r0, [r1]                        @ 0x0800A1EA
    bl keybed_load_preset_params         @ 0x0800A1EC | Load octave/transpose/velocity curve from active preset
    movs r1, #0x40                       @ 0x0800A1F0
    ldr.w r0, .L_lit_0800a9c0            @ 0x0800A1F2 | HW/Fixed: GPIOA (PA0..2 ADC muxes, PA3..4 Enc, PA5 Batt, PA6 Sust, PA15 AMP_MUTE) (0x40010800)
    bl fn_0800c428                       @ 0x0800A1F6
    cmp r0, #0                           @ 0x0800A1FA
    bne.n .L_0800a216                    @ 0x0800A1FC
    movs r0, #2                          @ 0x0800A1FE
    ldr.w r1, .L_lit_0800a9c4            @ 0x0800A200 | SRAM: Debounced Sustain Pedal (PA6) state (0=up, 1=down) (0x20003FD8)
    strb r0, [r1]                        @ 0x0800A204
    movs r2, #0x7f                       @ 0x0800A206
    movs r1, #0x40                       @ 0x0800A208
    ldr.w r0, .L_lit_0800a9c8            @ 0x0800A20A | SRAM: Current Keybed octave (0..8, default 4 = 0) (0x20003FD0)
    ldrb r0, [r0]                        @ 0x0800A20E
    bl usb_midi_send_cc                  @ 0x0800A210 | Emit USB-MIDI Control Change (CIN 0x0B)
    b.n .L_0800a22c                      @ 0x0800A214
.L_0800a216:
    movs r0, #0                          @ 0x0800A216
    ldr.w r1, .L_lit_0800a9c4            @ 0x0800A218 | SRAM: Debounced Sustain Pedal (PA6) state (0=up, 1=down) (0x20003FD8)
    strb r0, [r1]                        @ 0x0800A21C
    movs r2, #0                          @ 0x0800A21E
    movs r1, #0x40                       @ 0x0800A220
    ldr.w r0, .L_lit_0800a9c8            @ 0x0800A222 | SRAM: Current Keybed octave (0..8, default 4 = 0) (0x20003FD0)
    ldrb r0, [r0]                        @ 0x0800A226
    bl usb_midi_send_cc                  @ 0x0800A228 | Emit USB-MIDI Control Change (CIN 0x0B)
.L_0800a22c:
    ldr.w r0, .L_lit_0800a9cc            @ 0x0800A22C | SRAM: Default keybed Break->Make velocity curve breakpoints [4800,1000,400,140] (0x20000058)
    ldr.w r1, .L_lit_0800adbc            @ 0x0800A230 | SRAM: 2 KiB RAM mirror for Last Page (0x0801F800) serials/cal/factory presets (0x20000EC8)
    ldrb.w r2, [r1, #0x40]               @ 0x0800A234
    ldrb.w r3, [r1, #0x41]               @ 0x0800A238
    orrs.w r2, r2, r3, lsl #8            @ 0x0800A23C
    strh r2, [r0]                        @ 0x0800A240
    ldrb.w r2, [r1, #0x42]               @ 0x0800A242
    ldrb.w r3, [r1, #0x43]               @ 0x0800A246
    orrs.w r2, r2, r3, lsl #8            @ 0x0800A24A
    strh r2, [r0, #2]                    @ 0x0800A24E
    ldrb.w r2, [r1, #0x44]               @ 0x0800A250
    ldrb.w r3, [r1, #0x45]               @ 0x0800A254
    orrs.w r2, r2, r3, lsl #8            @ 0x0800A258
    strh r2, [r0, #4]                    @ 0x0800A25C
    ldrb.w r2, [r1, #0x46]               @ 0x0800A25E
    ldrb.w r3, [r1, #0x47]               @ 0x0800A262
    orrs.w r2, r2, r3, lsl #8            @ 0x0800A266
    strh r2, [r0, #6]                    @ 0x0800A26A
    ldrb.w r0, [r1, #0x48]               @ 0x0800A26C
    ldr.w r1, .L_lit_0800adc0            @ 0x0800A270 | SRAM: Black-key velocity scale factor / 10 (default 9 -> 0.9x; SysEx 0x13) (0x2000042C)
    strb r0, [r1]                        @ 0x0800A274
    pop {r0, pc}                         @ 0x0800A276

@ ---- keybed_load_preset_params (stock 0x0800A278) ----
@ Load octave/transpose/velocity curve from active preset
.global keybed_load_preset_params
.thumb_func
keybed_load_preset_params:
    push {r2, r3, r4, r5, r6, lr}        @ 0x0800A278
    ldr.w r4, .L_lit_0800adc4            @ 0x0800A27A | SRAM: Active 215-byte AD21 preset RAM mirror (+205=voice, +206=drum_kit) (0x20003740)
    ldrb r0, [r4, #0x15]                 @ 0x0800A27E
    cmp r0, #0                           @ 0x0800A280
    beq.n .L_0800a288                    @ 0x0800A282
    movs r0, #1                          @ 0x0800A284
    b.n .L_0800a28a                      @ 0x0800A286
.L_0800a288:
    movs r0, #0                          @ 0x0800A288
.L_0800a28a:
    ldr.w r5, .L_lit_0800adc8            @ 0x0800A28A | SRAM: Live Arp/NR parameters mirror (div @+2, mode @+3, oct @+4, swing @+5, latch @+6, clk @+7) (0x20003DD8)
    strb r0, [r5]                        @ 0x0800A28E
    ldrb r0, [r4, #0x19]                 @ 0x0800A290
    cmp r0, #0                           @ 0x0800A292
    beq.n .L_0800a29a                    @ 0x0800A294
    movs r0, #1                          @ 0x0800A296
    b.n .L_0800a29c                      @ 0x0800A298
.L_0800a29a:
    movs r0, #0                          @ 0x0800A29A
.L_0800a29c:
    strb r0, [r5, #6]                    @ 0x0800A29C
    ldrb r0, [r4, #0x16]                 @ 0x0800A29E
    strb r0, [r5, #3]                    @ 0x0800A2A0
    ldrb r0, [r4, #0x1e]                 @ 0x0800A2A2
    strb r0, [r5, #4]                    @ 0x0800A2A4
    ldrb r0, [r4, #0x17]                 @ 0x0800A2A6
    strb r0, [r5, #2]                    @ 0x0800A2A8
    ldrb r0, [r4, #0x1c]                 @ 0x0800A2AA
    ldrb r1, [r4, #0x1d]                 @ 0x0800A2AC
    orrs.w r1, r1, r0, lsl #7            @ 0x0800A2AE
    strh r1, [r5, #0x10]                 @ 0x0800A2B2
    ldrb r0, [r4, #0x1a]                 @ 0x0800A2B4
    strb r0, [r5, #5]                    @ 0x0800A2B6
    ldrb r0, [r4, #0x18]                 @ 0x0800A2B8
    cmp r0, #0                           @ 0x0800A2BA
    beq.n .L_0800a2c2                    @ 0x0800A2BC
    movs r0, #1                          @ 0x0800A2BE
    b.n .L_0800a2c4                      @ 0x0800A2C0
.L_0800a2c2:
    movs r0, #0                          @ 0x0800A2C2
.L_0800a2c4:
    strb r0, [r5, #7]                    @ 0x0800A2C4
    ldr.w r0, .L_lit_0800adcc            @ 0x0800A2C6
    ldrh r1, [r5, #0x10]                 @ 0x0800A2CA
    udiv r0, r0, r1                      @ 0x0800A2CC
    movs r1, #0x60                       @ 0x0800A2D0
    udiv r1, r0, r1                      @ 0x0800A2D2
    movs r0, #0                          @ 0x0800A2D6
    bl arp_nr_recalc_period              @ 0x0800A2D8 | Compute 20 us ticks per step = (3,000,000 / bpm) / 96
    movs r0, #0x60                       @ 0x0800A2DC
    ldr.w r1, .L_lit_0800add0            @ 0x0800A2DE | SRAM: Global 24 PPQN pulse / Arp tick counter (0x20003F4C)
    str r0, [r1]                         @ 0x0800A2E2
    ldrb r1, [r5, #5]                    @ 0x0800A2E4
    ldrb r0, [r5, #2]                    @ 0x0800A2E6
    bl nr_step_service                   @ 0x0800A2E8 | Process Note Repeat swing/gate phase & triggers
    movs r0, #1                          @ 0x0800A2EC
    ldr.w r1, .L_lit_0800add4            @ 0x0800A2EE | SRAM: 1 while TAP TEMPO button is held (0x20003FD6)
    strb r0, [r1]                        @ 0x0800A2F2
    ldrb r0, [r4, #0x12]                 @ 0x0800A2F4
    ldr.w r1, .L_lit_0800a9c8            @ 0x0800A2F6 | SRAM: Current Keybed octave (0..8, default 4 = 0) (0x20003FD0)
    strb r0, [r1]                        @ 0x0800A2FA
    ldr.w r6, .L_lit_0800add8            @ 0x0800A2FC | SRAM: Transpose setting / oct blink step (0x20003FD1)
    ldrb r0, [r4, #0x13]                 @ 0x0800A300
    strb r0, [r6]                        @ 0x0800A302
    ldr.w r0, .L_lit_0800addc            @ 0x0800A304 | SRAM: Octave LED blink direction/indicator (0x20003FD2)
    ldrb r1, [r4, #0x14]                 @ 0x0800A308
    strb r1, [r0]                        @ 0x0800A30A
    ldrb r1, [r6]                        @ 0x0800A30C
    movs r2, #0xc                        @ 0x0800A30E
    smulbb r1, r1, r2                    @ 0x0800A310
    ldrb r0, [r0]                        @ 0x0800A314
    uxtab r0, r1, r0                     @ 0x0800A316
    subs r0, #0xc                        @ 0x0800A31A
    ldr.w r1, .L_lit_0800ade0            @ 0x0800A31C | SRAM: Cumulative keybed transposition (octave * 12 + transpose - 12) (0x20003F9E)
    strh r0, [r1]                        @ 0x0800A320
    ldrb r0, [r4, #0x1b]                 @ 0x0800A322
    .inst.n 0x1E40              @ subs r0, r0, #1                  ; 0x0800A324
    ldr.w r1, .L_lit_0800ade4            @ 0x0800A326 | SRAM: Tap Tempo tap count - 1 (1..3 valid intervals) (0x20003FD3)
    strb r0, [r1]                        @ 0x0800A32A
    ldrb r0, [r5]                        @ 0x0800A32C
    cmp r0, #0                           @ 0x0800A32E
    bne.n .L_0800a344                    @ 0x0800A330
    movs r1, #0                          @ 0x0800A332
    movs r0, #0xa                        @ 0x0800A334
    bl led_set_brightness                @ 0x0800A336 | Set LED brightness 0..32 (clamps backlit panel LEDs 2..
    movs r1, #0                          @ 0x0800A33A
    movs r0, #0xb                        @ 0x0800A33C
    bl led_set_brightness                @ 0x0800A33E | Set LED brightness 0..32 (clamps backlit panel LEDs 2..
    b.n .L_0800a34c                      @ 0x0800A342
.L_0800a344:
    movs r1, #0x20                       @ 0x0800A344
    movs r0, #0xa                        @ 0x0800A346
    bl led_set_brightness                @ 0x0800A348 | Set LED brightness 0..32 (clamps backlit panel LEDs 2..
.L_0800a34c:
    ldrb r0, [r6]                        @ 0x0800A34C
    cmp r0, #4                           @ 0x0800A34E
    bne.n .L_0800a364                    @ 0x0800A350
    movs r1, #0                          @ 0x0800A352
    movs r0, #0xc                        @ 0x0800A354
    bl fn_0800e09e                       @ 0x0800A356
    movs r1, #0                          @ 0x0800A35A
    movs r0, #9                          @ 0x0800A35C
    bl fn_0800e09e                       @ 0x0800A35E
    b.n .L_0800a3aa                      @ 0x0800A362
.L_0800a364:
    ldrb r0, [r6]                        @ 0x0800A364
    cmp r0, #5                           @ 0x0800A366
    blt.n .L_0800a38a                    @ 0x0800A368
    ldrb r0, [r6]                        @ 0x0800A36A
    subs r1, r0, #4                      @ 0x0800A36C
    movs r0, #0x20                       @ 0x0800A36E
    str r0, [sp]                         @ 0x0800A370
    movw r2, #0x30d4                     @ 0x0800A372
    movs r3, #0                          @ 0x0800A376
    uxtb r1, r1                          @ 0x0800A378
    movs r0, #0xc                        @ 0x0800A37A
    bl fn_0800e05c                       @ 0x0800A37C
    movs r1, #0                          @ 0x0800A380
    movs r0, #9                          @ 0x0800A382
    bl fn_0800e09e                       @ 0x0800A384
    b.n .L_0800a3aa                      @ 0x0800A388
.L_0800a38a:
    movs r1, #0                          @ 0x0800A38A
    movs r0, #0xc                        @ 0x0800A38C
    bl fn_0800e09e                       @ 0x0800A38E
    ldrb r1, [r6]                        @ 0x0800A392
    rsbs.w r1, r1, #4                    @ 0x0800A394
    movs r0, #0x20                       @ 0x0800A398
    str r0, [sp]                         @ 0x0800A39A
    movw r2, #0x30d4                     @ 0x0800A39C
    movs r3, #0                          @ 0x0800A3A0
    uxtb r1, r1                          @ 0x0800A3A2
    movs r0, #9                          @ 0x0800A3A4
    bl fn_0800e05c                       @ 0x0800A3A6
.L_0800a3aa:
    pop {r0, r1, r4, r5, r6, pc}         @ 0x0800A3AA

@ ---- keybed_matrix_scan_step (stock 0x0800A3AC) ----
@ 50 kHz SysTick 10x8 keybed/button matrix scan step -> ring 0x200029C0
.global keybed_matrix_scan_step
.thumb_func
keybed_matrix_scan_step:
    push {r3, r4, r5, r6, r7, lr}        @ 0x0800A3AC
    ldr.w r4, .L_lit_0800ade8            @ 0x0800A3AE | HW/Fixed: GPIOC (PC0..7 Keybed Cols out, PC8..15 Matrix Rows in) (0x40011000)
    movs r0, r4                          @ 0x0800A3B2
    bl fn_0800c43c                       @ 0x0800A3B4
    movs r1, r0                          @ 0x0800A3B8
    uxth r1, r1                          @ 0x0800A3BA
    lsrs r1, r1, #8                      @ 0x0800A3BC
    ldr.w r5, .L_lit_0800a9a8            @ 0x0800A3BE | SRAM: Active 10x8 scan matrix column (0..9) in SysTick MatrixScan (0x20003FCD)
    ldr.w r6, .L_lit_0800a9ac            @ 0x0800A3C2 | SRAM: 10-col previous GPIOC>>8 row snapshot for debounced edge detect (0x20003E1C)
    ldrb r0, [r5]                        @ 0x0800A3C6
    ldrb r7, [r6, r0]                    @ 0x0800A3C8
    eors r7, r1                          @ 0x0800A3CA
    movs r0, r7                          @ 0x0800A3CC
    uxtb r0, r0                          @ 0x0800A3CE
    cmp r0, #0                           @ 0x0800A3D0
    beq.n .L_0800a40e                    @ 0x0800A3D2
    ldr.w r0, .L_lit_0800a9b4            @ 0x0800A3D4 | SRAM: Key/button scan event ring write pointer (0..31) (0x20003FCE)
    ldr.w r2, .L_lit_0800adec            @ 0x0800A3D8 | SRAM: 32 x 16 B scan transition ring buffer (col, cur_rows, diff, tick_20us) (0x200029C0)
    ldrb r3, [r0]                        @ 0x0800A3DC
    lsls r3, r3, #4                      @ 0x0800A3DE
    add.w ip, r2, r3                     @ 0x0800A3E0
    ldr.w r2, .L_lit_0800adf0            @ 0x0800A3E4 | SRAM: Monotonic 50 kHz (20 us) tick counter incremented in SysTick_Handler (0x20003F20)
    ldrd r2, r3, [r2]                    @ 0x0800A3E8
    strd r2, r3, [ip, #8]                @ 0x0800A3EC
    strb.w r7, [ip, #2]                  @ 0x0800A3F0
    ldrb r2, [r5]                        @ 0x0800A3F4
    strb.w r2, [ip]                      @ 0x0800A3F6
    strb.w r1, [ip, #1]                  @ 0x0800A3FA
    ldrb r2, [r0]                        @ 0x0800A3FE
    .inst.n 0x1C52              @ adds r2, r2, #1                  ; 0x0800A400
    strb r2, [r0]                        @ 0x0800A402
    ldrb r2, [r0]                        @ 0x0800A404
    cmp r2, #0x20                        @ 0x0800A406
    blt.n .L_0800a40e                    @ 0x0800A408
    movs r2, #0                          @ 0x0800A40A
    strb r2, [r0]                        @ 0x0800A40C
.L_0800a40e:
    ldrb r0, [r5]                        @ 0x0800A40E
    strb r1, [r6, r0]                    @ 0x0800A410
    movs r1, #0xff                       @ 0x0800A412
    movs r0, r4                          @ 0x0800A414
    bl fn_0800c44e                       @ 0x0800A416
    ldr.w r6, .L_lit_0800adf4            @ 0x0800A41A | HW/Fixed: GPIOB (PB0..2 Mux, PB3..5 SPI1 LEDs, PB6..7 USART1, PB8..9 BtnCols, PB10..15 OLED/SRCLR) (0x40010C00)
    mov.w r1, #0x100                     @ 0x0800A41E
    movs r0, r6                          @ 0x0800A422
    bl fn_0800c442                       @ 0x0800A424
    mov.w r1, #0x200                     @ 0x0800A428
    movs r0, r6                          @ 0x0800A42C
    bl fn_0800c442                       @ 0x0800A42E
    ldrb r0, [r5]                        @ 0x0800A432
    .inst.n 0x1C40              @ adds r0, r0, #1                  ; 0x0800A434
    strb r0, [r5]                        @ 0x0800A436
    ldrb r0, [r5]                        @ 0x0800A438
    cmp r0, #0xa                         @ 0x0800A43A
    blt.n .L_0800a442                    @ 0x0800A43C
    movs r0, #0                          @ 0x0800A43E
    strb r0, [r5]                        @ 0x0800A440
.L_0800a442:
    ldrb r0, [r5]                        @ 0x0800A442
    cmp r0, #8                           @ 0x0800A444
    bge.n .L_0800a45c                    @ 0x0800A446
    movs r1, #1                          @ 0x0800A448
    ldrsb.w r0, [r5]                     @ 0x0800A44A
    lsls r1, r0                          @ 0x0800A44E
    mvns r1, r1                          @ 0x0800A450
    uxth r1, r1                          @ 0x0800A452
    movs r0, r4                          @ 0x0800A454
    bl fn_0800c44e                       @ 0x0800A456
    b.n .L_0800a484                      @ 0x0800A45A
.L_0800a45c:
    ldrb r0, [r5]                        @ 0x0800A45C
    subs r0, #8                          @ 0x0800A45E
    movs r1, r0                          @ 0x0800A460
    uxtb r1, r1                          @ 0x0800A462
    cmp r1, #0                           @ 0x0800A464
    bne.n .L_0800a474                    @ 0x0800A466
    mov.w r1, #0x100                     @ 0x0800A468
    movs r0, r6                          @ 0x0800A46C
    bl fn_0800c448                       @ 0x0800A46E
    b.n .L_0800a484                      @ 0x0800A472
.L_0800a474:
    uxtb r0, r0                          @ 0x0800A474
    cmp r0, #1                           @ 0x0800A476
    bne.n .L_0800a484                    @ 0x0800A478
    mov.w r1, #0x200                     @ 0x0800A47A
    movs r0, r6                          @ 0x0800A47E
    bl fn_0800c448                       @ 0x0800A480
.L_0800a484:
    pop {r0, r4, r5, r6, r7, pc}         @ 0x0800A484
@ [v31-audit] fn_0800a486: keybed_scan_isr_wrapper (16 B): 50 kHz SysTick wrapper calling keybed_matrix_scan_tick.
.global fn_0800a486
.thumb_func
fn_0800a486:
    push {r7, lr}                        @ 0x0800A486
    bl keybed_process_scan_ring          @ 0x0800A488 | Consume scan ring events: dispatch keys (dt->vel) and b
    bl arp_or_nr_bpm_nudge               @ 0x0800A48C | Stop Arp/NR notes or adjust tempo from tap/encoder
    bl sustain_pedal_poll                @ 0x0800A490 | Sample PA6 sustain pedal -> emit CC 64 (127/0) on USB +
    pop {r0, pc}                         @ 0x0800A4A2

@ ---- keybed_process_scan_ring (stock 0x0800A4A4) ----
@ Consume scan ring events: dispatch keys (dt->vel) and button debounce
.global keybed_process_scan_ring
.thumb_func
keybed_process_scan_ring:
    push.w {r3, r4, r5, r6, r7, r8, sb, sl, fp, lr} @ 0x0800A4A4
    ldr.w r0, .L_lit_0800a9b0            @ 0x0800A4A8 | SRAM: Key/button scan event ring read pointer (0..31) (0x20003FCF)
    ldrb r1, [r0]                        @ 0x0800A4AC
    ldr.w r2, .L_lit_0800a9b4            @ 0x0800A4AE | SRAM: Key/button scan event ring write pointer (0..31) (0x20003FCE)
    ldrb r2, [r2]                        @ 0x0800A4B2
    cmp r1, r2                           @ 0x0800A4B4
    beq.w .L_0800a85c                    @ 0x0800A4B6
    ldr.w r1, .L_lit_0800adec            @ 0x0800A4BA | SRAM: 32 x 16 B scan transition ring buffer (col, cur_rows, diff, tick_20us) (0x200029C0)
    ldrb r2, [r0]                        @ 0x0800A4BE
    lsls r2, r2, #4                      @ 0x0800A4C0
    add r1, r2                           @ 0x0800A4C2
    str r1, [sp]                         @ 0x0800A4C4
    ldrb r1, [r0]                        @ 0x0800A4C6
    .inst.n 0x1C49              @ adds r1, r1, #1                  ; 0x0800A4C8
    strb r1, [r0]                        @ 0x0800A4CA
    ldrb r1, [r0]                        @ 0x0800A4CC
    cmp r1, #0x20                        @ 0x0800A4CE
    blt.n .L_0800a4d6                    @ 0x0800A4D0
    movs r1, #0                          @ 0x0800A4D2
    strb r1, [r0]                        @ 0x0800A4D4
.L_0800a4d6:
    movs.w fp, #0                        @ 0x0800A4D6
    b.n .L_0800a506                      @ 0x0800A4DA
.L_0800a4dc:
    uxtb r0, r0                          @ 0x0800A4DC
    bl btn_on_release                    @ 0x0800A4DE | Handle button release & Save-to-Fav / secondary exit tr
.L_0800a4fe:
    movs r0, #0                          @ 0x0800A4FE
    strb r0, [r4, #8]                    @ 0x0800A500
.L_0800a502:
    adds.w fp, fp, #1                    @ 0x0800A502
.L_0800a506:
    mov r0, fp                           @ 0x0800A506
    uxtb r0, r0                          @ 0x0800A508
    cmp r0, #8                           @ 0x0800A50A
    bge.w .L_0800a85c                    @ 0x0800A50C
    movs r1, #1                          @ 0x0800A510
    ldr r0, [sp]                         @ 0x0800A512
    ldrb r0, [r0, #2]                    @ 0x0800A514
    lsls.w r2, r1, fp                    @ 0x0800A516
    tst r0, r2                           @ 0x0800A51A
    beq.n .L_0800a502                    @ 0x0800A51C
    ldr r0, [sp]                         @ 0x0800A51E
    ldrb r0, [r0]                        @ 0x0800A520
    cmp r0, #8                           @ 0x0800A522
    bge.w .L_0800a7f4                    @ 0x0800A524
    ldr r0, [sp]                         @ 0x0800A528
    ldrb r0, [r0]                        @ 0x0800A52A
    uxtb r0, r0                          @ 0x0800A52C
    lsrs r0, r0, #1                      @ 0x0800A52E
    uxtb r0, r0                          @ 0x0800A530
    lsls r0, r0, #3                      @ 0x0800A532
    uxtab sl, r0, fp                     @ 0x0800A534
    rsbs.w sl, sl, #0x18                 @ 0x0800A538
    subs.w sl, sl, #0xfd                 @ 0x0800A53C
    ldr.w r0, .L_lit_0800a9b8            @ 0x0800A540 | SRAM: Per-key timing/velocity/note state array (break/make ticks + latched notes) (0x20002380)
    mov r2, sl                           @ 0x0800A544
    uxtb r2, r2                          @ 0x0800A546
    lsls r2, r2, #5                      @ 0x0800A548
    add.w r4, r0, r2                     @ 0x0800A54A
    ldr r2, [sp]                         @ 0x0800A54E
    ldrb r2, [r2, #1]                    @ 0x0800A550
    lsls.w r1, r1, fp                    @ 0x0800A552
    tst r2, r1                           @ 0x0800A556
    bne.w .L_0800a754                    @ 0x0800A558
    ldr r0, [sp]                         @ 0x0800A55C
    ldrb r0, [r0]                        @ 0x0800A55E
    lsls r0, r0, #0x1f                   @ 0x0800A560
    bmi.n .L_0800a570                    @ 0x0800A562
    ldr r0, [sp]                         @ 0x0800A564
    ldrd r0, r1, [r0, #8]                @ 0x0800A566
    strd r0, r1, [r4, #8]                @ 0x0800A56A
    b.n .L_0800a502                      @ 0x0800A56E
.L_0800a570:
    ldrb r0, [r4]                        @ 0x0800A570
    cmp r0, #0                           @ 0x0800A572
    bne.n .L_0800a502                    @ 0x0800A574
    ldr r0, [sp]                         @ 0x0800A576
    ldrd r0, r1, [r0, #8]                @ 0x0800A578
    ldrd r2, r3, [r4, #8]                @ 0x0800A57C
    subs r2, r0, r2                      @ 0x0800A580
    sbcs.w r3, r1, r3                    @ 0x0800A582
    ldr.w r0, .L_lit_0800a9cc            @ 0x0800A586 | SRAM: Default keybed Break->Make velocity curve breakpoints [4800,1000,400,140] (0x20000058)
    ldrh.w r8, [r0]                      @ 0x0800A58A
    ldrh.w ip, [r0, #2]                  @ 0x0800A58E
    ldrh.w lr, [r0, #4]                  @ 0x0800A592
    ldrh.w sb, [r0, #6]                  @ 0x0800A596
    ldr.w r0, .L_lit_0800ae00            @ 0x0800A59A | .rodata -> ro_keybed_black_key_mask (0x0801BC20)
    ldr r0, [r0]                         @ 0x0800A59E
    lsrs.w r0, r0, sl                    @ 0x0800A5A0
    lsls r0, r0, #0x1f                   @ 0x0800A5A4
    bpl.n .L_0800a5ec                    @ 0x0800A5A6
    ldr.w r1, .L_lit_0800adc0            @ 0x0800A5A8 | SRAM: Black-key velocity scale factor / 10 (default 9 -> 0.9x; SysEx 0x13) (0x2000042C)
    uxth.w r8, r8                        @ 0x0800A5AC
    ldrb r0, [r1]                        @ 0x0800A5B0
    mul r8, r0, r8                       @ 0x0800A5B2
    movs r0, #0xa                        @ 0x0800A5B6
    sdiv r8, r8, r0                      @ 0x0800A5B8
    uxth.w ip, ip                        @ 0x0800A5BC
    ldrb r0, [r1]                        @ 0x0800A5C0
    mul ip, r0, ip                       @ 0x0800A5C2
    movs r0, #0xa                        @ 0x0800A5C6
    sdiv ip, ip, r0                      @ 0x0800A5C8
    uxth.w lr, lr                        @ 0x0800A5CC
    ldrb r0, [r1]                        @ 0x0800A5D0
    mul lr, r0, lr                       @ 0x0800A5D2
    movs r0, #0xa                        @ 0x0800A5D6
    sdiv lr, lr, r0                      @ 0x0800A5D8
    uxth.w sb, sb                        @ 0x0800A5DC
    ldrb r0, [r1]                        @ 0x0800A5E0
    mul sb, r0, sb                       @ 0x0800A5E2
    movs r0, #0xa                        @ 0x0800A5E6
    sdiv sb, sb, r0                      @ 0x0800A5E8
.L_0800a5ec:
    @ v00.31 (K3): 32-bit hardware udiv piecewise velocity interpolation (replaces 3x 64-bit fn_0800e4e0)
    ldr.w r5, .L_lit_0800ae04            @ RAM_KEYBED_VEL_POINTS [120, 64, 32, 0] (0x20000060)
    uxth.w r0, r8                        @ bp0 (slowest breakpoint)
    cbnz r3, .L_0800a5fc                 @ delta >= 2^32 -> clamp to v[0]
    cmp r2, r0
    bls.n .L_0800a606                    @ delta <= bp0 -> check segment 0..2
.L_0800a5fc:
    ldrb r0, [r5]                        @ v[0] = 120 (vel = 8)
    b.n .L_0800a706
.L_0800a606:
    uxth.w r1, ip                        @ bp1
    cmp r2, r1
    bhi.n .L_vel_interp                  @ bp1 < delta <= bp0: seg 0 (r0=bp0, r1=bp1, r5=&v[0])
    movs r0, r1                          @ r0 = bp1
    uxth.w r1, lr                        @ bp2
    adds r5, #1                          @ r5 = &v[1]
    cmp r2, r1
    bhi.n .L_vel_interp                  @ bp2 < delta <= bp1: seg 1 (r0=bp1, r1=bp2, r5=&v[1])
    movs r0, r1                          @ r0 = bp2
    uxth.w r1, sb                        @ bp3
    adds r5, #1                          @ r5 = &v[2]
    cmp r2, r1
    bhi.n .L_vel_interp                  @ bp3 < delta <= bp2: seg 2 (r0=bp2, r1=bp3, r5=&v[2])
    movs r0, #1                          @ delta <= bp3 -> r0 = 1 (vel = 127)
    b.n .L_0800a706
.L_vel_interp:
    subs r2, r2, r1                      @ delta - bp_lo (1..65535)
    subs r0, r0, r1                      @ bp_hi - bp_lo (>= 1)
    ldrb r3, [r5]                        @ v_hi
    ldrb r1, [r5, #1]                    @ v_lo
    subs r3, r3, r1                      @ v_hi - v_lo
    mul r2, r3, r2                       @ (v_hi - v_lo) * (delta - bp_lo) (< 2^24)
    udiv r0, r2, r0                      @ / (bp_hi - bp_lo)
    adds r0, r0, r1                      @ + v_lo
    cbnz r0, .L_0800a706
    movs r0, #1                          @ clamp 0 -> 1 so vel = 128 - 1 = 127
.L_0800a706:
    rsbs.w r0, r0, #0x80                 @ 0x0800A706
    strb r0, [r4, #0x18]                 @ 0x0800A70A
    ldr.n r0, .L_lit_0800a9bc            @ 0x0800A70C | SRAM: Count of physically depressed piano keys (0x20003FD4)
    ldrb r1, [r0]                        @ 0x0800A70E
    .inst.n 0x1C49              @ adds r1, r1, #1                  ; 0x0800A710
    strb r1, [r0]                        @ 0x0800A712
    ldrb r0, [r0]                        @ 0x0800A714
    strb r0, [r4, #0x1a]                 @ 0x0800A716
    movs r0, #1                          @ 0x0800A718
    strb r0, [r4]                        @ 0x0800A71A
    @ v00.31 (D7): dead RAM_FACTORY_TEST_MODE / RAM_SNAKE_ACTIVE key-press checks removed
    movs r1, r4                          @ 0x0800A748
    mov r0, sl                           @ 0x0800A74A
    uxtb r0, r0                          @ 0x0800A74C
    bl keybed_handle_secondary_key       @ 0x0800A74E | Arp/NR secondary keybed config (div 0..7, mode 8..13, l
    b.n .L_0800a502                      @ 0x0800A752
.L_0800a754:
    ldr r1, [sp]                         @ 0x0800A754
    ldrb r1, [r1]                        @ 0x0800A756
    lsls r1, r1, #0x1f                   @ 0x0800A758
    bpl.n .L_0800a768                    @ 0x0800A75A
    ldr r0, [sp]                         @ 0x0800A75C
    ldrd r0, r1, [r0, #8]                @ 0x0800A75E
    strd r0, r1, [r4, #0x10]             @ 0x0800A762
    b.n .L_0800a502                      @ 0x0800A766
.L_0800a768:
    ldrb r1, [r4]                        @ 0x0800A768
    cmp r1, #1                           @ 0x0800A76A
    bne.w .L_0800a502                    @ 0x0800A76C
    movs r1, #0                          @ 0x0800A770
    strb r1, [r4, #0x19]                 @ 0x0800A772
    ldr.n r1, .L_lit_0800a9bc            @ 0x0800A774 | SRAM: Count of physically depressed piano keys (0x20003FD4)
    ldrb r2, [r1]                        @ 0x0800A776
    .inst.n 0x1E52              @ subs r2, r2, #1                  ; 0x0800A778
    strb r2, [r1]                        @ 0x0800A77A
    ldrb r1, [r4, #0x1a]                 @ 0x0800A77C
    movs r2, #0                          @ 0x0800A77E
    strb r2, [r4, #0x1a]                 @ 0x0800A780
    movs r2, #0                          @ 0x0800A782
    b.n .L_0800a7b0                      @ 0x0800A784
.L_0800a786:
    movs r3, r1                          @ 0x0800A786
    movs r5, r2                          @ 0x0800A788
    uxtb r5, r5                          @ 0x0800A78A
    lsls r5, r5, #5                      @ 0x0800A78C
    add r5, r0                           @ 0x0800A78E
    ldrb r5, [r5, #0x1a]                 @ 0x0800A790
    uxtb r3, r3                          @ 0x0800A792
    cmp r3, r5                           @ 0x0800A794
    bhs.n .L_0800a7ae                    @ 0x0800A796
    movs r3, r2                          @ 0x0800A798
    uxtb r3, r3                          @ 0x0800A79A
    lsls r3, r3, #5                      @ 0x0800A79C
    add r3, r0                           @ 0x0800A79E
    ldrb r3, [r3, #0x1a]                 @ 0x0800A7A0
    .inst.n 0x1E5B              @ subs r3, r3, #1                  ; 0x0800A7A2
    movs r5, r2                          @ 0x0800A7A4
    uxtb r5, r5                          @ 0x0800A7A6
    lsls r5, r5, #5                      @ 0x0800A7A8
    add r5, r0                           @ 0x0800A7AA
    strb r3, [r5, #0x1a]                 @ 0x0800A7AC
.L_0800a7ae:
    .inst.n 0x1C52              @ adds r2, r2, #1                  ; 0x0800A7AE
.L_0800a7b0:
    movs r3, r2                          @ 0x0800A7B0
    uxtb r3, r3                          @ 0x0800A7B2
    cmp r3, #0x20                        @ 0x0800A7B4
    blt.n .L_0800a786                    @ 0x0800A7B6
    movs r0, #0                          @ 0x0800A7B8
    strb r0, [r4]                        @ 0x0800A7BA
    movs r1, r4                          @ 0x0800A7E8
    mov r0, sl                           @ 0x0800A7EA
    uxtb r0, r0                          @ 0x0800A7EC
    bl keybed_handle_secondary_key       @ 0x0800A7EE | Arp/NR secondary keybed config (div 0..7, mode 8..13, l
    b.n .L_0800a502                      @ 0x0800A7F2
.L_0800a7f4:
    ldr r0, [sp]                         @ 0x0800A7F4
    ldrb r0, [r0]                        @ 0x0800A7F6
    subs r0, #8                          @ 0x0800A7F8
    lsls r0, r0, #3                      @ 0x0800A7FA
    uxtab r0, r0, fp                     @ 0x0800A7FC
    ldr.w r2, .L_lit_0800b404            @ 0x0800A800 | SRAM: 12+ x 16 B button debounce & hold timer state structs (0x20003440)
    movs r3, r0                          @ 0x0800A804
    uxtb r3, r3                          @ 0x0800A806
    lsls r3, r3, #4                      @ 0x0800A808
    add.w r4, r2, r3                     @ 0x0800A80A
    ldr r2, [sp]                         @ 0x0800A80E
    ldrb r2, [r2, #1]                    @ 0x0800A810
    lsls.w r1, r1, fp                    @ 0x0800A812
    tst r2, r1                           @ 0x0800A816
    bne.n .L_0800a834                    @ 0x0800A818
    ldrb r0, [r4, #8]                    @ 0x0800A81A
    cmp r0, #0                           @ 0x0800A81C
    bne.w .L_0800a502                    @ 0x0800A81E
    ldr.w r0, .L_lit_0800adf0            @ 0x0800A822 | SRAM: Monotonic 50 kHz (20 us) tick counter incremented in SysTick_Handler (0x20003F20)
    ldrd r0, r1, [r0]                    @ 0x0800A826
    strd r0, r1, [r4]                    @ 0x0800A82A
    movs r0, #1                          @ 0x0800A82E
    strb r0, [r4, #8]                    @ 0x0800A830
    b.n .L_0800a502                      @ 0x0800A832
.L_0800a834:
    ldrb r1, [r4, #8]                    @ 0x0800A834
    cmp r1, #2                           @ 0x0800A836
    bne.w .L_0800a4fe                    @ 0x0800A844 | v00.31 (D6): only state 2 (pressed) triggers release
    b.w .L_0800a4dc                      @ v00.31 (D7): directly dispatch btn_on_release (Snake/Factory removed)
.L_0800a85c:
    ldr.w r4, .L_lit_0800b408            @ 0x0800A85C | SRAM: Initial startup matrix/splash settled flag (0x20003FDC)
    ldr.w r0, .L_lit_0800b404            @ 0x0800A860 | SRAM: 12+ x 16 B button debounce & hold timer state structs (0x20003440)
    ldrb r1, [r4]                        @ 0x0800A864
    lsls r1, r1, #4                      @ 0x0800A866
    add r0, r1                           @ 0x0800A868
    ldrb r1, [r0, #8]                    @ 0x0800A86A
    cmp r1, #1                           @ 0x0800A86C
    bne.n .L_0800a990                    @ 0x0800A86E | v00.31 (D6): dead 2s/5s hold timers removed
    ldrd r2, r3, [r0]                    @ 0x0800A870
    ldr.w r1, .L_lit_0800adf0            @ 0x0800A874 | SRAM: Monotonic 50 kHz (20 us) tick counter incremented in SysTick_Handler (0x20003F20)
    ldrd r6, r7, [r1]                    @ 0x0800A878
    subs r2, r6, r2                      @ 0x0800A87C
    sbcs.w r3, r7, r3                    @ 0x0800A87E
    movw r6, #0x1f5                      @ 0x0800A882
    movs r7, #0                          @ 0x0800A886
    cmp r3, r7                           @ 0x0800A888
    blo.n .L_0800a990                    @ 0x0800A88A
    bhi.n .L_0800a894                    @ 0x0800A88E
    cmp r2, r6                           @ 0x0800A890
    blo.n .L_0800a990                    @ 0x0800A892
.L_0800a894:
    movs r1, #2                          @ 0x0800A894
    strb r1, [r0, #8]                    @ 0x0800A896
.L_0800a8bc:
.L_0800a8ce:
    ldrb r0, [r4]                        @ 0x0800A8CE
    bl btn_on_press                      @ 0x0800A8D0 | Handle front-panel button press (Favorites/Arp/NR/Oct/B
.L_0800a990:
    ldrb r0, [r4]                        @ 0x0800A990
    .inst.n 0x1C40              @ adds r0, r0, #1                  ; 0x0800A992
    strb r0, [r4]                        @ 0x0800A994
    ldrb r0, [r4]                        @ 0x0800A996
    cmp r0, #0x10                        @ 0x0800A998
    blt.n .L_0800a9a0                    @ 0x0800A99A
    movs r0, #0                          @ 0x0800A99C
    strb r0, [r4]                        @ 0x0800A99E
.L_0800a9a0:
    pop.w {r0, r4, r5, r6, r7, r8, sb, sl, fp, pc} @ 0x0800A9A0
    .p2alignw 2, 0x0000         @ align literal pool to 4 bytes
.L_lit_0800a9a8:
    .word RAM_MATRIX_CUR_COL        @ SRAM: Active 10x8 scan matrix column (0..9) in SysTick MatrixScan (0x20003FCD)
.L_lit_0800a9ac:
    .word RAM_MATRIX_PREV_ROWS      @ SRAM: 10-col previous GPIOC>>8 row snapshot for debounced edge detect (0x20003E1C)
.L_lit_0800a9b0:
    .word RAM_KEY_RING_RD           @ SRAM: Key/button scan event ring read pointer (0..31) (0x20003FCF)
.L_lit_0800a9b4:
    .word RAM_KEY_RING_WR           @ SRAM: Key/button scan event ring write pointer (0..31) (0x20003FCE)
.L_lit_0800a9b8:
    .word RAM_KEYBED_KEY_STATES     @ SRAM: Per-key timing/velocity/note state array (break/make ticks + latched notes) (0x20002380)
.L_lit_0800a9bc:
    .word RAM_HELD_KEYS_CNT         @ SRAM: Count of physically depressed piano keys (0x20003FD4)
.L_lit_0800a9c0:
    .word HW_GPIOA_BASE             @ HW/Fixed: GPIOA (PA0..2 ADC muxes, PA3..4 Enc, PA5 Batt, PA6 Sust, PA15 AMP_MUTE) (0x40010800)
.L_lit_0800a9c4:
    .word RAM_SUSTAIN_STATE         @ SRAM: Debounced Sustain Pedal (PA6) state (0=up, 1=down) (0x20003FD8)
.L_lit_0800a9c8:
    .word RAM_KEYBED_OCTAVE         @ SRAM: Current Keybed octave (0..8, default 4 = 0) (0x20003FD0)
.L_lit_0800a9cc:
    .word RAM_KEYBED_CURVE_TICKS    @ SRAM: Default keybed Break->Make velocity curve breakpoints [4800,1000,400,140] (0x20000058)

@ ---- keybed_handle_secondary_key (stock 0x0800A9D0) ----
@ v00.31: Wrap keybed entry through mod_v31_on_key (Metronome, DRUMS routing, Looper capture)
.global keybed_handle_secondary_key
.thumb_func
keybed_handle_secondary_key:
    push {r0, r1, r4, lr}
    bl mod_v31_on_key
    cmp r0, #0
    beq.n .L_v31_key_stock
    pop {r0, r1, r4, pc}
.L_v31_key_stock:
    pop {r0, r1, r4, lr}
    b.w stock_keybed_handle_secondary_key

.global stock_keybed_handle_secondary_key
.thumb_func
stock_keybed_handle_secondary_key:
    push {r2, r3, r4, r5, r6, lr}        @ 0x0800A9D0
    movs r4, r0                          @ 0x0800A9D2
    movs r5, r1                          @ 0x0800A9D4
    movs r0, #0                          @ 0x0800A9D6
    ldr.w r1, .L_lit_0800b414            @ 0x0800A9D8 | SRAM: 1 while ARP button is held (0x20003FAE)
    ldrb r1, [r1]                        @ 0x0800A9DC
    cmp r1, #1                           @ 0x0800A9DE
    bne.w .L_0800acf0                    @ 0x0800A9E0 | v00.31 (D3): dead NR secondary-key path removed
    ldrb r0, [r5]                        @ 0x0800A9E4
    cmp r0, #1                           @ 0x0800A9E6
    bne.w .L_0800ab2a                    @ 0x0800A9E8
    movs r0, #1                          @ 0x0800A9EC
    ldr.w r1, .L_lit_0800b418            @ 0x0800A9EE | SRAM: 1 if a secondary Arp parameter key was pressed while holding ARP (0x20003FAF)
    strb r0, [r1]                        @ 0x0800A9F2
    movs r0, r4                          @ 0x0800A9F4
    uxtb r0, r0                          @ 0x0800A9F6
    cmp r0, #8                           @ 0x0800A9F8
    bge.n .L_0800aa12                    @ 0x0800A9FA
    ldr.w r0, .L_lit_0800adc8            @ 0x0800A9FC | SRAM: Live Arp/NR parameters mirror (div @+2, mode @+3, oct @+4, swing @+5, latch @+6, clk @+7) (0x20003DD8)
    strb r4, [r0, #2]                    @ 0x0800AA00
    ldrb r1, [r0, #5]                    @ 0x0800AA02
    ldrb r0, [r0, #2]                    @ 0x0800AA04
    bl nr_step_service                   @ 0x0800AA06 | Process Note Repeat swing/gate phase & triggers
    movs r0, #1                          @ 0x0800AA0A
    bl fn_0800bd1e                       @ 0x0800AA0C
    b.n .L_0800aaf4                      @ 0x0800AA10
.L_0800aa12:
    movs r0, r4                          @ 0x0800AA12
    uxtb r0, r0                          @ 0x0800AA14
    subs r0, #8                          @ 0x0800AA16
    cmp r0, #6                           @ 0x0800AA18
    bhs.n .L_0800aa2c                    @ 0x0800AA1A
    subs.w r0, r4, #8                    @ 0x0800AA1C
    ldr.w r1, .L_lit_0800adc8            @ 0x0800AA20 | SRAM: Live Arp/NR parameters mirror (div @+2, mode @+3, oct @+4, swing @+5, latch @+6, clk @+7) (0x20003DD8)
    strb r0, [r1, #3]                    @ 0x0800AA24
    bl keybed_dispatch_note_event        @ 0x0800AA26 | Process key press/release in normal or Arp mode
    b.n .L_0800aaf4                      @ 0x0800AA2A
.L_0800aa2c:
    movs r0, r4                          @ 0x0800AA2C
    uxtb r0, r0                          @ 0x0800AA2E
    cmp r0, #0xe                         @ 0x0800AA30
    bne.n .L_0800aa54                    @ 0x0800AA32
    ldr.w r0, .L_lit_0800adc8            @ 0x0800AA34 | SRAM: Live Arp/NR parameters mirror (div @+2, mode @+3, oct @+4, swing @+5, latch @+6, clk @+7) (0x20003DD8)
    ldrb r1, [r0, #6]                    @ 0x0800AA38
    teq.w r1, #1                         @ 0x0800AA3A
    beq.n .L_0800aa44                    @ 0x0800AA3E
    movs r1, #1                          @ 0x0800AA40
    b.n .L_0800aa46                      @ 0x0800AA42
.L_0800aa44:
    movs r1, #0                          @ 0x0800AA44
.L_0800aa46:
    strb r1, [r0, #6]                    @ 0x0800AA46
    ldrb r0, [r0, #6]                    @ 0x0800AA48
    cmp r0, #0                           @ 0x0800AA4A
    bne.n .L_0800aaf4                    @ 0x0800AA4C
    bl fn_0800bd6c                       @ 0x0800AA4E
    b.n .L_0800aaf4                      @ 0x0800AA52
.L_0800aa54:
    movs r0, r4                          @ 0x0800AA54
    uxtb r0, r0                          @ 0x0800AA56
    subs r0, #0xf                        @ 0x0800AA58
    cmp r0, #4                           @ 0x0800AA5A
    bhs.n .L_0800aa6e                    @ 0x0800AA5C
    subs.w r0, r4, #0xf                  @ 0x0800AA5E
    ldr.w r1, .L_lit_0800adc8            @ 0x0800AA62 | SRAM: Live Arp/NR parameters mirror (div @+2, mode @+3, oct @+4, swing @+5, latch @+6, clk @+7) (0x20003DD8)
    strb r0, [r1, #4]                    @ 0x0800AA66
    bl keybed_dispatch_note_event        @ 0x0800AA68 | Process key press/release in normal or Arp mode
    b.n .L_0800aaf4                      @ 0x0800AA6C
.L_0800aa6e:
    movs r0, r4                          @ 0x0800AA6E
    uxtb r0, r0                          @ 0x0800AA70
    subs r0, #0x13                       @ 0x0800AA72
    cmp r0, #5                           @ 0x0800AA74
    bhs.n .L_0800aace                    @ 0x0800AA76
    uxtb r4, r4                          @ 0x0800AA78
    cmp r4, #0x13                        @ 0x0800AA7A
    beq.n .L_0800aa8e                    @ 0x0800AA7C
    blo.n .L_0800aabc                    @ 0x0800AA7E
    cmp r4, #0x15                        @ 0x0800AA80
    beq.n .L_0800aaa2                    @ 0x0800AA82
    blo.n .L_0800aa98                    @ 0x0800AA84
    cmp r4, #0x17                        @ 0x0800AA86
    beq.n .L_0800aab6                    @ 0x0800AA88
    blo.n .L_0800aaac                    @ 0x0800AA8A
    b.n .L_0800aabc                      @ 0x0800AA8C
.L_0800aa8e:
    movs r0, #0                          @ 0x0800AA8E
    ldr.w r1, .L_lit_0800adc8            @ 0x0800AA90 | SRAM: Live Arp/NR parameters mirror (div @+2, mode @+3, oct @+4, swing @+5, latch @+6, clk @+7) (0x20003DD8)
    strb r0, [r1, #5]                    @ 0x0800AA94
    b.n .L_0800aabc                      @ 0x0800AA96
.L_0800aa98:
    movs r0, #5                          @ 0x0800AA98
    ldr.w r1, .L_lit_0800adc8            @ 0x0800AA9A | SRAM: Live Arp/NR parameters mirror (div @+2, mode @+3, oct @+4, swing @+5, latch @+6, clk @+7) (0x20003DD8)
    strb r0, [r1, #5]                    @ 0x0800AA9E
    b.n .L_0800aabc                      @ 0x0800AAA0
.L_0800aaa2:
    movs r0, #9                          @ 0x0800AAA2
    ldr.w r1, .L_lit_0800adc8            @ 0x0800AAA4 | SRAM: Live Arp/NR parameters mirror (div @+2, mode @+3, oct @+4, swing @+5, latch @+6, clk @+7) (0x20003DD8)
    strb r0, [r1, #5]                    @ 0x0800AAA8
    b.n .L_0800aabc                      @ 0x0800AAAA
.L_0800aaac:
    movs r0, #0xb                        @ 0x0800AAAC
    ldr.w r1, .L_lit_0800adc8            @ 0x0800AAAE | SRAM: Live Arp/NR parameters mirror (div @+2, mode @+3, oct @+4, swing @+5, latch @+6, clk @+7) (0x20003DD8)
    strb r0, [r1, #5]                    @ 0x0800AAB2
    b.n .L_0800aabc                      @ 0x0800AAB4
.L_0800aab6:
    movs r0, #0xe                        @ 0x0800AAB6
    ldr.n r1, .L_lit_0800adc8            @ 0x0800AAB8 | SRAM: Live Arp/NR parameters mirror (div @+2, mode @+3, oct @+4, swing @+5, latch @+6, clk @+7) (0x20003DD8)
    strb r0, [r1, #5]                    @ 0x0800AABA
.L_0800aabc:
    ldr.n r0, .L_lit_0800adc8            @ 0x0800AABC | SRAM: Live Arp/NR parameters mirror (div @+2, mode @+3, oct @+4, swing @+5, latch @+6, clk @+7) (0x20003DD8)
    ldrb r1, [r0, #5]                    @ 0x0800AABE
    ldrb r0, [r0, #2]                    @ 0x0800AAC0
    bl nr_step_service                   @ 0x0800AAC2 | Process Note Repeat swing/gate phase & triggers
    movs r0, #1                          @ 0x0800AAC6
    bl fn_0800bd1e                       @ 0x0800AAC8
    b.n .L_0800aaf4                      @ 0x0800AACC
.L_0800aace:
    uxtb r4, r4                          @ 0x0800AACE
    cmp r4, #0x18                        @ 0x0800AAD0
    bne.n .L_0800aaf4                    @ 0x0800AAD2
    ldr.n r1, .L_lit_0800adc8            @ 0x0800AAD4 | SRAM: Live Arp/NR parameters mirror (div @+2, mode @+3, oct @+4, swing @+5, latch @+6, clk @+7) (0x20003DD8)
    ldrb r0, [r1, #7]                    @ 0x0800AAD6
    cmp r0, #0                           @ 0x0800AAD8
    bne.n .L_0800aaea                    @ 0x0800AADA
    movs r0, #1                          @ 0x0800AADC
    strb r0, [r1, #7]                    @ 0x0800AADE
    movs r0, #1                          @ 0x0800AAE0
    ldr.w r1, .L_lit_0800b41c            @ 0x0800AAE2 | SRAM: Active Clock Source (0=Internal, 1=External) (0x20004002)
    strb r0, [r1]                        @ 0x0800AAE6
    b.n .L_0800aaf4                      @ 0x0800AAE8
.L_0800aaea:
    movs r0, #0                          @ 0x0800AAEA
    strb r0, [r1, #7]                    @ 0x0800AAEC
    movs r0, #1                          @ 0x0800AAEE
    bl fn_0800bd1e                       @ 0x0800AAF0
.L_0800aaf4:
    ldr.n r4, .L_lit_0800adc8            @ 0x0800AAF4 | SRAM: Live Arp/NR parameters mirror (div @+2, mode @+3, oct @+4, swing @+5, latch @+6, clk @+7) (0x20003DD8)
    ldrb r0, [r4]                        @ 0x0800AAF6
    cmp r0, #1                           @ 0x0800AAF8
    bne.n .L_0800ab10                    @ 0x0800AAFA
    movs r0, #0x20                       @ 0x0800AAFC
    str r0, [sp]                         @ 0x0800AAFE
    movw r2, #0x1388                     @ 0x0800AB00
    movs r3, #0                          @ 0x0800AB04
    movs r1, #3                          @ 0x0800AB06
    movs r0, #0xa                        @ 0x0800AB08
    bl fn_0800e05c                       @ 0x0800AB0A
    b.n .L_0800ab22                      @ 0x0800AB0E
.L_0800ab10:
    movs r0, #0                          @ 0x0800AB10
    str r0, [sp]                         @ 0x0800AB12
    movw r2, #0x1388                     @ 0x0800AB14
    movs r3, #0                          @ 0x0800AB18
    movs r1, #3                          @ 0x0800AB1A
    movs r0, #0xa                        @ 0x0800AB1C
    bl fn_0800e05c                       @ 0x0800AB1E
.L_0800ab22:
    movs r0, r4                          @ 0x0800AB22
    bl fn_08010928                       @ 0x0800AB24
    b.n .L_0800adb6                      @ 0x0800AB28
.L_0800ab2a:
    ldrb r0, [r5]                        @ 0x0800AB2A
    cmp r0, #0                           @ 0x0800AB2C
    bne.w .L_0800adb6                    @ 0x0800AB2E
    ldr.n r1, .L_lit_0800adc8            @ 0x0800AB32 | SRAM: Live Arp/NR parameters mirror (div @+2, mode @+3, oct @+4, swing @+5, latch @+6, clk @+7) (0x20003DD8)
    ldrb r0, [r1, #1]                    @ 0x0800AB34
    cmp r0, #0                           @ 0x0800AB36
    bne.n .L_0800ab7c                    @ 0x0800AB38
    ldr.w r0, .L_lit_0800b420            @ 0x0800AB3A | SRAM: 1 when Internal Sounds speaker/SAM2635 output is ON (0x20004003)
    ldrb r0, [r0]                        @ 0x0800AB3E
    cmp r0, #0                           @ 0x0800AB40
    bne.n .L_0800ab5a                    @ 0x0800AB42
    movs r2, #0                          @ 0x0800AB44
    ldrh r0, [r5, #0x1c]                 @ 0x0800AB46
    uxtab r1, r0, r4                     @ 0x0800AB48
    sxth r1, r1                          @ 0x0800AB4C
    ldr.w r0, .L_lit_0800b424            @ 0x0800AB4E | SRAM: Current Keybed octave (0..8, default 4 = 0) (0x20003FD0)
    ldrb r0, [r0]                        @ 0x0800AB52
    bl usb_midi_send_note_off            @ 0x0800AB54 | Emit USB-MIDI Note Off (CIN 0x08)
    b.n .L_0800adb6                      @ 0x0800AB58
.L_0800ab5a:
    movs r2, #0                          @ 0x0800AB5A
    ldrh r0, [r5, #0x1c]                 @ 0x0800AB5C
    uxtab r1, r0, r4                     @ 0x0800AB5E
    sxth r1, r1                          @ 0x0800AB62
    movs r0, #0                          @ 0x0800AB64
    bl usb_midi_send_note_off            @ 0x0800AB66 | Emit USB-MIDI Note Off (CIN 0x08)
    movs r2, #0                          @ 0x0800AB6A
    ldrh r0, [r5, #0x1c]                 @ 0x0800AB6C
    uxtab r1, r0, r4                     @ 0x0800AB6E
    sxth r1, r1                          @ 0x0800AB72
    movs r0, #0                          @ 0x0800AB74
    bl sam_send_note_off                 @ 0x0800AB76 | Emit NoteOff to SAM2635 USART1
    b.n .L_0800adb6                      @ 0x0800AB7A
.L_0800ab7c:
    ldrb r0, [r1, #1]                    @ 0x0800AB7C
    cmp r0, #1                           @ 0x0800AB7E
    bne.w .L_0800adb6                    @ 0x0800AB80
    ldrb r0, [r1, #6]                    @ 0x0800AB84
    cmp r0, #0                           @ 0x0800AB86
    bne.w .L_0800adb6                    @ 0x0800AB88
    bl fn_0800bd6c                       @ 0x0800AB8C
    b.n .L_0800adb6                      @ 0x0800AB90
@ v00.31 (D3): dead RAM_NR_BTN_HELD secondary-key handler (.L_0800ab92..0x0800acee) and direct non-Arp keybed path (.L_0800acf8..0x0800ad86) removed; mod_v31_on_key intercepts both.
.L_0800acf0:
    ldr.n r6, .L_lit_0800adc8            @ 0x0800ACF0 | SRAM: Live Arp/NR parameters mirror (div @+2, mode @+3, oct @+4, swing @+5, latch @+6, clk @+7) (0x20003DD8)
    ldrb r0, [r6]                        @ 0x0800ACF2
    cmp r0, #0                           @ 0x0800ACF4
    beq.n .L_0800adb6                    @ v00.31 (D3): guard in case called with Arp off
.L_0800ad88:
    movs r0, #0                          @ 0x0800AD88
    bl fn_0800bd1e                       @ 0x0800AD8A
    ldrb r0, [r6, #6]                    @ 0x0800AD8E
    cmp r0, #0                           @ 0x0800AD90
    beq.n .L_0800ad9a                    @ 0x0800AD92
    ldrb r0, [r5]                        @ 0x0800AD94
    cmp r0, #1                           @ 0x0800AD96
    bne.n .L_0800ad9e                    @ 0x0800AD98
.L_0800ad9a:
    bl fn_0800bd6c                       @ 0x0800AD9A
.L_0800ad9e:
    movs r0, #1                          @ 0x0800AD9E
    strb r0, [r6, #1]                    @ 0x0800ADA0
.L_0800ada2:
    ldr.w r0, .L_lit_0800bab0            @ 0x0800ADA2 | SRAM: Active OLED screen/popup mode enum (0x20003FB9)
    ldrb r1, [r0]                        @ 0x0800ADA6
    cmp r1, #3                           @ 0x0800ADA8
    beq.n .L_0800adb2                    @ 0x0800ADAA
    ldrb r0, [r0]                        @ 0x0800ADAC
    cmp r0, #4                           @ 0x0800ADAE
    bne.n .L_0800adb6                    @ 0x0800ADB0
.L_0800adb2:
    bl fn_0800fbe0                       @ 0x0800ADB2
.L_0800adb6:
    pop {r0, r1, r4, r5, r6, pc}         @ 0x0800ADB6
    .p2alignw 2, 0x0000         @ align literal pool to 4 bytes
.L_lit_0800adbc:
    .word RAM_FLASH_SECTOR_CACHE    @ SRAM: 2 KiB RAM mirror for Last Page (0x0801F800) serials/cal/factory presets (0x20000EC8)
.L_lit_0800adc0:
    .word RAM_BLACK_KEY_SCALE       @ SRAM: Black-key velocity scale factor / 10 (default 9 -> 0.9x; SysEx 0x13) (0x2000042C)
.L_lit_0800adc4:
    .word RAM_ACTIVE_PRESET         @ SRAM: Active 215-byte AD21 preset RAM mirror (+205=voice, +206=drum_kit) (0x20003740)
.L_lit_0800adc8:
    .word RAM_LIVE_ARP_NR_CFG       @ SRAM: Live Arp/NR parameters mirror (div @+2, mode @+3, oct @+4, swing @+5, latch @+6, clk @+7) (0x20003DD8)
.L_lit_0800adcc:
    .word 0x002DC6C0                @ 0x002DC6C0
.L_lit_0800add0:
    .word RAM_ARP_CLOCK_CNT         @ SRAM: Global 24 PPQN pulse / Arp tick counter (0x20003F4C)
.L_lit_0800add4:
    .word RAM_TAP_HELD_FLAG         @ SRAM: 1 while TAP TEMPO button is held (0x20003FD6)
.L_lit_0800add8:
    .word RAM_KEYBED_TRANSPOSE      @ SRAM: Transpose setting / oct blink step (0x20003FD1)
.L_lit_0800addc:
    .word RAM_OCT_LED_DIR           @ SRAM: Octave LED blink direction/indicator (0x20003FD2)
.L_lit_0800ade0:
    .word RAM_KEYBED_SEMITONE_SHIFT  @ SRAM: Cumulative keybed transposition (octave * 12 + transpose - 12) (0x20003F9E)
.L_lit_0800ade4:
    .word RAM_TAP_COUNT_M1          @ SRAM: Tap Tempo tap count - 1 (1..3 valid intervals) (0x20003FD3)
.L_lit_0800ade8:
    .word HW_GPIOC_BASE             @ HW/Fixed: GPIOC (PC0..7 Keybed Cols out, PC8..15 Matrix Rows in) (0x40011000)
.L_lit_0800adec:
    .word RAM_KEY_SCAN_RING         @ SRAM: 32 x 16 B scan transition ring buffer (col, cur_rows, diff, tick_20us) (0x200029C0)
.L_lit_0800adf0:
    .word RAM_TICK_20US             @ SRAM: Monotonic 50 kHz (20 us) tick counter incremented in SysTick_Handler (0x20003F20)
.L_lit_0800adf4:
    .word HW_GPIOB_BASE             @ HW/Fixed: GPIOB (PB0..2 Mux, PB3..5 SPI1 LEDs, PB6..7 USART1, PB8..9 BtnCols, PB10..15 OLED/SRCLR) (0x40010C00)
.L_lit_0800ae00:
    .word ro_keybed_black_key_mask  @ .rodata -> ro_keybed_black_key_mask (0x0801BC20)
.L_lit_0800ae04:
    .word RAM_KEYBED_VEL_POINTS     @ SRAM: Keybed velocity interpolation targets [120, 64, 32, 0] (0x20000060)

@ v00.31 (K2): keybed_dispatch_note_event (1,572 B arp_rebuild_note_list) replaced by compact C implementation in mod_v31.c
    .p2alignw 2, 0x0000         @ align pool/data to 4 bytes
.L_lit_0800b404:
    .word RAM_BTN_STATES            @ SRAM: 12+ x 16 B button debounce & hold timer state structs (0x20003440)
.L_lit_0800b408:
    .word RAM_STARTUP_SPLASH_DONE   @ SRAM: Initial startup matrix/splash settled flag (0x20003FDC)
.L_lit_0800b414:
    .word RAM_ARP_BTN_HELD          @ SRAM: 1 while ARP button is held (0x20003FAE)
.L_lit_0800b418:
    .word RAM_ARP_SEC_MODIFIED      @ SRAM: 1 if a secondary Arp parameter key was pressed while holding ARP (0x20003FAF)
.L_lit_0800b41c:
    .word RAM_ARP_CLK_EXT_CUR       @ SRAM: Active Clock Source (0=Internal, 1=External) (0x20004002)
.L_lit_0800b420:
    .word RAM_INTERNAL_SOUNDS_ON    @ SRAM: 1 when Internal Sounds speaker/SAM2635 output is ON (0x20004003)
.L_lit_0800b424:
    .word RAM_KEYBED_OCTAVE         @ SRAM: Current Keybed octave (0..8, default 4 = 0) (0x20003FD0)

@ ---- arp_scheduler_tick (stock 0x0800B430) ----
@ Advance Arpeggiator clock, gate duration, and USB/SAM note emissions
.global arp_scheduler_tick
.thumb_func
arp_scheduler_tick:
    push.w {r2, r3, r4, r5, r6, r7, r8, lr} @ 0x0800B430
    movs r0, #0                          @ 0x0800B434
    ldr.w r0, .L_lit_0800beac            @ 0x0800B436 | SRAM: 1 while TAP TEMPO button is held (0x20003FD6)
    ldrb r1, [r0]                        @ 0x0800B43A
    cmp r1, #1                           @ 0x0800B43C
    bne.n .L_0800b478                    @ 0x0800B43E
    movs r1, #0                          @ 0x0800B440
    strb r1, [r0]                        @ 0x0800B442
    movs r0, #0                          @ 0x0800B444
    ldr.w r1, .L_lit_0800beb0            @ 0x0800B446 | SRAM: Note Repeat / Arp note-active flag (0x20003FD5)
    strb r0, [r1]                        @ 0x0800B44A
    ldr.w r0, .L_lit_0800beb4            @ 0x0800B44C | SRAM: Internal/External PPQN counter (0x20003F64)
    ldr r0, [r0]                         @ 0x0800B450
    ldr.w r1, .L_lit_0800beb8            @ 0x0800B452 | SRAM: Arp phase/clock step accumulator (0x20003F48)
    str r0, [r1]                         @ 0x0800B456
    movs r0, #1                          @ 0x0800B458
    ldr.w r1, .L_lit_0800bebc            @ 0x0800B45A | SRAM: Arp initialized octave tracker (0x2000042E)
    strb r0, [r1]                        @ 0x0800B45E
    movs r0, #1                          @ 0x0800B460
    ldr.w r1, .L_lit_0800bec0            @ 0x0800B462 | SRAM: Arp current step active flag (0x20003FDD)
    strb r0, [r1]                        @ 0x0800B466
    movs r0, #0                          @ 0x0800B468
    ldr.w r1, .L_lit_0800bec4            @ 0x0800B46A | SRAM: Arp initialized flag / step index (0x2000042D)
    strb r0, [r1]                        @ 0x0800B46E
    movs r0, #0                          @ 0x0800B470
    ldr.w r1, .L_lit_0800bec8            @ 0x0800B472 | SRAM: Current Arpeggiator sequence index (0x20003FA0)
    strh r0, [r1]                        @ 0x0800B476
.L_0800b478:
    ldr.w r0, .L_lit_0800beb0            @ 0x0800B478 | SRAM: Note Repeat / Arp note-active flag (0x20003FD5)
    ldrb r1, [r0]                        @ 0x0800B47C
    cmp r1, #1                           @ 0x0800B47E
    bne.w .L_0800b5a2                    @ 0x0800B480
    movs r1, #0                          @ 0x0800B484
    strb r1, [r0]                        @ 0x0800B486
    ldr.w r1, .L_lit_0800bebc            @ 0x0800B488 | SRAM: Arp initialized octave tracker (0x2000042E)
    movs r0, #1                          @ 0x0800B48C
    strb r0, [r1]                        @ 0x0800B48E
    ldr.w r2, .L_lit_0800bec0            @ 0x0800B490 | SRAM: Arp current step active flag (0x20003FDD)
    movs r0, #1                          @ 0x0800B494
    strb r0, [r2]                        @ 0x0800B496
    ldr.w r3, .L_lit_0800bec4            @ 0x0800B498 | SRAM: Arp initialized flag / step index (0x2000042D)
    movs r0, #0                          @ 0x0800B49C
    strb r0, [r3]                        @ 0x0800B49E
    ldr.w r4, .L_lit_0800beb4            @ 0x0800B4A0 | SRAM: Internal/External PPQN counter (0x20003F64)
    ldr r0, [r4]                         @ 0x0800B4A4
    ldr.w r5, .L_lit_0800c10c            @ 0x0800B4A6 | SRAM: Active Arp/NR swing percentage offset (0..14 -> 50%..64%) (0x20004001)
    ldr.w r6, .L_lit_0800becc            @ 0x0800B4AA | SRAM: Active Arp/NR time division index (0..7) (0x20004000)
    ldr.w r7, .L_lit_0800beb8            @ 0x0800B4AE | SRAM: Arp phase/clock step accumulator (0x20003F48)
    ldrb.w ip, [r6]                      @ 0x0800B4B2
    ldrb.w lr, [r5]                      @ 0x0800B4B6
    uxtab ip, lr, ip                     @ 0x0800B4BA
    lsls.w ip, ip, #1                    @ 0x0800B4BE
    udiv r0, r0, ip                      @ 0x0800B4C2
    ldrb.w ip, [r6]                      @ 0x0800B4C6
    ldrb.w lr, [r5]                      @ 0x0800B4CA
    uxtab ip, lr, ip                     @ 0x0800B4CE
    lsls.w ip, ip, #1                    @ 0x0800B4D2
    mul r0, ip, r0                       @ 0x0800B4D6
    str r0, [r7]                         @ 0x0800B4DA
    b.n .L_0800b4ee                      @ 0x0800B4DC
.L_0800b4de:
    movs r0, #0                          @ 0x0800B4DE
    strb r0, [r3]                        @ 0x0800B4E0
    ldr r0, [r7]                         @ 0x0800B4E2
    ldrb.w ip, [r5]                      @ 0x0800B4E4
    uxtab r0, r0, ip                     @ 0x0800B4E8
    str r0, [r7]                         @ 0x0800B4EC
.L_0800b4ee:
    ldr r0, [r4]                         @ 0x0800B4EE
    ldr.w ip, [r7]                       @ 0x0800B4F0
    cmp r0, ip                           @ 0x0800B4F4
    blo.n .L_0800b550                    @ 0x0800B4F6
    ldrb r0, [r1]                        @ 0x0800B4F8
    cmp r0, #0                           @ 0x0800B4FA
    beq.n .L_0800b504                    @ 0x0800B4FC
    movs r0, #0                          @ 0x0800B4FE
    strb r0, [r1]                        @ 0x0800B500
    b.n .L_0800b508                      @ 0x0800B502
.L_0800b504:
    movs r0, #1                          @ 0x0800B504
    strb r0, [r1]                        @ 0x0800B506
.L_0800b508:
    ldrb r0, [r2]                        @ 0x0800B508
    cmp r0, #0                           @ 0x0800B50A
    beq.n .L_0800b52a                    @ 0x0800B50C
    movs r0, #0                          @ 0x0800B50E
    strb r0, [r2]                        @ 0x0800B510
    ldrb r0, [r3]                        @ 0x0800B512
    cmp r0, #0                           @ 0x0800B514
    bne.n .L_0800b4de                    @ 0x0800B516
    movs r0, #1                          @ 0x0800B518
    strb r0, [r3]                        @ 0x0800B51A
    ldr r0, [r7]                         @ 0x0800B51C
    ldrb.w ip, [r6]                      @ 0x0800B51E
    uxtab r0, r0, ip                     @ 0x0800B522
    str r0, [r7]                         @ 0x0800B526
    b.n .L_0800b4ee                      @ 0x0800B528
.L_0800b52a:
    movs r0, #1                          @ 0x0800B52A
    strb r0, [r2]                        @ 0x0800B52C
    ldrb r0, [r3]                        @ 0x0800B52E
    cmp r0, #0                           @ 0x0800B530
    beq.n .L_0800b542                    @ 0x0800B532
    ldr r0, [r7]                         @ 0x0800B534
    ldrb.w ip, [r6]                      @ 0x0800B536
    uxtab r0, r0, ip                     @ 0x0800B53A
    str r0, [r7]                         @ 0x0800B53E
    b.n .L_0800b4ee                      @ 0x0800B540
.L_0800b542:
    ldr r0, [r7]                         @ 0x0800B542
    ldrb.w ip, [r5]                      @ 0x0800B544
    uxtab r0, r0, ip                     @ 0x0800B548
    str r0, [r7]                         @ 0x0800B54C
    b.n .L_0800b4ee                      @ 0x0800B54E
.L_0800b550:
    ldr.w r0, .L_lit_0800ba1c            @ 0x0800B550 | SRAM: Live Arp/NR parameters mirror (div @+2, mode @+3, oct @+4, swing @+5, latch @+6, clk @+7) (0x20003DD8)
    ldrb r0, [r0, #1]                    @ 0x0800B554
    cmp r0, #1                           @ 0x0800B556
    bne.n .L_0800b5a2                    @ 0x0800B558
    ldrb r0, [r1]                        @ 0x0800B55A
    cmp r0, #0                           @ 0x0800B55C
    beq.n .L_0800b5a2                    @ 0x0800B55E
    ldr.w r0, .L_lit_0800bed0            @ 0x0800B560 | SRAM: Arp sorted/chord note buffer A (0x200016C8)
    ldr.w r1, .L_lit_0800bec8            @ 0x0800B564 | SRAM: Current Arpeggiator sequence index (0x20003FA0)
    ldrh r1, [r1]                        @ 0x0800B568
    add.w r4, r0, r1, lsl #2             @ 0x0800B56A
    ldrsh.w r0, [r4]                     @ v00.31: route Arp Note Off through mod_v31 ISR queue
    bl mod_v31_on_arp_note_off_isr
.L_0800b5a2:
    movs r4, #0                          @ 0x0800B5A2
    ldr.w r7, .L_lit_0800ba1c            @ 0x0800B5A4 | SRAM: Live Arp/NR parameters mirror (div @+2, mode @+3, oct @+4, swing @+5, latch @+6, clk @+7) (0x20003DD8)
    ldrb r0, [r7, #7]                    @ 0x0800B5A8
    cmp r0, #0                           @ 0x0800B5AA
    bne.n .L_0800b5c2                    @ 0x0800B5AC
    ldr.w r0, .L_lit_0800beb4            @ 0x0800B5AE | SRAM: Internal/External PPQN counter (0x20003F64)
    ldr r0, [r0]                         @ 0x0800B5B2
    ldr.w r1, .L_lit_0800beb8            @ 0x0800B5B4 | SRAM: Arp phase/clock step accumulator (0x20003F48)
    ldr r1, [r1]                         @ 0x0800B5B8
    cmp r0, r1                           @ 0x0800B5BA
    blo.n .L_0800b5ec                    @ 0x0800B5BC
    movs r4, #1                          @ 0x0800B5BE
    b.n .L_0800b5ec                      @ 0x0800B5C0
.L_0800b5c2:
    ldr.w r0, .L_lit_0800bedc            @ 0x0800B5C2 | SRAM: 1 when external USB-MIDI 0xF8 Clock is locking Arp/NR (0x20003FF3)
    ldrb r0, [r0]                        @ 0x0800B5C6
    cmp r0, #1                           @ 0x0800B5C8
    bne.n .L_0800b5e0                    @ 0x0800B5CA
    ldr.w r0, .L_lit_0800beb4            @ 0x0800B5CC | SRAM: Internal/External PPQN counter (0x20003F64)
    ldr r0, [r0]                         @ 0x0800B5D0
    ldr.w r1, .L_lit_0800beb8            @ 0x0800B5D2 | SRAM: Arp phase/clock step accumulator (0x20003F48)
    ldr r1, [r1]                         @ 0x0800B5D6
    cmp r0, r1                           @ 0x0800B5D8
    blo.n .L_0800b5ec                    @ 0x0800B5DA
    movs r4, #1                          @ 0x0800B5DC
    b.n .L_0800b5ec                      @ 0x0800B5DE
.L_0800b5e0:
    ldr.w r0, .L_lit_0800bebc            @ 0x0800B5E0 | SRAM: Arp initialized octave tracker (0x2000042E)
    ldrb r0, [r0]                        @ 0x0800B5E4
    cmp r0, #0                           @ 0x0800B5E6
    bne.n .L_0800b5ec                    @ 0x0800B5E8
    movs r4, #1                          @ 0x0800B5EA
.L_0800b5ec:
    ldrb r0, [r7, #1]                    @ 0x0800B5EC
    cmp r0, #1                           @ 0x0800B5EE
    bne.n .L_0800b662                    @ 0x0800B5F0
    ldrb r0, [r7]                        @ 0x0800B5F2
    cmp r0, #0                           @ 0x0800B5F4
    beq.n .L_0800b602                    @ 0x0800B5F6
    ldr.w r0, .L_lit_0800bea8            @ 0x0800B5F8 | SRAM: Active held key bitmask / arp count (0x20003F9C)
    ldrh r0, [r0]                        @ 0x0800B5FC
    cmp r0, #0                           @ 0x0800B5FE
    bne.n .L_0800b662                    @ 0x0800B600
.L_0800b602:
    movs r0, #0                          @ 0x0800B602
    strb r0, [r7, #1]                    @ 0x0800B604
    movs r0, #0                          @ 0x0800B606
    ldr.w r1, .L_lit_0800c110            @ 0x0800B608 | SRAM: Current Arpeggiator phase/step toggle (0x20003FA2)
    strh r0, [r1]                        @ 0x0800B60C
    ldr.w r0, .L_lit_0800bebc            @ 0x0800B60E | SRAM: Arp initialized octave tracker (0x2000042E)
    ldrb r0, [r0]                        @ 0x0800B612
    cmp r0, #0                           @ 0x0800B614
    bne.n .L_0800b65a                    @ 0x0800B616
    ldr.w r0, .L_lit_0800bed0            @ 0x0800B618 | SRAM: Arp sorted/chord note buffer A (0x200016C8)
    ldr.w r1, .L_lit_0800bec8            @ 0x0800B61C | SRAM: Current Arpeggiator sequence index (0x20003FA0)
    ldrh r1, [r1]                        @ 0x0800B620
    add.w r5, r0, r1, lsl #2             @ 0x0800B622
    ldrsh.w r0, [r5]                     @ v00.31: route Arp Stop Note Off through mod_v31 ISR queue
    bl mod_v31_on_arp_note_off_isr
.L_0800b65a:
    movs r0, #0                          @ 0x0800B65A
    ldr.w r1, .L_lit_0800bec8            @ 0x0800B65C | SRAM: Current Arpeggiator sequence index (0x20003FA0)
    strh r0, [r1]                        @ 0x0800B660
.L_0800b662:
    uxtb r4, r4                          @ 0x0800B662
    cmp r4, #0                           @ 0x0800B664
    beq.w .L_0800b8f0                    @ 0x0800B666
    ldrb r0, [r7, #1]                    @ 0x0800B66A
    cmp r0, #1                           @ 0x0800B66C
    bne.w .L_0800b862                    @ 0x0800B66E
    ldr.w r4, .L_lit_0800bec8            @ 0x0800B672 | SRAM: Current Arpeggiator sequence index (0x20003FA0)
    ldrh r0, [r4]                        @ 0x0800B676
    cmp r0, #0                           @ 0x0800B678
    bne.w .L_0800b7a6                    @ 0x0800B67A
    ldr.w r5, .L_lit_0800bea8            @ 0x0800B67E | SRAM: Active held key bitmask / arp count (0x20003F9C)
    ldrh r0, [r5]                        @ 0x0800B682
    ldr.w r1, .L_lit_0800c110            @ 0x0800B684 | SRAM: Current Arpeggiator phase/step toggle (0x20003FA2)
    strh r0, [r1]                        @ 0x0800B688
    ldr.w r1, .L_lit_0800bab4            @ 0x0800B68A | SRAM: Arp held-key order / working buffer B (0x20001D18)
    ldr.w r6, .L_lit_0800bed0            @ 0x0800B68E | SRAM: Arp sorted/chord note buffer A (0x200016C8)
    movs r0, r6                          @ 0x0800B692
    movs r2, #0                          @ 0x0800B694
    b.n .L_0800b6aa                      @ 0x0800B696
.L_0800b698:
    ldrh r3, [r1]                        @ 0x0800B698
    strh r3, [r0]                        @ 0x0800B69A
    ldrb r3, [r1, #2]                    @ 0x0800B69C
    strb r3, [r0, #2]                    @ 0x0800B69E
    ldrb r3, [r1, #3]                    @ 0x0800B6A0
    strb r3, [r0, #3]                    @ 0x0800B6A2
    .inst.n 0x1D09              @ adds r1, r1, #4                  ; 0x0800B6A4
    .inst.n 0x1D00              @ adds r0, r0, #4                  ; 0x0800B6A6
    .inst.n 0x1C52              @ adds r2, r2, #1                  ; 0x0800B6A8
.L_0800b6aa:
    movs r3, r2                          @ 0x0800B6AA
    ldrh.w ip, [r5]                      @ 0x0800B6AC
    uxth r3, r3                          @ 0x0800B6B0
    cmp r3, ip                           @ 0x0800B6B2
    blo.n .L_0800b698                    @ 0x0800B6B4
    ldrb r0, [r7, #3]                    @ 0x0800B6B6
    cmp r0, #5                           @ 0x0800B6B8
    bne.n .L_0800b7a6                    @ 0x0800B6BA
    movs r7, #0                          @ 0x0800B6BC
    b.n .L_0800b798                      @ 0x0800B6BE
.L_0800b6c0:
    ldrh r0, [r5]                        @ 0x0800B6C0
    uxth r0, r0                          @ 0x0800B6C2
    lsrs r0, r0, #1                      @ 0x0800B6C4
    uxtb r0, r0                          @ 0x0800B6C6
    bl fn_08012d2a                       @ 0x0800B6C8
    mov r8, r0                           @ 0x0800B6CC
    ldrh r0, [r5]                        @ 0x0800B6CE
    uxth r0, r0                          @ 0x0800B6D0
    lsrs r0, r0, #1                      @ 0x0800B6D2
    uxtb r0, r0                          @ 0x0800B6D4
    bl fn_08012d2a                       @ 0x0800B6D6
    lsls.w r8, r8, #1                    @ 0x0800B6DA
    lsls r0, r0, #1                      @ 0x0800B6DE
    ldrsh.w r1, [r6, r8, lsl #2]         @ 0x0800B6E0
    strh.w r1, [sp]                      @ 0x0800B6E4
    add.w r1, r6, r8, lsl #2             @ 0x0800B6E8
    ldrb r1, [r1, #2]                    @ 0x0800B6EC
    strb.w r1, [sp, #2]                  @ 0x0800B6EE
    add.w r1, r6, r8, lsl #2             @ 0x0800B6F2
    ldrb r1, [r1, #3]                    @ 0x0800B6F6
    strb.w r1, [sp, #3]                  @ 0x0800B6F8
    ldrh.w r1, [r6, r0, lsl #2]          @ 0x0800B6FC
    strh.w r1, [r6, r8, lsl #2]          @ 0x0800B700
    add.w r1, r6, r0, lsl #2             @ 0x0800B704
    ldrb r1, [r1, #2]                    @ 0x0800B708
    add.w r2, r6, r8, lsl #2             @ 0x0800B70A
    strb r1, [r2, #2]                    @ 0x0800B70E
    add.w r1, r6, r0, lsl #2             @ 0x0800B710
    ldrb r1, [r1, #3]                    @ 0x0800B714
    add.w r2, r6, r8, lsl #2             @ 0x0800B716
    strb r1, [r2, #3]                    @ 0x0800B71A
    ldrh.w r1, [sp]                      @ 0x0800B71C
    strh.w r1, [r6, r0, lsl #2]          @ 0x0800B720
    ldrb.w r1, [sp, #2]                  @ 0x0800B724
    add.w r2, r6, r0, lsl #2             @ 0x0800B728
    strb r1, [r2, #2]                    @ 0x0800B72C
    ldrb.w r1, [sp, #3]                  @ 0x0800B72E
    add.w r2, r6, r0, lsl #2             @ 0x0800B732
    strb r1, [r2, #3]                    @ 0x0800B736
    adds.w r8, r8, #1                    @ 0x0800B738
    .inst.n 0x1C40              @ adds r0, r0, #1                  ; 0x0800B73C
    ldrsh.w r1, [r6, r8, lsl #2]         @ 0x0800B73E
    strh.w r1, [sp]                      @ 0x0800B742
    add.w r1, r6, r8, lsl #2             @ 0x0800B746
    ldrb r1, [r1, #2]                    @ 0x0800B74A
    strb.w r1, [sp, #2]                  @ 0x0800B74C
    add.w r1, r6, r8, lsl #2             @ 0x0800B750
    ldrb r1, [r1, #3]                    @ 0x0800B754
    strb.w r1, [sp, #3]                  @ 0x0800B756
    ldrh.w r1, [r6, r0, lsl #2]          @ 0x0800B75A
    strh.w r1, [r6, r8, lsl #2]          @ 0x0800B75E
    add.w r1, r6, r0, lsl #2             @ 0x0800B762
    ldrb r1, [r1, #2]                    @ 0x0800B766
    add.w r2, r6, r8, lsl #2             @ 0x0800B768
    strb r1, [r2, #2]                    @ 0x0800B76C
    add.w r1, r6, r0, lsl #2             @ 0x0800B76E
    ldrb r1, [r1, #3]                    @ 0x0800B772
    add.w r2, r6, r8, lsl #2             @ 0x0800B774
    strb r1, [r2, #3]                    @ 0x0800B778
    ldrh.w r1, [sp]                      @ 0x0800B77A
    strh.w r1, [r6, r0, lsl #2]          @ 0x0800B77E
    ldrb.w r1, [sp, #2]                  @ 0x0800B782
    add.w r2, r6, r0, lsl #2             @ 0x0800B786
    strb r1, [r2, #2]                    @ 0x0800B78A
    ldrb.w r1, [sp, #3]                  @ 0x0800B78C
    add.w r0, r6, r0, lsl #2             @ 0x0800B790
    strb r1, [r0, #3]                    @ 0x0800B794
    .inst.n 0x1C7F              @ adds r7, r7, #1                  ; 0x0800B796
.L_0800b798:
    movs r0, r7                          @ 0x0800B798
    ldrh r1, [r5]                        @ 0x0800B79A
    uxth r1, r1                          @ 0x0800B79C
    lsrs r1, r1, #1                      @ 0x0800B79E
    uxth r0, r0                          @ 0x0800B7A0
    cmp r0, r1                           @ 0x0800B7A2
    blo.n .L_0800b6c0                    @ 0x0800B7A4
.L_0800b7a6:
    ldr.w r2, .L_lit_0800bed0            @ 0x0800B7A6 | SRAM: Arp sorted/chord note buffer A (0x200016C8)
    ldrh r0, [r4]                        @ 0x0800B7AA
    add.w r5, r2, r0, lsl #2             @ 0x0800B7AC
    ldr.w r1, .L_lit_0800bebc            @ 0x0800B7B0 | SRAM: Arp initialized octave tracker (0x2000042E)
    ldrb r0, [r1]                        @ 0x0800B7B4
    cmp r0, #1                           @ 0x0800B7B6
    bne.n .L_0800b7dc                    @ 0x0800B7B8
    ldrb r0, [r5, #2]                    @ 0x0800B7BA
    cmp r0, #0                           @ 0x0800B7BC
    bne.n .L_0800b7dc                    @ 0x0800B7BE
    ldrh r0, [r4]                        @ 0x0800B7C0
    .inst.n 0x1C40              @ adds r0, r0, #1                  ; 0x0800B7C2
    strh r0, [r4]                        @ 0x0800B7C4
    ldrh r0, [r4]                        @ 0x0800B7C6
    ldr.w r3, .L_lit_0800c110            @ 0x0800B7C8 | SRAM: Current Arpeggiator phase/step toggle (0x20003FA2)
    ldrh r3, [r3]                        @ 0x0800B7CC
    cmp r0, r3                           @ 0x0800B7CE
    blo.n .L_0800b7d6                    @ 0x0800B7D0
    movs r0, #0                          @ 0x0800B7D2
    strh r0, [r4]                        @ 0x0800B7D4
.L_0800b7d6:
    ldrh r0, [r4]                        @ 0x0800B7D6
    add.w r5, r2, r0, lsl #2             @ 0x0800B7D8
.L_0800b7dc:
    ldrb r0, [r1]                        @ 0x0800B7DC
    cmp r0, #1                           @ 0x0800B7DE
    bne.n .L_0800b818                    @ 0x0800B7E0
    ldrsh.w r0, [r5]                     @ v00.31: route Arp Note On through mod_v31 ISR queue
    ldrb r1, [r5, #3]
    bl mod_v31_on_arp_note_on_isr
    b.n .L_0800b84c
.L_0800b818:
    ldrsh.w r0, [r5]                     @ v00.31: route Arp Note Off through mod_v31 ISR queue
    bl mod_v31_on_arp_note_off_isr
.L_0800b84c:
    ldrh r0, [r4]                        @ 0x0800B84C
    .inst.n 0x1C40              @ adds r0, r0, #1                  ; 0x0800B84E
    strh r0, [r4]                        @ 0x0800B850
    ldrh r0, [r4]                        @ 0x0800B852
    ldr.w r1, .L_lit_0800c110            @ 0x0800B854 | SRAM: Current Arpeggiator phase/step toggle (0x20003FA2)
    ldrh r1, [r1]                        @ 0x0800B858
    cmp r0, r1                           @ 0x0800B85A
    blo.n .L_0800b862                    @ 0x0800B85C
    movs r0, #0                          @ 0x0800B85E
    strh r0, [r4]                        @ 0x0800B860
.L_0800b862:
    ldr.w r4, .L_lit_0800bebc            @ 0x0800B862 | SRAM: Arp initialized octave tracker (0x2000042E)
    ldrb r0, [r4]                        @ 0x0800B866
    bl mod_v31_on_nr_gate_isr            @ v00.31: defer Drums NR step to main loop (replaces fn_080134f6)
    ldrb r0, [r4]                        @ 0x0800B86C
    cmp r0, #1                           @ 0x0800B86E
    bne.n .L_0800b878                    @ 0x0800B870
    movs r0, #0                          @ 0x0800B872
    strb r0, [r4]                        @ 0x0800B874
    b.n .L_0800b87c                      @ 0x0800B876
.L_0800b878:
    movs r0, #1                          @ 0x0800B878
    strb r0, [r4]                        @ 0x0800B87A
.L_0800b87c:
    ldr.w r0, .L_lit_0800bec0            @ 0x0800B87C | SRAM: Arp current step active flag (0x20003FDD)
    ldrb r1, [r0]                        @ 0x0800B880
    cmp r1, #1                           @ 0x0800B882
    bne.n .L_0800b8c0                    @ 0x0800B884
    movs r1, #0                          @ 0x0800B886
    strb r1, [r0]                        @ 0x0800B888
    ldr.w r0, .L_lit_0800bec4            @ 0x0800B88A | SRAM: Arp initialized flag / step index (0x2000042D)
    ldrb r1, [r0]                        @ 0x0800B88E
    cmp r1, #1                           @ 0x0800B890
    bne.n .L_0800b8aa                    @ 0x0800B892
    movs r1, #0                          @ 0x0800B894
    strb r1, [r0]                        @ 0x0800B896
    ldr.w r0, .L_lit_0800beb8            @ 0x0800B898 | SRAM: Arp phase/clock step accumulator (0x20003F48)
    ldr r1, [r0]                         @ 0x0800B89C
    ldr.w r2, .L_lit_0800c10c            @ 0x0800B89E | SRAM: Active Arp/NR swing percentage offset (0..14 -> 50%..64%) (0x20004001)
    ldrb r2, [r2]                        @ 0x0800B8A2
    adds r1, r1, r2                      @ 0x0800B8A4
    str r1, [r0]                         @ 0x0800B8A6
    b.n .L_0800b8f0                      @ 0x0800B8A8
.L_0800b8aa:
    movs r1, #1                          @ 0x0800B8AA
    strb r1, [r0]                        @ 0x0800B8AC
    ldr.w r0, .L_lit_0800beb8            @ 0x0800B8AE | SRAM: Arp phase/clock step accumulator (0x20003F48)
    ldr r1, [r0]                         @ 0x0800B8B2
    ldr.w r2, .L_lit_0800becc            @ 0x0800B8B4 | SRAM: Active Arp/NR time division index (0..7) (0x20004000)
    ldrb r2, [r2]                        @ 0x0800B8B8
    adds r1, r1, r2                      @ 0x0800B8BA
    str r1, [r0]                         @ 0x0800B8BC
    b.n .L_0800b8f0                      @ 0x0800B8BE
.L_0800b8c0:
    movs r1, #1                          @ 0x0800B8C0
    strb r1, [r0]                        @ 0x0800B8C2
    ldr.w r0, .L_lit_0800bec4            @ 0x0800B8C4 | SRAM: Arp initialized flag / step index (0x2000042D)
    ldrb r0, [r0]                        @ 0x0800B8C8
    cmp r0, #1                           @ 0x0800B8CA
    bne.n .L_0800b8e0                    @ 0x0800B8CC
    ldr.w r0, .L_lit_0800beb8            @ 0x0800B8CE | SRAM: Arp phase/clock step accumulator (0x20003F48)
    ldr r1, [r0]                         @ 0x0800B8D2
    ldr.w r2, .L_lit_0800becc            @ 0x0800B8D4 | SRAM: Active Arp/NR time division index (0..7) (0x20004000)
    ldrb r2, [r2]                        @ 0x0800B8D8
    adds r1, r1, r2                      @ 0x0800B8DA
    str r1, [r0]                         @ 0x0800B8DC
    b.n .L_0800b8f0                      @ 0x0800B8DE
.L_0800b8e0:
    ldr.w r0, .L_lit_0800beb8            @ 0x0800B8E0 | SRAM: Arp phase/clock step accumulator (0x20003F48)
    ldr r1, [r0]                         @ 0x0800B8E4
    ldr.w r2, .L_lit_0800c10c            @ 0x0800B8E6 | SRAM: Active Arp/NR swing percentage offset (0..14 -> 50%..64%) (0x20004001)
    ldrb r2, [r2]                        @ 0x0800B8EA
    adds r1, r1, r2                      @ 0x0800B8EC
    str r1, [r0]                         @ 0x0800B8EE
.L_0800b8f0:
    pop.w {r0, r1, r4, r5, r6, r7, r8, pc} @ 0x0800B8F0
    .p2alignw 2, 0x0000         @ align literal pool to 4 bytes
@ fn_0800b8f8, fn_0800b970, fn_0800b9e8 (dead octave stubs) removed in v00.31 (D3)
.L_lit_0800ba1c:
    .word RAM_LIVE_ARP_NR_CFG       @ SRAM: Live Arp/NR parameters mirror (div @+2, mode @+3, oct @+4, swing @+5, latch @+6, clk @+7) (0x20003DD8)

@ ---- arp_or_nr_bpm_nudge (stock 0x0800BA20) ----
@ Stop Arp/NR notes or adjust tempo from tap/encoder
.global arp_or_nr_bpm_nudge
.thumb_func
arp_or_nr_bpm_nudge:
    push {r3, r4, r5, lr}                @ 0x0800BA20
    ldr.w r0, .L_lit_0800beb4            @ 0x0800BA22 | SRAM: Internal/External PPQN counter (0x20003F64)
    ldr r1, [r0]                         @ 0x0800BA26
    ldr.w r0, .L_lit_0800c2e8            @ 0x0800BA28 | SRAM: Global 24 PPQN pulse / Arp tick counter (0x20003F4C)
    ldr r2, [r0]                         @ 0x0800BA2C
    cmp r1, r2                           @ 0x0800BA2E
    blo.n .L_0800ba72                    @ 0x0800BA30
    ldr r1, [r0]                         @ 0x0800BA32
    adds r1, #0x60                       @ 0x0800BA34
    str r1, [r0]                         @ 0x0800BA36
    @ v00.31 (D-020): LED 11 beat pulse is driven in exact phase lock with LED 5 from mod_v31_tick();
    @ keep .L_0800ba72 below so tap_tempo_press 100 ms flashes still auto-clear cleanly.
    b.n .L_0800ba72
.L_0800ba72:
    ldr.w r0, .L_lit_0800c2f4            @ 0x0800BA72 | SRAM: Tap Tempo window reset flag (0x20003FD7)
    ldrb r1, [r0]                        @ 0x0800BA76
    cmp r1, #1                           @ 0x0800BA78
    bne.n .L_0800baae                    @ 0x0800BA7A
    ldr.w r1, .L_lit_0800c2fc            @ 0x0800BA7C | SRAM: Tap Tempo LED beat flash timestamp (0x20003E90)
    ldrd r2, r3, [r1]                    @ 0x0800BA80
    ldr.w r1, .L_lit_0800c2f8            @ 0x0800BA84 | SRAM: Monotonic 50 kHz (20 us) tick counter incremented in SysTick_Handler (0x20003F20)
    ldrd r4, r5, [r1]                    @ 0x0800BA88
    subs r2, r4, r2                      @ 0x0800BA8C
    sbcs.w r3, r5, r3                    @ 0x0800BA8E
    movw r4, #0x1388                     @ 0x0800BA92
    movs r5, #0                          @ 0x0800BA96
    cmp r3, r5                           @ 0x0800BA98
    blo.n .L_0800baae                    @ 0x0800BA9A
    bhi.n .L_0800baa2                    @ 0x0800BA9C
    cmp r2, r4                           @ 0x0800BA9E
    blo.n .L_0800baae                    @ 0x0800BAA0
.L_0800baa2:
    movs r1, #0                          @ 0x0800BAA2
    strb r1, [r0]                        @ 0x0800BAA4
    movs r1, #0                          @ 0x0800BAA6
    movs r0, #0xb                        @ 0x0800BAA8
    bl led_set_brightness                @ 0x0800BAAA | Set LED brightness 0..32 (clamps backlit panel LEDs 2..
.L_0800baae:
    pop {r0, r4, r5, pc}                 @ 0x0800BAAE
    .p2alignw 2, 0x0000         @ align literal pool to 4 bytes
.L_lit_0800bab0:
    .word RAM_UI_SCREEN_MODE        @ SRAM: Active OLED screen/popup mode enum (0x20003FB9)
.L_lit_0800bab4:
    .word RAM_ARP_NOTE_LIST_B       @ SRAM: Arp held-key order / working buffer B (0x20001D18)
@ .L_lit_0800bab8 & .L_lit_0800babc (only used by old keybed_dispatch_note_event) removed in v00.31 (K2)

@ ---- tap_tempo_press (stock 0x0800BAC0) ----
@ Tap Tempo beat estimator (250..1000 ms across 2..4 taps, 60..240 BPM)
.global tap_tempo_press
.thumb_func
tap_tempo_press:
    push {r3, r4, r5, r6, r7, lr}        @ 0x0800BAC0
    ldr.w r2, .L_lit_0800c300            @ 0x0800BAC2 | SRAM: Last Tap Tempo button press timestamp (delta 250..1000 ms) (0x20003EA8)
    ldrd r0, r1, [r2]                    @ 0x0800BAC6
    ldr.w r4, .L_lit_0800c2f8            @ 0x0800BACA | SRAM: Monotonic 50 kHz (20 us) tick counter incremented in SysTick_Handler (0x20003F20)
    ldrd r6, r7, [r4]                    @ 0x0800BACE
    subs r0, r6, r0                      @ 0x0800BAD2
    sbcs.w r1, r7, r1                    @ 0x0800BAD4
    ldrd r6, r7, [r4]                    @ 0x0800BAD8
    strd r6, r7, [r2]                    @ 0x0800BADC
    movw r2, #0x30d4                     @ 0x0800BAE0
    movs r3, #0                          @ 0x0800BAE4
    subs r2, r0, r2                      @ 0x0800BAE6
    sbcs.w r3, r1, r3                    @ 0x0800BAE8
    movw r6, #0xf425                     @ v00.31: widen tap tempo min BPM from 60 (0x927d) to 40 (0xf425)
    movs r7, #0                          @ 0x0800BAF0
    cmp r3, r7                           @ 0x0800BAF2
    bhi.n .L_0800bb06                    @ 0x0800BAF4
    blo.n .L_0800bafc                    @ 0x0800BAF6
    cmp r2, r6                           @ 0x0800BAF8
    bhs.n .L_0800bb06                    @ 0x0800BAFA
.L_0800bafc:
    ldr.w r2, .L_lit_0800c2ec            @ 0x0800BAFC | SRAM: Live Arp/NR parameters mirror (div @+2, mode @+3, oct @+4, swing @+5, latch @+6, clk @+7) (0x20003DD8)
    ldrb r3, [r2, #7]                    @ 0x0800BB00
    cmp r3, #1                           @ 0x0800BB02
    bne.n .L_0800bb18                    @ 0x0800BB04
.L_0800bb06:
    movs r0, #0                          @ 0x0800BB06
    ldr.w r1, .L_lit_0800c304            @ 0x0800BB08 | SRAM: Tap Tempo circular buffer write slot (0x20003FDE)
    strb r0, [r1]                        @ 0x0800BB0C
    movs r0, #0                          @ 0x0800BB0E
    ldr.w r1, .L_lit_0800c308            @ 0x0800BB10 | SRAM: Tap Tempo valid sample count (0x20003FDF)
    strb r0, [r1]                        @ 0x0800BB14
    b.n .L_0800bbca                      @ 0x0800BB16
.L_0800bb18:
    ldr.w r5, .L_lit_0800c304            @ 0x0800BB18 | SRAM: Tap Tempo circular buffer write slot (0x20003FDE)
    ldr.w r3, .L_lit_0800c30c            @ 0x0800BB1C | SRAM: Recent Tap Tempo tap-interval history array (0x20003D18)
    ldrb r6, [r5]                        @ 0x0800BB20
    add.w r6, r3, r6, lsl #3             @ 0x0800BB22
    strd r0, r1, [r6]                    @ 0x0800BB26
    ldrb r0, [r5]                        @ 0x0800BB2A
    .inst.n 0x1C40              @ adds r0, r0, #1                  ; 0x0800BB2C
    strb r0, [r5]                        @ 0x0800BB2E
    ldr.w r1, .L_lit_0800c308            @ 0x0800BB30 | SRAM: Tap Tempo valid sample count (0x20003FDF)
    ldrb r0, [r1]                        @ 0x0800BB34
    cmp r0, #0                           @ 0x0800BB36
    bne.n .L_0800bb4a                    @ 0x0800BB38
    ldrb r0, [r5]                        @ 0x0800BB3A
    ldr.w r6, .L_lit_0800c310            @ 0x0800BB3C | SRAM: Tap Tempo tap count - 1 (1..3 valid intervals) (0x20003FD3)
    ldrb r6, [r6]                        @ 0x0800BB40
    cmp r0, r6                           @ 0x0800BB42
    blo.n .L_0800bb4a                    @ 0x0800BB44
    movs r0, #1                          @ 0x0800BB46
    strb r0, [r1]                        @ 0x0800BB48
.L_0800bb4a:
    ldrb r0, [r1]                        @ 0x0800BB4A
    cmp r0, #1                           @ 0x0800BB4C
    bne.n .L_0800bbca                    @ 0x0800BB4E
    ldr.w r6, .L_lit_0800c310            @ 0x0800BB50 | SRAM: Tap Tempo tap count - 1 (1..3 valid intervals) (0x20003FD3)
    ldrb r0, [r5]                        @ 0x0800BB54
    ldrb r1, [r6]                        @ 0x0800BB56
    cmp r0, r1                           @ 0x0800BB58
    blo.n .L_0800bb60                    @ 0x0800BB5A
    movs r0, #0                          @ 0x0800BB5C
    strb r0, [r5]                        @ 0x0800BB5E
.L_0800bb60:
    movs r7, #0                          @ 0x0800BB60
    movs r5, #0                          @ 0x0800BB62
    b.n .L_0800bb76                      @ 0x0800BB64
.L_0800bb66:
    movs r0, r5                          @ 0x0800BB66
    uxtb r0, r0                          @ 0x0800BB68
    add.w r0, r3, r0, lsl #3             @ 0x0800BB6A
    ldrd r0, r1, [r0]                    @ 0x0800BB6E
    adds r7, r0, r7                      @ 0x0800BB72
    .inst.n 0x1C6D              @ adds r5, r5, #1                  ; 0x0800BB74
.L_0800bb76:
    movs r0, r5                          @ 0x0800BB76
    ldrb r1, [r6]                        @ 0x0800BB78
    uxtb r0, r0                          @ 0x0800BB7A
    cmp r0, r1                           @ 0x0800BB7C
    blo.n .L_0800bb66                    @ 0x0800BB7E
    ldrb r0, [r6]                        @ 0x0800BB80
    udiv r5, r7, r0                      @ 0x0800BB82
    ldr.w r0, .L_lit_0800c314            @ 0x0800BB86
    udiv r0, r0, r5                      @ 0x0800BB8A
    strh r0, [r2, #0x10]                 @ 0x0800BB8E
    bl fn_0800fbe0                       @ 0x0800BB90
    movs r0, #0x60                       @ 0x0800BB94
    udiv r1, r5, r0                      @ 0x0800BB96
    movs r0, #0                          @ 0x0800BB9A
    bl arp_nr_recalc_period              @ 0x0800BB9C | Compute 20 us ticks per step = (3,000,000 / bpm) / 96
    movs r0, #0x60                       @ 0x0800BBA0
    ldr.w r1, .L_lit_0800c2e8            @ 0x0800BBA2 | SRAM: Global 24 PPQN pulse / Arp tick counter (0x20003F4C)
    str r0, [r1]                         @ 0x0800BBA6
    movs r0, #1                          @ 0x0800BBA8
    ldr.n r1, .L_lit_0800beac            @ 0x0800BBAA | SRAM: 1 while TAP TEMPO button is held (0x20003FD6)
    strb r0, [r1]                        @ 0x0800BBAC
    movs r0, #1                          @ 0x0800BBAE
    ldr.w r1, .L_lit_0800c2f4            @ 0x0800BBB0 | SRAM: Tap Tempo window reset flag (0x20003FD7)
    strb r0, [r1]                        @ 0x0800BBB4
    ldrd r0, r1, [r4]                    @ 0x0800BBB6
    ldr.w r2, .L_lit_0800c2fc            @ 0x0800BBBA | SRAM: Tap Tempo LED beat flash timestamp (0x20003E90)
    strd r0, r1, [r2]                    @ 0x0800BBBE
    movs r1, #0x20                       @ 0x0800BBC2
    movs r0, #0xb                        @ 0x0800BBC4
    bl led_set_brightness                @ 0x0800BBC6 | Set LED brightness 0..32 (clamps backlit panel LEDs 2..
.L_0800bbca:
    pop {r0, r4, r5, r6, r7, pc}         @ 0x0800BBCA

@ arp_toggle_on_off (shadowed by mod_v31_on_btn_release) removed in v00.31 (D3)

@ ---- sustain_pedal_poll (stock 0x0800BC04) ----
@ Sample PA6 sustain pedal -> emit CC 64 (127/0) on USB + SAM2635
.global sustain_pedal_poll
.thumb_func
sustain_pedal_poll:
    push {r4, lr}                        @ 0x0800BC04
    movs r1, #0x40                       @ 0x0800BC06
    ldr.w r0, .L_lit_0800c318            @ 0x0800BC08 | HW/Fixed: GPIOA (PA0..2 ADC muxes, PA3..4 Enc, PA5 Batt, PA6 Sust, PA15 AMP_MUTE) (0x40010800)
    bl mod_read_sustain_pin              @ v00.26 remote debug hook
    cmp r0, #0                           @ 0x0800BC10
    bne.n .L_0800bc82                    @ 0x0800BC12
    ldr.w r1, .L_lit_0800c31c            @ 0x0800BC14 | SRAM: Debounced Sustain Pedal (PA6) state (0=up, 1=down) (0x20003FD8)
    ldrb r0, [r1]                        @ 0x0800BC18
    cmp r0, #0                           @ 0x0800BC1A
    bne.n .L_0800bc34                    @ 0x0800BC1C
    ldr.w r0, .L_lit_0800c2f8            @ 0x0800BC1E | SRAM: Monotonic 50 kHz (20 us) tick counter incremented in SysTick_Handler (0x20003F20)
    ldrd r2, r3, [r0]                    @ 0x0800BC22
    ldr.w r0, .L_lit_0800c320            @ 0x0800BC26 | SRAM: Sustain pedal (PA6) raw sample timestamp (0x20003E98)
    strd r2, r3, [r0]                    @ 0x0800BC2A
    movs r0, #1                          @ 0x0800BC2E
    strb r0, [r1]                        @ 0x0800BC30
    b.n .L_0800bcc0                      @ 0x0800BC32
.L_0800bc34:
    ldrb r0, [r1]                        @ 0x0800BC34
    cmp r0, #1                           @ 0x0800BC36
    bne.n .L_0800bcc0                    @ 0x0800BC38
    ldr.w r0, .L_lit_0800c320            @ 0x0800BC3A | SRAM: Sustain pedal (PA6) raw sample timestamp (0x20003E98)
    ldrd r2, r3, [r0]                    @ 0x0800BC3E
    cmp r3, #0                           @ 0x0800BC42
    blo.n .L_0800bcc0                    @ 0x0800BC44
    bhi.n .L_0800bc4c                    @ 0x0800BC46
    cmp r2, #0x65                        @ 0x0800BC48
    blo.n .L_0800bcc0                    @ 0x0800BC4A
.L_0800bc4c:
    movs r0, #2                          @ 0x0800BC4C
    strb r0, [r1]                        @ 0x0800BC4E
    ldr.n r0, .L_lit_0800bed4            @ 0x0800BC50 | SRAM: 1 when Internal Sounds speaker/SAM2635 output is ON (0x20004003)
    ldrb r0, [r0]                        @ 0x0800BC52
    cmp r0, #0                           @ 0x0800BC54
    bne.n .L_0800bc66                    @ 0x0800BC56
    movs r2, #0x7f                       @ 0x0800BC58
    movs r1, #0x40                       @ 0x0800BC5A
    ldr.n r0, .L_lit_0800bed8            @ 0x0800BC5C | SRAM: Current Keybed octave (0..8, default 4 = 0) (0x20003FD0)
    ldrb r0, [r0]                        @ 0x0800BC5E
    bl usb_midi_send_cc                  @ 0x0800BC60 | Emit USB-MIDI Control Change (CIN 0x0B)
    b.n .L_0800bc7a                      @ 0x0800BC64
.L_0800bc66:
    movs r2, #0x7f                       @ 0x0800BC66
    movs r1, #0x40                       @ 0x0800BC68
    movs r0, #0                          @ 0x0800BC6A
    bl usb_midi_send_cc                  @ 0x0800BC6C | Emit USB-MIDI Control Change (CIN 0x0B)
    movs r2, #0x7f                       @ 0x0800BC70
    movs r1, #0x40                       @ 0x0800BC72
    movs r0, #0                          @ 0x0800BC74
    bl sam_send_cc                       @ 0x0800BC76 | Emit 3-byte CC/RPN/NRPN message to SAM2635 USART1
.L_0800bc7a:
    @ v00.31 (F7): removed Sustain OLED popup (fn_0801025c)
    b.n .L_0800bcc0                      @ 0x0800BC80
.L_0800bc82:
    ldr.w r4, .L_lit_0800c31c            @ 0x0800BC82 | SRAM: Debounced Sustain Pedal (PA6) state (0=up, 1=down) (0x20003FD8)
    ldrb r0, [r4]                        @ 0x0800BC86
    cmp r0, #2                           @ 0x0800BC88
    bne.n .L_0800bcbc                    @ 0x0800BC8A
    ldr.n r0, .L_lit_0800bed4            @ 0x0800BC8C | SRAM: 1 when Internal Sounds speaker/SAM2635 output is ON (0x20004003)
    ldrb r0, [r0]                        @ 0x0800BC8E
    cmp r0, #0                           @ 0x0800BC90
    bne.n .L_0800bca2                    @ 0x0800BC92
    movs r2, #0                          @ 0x0800BC94
    movs r1, #0x40                       @ 0x0800BC96
    ldr.n r0, .L_lit_0800bed8            @ 0x0800BC98 | SRAM: Current Keybed octave (0..8, default 4 = 0) (0x20003FD0)
    ldrb r0, [r0]                        @ 0x0800BC9A
    bl usb_midi_send_cc                  @ 0x0800BC9C | Emit USB-MIDI Control Change (CIN 0x0B)
    b.n .L_0800bcb6                      @ 0x0800BCA0
.L_0800bca2:
    movs r2, #0                          @ 0x0800BCA2
    movs r1, #0x40                       @ 0x0800BCA4
    movs r0, #0                          @ 0x0800BCA6
    bl usb_midi_send_cc                  @ 0x0800BCA8 | Emit USB-MIDI Control Change (CIN 0x0B)
    movs r2, #0                          @ 0x0800BCAC
    movs r1, #0x40                       @ 0x0800BCAE
    movs r0, #0                          @ 0x0800BCB0
    bl sam_send_cc                       @ 0x0800BCB2 | Emit 3-byte CC/RPN/NRPN message to SAM2635 USART1
.L_0800bcb6:
    @ v00.31 (F7): removed Sustain OLED popup (fn_0801025c)
.L_0800bcbc:
    movs r0, #0                          @ 0x0800BCBC
    strb r0, [r4]                        @ 0x0800BCBE
.L_0800bcc0:
    pop {r4, pc}                         @ 0x0800BCC0
@ [v31-audit] fn_0800bcc2: keybed_all_notes_off (92 B): flushes sounding keybed + Arp notes (USB-MIDI & SAM2635) and clears held flags.
.global fn_0800bcc2
.thumb_func
fn_0800bcc2:
    push {r3, r4, r5, lr}                @ 0x0800BCC2
    movs r4, #0                          @ 0x0800BCC4
    b.n .L_0800bd10                      @ 0x0800BCC6
.L_0800bcc8:
    ldr.w r0, .L_lit_0800c324            @ 0x0800BCC8 | SRAM: Per-key timing/velocity/note state array (break/make ticks + latched notes) (0x20002380)
    movs r1, r4                          @ 0x0800BCCC
    uxth r1, r1                          @ 0x0800BCCE
    lsls r1, r1, #5                      @ 0x0800BCD0
    add.w r5, r0, r1                     @ 0x0800BCD2
    movs r0, #0                          @ 0x0800BCD6
    ldr.w r1, .L_lit_0800c328            @ 0x0800BCD8 | SRAM: Count of physically depressed piano keys (0x20003FD4)
    strb r0, [r1]                        @ 0x0800BCDC
    ldrb r0, [r5]                        @ 0x0800BCDE
    cmp r0, #1                           @ 0x0800BCE0
    bne.n .L_0800bd0e                    @ 0x0800BCE2
    movs r2, #0                          @ 0x0800BCE4
    ldrh r1, [r5, #0x1c]                 @ 0x0800BCE6
    adds r1, r1, r4                      @ 0x0800BCE8
    sxth r1, r1                          @ 0x0800BCEA
    ldr.n r0, .L_lit_0800bed8            @ 0x0800BCEC | SRAM: Current Keybed octave (0..8, default 4 = 0) (0x20003FD0)
    ldrb r0, [r0]                        @ 0x0800BCEE
    bl usb_midi_send_note_off            @ 0x0800BCF0 | Emit USB-MIDI Note Off (CIN 0x08)
    movs r2, #0                          @ 0x0800BCF4
    ldrh r1, [r5, #0x1c]                 @ 0x0800BCF6
    adds r1, r1, r4                      @ 0x0800BCF8
    sxth r1, r1                          @ 0x0800BCFA
    movs r0, #0                          @ 0x0800BCFC
    bl sam_send_note_off                 @ 0x0800BCFE | Emit NoteOff to SAM2635 USART1
    movs r0, #0                          @ 0x0800BD02
    strb r0, [r5]                        @ 0x0800BD04
    movs r0, #0                          @ 0x0800BD06
    strb r0, [r5, #0x1a]                 @ 0x0800BD08
    movs r0, #0                          @ 0x0800BD0A
    strb r0, [r5, #0x1b]                 @ 0x0800BD0C
.L_0800bd0e:
    .inst.n 0x1C64              @ adds r4, r4, #1                  ; 0x0800BD0E
.L_0800bd10:
    movs r0, r4                          @ 0x0800BD10
    uxth r0, r0                          @ 0x0800BD12
    cmp r0, #0x20                        @ 0x0800BD14
    blt.n .L_0800bcc8                    @ 0x0800BD16
    bl keybed_dispatch_note_event        @ 0x0800BD18 | Process key press/release in normal or Arp mode
    pop {r0, r4, r5, pc}                 @ 0x0800BD1C
@ [v31-audit] fn_0800bd1e: arp_sync_or_reset(force) (78 B): rebuilds Arp note list and resynchronizes Arp step phase/clock.
.global fn_0800bd1e
.thumb_func
fn_0800bd1e:
    movs r1, #1                          @ 0x0800BD1E
    uxtb r0, r0                          @ 0x0800BD20
    cmp r0, #0                           @ 0x0800BD22
    bne.n .L_0800bd5e                    @ 0x0800BD24
    ldr.w r0, .L_lit_0800c2ec            @ 0x0800BD26 | SRAM: Live Arp/NR parameters mirror (div @+2, mode @+3, oct @+4, swing @+5, latch @+6, clk @+7) (0x20003DD8)
    ldrb r0, [r0, #1]                    @ 0x0800BD2A
    cmp r0, #1                           @ 0x0800BD2C
    bne.n .L_0800bd32                    @ 0x0800BD2E
    movs r1, #0                          @ 0x0800BD30
.L_0800bd32:
    movs r0, #0                          @ 0x0800BD32
    b.n .L_0800bd56                      @ 0x0800BD34
.L_0800bd36:
    ldr.w r2, .L_lit_0800c32c            @ 0x0800BD36 | SRAM: Note Repeat per-pad timing & retrigger state table (0x20003C68)
    ldr.w r3, .L_lit_0800c330            @ 0x0800BD3A | SRAM: Currently selected Favorite slot index (0..7) (0x20003FF6)
    ldrb r3, [r3]                        @ 0x0800BD3E
    lsls r3, r3, #5                      @ 0x0800BD40
    add r2, r3                           @ 0x0800BD42
    movs r3, r0                          @ 0x0800BD44
    uxtb r3, r3                          @ 0x0800BD46
    add.w r2, r2, r3, lsl #2             @ 0x0800BD48
    ldrb r2, [r2, #2]                    @ 0x0800BD4C
    cmp r2, #1                           @ 0x0800BD4E
    bne.n .L_0800bd54                    @ 0x0800BD50
    movs r1, #0                          @ 0x0800BD52
.L_0800bd54:
    .inst.n 0x1C40              @ adds r0, r0, #1                  ; 0x0800BD54
.L_0800bd56:
    movs r2, r0                          @ 0x0800BD56
    uxtb r2, r2                          @ 0x0800BD58
    cmp r2, #8                           @ 0x0800BD5A
    blt.n .L_0800bd36                    @ 0x0800BD5C
.L_0800bd5e:
    uxtb r1, r1                          @ 0x0800BD5E
    cmp r1, #0                           @ 0x0800BD60
    beq.n .L_0800bd6a                    @ 0x0800BD62
    movs r0, #1                          @ 0x0800BD64
    ldr.n r1, .L_lit_0800beb0            @ 0x0800BD66 | SRAM: Note Repeat / Arp note-active flag (0x20003FD5)
    strb r0, [r1]                        @ 0x0800BD68
.L_0800bd6a:
    bx lr                                @ 0x0800BD6A
@ [v31-audit] fn_0800bd6c: arp_clear_latch_and_stop (112 B): sends Note Off for active Arp note and clears latch/held flags.
.global fn_0800bd6c
.thumb_func
fn_0800bd6c:
    push {r7, lr}                        @ 0x0800BD6C
    movs r0, #0                          @ 0x0800BD6E
    b.n .L_0800bd8c                      @ 0x0800BD70
.L_0800bd72:
    ldr.w r1, .L_lit_0800c324            @ 0x0800BD72 | SRAM: Per-key timing/velocity/note state array (break/make ticks + latched notes) (0x20002380)
    movs r2, r0                          @ 0x0800BD76
    uxtb r2, r2                          @ 0x0800BD78
    lsls r2, r2, #5                      @ 0x0800BD7A
    add r2, r1                           @ 0x0800BD7C
    ldrb r2, [r2, #0x1a]                 @ 0x0800BD7E
    movs r3, r0                          @ 0x0800BD80
    uxtb r3, r3                          @ 0x0800BD82
    lsls r3, r3, #5                      @ 0x0800BD84
    add r1, r3                           @ 0x0800BD86
    strb r2, [r1, #0x1b]                 @ 0x0800BD88
    .inst.n 0x1C40              @ adds r0, r0, #1                  ; 0x0800BD8A
.L_0800bd8c:
    movs r1, r0                          @ 0x0800BD8C
    uxtb r1, r1                          @ 0x0800BD8E
    cmp r1, #0x20                        @ 0x0800BD90
    blt.n .L_0800bd72                    @ 0x0800BD92
    bl keybed_dispatch_note_event        @ 0x0800BD94 | Process key press/release in normal or Arp mode
    pop {r0, pc}                         @ 0x0800BD98
@ fn_0800bd9a & fn_0800be84 (5s calibration menu) removed in v00.28
    .p2alignw 2, 0x0000         @ align literal pool to 4 bytes
.L_lit_0800bea8:
    .word RAM_ARP_ACTIVE_NOTES      @ SRAM: Active held key bitmask / arp count (0x20003F9C)
.L_lit_0800beac:
    .word RAM_TAP_HELD_FLAG         @ SRAM: 1 while TAP TEMPO button is held (0x20003FD6)
.L_lit_0800beb0:
    .word RAM_ARP_NOTE_HELD_FLAG    @ SRAM: Note Repeat / Arp note-active flag (0x20003FD5)
.L_lit_0800beb4:
    .word RAM_ARP_PPQN_POS          @ SRAM: Internal/External PPQN counter (0x20003F64)
.L_lit_0800beb8:
    .word RAM_ARP_LAST_CLK_INDEX    @ SRAM: Arp phase/clock step accumulator (0x20003F48)
.L_lit_0800bebc:
    .word RAM_ARP_OCT_STATE         @ SRAM: Arp initialized octave tracker (0x2000042E)
.L_lit_0800bec0:
    .word RAM_ARP_STEP_ACTIVE       @ SRAM: Arp current step active flag (0x20003FDD)
.L_lit_0800bec4:
    .word RAM_ARP_PENDING_CHORD_IDX  @ SRAM: Arp initialized flag / step index (0x2000042D)
.L_lit_0800bec8:
    .word RAM_ARP_STEP_IDX          @ SRAM: Current Arpeggiator sequence index (0x20003FA0)
.L_lit_0800becc:
    .word RAM_ARP_DIV_CUR           @ SRAM: Active Arp/NR time division index (0..7) (0x20004000)
.L_lit_0800bed0:
    .word RAM_ARP_NOTE_LIST_A       @ SRAM: Arp sorted/chord note buffer A (0x200016C8)
.L_lit_0800bed4:
    .word RAM_INTERNAL_SOUNDS_ON    @ SRAM: 1 when Internal Sounds speaker/SAM2635 output is ON (0x20004003)
.L_lit_0800bed8:
    .word RAM_KEYBED_OCTAVE         @ SRAM: Current Keybed octave (0..8, default 4 = 0) (0x20003FD0)
.L_lit_0800bedc:
    .word RAM_EXT_MIDI_CLK_ACTIVE   @ SRAM: 1 when external USB-MIDI 0xF8 Clock is locking Arp/NR (0x20003FF3)
@ fn_0800bee0 (5s calibration encoder adjust) removed in v00.28
    .p2alignw 2, 0x0000         @ align literal pool to 4 bytes
.L_lit_0800c10c:
    .word RAM_ARP_SWING_CUR         @ SRAM: Active Arp/NR swing percentage offset (0..14 -> 50%..64%) (0x20004001)
.L_lit_0800c110:
    .word RAM_ARP_PHASE_CUR         @ SRAM: Current Arpeggiator phase/step toggle (0x20003FA2)
@ [v31-audit] fn_0800c114: keybed_cal_save_vel_curve (264 B): sole caller SysEx 0x13; updates vel breakpoints + black-key balance and commits Last Page Flash via fn_08014058.
.global fn_0800c114
.thumb_func
fn_0800c114:
    push.w {r0, r1, r2, r3, r4, r5, r6, r7, r8, lr} @ 0x0800C114
    mov r8, r0                           @ 0x0800C118
    movs r5, r1                          @ 0x0800C11A
    movs r6, r2                          @ 0x0800C11C
    movs r7, r3                          @ 0x0800C11E
    mov r0, r8                           @ 0x0800C120
    uxth r0, r0                          @ 0x0800C122
    cmp r0, #0xa                         @ 0x0800C124
    bge.n .L_0800c12c                    @ 0x0800C126
    movs.w r8, #0xa                      @ 0x0800C128
.L_0800c12c:
    ldr r4, [sp, #0x28]                  @ 0x0800C12C
    ldr.n r0, .L_lit_0800c344            @ 0x0800C12E | SRAM: Default keybed Break->Make velocity curve breakpoints [4800,1000,400,140] (0x20000058)
    movs r1, #5                          @ 0x0800C130
    smulbb r1, r8, r1                    @ 0x0800C132
    strh r1, [r0]                        @ 0x0800C136
    movs r1, #5                          @ 0x0800C138
    smulbb r1, r5, r1                    @ 0x0800C13A
    strh r1, [r0, #2]                    @ 0x0800C13E
    movs r1, #5                          @ 0x0800C140
    smulbb r1, r6, r1                    @ 0x0800C142
    strh r1, [r0, #4]                    @ 0x0800C146
    movs r1, #5                          @ 0x0800C148
    smulbb r1, r7, r1                    @ 0x0800C14A
    strh r1, [r0, #6]                    @ 0x0800C14E
    ldr.n r1, .L_lit_0800c348            @ 0x0800C150 | SRAM: Black-key velocity scale factor / 10 (default 9 -> 0.9x; SysEx 0x13) (0x2000042C)
    strb r4, [r1]                        @ 0x0800C152
    ldr.n r2, .L_lit_0800c34c            @ 0x0800C154 | SRAM: 2 KiB RAM mirror for Last Page (0x0801F800) serials/cal/factory presets (0x20000EC8)
    ldrh r3, [r0]                        @ 0x0800C156
    strb.w r3, [r2, #0x40]               @ 0x0800C158
    ldrh r3, [r0]                        @ 0x0800C15C
    uxth r3, r3                          @ 0x0800C15E
    lsrs r3, r3, #8                      @ 0x0800C160
    strb.w r3, [r2, #0x41]               @ 0x0800C162
    ldrh r3, [r0, #2]                    @ 0x0800C166
    strb.w r3, [r2, #0x42]               @ 0x0800C168
    ldrh r3, [r0, #2]                    @ 0x0800C16C
    uxth r3, r3                          @ 0x0800C16E
    lsrs r3, r3, #8                      @ 0x0800C170
    strb.w r3, [r2, #0x43]               @ 0x0800C172
    ldrh r3, [r0, #4]                    @ 0x0800C176
    strb.w r3, [r2, #0x44]               @ 0x0800C178
    ldrh r3, [r0, #4]                    @ 0x0800C17C
    uxth r3, r3                          @ 0x0800C17E
    lsrs r3, r3, #8                      @ 0x0800C180
    strb.w r3, [r2, #0x45]               @ 0x0800C182
    ldrh r3, [r0, #6]                    @ 0x0800C186
    strb.w r3, [r2, #0x46]               @ 0x0800C188
    ldrh r0, [r0, #6]                    @ 0x0800C18C
    uxth r0, r0                          @ 0x0800C18E
    lsrs r0, r0, #8                      @ 0x0800C190
    strb.w r0, [r2, #0x47]               @ 0x0800C192
    ldrb r0, [r1]                        @ 0x0800C196
    strb.w r0, [r2, #0x48]               @ 0x0800C198
    bl fn_08014058                       @ 0x0800C19C
    pop.w {r0, r1, r2, r3, r4, r5, r6, r7, r8, pc} @ 0x0800C1D6

@ arp_step_next_note, fn_0800c25e, fn_0800c2b4, fn_0800c2c4 (5s calibration menu) removed in v00.28
    .p2alignw 2, 0x0000         @ align pool/data to 4 bytes
.L_lit_0800c2e8:
    .word RAM_ARP_CLOCK_CNT         @ SRAM: Global 24 PPQN pulse / Arp tick counter (0x20003F4C)
.L_lit_0800c2ec:
    .word RAM_LIVE_ARP_NR_CFG       @ SRAM: Live Arp/NR parameters mirror (div @+2, mode @+3, oct @+4, swing @+5, latch @+6, clk @+7) (0x20003DD8)
.L_lit_0800c2f4:
    .word RAM_TAP_RESET_FLAG        @ SRAM: Tap Tempo window reset flag (0x20003FD7)
.L_lit_0800c2f8:
    .word RAM_TICK_20US             @ SRAM: Monotonic 50 kHz (20 us) tick counter incremented in SysTick_Handler (0x20003F20)
.L_lit_0800c2fc:
    .word RAM_TAP_BLINK_TICK        @ SRAM: Tap Tempo LED beat flash timestamp (0x20003E90)
.L_lit_0800c300:
    .word RAM_TAP_LAST_TICK         @ SRAM: Last Tap Tempo button press timestamp (delta 250..1000 ms) (0x20003EA8)
.L_lit_0800c304:
    .word RAM_TAP_IDX_CUR           @ SRAM: Tap Tempo circular buffer write slot (0x20003FDE)
.L_lit_0800c308:
    .word RAM_TAP_IDX_VALID         @ SRAM: Tap Tempo valid sample count (0x20003FDF)
.L_lit_0800c30c:
    .word RAM_TAP_TEMPO_INTERVALS   @ SRAM: Recent Tap Tempo tap-interval history array (0x20003D18)
.L_lit_0800c310:
    .word RAM_TAP_COUNT_M1          @ SRAM: Tap Tempo tap count - 1 (1..3 valid intervals) (0x20003FD3)
.L_lit_0800c314:
    .word 0x002DC6C0                @ 0x002DC6C0
.L_lit_0800c318:
    .word HW_GPIOA_BASE             @ HW/Fixed: GPIOA (PA0..2 ADC muxes, PA3..4 Enc, PA5 Batt, PA6 Sust, PA15 AMP_MUTE) (0x40010800)
.L_lit_0800c31c:
    .word RAM_SUSTAIN_STATE         @ SRAM: Debounced Sustain Pedal (PA6) state (0=up, 1=down) (0x20003FD8)
.L_lit_0800c320:
    .word RAM_SUSTAIN_TICK          @ SRAM: Sustain pedal (PA6) raw sample timestamp (0x20003E98)
.L_lit_0800c324:
    .word RAM_KEYBED_KEY_STATES     @ SRAM: Per-key timing/velocity/note state array (break/make ticks + latched notes) (0x20002380)
.L_lit_0800c328:
    .word RAM_HELD_KEYS_CNT         @ SRAM: Count of physically depressed piano keys (0x20003FD4)
.L_lit_0800c32c:
    .word RAM_NR_GATE_STATE         @ SRAM: Note Repeat per-pad timing & retrigger state table (0x20003C68)
.L_lit_0800c330:
    .word RAM_FAV_ACTIVE_SLOT       @ SRAM: Currently selected Favorite slot index (0..7) (0x20003FF6)
.L_lit_0800c344:
    .word RAM_KEYBED_CURVE_TICKS    @ SRAM: Default keybed Break->Make velocity curve breakpoints [4800,1000,400,140] (0x20000058)
.L_lit_0800c348:
    .word RAM_BLACK_KEY_SCALE       @ SRAM: Black-key velocity scale factor / 10 (default 9 -> 0.9x; SysEx 0x13) (0x2000042C)
.L_lit_0800c34c:
    .word RAM_FLASH_SECTOR_CACHE    @ SRAM: 2 KiB RAM mirror for Last Page (0x0801F800) serials/cal/factory presets (0x20000EC8)
@ [v31-audit] fn_0800c358: AT32 StdPeriph gpio_init(gpio_x, init) (192 B): configures CFGLR/CFGHR, pull-up/down, drive strength.
.global fn_0800c358
.thumb_func
fn_0800c358:
    push {r4, r5, r6, r7}                @ 0x0800C358
    movs r2, #0                          @ 0x0800C35A
    movs r2, #0                          @ 0x0800C35C
    movs r2, #0                          @ 0x0800C35E
    movs r2, #0                          @ 0x0800C360
    movs r2, #0                          @ 0x0800C362
    movs r2, #0                          @ 0x0800C364
    ldrb r3, [r1, #3]                    @ 0x0800C366
    ands r3, r3, #0xf                    @ 0x0800C368
    ldrb r2, [r1, #3]                    @ 0x0800C36C
    lsls r2, r2, #0x1b                   @ 0x0800C36E
    bpl.n .L_0800c376                    @ 0x0800C370
    ldrb r2, [r1, #2]                    @ 0x0800C372
    orrs r3, r2                          @ 0x0800C374
.L_0800c376:
    ldrb r2, [r1]                        @ 0x0800C376
    lsls r2, r2, #0x18                   @ 0x0800C378
    beq.n .L_0800c3be                    @ 0x0800C37A
    ldr r6, [r0]                         @ 0x0800C37C
    movs r4, #0                          @ 0x0800C37E
    b.n .L_0800c3b8                      @ 0x0800C380
.L_0800c382:
    ldrb r2, [r1, #3]                    @ 0x0800C382
    cmp r2, #0x48                        @ 0x0800C384
    bne.n .L_0800c3b6                    @ 0x0800C386
    lsls r7, r4                          @ 0x0800C388
    str r7, [r0, #0x10]                  @ 0x0800C38A
    b.n .L_0800c3b6                      @ 0x0800C38C
.L_0800c38e:
    movs r7, #1                          @ 0x0800C38E
    lsls.w r5, r7, r4                    @ 0x0800C390
    ldrh r2, [r1]                        @ 0x0800C394
    ands r2, r5                          @ 0x0800C396
    cmp r2, r5                           @ 0x0800C398
    bne.n .L_0800c3b6                    @ 0x0800C39A
    lsls r2, r4, #2                      @ 0x0800C39C
    movs r5, #0xf                        @ 0x0800C39E
    lsls r5, r2                          @ 0x0800C3A0
    bics r6, r5                          @ 0x0800C3A2
    lsls.w r2, r3, r2                    @ 0x0800C3A4
    orrs r2, r6                          @ 0x0800C3A8
    movs r6, r2                          @ 0x0800C3AA
    ldrb r2, [r1, #3]                    @ 0x0800C3AC
    cmp r2, #0x28                        @ 0x0800C3AE
    bne.n .L_0800c382                    @ 0x0800C3B0
    lsls r7, r4                          @ 0x0800C3B2
    str r7, [r0, #0x14]                  @ 0x0800C3B4
.L_0800c3b6:
    .inst.n 0x1C64              @ adds r4, r4, #1                  ; 0x0800C3B6
.L_0800c3b8:
    cmp r4, #8                           @ 0x0800C3B8
    blo.n .L_0800c38e                    @ 0x0800C3BA
    str r6, [r0]                         @ 0x0800C3BC
.L_0800c3be:
    ldrh r2, [r1]                        @ 0x0800C3BE
    cmp.w r2, #0x100                     @ 0x0800C3C0
    blt.n .L_0800c414                    @ 0x0800C3C4
    ldr r6, [r0, #4]                     @ 0x0800C3C6
    movs r4, #0                          @ 0x0800C3C8
    b.n .L_0800c40e                      @ 0x0800C3CA
.L_0800c3cc:
    movs r7, #1                          @ 0x0800C3CC
    adds.w r5, r4, #8                    @ 0x0800C3CE
    lsls.w r5, r7, r5                    @ 0x0800C3D2
    ldrh r2, [r1]                        @ 0x0800C3D6
    ands r2, r5                          @ 0x0800C3D8
    cmp r2, r5                           @ 0x0800C3DA
    bne.n .L_0800c40c                    @ 0x0800C3DC
    lsls r2, r4, #2                      @ 0x0800C3DE
    movs r5, #0xf                        @ 0x0800C3E0
    lsls r5, r2                          @ 0x0800C3E2
    bics r6, r5                          @ 0x0800C3E4
    lsls.w r2, r3, r2                    @ 0x0800C3E6
    orrs r2, r6                          @ 0x0800C3EA
    movs r6, r2                          @ 0x0800C3EC
    ldrb r2, [r1, #3]                    @ 0x0800C3EE
    cmp r2, #0x28                        @ 0x0800C3F0
    bne.n .L_0800c3fe                    @ 0x0800C3F2
    adds.w r2, r4, #8                    @ 0x0800C3F4
    lsls.w r2, r7, r2                    @ 0x0800C3F8
    str r2, [r0, #0x14]                  @ 0x0800C3FC
.L_0800c3fe:
    ldrb r2, [r1, #3]                    @ 0x0800C3FE
    cmp r2, #0x48                        @ 0x0800C400
    bne.n .L_0800c40c                    @ 0x0800C402
    adds.w r2, r4, #8                    @ 0x0800C404
    lsls r7, r2                          @ 0x0800C408
    str r7, [r0, #0x10]                  @ 0x0800C40A
.L_0800c40c:
    .inst.n 0x1C64              @ adds r4, r4, #1                  ; 0x0800C40C
.L_0800c40e:
    cmp r4, #8                           @ 0x0800C40E
    blo.n .L_0800c3cc                    @ 0x0800C410
    str r6, [r0, #4]                     @ 0x0800C412
.L_0800c414:
    pop {r4, r5, r6, r7}                 @ 0x0800C414
    bx lr                                @ 0x0800C416
@ [v31-audit] fn_0800c418: AT32 StdPeriph gpio_default_para_init(init) (16 B): fills default GPIO init struct.
.global fn_0800c418
.thumb_func
fn_0800c418:
    movw r1, #0xffff                     @ 0x0800C418
    strh r1, [r0]                        @ 0x0800C41C
    movs r1, #2                          @ 0x0800C41E
    strb r1, [r0, #2]                    @ 0x0800C420
    movs r1, #4                          @ 0x0800C422
    strb r1, [r0, #3]                    @ 0x0800C424
    bx lr                                @ 0x0800C426
@ [v31-audit] fn_0800c428: AT32 StdPeriph gpio_input_data_bit_read(gpio_x, pins) (20 B): reads single bit from GPIOx->IDT.
.global fn_0800c428
.thumb_func
fn_0800c428:
    movs r2, #0                          @ 0x0800C428
    ldr r0, [r0, #8]                     @ 0x0800C42A
    uxth r1, r1                          @ 0x0800C42C
    tst r0, r1                           @ 0x0800C42E
    beq.n .L_0800c436                    @ 0x0800C430
    movs r0, #1                          @ 0x0800C432
    b.n .L_0800c438                      @ 0x0800C434
.L_0800c436:
    movs r0, #0                          @ 0x0800C436
.L_0800c438:
    uxtb r0, r0                          @ 0x0800C438
    bx lr                                @ 0x0800C43A
@ [v31-audit] fn_0800c43c: AT32 StdPeriph gpio_input_data_read(gpio_x) (6 B): reads 16-bit GPIOx->IDT.
.global fn_0800c43c
.thumb_func
fn_0800c43c:
    ldr r0, [r0, #8]                     @ 0x0800C43C
    uxth r0, r0                          @ 0x0800C43E
    bx lr                                @ 0x0800C440
@ [v31-audit] fn_0800c442: AT32 StdPeriph gpio_bits_set(gpio_x, pins) (6 B): writes GPIOx->SCR.
.global fn_0800c442
.thumb_func
fn_0800c442:
    uxth r1, r1                          @ 0x0800C442
    str r1, [r0, #0x10]                  @ 0x0800C444
    bx lr                                @ 0x0800C446
@ [v31-audit] fn_0800c448: AT32 StdPeriph gpio_bits_reset(gpio_x, pins) (6 B): writes GPIOx->CLR.
.global fn_0800c448
.thumb_func
fn_0800c448:
    uxth r1, r1                          @ 0x0800C448
    str r1, [r0, #0x14]                  @ 0x0800C44A
    bx lr                                @ 0x0800C44C
@ [v31-audit] fn_0800c44e: AT32 StdPeriph gpio_bits_write(gpio_x, val) (6 B): writes 16-bit GPIOx->ODT.
.global fn_0800c44e
.thumb_func
fn_0800c44e:
    uxth r1, r1                          @ 0x0800C44E
    str r1, [r0, #0xc]                   @ 0x0800C450
    bx lr                                @ 0x0800C452
