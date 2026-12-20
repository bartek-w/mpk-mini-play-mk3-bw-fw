@ =============================================================================
@ 05_timers_adc_pads_and_favs.s — TMR3/USART1 ISRs, IAR zero_init3, ADC mux filter, Pad FSR FSM & Flash Favorites
@ Stock range: 0x08012100..0x0801437F (8832 bytes)
@ =============================================================================
.syntax unified
.cpu cortex-m4
.thumb
.include "hw_regs.inc"
.include "sram_map.inc"

.section .app_code.05, "ax", %progbits
    .p2align 2

@ [v31-audit] fn_08012100: hw_periph_init entry (20 B): sets NVIC priority group and falls straight into flash_check_usd_option_bytes (rest of hw_periph_init).
.global fn_08012100
.thumb_func
fn_08012100:
    push {r2, r3, r4, lr}                @ 0x08012100
    cpsid i                              @ 0x08012102
    mov.w r0, #0x300                     @ 0x08012104
    bl fn_08016604                       @ 0x08012108
    bl fn_08016704                       @ 0x0801210C
    bl fn_080169a2                       @ 0x08012110

@ ---- flash_check_usd_option_bytes (stock 0x08012114) ----
@ Check SYSMEM USD option bytes (0x1FFFF800) at startup
@ [v31-audit] flash_check_usd_option_bytes: NOTE [misnamed]: NOT Flash/USD option bytes — fallthrough body of hw_periph_init (enables CRM clocks and calls GPIO/ADC/DMA/SPI/USART/TMR init helpers).
.global flash_check_usd_option_bytes
.thumb_func
flash_check_usd_option_bytes:
    bl fn_08012d7a                       @ 0x08012114
    lsls r0, r0, #0x10                   @ 0x08012118
    bpl.n .L_08012122                    @ 0x0801211A
    movs r0, #0                          @ 0x0801211C
    bl fn_08012d50                       @ 0x0801211E
.L_08012122:
    movs r1, #1                          @ 0x08012122
    movs r0, #1                          @ 0x08012124
    bl fn_08016bd6                       @ 0x08012126
    bl fn_080123b8                       @ 0x0801212A
    bl fn_08012ab0                       @ 0x0801212E
    bl fn_08012296                       @ 0x08012132
    bl fn_08012196                       @ 0x08012136
    movs r1, #1                          @ 0x0801213A
    movs r0, #4                          @ 0x0801213C
    bl fn_08016bf6                       @ 0x0801213E
    movs r0, #4                          @ 0x08012142
    strb.w r0, [sp, #3]                  @ 0x08012144
    movs r0, #2                          @ 0x08012148
    strb.w r0, [sp, #2]                  @ 0x0801214A
    movs r0, #0x40                       @ 0x0801214E
    strh.w r0, [sp]                      @ 0x08012150
    ldr.w r4, .L_lit_08012d90            @ 0x08012154 | HW/Fixed: GPIOA (PA0..2 ADC muxes, PA3..4 Enc, PA5 Batt, PA6 Sust, PA15 AMP_MUTE) (0x40010800)
    mov r1, sp                           @ 0x08012158
    movs r0, r4                          @ 0x0801215A
    bl fn_0800c358                       @ 0x0801215C
    movs r0, #0x18                       @ 0x08012160
    strh.w r0, [sp]                      @ 0x08012162
    mov r1, sp                           @ 0x08012166
    movs r0, r4                          @ 0x08012168
    bl fn_0800c358                       @ 0x0801216A
    movs r0, #0x10                       @ 0x0801216E
    strb.w r0, [sp, #3]                  @ 0x08012170
    mov.w r0, #0x8000                    @ 0x08012174
    strh.w r0, [sp]                      @ 0x08012178
    mov r1, sp                           @ 0x0801217C
    movs r0, r4                          @ 0x0801217E
    bl fn_0800c358                       @ 0x08012180
    mov.w r1, #0x8000                    @ 0x08012184
    movs r0, r4                          @ 0x08012188
    bl fn_0800c442                       @ 0x0801218A
    bl fn_08012bd6                       @ 0x0801218E
    cpsie i                              @ 0x08012192
    pop {r0, r1, r4, pc}                 @ 0x08012194
@ [v31-audit] fn_08012196: hw_gpio_matrix_and_misc_init (256 B): configures keybed/btn matrix GPIO, sustain PA6, AMP_MUTE PA15, encoder PA3/4.
.global fn_08012196
.thumb_func
fn_08012196:
    push {r4, lr}                        @ 0x08012196
    sub sp, #0x48                        @ 0x08012198
    movs r1, #1                          @ 0x0801219A
    mov.w r0, #0x4000                    @ 0x0801219C
    bl fn_08016c14                       @ 0x080121A0
    movs r1, #1                          @ 0x080121A4
    movs r0, #8                          @ 0x080121A6
    bl fn_08016bf6                       @ 0x080121A8
    mov.w r0, #0xa000                    @ 0x080121AC
    strh.w r0, [sp, #4]                  @ 0x080121B0
    movs r0, #2                          @ 0x080121B4
    strb.w r0, [sp, #6]                  @ 0x080121B6
    movs r0, #0x18                       @ 0x080121BA
    strb.w r0, [sp, #7]                  @ 0x080121BC
    ldr.w r4, .L_lit_08012d94            @ 0x080121C0 | HW/Fixed: GPIOB (PB0..2 Mux, PB3..5 SPI1 LEDs, PB6..7 USART1, PB8..9 BtnCols, PB10..15 OLED/SRCLR) (0x40010C00)
    add r1, sp, #4                       @ 0x080121C4
    movs r0, r4                          @ 0x080121C6
    bl fn_0800c358                       @ 0x080121C8
    mov.w r0, #0x5400                    @ 0x080121CC
    strh.w r0, [sp, #4]                  @ 0x080121D0
    movs r0, #0x10                       @ 0x080121D4
    strb.w r0, [sp, #7]                  @ 0x080121D6
    add r1, sp, #4                       @ 0x080121DA
    movs r0, r4                          @ 0x080121DC
    bl fn_0800c358                       @ 0x080121DE
    add r0, sp, #8                       @ 0x080121E2
    bl fn_08015d94                       @ 0x080121E4
    mov.w r0, #0xc000                    @ 0x080121E8
    strh.w r0, [sp, #8]                  @ 0x080121EC
    mov.w r0, #0x104                     @ 0x080121F0
    strh.w r0, [sp, #0xa]                @ 0x080121F4
    movs r0, #0                          @ 0x080121F8
    strh.w r0, [sp, #0xc]                @ 0x080121FA
    movs r0, #0                          @ 0x080121FE
    strh.w r0, [sp, #0xe]                @ 0x08012200
    movs r0, #0                          @ 0x08012204
    strh.w r0, [sp, #0x10]               @ 0x08012206
    mov.w r0, #0x200                     @ 0x0801220A
    strh.w r0, [sp, #0x12]               @ 0x0801220E
    movs r0, #0x10                       @ 0x08012212
    strh.w r0, [sp, #0x14]               @ 0x08012214
    movs r0, #0                          @ 0x08012218
    strh.w r0, [sp, #0x16]               @ 0x0801221A
    movs r0, #7                          @ 0x0801221E
    strh.w r0, [sp, #0x18]               @ 0x08012220
    ldr.w r4, .L_lit_08012d98            @ 0x08012224 | HW/Fixed: SPI2 base (OLED SSD1306 3 MHz TX) (0x40003800)
    add r1, sp, #8                       @ 0x08012228
    movs r0, r4                          @ 0x0801222A
    bl fn_08015d38                       @ 0x0801222C
    movs r2, #1                          @ 0x08012230
    movs r1, #2                          @ 0x08012232
    movs r0, r4                          @ 0x08012234
    bl fn_08015dd6                       @ 0x08012236
    movs r1, #1                          @ 0x0801223A
    movs r0, r4                          @ 0x0801223C
    bl fn_08015dba                       @ 0x0801223E
    ldr.w r4, .L_lit_08012d9c            @ 0x08012242 | HW/Fixed: DMA1 Channel 5 CTRL (SSD1306 SPI2 TX) (0x40020058)
    movs r0, r4                          @ 0x08012246
    bl dma_channel_reset                 @ 0x08012248 | Reset DMA1/DMA2 channel registers & clear interrupt fla
    add r0, sp, #0x1c                    @ 0x0801224C
    bl fn_08015c76                       @ 0x0801224E
    ldr.w r0, .L_lit_08012da0            @ 0x08012252 | HW/Fixed: SPI2 data register (TX byte / DMA1_Ch5 CPADDR target) (0x4000380C)
    str r0, [sp, #0x1c]                  @ 0x08012256
    mov r0, sp                           @ 0x08012258
    str r0, [sp, #0x20]                  @ 0x0801225A
    movs r0, #0x10                       @ 0x0801225C
    str r0, [sp, #0x24]                  @ 0x0801225E
    movs r0, #1                          @ 0x08012260
    str r0, [sp, #0x28]                  @ 0x08012262
    movs r0, #0                          @ 0x08012264
    str r0, [sp, #0x2c]                  @ 0x08012266
    movs r0, #0x80                       @ 0x08012268
    str r0, [sp, #0x30]                  @ 0x0801226A
    movs r0, #0                          @ 0x0801226C
    str r0, [sp, #0x34]                  @ 0x0801226E
    movs r0, #0                          @ 0x08012270
    str r0, [sp, #0x38]                  @ 0x08012272
    movs r0, #0                          @ 0x08012274
    str r0, [sp, #0x3c]                  @ 0x08012276
    mov.w r0, #0x1000                    @ 0x08012278
    str r0, [sp, #0x40]                  @ 0x0801227C
    movs r0, #0                          @ 0x0801227E
    str r0, [sp, #0x44]                  @ 0x08012280
    add r1, sp, #0x1c                    @ 0x08012282
    movs r0, r4                          @ 0x08012284
    bl dma_channel_init                  @ 0x08012286 | Configure DMA channel control, transfer count & address
    movs r1, #1                          @ 0x0801228A
    movs r0, r4                          @ 0x0801228C
    bl dma_channel_enable                @ 0x0801228E | Enable or disable a DMA channel
    add sp, #0x48                        @ 0x08012292
    pop {r4, pc}                         @ 0x08012294
@ [v31-audit] fn_08012296: hw_adc1_dma1_ch1_init (208 B): configures ADC1 regular scan, DMA1 Ch1 circular buffer, and ADC self-calibration.
.global fn_08012296
.thumb_func
fn_08012296:
    push {r4, lr}                        @ 0x08012296
    sub sp, #0x18                        @ 0x08012298
    movs r1, #1                          @ 0x0801229A
    movs r0, #0x18                       @ 0x0801229C
    bl fn_08016bf6                       @ 0x0801229E
    mov.w r0, #0xff00                    @ 0x080122A2
    strh.w r0, [sp]                      @ 0x080122A6
    movs r0, #1                          @ 0x080122AA
    strb.w r0, [sp, #2]                  @ 0x080122AC
    movs r0, #4                          @ 0x080122B0
    strb.w r0, [sp, #3]                  @ 0x080122B2
    ldr.w r4, .L_lit_08012da4            @ 0x080122B6 | HW/Fixed: GPIOC (PC0..7 Keybed Cols out, PC8..15 Matrix Rows in) (0x40011000)
    mov r1, sp                           @ 0x080122BA
    movs r0, r4                          @ 0x080122BC
    bl fn_0800c358                       @ 0x080122BE
    movs r0, #0xff                       @ 0x080122C2
    strh.w r0, [sp]                      @ 0x080122C4
    movs r0, #1                          @ 0x080122C8
    strb.w r0, [sp, #2]                  @ 0x080122CA
    movs r0, #0x10                       @ 0x080122CE
    strb.w r0, [sp, #3]                  @ 0x080122D0
    mov r1, sp                           @ 0x080122D4
    movs r0, r4                          @ 0x080122D6
    bl fn_0800c358                       @ 0x080122D8
    mov.w r0, #0x300                     @ 0x080122DC
    strh.w r0, [sp]                      @ 0x080122E0
    movs r0, #1                          @ 0x080122E4
    strb.w r0, [sp, #2]                  @ 0x080122E6
    movs r0, #0x10                       @ 0x080122EA
    strb.w r0, [sp, #3]                  @ 0x080122EC
    mov r1, sp                           @ 0x080122F0
    ldr.w r0, .L_lit_08012d94            @ 0x080122F2 | HW/Fixed: GPIOB (PB0..2 Mux, PB3..5 SPI1 LEDs, PB6..7 USART1, PB8..9 BtnCols, PB10..15 OLED/SRCLR) (0x40010C00)
    bl fn_0800c358                       @ 0x080122F6
    movs r1, #1                          @ 0x080122FA
    movs r0, #2                          @ 0x080122FC
    bl fn_08016c14                       @ 0x080122FE
    movs r0, #0x1d                       @ 0x08012302
    strb.w r0, [sp, #4]                  @ 0x08012304
    movs r0, #2                          @ 0x08012308
    strb.w r0, [sp, #5]                  @ 0x0801230A
    movs r0, #0                          @ 0x0801230E
    strb.w r0, [sp, #6]                  @ 0x08012310
    movs r0, #1                          @ 0x08012314
    strb.w r0, [sp, #7]                  @ 0x08012316
    add r0, sp, #4                       @ 0x0801231A
    bl fn_0801660e                       @ 0x0801231C
    add r0, sp, #8                       @ 0x08012320
    bl fn_08016d8c                       @ 0x08012322
    movw r0, #0x12bf                     @ 0x08012326
    str r0, [sp, #0x10]                  @ 0x0801232A
    movs r0, #0                          @ 0x0801232C
    strh.w r0, [sp, #8]                  @ 0x0801232E
    movs r0, #0                          @ 0x08012332
    strh.w r0, [sp, #0x14]               @ 0x08012334
    movs r0, #0                          @ 0x08012338
    str r0, [sp, #0xc]                   @ 0x0801233A
    ldr.w r4, .L_lit_08012da8            @ 0x0801233C | HW/Fixed: TMR3 base (10 kHz / 100 us system timer) (0x40000400)
    add r1, sp, #8                       @ 0x08012340
    movs r0, r4                          @ 0x08012342
    bl fn_08016d3c                       @ 0x08012344
    movs r1, #1                          @ 0x08012348
    movs r0, r4                          @ 0x0801234A
    bl fn_08016dfc                       @ 0x0801234C
    movs r2, #1                          @ 0x08012350
    movs r1, #1                          @ 0x08012352
    movs r0, r4                          @ 0x08012354
    bl fn_08016dc0                       @ 0x08012356
    movs r1, #1                          @ 0x0801235A
    movs r0, r4                          @ 0x0801235C
    bl fn_08016da4                       @ 0x0801235E
    add sp, #0x18                        @ 0x08012362
    pop {r4, pc}                         @ 0x08012364

@ ---- TMR3_IRQHandler (stock 0x08012366) ----
@ 10 kHz (100 us) Timer 3 ISR: ADC/Mux, OLED DMA, USB-MIDI TX/RX, Pad FSR, Sys timers
.global TMR3_IRQHandler
.thumb_func
TMR3_IRQHandler:
    push {r4, lr}                        @ 0x08012366
    ldr.w r4, .L_lit_08012da8            @ 0x08012368 | HW/Fixed: TMR3 base (10 kHz / 100 us system timer) (0x40000400)
    movs r1, #1                          @ 0x0801236C
    movs r0, r4                          @ 0x0801236E
    bl fn_08016dd8                       @ 0x08012370
    cmp r0, #0                           @ 0x08012374
    beq.n .L_080123b6                    @ 0x08012376
    movs r1, #1                          @ 0x08012378
    movs r0, r4                          @ 0x0801237A
    bl fn_08016dfc                       @ 0x0801237C
    bl adc_mux_dma_tick                  @ 0x08012380 | Read ADC1 DMA1_Ch1 samples, run IIR/box filter & step P
    bl oled_dma_fsm_tick                 @ 0x08012384 | 10 ms OLED DMA refresh FSM & 2.0 s origin resync from F
    bl usb_midi_100us_service            @ 0x08012388 | TMR3 100 us USB-MIDI RX poll + TX batch flush + 1 s MID
    @ v00.31 (D7): dead RAM_FACTORY_TEST_MODE / RAM_SNAKE_ACTIVE checks removed
    ldr.w r0, .L_lit_08012db4            @ 0x080123A0 | SRAM: Arp note gate ON/OFF flag (0x20003FD9)
    ldrb r0, [r0]                        @ 0x080123A4
    cmp r0, #0                           @ 0x080123A6
    bne.n .L_080123b2                    @ 0x080123A8
    @ v00.31 (D-025): stock async TMR3 Arp/NR clock (bl fn_0800dd00) disabled;
    @ mod_v31_tick() drives arp_scheduler_tick() synchronously from the Unified 96-PPQN Master Clock.
    bl pad_fsr_scan_tick                 @ 0x080123AE | 100 us Pad FSR peak-detect FSM (thresh >= 501, 20 ms pe
.L_080123b2:
    bl sam_uart_dma_pump                 @ 0x080123B2 | Flush up to 32 B from TX ring to USART1 via DMA1_Channe
.L_080123b6:
    pop {r4, pc}                         @ 0x080123B6
@ [v31-audit] fn_080123b8: adc_filter_init_defaults (628 B): initializes per-channel filter structs for all 24 logical ADC channels and warm-up reads.
.global fn_080123b8
.thumb_func
fn_080123b8:
    push {r3, r4, lr}                    @ 0x080123B8
    sub sp, #0x44                        @ 0x080123BA
    movs r0, #0                          @ 0x080123BC
    ldr.w r1, .L_lit_08012db8            @ 0x080123BE | SRAM: ADC1 mux scan pipeline state (0x20003FCA)
    strb r0, [r1]                        @ 0x080123C2
    movs r0, #0                          @ 0x080123C4
    ldr.w r1, .L_lit_08012dbc            @ 0x080123C6 | SRAM: Active PB0..PB2 analog mux channel select (0..7) (0x20003FC9)
    strb r0, [r1]                        @ 0x080123CA
    movs r0, #0                          @ 0x080123CC
    b.n .L_080123fc                      @ 0x080123CE
.L_080123d0:
    ldr.w r1, .L_lit_08012dc0            @ 0x080123D0 | SRAM: 16+ x 8 B filtered ADC channels (Pads 0..7, Knobs, Vol, Joy, Batt) (0x20003B40)
    movw r2, #0xfff                      @ 0x080123D4
    movs r3, r0                          @ 0x080123D8
    uxtb r3, r3                          @ 0x080123DA
    add.w r3, r1, r3, lsl #3             @ 0x080123DC
    strh r2, [r3, #6]                    @ 0x080123E0
    movs r2, #0                          @ 0x080123E2
    movs r3, r0                          @ 0x080123E4
    uxtb r3, r3                          @ 0x080123E6
    add.w r3, r1, r3, lsl #3             @ 0x080123E8
    strh r2, [r3, #4]                    @ 0x080123EC
    movs r2, #0                          @ 0x080123EE
    movs r3, r0                          @ 0x080123F0
    uxtb r3, r3                          @ 0x080123F2
    add.w r1, r1, r3, lsl #3             @ 0x080123F4
    strh r2, [r1, #2]                    @ 0x080123F8
    .inst.n 0x1C40              @ adds r0, r0, #1                  ; 0x080123FA
.L_080123fc:
    movs r1, r0                          @ 0x080123FC
    uxtb r1, r1                          @ 0x080123FE
    cmp r1, #0x11                        @ 0x08012400
    blt.n .L_080123d0                    @ 0x08012402
    movs r0, #0                          @ 0x08012404
    b.n .L_08012460                      @ 0x08012406
.L_08012408:
    ldr.w r1, .L_lit_08012dc0            @ 0x08012408 | SRAM: 16+ x 8 B filtered ADC channels (Pads 0..7, Knobs, Vol, Joy, Batt) (0x20003B40)
    ldr.w r2, .L_lit_08012dc4            @ 0x0801240C | .rodata -> ro_knob_adc_lut (0x0801BA1C)
    movs r3, r0                          @ 0x08012410
    uxtb r3, r3                          @ 0x08012412
    ldrb r2, [r2, r3]                    @ 0x08012414
    add.w r1, r1, r2, lsl #3             @ 0x08012416
    ldr.w r2, .L_lit_08012dc8            @ 0x0801241A | SRAM: 2 KiB RAM mirror for Last Page (0x0801F800) serials/cal/factory presets (0x20000EC8)
    movs r3, r0                          @ 0x0801241E
    uxtb r3, r3                          @ 0x08012420
    add.w r3, r2, r3, lsl #1             @ 0x08012422
    ldrb.w r3, [r3, #0x20]               @ 0x08012426
    movs r4, r0                          @ 0x0801242A
    uxtb r4, r4                          @ 0x0801242C
    add.w r4, r2, r4, lsl #1             @ 0x0801242E
    ldrb.w r4, [r4, #0x21]               @ 0x08012432
    orrs.w r3, r3, r4, lsl #8            @ 0x08012436
    strh r3, [r1, #6]                    @ 0x0801243A
    movs r3, r0                          @ 0x0801243C
    uxtb r3, r3                          @ 0x0801243E
    add.w r3, r2, r3, lsl #1             @ 0x08012440
    ldrb.w r3, [r3, #0x2e]               @ 0x08012444
    movs r4, r0                          @ 0x08012448
    uxtb r4, r4                          @ 0x0801244A
    add.w r2, r2, r4, lsl #1             @ 0x0801244C
    ldrb.w r2, [r2, #0x2f]               @ 0x08012450
    orrs.w r3, r3, r2, lsl #8            @ 0x08012454
    strh r3, [r1, #4]                    @ 0x08012458
    movs r2, #0                          @ 0x0801245A
    strh r2, [r1, #2]                    @ 0x0801245C
    .inst.n 0x1C40              @ adds r0, r0, #1                  ; 0x0801245E
.L_08012460:
    movs r1, r0                          @ 0x08012460
    uxtb r1, r1                          @ 0x08012462
    cmp r1, #5                           @ 0x08012464
    blt.n .L_08012408                    @ 0x08012466
    ldr.w r0, .L_lit_08012dc8            @ 0x08012468 | SRAM: 2 KiB RAM mirror for Last Page (0x0801F800) serials/cal/factory presets (0x20000EC8)
    ldr.w r1, .L_lit_08012dc0            @ 0x0801246C | SRAM: 16+ x 8 B filtered ADC channels (Pads 0..7, Knobs, Vol, Joy, Batt) (0x20003B40)
    ldrb.w r2, [r0, #0x2a]               @ 0x08012470
    ldrb.w r3, [r0, #0x2b]               @ 0x08012474
    orrs.w r2, r2, r3, lsl #8            @ 0x08012478
    strh.w r2, [r1, #0x66]               @ 0x0801247C
    ldrb.w r2, [r0, #0x38]               @ 0x08012480
    ldrb.w r3, [r0, #0x39]               @ 0x08012484
    orrs.w r2, r2, r3, lsl #8            @ 0x08012488
    strh.w r2, [r1, #0x64]               @ 0x0801248C
    movs r2, #0                          @ 0x08012490
    strh.w r2, [r1, #0x62]               @ 0x08012492
    ldrb.w r2, [r0, #0x2c]               @ 0x08012496
    ldrb.w r3, [r0, #0x2d]               @ 0x0801249A
    orrs.w r2, r2, r3, lsl #8            @ 0x0801249E
    strh.w r2, [r1, #0x76]               @ 0x080124A2
    ldrb.w r2, [r0, #0x3a]               @ 0x080124A6
    ldrb.w r3, [r0, #0x3b]               @ 0x080124AA
    orrs.w r2, r2, r3, lsl #8            @ 0x080124AE
    strh.w r2, [r1, #0x74]               @ 0x080124B2
    movs r2, #0                          @ 0x080124B6
    strh.w r2, [r1, #0x72]               @ 0x080124B8
    ldrb.w r1, [r0, #0x3c]               @ 0x080124BC
    ldrb.w r2, [r0, #0x3d]               @ 0x080124C0
    orrs.w r1, r1, r2, lsl #8            @ 0x080124C4
    ldr.w r2, .L_lit_08012dcc            @ 0x080124C8 | SRAM: Joystick X center calibration (ADC ch 12, default ~0x0800) (0x20003F94)
    strh r1, [r2]                        @ 0x080124CC
    ldrb.w r1, [r0, #0x3e]               @ 0x080124CE
    ldrb.w r0, [r0, #0x3f]               @ 0x080124D2
    orrs.w r1, r1, r0, lsl #8            @ 0x080124D6
    ldr.w r0, .L_lit_08012dd0            @ 0x080124DA | SRAM: Joystick Y center calibration (ADC ch 14, default ~0x0800) (0x20003F96)
    strh r1, [r0]                        @ 0x080124DE
    movs r0, #0                          @ 0x080124E0
    bl fn_08016a2e                       @ 0x080124E2
    movs r1, #1                          @ 0x080124E6
    mov.w r0, #0x20c                     @ 0x080124E8
    bl fn_08016bf6                       @ 0x080124EC
    mov r0, sp                           @ 0x080124F0
    bl fn_0800c418                       @ 0x080124F2
    movs r0, #0x27                       @ 0x080124F6
    strh.w r0, [sp]                      @ 0x080124F8
    movs r0, #0                          @ 0x080124FC
    strb.w r0, [sp, #3]                  @ 0x080124FE
    mov r1, sp                           @ 0x08012502
    ldr.w r0, .L_lit_08012d90            @ 0x08012504 | HW/Fixed: GPIOA (PA0..2 ADC muxes, PA3..4 Enc, PA5 Batt, PA6 Sust, PA15 AMP_MUTE) (0x40010800)
    bl fn_0800c358                       @ 0x08012508
    movs r0, #7                          @ 0x0801250C
    strh.w r0, [sp]                      @ 0x0801250E
    movs r0, #0x10                       @ 0x08012512
    strb.w r0, [sp, #3]                  @ 0x08012514
    movs r0, #1                          @ 0x08012518
    strb.w r0, [sp, #2]                  @ 0x0801251A
    ldr.w r4, .L_lit_08012d94            @ 0x0801251E | HW/Fixed: GPIOB (PB0..2 Mux, PB3..5 SPI1 LEDs, PB6..7 USART1, PB8..9 BtnCols, PB10..15 OLED/SRCLR) (0x40010C00)
    mov r1, sp                           @ 0x08012522
    movs r0, r4                          @ 0x08012524
    bl fn_0800c358                       @ 0x08012526
    mov r1, sp                           @ 0x0801252A
    movs r0, r4                          @ 0x0801252C
    bl fn_0800c358                       @ 0x0801252E
    movs r0, #0                          @ 0x08012532
    bl fn_08012830                       @ 0x08012534
    ldr.w r4, .L_lit_08012dd4            @ 0x08012538 | HW/Fixed: DMA1 Channel 1 CTRL (ADC1 -> RAM_ADC_DMA_RAW) (0x40020008)
    movs r0, r4                          @ 0x0801253C
    bl dma_channel_reset                 @ 0x0801253E | Reset DMA1/DMA2 channel registers & clear interrupt fla
    add r0, sp, #0x18                    @ 0x08012542
    bl fn_08015c76                       @ 0x08012544
    ldr.w r0, .L_lit_08012dd8            @ 0x08012548 | HW/Fixed: ADC1 regular conversion data register (DMA1_Ch1 CPADDR source) (0x4001244C)
    str r0, [sp, #0x18]                  @ 0x0801254C
    ldr.w r0, .L_lit_08012ddc            @ 0x0801254E | SRAM: Raw 4 x u16 ADC1 DMA1_Ch1 target ([0]=PA0, [1]=PA1, [2]=PA2, [3]=PA5 Batt) (0x20003DFC)
    str r0, [sp, #0x1c]                  @ 0x08012552
    movs r0, #0                          @ 0x08012554
    str r0, [sp, #0x20]                  @ 0x08012556
    movs r0, #4                          @ 0x08012558
    str r0, [sp, #0x24]                  @ 0x0801255A
    movs r0, #0                          @ 0x0801255C
    str r0, [sp, #0x28]                  @ 0x0801255E
    movs r0, #0x80                       @ 0x08012560
    str r0, [sp, #0x2c]                  @ 0x08012562
    mov.w r0, #0x100                     @ 0x08012564
    str r0, [sp, #0x30]                  @ 0x08012568
    mov.w r0, #0x400                     @ 0x0801256A
    str r0, [sp, #0x34]                  @ 0x0801256E
    movs r0, #0x20                       @ 0x08012570
    str r0, [sp, #0x38]                  @ 0x08012572
    mov.w r0, #0x2000                    @ 0x08012574
    str r0, [sp, #0x3c]                  @ 0x08012578
    movs r0, #0                          @ 0x0801257A
    str r0, [sp, #0x40]                  @ 0x0801257C
    add r1, sp, #0x18                    @ 0x0801257E
    movs r0, r4                          @ 0x08012580
    bl dma_channel_init                  @ 0x08012582 | Configure DMA channel control, transfer count & address
    movs r1, #1                          @ 0x08012586
    movs r0, r4                          @ 0x08012588
    bl dma_channel_enable                @ 0x0801258A | Enable or disable a DMA channel
    add r0, sp, #4                       @ 0x0801258E
    bl fn_08016e5e                       @ 0x08012590
    movs r0, #0                          @ 0x08012594
    str r0, [sp, #4]                     @ 0x08012596
    movs r0, #1                          @ 0x08012598
    strb.w r0, [sp, #8]                  @ 0x0801259A
    movs r0, #1                          @ 0x0801259E
    strb.w r0, [sp, #9]                  @ 0x080125A0
    movs.w r0, #0xe0000                  @ 0x080125A4
    str r0, [sp, #0xc]                   @ 0x080125A8
    movs r0, #0                          @ 0x080125AA
    str r0, [sp, #0x10]                  @ 0x080125AC
    movs r0, #4                          @ 0x080125AE
    strb.w r0, [sp, #0x14]               @ 0x080125B0
    ldr.w r4, .L_lit_08012de0            @ 0x080125B4 | HW/Fixed: ADC1 (Pad FSRs, Knobs K1..K4, Volume, Joystick X/Y, Battery PA5) (0x40012400)
    add r1, sp, #4                       @ 0x080125B8
    movs r0, r4                          @ 0x080125BA
    bl fn_08016e14                       @ 0x080125BC
    movs r3, #7                          @ 0x080125C0
    movs r2, #1                          @ 0x080125C2
    movs r1, #0                          @ 0x080125C4
    movs r0, r4                          @ 0x080125C6
    bl fn_08016efe                       @ 0x080125C8
    movs r3, #7                          @ 0x080125CC
    movs r2, #2                          @ 0x080125CE
    movs r1, #1                          @ 0x080125D0
    movs r0, r4                          @ 0x080125D2
    bl fn_08016efe                       @ 0x080125D4
    movs r3, #7                          @ 0x080125D8
    movs r2, #3                          @ 0x080125DA
    movs r1, #2                          @ 0x080125DC
    movs r0, r4                          @ 0x080125DE
    bl fn_08016efe                       @ 0x080125E0
    movs r3, #7                          @ 0x080125E4
    movs r2, #4                          @ 0x080125E6
    movs r1, #5                          @ 0x080125E8
    movs r0, r4                          @ 0x080125EA
    bl fn_08016efe                       @ 0x080125EC
    movs r1, #1                          @ 0x080125F0
    movs r0, r4                          @ 0x080125F2
    bl fn_08016e92                       @ 0x080125F4
    movs r1, #1                          @ 0x080125F8
    movs r0, r4                          @ 0x080125FA
    bl fn_08016e78                       @ 0x080125FC
    movs r0, r4                          @ 0x08012600
    bl fn_08016eac                       @ 0x08012602
.L_08012606:
    movs r0, r4                          @ 0x08012606
    bl fn_08016eb6                       @ 0x08012608
    cmp r0, #0                           @ 0x0801260C
    bne.n .L_08012606                    @ 0x0801260E
    movs r0, r4                          @ 0x08012610
    bl fn_08016ec8                       @ 0x08012612
.L_08012616:
    movs r0, r4                          @ 0x08012616
    bl fn_08016ed2                       @ 0x08012618
    cmp r0, #0                           @ 0x0801261C
    bne.n .L_08012616                    @ 0x0801261E
    movs r1, #1                          @ 0x08012620
    movs r0, r4                          @ 0x08012622
    bl fn_08016ee4                       @ 0x08012624
    add sp, #0x48                        @ 0x08012628
    pop {r4, pc}                         @ 0x0801262A

@ ---- adc_mux_dma_tick (stock 0x0801262C) ----
@ Read ADC1 DMA1_Ch1 samples, run IIR/box filter & step PB0..PB2 analog mux (0..7)
.global adc_mux_dma_tick
.thumb_func
adc_mux_dma_tick:
    push.w {r4, r5, r6, r7, r8, sb, sl, lr} @ 0x0801262C
    movs r0, #0                          @ 0x08012630
    movs r0, #0                          @ 0x08012632
    movs r0, #2                          @ 0x08012634
    bl fn_08015cc6                       @ 0x08012636
    cmp r0, #1                           @ 0x0801263A
    bne.w .L_080127b0                    @ 0x0801263C
    ldr.w r8, .L_lit_08012dd4            @ 0x08012640 | HW/Fixed: DMA1 Channel 1 CTRL (ADC1 -> RAM_ADC_DMA_RAW) (0x40020008)
    movs r1, #0                          @ 0x08012644
    mov r0, r8                           @ 0x08012646
    bl dma_channel_enable                @ 0x08012648 | Enable or disable a DMA channel
    ldr.w sb, .L_lit_08012de0            @ 0x0801264C | HW/Fixed: ADC1 (Pad FSRs, Knobs K1..K4, Volume, Joystick X/Y, Battery PA5) (0x40012400)
    movs r1, #0                          @ 0x08012650
    mov r0, sb                           @ 0x08012652
    bl fn_08016e78                       @ 0x08012654
    movs r0, #2                          @ 0x08012658
    bl fn_08015ce6                       @ 0x0801265A
    ldr.w r4, .L_lit_08012de4            @ 0x0801265E | SRAM: ADC mux settle wait state (0x20003FCB)
    ldr.w r0, .L_lit_08012db8            @ 0x08012662 | SRAM: ADC1 mux scan pipeline state (0x20003FCA)
    ldrb r1, [r0]                        @ 0x08012666
    strb r1, [r4]                        @ 0x08012668
    ldrb r1, [r0]                        @ 0x0801266A
    .inst.n 0x1C49              @ adds r1, r1, #1                  ; 0x0801266C
    ands r1, r1, #7                      @ 0x0801266E
    strb r1, [r0]                        @ 0x08012672
    ldrb r0, [r0]                        @ 0x08012674
    bl fn_08012830                       @ 0x08012676
    ldr.w r5, .L_lit_08012de8            @ 0x0801267A | SRAM: ADC mux next channel step (0x20003FCC)
    ldr.w sl, .L_lit_08012dbc            @ 0x0801267E | SRAM: Active PB0..PB2 analog mux channel select (0..7) (0x20003FC9)
    ldrb.w r0, [sl]                      @ 0x08012682
    strb r0, [r5]                        @ 0x08012686
    ldrb.w r0, [sl]                      @ 0x08012688
    .inst.n 0x1C40              @ adds r0, r0, #1                  ; 0x0801268C
    ands r0, r0, #1                      @ 0x0801268E
    strb.w r0, [sl]                      @ 0x08012692
    movs r1, #4                          @ 0x08012696
    mov r0, r8                           @ 0x08012698
    bl fn_08015cc0                       @ 0x0801269A
    ldr.w r6, .L_lit_08012ddc            @ 0x0801269E | SRAM: Raw 4 x u16 ADC1 DMA1_Ch1 target ([0]=PA0, [1]=PA1, [2]=PA2, [3]=PA5 Batt) (0x20003DFC)
    ldrb.w r0, [sl]                      @ 0x080126A2
    add.w r0, r6, r0, lsl #3             @ 0x080126A6
    ldr.w r1, .L_lit_08012dec            @ 0x080126AA | HW/Fixed: DMA1 Channel 1 CMADDR (0x40020014)
    str r0, [r1]                         @ 0x080126AE
    movs r1, #1                          @ 0x080126B0
    mov r0, r8                           @ 0x080126B2
    bl dma_channel_enable                @ 0x080126B4 | Enable or disable a DMA channel
    movs r1, #1                          @ 0x080126B8
    mov r0, sb                           @ 0x080126BA
    bl fn_08016e78                       @ 0x080126BC
    movs r1, #1                          @ 0x080126C0
    mov r0, sb                           @ 0x080126C2
    bl fn_08016ee4                       @ 0x080126C4
    movs r1, #0                          @ 0x080126C8
    b.n .L_0801273e                      @ 0x080126CA
.L_080126cc:
    ldrh r2, [r7, #2]                    @ 0x080126CC
    ldrh r0, [r7, #4]                    @ 0x080126CE
    subs r2, r2, r0                      @ 0x080126D0
    movw r0, #0xfff                      @ 0x080126D2
    muls r2, r0, r2                      @ 0x080126D6
    ldrh r3, [r7, #6]                    @ 0x080126D8
    ldrh r0, [r7, #4]                    @ 0x080126DA
    subs r3, r3, r0                      @ 0x080126DC
    sdiv r0, r2, r3                      @ 0x080126DE
    strh r0, [r7]                        @ 0x080126E2
    b.n .L_0801273c                      @ 0x080126E4
.L_080126e6:
    ldr.w r7, .L_lit_08012df0            @ 0x080126E6 | SRAM: Filtered ADC channel 16 struct (PA5 Battery voltage) (0x20003BC0)
.L_080126ea:
    movs r0, r1                          @ 0x080126EA
    uxtb r0, r0                          @ 0x080126EC
    cmp r0, #2                           @ 0x080126EE
    bne.w .L_080127f4                    @ 0x080126F0
    movs r0, r2                          @ 0x080126F4
    ldrh r3, [r7, #2]                    @ 0x080126F6
    uxth r0, r0                          @ 0x080126F8
    cmp r0, r3                           @ 0x080126FA
    bhs.n .L_080127c2                    @ 0x080126FC
    ldrh r0, [r7, #2]                    @ 0x080126FE
    subs r0, r0, r2                      @ 0x08012700
    movs r3, r1                          @ 0x08012702
    uxtb r3, r3                          @ 0x08012704
    cmp r3, #2                           @ 0x08012706
    bne.n .L_0801271a                    @ 0x08012708
    movs r3, r0                          @ 0x0801270A
    uxth r3, r3                          @ 0x0801270C
    cmp r3, #0x15                        @ 0x0801270E
    blt.n .L_0801271a                    @ 0x08012710
    uxth r0, r0                          @ 0x08012712
    cmp r0, #0x29                        @ 0x08012714
    blt.n .L_080127b4                    @ 0x08012716
    strh r2, [r7, #2]                    @ 0x08012718
.L_0801271a:
    ldrh r0, [r7, #4]                    @ 0x0801271A
    ldrh r2, [r7, #2]                    @ 0x0801271C
    cmp r0, r2                           @ 0x0801271E
    blo.n .L_080127f8                    @ 0x08012720
    movs r0, #0                          @ 0x08012722
    strh r0, [r7]                        @ 0x08012724
    ldrh r0, [r7, #4]                    @ 0x08012726
    cmp r0, #0x78                        @ 0x08012728
    blt.n .L_0801273c                    @ 0x0801272A
    ldrh r0, [r7, #4]                    @ 0x0801272C
    subs r0, #0x78                       @ 0x0801272E
    ldrh r2, [r7, #2]                    @ 0x08012730
    cmp r0, r2                           @ 0x08012732
    blt.n .L_0801273c                    @ 0x08012734
    ldrh r0, [r7, #4]                    @ 0x08012736
    subs r0, #0x3c                       @ 0x08012738
    strh r0, [r7, #4]                    @ 0x0801273A
.L_0801273c:
    .inst.n 0x1C49              @ adds r1, r1, #1                  ; 0x0801273C
.L_0801273e:
    movs r0, r1                          @ 0x0801273E
    uxtb r0, r0                          @ 0x08012740
    cmp r0, #4                           @ 0x08012742
    bge.n .L_080127b0                    @ 0x08012744
    movs r0, #0                          @ 0x08012746
    ldrb r0, [r5]                        @ 0x08012748
    add.w r0, r6, r0, lsl #3             @ 0x0801274A
    movs r2, r1                          @ 0x0801274E
    uxtb r2, r2                          @ 0x08012750
    ldrh.w r2, [r0, r2, lsl #1]          @ 0x08012752
    movs r0, r1                          @ 0x08012756
    uxtb r0, r0                          @ 0x08012758
    cmp r0, #0                           @ 0x0801275A
    bne.n .L_0801276e                    @ 0x0801275C
    ldr.w r0, .L_lit_08012dc0            @ 0x0801275E | SRAM: 16+ x 8 B filtered ADC channels (Pads 0..7, Knobs, Vol, Joy, Batt) (0x20003B40)
    ldrb r3, [r4]                        @ 0x08012762
    ands r3, r3, #3                      @ 0x08012764
    add.w r7, r0, r3, lsl #3             @ 0x08012768
    b.n .L_080126ea                      @ 0x0801276C
.L_0801276e:
    movs r0, r1                          @ 0x0801276E
    uxtb r0, r0                          @ 0x08012770
    cmp r0, #1                           @ 0x08012772
    bne.n .L_0801278a                    @ 0x08012774
    ldr.w r0, .L_lit_08012dc0            @ 0x08012776 | SRAM: 16+ x 8 B filtered ADC channels (Pads 0..7, Knobs, Vol, Joy, Batt) (0x20003B40)
    ldrb r3, [r4]                        @ 0x0801277A
    ands r3, r3, #3                      @ 0x0801277C
    add.w r0, r0, r3, lsl #3             @ 0x08012780
    adds.w r7, r0, #0x20                 @ 0x08012784
    b.n .L_080126ea                      @ 0x08012788
.L_0801278a:
    movs r0, r1                          @ 0x0801278A
    uxtb r0, r0                          @ 0x0801278C
    cmp r0, #2                           @ 0x0801278E
    bne.n .L_080127a2                    @ 0x08012790
    ldr.w r0, .L_lit_08012dc0            @ 0x08012792 | SRAM: 16+ x 8 B filtered ADC channels (Pads 0..7, Knobs, Vol, Joy, Batt) (0x20003B40)
    ldrb r3, [r4]                        @ 0x08012796
    add.w r0, r0, r3, lsl #3             @ 0x08012798
    adds.w r7, r0, #0x40                 @ 0x0801279C
    b.n .L_080126ea                      @ 0x080127A0
.L_080127a2:
    movs r0, r1                          @ 0x080127A2
    uxtb r0, r0                          @ 0x080127A4
    cmp r0, #3                           @ 0x080127A6
    bne.n .L_080126ea                    @ 0x080127A8
    ldrb r0, [r4]                        @ 0x080127AA
    cmp r0, #0                           @ 0x080127AC
    beq.n .L_080126e6                    @ 0x080127AE
.L_080127b0:
    pop.w {r4, r5, r6, r7, r8, sb, sl, pc} @ 0x080127B0
.L_080127b4:
    ldrh r0, [r7, #2]                    @ 0x080127B4
    cmp r0, #0                           @ 0x080127B6
    beq.n .L_0801271a                    @ 0x080127B8
    ldrh r0, [r7, #2]                    @ 0x080127BA
    .inst.n 0x1E40              @ subs r0, r0, #1                  ; 0x080127BC
    strh r0, [r7, #2]                    @ 0x080127BE
    b.n .L_0801271a                      @ 0x080127C0
.L_080127c2:
    ldrh r0, [r7, #2]                    @ 0x080127C2
    movs r3, r2                          @ 0x080127C4
    uxth r3, r3                          @ 0x080127C6
    cmp r0, r3                           @ 0x080127C8
    bhs.n .L_0801271a                    @ 0x080127CA
    ldrh r0, [r7, #2]                    @ 0x080127CC
    subs r0, r2, r0                      @ 0x080127CE
    movs r3, r0                          @ 0x080127D0
    uxth r3, r3                          @ 0x080127D2
    cmp r3, #0x15                        @ 0x080127D4
    blt.n .L_0801271a                    @ 0x080127D6
    uxth r0, r0                          @ 0x080127D8
    cmp r0, #0x29                        @ 0x080127DA
    blt.n .L_080127e2                    @ 0x080127DC
    strh r2, [r7, #2]                    @ 0x080127DE
    b.n .L_0801271a                      @ 0x080127E0
.L_080127e2:
    ldrh r0, [r7, #2]                    @ 0x080127E2
    movw r2, #0xfff                      @ 0x080127E4
    cmp r0, r2                           @ 0x080127E8
    bge.n .L_0801271a                    @ 0x080127EA
    ldrh r0, [r7, #2]                    @ 0x080127EC
    .inst.n 0x1C40              @ adds r0, r0, #1                  ; 0x080127EE
    strh r0, [r7, #2]                    @ 0x080127F0
    b.n .L_0801271a                      @ 0x080127F2
.L_080127f4:
    strh r2, [r7, #2]                    @ 0x080127F4
    b.n .L_0801271a                      @ 0x080127F6
.L_080127f8:
    ldrh r0, [r7, #2]                    @ 0x080127F8
    ldrh r2, [r7, #6]                    @ 0x080127FA
    cmp r0, r2                           @ 0x080127FC
    blo.w .L_080126cc                    @ 0x080127FE
    movw r0, #0xfff                      @ 0x08012802
    strh r0, [r7]                        @ 0x08012806
    ldrh r0, [r7, #6]                    @ 0x08012808
    movw r2, #0xf88                      @ 0x0801280A
    cmp r0, r2                           @ 0x0801280E
    bge.n .L_0801273c                    @ 0x08012810
    ldrh r0, [r7, #2]                    @ 0x08012812
    ldrh r2, [r7, #6]                    @ 0x08012814
    adds r2, #0x78                       @ 0x08012816
    cmp r0, r2                           @ 0x08012818
    blt.n .L_0801273c                    @ 0x0801281A
    ldrh r0, [r7, #6]                    @ 0x0801281C
    adds r0, #0x3c                       @ 0x0801281E
    strh r0, [r7, #6]                    @ 0x08012820
    b.n .L_0801273c                      @ 0x08012822

@ ---- adc_get_channel (stock 0x08012824) ----
@ Return filtered 12-bit ADC value for logical channel 0..16
.global adc_get_channel
.thumb_func
adc_get_channel:
    b.w mod_adc_get_channel              @ v00.26 remote debug ADC override hook
@ [v31-audit] fn_08012830: adc_mux_select(ch) (20 B, v00.31 K8): atomic GPIOB->SCR write for CD4051 mux PB0..PB2 (0..7).
.global fn_08012830
.thumb_func
fn_08012830:
    and r0, r0, #7                       @ clamp ch to 0..7 (PB0..PB2 set bits)
    eor r1, r0, #7                       @ inverse bits to clear on PB0..PB2
    orr.w r0, r0, r1, lsl #16            @ SCR = (clr << 16) | set
    ldr.w r1, .L_lit_08012d94            @ HW_GPIOB_BASE (0x40010C00)
    str r0, [r1, #0x10]                  @ atomic write to GPIOB->SCR (0x40010C10)
    bx lr

@ adc_filter_init_cal (0 callers, orphaned factory cal) removed in v00.31 (D6)
@ fn_08012a24 (dead Factory Test helper) removed in v00.31
@ [v31-audit] fn_08012ab0: hw_spi1_led_and_tmr2_init (294 B): remaps SPI1 & disables JTAG-DP, configures SPI1+DMA1 Ch3 LED chain and TMR2 PWM IRQ.
.global fn_08012ab0
.thumb_func
fn_08012ab0:
    push {r4, lr}                        @ 0x08012AB0
    sub sp, #0x48                        @ 0x08012AB2
    movs r0, #0                          @ 0x08012AB4
    strb.w r0, [sp]                      @ 0x08012AB6
    movs r1, #1                          @ 0x08012ABA
    movw r0, #0x1009                     @ 0x08012ABC
    bl fn_08016bf6                       @ 0x08012AC0
    movs r0, #0x28                       @ 0x08012AC4
    strh.w r0, [sp, #4]                  @ 0x08012AC6
    movs r0, #2                          @ 0x08012ACA
    strb.w r0, [sp, #6]                  @ 0x08012ACC
    movs r0, #0x18                       @ 0x08012AD0
    strb.w r0, [sp, #7]                  @ 0x08012AD2
    ldr.n r4, .L_lit_08012d94            @ 0x08012AD6 | HW/Fixed: GPIOB (PB0..2 Mux, PB3..5 SPI1 LEDs, PB6..7 USART1, PB8..9 BtnCols, PB10..15 OLED/SRCLR) (0x40010C00)
    add r1, sp, #4                       @ 0x08012AD8
    movs r0, r4                          @ 0x08012ADA
    bl fn_0800c358                       @ 0x08012ADC
    @ v00.31 (K1): direct IOMUX RMW for SPI1_GMUX=1 (IOMUX_REMAP5) + SWJ_CFG=2 (IOMUX_REMAP)
    ldr.n r2, .L_lit_08012df4            @ HW_IOMUX_REMAP (0x40010004)
    ldr r0, [r2, #0x24]                  @ IOMUX_REMAP5 (0x40010028)
    bics r0, r0, #0xf0000
    orrs r0, r0, #0x10000
    str r0, [r2, #0x24]
    ldr r0, [r2]                         @ IOMUX_REMAP (0x40010004)
    bics r0, r0, #0x7000000
    orrs r0, r0, #0x2000000
    str r0, [r2]
    mov.w r1, #0x800                     @ 0x08012AF2
    movs r0, r4                          @ 0x08012AF6
    bl fn_0800c448                       @ 0x08012AF8
    movs r1, #0x10                       @ 0x08012AFC
    movs r0, r4                          @ 0x08012AFE
    bl fn_0800c442                       @ 0x08012B00
    movs r0, #0x10                       @ 0x08012B04
    strh.w r0, [sp, #4]                  @ 0x08012B06
    movs r0, #0x10                       @ 0x08012B0A
    strb.w r0, [sp, #7]                  @ 0x08012B0C
    add r1, sp, #4                       @ 0x08012B10
    movs r0, r4                          @ 0x08012B12
    bl fn_0800c358                       @ 0x08012B14
    mov.w r0, #0x800                     @ 0x08012B18
    strh.w r0, [sp, #4]                  @ 0x08012B1C
    add r1, sp, #4                       @ 0x08012B20
    movs r0, r4                          @ 0x08012B22
    bl fn_0800c358                       @ 0x08012B24
    add r0, sp, #8                       @ 0x08012B28
    bl fn_08015d94                       @ 0x08012B2A
    mov.w r0, #0xc000                    @ 0x08012B2E
    strh.w r0, [sp, #8]                  @ 0x08012B32
    mov.w r0, #0x104                     @ 0x08012B36
    strh.w r0, [sp, #0xa]                @ 0x08012B3A
    movs r0, #0                          @ 0x08012B3E
    strh.w r0, [sp, #0xc]                @ 0x08012B40
    movs r0, #0                          @ 0x08012B44
    strh.w r0, [sp, #0xe]                @ 0x08012B46
    movs r0, #0                          @ 0x08012B4A
    strh.w r0, [sp, #0x10]               @ 0x08012B4C
    mov.w r0, #0x200                     @ 0x08012B50
    strh.w r0, [sp, #0x12]               @ 0x08012B54
    movs r0, #0x18                       @ 0x08012B58
    strh.w r0, [sp, #0x14]               @ 0x08012B5A
    movs r0, #0                          @ 0x08012B5E
    strh.w r0, [sp, #0x16]               @ 0x08012B60
    movs r0, #7                          @ 0x08012B64
    strh.w r0, [sp, #0x18]               @ 0x08012B66
    ldr.n r4, .L_lit_08012df8            @ 0x08012B6A | HW/Fixed: SPI1 base (74HC595 24-LED shift chain) (0x40013000)
    add r1, sp, #8                       @ 0x08012B6C
    movs r0, r4                          @ 0x08012B6E
    bl fn_08015d38                       @ 0x08012B70
    movs r2, #1                          @ 0x08012B74
    movs r1, #2                          @ 0x08012B76
    movs r0, r4                          @ 0x08012B78
    bl fn_08015dd6                       @ 0x08012B7A
    movs r1, #1                          @ 0x08012B7E
    movs r0, r4                          @ 0x08012B80
    bl fn_08015dba                       @ 0x08012B82
    ldr.n r4, .L_lit_08012dfc            @ 0x08012B86 | HW/Fixed: DMA1 Channel 3 CTRL (LED PWM SPI1 TX) (0x40020030)
    movs r0, r4                          @ 0x08012B88
    bl dma_channel_reset                 @ 0x08012B8A | Reset DMA1/DMA2 channel registers & clear interrupt fla
    add r0, sp, #0x1c                    @ 0x08012B8E
    bl fn_08015c76                       @ 0x08012B90
    ldr.n r0, .L_lit_08012e00            @ 0x08012B94 | HW/Fixed: SPI1 data register (DMA1_Ch3 CPADDR target) (0x4001300C)
    str r0, [sp, #0x1c]                  @ 0x08012B96
    mov r0, sp                           @ 0x08012B98
    str r0, [sp, #0x20]                  @ 0x08012B9A
    movs r0, #0x10                       @ 0x08012B9C
    str r0, [sp, #0x24]                  @ 0x08012B9E
    movs r0, #1                          @ 0x08012BA0
    str r0, [sp, #0x28]                  @ 0x08012BA2
    movs r0, #0                          @ 0x08012BA4
    str r0, [sp, #0x2c]                  @ 0x08012BA6
    movs r0, #0x80                       @ 0x08012BA8
    str r0, [sp, #0x30]                  @ 0x08012BAA
    movs r0, #0                          @ 0x08012BAC
    str r0, [sp, #0x34]                  @ 0x08012BAE
    movs r0, #0                          @ 0x08012BB0
    str r0, [sp, #0x38]                  @ 0x08012BB2
    movs r0, #0                          @ 0x08012BB4
    str r0, [sp, #0x3c]                  @ 0x08012BB6
    mov.w r0, #0x2000                    @ 0x08012BB8
    str r0, [sp, #0x40]                  @ 0x08012BBC
    movs r0, #0                          @ 0x08012BBE
    str r0, [sp, #0x44]                  @ 0x08012BC0
    add r1, sp, #0x1c                    @ 0x08012BC2
    movs r0, r4                          @ 0x08012BC4
    bl dma_channel_init                  @ 0x08012BC6 | Configure DMA channel control, transfer count & address
    movs r1, #1                          @ 0x08012BCA
    movs r0, r4                          @ 0x08012BCC
    bl dma_channel_enable                @ 0x08012BCE | Enable or disable a DMA channel
    add sp, #0x48                        @ 0x08012BD2
    pop {r4, pc}                         @ 0x08012BD4
@ [v31-audit] fn_08012bd6: hw_usart1_sam_midi_init (v00.31 D7: TX-only PB6/7 31,250 baud 8N1 for SAM2635; RXNE & NVIC IRQ disabled)
.global fn_08012bd6
.thumb_func
fn_08012bd6:
    push {r4, lr}                        @ 0x08012BD6
    sub sp, #0x48                        @ 0x08012BD8
    @ v00.31 (D7): unused USART1 RX ring indices zeroing removed
    movs r1, #1                          @ 0x08012BE6
    movs r0, #0x29                       @ 0x08012BE8
    bl fn_08016bf6                       @ 0x08012BEA
    movs r0, #0xc0                       @ 0x08012BEE
    strh.w r0, [sp, #4]                  @ 0x08012BF0
    movs r0, #2                          @ 0x08012BF4
    strb.w r0, [sp, #6]                  @ 0x08012BF6
    movs r0, #0x18                       @ 0x08012BFA
    strb.w r0, [sp, #7]                  @ 0x08012BFC
    add r1, sp, #4                       @ 0x08012C00
    ldr.n r0, .L_lit_08012d94            @ 0x08012C02 | HW/Fixed: GPIOB (PB0..2 Mux, PB3..5 SPI1 LEDs, PB6..7 USART1, PB8..9 BtnCols, PB10..15 OLED/SRCLR) (0x40010C00)
    bl fn_0800c358                       @ 0x08012C04
    @ v00.31 (K1): direct IOMUX RMW for USART1_GMUX=1 (IOMUX_REMAP6)
    ldr.n r2, .L_lit_08012df4            @ HW_IOMUX_REMAP (0x40010004)
    ldr r0, [r2, #0x28]                  @ IOMUX_REMAP6 (0x4001002C)
    bics r0, r0, #0xf0000
    orrs r0, r0, #0x10000
    str r0, [r2, #0x28]
    movs r0, #4                          @ 0x08012C10
    strh.w r0, [sp, #4]                  @ 0x08012C12
    movs r0, #0x10                       @ 0x08012C16
    strb.w r0, [sp, #7]                  @ 0x08012C18
    ldr.n r4, .L_lit_08012e10            @ 0x08012C1C | HW/Fixed: GPIOD (PD2 SAM2635 RESET_N active-LOW) (0x40011400)
    add r1, sp, #4                       @ 0x08012C1E
    movs r0, r4                          @ 0x08012C20
    bl fn_0800c358                       @ 0x08012C22
    movs r1, #4                          @ 0x08012C26
    movs r0, r4                          @ 0x08012C28
    bl fn_0800c448                       @ 0x08012C2A
    movs r1, #1                          @ 0x08012C2E
    mov.w r0, #0x4000                    @ 0x08012C30
    bl fn_08016bf6                       @ 0x08012C34
    add r0, sp, #0xc                     @ 0x08012C38
    bl fn_080170a0                       @ 0x08012C3A
    movw r0, #0x7a12                     @ 0x08012C3E
    str r0, [sp, #0xc]                   @ 0x08012C42
    movs r0, #0                          @ 0x08012C44
    strh.w r0, [sp, #0x10]               @ 0x08012C46
    movs r0, #0                          @ 0x08012C4A
    strh.w r0, [sp, #0x12]               @ 0x08012C4C
    movs r0, #0                          @ 0x08012C50
    strh.w r0, [sp, #0x14]               @ 0x08012C52
    movs r0, #0                          @ 0x08012C56
    strh.w r0, [sp, #0x18]               @ 0x08012C58
    movs r0, #8                          @ v00.31 (D7): TX-only (TEN); RX/RXNE unused for SAM2635
    strh.w r0, [sp, #0x16]               @ 0x08012C5E
    ldr.n r4, .L_lit_08012e14            @ 0x08012C62 | HW/Fixed: USART1 base (31,250 bps MIDI to/from SAM2635) (0x40013800)
    add r1, sp, #0xc                     @ 0x08012C64
    movs r0, r4                          @ 0x08012C66
    bl fn_08016fdc                       @ 0x08012C68
    @ v00.31 (D7): USART_RDBFIE (fn_080170d8) and NVIC USART1_IRQn (fn_0801660e) disabled
    movs r2, #1                          @ 0x08012C78
    movs r1, #0x80                       @ 0x08012C7A
    movs r0, r4                          @ 0x08012C7C
    bl fn_0801712c                       @ 0x08012C7E
    movs r1, #1                          @ 0x08012CA0
    movs r0, r4                          @ 0x08012CA2
    bl fn_080170bc                       @ 0x08012CA4
    movs r0, #0                          @ 0x08012CA8
    strb.w r0, [sp]                      @ 0x08012CAA
    ldr.n r4, .L_lit_08012e18            @ 0x08012CAE | HW/Fixed: DMA1 Channel 4 CTRL (SAM2635 USART1 TX) (0x40020044)
    movs r0, r4                          @ 0x08012CB0
    bl dma_channel_reset                 @ 0x08012CB2 | Reset DMA1/DMA2 channel registers & clear interrupt fla
    add r0, sp, #0x1c                    @ 0x08012CB6
    bl fn_08015c76                       @ 0x08012CB8
    ldr.n r0, .L_lit_08012e1c            @ 0x08012CBC | HW/Fixed: USART1 data register (DMA1_Ch4 CPADDR target) (0x40013804)
    str r0, [sp, #0x1c]                  @ 0x08012CBE
    mov r0, sp                           @ 0x08012CC0
    str r0, [sp, #0x20]                  @ 0x08012CC2
    movs r0, #0x10                       @ 0x08012CC4
    str r0, [sp, #0x24]                  @ 0x08012CC6
    movs r0, #1                          @ 0x08012CC8
    str r0, [sp, #0x28]                  @ 0x08012CCA
    movs r0, #0                          @ 0x08012CCC
    str r0, [sp, #0x2c]                  @ 0x08012CCE
    movs r0, #0x80                       @ 0x08012CD0
    str r0, [sp, #0x30]                  @ 0x08012CD2
    movs r0, #0                          @ 0x08012CD4
    str r0, [sp, #0x34]                  @ 0x08012CD6
    movs r0, #0                          @ 0x08012CD8
    str r0, [sp, #0x38]                  @ 0x08012CDA
    movs r0, #0                          @ 0x08012CDC
    str r0, [sp, #0x3c]                  @ 0x08012CDE
    mov.w r0, #0x2000                    @ 0x08012CE0
    str r0, [sp, #0x40]                  @ 0x08012CE4
    movs r0, #0                          @ 0x08012CE6
    str r0, [sp, #0x44]                  @ 0x08012CE8
    add r1, sp, #0x1c                    @ 0x08012CEA
    movs r0, r4                          @ 0x08012CEC
    bl dma_channel_init                  @ 0x08012CEE | Configure DMA channel control, transfer count & address
    movs r1, #1                          @ 0x08012CF2
    movs r0, r4                          @ 0x08012CF4
    bl dma_channel_enable                @ 0x08012CF6 | Enable or disable a DMA channel
    add sp, #0x48                        @ 0x08012CFA
    pop {r4, pc}                         @ 0x08012CFC

@ USART1_IRQHandler (unread SAM2635 RX ring ISR; RXNE & NVIC disabled above) removed in v00.31 (D7)
@ [v31-audit] fn_08012d2a: keybed_set_octave_leds(dir, blink) (38 B): updates OCT-/OCT+ LEDs 13/14.
.global fn_08012d2a
.thumb_func
fn_08012d2a:
    push {r4}                            @ 0x08012D2A
    ldr.n r2, .L_lit_08012e24            @ 0x08012D2C | SRAM: USART1 error/status counter (0x20003F44)
    ldr r3, [r2]                         @ 0x08012D2E
    ldr.n r4, .L_lit_08012e28            @ 0x08012D30 | LCG_MULT_1103515245 (Snake PRNG)
    movw r1, #0x3039                     @ 0x08012D32
    mla r3, r4, r3, r1                   @ 0x08012D36
    str r3, [r2]                         @ 0x08012D3A
    ldr r1, [r2]                         @ 0x08012D3C
    lsrs r1, r1, #0x10                   @ 0x08012D3E
    uxtb r0, r0                          @ 0x08012D40
    udiv r2, r1, r0                      @ 0x08012D42
    mls r0, r0, r2, r1                   @ 0x08012D46
    uxtb r0, r0                          @ 0x08012D4A
    pop {r4}                             @ 0x08012D4C
    bx lr                                @ 0x08012D4E
@ [v31-audit] fn_08012d50: hw_tmr3_init (42 B): configures TMR3 (~1 kHz pad FSR / ADC / button service ISR).
.global fn_08012d50
.thumb_func
fn_08012d50:
    push {r4, lr}                        @ 0x08012D50
    movs r4, r0                          @ 0x08012D52
    bl FLASH_Unlock                      @ 0x08012D54 | Write FLASH_KEY1 / FLASH_KEY2 to HW_FLASH_UNLOCK
    bl fn_08017270                       @ 0x08012D58
    movs r1, r4                          @ 0x08012D5C
    uxtb r1, r1                          @ 0x08012D5E
    ldr.n r0, .L_lit_08012e2c            @ 0x08012D60 | HW/Fixed: User System Data byte DATA0 (0x1FFFF804) (0x1FFFF804)
    bl fn_08017420                       @ 0x08012D62
    uxth r4, r4                          @ 0x08012D66
    lsrs r4, r4, #8                      @ 0x08012D68
    movs r1, r4                          @ 0x08012D6A
    uxtb r1, r1                          @ 0x08012D6C
    ldr.n r0, .L_lit_08012e30            @ 0x08012D6E | HW/Fixed: User System Data byte DATA1 (0x1FFFF806; EPP0..3 start at 0x1FFFF808) (0x1FFFF806)
    bl fn_08017420                       @ 0x08012D70
    bl fn_080171c2                       @ 0x08012D74
    pop {r4, pc}                         @ 0x08012D78
@ [v31-audit] fn_08012d7a: hw_systick_and_nvic_init (186 B): configures SysTick (50 kHz / 20 us at 48 MHz) and NVIC IRQ priorities.
.global fn_08012d7a
.thumb_func
fn_08012d7a:
    ldr.n r0, .L_lit_08012e2c            @ 0x08012D7A | HW/Fixed: User System Data byte DATA0 (0x1FFFF804) (0x1FFFF804)
    ldrh r0, [r0]                        @ 0x08012D7C
    and r0, r0, #0xff                    @ 0x08012D7E
    ldr.n r1, .L_lit_08012e30            @ 0x08012D82 | HW/Fixed: User System Data byte DATA1 (0x1FFFF806; EPP0..3 start at 0x1FFFF808) (0x1FFFF806)
    ldrh r1, [r1]                        @ 0x08012D84
    orrs.w r0, r0, r1, lsl #8            @ 0x08012D86
    uxth r0, r0                          @ 0x08012D8A
    bx lr                                @ 0x08012D8C
    .p2alignw 2, 0x0000         @ align pool/data to 4 bytes
.L_lit_08012d90:
    .word HW_GPIOA_BASE             @ HW/Fixed: GPIOA (PA0..2 ADC muxes, PA3..4 Enc, PA5 Batt, PA6 Sust, PA15 AMP_MUTE) (0x40010800)
.L_lit_08012d94:
    .word HW_GPIOB_BASE             @ HW/Fixed: GPIOB (PB0..2 Mux, PB3..5 SPI1 LEDs, PB6..7 USART1, PB8..9 BtnCols, PB10..15 OLED/SRCLR) (0x40010C00)
.L_lit_08012d98:
    .word HW_SPI2_BASE              @ HW/Fixed: SPI2 base (OLED SSD1306 3 MHz TX) (0x40003800)
.L_lit_08012d9c:
    .word HW_DMA1_CH5_CTRL          @ HW/Fixed: DMA1 Channel 5 CTRL (SSD1306 SPI2 TX) (0x40020058)
.L_lit_08012da0:
    .word HW_SPI2_DT                @ HW/Fixed: SPI2 data register (TX byte / DMA1_Ch5 CPADDR target) (0x4000380C)
.L_lit_08012da4:
    .word HW_GPIOC_BASE             @ HW/Fixed: GPIOC (PC0..7 Keybed Cols out, PC8..15 Matrix Rows in) (0x40011000)
.L_lit_08012da8:
    .word HW_TMR3_BASE              @ HW/Fixed: TMR3 base (10 kHz / 100 us system timer) (0x40000400)
.L_lit_08012db4:
    .word RAM_ARP_GATE_ACTIVE       @ SRAM: Arp note gate ON/OFF flag (0x20003FD9)
.L_lit_08012db8:
    .word RAM_ADC_DMA_READY         @ SRAM: ADC1 mux scan pipeline state (0x20003FCA)
.L_lit_08012dbc:
    .word RAM_ADC_MUX_SEL           @ SRAM: Active PB0..PB2 analog mux channel select (0..7) (0x20003FC9)
.L_lit_08012dc0:
    .word RAM_ADC_FILTERED          @ SRAM: 16+ x 8 B filtered ADC channels (Pads 0..7, Knobs, Vol, Joy, Batt) (0x20003B40)
.L_lit_08012dc4:
    .word ro_knob_adc_lut           @ .rodata -> ro_knob_adc_lut (0x0801BA1C)
.L_lit_08012dc8:
    .word RAM_FLASH_SECTOR_CACHE    @ SRAM: 2 KiB RAM mirror for Last Page (0x0801F800) serials/cal/factory presets (0x20000EC8)
.L_lit_08012dcc:
    .word RAM_JOY_CENTER_X          @ SRAM: Joystick X center calibration (ADC ch 12, default ~0x0800) (0x20003F94)
.L_lit_08012dd0:
    .word RAM_JOY_CENTER_Y          @ SRAM: Joystick Y center calibration (ADC ch 14, default ~0x0800) (0x20003F96)
.L_lit_08012dd4:
    .word HW_DMA1_CH1_CTRL          @ HW/Fixed: DMA1 Channel 1 CTRL (ADC1 -> RAM_ADC_DMA_RAW) (0x40020008)
.L_lit_08012dd8:
    .word HW_ADC1_ODT               @ HW/Fixed: ADC1 regular conversion data register (DMA1_Ch1 CPADDR source) (0x4001244C)
.L_lit_08012ddc:
    .word RAM_ADC_DMA_RAW           @ SRAM: Raw 4 x u16 ADC1 DMA1_Ch1 target ([0]=PA0, [1]=PA1, [2]=PA2, [3]=PA5 Batt) (0x20003DFC)
.L_lit_08012de0:
    .word HW_ADC1_BASE              @ HW/Fixed: ADC1 (Pad FSRs, Knobs K1..K4, Volume, Joystick X/Y, Battery PA5) (0x40012400)
.L_lit_08012de4:
    .word RAM_ADC_MUX_SETTLE        @ SRAM: ADC mux settle wait state (0x20003FCB)
.L_lit_08012de8:
    .word RAM_ADC_MUX_NEXT          @ SRAM: ADC mux next channel step (0x20003FCC)
.L_lit_08012dec:
    .word HW_DMA1_CH1_MADDR         @ HW/Fixed: DMA1 Channel 1 CMADDR (0x40020014)
.L_lit_08012df0:
    .word RAM_ADC_BATT_CH16         @ SRAM: Filtered ADC channel 16 struct (PA5 Battery voltage) (0x20003BC0)
.L_lit_08012df4:
    .word HW_IOMUX_REMAP            @ HW/Fixed: IOMUX_REMAP (0x40010004; +0x24=REMAP5, +0x28=REMAP6)
.L_lit_08012df8:
    .word HW_SPI1_BASE              @ HW/Fixed: SPI1 base (74HC595 24-LED shift chain) (0x40013000)
.L_lit_08012dfc:
    .word HW_DMA1_CH3_CTRL          @ HW/Fixed: DMA1 Channel 3 CTRL (LED PWM SPI1 TX) (0x40020030)
.L_lit_08012e00:
    .word HW_SPI1_DT                @ HW/Fixed: SPI1 data register (DMA1_Ch3 CPADDR target) (0x4001300C)
.L_lit_08012e10:
    .word HW_GPIOD_BASE             @ HW/Fixed: GPIOD (PD2 SAM2635 RESET_N active-LOW) (0x40011400)
.L_lit_08012e14:
    .word HW_USART1_BASE            @ HW/Fixed: USART1 base (31,250 bps MIDI to/from SAM2635) (0x40013800)
.L_lit_08012e18:
    .word HW_DMA1_CH4_CTRL          @ HW/Fixed: DMA1 Channel 4 CTRL (SAM2635 USART1 TX) (0x40020044)
.L_lit_08012e1c:
    .word HW_USART1_DT              @ HW/Fixed: USART1 data register (DMA1_Ch4 CPADDR target) (0x40013804)
.L_lit_08012e24:
    .word RAM_UART_RX_ERR_CNT       @ SRAM: USART1 error/status counter (0x20003F44)
.L_lit_08012e28:
    .word 0x41C64E6D                @ LCG_MULT_1103515245 (Snake PRNG)
.L_lit_08012e2c:
    .word USD_DATA0                 @ HW/Fixed: User System Data byte DATA0 (0x1FFFF804) (0x1FFFF804)
.L_lit_08012e30:
    .word USD_DATA1                 @ HW/Fixed: User System Data byte DATA1 (0x1FFFF806; EPP0..3 start at 0x1FFFF808) (0x1FFFF806)
@ fn_08012e34 (dead Factory Test helper) removed in v00.31
.global __iar_zero_init3
.thumb_func
__iar_zero_init3:
    push {r4, r5}                        @ 0x08012E72
    movs r5, #0                          @ 0x08012E74
    b.n .L_08012ea0                      @ 0x08012E76
.L_08012e78:
    ldr r2, [r0], #4                     @ 0x08012E78
    lsls r3, r2, #0x1f                   @ 0x08012E7C
    itt mi                               @ 0x08012E7E
    submi.w r3, sb, #1                   @ 0x08012E80
    addmi r2, r3, r2                     @ 0x08012E84
.L_08012e86:
    .inst.n 0x1F09              @ subs r1, r1, #4                  ; 0x08012E86
    cmp r1, #4                           @ 0x08012E88
    str r5, [r2], #4                     @ 0x08012E8A
    bhs.n .L_08012e86                    @ 0x08012E8E
    mov r3, r2                           @ 0x08012E90
    lsls r4, r1, #0x1e                   @ 0x08012E92
    itt mi                               @ 0x08012E94
    strhmi r5, [r2]                      @ 0x08012E96
    .inst.n 0x1C9B              @ addmi r3, r3, #2                 ; 0x08012E98
    lsls r1, r1, #0x1f                   @ 0x08012E9A
    it mi                                @ 0x08012E9C
    strbmi r5, [r3]                      @ 0x08012E9E
.L_08012ea0:
    ldr r1, [r0], #4                     @ 0x08012EA0
    cmp r1, #0                           @ 0x08012EA4
    bne.n .L_08012e78                    @ 0x08012EA6
    pop {r4, r5}                         @ 0x08012EA8
    bx lr                                @ 0x08012EAA
@ [v31-audit] fn_08012eac: pad_fsr_init (92 B): zeroes RAM_PAD_STATES_BASE, clears AT states, initializes pad thresholds & LEDs.
.global fn_08012eac
.thumb_func
fn_08012eac:
    push {r4, lr}                        @ 0x08012EAC
    movs r0, #0                          @ 0x08012EAE
    b.n .L_08012ee2                      @ 0x08012EB0
.L_08012eb2:
    movs r1, #0x30                       @ 0x08012EB2
    ldr.w r2, .L_lit_08013860            @ 0x08012EB4 | SRAM: 8 x 48 B Pad FSR FSM structs (state, peak, last_ms, note, aftertouch) (0x200031C0)
    movs r3, r0                          @ 0x08012EB8
    uxtb r3, r3                          @ 0x08012EBA
    muls r3, r1, r3                      @ 0x08012EBC
    add r3, r2                           @ 0x08012EBE
    movs r4, #0                          @ 0x08012EC0
    strb r4, [r3, #2]                    @ 0x08012EC2
    movs r3, r0                          @ 0x08012EC4
    uxtb r3, r3                          @ 0x08012EC6
    muls r3, r1, r3                      @ 0x08012EC8
    add r3, r2                           @ 0x08012ECA
    movs r4, #0                          @ 0x08012ECC
    strb r4, [r3, #3]                    @ 0x08012ECE
    movs r3, r0                          @ 0x08012ED0
    uxtb r3, r3                          @ 0x08012ED2
    mul r1, r1, r3                       @ 0x08012ED4
    add r1, r2                           @ 0x08012ED8
    movs r2, #0                          @ 0x08012EDA
    strb.w r2, [r1, #0x29]               @ 0x08012EDC
    .inst.n 0x1C40              @ adds r0, r0, #1                  ; 0x08012EE0
.L_08012ee2:
    movs r1, r0                          @ 0x08012EE2
    uxtb r1, r1                          @ 0x08012EE4
    cmp r1, #8                           @ 0x08012EE6
    blt.n .L_08012eb2                    @ 0x08012EE8
    bl pad_load_preset_cfg               @ 0x08012EEA | Load Pad channel/notes/CCs/Aftertouch mode from RAM_ACT
    movs r0, #0                          @ 0x08012EEE
    ldr.w r1, .L_lit_08013864            @ 0x08012EF0 | SRAM: 1 when Full Level (pads velocity=127) is ON (0x20003FF9)
    strb r0, [r1]                        @ 0x08012EF4
    movs r0, #0                          @ 0x08012EF6
    ldr.w r1, .L_lit_08013868            @ 0x08012EF8 | SRAM: 1 when Note Repeat is ON (0x20003FFA)
    strb r0, [r1]                        @ 0x08012EFC
    movs r0, #0                          @ 0x08012EFE
    ldr.w r1, .L_lit_0801386c            @ 0x08012F00 | SRAM: Note Repeat active pad bitmask / latched gate (0x20003FFB)
    strb r0, [r1]                        @ 0x08012F04
    pop {r4, pc}                         @ 0x08012F06

@ ---- pad_load_preset_cfg (stock 0x08012F08) ----
@ Load Pad channel/notes/CCs/Aftertouch mode from RAM_ACTIVE_PRESET
.global pad_load_preset_cfg
.thumb_func
pad_load_preset_cfg:
    push {r3, r4, r5, lr}                @ 0x08012F08
    ldr.w r4, .L_lit_08013870            @ 0x08012F0A | SRAM: Active 215-byte AD21 preset RAM mirror (+205=voice, +206=drum_kit) (0x20003740)
    ldrb r0, [r4, #0x10]                 @ 0x08012F0E
    ldr.w r1, .L_lit_08013874            @ 0x08012F10 | SRAM: Note Repeat pad retrigger state (0x20003FF7)
    strb r0, [r1]                        @ 0x08012F14
    ldrb r0, [r4, #0x11]                 @ 0x08012F16
    ldr.w r1, .L_lit_08013878            @ 0x08012F18 | SRAM: Pad Aftertouch mode (0=Off, 1=PolyAT 0xA9, 2=ChAT 0xD9) (0x20003FF8)
    strb r0, [r1]                        @ 0x08012F1C
    movs r0, #0                          @ 0x08012F1E
    ldr.w r1, .L_lit_0801387c            @ 0x08012F20 | SRAM: Currently selected Favorite slot index (0..7) (0x20003FF6)
    strb r0, [r1]                        @ 0x08012F24
    movs r1, #0x20                       @ 0x08012F26
    movs r0, #0                          @ 0x08012F28
    bl led_set_brightness                @ 0x08012F2A | Set LED brightness 0..32 (clamps backlit panel LEDs 2..
    movs r1, #0                          @ 0x08012F2E
    movs r0, #1                          @ 0x08012F30
    bl led_set_brightness                @ 0x08012F32 | Set LED brightness 0..32 (clamps backlit panel LEDs 2..
    movs r0, #0                          @ 0x08012F36
    b.n .L_08012f76                      @ 0x08012F38
.L_08012f3a:
    ldr.w r2, .L_lit_08013880            @ 0x08012F3A | SRAM: Note Repeat per-pad timing & retrigger state table (0x20003C68)
    movs r3, r0                          @ 0x08012F3E
    uxtb r3, r3                          @ 0x08012F40
    lsls r3, r3, #5                      @ 0x08012F42
    add r2, r3                           @ 0x08012F44
    movs r3, r1                          @ 0x08012F46
    uxtb r3, r3                          @ 0x08012F48
    add.w r2, r2, r3, lsl #2             @ 0x08012F4A
    movs r3, r0                          @ 0x08012F4E
    uxtb r3, r3                          @ 0x08012F50
    add.w r3, r4, r3, lsl #3             @ 0x08012F52
    movs r5, r1                          @ 0x08012F56
    uxtb r5, r5                          @ 0x08012F58
    add r3, r5                           @ 0x08012F5A
    ldrb.w r3, [r3, #0x25]               @ 0x08012F5C
    strb r3, [r2]                        @ 0x08012F60
    movs r3, #0                          @ 0x08012F62
    strb r3, [r2, #1]                    @ 0x08012F64
    movs r3, #0                          @ 0x08012F66
    strb r3, [r2, #2]                    @ 0x08012F68
    .inst.n 0x1C49              @ adds r1, r1, #1                  ; 0x08012F6A
.L_08012f6c:
    movs r2, r1                          @ 0x08012F6C
    uxtb r2, r2                          @ 0x08012F6E
    cmp r2, #8                           @ 0x08012F70
    blt.n .L_08012f3a                    @ 0x08012F72
    .inst.n 0x1C40              @ adds r0, r0, #1                  ; 0x08012F74
.L_08012f76:
    movs r1, r0                          @ 0x08012F76
    uxtb r1, r1                          @ 0x08012F78
    cmp r1, #2                           @ 0x08012F7A
    bge.n .L_08012f82                    @ 0x08012F7C
    movs r1, #0                          @ 0x08012F7E
    b.n .L_08012f6c                      @ 0x08012F80
.L_08012f82:
    pop {r0, r4, r5, pc}                 @ 0x08012F82

@ ---- pad_fsr_scan_tick (stock 0x08012F84) ----
@ 100 us Pad FSR peak-detect FSM (thresh >= 501, 20 ms peak window, PAD_VEL_LUT + AT)
.global pad_fsr_scan_tick
.thumb_func
pad_fsr_scan_tick:
    push.w {r3, r4, r5, r6, r7, r8, sb, sl, fp, lr} @ 0x08012F84
    ldr.w r4, .L_lit_08013884            @ 0x08012F88 | SRAM: Active Pad FSR scan index (0..7) in 100 us ISR (0x20003FFC)
    ldr.w sl, .L_lit_08013860            @ 0x08012F8C | SRAM: 8 x 48 B Pad FSR FSM structs (state, peak, last_ms, note, aftertouch) (0x200031C0)
    ldrb r1, [r4]                        @ 0x08012F90
    movs r0, #0x30                       @ 0x08012F92
    muls r1, r0, r1                      @ 0x08012F94
    add.w r5, sl, r1                     @ 0x08012F96
    ldr.w r0, .L_lit_08013888            @ 0x08012F9A | .rodata -> ro_pad_adc_lut (0x0801BAD4)
    ldrb r1, [r4]                        @ 0x08012F9E
    ldrb r0, [r0, r1]                    @ 0x08012FA0
    bl adc_get_channel                   @ 0x08012FA2 | Return filtered 12-bit ADC value for logical channel 0.
    movs r7, r0                          @ 0x08012FA6
    strh r7, [r5]                        @ 0x08012FA8
    ldrb r0, [r5, #2]                    @ 0x08012FAA
    cmp r0, #0                           @ 0x08012FAC
    bne.w .L_08013210                    @ 0x08012FAE
    ldr.w r0, .L_lit_0801388c            @ 0x08012FB2 | SRAM: 1 while FAVORITES button is held (select slot via Pad 1..8) (0x20003FB0)
    ldrb r1, [r0]                        @ 0x08012FB6
    cmp r1, #1                           @ 0x08012FB8
    bne.n .L_08013042                    @ 0x08012FBA
    ldr.w r1, .L_lit_08013890            @ 0x08012FBC | SRAM: 1 while PAD BANK A/B is held (0x20003FB5)
    ldrb r1, [r1]                        @ 0x08012FC0
    cmp r1, #1                           @ 0x08012FC2
    bne.n .L_08013042                    @ 0x08012FC4
    uxth r7, r7                          @ 0x08012FC6
    movw r0, #0x1f5                      @ 0x08012FC8
    cmp r7, r0                           @ 0x08012FCC
    blt.w .L_08013340                    @ 0x08012FCE
    movs r0, #1                          @ 0x08012FD2
    ldr.w r1, .L_lit_08013894            @ 0x08012FD4 | SRAM: Active Pad Bank (0 = Bank A, 1 = Bank B) (0x20003FB6)
    strb r0, [r1]                        @ 0x08012FD8
    ldrb r0, [r4]                        @ 0x08012FDA
    bl fn_08013fa8                       @ 0x08012FDC
    movs r6, #0                          @ 0x08012FE0
    b.n .L_08012ff6                      @ 0x08012FE2
.L_08012fe4:
    movs r1, #0                          @ 0x08012FE4
    ldr.w r0, .L_lit_08013898            @ 0x08012FE6 | .rodata -> ro_pad_led_lut (0x0801BADC)
    movs r2, r6                          @ 0x08012FEA
    uxtb r2, r2                          @ 0x08012FEC
    ldrb r0, [r0, r2]                    @ 0x08012FEE
    bl fn_0800e09e                       @ 0x08012FF0
    .inst.n 0x1C76              @ adds r6, r6, #1                  ; 0x08012FF4
.L_08012ff6:
    movs r0, r6                          @ 0x08012FF6
    uxtb r0, r0                          @ 0x08012FF8
    cmp r0, #8                           @ 0x08012FFA
    blt.n .L_08012fe4                    @ 0x08012FFC
    ldr.w r0, .L_lit_0801389c            @ 0x08012FFE | SRAM: Active preset modified / Favorites dirty flag (0x20003FFD)
    ldrb r0, [r0]                        @ 0x08013002
    ldrb r1, [r4]                        @ 0x08013004
    cmp r0, r1                           @ 0x08013006
    bne.n .L_08013024                    @ 0x08013008
    movs r0, #0x20                       @ 0x0801300A
    str r0, [sp]                         @ 0x0801300C
    movw r2, #0x1388                     @ 0x0801300E
    movs r3, #0                          @ 0x08013012
    movs r1, #3                          @ 0x08013014
    ldr.w r0, .L_lit_08013898            @ 0x08013016 | .rodata -> ro_pad_led_lut (0x0801BADC)
    ldrb r6, [r4]                        @ 0x0801301A
    ldrb r0, [r0, r6]                    @ 0x0801301C
    bl fn_0800e05c                       @ 0x0801301E
    b.n .L_0801303c                      @ 0x08013022
.L_08013024:
    movs r0, #0x20                       @ 0x08013024
    str r0, [sp]                         @ 0x08013026
    movw r2, #0x1388                     @ 0x08013028
    movs r3, #0                          @ 0x0801302C
    movs r1, #3                          @ 0x0801302E
    ldr.w r0, .L_lit_08013898            @ 0x08013030 | .rodata -> ro_pad_led_lut (0x0801BADC)
    ldrb r6, [r4]                        @ 0x08013034
    ldrb r0, [r0, r6]                    @ 0x08013036
    bl fn_0800e05c                       @ 0x08013038
.L_0801303c:
    movs r0, #1                          @ 0x0801303C
    strb r0, [r5, #2]                    @ 0x0801303E
    b.n .L_08013340                      @ 0x08013040
.L_08013042:
    ldrb r0, [r0]                        @ 0x08013042
    cmp r0, #1                           @ 0x08013044
    bne.n .L_08013098                    @ 0x08013046
    uxth r7, r7                          @ 0x08013048
    movw r0, #0x1f5                      @ 0x0801304A
    cmp r7, r0                           @ 0x0801304E
    blt.w .L_08013340                    @ 0x08013050
    movs r1, #1                          @ 0x08013054
    ldrb r0, [r4]                        @ 0x08013056
    bl fav_load_slot                     @ 0x08013058 | Wear-leveled read of 215-byte preset from Flash page 0x
    movs r6, #0                          @ 0x0801305C
    b.n .L_08013072                      @ 0x0801305E
.L_08013060:
    movs r1, #0                          @ 0x08013060
    ldr.w r0, .L_lit_08013898            @ 0x08013062 | .rodata -> ro_pad_led_lut (0x0801BADC)
    movs r2, r6                          @ 0x08013066
    uxtb r2, r2                          @ 0x08013068
    ldrb r0, [r0, r2]                    @ 0x0801306A
    bl fn_0800e09e                       @ 0x0801306C
    .inst.n 0x1C76              @ adds r6, r6, #1                  ; 0x08013070
.L_08013072:
    movs r0, r6                          @ 0x08013072
    uxtb r0, r0                          @ 0x08013074
    cmp r0, #8                           @ 0x08013076
    blt.n .L_08013060                    @ 0x08013078
    movs r0, #0x20                       @ 0x0801307A
    str r0, [sp]                         @ 0x0801307C
    movw r2, #0x1388                     @ 0x0801307E
    movs r3, #0                          @ 0x08013082
    movs r1, #3                          @ 0x08013084
    ldr.w r0, .L_lit_08013898            @ 0x08013086 | .rodata -> ro_pad_led_lut (0x0801BADC)
    ldrb r6, [r4]                        @ 0x0801308A
    ldrb r0, [r0, r6]                    @ 0x0801308C
    bl fn_0800e05c                       @ 0x0801308E
    movs r0, #1                          @ 0x08013092
    strb r0, [r5, #2]                    @ 0x08013094
    b.n .L_08013340                      @ 0x08013096
.L_08013098:
    ldrb r0, [r5, #3]                    @ 0x08013098
    cmp r0, #0                           @ 0x0801309A
    bne.n .L_080130c8                    @ 0x0801309C
    movs r0, r7                          @ 0x0801309E
    uxth r0, r0                          @ 0x080130A0
    movw r1, #0x1f5                      @ 0x080130A2
    cmp r0, r1                           @ 0x080130A6
    blt.w .L_08013340                    @ 0x080130A8
    strh r7, [r5, #0x18]                 @ 0x080130AC
    movs r0, #1                          @ 0x080130AE
    strb r0, [r5, #3]                    @ 0x080130B0
    ldr.w r0, .L_lit_080138a0            @ 0x080130B2 | SRAM: Monotonic 50 kHz (20 us) tick counter incremented in SysTick_Handler (0x20003F20)
    ldrd r2, r3, [r0]                    @ 0x080130B6
    strd r2, r3, [r5, #8]                @ 0x080130BA
    ldrd r0, r1, [r0]                    @ 0x080130BE
    strd r0, r1, [r5, #0x10]             @ 0x080130C2
    b.n .L_08013340                      @ 0x080130C6
.L_080130c8:
    ldrh r0, [r5, #0x18]                 @ 0x080130C8
    movs r1, r7                          @ 0x080130CA
    uxth r1, r1                          @ 0x080130CC
    cmp r0, r1                           @ 0x080130CE
    bhs.n .L_080130d4                    @ 0x080130D0
    strh r7, [r5, #0x18]                 @ 0x080130D2
.L_080130d4:
    ldrd r2, r3, [r5, #8]                @ 0x080130D4
    ldr.w r6, .L_lit_080138a0            @ 0x080130D8 | SRAM: Monotonic 50 kHz (20 us) tick counter incremented in SysTick_Handler (0x20003F20)
    ldrd r0, r1, [r6]                    @ 0x080130DC
    subs r2, r0, r2                      @ 0x080130E0
    sbcs.w r3, r1, r3                    @ 0x080130E2
    movw r0, #0x3e9                      @ 0x080130E6
    movs r1, #0                          @ 0x080130EA
    cmp r3, r1                           @ 0x080130EC
    bhi.n .L_080130fe                    @ 0x080130EE
    blo.n .L_080130f6                    @ 0x080130F0
    cmp r2, r0                           @ 0x080130F2
    bhs.n .L_080130fe                    @ 0x080130F4
.L_080130f6:
    uxth r7, r7                          @ 0x080130F6
    cmp r7, #0xc8                        @ 0x080130F8
    bge.w .L_08013340                    @ 0x080130FA
.L_080130fe:
    movs r0, #1                          @ 0x080130FE
    strb r0, [r5, #2]                    @ 0x08013100
    movs r0, #0                          @ 0x08013102
    strb r0, [r5, #3]                    @ 0x08013104
    ldrh r1, [r5, #0x18]                 @ 0x08013106
    subs.w r1, r1, #0x1f4                @ 0x08013108
    movs r0, #0x7f                       @ 0x0801310C
    muls r1, r0, r1                      @ 0x0801310E
    movw r0, #0xd48                      @ 0x08013110
    sdiv r0, r1, r0                      @ 0x08013114
    movs r1, r0                          @ 0x08013118
    uxtb r1, r1                          @ 0x0801311A
    cmp r1, #0x80                        @ 0x0801311C
    bge.n .L_0801312a                    @ 0x0801311E
    ldr.w r1, .L_lit_08013864            @ 0x08013120 | SRAM: 1 when Full Level (pads velocity=127) is ON (0x20003FF9)
    ldrb r1, [r1]                        @ 0x08013124
    cmp r1, #1                           @ 0x08013126
    bne.n .L_0801312c                    @ 0x08013128
.L_0801312a:
    movs r0, #0x7f                       @ 0x0801312A
.L_0801312c:
    movs r1, r0                          @ 0x0801312C
    uxtb r1, r1                          @ 0x0801312E
    cmp r1, #0                           @ 0x08013130
    bne.n .L_08013136                    @ 0x08013132
    movs r0, #1                          @ 0x08013134
.L_08013136:
    ldr.w r1, .L_lit_080138a4            @ 0x08013136 | v00.31: RAM pad vel LUT (g_v31_pad_vel_lut)
    uxtb r0, r0                          @ 0x0801313A
    ldrb r7, [r1, r0]                    @ 0x0801313C
    ldrb r0, [r4]                        @ v00.31: enqueue pad hit to main loop & check suppress
    mov r1, r7
    bl mod_v31_on_pad_hit_isr
    cmp r0, #1
    beq.w .L_08013340
    ldr.w r8, .L_lit_0801387c            @ 0x0801313E | SRAM: Currently selected Favorite slot index (0..7) (0x20003FF6)
    ldrb.w r0, [r8]                      @ 0x08013142
    strb r0, [r5, #0x1a]                 @ 0x08013146
    ldr.w r0, .L_lit_08013880            @ 0x08013148 | SRAM: Note Repeat per-pad timing & retrigger state table (0x20003C68)
    ldrb.w r1, [r8]                      @ 0x0801314C
    lsls r1, r1, #5                      @ 0x08013150
    add r0, r1                           @ 0x08013152
    ldrb r1, [r4]                        @ 0x08013154
    add.w sb, r0, r1, lsl #2             @ 0x08013156
    movs r0, #1                          @ 0x0801315A
    strb.w r0, [sb, #2]                  @ 0x0801315C
    movs r1, #0x20                       @ 0x08013160
    ldr.w r0, .L_lit_08013898            @ 0x08013162 | .rodata -> ro_pad_led_lut (0x0801BADC)
    ldrb r2, [r4]                        @ 0x08013166
    ldrb r0, [r0, r2]                    @ 0x08013168
    bl led_set_brightness                @ 0x0801316A | Set LED brightness 0..32 (clamps backlit panel LEDs 2..
    movs r0, #0                          @ 0x0801316E
    strb.w r0, [r5, #0x29]               @ 0x08013170
    ldrd r0, r1, [r6]                    @ 0x08013174
    strd r0, r1, [r5, #0x20]             @ 0x08013178
    movs r0, #0                          @ 0x0801317C
    strb.w r0, [r5, #0x28]               @ 0x0801317E
    b.n .L_08013200                      @ v00.31: Note On & NR handled by mod_v31_tick -> v31_core
.L_08013200:
    movs r0, #0                          @ 0x08013200
    ldr.w r1, .L_lit_0801386c            @ 0x08013202 | SRAM: Note Repeat active pad bitmask / latched gate (0x20003FFB)
    strb r0, [r1]                        @ 0x08013206
    movs r0, #1                          @ 0x08013208
    strb.w r0, [sb, #2]                  @ 0x0801320A
    b.n .L_08013340                      @ 0x0801320E
.L_08013210:
    uxth r7, r7                          @ 0x08013210
    cmp r7, #0xc8                        @ 0x08013212
    bge.w .L_08013340                    @ 0x08013214
    ldrd r0, r1, [r5, #0x10]             @ 0x08013218
    ldr.w r2, .L_lit_080138a0            @ 0x0801321C | SRAM: Monotonic 50 kHz (20 us) tick counter incremented in SysTick_Handler (0x20003F20)
    ldrd r2, r3, [r2]                    @ 0x08013220
    subs r0, r2, r0                      @ 0x08013224
    sbcs.w r1, r3, r1                    @ 0x08013226
    movw r2, #0x3e9                      @ 0x0801322A
    movs r3, #0                          @ 0x0801322E
    cmp r1, r3                           @ 0x08013230
    blo.w .L_08013340                    @ 0x08013232
    bhi.n .L_0801323e                    @ 0x08013236
    cmp r0, r2                           @ 0x08013238
    blo.w .L_08013340                    @ 0x0801323A
.L_0801323e:
    movs r0, #0                          @ 0x0801323E
    strb r0, [r5, #2]                    @ 0x08013240
    ldr.w r0, .L_lit_0801388c            @ 0x08013242 | SRAM: 1 while FAVORITES button is held (select slot via Pad 1..8) (0x20003FB0)
    ldrb r0, [r0]                        @ 0x08013246
    cmp r0, #0                           @ 0x08013248
    bne.n .L_08013340                    @ 0x0801324A
    ldrb r0, [r4]                        @ v00.31: enqueue pad release to main loop & check suppress
    bl mod_v31_on_pad_rel_isr
    cmp r0, #1
    beq.w .L_08013340
    ldr.w r0, .L_lit_08013880            @ 0x0801324C | SRAM: Note Repeat per-pad timing & retrigger state table (0x20003C68)
    ldrb r1, [r5, #0x1a]                 @ 0x08013250
    lsls r1, r1, #5                      @ 0x08013252
    add r0, r1                           @ 0x08013254
    ldrb r1, [r4]                        @ 0x08013256
    add.w r6, r0, r1, lsl #2             @ 0x08013258
    movs r0, #0                          @ 0x0801325C
    strb r0, [r6, #2]                    @ 0x0801325E
    movs r1, #0                          @ 0x08013260
    ldr.w r0, .L_lit_08013898            @ 0x08013262 | .rodata -> ro_pad_led_lut (0x0801BADC)
    ldrb r2, [r4]                        @ 0x08013266
    ldrb r0, [r0, r2]                    @ 0x08013268
    bl led_set_brightness                @ 0x0801326A | Set LED brightness 0..32 (clamps backlit panel LEDs 2..
    ldrb.w r0, [r5, #0x29]               @ 0x0801326E
    cmp r0, #0                           @ 0x08013272
    beq.n .L_080132e4                    @ 0x08013274
    movs r0, #0                          @ 0x08013276
    strb.w r0, [r5, #0x29]               @ 0x08013278
    ldr.w r0, .L_lit_08013878            @ 0x0801327C | SRAM: Pad Aftertouch mode (0=Off, 1=PolyAT 0xA9, 2=ChAT 0xD9) (0x20003FF8)
    ldrb r1, [r0]                        @ 0x08013280
    cmp r1, #1                           @ 0x08013282
    bne.n .L_080132b0                    @ 0x08013284
    ldr.w r0, .L_lit_080138a8            @ 0x08013286 | SRAM: 1 when Internal Sounds speaker/SAM2635 output is ON (0x20004003)
    ldrb r0, [r0]                        @ 0x0801328A
    cmp r0, #0                           @ 0x0801328C
    bne.n .L_0801329e                    @ 0x0801328E
    movs r1, #0                          @ 0x08013290
    ldr.w r0, .L_lit_08013874            @ 0x08013292 | SRAM: Note Repeat pad retrigger state (0x20003FF7)
    ldrb r0, [r0]                        @ 0x08013296
    bl usb_midi_send_ch_at               @ 0x08013298 | Emit USB-MIDI Channel Aftertouch (CIN 0x0D)
    b.n .L_080132e4                      @ 0x0801329C
.L_0801329e:
    movs r1, #0                          @ 0x0801329E
    movs r0, #9                          @ 0x080132A0
    bl usb_midi_send_ch_at               @ 0x080132A2 | Emit USB-MIDI Channel Aftertouch (CIN 0x0D)
    movs r1, #0                          @ 0x080132A6
    movs r0, #9                          @ 0x080132A8
    bl sam_send_ch_at                    @ 0x080132AA | Emit 2-byte Channel Aftertouch to SAM2635 USART1
    b.n .L_080132e4                      @ 0x080132AE
.L_080132b0:
    ldrb r0, [r0]                        @ 0x080132B0
    cmp r0, #2                           @ 0x080132B2
    bne.n .L_080132e4                    @ 0x080132B4
    ldr.w r0, .L_lit_080138a8            @ 0x080132B6 | SRAM: 1 when Internal Sounds speaker/SAM2635 output is ON (0x20004003)
    ldrb r0, [r0]                        @ 0x080132BA
    cmp r0, #0                           @ 0x080132BC
    bne.n .L_080132d0                    @ 0x080132BE
    movs r2, #0                          @ 0x080132C0
    ldrb r1, [r6]                        @ 0x080132C2
    ldr.w r0, .L_lit_08013874            @ 0x080132C4 | SRAM: Note Repeat pad retrigger state (0x20003FF7)
    ldrb r0, [r0]                        @ 0x080132C8
    bl usb_midi_send_poly_at             @ 0x080132CA | Emit USB-MIDI Poly Aftertouch (CIN 0x0A)
    b.n .L_080132e4                      @ 0x080132CE
.L_080132d0:
    movs r2, #0                          @ 0x080132D0
    ldrb r1, [r6, #3]                    @ 0x080132D2
    movs r0, #9                          @ 0x080132D4
    bl usb_midi_send_poly_at             @ 0x080132D6 | Emit USB-MIDI Poly Aftertouch (CIN 0x0A)
    movs r2, #0                          @ 0x080132DA
    ldrb r1, [r6, #3]                    @ 0x080132DC
    movs r0, #9                          @ 0x080132DE
    bl sam_send_poly_at                  @ 0x080132E0 | Emit 3-byte Poly Aftertouch to SAM2635 USART1
.L_080132e4:
    b.n .L_08013340                      @ v00.31: Note Off handled by mod_v31_tick -> v31_core
.L_08013340:
    ldrb r0, [r4]                        @ 0x08013340
    .inst.n 0x1C40              @ adds r0, r0, #1                  ; 0x08013342
    strb r0, [r4]                        @ 0x08013344
    ldrb r0, [r4]                        @ 0x08013346
    cmp r0, #8                           @ 0x08013348
    blt.n .L_08013350                    @ 0x0801334A
    movs r0, #0                          @ 0x0801334C
    strb r0, [r4]                        @ 0x0801334E
.L_08013350:
    ldr.w r0, .L_lit_08013868            @ 0x08013350 | SRAM: 1 when Note Repeat is ON (0x20003FFA)
    ldrb r0, [r0]                        @ 0x08013354
    cmp r0, #0                           @ 0x08013356
    bne.w .L_080134f2                    @ 0x08013358
    ldr.w r4, .L_lit_08013878            @ 0x0801335C | SRAM: Pad Aftertouch mode (0=Off, 1=PolyAT 0xA9, 2=ChAT 0xD9) (0x20003FF8)
    ldrb r0, [r4]                        @ 0x08013360
    cmp r0, #0                           @ 0x08013362
    beq.w .L_080134f2                    @ 0x08013364
    ldr.w r0, .L_lit_080138ac            @ 0x08013368 | SRAM: Pad FSR 100 us scan cycle timestamp (0x20003F00)
    ldrd r2, r3, [r0]                    @ 0x0801336C
    ldr.w r8, .L_lit_080138a0            @ 0x08013370 | SRAM: Monotonic 50 kHz (20 us) tick counter incremented in SysTick_Handler (0x20003F20)
    ldrd r6, r7, [r8]                    @ 0x08013374
    subs r2, r6, r2                      @ 0x08013378
    sbcs.w r3, r7, r3                    @ 0x0801337A
    movw r6, #0x1f5                      @ 0x0801337E
    movs r7, #0                          @ 0x08013382
    cmp r3, r7                           @ 0x08013384
    blo.w .L_080134f2                    @ 0x08013386
    bhi.n .L_08013392                    @ 0x0801338A
    cmp r2, r6                           @ 0x0801338C
    blo.w .L_080134f2                    @ 0x0801338E
.L_08013392:
    ldrd r2, r3, [r8]                    @ 0x08013392
    strd r2, r3, [r0]                    @ 0x08013396
    movs r5, #0                          @ 0x0801339A
    b.n .L_080133fe                      @ 0x0801339C
.L_0801339e:
    mov r2, sb                           @ 0x0801339E
    uxtb r2, r2                          @ 0x080133A0
    ldrb r1, [r7, #3]                    @ 0x080133A2
    movs r0, #9                          @ 0x080133A4
    bl usb_midi_send_poly_at             @ 0x080133A6 | Emit USB-MIDI Poly Aftertouch (CIN 0x0A)
    mov r2, sb                           @ 0x080133AA
    uxtb r2, r2                          @ 0x080133AC
    ldrb r1, [r7, #3]                    @ 0x080133AE
    movs r0, #9                          @ 0x080133B0
    bl sam_send_poly_at                  @ 0x080133B2 | Emit 3-byte Poly Aftertouch to SAM2635 USART1
    b.n .L_080133f4                      @ 0x080133B6
.L_080133b8:
    ldrb r0, [r4]                        @ 0x080133B8
    cmp r0, #2                           @ 0x080133BA
    bne.n .L_080133f4                    @ 0x080133BC
    ldr.w r0, .L_lit_080138a8            @ 0x080133BE | SRAM: 1 when Internal Sounds speaker/SAM2635 output is ON (0x20004003)
    ldrb r0, [r0]                        @ 0x080133C2
    cmp r0, #0                           @ 0x080133C4
    bne.n .L_0801339e                    @ 0x080133C6
    ldr.w fp, .L_lit_08013874            @ 0x080133C8 | SRAM: Note Repeat pad retrigger state (0x20003FF7)
    mov r2, sb                           @ 0x080133CC
    uxtb r2, r2                          @ 0x080133CE
    ldrb r1, [r7]                        @ 0x080133D0
    ldrb.w r0, [fp]                      @ 0x080133D2
    bl usb_midi_send_poly_at             @ 0x080133D6 | Emit USB-MIDI Poly Aftertouch (CIN 0x0A)
    @ v00.31 (F-PAD): removed Controller-mode Pad AT OLED popup defer (fn_0800fd8c)
.L_080133f4:
    movs r0, #1                          @ 0x080133F4
    ldr.w r1, .L_lit_0801386c            @ 0x080133F6 | SRAM: Note Repeat active pad bitmask / latched gate (0x20003FFB)
    strb r0, [r1]                        @ 0x080133FA
.L_080133fc:
    .inst.n 0x1C6D              @ adds r5, r5, #1                  ; 0x080133FC
.L_080133fe:
    movs r0, r5                          @ 0x080133FE
    uxtb r0, r0                          @ 0x08013400
    cmp r0, #8                           @ 0x08013402
    bge.n .L_080134f2                    @ 0x08013404
    movs r1, r5                          @ 0x08013406
    uxtb r1, r1                          @ 0x08013408
    movs r0, #0x30                       @ 0x0801340A
    muls r1, r0, r1                      @ 0x0801340C
    add.w r6, sl, r1                     @ 0x0801340E
    ldr.w r0, .L_lit_08013880            @ 0x08013412 | SRAM: Note Repeat per-pad timing & retrigger state table (0x20003C68)
    ldrb r1, [r6, #0x1a]                 @ 0x08013416
    lsls r1, r1, #5                      @ 0x08013418
    add r0, r1                           @ 0x0801341A
    movs r1, r5                          @ 0x0801341C
    uxtb r1, r1                          @ 0x0801341E
    add.w r7, r0, r1, lsl #2             @ 0x08013420
    ldrb.w r0, [r6, #0x28]               @ 0x08013424
    cmp r0, #0                           @ 0x08013428
    bne.n .L_0801344e                    @ 0x0801342A
    ldrd r0, r1, [r6, #0x20]             @ 0x0801342C
    ldrd r2, r3, [r8]                    @ 0x08013430
    subs r2, r2, r0                      @ 0x08013434
    sbcs r3, r1                          @ 0x08013436
    movw r0, #0x30d5                     @ 0x08013438
    movs r1, #0                          @ 0x0801343C
    cmp r3, r1                           @ 0x0801343E
    blo.n .L_0801344e                    @ 0x08013440
    bhi.n .L_08013448                    @ 0x08013442
    cmp r2, r0                           @ 0x08013444
    blo.n .L_0801344e                    @ 0x08013446
.L_08013448:
    movs r0, #1                          @ 0x08013448
    strb.w r0, [r6, #0x28]               @ 0x0801344A
.L_0801344e:
    ldrb r0, [r7, #2]                    @ 0x0801344E
    cmp r0, #1                           @ 0x08013450
    bne.n .L_080133fc                    @ 0x08013452
    mov r0, r5                           @ v00.31: suppress Pad AT when NR/FL/FAV held or in DRUMS Chord Pads
    bl mod_v31_on_at_skip_pad
    cmp r0, #0
    bne.n .L_080133fc
    ldrh r0, [r6]                        @ 0x08013454
    movw r1, #0x1f5                      @ 0x08013456
    cmp r0, r1                           @ 0x0801345A
    blt.n .L_080133fc                    @ 0x0801345C
    ldrb.w r0, [r6, #0x28]               @ 0x0801345E
    cmp r0, #1                           @ 0x08013462
    bne.n .L_080133fc                    @ 0x08013464
    ldrh r1, [r6]                        @ 0x08013466
    subs.w r1, r1, #0x1f4                @ 0x08013468
    movs r0, #0x7f                       @ 0x0801346C
    muls r1, r0, r1                      @ 0x0801346E
    movw r0, #0xd48                      @ 0x08013470
    sdiv r0, r1, r0                      @ 0x08013474
    movs r1, r0                          @ 0x08013478
    uxtb r1, r1                          @ 0x0801347A
    cmp r1, #0x80                        @ 0x0801347C
    blt.n .L_08013482                    @ 0x0801347E
    movs r0, #0x7f                       @ 0x08013480
.L_08013482:
    movs r1, r0                          @ 0x08013482
    uxtb r1, r1                          @ 0x08013484
    cmp r1, #0                           @ 0x08013486
    bne.n .L_0801348c                    @ 0x08013488
    movs r0, #1                          @ 0x0801348A
.L_0801348c:
    ldr.w r1, .L_lit_080138a4            @ 0x0801348C | Inline RO data -> ro_pad_vel_lut (0x0801ACA4)
    uxtb r0, r0                          @ 0x08013490
    ldrb.w sb, [r1, r0]                  @ 0x08013492
    ldrb.w r0, [r6, #0x29]               @ 0x08013496
    mov r1, sb                           @ 0x0801349A
    uxtb r1, r1                          @ 0x0801349C
    cmp r0, r1                           @ 0x0801349E
    beq.n .L_080133fc                    @ 0x080134A0
    strb.w sb, [r6, #0x29]               @ 0x080134A2
    ldrb r0, [r4]                        @ 0x080134A6
    cmp r0, #1                           @ 0x080134A8
    bne.n .L_080133b8                    @ 0x080134AA
    ldr.w r0, .L_lit_080138a8            @ 0x080134AC | SRAM: 1 when Internal Sounds speaker/SAM2635 output is ON (0x20004003)
    ldrb r0, [r0]                        @ 0x080134B0
    cmp r0, #0                           @ 0x080134B2
    bne.n .L_080134de                    @ 0x080134B4
    ldr.w r4, .L_lit_08013874            @ 0x080134B6 | SRAM: Note Repeat pad retrigger state (0x20003FF7)
    mov r1, sb                           @ 0x080134BA
    uxtb r1, r1                          @ 0x080134BC
    ldrb r0, [r4]                        @ 0x080134BE
    bl usb_midi_send_ch_at               @ 0x080134C0 | Emit USB-MIDI Channel Aftertouch (CIN 0x0D)
    @ v00.31 (F-PAD): removed Controller-mode Pad AT OLED popup defer (fn_0800fd8c)
    b.n .L_080134f2                      @ 0x080134DC
.L_080134de:
    mov r1, sb                           @ 0x080134DE
    uxtb r1, r1                          @ 0x080134E0
    movs r0, #9                          @ 0x080134E2
    bl usb_midi_send_ch_at               @ 0x080134E4 | Emit USB-MIDI Channel Aftertouch (CIN 0x0D)
    mov r1, sb                           @ 0x080134E8
    uxtb r1, r1                          @ 0x080134EA
    movs r0, #9                          @ 0x080134EC
    bl sam_send_ch_at                    @ 0x080134EE | Emit 2-byte Channel Aftertouch to SAM2635 USART1
.L_080134f2:
    pop.w {r0, r4, r5, r6, r7, r8, sb, sl, fp, pc} @ 0x080134F2
@ fn_080134f6 (dead stock pad NR retrigger, replaced by mod_v31_on_nr_gate_isr) removed in v00.31
@ pad_emit_trigger_or_nr (dead PADS A/B stub, 0 callers) removed in v00.31 (D3)
@ [v31-audit] fn_080136bc: pad_rebuild_drum_note_map (62 B): loads active pad note map from ro_pad_curve_aux_lut (10x16 drum kit map).
.global fn_080136bc
.thumb_func
fn_080136bc:
    push {r4}                            @ 0x080136BC
    movs r0, #0                          @ 0x080136BE
    b.n .L_080136ee                      @ 0x080136C0
.L_080136c2:
    ldr.n r1, .L_lit_0801387c            @ 0x080136C2 | SRAM: Currently selected Favorite slot index (0..7) (0x20003FF6)
    ldr.n r2, .L_lit_08013880            @ 0x080136C4 | SRAM: Note Repeat per-pad timing & retrigger state table (0x20003C68)
    ldrb r3, [r1]                        @ 0x080136C6
    lsls r3, r3, #5                      @ 0x080136C8
    add r2, r3                           @ 0x080136CA
    movs r3, r0                          @ 0x080136CC
    uxtb r3, r3                          @ 0x080136CE
    add.w r2, r2, r3, lsl #2             @ 0x080136D0
    ldr.n r3, .L_lit_080138b0            @ 0x080136D4 | Inline RO data -> ro_pad_curve_aux_lut (0x0801AC04)
    ldr.n r4, .L_lit_080138b4            @ 0x080136D6 | SRAM: Live SAM2635 Drum kit index (0..9 -> LUT 0x0801B8FC) (0x20004006)
    ldrb r4, [r4]                        @ 0x080136D8
    lsls r4, r4, #4                      @ 0x080136DA
    add r3, r4                           @ 0x080136DC
    ldrb r1, [r1]                        @ 0x080136DE
    add.w r1, r3, r1, lsl #3             @ 0x080136E0
    movs r3, r0                          @ 0x080136E4
    uxtb r3, r3                          @ 0x080136E6
    ldrb r1, [r1, r3]                    @ 0x080136E8
    strb r1, [r2, #3]                    @ 0x080136EA
    .inst.n 0x1C40              @ adds r0, r0, #1                  ; 0x080136EC
.L_080136ee:
    movs r1, r0                          @ 0x080136EE
    uxtb r1, r1                          @ 0x080136F0
    cmp r1, #8                           @ 0x080136F2
    blt.n .L_080136c2                    @ 0x080136F4
    pop {r4}                             @ 0x080136F6
    bx lr                                @ 0x080136F8
@ [v31-audit] fn_080136fa: pad_load_preset_note_map (50 B): loads Controller-mode Pad Bank A/B notes/CCs/PCs from RAM_ACTIVE_PRESET.
.global fn_080136fa
.thumb_func
fn_080136fa:
    push {r4, lr}                        @ 0x080136FA
    movs r4, #0                          @ 0x080136FC
    b.n .L_08013722                      @ 0x080136FE
.L_08013700:
    movs r2, #0                          @ 0x08013700
    ldr.n r0, .L_lit_08013880            @ 0x08013702 | SRAM: Note Repeat per-pad timing & retrigger state table (0x20003C68)
    ldr.n r1, .L_lit_0801387c            @ 0x08013704 | SRAM: Currently selected Favorite slot index (0..7) (0x20003FF6)
    ldrb r1, [r1]                        @ 0x08013706
    lsls r1, r1, #5                      @ 0x08013708
    add r0, r1                           @ 0x0801370A
    movs r1, r4                          @ 0x0801370C
    uxtb r1, r1                          @ 0x0801370E
    add.w r0, r0, r1, lsl #2             @ 0x08013710
    ldrb r0, [r0, #3]                    @ 0x08013714
    movs r1, r0                          @ 0x08013716
    sxth r1, r1                          @ 0x08013718
    movs r0, #9                          @ 0x0801371A
    bl sam_send_note_off                 @ 0x0801371C | Emit NoteOff to SAM2635 USART1
    .inst.n 0x1C64              @ adds r4, r4, #1                  ; 0x08013720
.L_08013722:
    movs r0, r4                          @ 0x08013722
    uxtb r0, r0                          @ 0x08013724
    cmp r0, #8                           @ 0x08013726
    blt.n .L_08013700                    @ 0x08013728
    pop {r4, pc}                         @ 0x0801372A
@ [v31-audit] fn_0801372c: pad_toggle_full_level (38 B): toggles RAM_FULL_LEVEL_ACTIVE and FULL LEVEL LED 12.
.global fn_0801372c
.thumb_func
fn_0801372c:
    push {r7, lr}                        @ 0x0801372C
    ldr.n r1, .L_lit_08013864            @ 0x0801372E | SRAM: 1 when Full Level (pads velocity=127) is ON (0x20003FF9)
    ldrb r0, [r1]                        @ 0x08013730
    cmp r0, #0                           @ 0x08013732
    bne.n .L_08013744                    @ 0x08013734
    movs r0, #1                          @ 0x08013736
    strb r0, [r1]                        @ 0x08013738
    movs r1, #0x20                       @ 0x0801373A
    movs r0, #8                          @ 0x0801373C
    bl led_set_brightness                @ 0x0801373E | Set LED brightness 0..32 (clamps backlit panel LEDs 2..
    b.n .L_08013750                      @ 0x08013742
.L_08013744:
    movs r0, #0                          @ 0x08013744
    strb r0, [r1]                        @ 0x08013746
    movs r1, #0                          @ 0x08013748
    movs r0, #8                          @ 0x0801374A
    bl led_set_brightness                @ 0x0801374C | Set LED brightness 0..32 (clamps backlit panel LEDs 2..
.L_08013750:
    pop {r0, pc}                         @ 0x08013750
@ fn_08013752 (dead stock pad_toggle_note_repeat stub, 0 callers) removed in v00.31 (D3)
@ [v31-audit] fn_08013778: pad_all_notes_and_at_off (320 B): flushes sounding pad notes, clears pad LEDs, emits Poly/Ch AT = 0.
.global fn_08013778
.thumb_func
fn_08013778:
    push {r3, r4, r5, lr}                @ 0x08013778
    movs r4, #0                          @ 0x0801377A
    b.n .L_080137dc                      @ 0x0801377C
.L_0801377e:
    movs r2, #0                          @ 0x0801377E
    ldrb r0, [r5, #3]                    @ 0x08013780
    movs r1, r0                          @ 0x08013782
    sxth r1, r1                          @ 0x08013784
    movs r0, #9                          @ 0x08013786
    bl usb_midi_send_note_off            @ 0x08013788 | Emit USB-MIDI Note Off (CIN 0x08)
    movs r2, #0                          @ 0x0801378C
    ldrb r0, [r5, #3]                    @ 0x0801378E
    movs r1, r0                          @ 0x08013790
    sxth r1, r1                          @ 0x08013792
    movs r0, #9                          @ 0x08013794
    bl sam_send_note_off                 @ 0x08013796 | Emit NoteOff to SAM2635 USART1
    b.n .L_080137c8                      @ 0x0801379A
.L_0801379c:
    movs r2, #0                          @ 0x0801379C
    ldrb r1, [r5, #3]                    @ 0x0801379E
    movs r0, #9                          @ 0x080137A0
    bl usb_midi_send_poly_at             @ 0x080137A2 | Emit USB-MIDI Poly Aftertouch (CIN 0x0A)
    movs r2, #0                          @ 0x080137A6
    ldrb r1, [r5, #3]                    @ 0x080137A8
    movs r0, #9                          @ 0x080137AA
    bl sam_send_poly_at                  @ 0x080137AC | Emit 3-byte Poly Aftertouch to SAM2635 USART1
.L_080137b0:
    ldr.n r0, .L_lit_080138a8            @ 0x080137B0 | SRAM: 1 when Internal Sounds speaker/SAM2635 output is ON (0x20004003)
    ldrb r0, [r0]                        @ 0x080137B2
    cmp r0, #0                           @ 0x080137B4
    bne.n .L_0801377e                    @ 0x080137B6
    movs r2, #0                          @ 0x080137B8
    ldrb r0, [r5]                        @ 0x080137BA
    movs r1, r0                          @ 0x080137BC
    sxth r1, r1                          @ 0x080137BE
    ldr.n r0, .L_lit_08013874            @ 0x080137C0 | SRAM: Note Repeat pad retrigger state (0x20003FF7)
    ldrb r0, [r0]                        @ 0x080137C2
    bl usb_midi_send_note_off            @ 0x080137C4 | Emit USB-MIDI Note Off (CIN 0x08)
.L_080137c8:
    movs r1, #0                          @ 0x080137C8
    ldr.n r0, .L_lit_08013898            @ 0x080137CA | .rodata -> ro_pad_led_lut (0x0801BADC)
    movs r2, r4                          @ 0x080137CC
    uxtb r2, r2                          @ 0x080137CE
    ldrb r0, [r0, r2]                    @ 0x080137D0
    bl led_set_brightness                @ 0x080137D2 | Set LED brightness 0..32 (clamps backlit panel LEDs 2..
    movs r0, #0                          @ 0x080137D6
    strb r0, [r5, #2]                    @ 0x080137D8
    .inst.n 0x1C64              @ adds r4, r4, #1                  ; 0x080137DA
.L_080137dc:
    movs r0, r4                          @ 0x080137DC
    uxtb r0, r0                          @ 0x080137DE
    cmp r0, #8                           @ 0x080137E0
    bge.n .L_0801385e                    @ 0x080137E2
    ldr.n r1, .L_lit_08013860            @ 0x080137E4 | SRAM: 8 x 48 B Pad FSR FSM structs (state, peak, last_ms, note, aftertouch) (0x200031C0)
    movs r2, r4                          @ 0x080137E6
    uxtb r2, r2                          @ 0x080137E8
    movs r0, #0x30                       @ 0x080137EA
    muls r2, r0, r2                      @ 0x080137EC
    add r1, r2                           @ 0x080137EE
    ldr.n r0, .L_lit_08013880            @ 0x080137F0 | SRAM: Note Repeat per-pad timing & retrigger state table (0x20003C68)
    ldrb r2, [r1, #0x1a]                 @ 0x080137F2
    lsls r2, r2, #5                      @ 0x080137F4
    add r0, r2                           @ 0x080137F6
    movs r2, r4                          @ 0x080137F8
    uxtb r2, r2                          @ 0x080137FA
    add.w r5, r0, r2, lsl #2             @ 0x080137FC
    ldrb r0, [r5, #2]                    @ 0x08013800
    cmp r0, #1                           @ 0x08013802
    bne.n .L_080137c8                    @ 0x08013804
    ldrb.w r0, [r1, #0x29]               @ 0x08013806
    cmp r0, #0                           @ 0x0801380A
    beq.n .L_080137b0                    @ 0x0801380C
    movs r0, #0                          @ 0x0801380E
    strb.w r0, [r1, #0x29]               @ 0x08013810
    ldr.n r0, .L_lit_08013878            @ 0x08013814 | SRAM: Pad Aftertouch mode (0=Off, 1=PolyAT 0xA9, 2=ChAT 0xD9) (0x20003FF8)
    ldrb r1, [r0]                        @ 0x08013816
    cmp r1, #1                           @ 0x08013818
    bne.n .L_08013842                    @ 0x0801381A
    ldr.n r0, .L_lit_080138a8            @ 0x0801381C | SRAM: 1 when Internal Sounds speaker/SAM2635 output is ON (0x20004003)
    ldrb r0, [r0]                        @ 0x0801381E
    cmp r0, #0                           @ 0x08013820
    bne.n .L_08013830                    @ 0x08013822
    movs r1, #0                          @ 0x08013824
    ldr.n r0, .L_lit_08013874            @ 0x08013826 | SRAM: Note Repeat pad retrigger state (0x20003FF7)
    ldrb r0, [r0]                        @ 0x08013828
    bl usb_midi_send_ch_at               @ 0x0801382A | Emit USB-MIDI Channel Aftertouch (CIN 0x0D)
    b.n .L_080137b0                      @ 0x0801382E
.L_08013830:
    movs r1, #0                          @ 0x08013830
    movs r0, #9                          @ 0x08013832
    bl usb_midi_send_ch_at               @ 0x08013834 | Emit USB-MIDI Channel Aftertouch (CIN 0x0D)
    movs r1, #0                          @ 0x08013838
    movs r0, #9                          @ 0x0801383A
    bl sam_send_ch_at                    @ 0x0801383C | Emit 2-byte Channel Aftertouch to SAM2635 USART1
    b.n .L_080137b0                      @ 0x08013840
.L_08013842:
    ldrb r0, [r0]                        @ 0x08013842
    cmp r0, #2                           @ 0x08013844
    bne.n .L_080137b0                    @ 0x08013846
    ldr.n r0, .L_lit_080138a8            @ 0x08013848 | SRAM: 1 when Internal Sounds speaker/SAM2635 output is ON (0x20004003)
    ldrb r0, [r0]                        @ 0x0801384A
    cmp r0, #0                           @ 0x0801384C
    bne.n .L_0801379c                    @ 0x0801384E
    movs r2, #0                          @ 0x08013850
    ldrb r1, [r5]                        @ 0x08013852
    ldr.n r0, .L_lit_08013874            @ 0x08013854 | SRAM: Note Repeat pad retrigger state (0x20003FF7)
    ldrb r0, [r0]                        @ 0x08013856
    bl usb_midi_send_poly_at             @ 0x08013858 | Emit USB-MIDI Poly Aftertouch (CIN 0x0A)
    b.n .L_080137b0                      @ 0x0801385C
.L_0801385e:
    pop {r0, r4, r5, pc}                 @ 0x0801385E
    .p2alignw 2, 0x0000         @ align literal pool to 4 bytes
.L_lit_08013860:
    .word RAM_PAD_STATES            @ SRAM: 8 x 48 B Pad FSR FSM structs (state, peak, last_ms, note, aftertouch) (0x200031C0)
.L_lit_08013864:
    .word RAM_FULL_LEVEL_ACTIVE     @ SRAM: 1 when Full Level (pads velocity=127) is ON (0x20003FF9)
.L_lit_08013868:
    .word RAM_NOTE_REPEAT_ACTIVE    @ SRAM: 1 when Note Repeat is ON (0x20003FFA)
.L_lit_0801386c:
    .word RAM_PAD_NR_FLAG           @ SRAM: Note Repeat active pad bitmask / latched gate (0x20003FFB)
.L_lit_08013870:
    .word RAM_ACTIVE_PRESET         @ SRAM: Active 215-byte AD21 preset RAM mirror (+205=voice, +206=drum_kit) (0x20003740)
.L_lit_08013874:
    .word RAM_NR_RETRIG_STATE       @ SRAM: Note Repeat pad retrigger state (0x20003FF7)
.L_lit_08013878:
    .word RAM_PAD_AFTERTOUCH_MODE   @ SRAM: Pad Aftertouch mode (0=Off, 1=PolyAT 0xA9, 2=ChAT 0xD9) (0x20003FF8)
.L_lit_0801387c:
    .word RAM_FAV_ACTIVE_SLOT       @ SRAM: Currently selected Favorite slot index (0..7) (0x20003FF6)
.L_lit_08013880:
    .word RAM_NR_GATE_STATE         @ SRAM: Note Repeat per-pad timing & retrigger state table (0x20003C68)
.L_lit_08013884:
    .word RAM_PAD_SCAN_CUR_IDX      @ SRAM: Active Pad FSR scan index (0..7) in 100 us ISR (0x20003FFC)
.L_lit_08013888:
    .word ro_pad_adc_lut            @ .rodata -> ro_pad_adc_lut (0x0801BAD4)
.L_lit_0801388c:
    .word RAM_FAV_BTN_HELD          @ SRAM: 1 while FAVORITES button is held (select slot via Pad 1..8) (0x20003FB0)
.L_lit_08013890:
    .word RAM_PAD_BANK_BTN_HELD     @ SRAM: 1 while PAD BANK A/B is held (0x20003FB5)
.L_lit_08013894:
    .word RAM_PAD_BANK_CUR          @ SRAM: Active Pad Bank (0 = Bank A, 1 = Bank B) (0x20003FB6)
.L_lit_08013898:
    .word ro_pad_led_lut            @ .rodata -> ro_pad_led_lut (0x0801BADC)
.L_lit_0801389c:
    .word RAM_PRESET_DIRTY_OR_INIT  @ SRAM: Active preset modified / Favorites dirty flag (0x20003FFD)
.L_lit_080138a0:
    .word RAM_TICK_20US             @ SRAM: Monotonic 50 kHz (20 us) tick counter incremented in SysTick_Handler (0x20003F20)
.L_lit_080138a4:
    .word g_v31_pad_vel_lut         @ v00.31: RAM 128-byte Pad Velocity LUT (D-002)
.L_lit_080138a8:
    .word RAM_INTERNAL_SOUNDS_ON    @ SRAM: 1 when Internal Sounds speaker/SAM2635 output is ON (0x20004003)
.L_lit_080138ac:
    .word RAM_PAD_LAST_SCAN_TICK    @ SRAM: Pad FSR 100 us scan cycle timestamp (0x20003F00)
.L_lit_080138b0:
    .word ro_pad_curve_aux_lut      @ Inline RO data -> ro_pad_curve_aux_lut (0x0801AC04)
.L_lit_080138b4:
    .word RAM_LIVE_DRUM_KIT         @ SRAM: Live SAM2635 Drum kit index (0..9 -> LUT 0x0801B8FC) (0x20004006)
@ [v31-audit] fn_080138b8: CRITICAL nvm_last_page_boot_verify_and_sync (424 B): verifies/recovers Last Page (0x0801F800) <-> Backup Page (0x0801F000) and mirrors 2 KiB to RAM_FLASH_SECTOR_CACHE.
.global fn_080138b8
.thumb_func
fn_080138b8:
    push {r4, r5, r6, lr}                @ 0x080138B8
    ldr.w r0, .L_lit_0801432c            @ 0x080138BA | HW/Fixed: Trailer BCD major version byte (0x00) (0x0801FFF6)
    ldrb r0, [r0]                        @ 0x080138BE
    uxtb r0, r0                          @ 0x080138C0
    cmp r0, #0xff                        @ 0x080138C2
    beq.n .L_080138d2                    @ 0x080138C4
    ldr.w r0, .L_lit_08014330            @ 0x080138C6 | HW/Fixed: Trailer BCD minor version byte (0x23 in v00.23, 0x24 in v00.24) (0x0801FFF7)
    ldrb r0, [r0]                        @ 0x080138CA
    uxtb r0, r0                          @ 0x080138CC
    cmp r0, #0xff                        @ 0x080138CE
    bne.n .L_08013928                    @ 0x080138D0
.L_080138d2:
    bl FLASH_Unlock                      @ 0x080138D2 | Write FLASH_KEY1 / FLASH_KEY2 to HW_FLASH_UNLOCK
    movs r0, #0x34                       @ 0x080138D6
    bl fn_0801748a                       @ 0x080138D8
    ldr.w r4, .L_lit_08014334            @ 0x080138DC | HW/Fixed: 2 KiB Primary Factory Settings, Serials & Defaults (0x0801F800) (0x0801F800)
    b.n .L_080138f2                      @ 0x080138E0
.L_080138e2:
    movs r0, r4                          @ 0x080138E2
    bl FLASH_ErasePage                   @ 0x080138E4 | Erase 1 KiB Flash page (reads 32-bit SYSMEM_FLASH_SIZE 
    movs r0, #0x34                       @ 0x080138E8
    bl fn_0801748a                       @ 0x080138EA
    adds.w r4, r4, #0x400                @ 0x080138EE
.L_080138f2:
    ldr.w r0, .L_lit_08014338            @ 0x080138F2
    cmp r4, r0                           @ 0x080138F6
    blo.n .L_080138e2                    @ 0x080138F8
    ldr.w r4, .L_lit_0801433c            @ 0x080138FA | HW/Fixed: 2 KiB Settings/Calibration Backup page (0x0801F000..0x0801F7FF) (0x0801F000)
    ldr.w r5, .L_lit_08014334            @ 0x080138FE | HW/Fixed: 2 KiB Primary Factory Settings, Serials & Defaults (0x0801F800) (0x0801F800)
    movs r6, #0                          @ 0x08013902
    b.n .L_0801391c                      @ 0x08013904
.L_08013906:
    movs r0, r4                          @ 0x08013906
    adds r4, r0, #4                      @ 0x08013908
    ldr r1, [r0]                         @ 0x0801390A
    movs r0, r5                          @ 0x0801390C
    bl FLASH_ProgramWord                 @ 0x0801390E | Program 32-bit word to Flash
    .inst.n 0x1D2D              @ adds r5, r5, #4                  ; 0x08013912
    movs r0, #0x34                       @ 0x08013914
    bl fn_0801748a                       @ 0x08013916
    .inst.n 0x1C76              @ adds r6, r6, #1                  ; 0x0801391A
.L_0801391c:
    cmp.w r6, #0x200                     @ 0x0801391C
    blo.n .L_08013906                    @ 0x08013920
    bl fn_080171c2                       @ 0x08013922
    b.n .L_08013a44                      @ 0x08013926
.L_08013928:
    ldr.w r0, .L_lit_08014340            @ 0x08013928 | HW/Fixed: Backup page validity byte +6 (0x0801F006)
    ldrb r0, [r0]                        @ 0x0801392C
    uxtb r0, r0                          @ 0x0801392E
    cmp r0, #0xff                        @ 0x08013930
    beq.n .L_08013940                    @ 0x08013932
    ldr.w r0, .L_lit_08014344            @ 0x08013934 | HW/Fixed: Backup page validity byte +7 (0x0801F007)
    ldrb r0, [r0]                        @ 0x08013938
    uxtb r0, r0                          @ 0x0801393A
    cmp r0, #0xff                        @ 0x0801393C
    bne.n .L_08013996                    @ 0x0801393E
.L_08013940:
    bl FLASH_Unlock                      @ 0x08013940 | Write FLASH_KEY1 / FLASH_KEY2 to HW_FLASH_UNLOCK
    movs r0, #0x34                       @ 0x08013944
    bl fn_0801748a                       @ 0x08013946
    ldr.w r4, .L_lit_0801433c            @ 0x0801394A | HW/Fixed: 2 KiB Settings/Calibration Backup page (0x0801F000..0x0801F7FF) (0x0801F000)
    b.n .L_08013960                      @ 0x0801394E
.L_08013950:
    movs r0, r4                          @ 0x08013950
    bl FLASH_ErasePage                   @ 0x08013952 | Erase 1 KiB Flash page (reads 32-bit SYSMEM_FLASH_SIZE 
    movs r0, #0x34                       @ 0x08013956
    bl fn_0801748a                       @ 0x08013958
    adds.w r4, r4, #0x400                @ 0x0801395C
.L_08013960:
    ldr.w r0, .L_lit_08014334            @ 0x08013960 | HW/Fixed: 2 KiB Primary Factory Settings, Serials & Defaults (0x0801F800) (0x0801F800)
    cmp r4, r0                           @ 0x08013964
    blo.n .L_08013950                    @ 0x08013966
    ldr.w r4, .L_lit_08014334            @ 0x08013968 | HW/Fixed: 2 KiB Primary Factory Settings, Serials & Defaults (0x0801F800) (0x0801F800)
    ldr.w r5, .L_lit_0801433c            @ 0x0801396C | HW/Fixed: 2 KiB Settings/Calibration Backup page (0x0801F000..0x0801F7FF) (0x0801F000)
    movs r6, #0                          @ 0x08013970
    b.n .L_0801398a                      @ 0x08013972
.L_08013974:
    movs r0, r4                          @ 0x08013974
    adds r4, r0, #4                      @ 0x08013976
    ldr r1, [r0]                         @ 0x08013978
    movs r0, r5                          @ 0x0801397A
    bl FLASH_ProgramWord                 @ 0x0801397C | Program 32-bit word to Flash
    .inst.n 0x1D2D              @ adds r5, r5, #4                  ; 0x08013980
    movs r0, #0x34                       @ 0x08013982
    bl fn_0801748a                       @ 0x08013984
    .inst.n 0x1C76              @ adds r6, r6, #1                  ; 0x08013988
.L_0801398a:
    cmp.w r6, #0x200                     @ 0x0801398A
    blo.n .L_08013974                    @ 0x0801398E
    bl fn_080171c2                       @ 0x08013990
    b.n .L_08013a44                      @ 0x08013994
.L_08013996:
    ldr.w r0, .L_lit_08014348            @ 0x08013996 | HW/Fixed: Backup page layout marker (+0x7F5 == 0x10) (0x0801F7F5)
    ldrb r0, [r0]                        @ 0x0801399A
    ldr.w r1, .L_lit_0801434c            @ 0x0801399C | HW/Fixed: Trailer settings layout byte (0x10) (0x0801FFF5)
    ldrb r1, [r1]                        @ 0x080139A0
    uxtb r0, r0                          @ 0x080139A2
    uxtb r1, r1                          @ 0x080139A4
    cmp r0, r1                           @ 0x080139A6
    bhs.n .L_08013a44                    @ 0x080139A8
    bl FLASH_Unlock                      @ 0x080139AA | Write FLASH_KEY1 / FLASH_KEY2 to HW_FLASH_UNLOCK
    movs r0, #0x34                       @ 0x080139AE
    bl fn_0801748a                       @ 0x080139B0
    ldr.w r4, .L_lit_0801433c            @ 0x080139B4 | HW/Fixed: 2 KiB Settings/Calibration Backup page (0x0801F000..0x0801F7FF) (0x0801F000)
    b.n .L_080139ca                      @ 0x080139B8
.L_080139ba:
    movs r0, r4                          @ 0x080139BA
    bl FLASH_ErasePage                   @ 0x080139BC | Erase 1 KiB Flash page (reads 32-bit SYSMEM_FLASH_SIZE 
    movs r0, #0x34                       @ 0x080139C0
    bl fn_0801748a                       @ 0x080139C2
    adds.w r4, r4, #0x400                @ 0x080139C6
.L_080139ca:
    ldr.w r0, .L_lit_08014334            @ 0x080139CA | HW/Fixed: 2 KiB Primary Factory Settings, Serials & Defaults (0x0801F800) (0x0801F800)
    cmp r4, r0                           @ 0x080139CE
    blo.n .L_080139ba                    @ 0x080139D0
    ldr.w r4, .L_lit_08014334            @ 0x080139D2 | HW/Fixed: 2 KiB Primary Factory Settings, Serials & Defaults (0x0801F800) (0x0801F800)
    ldr.w r5, .L_lit_0801433c            @ 0x080139D6 | HW/Fixed: 2 KiB Settings/Calibration Backup page (0x0801F000..0x0801F7FF) (0x0801F000)
    movs r6, #0                          @ 0x080139DA
    b.n .L_080139f4                      @ 0x080139DC
.L_080139de:
    movs r0, r4                          @ 0x080139DE
    adds r4, r0, #4                      @ 0x080139E0
    ldr r1, [r0]                         @ 0x080139E2
    movs r0, r5                          @ 0x080139E4
    bl FLASH_ProgramWord                 @ 0x080139E6 | Program 32-bit word to Flash
    .inst.n 0x1D2D              @ adds r5, r5, #4                  ; 0x080139EA
    movs r0, #0x34                       @ 0x080139EC
    bl fn_0801748a                       @ 0x080139EE
    .inst.n 0x1C76              @ adds r6, r6, #1                  ; 0x080139F2
.L_080139f4:
    cmp.w r6, #0x200                     @ 0x080139F4
    blo.n .L_080139de                    @ 0x080139F8
    bl fn_080171c2                       @ 0x080139FA
    bl FLASH_Unlock                      @ 0x080139FE | Write FLASH_KEY1 / FLASH_KEY2 to HW_FLASH_UNLOCK
    movs r0, #0x34                       @ 0x08013A02
    bl fn_0801748a                       @ 0x08013A04
    movs r4, #0                          @ 0x08013A08
    b.n .L_08013a34                      @ 0x08013A0A
.L_08013a0c:
    movs r0, r4                          @ 0x08013A0C
    uxtb r0, r0                          @ 0x08013A0E
    mov.w r2, #0x400                     @ 0x08013A10
    ldr.w r1, .L_lit_08014350            @ 0x08013A14 | HW/Fixed: Favorites Flash page base (8 x 1 KiB pages, Slots 1..8) (0x0801D000)
    mla r0, r2, r0, r1                   @ 0x08013A18
    adds r0, r5, r0                      @ 0x08013A1C
    bl FLASH_ErasePage                   @ 0x08013A1E | Erase 1 KiB Flash page (reads 32-bit SYSMEM_FLASH_SIZE 
    movs r0, #0x34                       @ 0x08013A22
    bl fn_0801748a                       @ 0x08013A24
    adds.w r5, r5, #0x400                @ 0x08013A28
.L_08013a2c:
    cmp.w r5, #0x400                     @ 0x08013A2C
    blo.n .L_08013a0c                    @ 0x08013A30
    .inst.n 0x1C64              @ adds r4, r4, #1                  ; 0x08013A32
.L_08013a34:
    movs r0, r4                          @ 0x08013A34
    uxtb r0, r0                          @ 0x08013A36
    cmp r0, #8                           @ 0x08013A38
    bge.n .L_08013a40                    @ 0x08013A3A
    movs r5, #0                          @ 0x08013A3C
    b.n .L_08013a2c                      @ 0x08013A3E
.L_08013a40:
    bl fn_080171c2                       @ 0x08013A40
.L_08013a44:
    ldr.w r0, .L_lit_08014334            @ 0x08013A44 | HW/Fixed: 2 KiB Primary Factory Settings, Serials & Defaults (0x0801F800) (0x0801F800)
    movs r1, #0                          @ 0x08013A48
    b.n .L_08013a58                      @ 0x08013A4A
.L_08013a4c:
    ldrb r2, [r0]                        @ 0x08013A4C
    ldr.w r3, .L_lit_08014354            @ 0x08013A4E | SRAM: 2 KiB RAM mirror for Last Page (0x0801F800) serials/cal/factory presets (0x20000EC8)
    strb r2, [r3, r1]                    @ 0x08013A52
    .inst.n 0x1C40              @ adds r0, r0, #1                  ; 0x08013A54
    .inst.n 0x1C49              @ adds r1, r1, #1                  ; 0x08013A56
.L_08013a58:
    cmp.w r1, #0x800                     @ 0x08013A58
    blo.n .L_08013a4c                    @ 0x08013A5C
    pop {r4, r5, r6, pc}                 @ 0x08013A5E
@ fn_08013a60 (dead Factory Test helper) removed in v00.31
@ [v31-audit] fn_08013b10: nvm_write_serial_16b (30 B): sole caller SysEx 0x79; writes 16 B serial and commits Last Page via fn_08014058.
.global fn_08013b10
.thumb_func
fn_08013b10:
    push {r7, lr}                        @ 0x08013B10
    ldr.w r2, .L_lit_08014354            @ 0x08013B12 | SRAM: 2 KiB RAM mirror for Last Page (0x0801F800) serials/cal/factory presets (0x20000EC8)
    movs r1, #0                          @ 0x08013B16
    b.n .L_08013b24                      @ 0x08013B18
.L_08013b1a:
    ldrb r3, [r0]                        @ 0x08013B1A
    strb r3, [r2]                        @ 0x08013B1C
    .inst.n 0x1C40              @ adds r0, r0, #1                  ; 0x08013B1E
    .inst.n 0x1C52              @ adds r2, r2, #1                  ; 0x08013B20
    .inst.n 0x1C49              @ adds r1, r1, #1                  ; 0x08013B22
.L_08013b24:
    cmp r1, #0x10                        @ 0x08013B24
    blo.n .L_08013b1a                    @ 0x08013B26
    bl fn_08014058                       @ 0x08013B28
    pop {r0, pc}                         @ 0x08013B2C
@ [v31-audit] fn_08013b2e: nvm_read_serial_16b (28 B): sole caller SysEx Universal Device Inquiry; reads 16 B serial from RAM_FLASH_SECTOR_CACHE+0x10.
.global fn_08013b2e
.thumb_func
fn_08013b2e:
    ldr.w r2, .L_lit_08014354            @ 0x08013B2E | SRAM: 2 KiB RAM mirror for Last Page (0x0801F800) serials/cal/factory presets (0x20000EC8)
    movs r1, #0                          @ 0x08013B32
    b.n .L_08013b40                      @ 0x08013B34
.L_08013b36:
    ldrb r3, [r2]                        @ 0x08013B36
    strb r3, [r0]                        @ 0x08013B38
    .inst.n 0x1C52              @ adds r2, r2, #1                  ; 0x08013B3A
    .inst.n 0x1C40              @ adds r0, r0, #1                  ; 0x08013B3C
    .inst.n 0x1C49              @ adds r1, r1, #1                  ; 0x08013B3E
.L_08013b40:
    movs r3, r1                          @ 0x08013B40
    uxtb r3, r3                          @ 0x08013B42
    cmp r3, #0x10                        @ 0x08013B44
    blt.n .L_08013b36                    @ 0x08013B46
    bx lr                                @ 0x08013B48

@ ---- fav_load_slot (stock 0x08013B4A) ----
@ Wear-leveled read of 215-byte preset from Flash page 0x0801D000 + slot*0x400
.global fav_load_slot
.thumb_func
fav_load_slot:
    push.w {r3, r4, r5, r6, r7, r8, sb, sl, fp, lr} @ 0x08013B4A
    movs r6, r0                          @ 0x08013B4E
    movs r4, r1                          @ 0x08013B50
    movs r0, r6                          @ 0x08013B52
    uxtb r0, r0                          @ 0x08013B54
    cmp r0, #8                           @ 0x08013B56
    bge.w .L_08013cc8                    @ 0x08013B58
    ldr.w r5, .L_lit_08014358            @ 0x08013B5C | SRAM: Active preset modified / Favorites dirty flag (0x20003FFD)
    strb r6, [r5]                        @ 0x08013B60
    movs r0, r6                          @ 0x08013B62
    uxtb r0, r0                          @ 0x08013B64
    bl fn_08014214                       @ 0x08013B66
    movs r7, r0                          @ 0x08013B6A
    movs r0, r7                          @ 0x08013B6C
    movs.w r1, #-1                       @ 0x08013B6E
    sxtb r0, r0                          @ 0x08013B72
    cmp r0, r1                           @ 0x08013B74
    bne.n .L_08013c32                    @ 0x08013B76
    movs r7, #0                          @ 0x08013B78
    bl FLASH_Unlock                      @ 0x08013B7A | Write FLASH_KEY1 / FLASH_KEY2 to HW_FLASH_UNLOCK
    movs r0, #0x34                       @ 0x08013B7E
    bl fn_0801748a                       @ 0x08013B80
    movs.w r8, #0                        @ 0x08013B84
    b.n .L_08013bac                      @ 0x08013B88
.L_08013b8a:
    movs r0, r6                          @ 0x08013B8A
    uxtb r0, r0                          @ 0x08013B8C
    mov.w r2, #0x400                     @ 0x08013B8E
    ldr.w r1, .L_lit_08014350            @ 0x08013B92 | HW/Fixed: Favorites Flash page base (8 x 1 KiB pages, Slots 1..8) (0x0801D000)
    mla r0, r2, r0, r1                   @ 0x08013B96
    adds.w r0, r8, r0                    @ 0x08013B9A
    bl FLASH_ErasePage                   @ 0x08013B9E | Erase 1 KiB Flash page (reads 32-bit SYSMEM_FLASH_SIZE 
    movs r0, #0x34                       @ 0x08013BA2
    bl fn_0801748a                       @ 0x08013BA4
    adds.w r8, r8, #0x400                @ 0x08013BA8
.L_08013bac:
    cmp.w r8, #0x400                     @ 0x08013BAC
    blo.n .L_08013b8a                    @ 0x08013BB0
    bl fn_080171c2                       @ 0x08013BB2
    ldr.w r1, .L_lit_08014354            @ 0x08013BB6 | SRAM: 2 KiB RAM mirror for Last Page (0x0801F800) serials/cal/factory presets (0x20000EC8)
    movs r2, r6                          @ 0x08013BBA
    uxtb r2, r2                          @ 0x08013BBC
    movs r0, #0xd7                       @ 0x08013BBE
    muls r2, r0, r2                      @ 0x08013BC0
    add.w r0, r1, r2                     @ 0x08013BC2
    adds.w r8, r0, #0x49                 @ 0x08013BC6
    movs r1, r6                          @ 0x08013BCA
    uxtb r1, r1                          @ 0x08013BCC
    mov.w r2, #0x400                     @ 0x08013BCE
    ldr.w r0, .L_lit_08014350            @ 0x08013BD2 | HW/Fixed: Favorites Flash page base (8 x 1 KiB pages, Slots 1..8) (0x0801D000)
    mla r1, r2, r1, r0                   @ 0x08013BD6
    movs r0, r7                          @ 0x08013BDA
    sxtb r0, r0                          @ 0x08013BDC
    movs r2, #0xd8                       @ 0x08013BDE
    smlabb sb, r0, r2, r1                @ 0x08013BE0
    bl FLASH_Unlock                      @ 0x08013BE4 | Write FLASH_KEY1 / FLASH_KEY2 to HW_FLASH_UNLOCK
    movs.w sl, #0                        @ 0x08013BE8
    b.n .L_08013c26                      @ 0x08013BEC
.L_08013bee:
    ldrb.w r0, [r8]                      @ 0x08013BEE
    ldrb.w r1, [r8, #1]                  @ 0x08013BF2
    lsls r1, r1, #8                      @ 0x08013BF6
    uxtab fp, r1, r0                     @ 0x08013BF8
    ldrb.w r0, [r8, #2]                  @ 0x08013BFC
    adds.w fp, fp, r0, lsl #16           @ 0x08013C00
    ldrb.w r0, [r8, #3]                  @ 0x08013C04
    adds.w fp, fp, r0, lsl #24           @ 0x08013C08
    movs r0, #0x34                       @ 0x08013C0C
    bl fn_0801748a                       @ 0x08013C0E
    mov r1, fp                           @ 0x08013C12
    mov r0, sb                           @ 0x08013C14
    bl FLASH_ProgramWord                 @ 0x08013C16 | Program 32-bit word to Flash
    adds.w sb, sb, #4                    @ 0x08013C1A
    adds.w r8, r8, #4                    @ 0x08013C1E
    adds.w sl, sl, #4                    @ 0x08013C22
.L_08013c26:
    mov r0, sl                           @ 0x08013C26
    uxth r0, r0                          @ 0x08013C28
    cmp r0, #0xd7                        @ 0x08013C2A
    blo.n .L_08013bee                    @ 0x08013C2C
    bl fn_080171c2                       @ 0x08013C2E
.L_08013c32:
    uxtb r6, r6                          @ 0x08013C32
    mov.w r1, #0x400                     @ 0x08013C34
    ldr.w r0, .L_lit_08014350            @ 0x08013C38 | HW/Fixed: Favorites Flash page base (8 x 1 KiB pages, Slots 1..8) (0x0801D000)
    mla r6, r1, r6, r0                   @ 0x08013C3C
    sxtb r7, r7                          @ 0x08013C40
    movs r0, #0xd8                       @ 0x08013C42
    smlabb r0, r7, r0, r6                @ 0x08013C44
    ldr.w r6, .L_lit_0801435c            @ 0x08013C48 | SRAM: Active 215-byte AD21 preset RAM mirror (+205=voice, +206=drum_kit) (0x20003740)
    movs r1, r6                          @ 0x08013C4C
    movs r2, #0                          @ 0x08013C4E
    b.n .L_08013c5c                      @ 0x08013C50
.L_08013c52:
    ldrb r3, [r0]                        @ 0x08013C52
    strb r3, [r1]                        @ 0x08013C54
    .inst.n 0x1C40              @ adds r0, r0, #1                  ; 0x08013C56
    .inst.n 0x1C49              @ adds r1, r1, #1                  ; 0x08013C58
    .inst.n 0x1C52              @ adds r2, r2, #1                  ; 0x08013C5A
.L_08013c5c:
    movs r3, r2                          @ 0x08013C5C
    uxth r3, r3                          @ 0x08013C5E
    cmp r3, #0xd7                        @ 0x08013C60
    blo.n .L_08013c52                    @ 0x08013C62
    ldrb.w r1, [r6, #0xcd]               @ 0x08013C64
    movs r0, #0                          @ 0x08013C68
    bl sam_select_voice_or_kit           @ 0x08013C6A | Send Ch1 B0 00 00 C0 <pc> or Ch10 C9 <lut[kit]> (polls 
    ldrb.w r1, [r6, #0xce]               @ 0x08013C6E
    movs r0, #1                          @ 0x08013C72
    bl sam_select_voice_or_kit           @ 0x08013C74 | Send Ch1 B0 00 00 C0 <pc> or Ch10 C9 <lut[kit]> (polls 
    bl pad_load_preset_cfg               @ 0x08013C78 | Load Pad channel/notes/CCs/Aftertouch mode from RAM_ACT
    bl keybed_load_preset_params         @ 0x08013C7C | Load octave/transpose/velocity curve from active preset
    bl fn_0801482e                       @ 0x08013C80
    bl fn_0800fbe0                       @ 0x08013C84
    ldr.w r0, .L_lit_08014360            @ 0x08013C88 | SRAM: 1 when Internal Sounds speaker/SAM2635 output is ON (0x20004003)
    ldrb r0, [r0]                        @ 0x08013C8C
    cmp r0, #1                           @ 0x08013C8E
    bne.n .L_08013cbc                    @ 0x08013C90
    ldr.w r1, .L_lit_08014364            @ 0x08013C92 | SRAM: Live edit focus (0=Keys melodic voice, 1=Drums kit) (0x20004004)
    ldrb r0, [r1]                        @ 0x08013C96
    cmp r0, #0                           @ 0x08013C98
    bne.n .L_08013caa                    @ 0x08013C9A
    ldr.w r0, .L_lit_08014368            @ 0x08013C9C | SRAM: Live SAM2635 Keys GM voice index (0..127) (0x20004005)
    ldrb r1, [r0]                        @ 0x08013CA0
    movs r0, #0                          @ 0x08013CA2
    bl fn_08010c04                       @ 0x08013CA4
    b.n .L_08013cbc                      @ 0x08013CA8
.L_08013caa:
    ldrb r0, [r1]                        @ 0x08013CAA
    cmp r0, #1                           @ 0x08013CAC
    bne.n .L_08013cbc                    @ 0x08013CAE
    ldr.w r0, .L_lit_0801436c            @ 0x08013CB0 | SRAM: Live SAM2635 Drum kit index (0..9 -> LUT 0x0801B8FC) (0x20004006)
    ldrb r1, [r0]                        @ 0x08013CB4
    movs r0, #1                          @ 0x08013CB6
    bl fn_08010c04                       @ 0x08013CB8
.L_08013cbc:
    uxtb r4, r4                          @ 0x08013CBC
    cmp r4, #1                           @ 0x08013CBE
    bne.n .L_08013cc8                    @ 0x08013CC0
    ldrb r0, [r5]                        @ 0x08013CC2
    bl fn_08014272                       @ 0x08013CC4
.L_08013cc8:
    bl mod_v31_on_fav_loaded             @ v00.31: resync v31 focus/Arp/NR/LEDs after Favorite load
    pop.w {r0, r4, r5, r6, r7, r8, sb, sl, fp, pc} @ 0x08013CC8
@ [v31-audit] fn_08013ccc: sysex_preset_upload_apply (438 B): sole caller SysEx 0x64 (MPK Editor upload); writes 215 B preset to Fav slot or RAM and applies live params.
.global fn_08013ccc
.thumb_func
fn_08013ccc:
    push {r3, r4, r5, r6, r7, lr}        @ 0x08013CCC
    movs r2, r0                          @ 0x08013CCE
    uxtb r2, r2                          @ 0x08013CD0
    cmp r2, #9                           @ 0x08013CD2
    bge.w .L_08013e80                    @ 0x08013CD4
    movs r4, r1                          @ 0x08013CD8
    movs r1, r0                          @ 0x08013CDA
    uxtb r1, r1                          @ 0x08013CDC
    cmp r1, #0                           @ 0x08013CDE
    bne.n .L_08013d5c                    @ 0x08013CE0
    ldr.w r5, .L_lit_0801435c            @ 0x08013CE2 | SRAM: Active 215-byte AD21 preset RAM mirror (+205=voice, +206=drum_kit) (0x20003740)
    movs r1, r5                          @ 0x08013CE6
    movs r0, #0                          @ 0x08013CE8
    b.n .L_08013cf6                      @ 0x08013CEA
.L_08013cec:
    ldrb r2, [r4]                        @ 0x08013CEC
    strb r2, [r1]                        @ 0x08013CEE
    .inst.n 0x1C64              @ adds r4, r4, #1                  ; 0x08013CF0
    .inst.n 0x1C49              @ adds r1, r1, #1                  ; 0x08013CF2
    .inst.n 0x1C40              @ adds r0, r0, #1                  ; 0x08013CF4
.L_08013cf6:
    movs r2, r0                          @ 0x08013CF6
    uxtb r2, r2                          @ 0x08013CF8
    cmp r2, #0xd7                        @ 0x08013CFA
    blo.n .L_08013cec                    @ 0x08013CFC
    ldrb.w r1, [r5, #0xcd]               @ 0x08013CFE
    movs r0, #0                          @ 0x08013D02
    bl sam_select_voice_or_kit           @ 0x08013D04 | Send Ch1 B0 00 00 C0 <pc> or Ch10 C9 <lut[kit]> (polls 
    ldrb.w r1, [r5, #0xce]               @ 0x08013D08
    movs r0, #1                          @ 0x08013D0C
    bl sam_select_voice_or_kit           @ 0x08013D0E | Send Ch1 B0 00 00 C0 <pc> or Ch10 C9 <lut[kit]> (polls 
    bl pad_load_preset_cfg               @ 0x08013D12 | Load Pad channel/notes/CCs/Aftertouch mode from RAM_ACT
    bl keybed_load_preset_params         @ 0x08013D16 | Load octave/transpose/velocity curve from active preset
    bl fn_0801482e                       @ 0x08013D1A
    bl fn_0800fbe0                       @ 0x08013D1E
    ldr.w r0, .L_lit_08014360            @ 0x08013D22 | SRAM: 1 when Internal Sounds speaker/SAM2635 output is ON (0x20004003)
    ldrb r0, [r0]                        @ 0x08013D26
    cmp r0, #1                           @ 0x08013D28
    bne.w .L_08013e80                    @ 0x08013D2A
    ldr.w r1, .L_lit_08014364            @ 0x08013D2E | SRAM: Live edit focus (0=Keys melodic voice, 1=Drums kit) (0x20004004)
    ldrb r0, [r1]                        @ 0x08013D32
    cmp r0, #0                           @ 0x08013D34
    bne.n .L_08013d46                    @ 0x08013D36
    ldr.w r0, .L_lit_08014368            @ 0x08013D38 | SRAM: Live SAM2635 Keys GM voice index (0..127) (0x20004005)
    ldrb r1, [r0]                        @ 0x08013D3C
    movs r0, #0                          @ 0x08013D3E
    bl fn_08010c04                       @ 0x08013D40
    b.n .L_08013e80                      @ 0x08013D44
.L_08013d46:
    ldrb r0, [r1]                        @ 0x08013D46
    cmp r0, #1                           @ 0x08013D48
    bne.w .L_08013e80                    @ 0x08013D4A
    ldr.w r0, .L_lit_0801436c            @ 0x08013D4E | SRAM: Live SAM2635 Drum kit index (0..9 -> LUT 0x0801B8FC) (0x20004006)
    ldrb r1, [r0]                        @ 0x08013D52
    movs r0, #1                          @ 0x08013D54
    bl fn_08010c04                       @ 0x08013D56
    b.n .L_08013e80                      @ 0x08013D5A
.L_08013d5c:
    subs r5, r0, #1                      @ 0x08013D5C
    movs r0, r5                          @ 0x08013D5E
    uxtb r0, r0                          @ 0x08013D60
    bl fn_08014214                       @ 0x08013D62
    movs r1, r0                          @ 0x08013D66
    movs r0, r1                          @ 0x08013D68
    sxtb r0, r0                          @ 0x08013D6A
    cmn.w r0, #1                         @ 0x08013D6C
    beq.n .L_08013d7a                    @ 0x08013D70
    movs r0, r1                          @ 0x08013D72
    uxtb r0, r0                          @ 0x08013D74
    cmp r0, #8                           @ 0x08013D76
    bne.n .L_08013db6                    @ 0x08013D78
.L_08013d7a:
    bl FLASH_Unlock                      @ 0x08013D7A | Write FLASH_KEY1 / FLASH_KEY2 to HW_FLASH_UNLOCK
    movs r0, #0x34                       @ 0x08013D7E
    bl fn_0801748a                       @ 0x08013D80
    movs r6, #0                          @ 0x08013D84
    b.n .L_08013da8                      @ 0x08013D86
.L_08013d88:
    movs r0, r5                          @ 0x08013D88
    uxtb r0, r0                          @ 0x08013D8A
    mov.w r2, #0x400                     @ 0x08013D8C
    ldr.w r1, .L_lit_08014350            @ 0x08013D90 | HW/Fixed: Favorites Flash page base (8 x 1 KiB pages, Slots 1..8) (0x0801D000)
    mla r0, r2, r0, r1                   @ 0x08013D94
    adds r0, r6, r0                      @ 0x08013D98
    bl FLASH_ErasePage                   @ 0x08013D9A | Erase 1 KiB Flash page (reads 32-bit SYSMEM_FLASH_SIZE 
    movs r0, #0x34                       @ 0x08013D9E
    bl fn_0801748a                       @ 0x08013DA0
    adds.w r6, r6, #0x400                @ 0x08013DA4
.L_08013da8:
    cmp.w r6, #0x400                     @ 0x08013DA8
    blo.n .L_08013d88                    @ 0x08013DAC
    bl fn_080171c2                       @ 0x08013DAE
    movs r1, #0                          @ 0x08013DB2
    b.n .L_08013e2c                      @ 0x08013DB4
.L_08013db6:
    .inst.n 0x1C49              @ adds r1, r1, #1                  ; 0x08013DB6
    movs r0, #1                          @ 0x08013DB8
    ldr.w r6, .L_lit_08014350            @ 0x08013DBA | HW/Fixed: Favorites Flash page base (8 x 1 KiB pages, Slots 1..8) (0x0801D000)
    movs r2, r5                          @ 0x08013DBE
    uxtb r2, r2                          @ 0x08013DC0
    mov.w r3, #0x400                     @ 0x08013DC2
    mla r2, r3, r2, r6                   @ 0x08013DC6
    movs r3, r1                          @ 0x08013DCA
    sxtb r3, r3                          @ 0x08013DCC
    movs r7, #0xd8                       @ 0x08013DCE
    smlabb r2, r3, r7, r2                @ 0x08013DD0
    movs r3, #0                          @ 0x08013DD4
    b.n .L_08013dda                      @ 0x08013DD6
.L_08013dd8:
    .inst.n 0x1D1B              @ adds r3, r3, #4                  ; 0x08013DD8
.L_08013dda:
    movs r7, r3                          @ 0x08013DDA
    uxth r7, r7                          @ 0x08013DDC
    cmp r7, #0xd7                        @ 0x08013DDE
    bhs.n .L_08013df0                    @ 0x08013DE0
    movs r7, r2                          @ 0x08013DE2
    adds r2, r7, #4                      @ 0x08013DE4
    ldr r7, [r7]                         @ 0x08013DE6
    cmn.w r7, #1                         @ 0x08013DE8
    beq.n .L_08013dd8                    @ 0x08013DEC
    movs r0, #0                          @ 0x08013DEE
.L_08013df0:
    uxtb r0, r0                          @ 0x08013DF0
    cmp r0, #0                           @ 0x08013DF2
    bne.n .L_08013e2c                    @ 0x08013DF4
    bl FLASH_Unlock                      @ 0x08013DF6 | Write FLASH_KEY1 / FLASH_KEY2 to HW_FLASH_UNLOCK
    movs r0, #0x34                       @ 0x08013DFA
    bl fn_0801748a                       @ 0x08013DFC
    movs r7, #0                          @ 0x08013E00
    b.n .L_08013e20                      @ 0x08013E02
.L_08013e04:
    movs r0, r5                          @ 0x08013E04
    uxtb r0, r0                          @ 0x08013E06
    mov.w r1, #0x400                     @ 0x08013E08
    mla r0, r1, r0, r6                   @ 0x08013E0C
    adds r0, r7, r0                      @ 0x08013E10
    bl FLASH_ErasePage                   @ 0x08013E12 | Erase 1 KiB Flash page (reads 32-bit SYSMEM_FLASH_SIZE 
    movs r0, #0x34                       @ 0x08013E16
    bl fn_0801748a                       @ 0x08013E18
    adds.w r7, r7, #0x400                @ 0x08013E1C
.L_08013e20:
    cmp.w r7, #0x400                     @ 0x08013E20
    blo.n .L_08013e04                    @ 0x08013E24
    bl fn_080171c2                       @ 0x08013E26
    movs r1, #0                          @ 0x08013E2A
.L_08013e2c:
    uxtb r5, r5                          @ 0x08013E2C
    mov.w r2, #0x400                     @ 0x08013E2E
    ldr.w r0, .L_lit_08014350            @ 0x08013E32 | HW/Fixed: Favorites Flash page base (8 x 1 KiB pages, Slots 1..8) (0x0801D000)
    mla r5, r2, r5, r0                   @ 0x08013E36
    sxtb r1, r1                          @ 0x08013E3A
    movs r0, #0xd8                       @ 0x08013E3C
    smlabb r5, r1, r0, r5                @ 0x08013E3E
    bl FLASH_Unlock                      @ 0x08013E42 | Write FLASH_KEY1 / FLASH_KEY2 to HW_FLASH_UNLOCK
    movs r6, #0                          @ 0x08013E46
    b.n .L_08013e74                      @ 0x08013E48
.L_08013e4a:
    ldrb r0, [r4]                        @ 0x08013E4A
    ldrb r1, [r4, #1]                    @ 0x08013E4C
    lsls r1, r1, #8                      @ 0x08013E4E
    uxtab r7, r1, r0                     @ 0x08013E50
    ldrb r0, [r4, #2]                    @ 0x08013E54
    adds.w r7, r7, r0, lsl #16           @ 0x08013E56
    ldrb r0, [r4, #3]                    @ 0x08013E5A
    adds.w r7, r7, r0, lsl #24           @ 0x08013E5C
    movs r0, #0x34                       @ 0x08013E60
    bl fn_0801748a                       @ 0x08013E62
    movs r1, r7                          @ 0x08013E66
    movs r0, r5                          @ 0x08013E68
    bl FLASH_ProgramWord                 @ 0x08013E6A | Program 32-bit word to Flash
    .inst.n 0x1D2D              @ adds r5, r5, #4                  ; 0x08013E6E
    .inst.n 0x1D24              @ adds r4, r4, #4                  ; 0x08013E70
    .inst.n 0x1D36              @ adds r6, r6, #4                  ; 0x08013E72
.L_08013e74:
    movs r0, r6                          @ 0x08013E74
    uxth r0, r0                          @ 0x08013E76
    cmp r0, #0xd7                        @ 0x08013E78
    blo.n .L_08013e4a                    @ 0x08013E7A
    bl fn_080171c2                       @ 0x08013E7C
.L_08013e80:
    pop {r0, r4, r5, r6, r7, pc}         @ 0x08013E80
@ [v31-audit] fn_08013e82: fav_read_slot_raw (294 B): reads 215 B preset from wear-leveled Fav Flash page (called by BOTH SysEx 0x66 and front-panel fn_08013fa8!).
.global fn_08013e82
.thumb_func
fn_08013e82:
    push.w {r4, r5, r6, r7, r8, sb, sl, lr} @ 0x08013E82
    movs r4, r1                          @ 0x08013E86
    movs r1, r0                          @ 0x08013E88
    uxtb r1, r1                          @ 0x08013E8A
    cmp r1, #9                           @ 0x08013E8C
    bge.w .L_08013fa4                    @ 0x08013E8E
    movs r1, r0                          @ 0x08013E92
    uxtb r1, r1                          @ 0x08013E94
    cmp r1, #0                           @ 0x08013E96
    bne.n .L_08013eb4                    @ 0x08013E98
    ldr.w r1, .L_lit_0801435c            @ 0x08013E9A | SRAM: Active 215-byte AD21 preset RAM mirror (+205=voice, +206=drum_kit) (0x20003740)
    movs r0, #0                          @ 0x08013E9E
.L_08013ea0:
    movs r2, r0                          @ 0x08013EA0
    uxtb r2, r2                          @ 0x08013EA2
    cmp r2, #0xd7                        @ 0x08013EA4
    bhs.n .L_08013fa4                    @ 0x08013EA6
    ldrb r2, [r1]                        @ 0x08013EA8
    strb r2, [r4]                        @ 0x08013EAA
    .inst.n 0x1C49              @ adds r1, r1, #1                  ; 0x08013EAC
    .inst.n 0x1C64              @ adds r4, r4, #1                  ; 0x08013EAE
    .inst.n 0x1C40              @ adds r0, r0, #1                  ; 0x08013EB0
    b.n .L_08013ea0                      @ 0x08013EB2
.L_08013eb4:
    subs r5, r0, #1                      @ 0x08013EB4
    movs r0, r5                          @ 0x08013EB6
    uxtb r0, r0                          @ 0x08013EB8
    bl fn_08014214                       @ 0x08013EBA
    movs r6, r0                          @ 0x08013EBE
    movs r0, r6                          @ 0x08013EC0
    movs.w r1, #-1                       @ 0x08013EC2
    sxtb r0, r0                          @ 0x08013EC6
    cmp r0, r1                           @ 0x08013EC8
    bne.n .L_08013f78                    @ 0x08013ECA
    movs r6, #0                          @ 0x08013ECC
    bl FLASH_Unlock                      @ 0x08013ECE | Write FLASH_KEY1 / FLASH_KEY2 to HW_FLASH_UNLOCK
    movs r0, #0x34                       @ 0x08013ED2
    bl fn_0801748a                       @ 0x08013ED4
    movs r7, #0                          @ 0x08013ED8
    b.n .L_08013efc                      @ 0x08013EDA
.L_08013edc:
    movs r0, r5                          @ 0x08013EDC
    uxtb r0, r0                          @ 0x08013EDE
    mov.w r2, #0x400                     @ 0x08013EE0
    ldr.w r1, .L_lit_08014350            @ 0x08013EE4 | HW/Fixed: Favorites Flash page base (8 x 1 KiB pages, Slots 1..8) (0x0801D000)
    mla r0, r2, r0, r1                   @ 0x08013EE8
    adds r0, r7, r0                      @ 0x08013EEC
    bl FLASH_ErasePage                   @ 0x08013EEE | Erase 1 KiB Flash page (reads 32-bit SYSMEM_FLASH_SIZE 
    movs r0, #0x34                       @ 0x08013EF2
    bl fn_0801748a                       @ 0x08013EF4
    adds.w r7, r7, #0x400                @ 0x08013EF8
.L_08013efc:
    cmp.w r7, #0x400                     @ 0x08013EFC
    blo.n .L_08013edc                    @ 0x08013F00
    bl fn_080171c2                       @ 0x08013F02
    ldr.w r1, .L_lit_08014354            @ 0x08013F06 | SRAM: 2 KiB RAM mirror for Last Page (0x0801F800) serials/cal/factory presets (0x20000EC8)
    movs r2, r5                          @ 0x08013F0A
    uxtb r2, r2                          @ 0x08013F0C
    movs r0, #0xd7                       @ 0x08013F0E
    muls r2, r0, r2                      @ 0x08013F10
    add.w r0, r1, r2                     @ 0x08013F12
    adds.w r7, r0, #0x49                 @ 0x08013F16
    movs r1, r5                          @ 0x08013F1A
    uxtb r1, r1                          @ 0x08013F1C
    mov.w r2, #0x400                     @ 0x08013F1E
    ldr.w r0, .L_lit_08014350            @ 0x08013F22 | HW/Fixed: Favorites Flash page base (8 x 1 KiB pages, Slots 1..8) (0x0801D000)
    mla r1, r2, r1, r0                   @ 0x08013F26
    movs r0, r6                          @ 0x08013F2A
    sxtb r0, r0                          @ 0x08013F2C
    movs r2, #0xd8                       @ 0x08013F2E
    smlabb r8, r0, r2, r1                @ 0x08013F30
    bl FLASH_Unlock                      @ 0x08013F34 | Write FLASH_KEY1 / FLASH_KEY2 to HW_FLASH_UNLOCK
    movs.w sb, #0                        @ 0x08013F38
    b.n .L_08013f6c                      @ 0x08013F3C
.L_08013f3e:
    ldrb r0, [r7]                        @ 0x08013F3E
    ldrb r1, [r7, #1]                    @ 0x08013F40
    lsls r1, r1, #8                      @ 0x08013F42
    uxtab sl, r1, r0                     @ 0x08013F44
    ldrb r0, [r7, #2]                    @ 0x08013F48
    adds.w sl, sl, r0, lsl #16           @ 0x08013F4A
    ldrb r0, [r7, #3]                    @ 0x08013F4E
    adds.w sl, sl, r0, lsl #24           @ 0x08013F50
    movs r0, #0x34                       @ 0x08013F54
    bl fn_0801748a                       @ 0x08013F56
    mov r1, sl                           @ 0x08013F5A
    mov r0, r8                           @ 0x08013F5C
    bl FLASH_ProgramWord                 @ 0x08013F5E | Program 32-bit word to Flash
    adds.w r8, r8, #4                    @ 0x08013F62
    .inst.n 0x1D3F              @ adds r7, r7, #4                  ; 0x08013F66
    adds.w sb, sb, #4                    @ 0x08013F68
.L_08013f6c:
    mov r0, sb                           @ 0x08013F6C
    uxth r0, r0                          @ 0x08013F6E
    cmp r0, #0xd7                        @ 0x08013F70
    blo.n .L_08013f3e                    @ 0x08013F72
    bl fn_080171c2                       @ 0x08013F74
.L_08013f78:
    uxtb r5, r5                          @ 0x08013F78
    mov.w r1, #0x400                     @ 0x08013F7A
    ldr.w r0, .L_lit_08014350            @ 0x08013F7E | HW/Fixed: Favorites Flash page base (8 x 1 KiB pages, Slots 1..8) (0x0801D000)
    mla r5, r1, r5, r0                   @ 0x08013F82
    sxtb r6, r6                          @ 0x08013F86
    movs r0, #0xd8                       @ 0x08013F88
    smlabb r0, r6, r0, r5                @ 0x08013F8A
    movs r1, #0                          @ 0x08013F8E
    b.n .L_08013f9c                      @ 0x08013F90
.L_08013f92:
    ldrb r2, [r0]                        @ 0x08013F92
    strb r2, [r4]                        @ 0x08013F94
    .inst.n 0x1C40              @ adds r0, r0, #1                  ; 0x08013F96
    .inst.n 0x1C64              @ adds r4, r4, #1                  ; 0x08013F98
    .inst.n 0x1C49              @ adds r1, r1, #1                  ; 0x08013F9A
.L_08013f9c:
    movs r2, r1                          @ 0x08013F9C
    uxth r2, r2                          @ 0x08013F9E
    cmp r2, #0xd7                        @ 0x08013FA0
    blo.n .L_08013f92                    @ 0x08013FA2
.L_08013fa4:
    pop.w {r4, r5, r6, r7, r8, sb, sl, pc} @ 0x08013FA4
@ [v31-audit] fn_08013fa8: fav_save_current_to_slot (176 B): front-panel Save-To-Favorite (FAV + INT SOUNDS + Pad 1..8).
.global fn_08013fa8
.thumb_func
fn_08013fa8:
    push {r4, lr}                        @ 0x08013FA8
    sub sp, #0xd8                        @ 0x08013FAA
    movs r4, r0                          @ 0x08013FAC
    movs r0, r4                          @ 0x08013FAE
    uxtb r0, r0                          @ 0x08013FB0
    cmp r0, #8                           @ 0x08013FB2
    bge.n .L_08014054                    @ 0x08013FB4
    mov r1, sp                           @ 0x08013FB6
    adds r0, r4, #1                      @ 0x08013FB8
    uxtb r0, r0                          @ 0x08013FBA
    bl fn_08013e82                       @ 0x08013FBC
    ldr.w r0, .L_lit_08014370            @ 0x08013FC0 | SRAM: Transpose setting / oct blink step (0x20003FD1)
    ldrb r0, [r0]                        @ 0x08013FC4
    strb.w r0, [sp, #0x13]               @ 0x08013FC6
    ldr.w r0, .L_lit_08014374            @ 0x08013FCA | SRAM: Live Arp/NR parameters mirror (div @+2, mode @+3, oct @+4, swing @+5, latch @+6, clk @+7) (0x20003DD8)
    ldrb r1, [r0]                        @ 0x08013FCE
    strb.w r1, [sp, #0x15]               @ 0x08013FD0
    ldrb r1, [r0, #3]                    @ 0x08013FD4
    strb.w r1, [sp, #0x16]               @ 0x08013FD6
    ldrb r1, [r0, #2]                    @ 0x08013FDA
    strb.w r1, [sp, #0x17]               @ 0x08013FDC
    ldrb r1, [r0, #7]                    @ 0x08013FE0
    cmp r1, #1                           @ 0x08013FE2
    bne.n .L_08013fea                    @ 0x08013FE4
    movs r1, #1                          @ 0x08013FE6
    b.n .L_08013fec                      @ 0x08013FE8
.L_08013fea:
    movs r1, #0                          @ 0x08013FEA
.L_08013fec:
    strb.w r1, [sp, #0x18]               @ 0x08013FEC
    ldrb r1, [r0, #6]                    @ 0x08013FF0
    strb.w r1, [sp, #0x19]               @ 0x08013FF2
    ldrb r1, [r0, #5]                    @ 0x08013FF6
    strb.w r1, [sp, #0x1a]               @ 0x08013FF8
    ldrb r0, [r0, #4]                    @ 0x08013FFC
    strb.w r0, [sp, #0x1e]               @ 0x08013FFE
    ldr.w r0, .L_lit_08014368            @ 0x08014002 | SRAM: Live SAM2635 Keys GM voice index (0..127) (0x20004005)
    ldrb r0, [r0]                        @ 0x08014006
    strb.w r0, [sp, #0xcd]               @ 0x08014008
    ldr.w r0, .L_lit_0801436c            @ 0x0801400C | SRAM: Live SAM2635 Drum kit index (0..9 -> LUT 0x0801B8FC) (0x20004006)
    ldrb r0, [r0]                        @ 0x08014010
    strb.w r0, [sp, #0xce]               @ 0x08014012
    ldr.w r0, .L_lit_08014378            @ 0x08014016 | SRAM: Knobs Bank A/B + Live SAM FX values & soft-takeover states (64 B) (0x20003C28)
    ldrh r1, [r0, #0x22]                 @ 0x0801401A
    strb.w r1, [sp, #0xcf]               @ 0x0801401C
    ldrh r1, [r0, #0x26]                 @ 0x08014020
    strb.w r1, [sp, #0xd0]               @ 0x08014022
    ldrh r1, [r0, #0x2a]                 @ 0x08014026
    strb.w r1, [sp, #0xd1]               @ 0x08014028
    ldrh r1, [r0, #0x2e]                 @ 0x0801402C
    strb.w r1, [sp, #0xd2]               @ 0x0801402E
    ldrh r1, [r0, #0x32]                 @ 0x08014032
    strb.w r1, [sp, #0xd3]               @ 0x08014034
    ldrh r1, [r0, #0x36]                 @ 0x08014038
    strb.w r1, [sp, #0xd4]               @ 0x0801403A
    ldrh r1, [r0, #0x3a]                 @ 0x0801403E
    strb.w r1, [sp, #0xd5]               @ 0x08014040
    ldrh r0, [r0, #0x3e]                 @ 0x08014044
    strb.w r0, [sp, #0xd6]               @ 0x08014046
    mov r1, sp                           @ 0x0801404A
    movs r0, r4                          @ 0x0801404C
    uxtb r0, r0                          @ 0x0801404E
    bl fav_save_slot                     @ 0x08014050 | Wear-leveled write/erase of 215-byte preset to Flash Fa
.L_08014054:
    add sp, #0xd8                        @ 0x08014054
    pop {r4, pc}                         @ 0x08014056
@ [v31-audit] fn_08014058: nvm_commit_last_and_backup_page (152 B): erases & programs Backup (0x0801F000) and Last Page (0x0801F800) from RAM_FLASH_SECTOR_CACHE.
.global fn_08014058
.thumb_func
fn_08014058:
    push.w {r4, r5, r6, r7, r8, lr}      @ 0x08014058
    bl FLASH_Unlock                      @ 0x0801405C | Write FLASH_KEY1 / FLASH_KEY2 to HW_FLASH_UNLOCK
    movs r0, #0x34                       @ 0x08014060
    bl fn_0801748a                       @ 0x08014062
    ldr.n r5, .L_lit_08014334            @ 0x08014066 | HW/Fixed: 2 KiB Primary Factory Settings, Serials & Defaults (0x0801F800) (0x0801F800)
    movs r4, r5                          @ 0x08014068
    b.n .L_0801407c                      @ 0x0801406A
.L_0801406c:
    movs r0, r4                          @ 0x0801406C
    bl FLASH_ErasePage                   @ 0x0801406E | Erase 1 KiB Flash page (reads 32-bit SYSMEM_FLASH_SIZE 
    movs r0, #0x34                       @ 0x08014072
    bl fn_0801748a                       @ 0x08014074
    adds.w r4, r4, #0x400                @ 0x08014078
.L_0801407c:
    ldr.n r0, .L_lit_08014338            @ 0x0801407C
    cmp r4, r0                           @ 0x0801407E
    blo.n .L_0801406c                    @ 0x08014080
    ldr.n r4, .L_lit_08014354            @ 0x08014082 | SRAM: 2 KiB RAM mirror for Last Page (0x0801F800) serials/cal/factory presets (0x20000EC8)
    movs r7, r4                          @ 0x08014084
    ldr.w r8, .L_lit_08014334            @ 0x08014086 | HW/Fixed: 2 KiB Primary Factory Settings, Serials & Defaults (0x0801F800) (0x0801F800)
    movs r6, #0                          @ 0x0801408A
    b.n .L_080140a0                      @ 0x0801408C
.L_0801408e:
    movs r0, r7                          @ 0x0801408E
    adds r7, r0, #4                      @ 0x08014090
    ldr r1, [r0]                         @ 0x08014092
    mov r0, r8                           @ 0x08014094
    bl FLASH_ProgramWord                 @ 0x08014096 | Program 32-bit word to Flash
    adds.w r8, r8, #4                    @ 0x0801409A
    .inst.n 0x1C76              @ adds r6, r6, #1                  ; 0x0801409E
.L_080140a0:
    cmp.w r6, #0x200                     @ 0x080140A0
    blo.n .L_0801408e                    @ 0x080140A4
    bl fn_080171c2                       @ 0x080140A6
    bl FLASH_Unlock                      @ 0x080140AA | Write FLASH_KEY1 / FLASH_KEY2 to HW_FLASH_UNLOCK
    movs r0, #0x34                       @ 0x080140AE
    bl fn_0801748a                       @ 0x080140B0
    ldr.n r6, .L_lit_0801433c            @ 0x080140B4 | HW/Fixed: 2 KiB Settings/Calibration Backup page (0x0801F000..0x0801F7FF) (0x0801F000)
    b.n .L_080140c8                      @ 0x080140B6
.L_080140b8:
    movs r0, r6                          @ 0x080140B8
    bl FLASH_ErasePage                   @ 0x080140BA | Erase 1 KiB Flash page (reads 32-bit SYSMEM_FLASH_SIZE 
    movs r0, #0x34                       @ 0x080140BE
    bl fn_0801748a                       @ 0x080140C0
    adds.w r6, r6, #0x400                @ 0x080140C4
.L_080140c8:
    cmp r6, r5                           @ 0x080140C8
    blo.n .L_080140b8                    @ 0x080140CA
    ldr.n r6, .L_lit_0801433c            @ 0x080140CC | HW/Fixed: 2 KiB Settings/Calibration Backup page (0x0801F000..0x0801F7FF) (0x0801F000)
    movs r5, #0                          @ 0x080140CE
    b.n .L_080140e2                      @ 0x080140D0
.L_080140d2:
    movs r0, r4                          @ 0x080140D2
    adds r4, r0, #4                      @ 0x080140D4
    ldr r1, [r0]                         @ 0x080140D6
    movs r0, r6                          @ 0x080140D8
    bl FLASH_ProgramWord                 @ 0x080140DA | Program 32-bit word to Flash
    .inst.n 0x1D36              @ adds r6, r6, #4                  ; 0x080140DE
    .inst.n 0x1C6D              @ adds r5, r5, #1                  ; 0x080140E0
.L_080140e2:
    cmp.w r5, #0x200                     @ 0x080140E2
    blo.n .L_080140d2                    @ 0x080140E6
    bl fn_080171c2                       @ 0x080140E8
    pop.w {r4, r5, r6, r7, r8, pc}       @ 0x080140EC

@ ---- fav_save_slot (stock 0x080140F0) ----
@ Wear-leveled write/erase of 215-byte preset to Flash Favorites slot
.global fav_save_slot
.thumb_func
fav_save_slot:
    push {r3, r4, r5, r6, r7, lr}        @ 0x080140F0
    movs r5, r0                          @ 0x080140F2
    movs r4, r1                          @ 0x080140F4
    movs r0, r5                          @ 0x080140F6
    uxtb r0, r0                          @ 0x080140F8
    bl fn_08014214                       @ 0x080140FA
    movs r1, r0                          @ 0x080140FE
    movs r0, r1                          @ 0x08014100
    sxtb r0, r0                          @ 0x08014102
    cmn.w r0, #1                         @ 0x08014104
    beq.n .L_08014112                    @ 0x08014108
    movs r0, r1                          @ 0x0801410A
    uxtb r0, r0                          @ 0x0801410C
    cmp r0, #8                           @ 0x0801410E
    bne.n .L_0801414c                    @ 0x08014110
.L_08014112:
    bl FLASH_Unlock                      @ 0x08014112 | Write FLASH_KEY1 / FLASH_KEY2 to HW_FLASH_UNLOCK
    movs r0, #0x34                       @ 0x08014116
    bl fn_0801748a                       @ 0x08014118
    movs r6, #0                          @ 0x0801411C
    b.n .L_0801413e                      @ 0x0801411E
.L_08014120:
    movs r0, r5                          @ 0x08014120
    uxtb r0, r0                          @ 0x08014122
    mov.w r2, #0x400                     @ 0x08014124
    ldr.n r1, .L_lit_08014350            @ 0x08014128 | HW/Fixed: Favorites Flash page base (8 x 1 KiB pages, Slots 1..8) (0x0801D000)
    mla r0, r2, r0, r1                   @ 0x0801412A
    adds r0, r6, r0                      @ 0x0801412E
    bl FLASH_ErasePage                   @ 0x08014130 | Erase 1 KiB Flash page (reads 32-bit SYSMEM_FLASH_SIZE 
    movs r0, #0x34                       @ 0x08014134
    bl fn_0801748a                       @ 0x08014136
    adds.w r6, r6, #0x400                @ 0x0801413A
.L_0801413e:
    cmp.w r6, #0x400                     @ 0x0801413E
    blo.n .L_08014120                    @ 0x08014142
    bl fn_080171c2                       @ 0x08014144
    movs r1, #0                          @ 0x08014148
    b.n .L_080141c0                      @ 0x0801414A
.L_0801414c:
    .inst.n 0x1C49              @ adds r1, r1, #1                  ; 0x0801414C
    movs r0, #1                          @ 0x0801414E
    ldr.n r6, .L_lit_08014350            @ 0x08014150 | HW/Fixed: Favorites Flash page base (8 x 1 KiB pages, Slots 1..8) (0x0801D000)
    movs r2, r5                          @ 0x08014152
    uxtb r2, r2                          @ 0x08014154
    mov.w r3, #0x400                     @ 0x08014156
    mla r2, r3, r2, r6                   @ 0x0801415A
    movs r3, r1                          @ 0x0801415E
    sxtb r3, r3                          @ 0x08014160
    movs r7, #0xd8                       @ 0x08014162
    smlabb r2, r3, r7, r2                @ 0x08014164
    movs r3, #0                          @ 0x08014168
    b.n .L_0801416e                      @ 0x0801416A
.L_0801416c:
    .inst.n 0x1D1B              @ adds r3, r3, #4                  ; 0x0801416C
.L_0801416e:
    movs r7, r3                          @ 0x0801416E
    uxth r7, r7                          @ 0x08014170
    cmp r7, #0xd7                        @ 0x08014172
    bhs.n .L_08014184                    @ 0x08014174
    movs r7, r2                          @ 0x08014176
    adds r2, r7, #4                      @ 0x08014178
    ldr r7, [r7]                         @ 0x0801417A
    cmn.w r7, #1                         @ 0x0801417C
    beq.n .L_0801416c                    @ 0x08014180
    movs r0, #0                          @ 0x08014182
.L_08014184:
    uxtb r0, r0                          @ 0x08014184
    cmp r0, #0                           @ 0x08014186
    bne.n .L_080141c0                    @ 0x08014188
    bl FLASH_Unlock                      @ 0x0801418A | Write FLASH_KEY1 / FLASH_KEY2 to HW_FLASH_UNLOCK
    movs r0, #0x34                       @ 0x0801418E
    bl fn_0801748a                       @ 0x08014190
    movs r7, #0                          @ 0x08014194
    b.n .L_080141b4                      @ 0x08014196
.L_08014198:
    movs r0, r5                          @ 0x08014198
    uxtb r0, r0                          @ 0x0801419A
    mov.w r1, #0x400                     @ 0x0801419C
    mla r0, r1, r0, r6                   @ 0x080141A0
    adds r0, r7, r0                      @ 0x080141A4
    bl FLASH_ErasePage                   @ 0x080141A6 | Erase 1 KiB Flash page (reads 32-bit SYSMEM_FLASH_SIZE 
    movs r0, #0x34                       @ 0x080141AA
    bl fn_0801748a                       @ 0x080141AC
    adds.w r7, r7, #0x400                @ 0x080141B0
.L_080141b4:
    cmp.w r7, #0x400                     @ 0x080141B4
    blo.n .L_08014198                    @ 0x080141B8
    bl fn_080171c2                       @ 0x080141BA
    movs r1, #0                          @ 0x080141BE
.L_080141c0:
    uxtb r5, r5                          @ 0x080141C0
    mov.w r2, #0x400                     @ 0x080141C2
    ldr.n r0, .L_lit_08014350            @ 0x080141C6 | HW/Fixed: Favorites Flash page base (8 x 1 KiB pages, Slots 1..8) (0x0801D000)
    mla r5, r2, r5, r0                   @ 0x080141C8
    sxtb r1, r1                          @ 0x080141CC
    movs r0, #0xd8                       @ 0x080141CE
    smlabb r5, r1, r0, r5                @ 0x080141D0
    bl FLASH_Unlock                      @ 0x080141D4 | Write FLASH_KEY1 / FLASH_KEY2 to HW_FLASH_UNLOCK
    movs r6, #0                          @ 0x080141D8
    b.n .L_08014206                      @ 0x080141DA
.L_080141dc:
    ldrb r0, [r4]                        @ 0x080141DC
    ldrb r1, [r4, #1]                    @ 0x080141DE
    lsls r1, r1, #8                      @ 0x080141E0
    uxtab r7, r1, r0                     @ 0x080141E2
    ldrb r0, [r4, #2]                    @ 0x080141E6
    adds.w r7, r7, r0, lsl #16           @ 0x080141E8
    ldrb r0, [r4, #3]                    @ 0x080141EC
    adds.w r7, r7, r0, lsl #24           @ 0x080141EE
    movs r0, #0x34                       @ 0x080141F2
    bl fn_0801748a                       @ 0x080141F4
    movs r1, r7                          @ 0x080141F8
    movs r0, r5                          @ 0x080141FA
    bl FLASH_ProgramWord                 @ 0x080141FC | Program 32-bit word to Flash
    .inst.n 0x1D2D              @ adds r5, r5, #4                  ; 0x08014200
    .inst.n 0x1D24              @ adds r4, r4, #4                  ; 0x08014202
    .inst.n 0x1D36              @ adds r6, r6, #4                  ; 0x08014204
.L_08014206:
    movs r0, r6                          @ 0x08014206
    uxth r0, r0                          @ 0x08014208
    cmp r0, #0xd7                        @ 0x0801420A
    blo.n .L_080141dc                    @ 0x0801420C
    bl fn_080171c2                       @ 0x0801420E
    pop {r0, r4, r5, r6, r7, pc}         @ 0x08014212
@ [v31-audit] fn_08014214: nvm_write_active_fav_idx (94 B): appends active Favorite slot 0..7 to wear-leveled metadata page.
.global fn_08014214
.thumb_func
fn_08014214:
    push {r4, r5}                        @ 0x08014214
    movs r2, #0                          @ 0x08014216
    b.n .L_0801421c                      @ 0x08014218
.L_0801421a:
    .inst.n 0x1C52              @ adds r2, r2, #1                  ; 0x0801421A
.L_0801421c:
    movs r1, r2                          @ 0x0801421C
    uxtb r1, r1                          @ 0x0801421E
    cmp r1, #9                           @ 0x08014220
    bhs.n .L_0801425e                    @ 0x08014222
    movs r4, r0                          @ 0x08014224
    uxtb r4, r4                          @ 0x08014226
    mov.w r3, #0x400                     @ 0x08014228
    ldr.n r1, .L_lit_08014350            @ 0x0801422C | HW/Fixed: Favorites Flash page base (8 x 1 KiB pages, Slots 1..8) (0x0801D000)
    mla r4, r3, r4, r1                   @ 0x0801422E
    movs r3, r2                          @ 0x08014232
    uxtb r3, r3                          @ 0x08014234
    movs r1, #0xd8                       @ 0x08014236
    mla r3, r1, r3, r4                   @ 0x08014238
    movs r1, #1                          @ 0x0801423C
    movs r4, #0                          @ 0x0801423E
    b.n .L_08014244                      @ 0x08014240
.L_08014242:
    .inst.n 0x1C64              @ adds r4, r4, #1                  ; 0x08014242
.L_08014244:
    movs r5, r4                          @ 0x08014244
    uxth r5, r5                          @ 0x08014246
    cmp r5, #0xd7                        @ 0x08014248
    bhs.n .L_08014258                    @ 0x0801424A
    movs r5, r3                          @ 0x0801424C
    adds r3, r5, #1                      @ 0x0801424E
    ldrb r5, [r5]                        @ 0x08014250
    cmp r5, #0x80                        @ 0x08014252
    blt.n .L_08014242                    @ 0x08014254
    movs r1, #0                          @ 0x08014256
.L_08014258:
    uxtb r1, r1                          @ 0x08014258
    cmp r1, #0                           @ 0x0801425A
    bne.n .L_0801421a                    @ 0x0801425C
.L_0801425e:
    movs r0, r2                          @ 0x0801425E
    uxtb r0, r0                          @ 0x08014260
    cmp r0, #0                           @ 0x08014262
    bne.n .L_0801426a                    @ 0x08014264
    movs r0, #0xff                       @ 0x08014266
    b.n .L_0801426c                      @ 0x08014268
.L_0801426a:
    subs r0, r2, #1                      @ 0x0801426A
.L_0801426c:
    sxtb r0, r0                          @ 0x0801426C
    pop {r4, r5}                         @ 0x0801426E
    bx lr                                @ 0x08014270
@ [v31-audit] fn_08014272: nvm_erase_and_write_fav_page (134 B): Flash unlock/erase/program helper for a 215 B Favorite record.
.global fn_08014272
.thumb_func
fn_08014272:
    push {r3, r4, r5, lr}                @ 0x08014272
    movs r4, r0                          @ 0x08014274
    movs r5, #0                          @ 0x08014276
    b.n .L_0801427c                      @ 0x08014278
.L_0801427a:
    .inst.n 0x1CAD              @ adds r5, r5, #2                  ; 0x0801427A
.L_0801427c:
    movs r0, r5                          @ 0x0801427C
    uxth r0, r0                          @ 0x0801427E
    cmp.w r0, #0x400                     @ 0x08014280
    bge.n .L_0801429e                    @ 0x08014284
    movs r0, r5                          @ 0x08014286
    uxth r0, r0                          @ 0x08014288
    add.w r0, r0, #0x8000000             @ 0x0801428A
    adds.w r0, r0, #0x1cc00              @ 0x0801428E
    ldrh r0, [r0]                        @ 0x08014292
    movw r1, #0xffff                     @ 0x08014294
    uxth r0, r0                          @ 0x08014298
    cmp r0, r1                           @ 0x0801429A
    bne.n .L_0801427a                    @ 0x0801429C
.L_0801429e:
    movs r0, r5                          @ 0x0801429E
    uxth r0, r0                          @ 0x080142A0
    cmp.w r0, #0x400                     @ 0x080142A2
    blt.n .L_080142d2                    @ 0x080142A6
    bl FLASH_Unlock                      @ 0x080142A8 | Write FLASH_KEY1 / FLASH_KEY2 to HW_FLASH_UNLOCK
    movs r0, #0x34                       @ 0x080142AC
    bl fn_0801748a                       @ 0x080142AE
    ldr.n r5, .L_lit_0801437c            @ 0x080142B2 | HW/Fixed: 11 KiB User Favorites NVM start (0x0801CC00..0x0801F7FF) (0x0801CC00)
    b.n .L_080142c6                      @ 0x080142B4
.L_080142b6:
    movs r0, r5                          @ 0x080142B6
    bl FLASH_ErasePage                   @ 0x080142B8 | Erase 1 KiB Flash page (reads 32-bit SYSMEM_FLASH_SIZE 
    movs r0, #0x34                       @ 0x080142BC
    bl fn_0801748a                       @ 0x080142BE
    adds.w r5, r5, #0x400                @ 0x080142C2
.L_080142c6:
    ldr.n r0, .L_lit_08014350            @ 0x080142C6 | HW/Fixed: Favorites Flash page base (8 x 1 KiB pages, Slots 1..8) (0x0801D000)
    cmp r5, r0                           @ 0x080142C8
    blo.n .L_080142b6                    @ 0x080142CA
    bl fn_080171c2                       @ 0x080142CC
    movs r5, #0                          @ 0x080142D0
.L_080142d2:
    bl FLASH_Unlock                      @ 0x080142D2 | Write FLASH_KEY1 / FLASH_KEY2 to HW_FLASH_UNLOCK
    movs r0, #0x34                       @ 0x080142D6
    bl fn_0801748a                       @ 0x080142D8
    uxtb r4, r4                          @ 0x080142DC
    movs r1, r4                          @ 0x080142DE
    uxth r1, r1                          @ 0x080142E0
    uxth r5, r5                          @ 0x080142E2
    add.w r5, r5, #0x8000000             @ 0x080142E4
    adds.w r5, r5, #0x1cc00              @ 0x080142E8
    movs r0, r5                          @ 0x080142EC
    bl fn_08017396                       @ 0x080142EE
    bl fn_080171c2                       @ 0x080142F2
    pop {r0, r4, r5, pc}                 @ 0x080142F6
@ [v31-audit] fn_080142f8: nvm_read_active_fav_idx (136 B): scans wear-leveled metadata page at boot to recover last active Favorite slot.
.global fn_080142f8
.thumb_func
fn_080142f8:
    push {r4}                            @ 0x080142F8
    movs r1, #0                          @ 0x080142FA
    movs r0, #0                          @ 0x080142FC
    b.n .L_08014308                      @ 0x080142FE
.L_08014300:
    uxtah r0, r2, r1                     @ 0x08014300
    ldrh r0, [r0]                        @ 0x08014304
    .inst.n 0x1C89              @ adds r1, r1, #2                  ; 0x08014306
.L_08014308:
    movs r2, r1                          @ 0x08014308
    uxth r2, r2                          @ 0x0801430A
    cmp.w r2, #0x400                     @ 0x0801430C
    bge.n .L_08014324                    @ 0x08014310
    ldr.n r2, .L_lit_0801437c            @ 0x08014312 | HW/Fixed: 11 KiB User Favorites NVM start (0x0801CC00..0x0801F7FF) (0x0801CC00)
    uxtah r3, r2, r1                     @ 0x08014314
    ldrh r3, [r3]                        @ 0x08014318
    movw r4, #0xffff                     @ 0x0801431A
    uxth r3, r3                          @ 0x0801431E
    cmp r3, r4                           @ 0x08014320
    bne.n .L_08014300                    @ 0x08014322
.L_08014324:
    uxtb r0, r0                          @ 0x08014324
    pop {r4}                             @ 0x08014326
    bx lr                                @ 0x08014328
    .p2alignw 2, 0x0000         @ align pool/data to 4 bytes
.L_lit_0801432c:
    .word FLASH_TRAILER_VER_MAJ     @ HW/Fixed: Trailer BCD major version byte (0x00) (0x0801FFF6)
.L_lit_08014330:
    .word FLASH_TRAILER_VER_MIN     @ HW/Fixed: Trailer BCD minor version byte (0x23 in v00.23, 0x24 in v00.24) (0x0801FFF7)
.L_lit_08014334:
    .word FLASH_LAST_PAGE           @ HW/Fixed: 2 KiB Primary Factory Settings, Serials & Defaults (0x0801F800) (0x0801F800)
.L_lit_08014338:
    .word 0x08020000                @ 0x08020000
.L_lit_0801433c:
    .word FLASH_SETTINGS_BACKUP     @ HW/Fixed: 2 KiB Settings/Calibration Backup page (0x0801F000..0x0801F7FF) (0x0801F000)
.L_lit_08014340:
    .word FLASH_SETTINGS_BACKUP_FLAG6  @ HW/Fixed: Backup page validity byte +6 (0x0801F006)
.L_lit_08014344:
    .word FLASH_SETTINGS_BACKUP_FLAG7  @ HW/Fixed: Backup page validity byte +7 (0x0801F007)
.L_lit_08014348:
    .word FLASH_SETTINGS_BACKUP_LAYOUT  @ HW/Fixed: Backup page layout marker (+0x7F5 == 0x10) (0x0801F7F5)
.L_lit_0801434c:
    .word FLASH_TRAILER_LAYOUT      @ HW/Fixed: Trailer settings layout byte (0x10) (0x0801FFF5)
.L_lit_08014350:
    .word FLASH_FAV_SLOTS_BASE      @ HW/Fixed: Favorites Flash page base (8 x 1 KiB pages, Slots 1..8) (0x0801D000)
.L_lit_08014354:
    .word RAM_FLASH_SECTOR_CACHE    @ SRAM: 2 KiB RAM mirror for Last Page (0x0801F800) serials/cal/factory presets (0x20000EC8)
.L_lit_08014358:
    .word RAM_PRESET_DIRTY_OR_INIT  @ SRAM: Active preset modified / Favorites dirty flag (0x20003FFD)
.L_lit_0801435c:
    .word RAM_ACTIVE_PRESET         @ SRAM: Active 215-byte AD21 preset RAM mirror (+205=voice, +206=drum_kit) (0x20003740)
.L_lit_08014360:
    .word RAM_INTERNAL_SOUNDS_ON    @ SRAM: 1 when Internal Sounds speaker/SAM2635 output is ON (0x20004003)
.L_lit_08014364:
    .word RAM_KEYS_DRUMS_MODE       @ SRAM: Live edit focus (0=Keys melodic voice, 1=Drums kit) (0x20004004)
.L_lit_08014368:
    .word RAM_LIVE_VOICE            @ SRAM: Live SAM2635 Keys GM voice index (0..127) (0x20004005)
.L_lit_0801436c:
    .word RAM_LIVE_DRUM_KIT         @ SRAM: Live SAM2635 Drum kit index (0..9 -> LUT 0x0801B8FC) (0x20004006)
.L_lit_08014370:
    .word RAM_KEYBED_TRANSPOSE      @ SRAM: Transpose setting / oct blink step (0x20003FD1)
.L_lit_08014374:
    .word RAM_LIVE_ARP_NR_CFG       @ SRAM: Live Arp/NR parameters mirror (div @+2, mode @+3, oct @+4, swing @+5, latch @+6, clk @+7) (0x20003DD8)
.L_lit_08014378:
    .word RAM_KNOB_TAKEOVER_STATE   @ SRAM: Knobs Bank A/B + Live SAM FX values & soft-takeover states (64 B) (0x20003C28)
.L_lit_0801437c:
    .word FLASH_NVM_START           @ HW/Fixed: 11 KiB User Favorites NVM start (0x0801CC00..0x0801F7FF) (0x0801CC00)
