@ =============================================================================
@ 07_bsp_clocks_flash_and_font12x16.s — AT32F415 SystemInit/PLL (48 MHz), SysTick ISR, Flash BSP & 12x16 bitmap font
@ Stock range: 0x08016698..0x08018A37 (9120 bytes)
@ =============================================================================
.syntax unified
.cpu cortex-m4
.thumb
.include "hw_regs.inc"
.include "sram_map.inc"

.section .app_code.07, "ax", %progbits
    .p2align 2


@ ---- SystemInit (stock 0x08016698) ----
@ CMSYS SystemInit: configure CRM clocks, call SetSysClock (48 MHz PLL) & set VTOR=0x0800A000
.global SystemInit
.thumb_func
SystemInit:
    push {r7, lr}                        @ 0x08016698
    movs r1, #1                          @ 0x0801669A
    movs.w r0, #0x10000000               @ 0x0801669C
    bl fn_08016c14                       @ 0x080166A0
    ldr.n r0, .L_lit_08016908            @ 0x080166A4 | HW/Fixed: AT32F415 PWC LDO tuning/errata register (+0x50) (0x40007050)
    ldrb r1, [r0]                        @ 0x080166A6
    orrs r1, r1, #4                      @ 0x080166A8
    strb r1, [r0]                        @ 0x080166AC
    movs r1, #0                          @ 0x080166AE
    movs.w r0, #0x10000000               @ 0x080166B0
    bl fn_08016c14                       @ 0x080166B4
    ldr.n r1, .L_lit_0801690c            @ 0x080166B8 | HW/Fixed: CRM clock control register (HEXTEN/PLLEN/ready bits) (0x40021000)
    ldr r0, [r1]                         @ 0x080166BA
    orrs r0, r0, #1                      @ 0x080166BC
    str r0, [r1]                         @ 0x080166C0
    ldr.n r2, .L_lit_08016910            @ 0x080166C2 | HW/Fixed: CRM clock configuration register (0x40021004)
    ldr r3, [r2]                         @ 0x080166C4
    ldr.n r0, .L_lit_08016914            @ 0x080166C6
    ands r3, r0                          @ 0x080166C8
    str r3, [r2]                         @ 0x080166CA
    ldr r3, [r1]                         @ 0x080166CC
    ldr.n r0, .L_lit_08016918            @ 0x080166CE
    ands r3, r0                          @ 0x080166D0
    str r3, [r1]                         @ 0x080166D2
    ldr r0, [r1]                         @ 0x080166D4
    bics r0, r0, #0x40000                @ 0x080166D6
    str r0, [r1]                         @ 0x080166DA
    ldr r1, [r2]                         @ 0x080166DC
    ldr.n r0, .L_lit_0801691c            @ 0x080166DE
    ands r1, r0                          @ 0x080166E0
    str r1, [r2]                         @ 0x080166E2
    ldr.n r1, .L_lit_08016920            @ 0x080166E4 | HW/Fixed: CRM MISC2 (0x40021030)
    ldr r2, [r1]                         @ 0x080166E6
    ldr.n r0, .L_lit_08016924            @ 0x080166E8
    ands r2, r0                          @ 0x080166EA
    str r2, [r1]                         @ 0x080166EC
    movs.w r0, #0x9f0000                 @ 0x080166EE
    ldr.n r1, .L_lit_08016928            @ 0x080166F2 | HW/Fixed: CRM clock interrupt register (0x40021008)
    str r0, [r1]                         @ 0x080166F4
    bl SetSysClock                       @ 0x080166F6 | Configure 8 MHz HEXT x 6 PLL -> 48 MHz SCLK, FLASH_PSR=
    movs.w r0, #0x8000000                @ 0x080166FA
    ldr.n r1, .L_lit_0801692c            @ 0x080166FE | HW/Fixed: System Control Block Vector Table Offset Register (0x0800A000) (0xE000ED08)
    str r0, [r1]                         @ 0x08016700
    pop {r0, pc}                         @ 0x08016702
@ [v31-audit] fn_08016704: Fixed-48MHz SystemCoreClockUpdate (8 B, v00.31 D2): stores 48,000,000 Hz into RAM_SYSTEM_CORE_CLOCK.
.global fn_08016704
.thumb_func
fn_08016704:
    ldr.n r0, .L_lit_08016930            @ 48,000,000 Hz (0x02DC6C00)
    ldr.n r1, .L_lit_08016934            @ SRAM: SystemCoreClock (0x2000028C)
    str r0, [r1]
    bx lr

@ ---- SetSysClock (stock 0x08016852) ----
@ Configure 8 MHz HEXT x 6 PLL -> 48 MHz SCLK, FLASH_PSR=0x11, PWC errata bit
.global SetSysClock
.thumb_func
SetSysClock:
    push {r7, lr}                        @ 0x08016852
    bl fn_0801685a                       @ 0x08016854
    pop {r0, pc}                         @ 0x08016858
@ [v31-audit] fn_0801685a: AT32 BSP SetSysClockTo48MHz (246 B): enables 8 MHz HEXT, PLL x6 = 48 MHz (AHB=48, APB1=24, APB2=48 MHz), calls fn_08016c30.
.global fn_0801685a
.thumb_func
fn_0801685a:
    push {r1, r2, r3, r4, r5, lr}        @ 0x0801685A
    movs r0, #0                          @ 0x0801685C
    str r0, [sp, #4]                     @ 0x0801685E
    movs r0, #0                          @ 0x08016860
    str r0, [sp]                         @ 0x08016862
    ldr.n r4, .L_lit_0801690c            @ 0x08016864 | HW/Fixed: CRM clock control register (HEXTEN/PLLEN/ready bits) (0x40021000)
    ldr r0, [r4]                         @ 0x08016866
    orrs r0, r0, #0x10000                @ 0x08016868
    str r0, [r4]                         @ 0x0801686C
.L_0801686e:
    ldr r0, [r4]                         @ 0x0801686E
    ands r0, r0, #0x20000                @ 0x08016870
    str r0, [sp]                         @ 0x08016874
    ldr r0, [sp, #4]                     @ 0x08016876
    .inst.n 0x1C40              @ adds r0, r0, #1                  ; 0x08016878
    str r0, [sp, #4]                     @ 0x0801687A
    ldr r0, [sp]                         @ 0x0801687C
    cmp r0, #0                           @ 0x0801687E
    bne.n .L_0801688a                    @ 0x08016880
    ldr r0, [sp, #4]                     @ 0x08016882
    cmp.w r0, #0x3000                    @ 0x08016884
    bne.n .L_0801686e                    @ 0x08016888
.L_0801688a:
    ldr r0, [r4]                         @ 0x0801688A
    lsls r0, r0, #0xe                    @ 0x0801688C
    bpl.n .L_08016896                    @ 0x0801688E
    movs r0, #1                          @ 0x08016890
    str r0, [sp]                         @ 0x08016892
    b.n .L_0801689a                      @ 0x08016894
.L_08016896:
    movs r0, #0                          @ 0x08016896
    str r0, [sp]                         @ 0x08016898
.L_0801689a:
    ldr r0, [sp]                         @ 0x0801689A
    cmp r0, #1                           @ 0x0801689C
    bne.n .L_08016906                    @ 0x0801689E
    movs r0, #0x11                       @ 0x080168A0
    ldr.n r1, .L_lit_08016948            @ 0x080168A2 | HW/Fixed: FLASH performance/wait-state control (PSR) (0x40022000)
    str r0, [r1]                         @ 0x080168A4
    ldr.n r5, .L_lit_08016910            @ 0x080168A6 | HW/Fixed: CRM clock configuration register (0x40021004)
    ldr r0, [r5]                         @ 0x080168A8
    str r0, [r5]                         @ 0x080168AA
    ldr r0, [r5]                         @ 0x080168AC
    bics r0, r0, #0x3800                 @ 0x080168AE
    str r0, [r5]                         @ 0x080168B2
    ldr r0, [r5]                         @ 0x080168B4
    str r0, [r5]                         @ 0x080168B6
    ldr r0, [r5]                         @ 0x080168B8
    bics r0, r0, #0x700                  @ 0x080168BA
    str r0, [r5]                         @ 0x080168BE
    ldr r0, [r5]                         @ 0x080168C0
    orrs r0, r0, #0x400                  @ 0x080168C2
    str r0, [r5]                         @ 0x080168C6
    ldr r1, [r5]                         @ 0x080168C8
    ldr.n r0, .L_lit_0801694c            @ 0x080168CA
    ands r1, r0                          @ 0x080168CC
    str r1, [r5]                         @ 0x080168CE
    ldr r0, [r5]                         @ 0x080168D0
    orrs r0, r0, #0x110000               @ 0x080168D2
    str r0, [r5]                         @ 0x080168D6
    @ v00.31 (D1): inline fixed 8 MHz HEXT CRM_PLL.PLLFREF = CRM_PLL_FREF_8M (2 << 24 = 0x02000000), PLLCFGEN = 0
    ldr.n r1, .L_lit_08016938            @ HW_CRM_MISC1 / CRM_PLL (0x4002102C)
    ldr r0, [r1]
    bics r0, r0, #0x87000000
    orrs r0, r0, #0x2000000
    str r0, [r1]
    ldr r0, [r4]                         @ 0x080168DE
    orrs r0, r0, #0x1000000              @ 0x080168E0
    str r0, [r4]                         @ 0x080168E4
.L_080168e6:
    ldr r0, [r4]                         @ 0x080168E6
    lsls r0, r0, #6                      @ 0x080168E8
    bpl.n .L_080168e6                    @ 0x080168EA
    ldr r0, [r5]                         @ 0x080168EC
    lsrs r0, r0, #2                      @ 0x080168EE
    lsls r0, r0, #2                      @ 0x080168F0
    str r0, [r5]                         @ 0x080168F2
    ldr r0, [r5]                         @ 0x080168F4
    orrs r0, r0, #2                      @ 0x080168F6
    str r0, [r5]                         @ 0x080168FA
.L_080168fc:
    ldr r0, [r5]                         @ 0x080168FC
    ands r0, r0, #0xc                    @ 0x080168FE
    cmp r0, #8                           @ 0x08016902
    bne.n .L_080168fc                    @ 0x08016904
.L_08016906:
    pop {r0, r1, r2, r4, r5, pc}         @ 0x08016906
    .p2alignw 2, 0x0000         @ align literal pool to 4 bytes
.L_lit_08016908:
    .word HW_PWC_LDO_ERRATA         @ HW/Fixed: AT32F415 PWC LDO tuning/errata register (+0x50) (0x40007050)
.L_lit_0801690c:
    .word HW_CRM_CTRL               @ HW/Fixed: CRM clock control register (HEXTEN/PLLEN/ready bits) (0x40021000)
.L_lit_08016910:
    .word HW_CRM_CFG                @ HW/Fixed: CRM clock configuration register (0x40021004)
.L_lit_08016914:
    .word 0xE8FF000C                @ 0xE8FF000C
.L_lit_08016918:
    .word 0xFEF6FFFF                @ 0xFEF6FFFF
.L_lit_0801691c:
    .word 0x1700FFFF                @ 0x1700FFFF
.L_lit_08016920:
    .word HW_CRM_MISC2              @ HW/Fixed: CRM MISC2 (0x40021030)
.L_lit_08016924:
    .word 0xFEFEFF00                @ 0xFEFEFF00
.L_lit_08016928:
    .word HW_CRM_CLKINT             @ HW/Fixed: CRM clock interrupt register (0x40021008)
.L_lit_0801692c:
    .word PPB_SCB_VTOR              @ HW/Fixed: System Control Block Vector Table Offset Register (0x0800A000) (0xE000ED08)
.L_lit_08016930:
    .word 0x02DC6C00                @ 48,000,000 Hz (fixed SCLK/AHB)
.L_lit_08016934:
    .word RAM_SYSTEM_CORE_CLOCK     @ SRAM: SystemCoreClock initialized to 0x02DC6C00 (48,000,000 Hz); deref'd by C9>=10 fault (0x2000028C)
.L_lit_08016938:
    .word HW_CRM_MISC1              @ HW/Fixed: CRM MISC1 / PLL multi register (0x4002102C)
.L_lit_08016948:
    .word HW_FLASH_PSR              @ HW/Fixed: FLASH performance/wait-state control (PSR) (0x40022000)
.L_lit_0801694c:
    .word 0x1FC0FFFF                @ 0x1FC0FFFF
@ [v31-audit] fn_08016950: CMSIS NVIC_SetPriority (36 B): writes SCB->SHPR or NVIC->IPR.
.global fn_08016950
.thumb_func
fn_08016950:
    movs r2, r0                          @ 0x08016950
    sxtb r2, r2                          @ 0x08016952
    cmp r2, #0                           @ 0x08016954
    bpl.n .L_0801696a                    @ 0x08016956
    lsls r1, r1, #4                      @ 0x08016958
    ldr.n r2, .L_lit_080169f8            @ 0x0801695A | HW/Fixed: System Handler Priority Registers (0xE000ED18)
    sxtb r0, r0                          @ 0x0801695C
    ands r0, r0, #0xf                    @ 0x0801695E
    add r0, r2                           @ 0x08016962
    strb r1, [r0, #-0x4]                 @ 0x08016964
    b.n .L_08016972                      @ 0x08016968
.L_0801696a:
    lsls r1, r1, #4                      @ 0x0801696A
    ldr.n r2, .L_lit_080169fc            @ 0x0801696C | HW/Fixed: NVIC Interrupt Priority Register 0 (0xE000E400)
    sxtb r0, r0                          @ 0x0801696E
    strb r1, [r2, r0]                    @ 0x08016970
.L_08016972:
    bx lr                                @ 0x08016972
@ [v31-audit] fn_08016974: CMSIS SysTick_Config (46 B): loads LOAD/VAL, sets priority, enables SysTick IRQ.
.global fn_08016974
.thumb_func
fn_08016974:
    push {r7, lr}                        @ 0x08016974
    subs r1, r0, #1                      @ 0x08016976
    cmp.w r1, #0x1000000                 @ 0x08016978
    blo.n .L_08016982                    @ 0x0801697C
    movs r0, #1                          @ 0x0801697E
    b.n .L_080169a0                      @ 0x08016980
.L_08016982:
    .inst.n 0x1E40              @ subs r0, r0, #1                  ; 0x08016982
    ldr.n r1, .L_lit_08016a00            @ 0x08016984 | HW/Fixed: SysTick Reload Value Register (959 -> 50 kHz @ 48 MHz) (0xE000E014)
    str r0, [r1]                         @ 0x08016986
    movs r1, #0xf                        @ 0x08016988
    movs.w r0, #-1                       @ 0x0801698A
    bl fn_08016950                       @ 0x0801698E
    movs r0, #0                          @ 0x08016992
    ldr.n r1, .L_lit_08016a04            @ 0x08016994 | HW/Fixed: SysTick Current Value Register (0xE000E018)
    str r0, [r1]                         @ 0x08016996
    movs r0, #7                          @ 0x08016998
    ldr.n r1, .L_lit_08016a08            @ 0x0801699A | HW/Fixed: SysTick Control and Status Register (0xE000E010)
    str r0, [r1]                         @ 0x0801699C
    movs r0, #0                          @ 0x0801699E
.L_080169a0:
    pop {r1, pc}                         @ 0x080169A0
@ [v31-audit] fn_080169a2: systick_init_20us (30 B): configures SysTick for 50 kHz (20 us tick = 960 cycles at 48 MHz).
.global fn_080169a2
.thumb_func
fn_080169a2:
    push {r7, lr}                        @ 0x080169A2
    ldr.n r0, .L_lit_08016a0c            @ 0x080169A4 | SRAM: SystemCoreClock initialized to 0x02DC6C00 (48,000,000 Hz); deref'd by C9>=10 fault (0x2000028C)
    ldr r0, [r0]                         @ 0x080169A6
    movw r1, #0xc350                     @ 0x080169A8
    udiv r0, r0, r1                      @ 0x080169AC
    bl fn_08016974                       @ 0x080169B0
    movs r1, #0                          @ 0x080169B4
    movs.w r0, #-1                       @ 0x080169B6
    bl fn_08016950                       @ 0x080169BA
    pop {r0, pc}                         @ 0x080169BE

@ ---- SysTick_Handler (stock 0x080169C0) ----
@ 50 kHz (20 us) ISR: tick_20us++, key/btn scan (5 kHz frame), every 5th tick -> LedPwm (10 kHz)
.global SysTick_Handler
.thumb_func
SysTick_Handler:
    push {r7, lr}                        @ 0x080169C0
    ldr.n r0, .L_lit_08016a10            @ 0x080169C2 | SRAM: Monotonic 50 kHz (20 us) tick counter incremented in SysTick_Handler (0x20003F20)
    ldrd r2, r3, [r0]                    @ 0x080169C4
    .inst.n 0x1C52              @ adds r2, r2, #1                  ; 0x080169C8
    sbcs r3, r3, #-1                     @ 0x080169CA
    strd r2, r3, [r0]                    @ 0x080169CE
    ldr.n r0, .L_lit_08016a14            @ 0x080169D2 | SRAM: 1 to enable SysTick MatrixScan + LedPwm (0x20003FEC)
    ldrb r0, [r0]                        @ 0x080169D4
    cmp r0, #1                           @ 0x080169D6
    bne.n .L_080169f4                    @ 0x080169D8
    bl keybed_matrix_scan_step           @ 0x080169DA | 50 kHz SysTick 10x8 keybed/button matrix scan step -> r
    ldr.n r0, .L_lit_08016a18            @ 0x080169DE | SRAM: 50 kHz SysTick -> 10 kHz LedPwm divider (0..4) (0x20004009)
    ldrb r1, [r0]                        @ 0x080169E0
    .inst.n 0x1C49              @ adds r1, r1, #1                  ; 0x080169E2
    strb r1, [r0]                        @ 0x080169E4
    ldrb r1, [r0]                        @ 0x080169E6
    cmp r1, #5                           @ 0x080169E8
    blt.n .L_080169f4                    @ 0x080169EA
    movs r1, #0                          @ 0x080169EC
    strb r1, [r0]                        @ 0x080169EE
    bl led_pwm_10khz_tick                @ 0x080169F0 | 10 kHz 32-frame 74HC595 SW-PWM DMA/PB4 latch FSM
.L_080169f4:
    pop {r0, pc}                         @ 0x080169F4
    .p2alignw 2, 0x0000         @ align pool/data to 4 bytes
.L_lit_080169f8:
    .word PPB_SCB_SHPR1             @ HW/Fixed: System Handler Priority Registers (0xE000ED18)
.L_lit_080169fc:
    .word PPB_NVIC_IPR0             @ HW/Fixed: NVIC Interrupt Priority Register 0 (0xE000E400)
.L_lit_08016a00:
    .word PPB_SYSTICK_LOAD          @ HW/Fixed: SysTick Reload Value Register (959 -> 50 kHz @ 48 MHz) (0xE000E014)
.L_lit_08016a04:
    .word PPB_SYSTICK_VAL           @ HW/Fixed: SysTick Current Value Register (0xE000E018)
.L_lit_08016a08:
    .word PPB_SYSTICK_CTRL          @ HW/Fixed: SysTick Control and Status Register (0xE000E010)
.L_lit_08016a0c:
    .word RAM_SYSTEM_CORE_CLOCK     @ SRAM: SystemCoreClock initialized to 0x02DC6C00 (48,000,000 Hz); deref'd by C9>=10 fault (0x2000028C)
.L_lit_08016a10:
    .word RAM_TICK_20US             @ SRAM: Monotonic 50 kHz (20 us) tick counter incremented in SysTick_Handler (0x20003F20)
.L_lit_08016a14:
    .word RAM_SYSTICK_SCAN_EN       @ SRAM: 1 to enable SysTick MatrixScan + LedPwm (0x20003FEC)
.L_lit_08016a18:
    .word RAM_LED_SYSTICK_DIV       @ SRAM: 50 kHz SysTick -> 10 kHz LedPwm divider (0..4) (0x20004009)
@ [v31-audit] fn_08016a1c: AT32 BSP crm_usb_clock_div_set (18 B): sets USB clock divider in CRM_CFG.
.global fn_08016a1c
.thumb_func
fn_08016a1c:
    movs r1, #0                          @ 0x08016A1C
    ldr.w r2, .L_lit_08016ce4            @ 0x08016A1E | HW/Fixed: CRM clock configuration register (0x40021004)
    ldr r1, [r2]                         @ 0x08016A22
    bics r1, r1, #0x8c00000              @ 0x08016A24
    orrs r0, r1                          @ 0x08016A28
    str r0, [r2]                         @ 0x08016A2A
    bx lr                                @ 0x08016A2C
@ [v31-audit] fn_08016a2e: AT32 BSP crm_adc_clock_div_set (20 B): sets ADC clock prescaler in CRM_CFG.
.global fn_08016a2e
.thumb_func
fn_08016a2e:
    movs r1, #0                          @ 0x08016A2E
    ldr.w r3, .L_lit_08016ce4            @ 0x08016A30 | HW/Fixed: CRM clock configuration register (0x40021004)
    ldr r2, [r3]                         @ 0x08016A34
    ldr.w r1, .L_lit_08016ce8            @ 0x08016A36
    ands r2, r1                          @ 0x08016A3A
    orrs r0, r2                          @ 0x08016A3C
    str r0, [r3]                         @ 0x08016A3E
    bx lr                                @ 0x08016A40
@ [v31-audit] fn_08016a42: Fixed-48MHz crm_clocks_freq_get (16 B, v00.31 D2): fills {48M, 48M, 24M, 48M, 24M} Hz (ADCDIV=0 -> /2).
.global fn_08016a42
.thumb_func
fn_08016a42:
    ldr.n r1, .L_lit_08016cec            @ 48,000,000 Hz (0x02DC6C00)
    lsrs r2, r1, #1                      @ 24,000,000 Hz (0x016E3600)
    str r1, [r0, #0]                     @ sclk_freq = 48 MHz
    str r1, [r0, #4]                     @ ahb_freq  = 48 MHz
    str r2, [r0, #8]                     @ apb1_freq = 24 MHz
    str r1, [r0, #12]                    @ apb2_freq = 48 MHz
    str r2, [r0, #16]                    @ adc_freq  = 24 MHz
    bx lr
@ [v31-audit] fn_08016bd6: AT32 BSP crm_ahb_periph_clock_cmd (32 B): enables/disables AHB peripheral clocks.
.global fn_08016bd6
.thumb_func
fn_08016bd6:
    uxtb r1, r1                          @ 0x08016BD6
    cmp r1, #0                           @ 0x08016BD8
    beq.n .L_08016be8                    @ 0x08016BDA
    ldr.w r1, .L_lit_08016d04            @ 0x08016BDC | HW/Fixed: CRM AHB peripheral clock enable (0x40021014)
    ldr r2, [r1]                         @ 0x08016BE0
    orrs r0, r2                          @ 0x08016BE2
    str r0, [r1]                         @ 0x08016BE4
    b.n .L_08016bf4                      @ 0x08016BE6
.L_08016be8:
    ldr.w r1, .L_lit_08016d04            @ 0x08016BE8 | HW/Fixed: CRM AHB peripheral clock enable (0x40021014)
    ldr r2, [r1]                         @ 0x08016BEC
    bics.w r0, r2, r0                    @ 0x08016BEE
    str r0, [r1]                         @ 0x08016BF2
.L_08016bf4:
    bx lr                                @ 0x08016BF4
@ [v31-audit] fn_08016bf6: AT32 BSP crm_apb2_periph_clock_cmd (30 B): enables/disables APB2 peripheral clocks.
.global fn_08016bf6
.thumb_func
fn_08016bf6:
    uxtb r1, r1                          @ 0x08016BF6
    cmp r1, #0                           @ 0x08016BF8
    beq.n .L_08016c08                    @ 0x08016BFA
    ldr.w r1, .L_lit_08016d08            @ 0x08016BFC | HW/Fixed: CRM APB2 peripheral clock enable (0x40021018)
    ldr r2, [r1]                         @ 0x08016C00
    orrs r0, r2                          @ 0x08016C02
    str r0, [r1]                         @ 0x08016C04
    b.n .L_08016c12                      @ 0x08016C06
.L_08016c08:
    ldr.n r1, .L_lit_08016d08            @ 0x08016C08 | HW/Fixed: CRM APB2 peripheral clock enable (0x40021018)
    ldr r2, [r1]                         @ 0x08016C0A
    bics.w r0, r2, r0                    @ 0x08016C0C
    str r0, [r1]                         @ 0x08016C10
.L_08016c12:
    bx lr                                @ 0x08016C12
@ [v31-audit] fn_08016c14: AT32 BSP crm_apb1_periph_clock_cmd (28 B): enables/disables APB1 peripheral clocks.
.global fn_08016c14
.thumb_func
fn_08016c14:
    uxtb r1, r1                          @ 0x08016C14
    cmp r1, #0                           @ 0x08016C16
    beq.n .L_08016c24                    @ 0x08016C18
    ldr.n r1, .L_lit_08016d0c            @ 0x08016C1A | HW/Fixed: CRM APB1 peripheral clock enable (0x4002101C)
    ldr r2, [r1]                         @ 0x08016C1C
    orrs r0, r2                          @ 0x08016C1E
    str r0, [r1]                         @ 0x08016C20
    b.n .L_08016c2e                      @ 0x08016C22
.L_08016c24:
    ldr.n r1, .L_lit_08016d0c            @ 0x08016C24 | HW/Fixed: CRM APB1 peripheral clock enable (0x4002101C)
    ldr r2, [r1]                         @ 0x08016C26
    bics.w r0, r2, r0                    @ 0x08016C28
    str r0, [r1]                         @ 0x08016C2C
.L_08016c2e:
    bx lr                                @ 0x08016C2E
@ fn_08016c30 (crm_pll_freq_range_set, 268 B + 44 B float pool) removed in v00.31 (D1); inlined as 0x02000000 in fn_0801685a
    .p2alignw 2, 0x0000         @ align literal pool to 4 bytes
.L_lit_08016ce4:
    .word HW_CRM_CFG                @ HW/Fixed: CRM clock configuration register (0x40021004)
.L_lit_08016ce8:
    .word 0xEFFF3FFF                @ 0xEFFF3FFF
.L_lit_08016cec:
    .word 0x02DC6C00                @ 48,000,000 Hz (fixed SCLK/AHB/APB2)
.L_lit_08016d04:
    .word HW_CRM_AHBEN              @ HW/Fixed: CRM AHB peripheral clock enable (0x40021014)
.L_lit_08016d08:
    .word HW_CRM_APB2EN             @ HW/Fixed: CRM APB2 peripheral clock enable (0x40021018)
.L_lit_08016d0c:
    .word HW_CRM_APB1EN             @ HW/Fixed: CRM APB1 peripheral clock enable (0x4002101C)
@ [v31-audit] fn_08016d3c: AT32 BSP tmr_base_init (80 B): initializes timer CTRL1/PR/DIV/RPR and triggers SWEVT.
.global fn_08016d3c
.thumb_func
fn_08016d3c:
    push {r4}                            @ 0x08016D3C
    movs r2, #0                          @ 0x08016D3E
    ldrh r3, [r0]                        @ 0x08016D40
    ldr.w r4, .L_lit_08016e04            @ 0x08016D42 | HW/Fixed: TMR1 base (0x40012C00)
    cmp r0, r4                           @ 0x08016D46
    beq.n .L_08016d68                    @ 0x08016D48
    cmp.w r0, #0x40000000                @ 0x08016D4A
    beq.n .L_08016d68                    @ 0x08016D4E
    ldr.w r2, .L_lit_08016e0c            @ 0x08016D50 | HW/Fixed: TMR4 base (0x40000800)
    cmp r0, r2                           @ 0x08016D54
    beq.n .L_08016d68                    @ 0x08016D56
    ldr.w r2, .L_lit_08016e10            @ 0x08016D58 | HW/Fixed: TMR5 base (0x40000C00)
    cmp r0, r2                           @ 0x08016D5C
    beq.n .L_08016d68                    @ 0x08016D5E
    ldr.w r2, .L_lit_08016e08            @ 0x08016D60 | HW/Fixed: TMR3 base (10 kHz / 100 us system timer) (0x40000400)
    cmp r0, r2                           @ 0x08016D64
    bne.n .L_08016d72                    @ 0x08016D66
.L_08016d68:
    movw r2, #0xff8f                     @ 0x08016D68
    ands r3, r2                          @ 0x08016D6C
    ldr r2, [r1, #4]                     @ 0x08016D6E
    orrs r3, r2                          @ 0x08016D70
.L_08016d72:
    strh r3, [r0]                        @ 0x08016D72
    ldr r2, [r1, #8]                     @ 0x08016D74
    str r2, [r0, #0x2c]                  @ 0x08016D76
    ldrh r2, [r1]                        @ 0x08016D78
    strh r2, [r0, #0x28]                 @ 0x08016D7A
    cmp r0, r4                           @ 0x08016D7C
    bne.n .L_08016d84                    @ 0x08016D7E
    ldrb r1, [r1, #0xe]                  @ 0x08016D80
    strh r1, [r0, #0x30]                 @ 0x08016D82
.L_08016d84:
    movs r1, #1                          @ 0x08016D84
    strh r1, [r0, #0x14]                 @ 0x08016D86
    pop {r4}                             @ 0x08016D88
    bx lr                                @ 0x08016D8A
@ [v31-audit] fn_08016d8c: AT32 BSP tmr_cnt_dir_and_div_default (24 B): fills default timer init struct.
.global fn_08016d8c
.thumb_func
fn_08016d8c:
    movw r1, #0xffff                     @ 0x08016D8C
    str r1, [r0, #8]                     @ 0x08016D90
    movs r1, #0                          @ 0x08016D92
    strh r1, [r0]                        @ 0x08016D94
    movs r1, #0                          @ 0x08016D96
    strh r1, [r0, #0xc]                  @ 0x08016D98
    movs r1, #0                          @ 0x08016D9A
    str r1, [r0, #4]                     @ 0x08016D9C
    movs r1, #0                          @ 0x08016D9E
    strb r1, [r0, #0xe]                  @ 0x08016DA0
    bx lr                                @ 0x08016DA2
@ [v31-audit] fn_08016da4: AT32 BSP tmr_counter_enable (28 B): sets/clears TMR_CTRL1_TMREN.
.global fn_08016da4
.thumb_func
fn_08016da4:
    uxtb r1, r1                          @ 0x08016DA4
    cmp r1, #0                           @ 0x08016DA6
    beq.n .L_08016db4                    @ 0x08016DA8
    ldrh r1, [r0]                        @ 0x08016DAA
    orrs r1, r1, #1                      @ 0x08016DAC
    strh r1, [r0]                        @ 0x08016DB0
    b.n .L_08016dbe                      @ 0x08016DB2
.L_08016db4:
    ldrh r2, [r0]                        @ 0x08016DB4
    movw r1, #0xfffe                     @ 0x08016DB6
    ands r2, r1                          @ 0x08016DBA
    strh r2, [r0]                        @ 0x08016DBC
.L_08016dbe:
    bx lr                                @ 0x08016DBE
@ [v31-audit] fn_08016dc0: AT32 BSP tmr_interrupt_enable (24 B): sets/clears TMR->iden bits.
.global fn_08016dc0
.thumb_func
fn_08016dc0:
    uxtb r2, r2                          @ 0x08016DC0
    cmp r2, #0                           @ 0x08016DC2
    beq.n .L_08016dce                    @ 0x08016DC4
    ldrh r2, [r0, #0xc]                  @ 0x08016DC6
    orrs r1, r2                          @ 0x08016DC8
    strh r1, [r0, #0xc]                  @ 0x08016DCA
    b.n .L_08016dd6                      @ 0x08016DCC
.L_08016dce:
    ldrh r2, [r0, #0xc]                  @ 0x08016DCE
    bics.w r1, r2, r1                    @ 0x08016DD0
    strh r1, [r0, #0xc]                  @ 0x08016DD4
.L_08016dd6:
    bx lr                                @ 0x08016DD6
@ [v31-audit] fn_08016dd8: AT32 BSP tmr_flag_interrupt_get (36 B): checks TMR->ists & TMR->iden.
.global fn_08016dd8
.thumb_func
fn_08016dd8:
    movs r2, #0                          @ 0x08016DD8
    movs r2, #0                          @ 0x08016DDA
    movs r2, #0                          @ 0x08016DDC
    ldrh r2, [r0, #0x10]                 @ 0x08016DDE
    ands r2, r1                          @ 0x08016DE0
    ldrh r0, [r0, #0xc]                  @ 0x08016DE2
    ands r1, r0                          @ 0x08016DE4
    uxth r2, r2                          @ 0x08016DE6
    cmp r2, #0                           @ 0x08016DE8
    beq.n .L_08016df6                    @ 0x08016DEA
    uxth r1, r1                          @ 0x08016DEC
    cmp r1, #0                           @ 0x08016DEE
    beq.n .L_08016df6                    @ 0x08016DF0
    movs r0, #1                          @ 0x08016DF2
    b.n .L_08016df8                      @ 0x08016DF4
.L_08016df6:
    movs r0, #0                          @ 0x08016DF6
.L_08016df8:
    uxtb r0, r0                          @ 0x08016DF8
    bx lr                                @ 0x08016DFA
@ [v31-audit] fn_08016dfc: AT32 BSP tmr_flag_clear (24 B): clears flag in TMR->ists.
.global fn_08016dfc
.thumb_func
fn_08016dfc:
    uxth r1, r1                          @ 0x08016DFC
    mvns r1, r1                          @ 0x08016DFE
    strh r1, [r0, #0x10]                 @ 0x08016E00
    bx lr                                @ 0x08016E02
    .p2alignw 2, 0x0000         @ align literal pool to 4 bytes
.L_lit_08016e04:
    .word HW_TMR1_BASE              @ HW/Fixed: TMR1 base (0x40012C00)
.L_lit_08016e08:
    .word HW_TMR3_BASE              @ HW/Fixed: TMR3 base (10 kHz / 100 us system timer) (0x40000400)
.L_lit_08016e0c:
    .word HW_TMR4_BASE              @ HW/Fixed: TMR4 base (0x40000800)
.L_lit_08016e10:
    .word HW_TMR5_BASE              @ HW/Fixed: TMR5 base (0x40000C00)
@ [v31-audit] fn_08016e14: AT32 BSP adc_base_config (74 B): configures ADC CTRL1, CTRL2, OSQ1.
.global fn_08016e14
.thumb_func
fn_08016e14:
    push {r4, r5}                        @ 0x08016E14
    movs r2, #0                          @ 0x08016E16
    movs r3, #0                          @ 0x08016E18
    ldr r4, [r0, #4]                     @ 0x08016E1A
    ldr.w r2, .L_lit_08016fd4            @ 0x08016E1C
    ands r4, r2                          @ 0x08016E20
    ldr r2, [r1]                         @ 0x08016E22
    ldrb r5, [r1, #4]                    @ 0x08016E24
    orrs.w r2, r2, r5, lsl #8            @ 0x08016E26
    orrs r4, r2                          @ 0x08016E2A
    str r4, [r0, #4]                     @ 0x08016E2C
    ldr r4, [r0, #8]                     @ 0x08016E2E
    ldr.w r2, .L_lit_08016fd8            @ 0x08016E30
    ands r4, r2                          @ 0x08016E34
    ldr r5, [r1, #0xc]                   @ 0x08016E36
    ldr r2, [r1, #8]                     @ 0x08016E38
    orrs r5, r2                          @ 0x08016E3A
    ldrb r2, [r1, #5]                    @ 0x08016E3C
    orrs.w r5, r5, r2, lsl #1            @ 0x08016E3E
    orrs r4, r5                          @ 0x08016E42
    str r4, [r0, #8]                     @ 0x08016E44
    ldr r2, [r0, #0x2c]                  @ 0x08016E46
    bics r2, r2, #0xf00000               @ 0x08016E48
    ldrb r1, [r1, #0x10]                 @ 0x08016E4C
    .inst.n 0x1E49              @ subs r1, r1, #1                  ; 0x08016E4E
    orrs r3, r1                          @ 0x08016E50
    uxtb r3, r3                          @ 0x08016E52
    orrs.w r2, r2, r3, lsl #20           @ 0x08016E54
    str r2, [r0, #0x2c]                  @ 0x08016E58
    pop {r4, r5}                         @ 0x08016E5A
    bx lr                                @ 0x08016E5C
@ [v31-audit] fn_08016e5e: AT32 BSP adc_enable (26 B): sets/clears ADC_CTRL2_ADCEN.
.global fn_08016e5e
.thumb_func
fn_08016e5e:
    movs r1, #0                          @ 0x08016E5E
    str r1, [r0]                         @ 0x08016E60
    movs r1, #0                          @ 0x08016E62
    strb r1, [r0, #4]                    @ 0x08016E64
    movs r1, #0                          @ 0x08016E66
    strb r1, [r0, #5]                    @ 0x08016E68
    movs r1, #0                          @ 0x08016E6A
    str r1, [r0, #8]                     @ 0x08016E6C
    movs r1, #0                          @ 0x08016E6E
    str r1, [r0, #0xc]                   @ 0x08016E70
    movs r1, #1                          @ 0x08016E72
    strb r1, [r0, #0x10]                 @ 0x08016E74
    bx lr                                @ 0x08016E76
@ [v31-audit] fn_08016e78: AT32 BSP adc_dma_mode_enable (26 B): sets/clears ADC_CTRL2_OCDMAEN.
.global fn_08016e78
.thumb_func
fn_08016e78:
    uxtb r1, r1                          @ 0x08016E78
    cmp r1, #0                           @ 0x08016E7A
    beq.n .L_08016e88                    @ 0x08016E7C
    ldr r1, [r0, #8]                     @ 0x08016E7E
    orrs r1, r1, #1                      @ 0x08016E80
    str r1, [r0, #8]                     @ 0x08016E84
    b.n .L_08016e90                      @ 0x08016E86
.L_08016e88:
    ldr r1, [r0, #8]                     @ 0x08016E88
    lsrs r1, r1, #1                      @ 0x08016E8A
    lsls r1, r1, #1                      @ 0x08016E8C
    str r1, [r0, #8]                     @ 0x08016E8E
.L_08016e90:
    bx lr                                @ 0x08016E90
@ [v31-audit] fn_08016e92: AT32 BSP adc_ordinary_software_trigger (26 B): starts/clears software ADC trigger.
.global fn_08016e92
.thumb_func
fn_08016e92:
    uxtb r1, r1                          @ 0x08016E92
    cmp r1, #0                           @ 0x08016E94
    beq.n .L_08016ea2                    @ 0x08016E96
    ldr r1, [r0, #8]                     @ 0x08016E98
    orrs r1, r1, #0x100                  @ 0x08016E9A
    str r1, [r0, #8]                     @ 0x08016E9E
    b.n .L_08016eaa                      @ 0x08016EA0
.L_08016ea2:
    ldr r1, [r0, #8]                     @ 0x08016EA2
    bics r1, r1, #0x100                  @ 0x08016EA4
    str r1, [r0, #8]                     @ 0x08016EA8
.L_08016eaa:
    bx lr                                @ 0x08016EAA
@ [v31-audit] fn_08016eac: AT32 BSP adc_calibration_init (10 B): resets ADC calibration.
.global fn_08016eac
.thumb_func
fn_08016eac:
    ldr r1, [r0, #8]                     @ 0x08016EAC
    orrs r1, r1, #8                      @ 0x08016EAE
    str r1, [r0, #8]                     @ 0x08016EB2
    bx lr                                @ 0x08016EB4
@ [v31-audit] fn_08016eb6: AT32 BSP adc_calibration_init_status_get (18 B): reads ADCALINIT status bit.
.global fn_08016eb6
.thumb_func
fn_08016eb6:
    movs r1, #0                          @ 0x08016EB6
    ldr r0, [r0, #8]                     @ 0x08016EB8
    lsls r0, r0, #0x1c                   @ 0x08016EBA
    bpl.n .L_08016ec2                    @ 0x08016EBC
    movs r0, #1                          @ 0x08016EBE
    b.n .L_08016ec4                      @ 0x08016EC0
.L_08016ec2:
    movs r0, #0                          @ 0x08016EC2
.L_08016ec4:
    uxtb r0, r0                          @ 0x08016EC4
    bx lr                                @ 0x08016EC6
@ [v31-audit] fn_08016ec8: AT32 BSP adc_calibration_start (10 B): starts ADC self-calibration.
.global fn_08016ec8
.thumb_func
fn_08016ec8:
    ldr r1, [r0, #8]                     @ 0x08016EC8
    orrs r1, r1, #4                      @ 0x08016ECA
    str r1, [r0, #8]                     @ 0x08016ECE
    bx lr                                @ 0x08016ED0
@ [v31-audit] fn_08016ed2: AT32 BSP adc_calibration_status_get (18 B): reads ADCAL status bit.
.global fn_08016ed2
.thumb_func
fn_08016ed2:
    movs r1, #0                          @ 0x08016ED2
    ldr r0, [r0, #8]                     @ 0x08016ED4
    lsls r0, r0, #0x1d                   @ 0x08016ED6
    bpl.n .L_08016ede                    @ 0x08016ED8
    movs r0, #1                          @ 0x08016EDA
    b.n .L_08016ee0                      @ 0x08016EDC
.L_08016ede:
    movs r0, #0                          @ 0x08016EDE
.L_08016ee0:
    uxtb r0, r0                          @ 0x08016EE0
    bx lr                                @ 0x08016EE2
@ [v31-audit] fn_08016ee4: AT32 BSP adc_ordinary_conversion_trigger_set (26 B): sets/clears ADC_CTRL2_OCTEN.
.global fn_08016ee4
.thumb_func
fn_08016ee4:
    uxtb r1, r1                          @ 0x08016EE4
    cmp r1, #0                           @ 0x08016EE6
    beq.n .L_08016ef4                    @ 0x08016EE8
    ldr r1, [r0, #8]                     @ 0x08016EEA
    orrs r1, r1, #0x500000               @ 0x08016EEC
    str r1, [r0, #8]                     @ 0x08016EF0
    b.n .L_08016efc                      @ 0x08016EF2
.L_08016ef4:
    ldr r1, [r0, #8]                     @ 0x08016EF4
    bics r1, r1, #0x500000               @ 0x08016EF6
    str r1, [r0, #8]                     @ 0x08016EFA
.L_08016efc:
    bx lr                                @ 0x08016EFC
@ [v31-audit] fn_08016efe: AT32 BSP adc_ordinary_channel_set (222 B): programs ADC channel sample time & rank.
.global fn_08016efe
.thumb_func
fn_08016efe:
    push {r4, r5, r6, r7}                @ 0x08016EFE
    movs r4, #0                          @ 0x08016F00
    movs r4, #0                          @ 0x08016F02
    movs r4, r1                          @ 0x08016F04
    uxtb r4, r4                          @ 0x08016F06
    cmp r4, #0xa                         @ 0x08016F08
    blt.n .L_08016f34                    @ 0x08016F0A
    ldr r5, [r0, #0xc]                   @ 0x08016F0C
    movs r6, #7                          @ 0x08016F0E
    subs.w r4, r1, #0xa                  @ 0x08016F10
    movs r7, #3                          @ 0x08016F14
    smulbb r4, r4, r7                    @ 0x08016F16
    lsls.w r4, r6, r4                    @ 0x08016F1A
    bics r5, r4                          @ 0x08016F1E
    uxtb r3, r3                          @ 0x08016F20
    subs.w r4, r1, #0xa                  @ 0x08016F22
    movs r6, #3                          @ 0x08016F26
    smulbb r4, r4, r6                    @ 0x08016F28
    lsls r3, r4                          @ 0x08016F2C
    orrs r3, r5                          @ 0x08016F2E
    str r3, [r0, #0xc]                   @ 0x08016F30
    b.n .L_08016f52                      @ 0x08016F32
.L_08016f34:
    ldr r5, [r0, #0x10]                  @ 0x08016F34
    movs r6, #7                          @ 0x08016F36
    movs r4, #3                          @ 0x08016F38
    smulbb r4, r1, r4                    @ 0x08016F3A
    lsls.w r4, r6, r4                    @ 0x08016F3E
    bics r5, r4                          @ 0x08016F42
    uxtb r3, r3                          @ 0x08016F44
    movs r4, #3                          @ 0x08016F46
    smulbb r4, r1, r4                    @ 0x08016F48
    lsls r3, r4                          @ 0x08016F4C
    orrs r3, r5                          @ 0x08016F4E
    str r3, [r0, #0x10]                  @ 0x08016F50
.L_08016f52:
    movs r3, r2                          @ 0x08016F52
    uxtb r3, r3                          @ 0x08016F54
    cmp r3, #7                           @ 0x08016F56
    bge.n .L_08016f7e                    @ 0x08016F58
    ldr r3, [r0, #0x34]                  @ 0x08016F5A
    movs r5, #0x1f                       @ 0x08016F5C
    subs r4, r2, #1                      @ 0x08016F5E
    movs r6, #5                          @ 0x08016F60
    smulbb r4, r4, r6                    @ 0x08016F62
    lsls.w r4, r5, r4                    @ 0x08016F66
    bics r3, r4                          @ 0x08016F6A
    uxtb r1, r1                          @ 0x08016F6C
    .inst.n 0x1E52              @ subs r2, r2, #1                  ; 0x08016F6E
    movs r4, #5                          @ 0x08016F70
    smulbb r2, r2, r4                    @ 0x08016F72
    lsls r1, r2                          @ 0x08016F76
    orrs r1, r3                          @ 0x08016F78
    str r1, [r0, #0x34]                  @ 0x08016F7A
    b.n .L_08016fce                      @ 0x08016F7C
.L_08016f7e:
    movs r3, r2                          @ 0x08016F7E
    uxtb r3, r3                          @ 0x08016F80
    cmp r3, #0xd                         @ 0x08016F82
    bge.n .L_08016faa                    @ 0x08016F84
    ldr r3, [r0, #0x30]                  @ 0x08016F86
    movs r5, #0x1f                       @ 0x08016F88
    subs r4, r2, #7                      @ 0x08016F8A
    movs r6, #5                          @ 0x08016F8C
    smulbb r4, r4, r6                    @ 0x08016F8E
    lsls.w r4, r5, r4                    @ 0x08016F92
    bics r3, r4                          @ 0x08016F96
    uxtb r1, r1                          @ 0x08016F98
    .inst.n 0x1FD2              @ subs r2, r2, #7                  ; 0x08016F9A
    movs r4, #5                          @ 0x08016F9C
    smulbb r2, r2, r4                    @ 0x08016F9E
    lsls r1, r2                          @ 0x08016FA2
    orrs r1, r3                          @ 0x08016FA4
    str r1, [r0, #0x30]                  @ 0x08016FA6
    b.n .L_08016fce                      @ 0x08016FA8
.L_08016faa:
    ldr r3, [r0, #0x2c]                  @ 0x08016FAA
    movs r5, #0x1f                       @ 0x08016FAC
    subs.w r4, r2, #0xd                  @ 0x08016FAE
    movs r6, #5                          @ 0x08016FB2
    smulbb r4, r4, r6                    @ 0x08016FB4
    lsls.w r4, r5, r4                    @ 0x08016FB8
    bics r3, r4                          @ 0x08016FBC
    uxtb r1, r1                          @ 0x08016FBE
    subs r2, #0xd                        @ 0x08016FC0
    movs r4, #5                          @ 0x08016FC2
    smulbb r2, r2, r4                    @ 0x08016FC4
    lsls r1, r2                          @ 0x08016FC8
    orrs r1, r3                          @ 0x08016FCA
    str r1, [r0, #0x2c]                  @ 0x08016FCC
.L_08016fce:
    pop {r4, r5, r6, r7}                 @ 0x08016FCE
    bx lr                                @ 0x08016FD0
    .p2alignw 2, 0x0000         @ align pool/data to 4 bytes
.L_lit_08016fd4:
    .word 0xFFF0FEFF                @ 0xFFF0FEFF
.L_lit_08016fd8:
    .word 0xFDF1F7FD                @ 0xFDF1F7FD
@ [v31-audit] fn_08016fdc: AT32 BSP usart_init (196 B): configures USART CTRL1/2/3 and computes BAUDR via fn_08016a42.
.global fn_08016fdc
.thumb_func
fn_08016fdc:
    push {r3, r4, r5, r6, lr}            @ 0x08016FDC
    sub sp, #0x14                        @ 0x08016FDE
    movs r5, r0                          @ 0x08016FE0
    movs r4, r1                          @ 0x08016FE2
    movs r0, #0                          @ 0x08016FE4
    movs r0, #0                          @ 0x08016FE6
    movs r0, #0                          @ 0x08016FE8
    movs r0, #0                          @ 0x08016FEA
    movs r0, #0                          @ 0x08016FEC
    ldrh r0, [r4, #0xc]                  @ 0x08016FEE
    cmp r0, #0                           @ 0x08016FF0
    movs r6, r5                          @ 0x08016FF2
    ldrh r1, [r5, #0x10]                 @ 0x08016FF4
    movw r0, #0xcfff                     @ 0x08016FF6
    ands r1, r0                          @ 0x08016FFA
    ldrh r0, [r4, #6]                    @ 0x08016FFC
    orrs r1, r0                          @ 0x08016FFE
    strh r1, [r5, #0x10]                 @ 0x08017000
    ldrh r1, [r5, #0xc]                  @ 0x08017002
    movw r0, #0xe9f3                     @ 0x08017004
    ands r1, r0                          @ 0x08017008
    ldrh r2, [r4, #4]                    @ 0x0801700A
    ldrh r0, [r4, #8]                    @ 0x0801700C
    orrs r2, r0                          @ 0x0801700E
    ldrh r0, [r4, #0xa]                  @ 0x08017010
    orrs r2, r0                          @ 0x08017012
    orrs r1, r2                          @ 0x08017014
    strh r1, [r5, #0xc]                  @ 0x08017016
    ldrh r1, [r5, #0x14]                 @ 0x08017018
    movw r0, #0xfcff                     @ 0x0801701A
    ands r1, r0                          @ 0x0801701E
    ldrh r0, [r4, #0xc]                  @ 0x08017020
    orrs r1, r0                          @ 0x08017022
    strh r1, [r5, #0x14]                 @ 0x08017024
    mov r0, sp                           @ 0x08017026
    bl fn_08016a42                       @ 0x08017028
    ldr.n r0, .L_lit_0801709c            @ 0x0801702C | HW/Fixed: USART1 base (31,250 bps MIDI to/from SAM2635) (0x40013800)
    cmp r6, r0                           @ 0x0801702E
    bne.n .L_08017036                    @ 0x08017030
    ldr r1, [sp, #0xc]                   @ 0x08017032
    b.n .L_08017038                      @ 0x08017034
.L_08017036:
    ldr r1, [sp, #8]                     @ 0x08017036
.L_08017038:
    ldrh r0, [r5, #0xc]                  @ 0x08017038
    lsls r0, r0, #0x10                   @ 0x0801703A
    bpl.n .L_0801704c                    @ 0x0801703C
    movs r0, #0x19                       @ 0x0801703E
    muls r1, r0, r1                      @ 0x08017040
    ldr r0, [r4]                         @ 0x08017042
    lsls r0, r0, #1                      @ 0x08017044
    udiv r2, r1, r0                      @ 0x08017046
    b.n .L_08017058                      @ 0x0801704A
.L_0801704c:
    movs r0, #0x19                       @ 0x0801704C
    muls r1, r0, r1                      @ 0x0801704E
    ldr r0, [r4]                         @ 0x08017050
    lsls r0, r0, #2                      @ 0x08017052
    udiv r2, r1, r0                      @ 0x08017054
.L_08017058:
    movs r0, #0x64                       @ 0x08017058
    udiv r1, r2, r0                      @ 0x0801705A
    lsls r1, r1, #4                      @ 0x0801705E
    movs r3, r1                          @ 0x08017060
    lsrs r3, r3, #4                      @ 0x08017062
    movs r0, #0x64                       @ 0x08017064
    mls r2, r0, r3, r2                   @ 0x08017066
    ldrh r0, [r5, #0xc]                  @ 0x0801706A
    lsls r0, r0, #0x10                   @ 0x0801706C
    bpl.n .L_08017082                    @ 0x0801706E
    lsls r0, r2, #3                      @ 0x08017070
    adds r0, #0x32                       @ 0x08017072
    movs r2, #0x64                       @ 0x08017074
    udiv r0, r0, r2                      @ 0x08017076
    ands r0, r0, #7                      @ 0x0801707A
    orrs r1, r0                          @ 0x0801707E
    b.n .L_08017092                      @ 0x08017080
.L_08017082:
    lsls r0, r2, #4                      @ 0x08017082
    adds r0, #0x32                       @ 0x08017084
    movs r2, #0x64                       @ 0x08017086
    udiv r0, r0, r2                      @ 0x08017088
    ands r0, r0, #0xf                    @ 0x0801708C
    orrs r1, r0                          @ 0x08017090
.L_08017092:
    strh r1, [r5, #8]                    @ 0x08017092
    add sp, #0x18                        @ 0x08017094
    pop {r4, r5, r6, pc}                 @ 0x08017096
    movs r0, r0                          @ 0x08017098
    .p2alignw 2, 0x0000         @ align pool/data to 4 bytes
.L_lit_0801709c:
    .word HW_USART1_BASE            @ HW/Fixed: USART1 base (31,250 bps MIDI to/from SAM2635) (0x40013800)
@ [v31-audit] fn_080170a0: AT32 BSP usart_enable (28 B): sets/clears USART_CTRL1_UEN.
.global fn_080170a0
.thumb_func
fn_080170a0:
    mov.w r1, #0x2580                    @ 0x080170A0
    str r1, [r0]                         @ 0x080170A4
    movs r1, #0                          @ 0x080170A6
    strh r1, [r0, #4]                    @ 0x080170A8
    movs r1, #0                          @ 0x080170AA
    strh r1, [r0, #6]                    @ 0x080170AC
    movs r1, #0                          @ 0x080170AE
    strh r1, [r0, #8]                    @ 0x080170B0
    movs r1, #0xc                        @ 0x080170B2
    strh r1, [r0, #0xa]                  @ 0x080170B4
    movs r1, #0                          @ 0x080170B6
    strh r1, [r0, #0xc]                  @ 0x080170B8
    bx lr                                @ 0x080170BA
@ [v31-audit] fn_080170bc: AT32 BSP usart_dma_transmitter_enable (28 B): sets/clears USART_CTRL3_DMATEN.
.global fn_080170bc
.thumb_func
fn_080170bc:
    uxtb r1, r1                          @ 0x080170BC
    cmp r1, #0                           @ 0x080170BE
    beq.n .L_080170cc                    @ 0x080170C0
    ldrh r1, [r0, #0xc]                  @ 0x080170C2
    orrs r1, r1, #0x2000                 @ 0x080170C4
    strh r1, [r0, #0xc]                  @ 0x080170C8
    b.n .L_080170d6                      @ 0x080170CA
.L_080170cc:
    ldrh r2, [r0, #0xc]                  @ 0x080170CC
    movw r1, #0xdfff                     @ 0x080170CE
    ands r2, r1                          @ 0x080170D2
    strh r2, [r0, #0xc]                  @ 0x080170D4
.L_080170d6:
    bx lr                                @ 0x080170D6
@ [v31-audit] fn_080170d8: AT32 BSP usart_interrupt_enable (84 B): sets/clears USART interrupt enable bit.
.global fn_080170d8
.thumb_func
fn_080170d8:
    push {r4}                            @ 0x080170D8
    movs r3, #0                          @ 0x080170DA
    movs r3, #0                          @ 0x080170DC
    movs r3, #0                          @ 0x080170DE
    movs r3, #0                          @ 0x080170E0
    movs r3, r1                          @ 0x080170E2
    movw r4, #0x96a                      @ 0x080170E4
    uxth r3, r3                          @ 0x080170E8
    cmp r3, r4                           @ 0x080170EA
    movs r3, r1                          @ 0x080170EC
    uxtb r3, r3                          @ 0x080170EE
    lsrs r3, r3, #5                      @ 0x080170F0
    uxtb r3, r3                          @ 0x080170F2
    uxth r1, r1                          @ 0x080170F4
    ands r1, r1, #0x1f                   @ 0x080170F6
    movs r4, #1                          @ 0x080170FA
    lsls.w r1, r4, r1                    @ 0x080170FC
    cmp r3, #1                           @ 0x08017100
    bne.n .L_08017108                    @ 0x08017102
    adds r0, #0xc                        @ 0x08017104
    b.n .L_08017112                      @ 0x08017106
.L_08017108:
    cmp r3, #2                           @ 0x08017108
    bne.n .L_08017110                    @ 0x0801710A
    adds r0, #0x10                       @ 0x0801710C
    b.n .L_08017112                      @ 0x0801710E
.L_08017110:
    adds r0, #0x14                       @ 0x08017110
.L_08017112:
    uxtb r2, r2                          @ 0x08017112
    cmp r2, #0                           @ 0x08017114
    beq.n .L_08017120                    @ 0x08017116
    ldr r2, [r0]                         @ 0x08017118
    orrs r1, r2                          @ 0x0801711A
    str r1, [r0]                         @ 0x0801711C
    b.n .L_08017128                      @ 0x0801711E
.L_08017120:
    ldr r2, [r0]                         @ 0x08017120
    bics.w r1, r2, r1                    @ 0x08017122
    str r1, [r0]                         @ 0x08017126
.L_08017128:
    pop {r4}                             @ 0x08017128
    bx lr                                @ 0x0801712A
@ [v31-audit] fn_0801712c: AT32 BSP usart_flag_get (24 B): tests USART->sts flag.
.global fn_0801712c
.thumb_func
fn_0801712c:
    uxtb r2, r2                          @ 0x0801712C
    cmp r2, #0                           @ 0x0801712E
    beq.n .L_0801713a                    @ 0x08017130
    ldrh r2, [r0, #0x14]                 @ 0x08017132
    orrs r1, r2                          @ 0x08017134
    strh r1, [r0, #0x14]                 @ 0x08017136
    b.n .L_08017142                      @ 0x08017138
.L_0801713a:
    ldrh r2, [r0, #0x14]                 @ 0x0801713A
    bics.w r1, r2, r1                    @ 0x0801713C
    strh r1, [r0, #0x14]                 @ 0x08017140
.L_08017142:
    bx lr                                @ 0x08017142
@ [v31-audit] fn_08017144: AT32 BSP usart_data_receive (8 B): reads 9-bit USART->dt.
.global fn_08017144
.thumb_func
fn_08017144:
    ldrh r0, [r0, #4]                    @ 0x08017144
    lsls r0, r0, #0x17                   @ 0x08017146
    lsrs r0, r0, #0x17                   @ 0x08017148
    bx lr                                @ 0x0801714A
@ [v31-audit] fn_0801714c: AT32 BSP usart_interrupt_flag_get (100 B): checks USART interrupt enable + status.
.global fn_0801714c
.thumb_func
fn_0801714c:
    push {r4}                            @ 0x0801714C
    movs r2, #0                          @ 0x0801714E
    movs r2, #0                          @ 0x08017150
    movs r2, #0                          @ 0x08017152
    movs r2, #0                          @ 0x08017154
    movs r2, r1                          @ 0x08017156
    movw r3, #0x96a                      @ 0x08017158
    uxth r2, r2                          @ 0x0801715C
    cmp r2, r3                           @ 0x0801715E
    movs r3, r1                          @ 0x08017160
    uxtb r3, r3                          @ 0x08017162
    lsrs r3, r3, #5                      @ 0x08017164
    uxtb r3, r3                          @ 0x08017166
    movs r2, r1                          @ 0x08017168
    uxth r2, r2                          @ 0x0801716A
    ands r2, r2, #0x1f                   @ 0x0801716C
    movs r4, #1                          @ 0x08017170
    lsls.w r2, r4, r2                    @ 0x08017172
    cmp r3, #1                           @ 0x08017176
    bne.n .L_08017180                    @ 0x08017178
    ldrh r3, [r0, #0xc]                  @ 0x0801717A
    ands r2, r3                          @ 0x0801717C
    b.n .L_0801718e                      @ 0x0801717E
.L_08017180:
    cmp r3, #2                           @ 0x08017180
    bne.n .L_0801718a                    @ 0x08017182
    ldrh r3, [r0, #0x10]                 @ 0x08017184
    ands r2, r3                          @ 0x08017186
    b.n .L_0801718e                      @ 0x08017188
.L_0801718a:
    ldrh r3, [r0, #0x14]                 @ 0x0801718A
    ands r2, r3                          @ 0x0801718C
.L_0801718e:
    uxth r1, r1                          @ 0x0801718E
    lsrs r1, r1, #8                      @ 0x08017190
    uxth r1, r1                          @ 0x08017192
    lsls.w r1, r4, r1                    @ 0x08017194
    ldrh r0, [r0]                        @ 0x08017198
    ands r1, r0                          @ 0x0801719A
    cmp r2, #0                           @ 0x0801719C
    beq.n .L_080171a8                    @ 0x0801719E
    cmp r1, #0                           @ 0x080171A0
    beq.n .L_080171a8                    @ 0x080171A2
    movs r0, #1                          @ 0x080171A4
    b.n .L_080171aa                      @ 0x080171A6
.L_080171a8:
    movs r0, #0                          @ 0x080171A8
.L_080171aa:
    uxtb r0, r0                          @ 0x080171AA
    pop {r4}                             @ 0x080171AC
    bx lr                                @ 0x080171AE

@ ---- FLASH_Unlock (stock 0x080171B0) ----
@ Write FLASH_KEY1 / FLASH_KEY2 to HW_FLASH_UNLOCK
.global FLASH_Unlock
.thumb_func
FLASH_Unlock:
    ldr.w r0, .L_lit_0801750c            @ 0x080171B0 | HW/Fixed: FLASH bank 1 unlock register (KEY1=0x45670123, KEY2=0xCDEF89AB) (0x40022004)
    ldr.w r1, .L_lit_08017510            @ 0x080171B4 | FLASH_KEY1
    str r1, [r0]                         @ 0x080171B8
    ldr.w r1, .L_lit_08017514            @ 0x080171BA | FLASH_KEY2
    str r1, [r0]                         @ 0x080171BE
    bx lr                                @ 0x080171C0
@ [v31-audit] fn_080171c2: AT32 BSP FLASH_Lock (14 B): sets FLASH_CTRL_OPLK.
.global fn_080171c2
.thumb_func
fn_080171c2:
    ldr.w r0, .L_lit_08017518            @ 0x080171C2 | HW/Fixed: FLASH control register (PG=1, PER=2, STRT=0x40, LOCK=0x80) (0x40022010)
    ldr r1, [r0]                         @ 0x080171C6
    orrs r1, r1, #0x80                   @ 0x080171C8
    str r1, [r0]                         @ 0x080171CC
    bx lr                                @ 0x080171CE

@ ---- FLASH_ErasePage (stock 0x080171D0) ----
@ Erase 1 KiB Flash page (reads 32-bit SYSMEM_FLASH_SIZE @ 0x1FFFF7E0)
.global FLASH_ErasePage
.thumb_func
FLASH_ErasePage:
    push {r3, r4, r5, lr}                @ 0x080171D0
    movs r4, r0                          @ 0x080171D2
    movs r0, #4                          @ 0x080171D4
    ldr.w r1, .L_lit_0801751c            @ 0x080171D6 | HW/Fixed: Option-byte / unlock magic prefix (0x1FFFAC00)
    subs r1, r4, r1                      @ 0x080171DA
    cmp.w r1, #0x4800                    @ 0x080171DC
    bhs.n .L_0801721c                    @ 0x080171E0
    movs.w r0, #0x10000000               @ 0x080171E2
    bl fn_080174ba                       @ 0x080171E6
    movs r1, r0                          @ 0x080171EA
    uxtb r1, r1                          @ 0x080171EC
    cmp r1, #4                           @ 0x080171EE
    bne.n .L_0801721c                    @ 0x080171F0
    ldr.w r5, .L_lit_08017518            @ 0x080171F2 | HW/Fixed: FLASH control register (PG=1, PER=2, STRT=0x40, LOCK=0x80) (0x40022010)
    ldr r0, [r5]                         @ 0x080171F6
    orrs r0, r0, #2                      @ 0x080171F8
    str r0, [r5]                         @ 0x080171FC
    ldr.w r0, .L_lit_08017520            @ 0x080171FE | HW/Fixed: FLASH target address register (0x40022014)
    str r4, [r0]                         @ 0x08017202
    ldr r0, [r5]                         @ 0x08017204
    orrs r0, r0, #0x40                   @ 0x08017206
    str r0, [r5]                         @ 0x0801720A
    movs.w r0, #0x10000000               @ 0x0801720C
    bl fn_080174ba                       @ 0x08017210
    ldr r1, [r5]                         @ 0x08017214
    bics r1, r1, #2                      @ 0x08017216
    str r1, [r5]                         @ 0x0801721A
.L_0801721c:
    ldr.w r1, .L_lit_08017524            @ 0x0801721C | HW/Fixed: AT32F415 internal Flash size in KiB (u32 read -> 128) (0x1FFFF7E0)
    ldr r2, [r1]                         @ 0x08017220
    mov.w r3, #0x400                     @ 0x08017222
    mvns r1, #0xf8000000                 @ 0x08017226
    mla r2, r3, r2, r1                   @ 0x0801722A
    cmp r2, r4                           @ 0x0801722E
    blo.n .L_0801726c                    @ 0x08017230
    movs.w r0, #0x10000000               @ 0x08017232
    bl fn_080174ba                       @ 0x08017236 (v00.31 D1: deduplicated from fn_080174e2)
    movs r1, r0                          @ 0x0801723A
    uxtb r1, r1                          @ 0x0801723C
    cmp r1, #4                           @ 0x0801723E
    bne.n .L_0801726c                    @ 0x08017240
    ldr.w r5, .L_lit_08017518            @ 0x08017242 | HW/Fixed: FLASH control register (PG=1, PER=2, STRT=0x40, LOCK=0x80) (0x40022010)
    ldr r0, [r5]                         @ 0x08017246
    orrs r0, r0, #2                      @ 0x08017248
    str r0, [r5]                         @ 0x0801724C
    ldr.w r0, .L_lit_08017520            @ 0x0801724E | HW/Fixed: FLASH target address register (0x40022014)
    str r4, [r0]                         @ 0x08017252
    ldr r0, [r5]                         @ 0x08017254
    orrs r0, r0, #0x40                   @ 0x08017256
    str r0, [r5]                         @ 0x0801725A
    movs.w r0, #0x10000000               @ 0x0801725C
    bl fn_080174ba                       @ 0x08017260 (v00.31 D1: deduplicated from fn_080174e2)
    ldr r1, [r5]                         @ 0x08017264
    bics r1, r1, #2                      @ 0x08017266
    str r1, [r5]                         @ 0x0801726A
.L_0801726c:
    uxtb r0, r0                          @ 0x0801726C
    pop {r1, r4, r5, pc}                 @ 0x0801726E
@ [v31-audit] fn_08017270: AT32 BSP FLASH_ReadOutProtection_Set (152 B): unlocks USD and programs access protection byte.
.global fn_08017270
.thumb_func
fn_08017270:
    push {r3, r4, r5, lr}                @ 0x08017270
    movs r4, #0xa5                       @ 0x08017272
    movs r0, #4                          @ 0x08017274
    bl fn_08017474                       @ 0x08017276
    cmp r0, #0                           @ 0x0801727A
    beq.n .L_08017280                    @ 0x0801727C
    movs r4, #0                          @ 0x0801727E
.L_08017280:
    movs.w r0, #0x10000000               @ 0x08017280
    bl fn_080174ba                       @ 0x08017284
    movs r1, r0                          @ 0x08017288
    uxtb r1, r1                          @ 0x0801728A
    cmp r1, #4                           @ 0x0801728C
    bne.n .L_08017304                    @ 0x0801728E
    ldr.w r0, .L_lit_08017528            @ 0x08017290 | HW/Fixed: FLASH USD unlock register (0x40022008)
    ldr.w r1, .L_lit_08017510            @ 0x08017294 | FLASH_KEY1
    str r1, [r0]                         @ 0x08017298
    ldr.w r1, .L_lit_08017514            @ 0x0801729A | FLASH_KEY2
    str r1, [r0]                         @ 0x0801729E
    ldr.w r5, .L_lit_08017518            @ 0x080172A0 | HW/Fixed: FLASH control register (PG=1, PER=2, STRT=0x40, LOCK=0x80) (0x40022010)
    ldr r0, [r5]                         @ 0x080172A4
    orrs r0, r0, #0x20                   @ 0x080172A6
    str r0, [r5]                         @ 0x080172AA
    ldr r0, [r5]                         @ 0x080172AC
    orrs r0, r0, #0x40                   @ 0x080172AE
    str r0, [r5]                         @ 0x080172B2
    movs.w r0, #0x10000000               @ 0x080172B4
    bl fn_080174ba                       @ 0x080172B8
    movs r1, r0                          @ 0x080172BC
    uxtb r1, r1                          @ 0x080172BE
    cmp r1, #4                           @ 0x080172C0
    bne.n .L_080172f4                    @ 0x080172C2
    ldr r0, [r5]                         @ 0x080172C4
    bics r0, r0, #0x20                   @ 0x080172C6
    str r0, [r5]                         @ 0x080172CA
    ldr r0, [r5]                         @ 0x080172CC
    orrs r0, r0, #0x10                   @ 0x080172CE
    str r0, [r5]                         @ 0x080172D2
    ldr.w r0, .L_lit_0801752c            @ 0x080172D4 | HW/Fixed: User System Data (Option Bytes base) (0x1FFFF800)
    strh r4, [r0]                        @ 0x080172D8
    mov.w r0, #0xf000                    @ 0x080172DA
    bl fn_080174ba                       @ 0x080172DE
    movs r1, r0                          @ 0x080172E2
    uxtb r1, r1                          @ 0x080172E4
    cmp r1, #5                           @ 0x080172E6
    beq.n .L_08017304                    @ 0x080172E8
    ldr r1, [r5]                         @ 0x080172EA
    bics r1, r1, #0x10                   @ 0x080172EC
    str r1, [r5]                         @ 0x080172F0
    b.n .L_08017304                      @ 0x080172F2
.L_080172f4:
    movs r1, r0                          @ 0x080172F4
    uxtb r1, r1                          @ 0x080172F6
    cmp r1, #5                           @ 0x080172F8
    beq.n .L_08017304                    @ 0x080172FA
    ldr r1, [r5]                         @ 0x080172FC
    bics r1, r1, #0x10                   @ 0x080172FE
    str r1, [r5]                         @ 0x08017302
.L_08017304:
    uxtb r0, r0                          @ 0x08017304
    pop {r1, r4, r5, pc}                 @ 0x08017306

@ ---- FLASH_ProgramWord (stock 0x08017308) ----
@ Program 32-bit word to Flash
.global FLASH_ProgramWord
.thumb_func
FLASH_ProgramWord:
    push {r2, r3, r4, r5, r6, lr}        @ 0x08017308
    movs r4, r0                          @ 0x0801730A
    movs r5, r1                          @ 0x0801730C
    movs r0, #4                          @ 0x0801730E
    movs r1, #0                          @ 0x08017310
    str r1, [sp]                         @ 0x08017312
    ldr.w r1, .L_lit_0801751c            @ 0x08017314 | HW/Fixed: Option-byte / unlock magic prefix (0x1FFFAC00)
    subs r1, r4, r1                      @ 0x08017318
    cmp.w r1, #0x4800                    @ 0x0801731A
    bhs.n .L_0801734e                    @ 0x0801731E
    mov.w r0, #0xf000                    @ 0x08017320
    bl fn_080174ba                       @ 0x08017324
    movs r1, r0                          @ 0x08017328
    uxtb r1, r1                          @ 0x0801732A
    cmp r1, #4                           @ 0x0801732C
    bne.n .L_0801734e                    @ 0x0801732E
    ldr.w r6, .L_lit_08017518            @ 0x08017330 | HW/Fixed: FLASH control register (PG=1, PER=2, STRT=0x40, LOCK=0x80) (0x40022010)
    ldr r0, [r6]                         @ 0x08017334
    orrs r0, r0, #1                      @ 0x08017336
    str r0, [r6]                         @ 0x0801733A
    str r5, [r4]                         @ 0x0801733C
    mov.w r0, #0xf000                    @ 0x0801733E
    bl fn_080174ba                       @ 0x08017342
    ldr r1, [r6]                         @ 0x08017346
    lsrs r1, r1, #1                      @ 0x08017348
    lsls r1, r1, #1                      @ 0x0801734A
    str r1, [r6]                         @ 0x0801734C
.L_0801734e:
    ldr.w r1, .L_lit_08017524            @ 0x0801734E | HW/Fixed: AT32F415 internal Flash size in KiB (u32 read -> 128) (0x1FFFF7E0)
    ldr r2, [r1]                         @ 0x08017352
    mov.w r3, #0x400                     @ 0x08017354
    mvns r1, #0xf8000000                 @ 0x08017358
    mla r2, r3, r2, r1                   @ 0x0801735C
    cmp r2, r4                           @ 0x08017360
    blo.n .L_08017392                    @ 0x08017362
    mov.w r0, #0xf000                    @ 0x08017364
    bl fn_080174ba                       @ 0x08017368 (v00.31 D1: deduplicated from fn_080174e2)
    movs r1, r0                          @ 0x0801736C
    uxtb r1, r1                          @ 0x0801736E
    cmp r1, #4                           @ 0x08017370
    bne.n .L_08017392                    @ 0x08017372
    ldr.w r6, .L_lit_08017518            @ 0x08017374 | HW/Fixed: FLASH control register (PG=1, PER=2, STRT=0x40, LOCK=0x80) (0x40022010)
    ldr r0, [r6]                         @ 0x08017378
    orrs r0, r0, #1                      @ 0x0801737A
    str r0, [r6]                         @ 0x0801737E
    str r5, [r4]                         @ 0x08017380
    mov.w r0, #0xf000                    @ 0x08017382
    bl fn_080174ba                       @ 0x08017386
    ldr r1, [r6]                         @ 0x0801738A
    lsrs r1, r1, #1                      @ 0x0801738C
    lsls r1, r1, #1                      @ 0x0801738E
    str r1, [r6]                         @ 0x08017390
.L_08017392:
    uxtb r0, r0                          @ 0x08017392
    pop {r1, r2, r4, r5, r6, pc}         @ 0x08017394
@ [v31-audit] fn_08017396: AT32 BSP FLASH_ProgramHalfWord (138 B): programs 16-bit halfword into Bank 1/2 Flash.
.global fn_08017396
.thumb_func
fn_08017396:
    push {r4, r5, r6, lr}                @ 0x08017396
    movs r4, r0                          @ 0x08017398
    movs r5, r1                          @ 0x0801739A
    movs r0, #4                          @ 0x0801739C
    ldr.w r1, .L_lit_0801751c            @ 0x0801739E | HW/Fixed: Option-byte / unlock magic prefix (0x1FFFAC00)
    subs r1, r4, r1                      @ 0x080173A2
    cmp.w r1, #0x4800                    @ 0x080173A4
    bhs.n .L_080173d8                    @ 0x080173A8
    mov.w r0, #0xf000                    @ 0x080173AA
    bl fn_080174ba                       @ 0x080173AE
    movs r1, r0                          @ 0x080173B2
    uxtb r1, r1                          @ 0x080173B4
    cmp r1, #4                           @ 0x080173B6
    bne.n .L_080173d8                    @ 0x080173B8
    ldr.w r6, .L_lit_08017518            @ 0x080173BA | HW/Fixed: FLASH control register (PG=1, PER=2, STRT=0x40, LOCK=0x80) (0x40022010)
    ldr r0, [r6]                         @ 0x080173BE
    orrs r0, r0, #1                      @ 0x080173C0
    str r0, [r6]                         @ 0x080173C4
    strh r5, [r4]                        @ 0x080173C6
    mov.w r0, #0xf000                    @ 0x080173C8
    bl fn_080174ba                       @ 0x080173CC
    ldr r1, [r6]                         @ 0x080173D0
    lsrs r1, r1, #1                      @ 0x080173D2
    lsls r1, r1, #1                      @ 0x080173D4
    str r1, [r6]                         @ 0x080173D6
.L_080173d8:
    ldr.w r1, .L_lit_08017524            @ 0x080173D8 | HW/Fixed: AT32F415 internal Flash size in KiB (u32 read -> 128) (0x1FFFF7E0)
    ldr r2, [r1]                         @ 0x080173DC
    mov.w r3, #0x400                     @ 0x080173DE
    mvns r1, #0xf8000000                 @ 0x080173E2
    mla r2, r3, r2, r1                   @ 0x080173E6
    cmp r2, r4                           @ 0x080173EA
    blo.n .L_0801741c                    @ 0x080173EC
    mov.w r0, #0xf000                    @ 0x080173EE
    bl fn_080174ba                       @ 0x080173F2 (v00.31 D1: deduplicated from fn_080174e2)
    movs r1, r0                          @ 0x080173F6
    uxtb r1, r1                          @ 0x080173F8
    cmp r1, #4                           @ 0x080173FA
    bne.n .L_0801741c                    @ 0x080173FC
    ldr.w r6, .L_lit_08017518            @ 0x080173FE | HW/Fixed: FLASH control register (PG=1, PER=2, STRT=0x40, LOCK=0x80) (0x40022010)
    ldr r0, [r6]                         @ 0x08017402
    orrs r0, r0, #1                      @ 0x08017404
    str r0, [r6]                         @ 0x08017408
    strh r5, [r4]                        @ 0x0801740A
    mov.w r0, #0xf000                    @ 0x0801740C
    bl fn_080174ba                       @ 0x08017410 (v00.31 D1: deduplicated from fn_080174e2)
    ldr r1, [r6]                         @ 0x08017414
    lsrs r1, r1, #1                      @ 0x08017416
    lsls r1, r1, #1                      @ 0x08017418
    str r1, [r6]                         @ 0x0801741A
.L_0801741c:
    uxtb r0, r0                          @ 0x0801741C
    pop {r4, r5, r6, pc}                 @ 0x0801741E
@ [v31-audit] fn_08017420: AT32 BSP FLASH_ProgramUserSystemData (84 B): unlocks USD and programs 16-bit option halfword.
.global fn_08017420
.thumb_func
fn_08017420:
    push {r4, r5, r6, lr}                @ 0x08017420
    movs r4, r0                          @ 0x08017422
    movs r5, r1                          @ 0x08017424
    movs r0, #4                          @ 0x08017426
    mov.w r0, #0xf000                    @ 0x08017428
    bl fn_080174ba                       @ 0x0801742C
    movs r1, r0                          @ 0x08017430
    uxtb r1, r1                          @ 0x08017432
    cmp r1, #4                           @ 0x08017434
    bne.n .L_08017470                    @ 0x08017436
    ldr.w r0, .L_lit_08017528            @ 0x08017438 | HW/Fixed: FLASH USD unlock register (0x40022008)
    ldr.w r1, .L_lit_08017510            @ 0x0801743C | FLASH_KEY1
    str r1, [r0]                         @ 0x08017440
    ldr.w r1, .L_lit_08017514            @ 0x08017442 | FLASH_KEY2
    str r1, [r0]                         @ 0x08017446
    ldr.w r6, .L_lit_08017518            @ 0x08017448 | HW/Fixed: FLASH control register (PG=1, PER=2, STRT=0x40, LOCK=0x80) (0x40022010)
    ldr r0, [r6]                         @ 0x0801744C
    orrs r0, r0, #0x10                   @ 0x0801744E
    str r0, [r6]                         @ 0x08017452
    uxtb r5, r5                          @ 0x08017454
    strh r5, [r4]                        @ 0x08017456
    mov.w r0, #0xf000                    @ 0x08017458
    bl fn_080174ba                       @ 0x0801745C
    movs r1, r0                          @ 0x08017460
    uxtb r1, r1                          @ 0x08017462
    cmp r1, #5                           @ 0x08017464
    beq.n .L_08017470                    @ 0x08017466
    ldr r1, [r6]                         @ 0x08017468
    bics r1, r1, #0x10                   @ 0x0801746A
    str r1, [r6]                         @ 0x0801746E
.L_08017470:
    uxtb r0, r0                          @ 0x08017470
    pop {r4, r5, r6, pc}                 @ 0x08017472
@ [v31-audit] fn_08017474: AT32 BSP FLASH_GetReadOutProtectionStatus (22 B): checks FAP readout protection status bit.
.global fn_08017474
.thumb_func
fn_08017474:
    movs r0, #0                          @ 0x08017474
    ldr.w r0, .L_lit_08017530            @ 0x08017476 | HW/Fixed: FLASH USD status / option bits (0x4002201C)
    ldr r0, [r0]                         @ 0x0801747A
    lsls r0, r0, #0x1e                   @ 0x0801747C
    bpl.n .L_08017484                    @ 0x0801747E
    movs r0, #1                          @ 0x08017480
    b.n .L_08017486                      @ 0x08017482
.L_08017484:
    movs r0, #0                          @ 0x08017484
.L_08017486:
    uxtb r0, r0                          @ 0x08017486
    bx lr                                @ 0x08017488
@ [v31-audit] fn_0801748a: AT32 BSP FLASH_ClearFlag (8 B): clears Flash status flags in HW_FLASH_STS.
.global fn_0801748a
.thumb_func
fn_0801748a:
    ldr.w r1, .L_lit_08017534            @ 0x0801748A | HW/Fixed: FLASH status register (0x4002200C)
    str r0, [r1]                         @ 0x0801748E
    bx lr                                @ 0x08017490
@ [v31-audit] fn_08017492: AT32 BSP FLASH_GetBank1Status (40 B): decodes HW_FLASH_STS into status enum.
.global fn_08017492
.thumb_func
fn_08017492:
    movs r0, #4                          @ 0x08017492
    ldr.n r0, .L_lit_08017534            @ 0x08017494 | HW/Fixed: FLASH status register (0x4002200C)
    ldr r1, [r0]                         @ 0x08017496
    lsls r1, r1, #0x1f                   @ 0x08017498
    bpl.n .L_080174a0                    @ 0x0801749A
    movs r0, #1                          @ 0x0801749C
    b.n .L_080174b6                      @ 0x0801749E
.L_080174a0:
    ldr r1, [r0]                         @ 0x080174A0
    lsls r1, r1, #0x1d                   @ 0x080174A2
    bpl.n .L_080174aa                    @ 0x080174A4
    movs r0, #2                          @ 0x080174A6
    b.n .L_080174b6                      @ 0x080174A8
.L_080174aa:
    ldr r0, [r0]                         @ 0x080174AA
    lsls r0, r0, #0x1b                   @ 0x080174AC
    bpl.n .L_080174b4                    @ 0x080174AE
    movs r0, #3                          @ 0x080174B0
    b.n .L_080174b6                      @ 0x080174B2
.L_080174b4:
    movs r0, #4                          @ 0x080174B4
.L_080174b6:
    uxtb r0, r0                          @ 0x080174B6
    bx lr                                @ 0x080174B8
@ [v31-audit] fn_080174ba: AT32 BSP FLASH_WaitForLastOperation (40 B): polls fn_08017492 until non-BUSY (Bank 1).
.global fn_080174ba
.thumb_func
fn_080174ba:
    push {r4, lr}                        @ 0x080174BA
    movs r4, r0                          @ 0x080174BC
    movs r0, #4                          @ 0x080174BE
    bl fn_08017492                       @ 0x080174C0
    b.n .L_080174cc                      @ 0x080174C4
.L_080174c6:
    bl fn_08017492                       @ 0x080174C6
    .inst.n 0x1E64              @ subs r4, r4, #1                  ; 0x080174CA
.L_080174cc:
    movs r1, r0                          @ 0x080174CC
    uxtb r1, r1                          @ 0x080174CE
    cmp r1, #1                           @ 0x080174D0
    bne.n .L_080174d8                    @ 0x080174D2
    cmp r4, #0                           @ 0x080174D4
    bne.n .L_080174c6                    @ 0x080174D6
.L_080174d8:
    cmp r4, #0                           @ 0x080174D8
    bne.n .L_080174de                    @ 0x080174DA
    movs r0, #5                          @ 0x080174DC
.L_080174de:
    uxtb r0, r0                          @ 0x080174DE
    pop {r4, pc}                         @ 0x080174E0
@ fn_080174e2 (FLASH_WaitForLastBank2Operation, 40 B duplicate of fn_080174ba) removed in v00.31 (D1); shared literal pool retained below.
    .p2alignw 2, 0x0000         @ align pool/data to 4 bytes
.L_lit_0801750c:
    .word HW_FLASH_UNLOCK           @ HW/Fixed: FLASH bank 1 unlock register (KEY1=0x45670123, KEY2=0xCDEF89AB) (0x40022004)
.L_lit_08017510:
    .word 0x45670123                @ FLASH_KEY1
.L_lit_08017514:
    .word 0xCDEF89AB                @ FLASH_KEY2
.L_lit_08017518:
    .word HW_FLASH_CTRL             @ HW/Fixed: FLASH control register (PG=1, PER=2, STRT=0x40, LOCK=0x80) (0x40022010)
.L_lit_0801751c:
    .word FLASH_OB_KEY1             @ HW/Fixed: Option-byte / unlock magic prefix (0x1FFFAC00)
.L_lit_08017520:
    .word HW_FLASH_ADDR             @ HW/Fixed: FLASH target address register (0x40022014)
.L_lit_08017524:
    .word SYSMEM_FLASH_SIZE         @ HW/Fixed: AT32F415 internal Flash size in KiB (u32 read -> 128) (0x1FFFF7E0)
.L_lit_08017528:
    .word HW_FLASH_USD_UNLOCK       @ HW/Fixed: FLASH USD unlock register (0x40022008)
.L_lit_0801752c:
    .word USD_BASE                  @ HW/Fixed: User System Data (Option Bytes base) (0x1FFFF800)
.L_lit_08017530:
    .word HW_FLASH_USD_STS          @ HW/Fixed: FLASH USD status / option bits (0x4002201C)
.L_lit_08017534:
    .word HW_FLASH_STS              @ HW/Fixed: FLASH status register (0x4002200C)
@ [v31-audit] fn_08017538: usbd_ctrl_send (44 B): starts EP0 Control IN data stage.
.global fn_08017538
.thumb_func
fn_08017538:
    push {r4, lr}                        @ 0x08017538
    movs r3, r2                          @ 0x0801753A
    movs r4, #0                          @ 0x0801753C
    movs r2, r3                          @ 0x0801753E
    uxth r2, r2                          @ 0x08017540
    str.w r2, [r0, #0x13c]               @ 0x08017542
    movs r2, r3                          @ 0x08017546
    uxth r2, r2                          @ 0x08017548
    str.w r2, [r0, #0x138]               @ 0x0801754A
    movs r2, #2                          @ 0x0801754E
    strb.w r2, [r0, #0x111]              @ 0x08017550
    uxth r3, r3                          @ 0x08017554
    movs r2, r1                          @ 0x08017556
    movs r1, #0                          @ 0x08017558
    bl fn_080146ac                       @ 0x0801755A
    movs r0, r4                          @ 0x0801755E
    uxtb r0, r0                          @ 0x08017560
    pop {r4, pc}                         @ 0x08017562
@ [v31-audit] fn_08017564: usbd_ctrl_send_status (22 B): sends 0-byte ZLP Status IN on EP0.
.global fn_08017564
.thumb_func
fn_08017564:
    push {r4, lr}                        @ 0x08017564
    movs r3, r2                          @ 0x08017566
    movs r4, #0                          @ 0x08017568
    uxth r3, r3                          @ 0x0801756A
    movs r2, r1                          @ 0x0801756C
    movs r1, #0                          @ 0x0801756E
    bl fn_080146ac                       @ 0x08017570
    movs r0, r4                          @ 0x08017574
    uxtb r0, r0                          @ 0x08017576
    pop {r4, pc}                         @ 0x08017578
@ [v31-audit] fn_0801757a: usbd_ctrl_recv_status (22 B): arms 0-byte ZLP Status OUT on EP0.
.global fn_0801757a
.thumb_func
fn_0801757a:
    push {r4, lr}                        @ 0x0801757A
    movs r3, r2                          @ 0x0801757C
    movs r4, #0                          @ 0x0801757E
    uxth r3, r3                          @ 0x08017580
    movs r2, r1                          @ 0x08017582
    movs r1, #0                          @ 0x08017584
    bl usbd_ept_recv                     @ 0x08017586 | Arm OUT endpoint RX buffer [M3/M4 HLE hook]
    movs r0, r4                          @ 0x0801758A
    uxtb r0, r0                          @ 0x0801758C
    pop {r4, pc}                         @ 0x0801758E
@ [v31-audit] fn_08017590: usbd_ctrl_continue_send (36 B): continues multi-packet EP0 Control IN.
.global fn_08017590
.thumb_func
fn_08017590:
    push {r3, r4, r5, lr}                @ 0x08017590
    movs r4, r0                          @ 0x08017592
    movs r5, #0                          @ 0x08017594
    movs r0, #4                          @ 0x08017596
    strb.w r0, [r4, #0x111]              @ 0x08017598
    movs r3, #0                          @ 0x0801759C
    movs r2, #0                          @ 0x0801759E
    movs r1, #0                          @ 0x080175A0
    movs r0, r4                          @ 0x080175A2
    bl fn_080146ac                       @ 0x080175A4
    movs r0, r4                          @ 0x080175A8
    bl fn_08017e8e                       @ 0x080175AA
    movs r0, r5                          @ 0x080175AE
    uxtb r0, r0                          @ 0x080175B0
    pop {r1, r4, r5, pc}                 @ 0x080175B2
@ [v31-audit] fn_080175b4: usbd_ctrl_continue_recv (36 B): continues multi-packet EP0 Control OUT.
.global fn_080175b4
.thumb_func
fn_080175b4:
    push {r3, r4, r5, lr}                @ 0x080175B4
    movs r4, r0                          @ 0x080175B6
    movs r5, #0                          @ 0x080175B8
    movs r0, #5                          @ 0x080175BA
    strb.w r0, [r4, #0x111]              @ 0x080175BC
    movs r3, #0                          @ 0x080175C0
    movs r2, #0                          @ 0x080175C2
    movs r1, #0                          @ 0x080175C4
    movs r0, r4                          @ 0x080175C6
    bl usbd_ept_recv                     @ 0x080175C8 | Arm OUT endpoint RX buffer [M3/M4 HLE hook]
    movs r0, r4                          @ 0x080175CC
    bl fn_08017e8e                       @ 0x080175CE
    movs r0, r5                          @ 0x080175D2
    uxtb r0, r0                          @ 0x080175D4
    pop {r1, r4, r5, pc}                 @ 0x080175D6
@ [v31-audit] fn_080175d8: otgfs_global_int_enable (32 B): sets/clears OTGFS GAHBCFG global IRQ enable.
.global fn_080175d8
.thumb_func
fn_080175d8:
    movs r1, #0                          @ 0x080175D8
    movs.w r2, #-1                       @ 0x080175DA
    ldr r3, [r0, #0xc]                   @ 0x080175DE
    str r2, [r3, #4]                     @ 0x080175E0
    mvns r2, #0x40000000                 @ 0x080175E2
    ldr r3, [r0, #0xc]                   @ 0x080175E6
    str r2, [r3, #0x14]                  @ 0x080175E8
    orrs r1, r1, #0x80000000             @ 0x080175EA
    orrs r1, r1, #0x800                  @ 0x080175EE
    ldr r0, [r0, #0xc]                   @ 0x080175F2
    str r1, [r0, #0x18]                  @ 0x080175F4
    bx lr                                @ 0x080175F6
@ [v31-audit] fn_080175f8: otgfs_core_soft_reset (92 B): asserts OTGFS GRSTCTL_CSRST with timeout.
.global fn_080175f8
.thumb_func
fn_080175f8:
    push {r2, r3, r4, r5, r6, lr}        @ 0x080175F8
    movs r4, r0                          @ 0x080175FA
    movs r5, #0                          @ 0x080175FC
    movs r6, #0                          @ 0x080175FE
    movs r0, #0                          @ 0x08017600
    str r0, [sp]                         @ 0x08017602
.L_08017604:
    movs r0, #3                          @ 0x08017604
    bl fn_080180fa                       @ 0x08017606
    ldr r0, [r4, #0xc]                   @ 0x0801760A
    ldr r0, [r0, #0x10]                  @ 0x0801760C
    str r0, [sp]                         @ 0x0801760E
    .inst.n 0x1C76              @ adds r6, r6, #1                  ; 0x08017610
    ldr.n r1, .L_lit_08017868            @ 0x08017612
    cmp r6, r1                           @ 0x08017614
    bhs.n .L_08017644                    @ 0x08017616
    ldr r0, [sp]                         @ 0x08017618
    lsrs r0, r0, #0x1f                   @ 0x0801761A
    cmp r0, #0                           @ 0x0801761C
    beq.n .L_08017604                    @ 0x0801761E
    movs r0, #0                          @ 0x08017620
    ldr r2, [sp]                         @ 0x08017622
    orrs r2, r2, #1                      @ 0x08017624
    str r2, [sp]                         @ 0x08017628
    ldr r2, [sp]                         @ 0x0801762A
    ldr r3, [r4, #0xc]                   @ 0x0801762C
    str r2, [r3, #0x10]                  @ 0x0801762E
.L_08017630:
    ldr r2, [r4, #0xc]                   @ 0x08017630
    ldr r2, [r2, #0x10]                  @ 0x08017632
    str r2, [sp]                         @ 0x08017634
    .inst.n 0x1C40              @ adds r0, r0, #1                  ; 0x08017636
    cmp r0, r1                           @ 0x08017638
    bhs.n .L_08017648                    @ 0x0801763A
    ldr r2, [sp]                         @ 0x0801763C
    lsls r2, r2, #0x1f                   @ 0x0801763E
    bmi.n .L_08017630                    @ 0x08017640
    b.n .L_08017648                      @ 0x08017642
.L_08017644:
    movs r0, #0                          @ 0x08017644
    b.n .L_08017652                      @ 0x08017646
.L_08017648:
    movs r0, #3                          @ 0x08017648
    bl fn_080180fa                       @ 0x0801764A
    movs r0, r5                          @ 0x0801764E
    uxtb r0, r0                          @ 0x08017650
.L_08017652:
    pop {r1, r2, r4, r5, r6, pc}         @ 0x08017652
@ [v31-audit] fn_08017654: otgfs_write_tx_fifo (52 B): pushes words into OTGFS IN endpoint TX FIFO.
.global fn_08017654
.thumb_func
fn_08017654:
    push {r4, r5}                        @ 0x08017654
    movs r4, r0                          @ 0x08017656
    movs r0, #0                          @ 0x08017658
    movs r5, #0                          @ 0x0801765A
    movs r5, #0                          @ 0x0801765C
    uxth r3, r3                          @ 0x0801765E
    .inst.n 0x1CDB              @ adds r3, r3, #3                  ; 0x08017660
    movs r5, #4                          @ 0x08017662
    sdiv r3, r3, r5                      @ 0x08017664
    uxtb r2, r2                          @ 0x08017668
    add.w r2, r4, r2, lsl #2             @ 0x0801766A
    ldr.w r4, [r2, #0xd0]                @ 0x0801766E
    movs r2, #0                          @ 0x08017672
    b.n .L_0801767e                      @ 0x08017674
.L_08017676:
    ldr r5, [r1]                         @ 0x08017676
    str r5, [r4]                         @ 0x08017678
    .inst.n 0x1D09              @ adds r1, r1, #4                  ; 0x0801767A
    .inst.n 0x1C52              @ adds r2, r2, #1                  ; 0x0801767C
.L_0801767e:
    cmp r2, r3                           @ 0x0801767E
    blo.n .L_08017676                    @ 0x08017680
    uxtb r0, r0                          @ 0x08017682
    pop {r4, r5}                         @ 0x08017684
    bx lr                                @ 0x08017686
@ [v31-audit] fn_08017688: otgfs_read_rx_fifo (40 B): pops bytes from OTGFS common RX FIFO.
.global fn_08017688
.thumb_func
fn_08017688:
    push {r4}                            @ 0x08017688
    movs r3, #0                          @ 0x0801768A
    uxth r2, r2                          @ 0x0801768C
    .inst.n 0x1CD2              @ adds r2, r2, #3                  ; 0x0801768E
    movs r3, #4                          @ 0x08017690
    sdiv r2, r2, r3                      @ 0x08017692
    ldr.w r3, [r0, #0xd0]                @ 0x08017696
    movs r0, #0                          @ 0x0801769A
    b.n .L_080176a6                      @ 0x0801769C
.L_0801769e:
    ldr r4, [r3]                         @ 0x0801769E
    str r4, [r1]                         @ 0x080176A0
    .inst.n 0x1D09              @ adds r1, r1, #4                  ; 0x080176A2
    .inst.n 0x1C40              @ adds r0, r0, #1                  ; 0x080176A4
.L_080176a6:
    cmp r0, r2                           @ 0x080176A6
    blo.n .L_0801769e                    @ 0x080176A8
    movs r0, r1                          @ 0x080176AA
    pop {r4}                             @ 0x080176AC
    bx lr                                @ 0x080176AE
@ [v31-audit] fn_080176b0: otgfs_core_cfg_init (184 B): initializes OTGFS global regs, FIFOs, and GINTMSK.
.global fn_080176b0
.thumb_func
fn_080176b0:
    push {r4, r5}                        @ 0x080176B0
    movs r3, #0                          @ 0x080176B2
    movs r2, #0                          @ 0x080176B4
    movs r4, #1                          @ 0x080176B6
    strb r4, [r0, #2]                    @ 0x080176B8
    movs r4, #0x40                       @ 0x080176BA
    strh r4, [r0, #4]                    @ 0x080176BC
    uxtb r1, r1                          @ 0x080176BE
    cmp r1, #1                           @ 0x080176C0
    bne.n .L_080176de                    @ 0x080176C2
    movs.w r3, #0x50000000               @ 0x080176C4
    movs r1, #1                          @ 0x080176C8
    strb r1, [r0, #0xb]                  @ 0x080176CA
    movs r1, #8                          @ 0x080176CC
    strb r1, [r0]                        @ 0x080176CE
    movs r1, #4                          @ 0x080176D0
    strb r1, [r0, #1]                    @ 0x080176D2
    mov.w r1, #0x140                     @ 0x080176D4
    strh r1, [r0, #6]                    @ 0x080176D8
    movs r1, #2                          @ 0x080176DA
    strb r1, [r0, #8]                    @ 0x080176DC
.L_080176de:
    str r3, [r0, #0xc]                   @ 0x080176DE
    adds.w r1, r3, #0x800                @ 0x080176E0
    str r1, [r0, #0x10]                  @ 0x080176E4
    movs r1, #0                          @ 0x080176E6
    b.n .L_08017708                      @ 0x080176E8
.L_080176ea:
    adds.w r4, r3, r1, lsl #5            @ 0x080176EA
    adds.w r4, r4, #0x900                @ 0x080176EE
    add.w r5, r0, r1, lsl #2             @ 0x080176F2
    str r4, [r5, #0x18]                  @ 0x080176F6
    adds.w r4, r3, r1, lsl #5            @ 0x080176F8
    adds.w r4, r4, #0xb00                @ 0x080176FC
    add.w r5, r0, r1, lsl #2             @ 0x08017700
    str r4, [r5, #0x54]                  @ 0x08017704
    .inst.n 0x1C49              @ adds r1, r1, #1                  ; 0x08017706
.L_08017708:
    ldrb r4, [r0, #1]                    @ 0x08017708
    cmp r1, r4                           @ 0x0801770A
    blo.n .L_080176ea                    @ 0x0801770C
    adds.w r1, r3, #0x400                @ 0x0801770E
    str r1, [r0, #0x14]                  @ 0x08017712
    adds.w r1, r3, #0x440                @ 0x08017714
    str.w r1, [r0, #0xcc]                @ 0x08017718
    movs r1, #0                          @ 0x0801771C
    b.n .L_08017732                      @ 0x0801771E
.L_08017720:
    adds.w r4, r3, r1, lsl #5            @ 0x08017720
    adds.w r4, r4, #0x500                @ 0x08017724
    add.w r5, r0, r1, lsl #2             @ 0x08017728
    str.w r4, [r5, #0x90]                @ 0x0801772C
    .inst.n 0x1C49              @ adds r1, r1, #1                  ; 0x08017730
.L_08017732:
    ldrb r4, [r0]                        @ 0x08017732
    cmp r1, r4                           @ 0x08017734
    blo.n .L_08017720                    @ 0x08017736
    movs r1, #0                          @ 0x08017738
    b.n .L_08017752                      @ 0x0801773A
.L_0801773c:
    mov.w r4, #0x1000                    @ 0x0801773C
    mla r4, r4, r1, r3                   @ 0x08017740
    adds.w r4, r4, #0x1000               @ 0x08017744
    add.w r5, r0, r1, lsl #2             @ 0x08017748
    str.w r4, [r5, #0xd0]                @ 0x0801774C
    .inst.n 0x1C49              @ adds r1, r1, #1                  ; 0x08017750
.L_08017752:
    ldrb r4, [r0]                        @ 0x08017752
    cmp r1, r4                           @ 0x08017754
    blo.n .L_0801773c                    @ 0x08017756
    adds.w r3, r3, #0xe00                @ 0x08017758
    str.w r3, [r0, #0x10c]               @ 0x0801775C
    movs r0, r2                          @ 0x08017760
    uxtb r0, r0                          @ 0x08017762
    pop {r4, r5}                         @ 0x08017764
    bx lr                                @ 0x08017766
@ [v31-audit] fn_08017768: otgfs_phy_init (68 B): configures OTGFS internal FS PHY and soft-resets.
.global fn_08017768
.thumb_func
fn_08017768:
    push {r3, r4, r5, lr}                @ 0x08017768
    movs r4, r0                          @ 0x0801776A
    movs r5, #0                          @ 0x0801776C
    movs r0, #0                          @ 0x0801776E
    movs r0, #0                          @ 0x08017770
    ldr r0, [r4, #0xc]                   @ 0x08017772
    ldr r0, [r0, #0xc]                   @ 0x08017774
    orrs r0, r0, #0x40                   @ 0x08017776
    ldr r1, [r4, #0xc]                   @ 0x0801777A
    str r0, [r1, #0xc]                   @ 0x0801777C
    movs r0, r4                          @ 0x0801777E
    bl fn_080175f8                       @ 0x08017780
    movs r1, #0                          @ 0x08017784
    orrs r1, r1, #0x10000                @ 0x08017786
    orrs r1, r1, #0x40000                @ 0x0801778A
    orrs r1, r1, #0x80000                @ 0x0801778E
    ldrb r0, [r4, #9]                    @ 0x08017792
    cmp r0, #0                           @ 0x08017794
    beq.n .L_0801779c                    @ 0x08017796
    orrs r1, r1, #0x100000               @ 0x08017798
.L_0801779c:
    ldr r0, [r4, #0xc]                   @ 0x0801779C
    str r1, [r0, #0x38]                  @ 0x0801779E
    movs r0, #0x14                       @ 0x080177A0
    bl fn_080180ce                       @ 0x080177A2
    movs r0, r5                          @ 0x080177A6
    uxtb r0, r0                          @ 0x080177A8
    pop {r1, r4, r5, pc}                 @ 0x080177AA
@ [v31-audit] fn_080177ac: otgfs_set_tx_fifo_size (24 B): programs OTGFS DIEPTXF[n].
.global fn_080177ac
.thumb_func
fn_080177ac:
    movs r1, r0                          @ 0x080177AC
    movs r0, #0                          @ 0x080177AE
    movs r2, #0                          @ 0x080177B0
    orrs r2, r2, #1                      @ 0x080177B2
    ldr r3, [r1, #0xc]                   @ 0x080177B6
    ldr r3, [r3, #8]                     @ 0x080177B8
    orrs r2, r3                          @ 0x080177BA
    ldr r1, [r1, #0xc]                   @ 0x080177BC
    str r2, [r1, #8]                     @ 0x080177BE
    uxtb r0, r0                          @ 0x080177C0
    bx lr                                @ 0x080177C2
@ [v31-audit] fn_080177c4: otgfs_set_rx_fifo_size (26 B): programs OTGFS GRXFSIZ.
.global fn_080177c4
.thumb_func
fn_080177c4:
    movs r1, r0                          @ 0x080177C4
    movs r0, #0                          @ 0x080177C6
    movs r2, #0                          @ 0x080177C8
    orrs r2, r2, #1                      @ 0x080177CA
    ldr r3, [r1, #0xc]                   @ 0x080177CE
    ldr r3, [r3, #8]                     @ 0x080177D0
    bics.w r2, r3, r2                    @ 0x080177D2
    ldr r1, [r1, #0xc]                   @ 0x080177D6
    str r2, [r1, #8]                     @ 0x080177D8
    uxtb r0, r0                          @ 0x080177DA
    bx lr                                @ 0x080177DC
@ [v31-audit] fn_080177de: otgfs_flush_tx_fifo (72 B): flushes OTGFS TX FIFO num with timeout.
.global fn_080177de
.thumb_func
fn_080177de:
    push {r2, r3, r4, lr}                @ 0x080177DE
    movs r2, r0                          @ 0x080177E0
    movs r4, #0                          @ 0x080177E2
    movs r3, #0                          @ 0x080177E4
    movs r0, #0                          @ 0x080177E6
    str r0, [sp]                         @ 0x080177E8
    ldr r0, [sp]                         @ 0x080177EA
    orrs r0, r0, #0x20                   @ 0x080177EC
    str r0, [sp]                         @ 0x080177F0
    ldr r0, [sp]                         @ 0x080177F2
    bfi r0, r1, #6, #5                   @ 0x080177F4
    str r0, [sp]                         @ 0x080177F8
    ldr r0, [sp]                         @ 0x080177FA
    ldr r1, [r2, #0xc]                   @ 0x080177FC
    str r0, [r1, #0x10]                  @ 0x080177FE
.L_08017800:
    ldr r0, [r2, #0xc]                   @ 0x08017800
    ldr r0, [r0, #0x10]                  @ 0x08017802
    str r0, [sp]                         @ 0x08017804
    .inst.n 0x1C5B              @ adds r3, r3, #1                  ; 0x08017806
    ldr.n r0, .L_lit_08017868            @ 0x08017808
    cmp r3, r0                           @ 0x0801780A
    bhs.n .L_0801781a                    @ 0x0801780C
    ldr r0, [sp]                         @ 0x0801780E
    ubfx r0, r0, #5, #1                  @ 0x08017810
    cmp r0, #0                           @ 0x08017814
    bne.n .L_08017800                    @ 0x08017816
    b.n .L_0801781a                      @ 0x08017818
.L_0801781a:
    movs r0, #3                          @ 0x0801781A
    bl fn_080180fa                       @ 0x0801781C
    movs r0, r4                          @ 0x08017820
    uxtb r0, r0                          @ 0x08017822
    pop {r1, r2, r4, pc}                 @ 0x08017824
@ [v31-audit] fn_08017826: otgfs_flush_rx_fifo (70 B): flushes OTGFS RX FIFO with timeout.
.global fn_08017826
.thumb_func
fn_08017826:
    push {r2, r3, r4, lr}                @ 0x08017826
    movs r1, r0                          @ 0x08017828
    movs r4, #0                          @ 0x0801782A
    movs r2, #0                          @ 0x0801782C
    movs r0, #0                          @ 0x0801782E
    str r0, [sp]                         @ 0x08017830
    ldr r0, [sp]                         @ 0x08017832
    orrs r0, r0, #0x10                   @ 0x08017834
    str r0, [sp]                         @ 0x08017838
    ldr r0, [sp]                         @ 0x0801783A
    ldr r3, [r1, #0xc]                   @ 0x0801783C
    str r0, [r3, #0x10]                  @ 0x0801783E
.L_08017840:
    ldr r0, [r1, #0xc]                   @ 0x08017840
    ldr r0, [r0, #0x10]                  @ 0x08017842
    str r0, [sp]                         @ 0x08017844
    .inst.n 0x1C52              @ adds r2, r2, #1                  ; 0x08017846
    ldr.n r0, .L_lit_08017868            @ 0x08017848
    cmp r2, r0                           @ 0x0801784A
    bhs.n .L_0801785a                    @ 0x0801784C
    ldr r0, [sp]                         @ 0x0801784E
    ubfx r0, r0, #4, #1                  @ 0x08017850
    cmp r0, #0                           @ 0x08017854
    bne.n .L_08017840                    @ 0x08017856
    b.n .L_0801785a                      @ 0x08017858
.L_0801785a:
    movs r0, #3                          @ 0x0801785A
    bl fn_080180fa                       @ 0x0801785C
    movs r0, r4                          @ 0x08017860
    uxtb r0, r0                          @ 0x08017862
    pop {r1, r2, r4, pc}                 @ 0x08017864
    .p2alignw 2, 0x0000         @ align pool/data to 4 bytes
.L_lit_08017868:
    .word 0x00030D41                @ 0x00030D41
@ [v31-audit] fn_0801786c: otgfs_set_device_mode (56 B): forces OTGFS into Device mode + 25 ms delay.
.global fn_0801786c
.thumb_func
fn_0801786c:
    push {r4, lr}                        @ 0x0801786C
    movs r4, #0                          @ 0x0801786E
    ldr r2, [r0, #0xc]                   @ 0x08017870
    ldr r2, [r2, #0xc]                   @ 0x08017872
    bics r2, r2, #0x20000000             @ 0x08017874
    bics r2, r2, #0x40000000             @ 0x08017878
    movs r3, r1                          @ 0x0801787C
    uxtb r3, r3                          @ 0x0801787E
    cmp r3, #1                           @ 0x08017880
    bne.n .L_0801788a                    @ 0x08017882
    orrs r2, r2, #0x20000000             @ 0x08017884
    b.n .L_08017894                      @ 0x08017888
.L_0801788a:
    uxtb r1, r1                          @ 0x0801788A
    cmp r1, #0                           @ 0x0801788C
    bne.n .L_08017894                    @ 0x0801788E
    orrs r2, r2, #0x40000000             @ 0x08017890
.L_08017894:
    ldr r0, [r0, #0xc]                   @ 0x08017894
    str r2, [r0, #0xc]                   @ 0x08017896
    movs r0, #0x32                       @ 0x08017898
    bl fn_080180ce                       @ 0x0801789A
    movs r0, r4                          @ 0x0801789E
    uxtb r0, r0                          @ 0x080178A0
    pop {r4, pc}                         @ 0x080178A2
@ [v31-audit] fn_080178a4: otgfs_get_cur_mode (10 B): returns OTGFS GINTSTS & 1 (0=Device, 1=Host).
.global fn_080178a4
.thumb_func
fn_080178a4:
    ldr r0, [r0, #0xc]                   @ 0x080178A4
    ldr r0, [r0, #0x14]                  @ 0x080178A6
    ands r0, r0, #1                      @ 0x080178A8
    bx lr                                @ 0x080178AC
@ [v31-audit] fn_080178ae: otgfs_is_device_mode (20 B): returns 1 if OTGFS is in Device mode.
.global fn_080178ae
.thumb_func
fn_080178ae:
    push {r7, lr}                        @ 0x080178AE
    bl fn_080178a4                       @ 0x080178B0
    cmp r0, #1                           @ 0x080178B4
    beq.n .L_080178bc                    @ 0x080178B6
    movs r0, #1                          @ 0x080178B8
    b.n .L_080178be                      @ 0x080178BA
.L_080178bc:
    movs r0, #0                          @ 0x080178BC
.L_080178be:
    uxtb r0, r0                          @ 0x080178BE
    pop {r1, pc}                         @ 0x080178C0
@ [v31-audit] fn_080178c2: otgfs_get_gintsts (16 B): returns active unmasked OTGFS GINTSTS & GINTMSK.
.global fn_080178c2
.thumb_func
fn_080178c2:
    movs r1, r0                          @ 0x080178C2
    movs r0, #0                          @ 0x080178C4
    ldr r0, [r1, #0xc]                   @ 0x080178C6
    ldr r0, [r0, #0x14]                  @ 0x080178C8
    ldr r1, [r1, #0xc]                   @ 0x080178CA
    ldr r1, [r1, #0x18]                  @ 0x080178CC
    ands r0, r1                          @ 0x080178CE
    bx lr                                @ 0x080178D0
@ [v31-audit] fn_080178d2: otgfs_set_device_speed (16 B): sets OTGFS DCFG.DEVSPD.
.global fn_080178d2
.thumb_func
fn_080178d2:
    ldr r2, [r0, #0x10]                  @ 0x080178D2
    ldr r2, [r2]                         @ 0x080178D4
    uxtb r1, r1                          @ 0x080178D6
    bfi r2, r1, #0, #2                   @ 0x080178D8
    ldr r0, [r0, #0x10]                  @ 0x080178DC
    str r2, [r0]                         @ 0x080178DE
    bx lr                                @ 0x080178E0
@ [v31-audit] fn_080178e2: otgfs_device_init (334 B): full OTGFS Device-mode initialization.
.global fn_080178e2
.thumb_func
fn_080178e2:
    push {r3, r4, r5, r6, r7, lr}        @ 0x080178E2
    movs r4, r0                          @ 0x080178E4
    movs r5, #0                          @ 0x080178E6
    movs r0, #0                          @ 0x080178E8
    movs r0, #0                          @ 0x080178EA
    movs r7, #0                          @ 0x080178EC
    movs r6, #0                          @ 0x080178EE
    movs r0, #0                          @ 0x080178F0
    movs r0, #0                          @ 0x080178F2
    ldr.w r1, [r4, #0x10c]               @ 0x080178F4
    str r0, [r1]                         @ 0x080178F8
    ldr r0, [r4, #0x10]                  @ 0x080178FA
    ldr r0, [r0]                         @ 0x080178FC
    bics r0, r0, #0x1800                 @ 0x080178FE
    ldr r1, [r4, #0x10]                  @ 0x08017902
    str r0, [r1]                         @ 0x08017904
    ldrb r0, [r4, #0xb]                  @ 0x08017906
    cmp r0, #1                           @ 0x08017908
    bne.n .L_08017962                    @ 0x0801790A
    movs r1, #3                          @ 0x0801790C
    movs r0, r4                          @ 0x0801790E
    bl fn_080178d2                       @ 0x08017910
    movs r0, #0x80                       @ 0x08017914
    ldr r1, [r4, #0xc]                   @ 0x08017916
    str r0, [r1, #0x24]                  @ 0x08017918
    movs r0, #0x40                       @ 0x0801791A
    bfi r7, r0, #0x10, #0x10             @ 0x0801791C
    movs r1, #0x80                       @ 0x08017920
    bfi r7, r1, #0, #0x10                @ 0x08017922
    ldr r1, [r4, #0xc]                   @ 0x08017926
    str r7, [r1, #0x28]                  @ 0x08017928
    adds.w r7, r7, r7, lsr #16           @ 0x0801792A
    bfi r6, r7, #0, #0x10                @ 0x0801792E
    bfi r6, r0, #0x10, #0x10             @ 0x08017932
    ldr r1, [r4, #0xc]                   @ 0x08017936
    str.w r6, [r1, #0x104]               @ 0x08017938
    movs r1, r6                          @ 0x0801793C
    adds.w r2, r1, r6, lsr #16           @ 0x0801793E
    pkhbt r1, r2, r1                     @ 0x08017942
    uxth r1, r1                          @ 0x08017946
    ldr r2, [r4, #0xc]                   @ 0x08017948
    str.w r1, [r2, #0x108]               @ 0x0801794A
    movs r2, r1                          @ 0x0801794E
    adds.w r1, r2, r1, lsr #16           @ 0x08017950
    pkhbt r1, r1, r2                     @ 0x08017954
    bfi r1, r0, #0x10, #0x10             @ 0x08017958
    ldr r0, [r4, #0xc]                   @ 0x0801795C
    str.w r1, [r0, #0x10c]               @ 0x0801795E
.L_08017962:
    movs r1, #0x10                       @ 0x08017962
    movs r0, r4                          @ 0x08017964
    bl fn_080177de                       @ 0x08017966
    movs r0, r4                          @ 0x0801796A
    bl fn_08017826                       @ 0x0801796C
    movs r0, #0                          @ 0x08017970
    ldr r1, [r4, #0x10]                  @ 0x08017972
    str r0, [r1, #0x10]                  @ 0x08017974
    movs r0, #0                          @ 0x08017976
    ldr r1, [r4, #0x10]                  @ 0x08017978
    str r0, [r1, #0x14]                  @ 0x0801797A
    movs.w r0, #-1                       @ 0x0801797C
    ldr r1, [r4, #0x10]                  @ 0x08017980
    str r0, [r1, #0x18]                  @ 0x08017982
    movs r0, #0                          @ 0x08017984
    ldr r1, [r4, #0x10]                  @ 0x08017986
    str r0, [r1, #0x1c]                  @ 0x08017988
    movs r1, #0                          @ 0x0801798A
    b.n .L_080179c8                      @ 0x0801798C
.L_0801798e:
    movs r0, #0                          @ 0x0801798E
    b.n .L_080179aa                      @ 0x08017990
.L_08017992:
    add.w r0, r4, r1, lsl #2             @ 0x08017992
    ldr r0, [r0, #0x18]                  @ 0x08017996
    ldr r0, [r0]                         @ 0x08017998
    lsrs r0, r0, #0x1f                   @ 0x0801799A
    cmp r0, #0                           @ 0x0801799C
    beq.n .L_0801798e                    @ 0x0801799E
    movs r0, #0                          @ 0x080179A0
    orrs r0, r0, #0x40000000             @ 0x080179A2
    orrs r0, r0, #0x8000000              @ 0x080179A6
.L_080179aa:
    add.w r2, r4, r1, lsl #2             @ 0x080179AA
    ldr r2, [r2, #0x18]                  @ 0x080179AE
    str r0, [r2]                         @ 0x080179B0
    add.w r0, r4, r1, lsl #2             @ 0x080179B2
    ldr r0, [r0, #0x18]                  @ 0x080179B6
    movs r2, #0                          @ 0x080179B8
    str r2, [r0, #0x10]                  @ 0x080179BA
    add.w r0, r4, r1, lsl #2             @ 0x080179BC
    ldr r0, [r0, #0x18]                  @ 0x080179C0
    movs r2, #0xff                       @ 0x080179C2
    str r2, [r0, #8]                     @ 0x080179C4
    .inst.n 0x1C49              @ adds r1, r1, #1                  ; 0x080179C6
.L_080179c8:
    ldrb r0, [r4, #1]                    @ 0x080179C8
    cmp r1, r0                           @ 0x080179CA
    blo.n .L_08017992                    @ 0x080179CC
    movs r1, #0                          @ 0x080179CE
    b.n .L_08017a0c                      @ 0x080179D0
.L_080179d2:
    movs r0, #0                          @ 0x080179D2
    b.n .L_080179ee                      @ 0x080179D4
.L_080179d6:
    add.w r0, r4, r1, lsl #2             @ 0x080179D6
    ldr r0, [r0, #0x54]                  @ 0x080179DA
    ldr r0, [r0]                         @ 0x080179DC
    lsrs r0, r0, #0x1f                   @ 0x080179DE
    cmp r0, #0                           @ 0x080179E0
    beq.n .L_080179d2                    @ 0x080179E2
    movs r0, #0                          @ 0x080179E4
    orrs r0, r0, #0x40000000             @ 0x080179E6
    orrs r0, r0, #0x8000000              @ 0x080179EA
.L_080179ee:
    add.w r2, r4, r1, lsl #2             @ 0x080179EE
    ldr r2, [r2, #0x54]                  @ 0x080179F2
    str r0, [r2]                         @ 0x080179F4
    add.w r0, r4, r1, lsl #2             @ 0x080179F6
    ldr r0, [r0, #0x54]                  @ 0x080179FA
    movs r2, #0                          @ 0x080179FC
    str r2, [r0, #0x10]                  @ 0x080179FE
    add.w r0, r4, r1, lsl #2             @ 0x08017A00
    ldr r0, [r0, #0x54]                  @ 0x08017A04
    movs r2, #0xff                       @ 0x08017A06
    str r2, [r0, #8]                     @ 0x08017A08
    .inst.n 0x1C49              @ adds r1, r1, #1                  ; 0x08017A0A
.L_08017a0c:
    ldrb r0, [r4, #1]                    @ 0x08017A0C
    cmp r1, r0                           @ 0x08017A0E
    blo.n .L_080179d6                    @ 0x08017A10
    movs r0, #0                          @ 0x08017A12
    orrs r0, r0, #0x100                  @ 0x08017A14
    ldr r1, [r4, #0x10]                  @ 0x08017A18
    ldr r1, [r1, #0x10]                  @ 0x08017A1A
    bics r1, r0                          @ 0x08017A1C
    orrs r0, r1                          @ 0x08017A1E
    ldr r1, [r4, #0x10]                  @ 0x08017A20
    str r0, [r1, #0x10]                  @ 0x08017A22
    movs r0, r4                          @ 0x08017A24
    bl fn_08017a30                       @ 0x08017A26
    movs r0, r5                          @ 0x08017A2A
    uxtb r0, r0                          @ 0x08017A2C
    pop {r1, r4, r5, r6, r7, pc}         @ 0x08017A2E
@ [v31-audit] fn_08017a30: otgfs_enable_device_irqs (90 B): unmasks OTGFS device-mode interrupts.
.global fn_08017a30
.thumb_func
fn_08017a30:
    push {r4, r5, r6, lr}                @ 0x08017A30
    movs r4, r0                          @ 0x08017A32
    movs r5, #0                          @ 0x08017A34
    movs r6, #0                          @ 0x08017A36
    movs r0, #0                          @ 0x08017A38
    ldr r1, [r4, #0xc]                   @ 0x08017A3A
    str r0, [r1, #0x18]                  @ 0x08017A3C
    mvns r0, #0x40000000                 @ 0x08017A3E
    ldr r1, [r4, #0xc]                   @ 0x08017A42
    str r0, [r1, #0x14]                  @ 0x08017A44
    movs r0, r4                          @ 0x08017A46
    bl fn_080175d8                       @ 0x08017A48
    orrs r6, r6, #0x10                   @ 0x08017A4C
    orrs r6, r6, #0x800                  @ 0x08017A50
    orrs r6, r6, #0x1000                 @ 0x08017A54
    orrs r6, r6, #0x2000                 @ 0x08017A58
    orrs r6, r6, #0x40000                @ 0x08017A5C
    orrs r6, r6, #0x80000                @ 0x08017A60
    orrs r6, r6, #8                      @ 0x08017A64
    orrs r6, r6, #0x100000               @ 0x08017A68
    orrs r6, r6, #0x200000               @ 0x08017A6C
    orrs r6, r6, #0x40000000             @ 0x08017A70
    orrs r6, r6, #4                      @ 0x08017A74
    ldr r0, [r4, #0xc]                   @ 0x08017A78
    ldr r0, [r0, #0x18]                  @ 0x08017A7A
    bics r0, r6                          @ 0x08017A7C
    orrs r6, r0                          @ 0x08017A7E
    ldr r0, [r4, #0xc]                   @ 0x08017A80
    str r6, [r0, #0x18]                  @ 0x08017A82
    movs r0, r5                          @ 0x08017A84
    uxtb r0, r0                          @ 0x08017A86
    pop {r4, r5, r6, pc}                 @ 0x08017A88
@ [v31-audit] fn_08017a8a: otgfs_read_dev_all_in_ep_int (46 B): reads pending OTGFS IN EP interrupts / sets turnaround time.
.global fn_08017a8a
.thumb_func
fn_08017a8a:
    movs r1, #0                          @ 0x08017A8A
    ldr r0, [r0, #0x10]                  @ 0x08017A8C
    ldr r0, [r0, #8]                     @ 0x08017A8E
    lsrs r0, r0, #1                      @ 0x08017A90
    ands r0, r0, #3                      @ 0x08017A92
    cmp r0, #0                           @ 0x08017A96
    beq.n .L_08017aa6                    @ 0x08017A98
    cmp r0, #2                           @ 0x08017A9A
    beq.n .L_08017aae                    @ 0x08017A9C
    blo.n .L_08017aaa                    @ 0x08017A9E
    cmp r0, #3                           @ 0x08017AA0
    beq.n .L_08017aaa                    @ 0x08017AA2
    b.n .L_08017ab2                      @ 0x08017AA4
.L_08017aa6:
    movs r0, #3                          @ 0x08017AA6
    b.n .L_08017ab4                      @ 0x08017AA8
.L_08017aaa:
    movs r0, #2                          @ 0x08017AAA
    b.n .L_08017ab4                      @ 0x08017AAC
.L_08017aae:
    movs r0, #1                          @ 0x08017AAE
    b.n .L_08017ab4                      @ 0x08017AB0
.L_08017ab2:
    movs r0, #2                          @ 0x08017AB2
.L_08017ab4:
    uxtb r0, r0                          @ 0x08017AB4
    bx lr                                @ 0x08017AB6
@ [v31-audit] fn_08017ab8: otgfs_read_dev_all_out_ep_int (80 B): reads OTGFS OUT EP interrupts / EP0 MPS setup.
.global fn_08017ab8
.thumb_func
fn_08017ab8:
    push {r4}                            @ 0x08017AB8
    movs r1, r0                          @ 0x08017ABA
    movs r0, #0                          @ 0x08017ABC
    movs r3, #0                          @ 0x08017ABE
    ldr r2, [r1, #0x10]                  @ 0x08017AC0
    ldr r4, [r2, #8]                     @ 0x08017AC2
    ldr r2, [r1, #0x18]                  @ 0x08017AC4
    ldr r2, [r2]                         @ 0x08017AC6
    lsrs r4, r4, #1                      @ 0x08017AC8
    ands r4, r4, #3                      @ 0x08017ACA
    cmp r4, #0                           @ 0x08017ACE
    beq.n .L_08017adc                    @ 0x08017AD0
    cmp r4, #2                           @ 0x08017AD2
    beq.n .L_08017ae2                    @ 0x08017AD4
    blo.n .L_08017adc                    @ 0x08017AD6
    cmp r4, #3                           @ 0x08017AD8
    bne.n .L_08017aea                    @ 0x08017ADA
.L_08017adc:
    lsrs r2, r2, #0xb                    @ 0x08017ADC
    lsls r2, r2, #0xb                    @ 0x08017ADE
    b.n .L_08017aee                      @ 0x08017AE0
.L_08017ae2:
    movs r4, #3                          @ 0x08017AE2
    bfi r2, r4, #0, #0xb                 @ 0x08017AE4
    b.n .L_08017aee                      @ 0x08017AE8
.L_08017aea:
    lsrs r2, r2, #0xb                    @ 0x08017AEA
    lsls r2, r2, #0xb                    @ 0x08017AEC
.L_08017aee:
    ldr r4, [r1, #0x18]                  @ 0x08017AEE
    str r2, [r4]                         @ 0x08017AF0
    orrs r3, r3, #0x100                  @ 0x08017AF2
    ldr r2, [r1, #0x10]                  @ 0x08017AF6
    ldr r2, [r2, #4]                     @ 0x08017AF8
    bics r2, r3                          @ 0x08017AFA
    orrs r3, r2                          @ 0x08017AFC
    ldr r1, [r1, #0x10]                  @ 0x08017AFE
    str r3, [r1, #4]                     @ 0x08017B00
    uxtb r0, r0                          @ 0x08017B02
    pop {r4}                             @ 0x08017B04
    bx lr                                @ 0x08017B06
@ [v31-audit] fn_08017b08: otgfs_ep_activate (116 B): activates IN/OUT OTGFS hardware endpoint.
.global fn_08017b08
.thumb_func
fn_08017b08:
    push {r4, r5, r6}                    @ 0x08017B08
    movs r2, #0                          @ 0x08017B0A
    movs r3, #0                          @ 0x08017B0C
    movs r4, #0                          @ 0x08017B0E
    ldrb r3, [r1, #1]                    @ 0x08017B10
    cmp r3, #1                           @ 0x08017B12
    bne.n .L_08017b2e                    @ 0x08017B14
    ldrb r3, [r1]                        @ 0x08017B16
    add.w r3, r0, r3, lsl #2             @ 0x08017B18
    ldr r6, [r3, #0x18]                  @ 0x08017B1C
    movs r5, #1                          @ 0x08017B1E
    ldrsb.w r3, [r1]                     @ 0x08017B20
    lsls.w r3, r5, r3                    @ 0x08017B24
    bfi r4, r3, #0, #0x10                @ 0x08017B28
    b.n .L_08017b44                      @ 0x08017B2C
.L_08017b2e:
    ldrb r3, [r1]                        @ 0x08017B2E
    add.w r3, r0, r3, lsl #2             @ 0x08017B30
    ldr r6, [r3, #0x54]                  @ 0x08017B34
    movs r5, #1                          @ 0x08017B36
    ldrsb.w r3, [r1]                     @ 0x08017B38
    lsls.w r3, r5, r3                    @ 0x08017B3C
    bfi r4, r3, #0x10, #0x10             @ 0x08017B40
.L_08017b44:
    ldr r5, [r6]                         @ 0x08017B44
    ubfx r3, r5, #0xf, #1                @ 0x08017B46
    cmp r3, #0                           @ 0x08017B4A
    bne.n .L_08017b6a                    @ 0x08017B4C
    ldr r3, [r1, #8]                     @ 0x08017B4E
    bfi r5, r3, #0, #0xb                 @ 0x08017B50
    ldrb r3, [r1, #3]                    @ 0x08017B54
    bfi r5, r3, #0x12, #2                @ 0x08017B56
    ldrh r1, [r1, #6]                    @ 0x08017B5A
    bfi r5, r1, #0x16, #4                @ 0x08017B5C
    orrs r5, r5, #0x10000000             @ 0x08017B60
    orrs r5, r5, #0x8000                 @ 0x08017B64
    str r5, [r6]                         @ 0x08017B68
.L_08017b6a:
    ldr r1, [r0, #0x10]                  @ 0x08017B6A
    ldr r1, [r1, #0x1c]                  @ 0x08017B6C
    orrs r4, r1                          @ 0x08017B6E
    ldr r0, [r0, #0x10]                  @ 0x08017B70
    str r4, [r0, #0x1c]                  @ 0x08017B72
    movs r0, r2                          @ 0x08017B74
    uxtb r0, r0                          @ 0x08017B76
    pop {r4, r5, r6}                     @ 0x08017B78
    bx lr                                @ 0x08017B7A
@ [v31-audit] fn_08017b7c: otgfs_ep_deactivate (86 B): deactivates IN/OUT OTGFS hardware endpoint.
.global fn_08017b7c
.thumb_func
fn_08017b7c:
    push {r4, r5, r6}                    @ 0x08017B7C
    movs r2, #0                          @ 0x08017B7E
    movs r3, #0                          @ 0x08017B80
    movs r4, #0                          @ 0x08017B82
    ldrb r5, [r1, #1]                    @ 0x08017B84
    cmp r5, #1                           @ 0x08017B86
    bne.n .L_08017ba2                    @ 0x08017B88
    ldrb r5, [r1]                        @ 0x08017B8A
    add.w r5, r0, r5, lsl #2             @ 0x08017B8C
    ldr r5, [r5, #0x18]                  @ 0x08017B90
    movs r6, #1                          @ 0x08017B92
    ldrsb.w r1, [r1]                     @ 0x08017B94
    lsls.w r1, r6, r1                    @ 0x08017B98
    bfi r4, r1, #0, #0x10                @ 0x08017B9C
    b.n .L_08017bb8                      @ 0x08017BA0
.L_08017ba2:
    ldrb r5, [r1]                        @ 0x08017BA2
    add.w r5, r0, r5, lsl #2             @ 0x08017BA4
    ldr r5, [r5, #0x54]                  @ 0x08017BA8
    movs r6, #1                          @ 0x08017BAA
    ldrsb.w r1, [r1]                     @ 0x08017BAC
    lsls.w r1, r6, r1                    @ 0x08017BB0
    bfi r4, r1, #0x10, #0x10             @ 0x08017BB4
.L_08017bb8:
    bics r3, r3, #0x8000                 @ 0x08017BB8
    str r3, [r5]                         @ 0x08017BBC
    ldr r1, [r0, #0x10]                  @ 0x08017BBE
    ldr r1, [r1, #0x1c]                  @ 0x08017BC0
    bics.w r4, r1, r4                    @ 0x08017BC2
    ldr r0, [r0, #0x10]                  @ 0x08017BC6
    str r4, [r0, #0x1c]                  @ 0x08017BC8
    movs r0, r2                          @ 0x08017BCA
    uxtb r0, r0                          @ 0x08017BCC
    pop {r4, r5, r6}                     @ 0x08017BCE
    bx lr                                @ 0x08017BD0
@ [v31-audit] fn_08017bd2: otgfs_ep_start_xfer (326 B): starts non-EP0 OTGFS IN/OUT transfer.
.global fn_08017bd2
.thumb_func
fn_08017bd2:
    push {r4, r5, r6, lr}                @ 0x08017BD2
    movs r4, #0                          @ 0x08017BD4
    movs r2, #0                          @ 0x08017BD6
    movs r2, #0                          @ 0x08017BD8
    movs r2, #0                          @ 0x08017BDA
    ldrb r2, [r1, #1]                    @ 0x08017BDC
    cmp r2, #1                           @ 0x08017BDE
    bne.n .L_08017c94                    @ 0x08017BE0
    ldrb r2, [r1]                        @ 0x08017BE2
    add.w r2, r0, r2, lsl #2             @ 0x08017BE4
    ldr r2, [r2, #0x18]                  @ 0x08017BE8
    ldr r3, [r2]                         @ 0x08017BEA
    ldrb r2, [r1]                        @ 0x08017BEC
    add.w r2, r0, r2, lsl #2             @ 0x08017BEE
    ldr r2, [r2, #0x18]                  @ 0x08017BF2
    ldr r5, [r2, #0x10]                  @ 0x08017BF4
    ldr r2, [r1, #0x14]                  @ 0x08017BF6
    cmp r2, #0                           @ 0x08017BF8
    bne.n .L_08017c08                    @ 0x08017BFA
    lsrs r5, r5, #0x13                   @ 0x08017BFC
    lsls r5, r5, #0x13                   @ 0x08017BFE
    movs r2, #1                          @ 0x08017C00
    bfi r5, r2, #0x13, #0xa              @ 0x08017C02
    b.n .L_08017c2c                      @ 0x08017C06
.L_08017c08:
    ldr r2, [r1, #0x14]                  @ 0x08017C08
    bfi r5, r2, #0, #0x13                @ 0x08017C0A
    ldr r6, [r1, #0x14]                  @ 0x08017C0E
    ldr r2, [r1, #8]                     @ 0x08017C10
    adds r6, r2, r6                      @ 0x08017C12
    .inst.n 0x1E76              @ subs r6, r6, #1                  ; 0x08017C14
    ldr r2, [r1, #8]                     @ 0x08017C16
    udiv r2, r6, r2                      @ 0x08017C18
    bfi r5, r2, #0x13, #0xa              @ 0x08017C1C
    ldrb r2, [r1, #3]                    @ 0x08017C20
    cmp r2, #1                           @ 0x08017C22
    bne.n .L_08017c2c                    @ 0x08017C24
    movs r2, #1                          @ 0x08017C26
    bfi r5, r2, #0x1d, #2                @ 0x08017C28
.L_08017c2c:
    ldrb r2, [r1]                        @ 0x08017C2C
    add.w r2, r0, r2, lsl #2             @ 0x08017C2E
    ldr r2, [r2, #0x18]                  @ 0x08017C32
    str r5, [r2, #0x10]                  @ 0x08017C34
    ldrb r2, [r1, #3]                    @ 0x08017C36
    cmp r2, #1                           @ 0x08017C38
    beq.n .L_08017c56                    @ 0x08017C3A
    ldr r2, [r1, #0x14]                  @ 0x08017C3C
    cmp r2, #0                           @ 0x08017C3E
    beq.n .L_08017c56                    @ 0x08017C40
    movs r5, #1                          @ 0x08017C42
    ldrsb.w r2, [r1]                     @ 0x08017C44
    lsls.w r2, r5, r2                    @ 0x08017C48
    ldr r5, [r0, #0x10]                  @ 0x08017C4C
    ldr r5, [r5, #0x34]                  @ 0x08017C4E
    orrs r2, r5                          @ 0x08017C50
    ldr r5, [r0, #0x10]                  @ 0x08017C52
    str r2, [r5, #0x34]                  @ 0x08017C54
.L_08017c56:
    ldrb r2, [r1, #3]                    @ 0x08017C56
    cmp r2, #1                           @ 0x08017C58
    bne.n .L_08017c6e                    @ 0x08017C5A
    ldr r2, [r0, #0x10]                  @ 0x08017C5C
    ldr r2, [r2, #8]                     @ 0x08017C5E
    lsls r2, r2, #0x17                   @ 0x08017C60
    bmi.n .L_08017c6a                    @ 0x08017C62
    orrs r3, r3, #0x20000000             @ 0x08017C64
    b.n .L_08017c6e                      @ 0x08017C68
.L_08017c6a:
    orrs r3, r3, #0x10000000             @ 0x08017C6A
.L_08017c6e:
    orrs r3, r3, #0x4000000              @ 0x08017C6E
    orrs r3, r3, #0x80000000             @ 0x08017C72
    ldrb r2, [r1]                        @ 0x08017C76
    add.w r2, r0, r2, lsl #2             @ 0x08017C78
    ldr r2, [r2, #0x18]                  @ 0x08017C7C
    str r3, [r2]                         @ 0x08017C7E
    ldrb r2, [r1, #3]                    @ 0x08017C80
    cmp r2, #1                           @ 0x08017C82
    bne.n .L_08017d12                    @ 0x08017C84
    ldr r3, [r1, #0x14]                  @ 0x08017C86
    uxth r3, r3                          @ 0x08017C88
    ldrb r2, [r1]                        @ 0x08017C8A
    ldr r1, [r1, #0xc]                   @ 0x08017C8C
    bl fn_08017654                       @ 0x08017C8E
    b.n .L_08017d12                      @ 0x08017C92
.L_08017c94:
    ldrb r2, [r1]                        @ 0x08017C94
    add.w r2, r0, r2, lsl #2             @ 0x08017C96
    ldr r2, [r2, #0x54]                  @ 0x08017C9A
    ldr r3, [r2]                         @ 0x08017C9C
    ldrb r2, [r1]                        @ 0x08017C9E
    add.w r2, r0, r2, lsl #2             @ 0x08017CA0
    ldr r2, [r2, #0x54]                  @ 0x08017CA4
    ldr r5, [r2, #0x10]                  @ 0x08017CA6
    ldr r2, [r1, #0x14]                  @ 0x08017CA8
    cmp r2, #0                           @ 0x08017CAA
    bne.n .L_08017cbc                    @ 0x08017CAC
    ldr r2, [r1, #8]                     @ 0x08017CAE
    bfi r5, r2, #0, #0x13                @ 0x08017CB0
    movs r2, #1                          @ 0x08017CB4
    bfi r5, r2, #0x13, #0xa              @ 0x08017CB6
    b.n .L_08017ce0                      @ 0x08017CBA
.L_08017cbc:
    ldr r6, [r1, #0x14]                  @ 0x08017CBC
    ldr r2, [r1, #8]                     @ 0x08017CBE
    adds r6, r2, r6                      @ 0x08017CC0
    .inst.n 0x1E76              @ subs r6, r6, #1                  ; 0x08017CC2
    ldr r2, [r1, #8]                     @ 0x08017CC4
    udiv r2, r6, r2                      @ 0x08017CC6
    bfi r5, r2, #0x13, #0xa              @ 0x08017CCA
    ubfx r6, r5, #0x13, #0xa             @ 0x08017CCE
    ldr r2, [r1, #8]                     @ 0x08017CD2
    muls r6, r2, r6                      @ 0x08017CD4
    bfi r5, r6, #0, #0x13                @ 0x08017CD6
    lsls r2, r5, #0xd                    @ 0x08017CDA
    lsrs r2, r2, #0xd                    @ 0x08017CDC
    str r2, [r1, #0x14]                  @ 0x08017CDE
.L_08017ce0:
    ldrb r2, [r1]                        @ 0x08017CE0
    add.w r2, r0, r2, lsl #2             @ 0x08017CE2
    ldr r2, [r2, #0x54]                  @ 0x08017CE6
    str r5, [r2, #0x10]                  @ 0x08017CE8
    ldrb r2, [r1, #3]                    @ 0x08017CEA
    cmp r2, #1                           @ 0x08017CEC
    bne.n .L_08017d00                    @ 0x08017CEE
    ldrb r2, [r1, #5]                    @ 0x08017CF0
    cmp r2, #0                           @ 0x08017CF2
    beq.n .L_08017cfc                    @ 0x08017CF4
    orrs r3, r3, #0x20000000             @ 0x08017CF6
    b.n .L_08017d00                      @ 0x08017CFA
.L_08017cfc:
    orrs r3, r3, #0x10000000             @ 0x08017CFC
.L_08017d00:
    orrs r3, r3, #0x4000000              @ 0x08017D00
    orrs r3, r3, #0x80000000             @ 0x08017D04
    ldrb r1, [r1]                        @ 0x08017D08
    add.w r0, r0, r1, lsl #2             @ 0x08017D0A
    ldr r0, [r0, #0x54]                  @ 0x08017D0E
    str r3, [r0]                         @ 0x08017D10
.L_08017d12:
    movs r0, r4                          @ 0x08017D12
    uxtb r0, r0                          @ 0x08017D14
    pop {r4, r5, r6, pc}                 @ 0x08017D16
@ [v31-audit] fn_08017d18: otgfs_ep0_start_xfer (198 B): starts EP0 OTGFS IN/OUT transfer.
.global fn_08017d18
.thumb_func
fn_08017d18:
    push {r4, r5, r6, r7}                @ 0x08017D18
    movs r2, #0                          @ 0x08017D1A
    movs r4, #0                          @ 0x08017D1C
    movs r3, #0                          @ 0x08017D1E
    movs r3, #0                          @ 0x08017D20
    ldrb r3, [r1, #1]                    @ 0x08017D22
    cmp r3, #1                           @ 0x08017D24
    bne.n .L_08017d86                    @ 0x08017D26
    ldr r7, [r0, #0x18]                  @ 0x08017D28
    ldr r5, [r7]                         @ 0x08017D2A
    ldr r6, [r7, #0x10]                  @ 0x08017D2C
    ldr r3, [r1, #0x14]                  @ 0x08017D2E
    cmp r3, #0                           @ 0x08017D30
    bne.n .L_08017d3e                    @ 0x08017D32
    lsrs r6, r6, #7                      @ 0x08017D34
    lsls r6, r6, #7                      @ 0x08017D36
    orrs r6, r6, #0x80000                @ 0x08017D38
    b.n .L_08017d5e                      @ 0x08017D3C
.L_08017d3e:
    ldr r3, [r1, #8]                     @ 0x08017D3E
    ldr.w ip, [r1, #0x14]                @ 0x08017D40
    cmp r3, ip                           @ 0x08017D44
    bhs.n .L_08017d54                    @ 0x08017D46
    ldr r3, [r1, #8]                     @ 0x08017D48
    str r3, [r1, #0x14]                  @ 0x08017D4A
    ldr r3, [r1, #8]                     @ 0x08017D4C
    bfi r6, r3, #0, #7                   @ 0x08017D4E
    b.n .L_08017d5a                      @ 0x08017D52
.L_08017d54:
    ldr r3, [r1, #0x14]                  @ 0x08017D54
    bfi r6, r3, #0, #7                   @ 0x08017D56
.L_08017d5a:
    orrs r6, r6, #0x80000                @ 0x08017D5A
.L_08017d5e:
    str r6, [r7, #0x10]                  @ 0x08017D5E
    orrs r5, r5, #0x4000000              @ 0x08017D60
    orrs r5, r5, #0x80000000             @ 0x08017D64
    str r5, [r7]                         @ 0x08017D68
    ldr r3, [r1, #0x14]                  @ 0x08017D6A
    cmp r3, #0                           @ 0x08017D6C
    beq.n .L_08017dd6                    @ 0x08017D6E
    movs r3, #1                          @ 0x08017D70
    ldrsb.w r1, [r1]                     @ 0x08017D72
    lsls r3, r1                          @ 0x08017D76
    orrs r4, r3                          @ 0x08017D78
    ldr r1, [r0, #0x10]                  @ 0x08017D7A
    ldr r1, [r1, #0x34]                  @ 0x08017D7C
    orrs r4, r1                          @ 0x08017D7E
    ldr r0, [r0, #0x10]                  @ 0x08017D80
    str r4, [r0, #0x34]                  @ 0x08017D82
    b.n .L_08017dd6                      @ 0x08017D84
.L_08017d86:
    ldrb r3, [r1]                        @ 0x08017D86
    add.w r3, r0, r3, lsl #2             @ 0x08017D88
    ldr r3, [r3, #0x54]                  @ 0x08017D8C
    ldr r4, [r3]                         @ 0x08017D8E
    ldrb r3, [r1]                        @ 0x08017D90
    add.w r3, r0, r3, lsl #2             @ 0x08017D92
    ldr r3, [r3, #0x54]                  @ 0x08017D96
    ldr r5, [r3, #0x10]                  @ 0x08017D98
    ldr r3, [r1, #0x14]                  @ 0x08017D9A
    cmp r3, #0                           @ 0x08017D9C
    bne.n .L_08017dac                    @ 0x08017D9E
    ldr r3, [r1, #8]                     @ 0x08017DA0
    bfi r5, r3, #0, #7                   @ 0x08017DA2
    orrs r5, r5, #0x80000                @ 0x08017DA6
    b.n .L_08017dba                      @ 0x08017DAA
.L_08017dac:
    ldr r3, [r1, #8]                     @ 0x08017DAC
    str r3, [r1, #0x14]                  @ 0x08017DAE
    ldr r3, [r1, #8]                     @ 0x08017DB0
    bfi r5, r3, #0, #7                   @ 0x08017DB2
    orrs r5, r5, #0x80000                @ 0x08017DB6
.L_08017dba:
    ldrb r3, [r1]                        @ 0x08017DBA
    add.w r3, r0, r3, lsl #2             @ 0x08017DBC
    ldr r3, [r3, #0x54]                  @ 0x08017DC0
    str r5, [r3, #0x10]                  @ 0x08017DC2
    orrs r4, r4, #0x4000000              @ 0x08017DC4
    orrs r4, r4, #0x80000000             @ 0x08017DC8
    ldrb r1, [r1]                        @ 0x08017DCC
    add.w r0, r0, r1, lsl #2             @ 0x08017DCE
    ldr r0, [r0, #0x54]                  @ 0x08017DD2
    str r4, [r0]                         @ 0x08017DD4
.L_08017dd6:
    movs r0, r2                          @ 0x08017DD6
    uxtb r0, r0                          @ 0x08017DD8
    pop {r4, r5, r6, r7}                 @ 0x08017DDA
    bx lr                                @ 0x08017DDC
@ [v31-audit] fn_08017dde: otgfs_ep_set_stall (62 B): sets STALL on OTGFS endpoint.
.global fn_08017dde
.thumb_func
fn_08017dde:
    movs r2, r0                          @ 0x08017DDE
    movs r0, #0                          @ 0x08017DE0
    movs r3, #0                          @ 0x08017DE2
    ldrb r3, [r1, #1]                    @ 0x08017DE4
    cmp r3, #1                           @ 0x08017DE6
    bne.n .L_08017e08                    @ 0x08017DE8
    ldrb r1, [r1]                        @ 0x08017DEA
    add.w r1, r2, r1, lsl #2             @ 0x08017DEC
    ldr r3, [r1, #0x18]                  @ 0x08017DF0
    ldr r2, [r3]                         @ 0x08017DF2
    movs r1, r2                          @ 0x08017DF4
    lsrs r1, r1, #0x1f                   @ 0x08017DF6
    cmp r1, #0                           @ 0x08017DF8
    beq.n .L_08017e00                    @ 0x08017DFA
    orrs r2, r2, #0x40000000             @ 0x08017DFC
.L_08017e00:
    orrs r2, r2, #0x200000               @ 0x08017E00
    str r2, [r3]                         @ 0x08017E04
    b.n .L_08017e18                      @ 0x08017E06
.L_08017e08:
    ldrb r1, [r1]                        @ 0x08017E08
    add.w r1, r2, r1, lsl #2             @ 0x08017E0A
    ldr r2, [r1, #0x54]                  @ 0x08017E0E
    ldr r1, [r2]                         @ 0x08017E10
    orrs r1, r1, #0x200000               @ 0x08017E12
    str r1, [r2]                         @ 0x08017E16
.L_08017e18:
    uxtb r0, r0                          @ 0x08017E18
    bx lr                                @ 0x08017E1A
@ [v31-audit] fn_08017e1c: otgfs_ep_clear_stall (62 B): clears STALL and resets DATA0 PID on OTGFS endpoint.
.global fn_08017e1c
.thumb_func
fn_08017e1c:
    push {r4}                            @ 0x08017E1C
    movs r2, r0                          @ 0x08017E1E
    movs r0, #0                          @ 0x08017E20
    movs r3, #0                          @ 0x08017E22
    ldrb r3, [r1, #1]                    @ 0x08017E24
    cmp r3, #1                           @ 0x08017E26
    bne.n .L_08017e34                    @ 0x08017E28
    ldrb r3, [r1]                        @ 0x08017E2A
    add.w r2, r2, r3, lsl #2             @ 0x08017E2C
    ldr r3, [r2, #0x18]                  @ 0x08017E30
    b.n .L_08017e3c                      @ 0x08017E32
.L_08017e34:
    ldrb r3, [r1]                        @ 0x08017E34
    add.w r2, r2, r3, lsl #2             @ 0x08017E36
    ldr r3, [r2, #0x54]                  @ 0x08017E3A
.L_08017e3c:
    ldr r2, [r3]                         @ 0x08017E3C
    bics r2, r2, #0x200000               @ 0x08017E3E
    ldrb r4, [r1, #3]                    @ 0x08017E42
    cmp r4, #3                           @ 0x08017E44
    beq.n .L_08017e4e                    @ 0x08017E46
    ldrb r1, [r1, #3]                    @ 0x08017E48
    cmp r1, #2                           @ 0x08017E4A
    bne.n .L_08017e52                    @ 0x08017E4C
.L_08017e4e:
    orrs r2, r2, #0x10000000             @ 0x08017E4E
.L_08017e52:
    str r2, [r3]                         @ 0x08017E52
    uxtb r0, r0                          @ 0x08017E54
    pop {r4}                             @ 0x08017E56
    bx lr                                @ 0x08017E58
@ [v31-audit] fn_08017e5a: otgfs_read_daint_in (16 B): returns (DAINT & DAINTMSK) & 0xFFFF.
.global fn_08017e5a
.thumb_func
fn_08017e5a:
    movs r1, r0                          @ 0x08017E5A
    ldr r0, [r1, #0x10]                  @ 0x08017E5C
    ldr r0, [r0, #0x18]                  @ 0x08017E5E
    ldr r1, [r1, #0x10]                  @ 0x08017E60
    ldr r1, [r1, #0x1c]                  @ 0x08017E62
    ands r0, r1                          @ 0x08017E64
    lsrs r0, r0, #0x10                   @ 0x08017E66
    bx lr                                @ 0x08017E68
@ [v31-audit] fn_08017e6a: otgfs_read_diepint (20 B): returns active masked DIEPINT[ep].
.global fn_08017e6a
.thumb_func
fn_08017e6a:
    movs r2, r0                          @ 0x08017E6A
    uxtb r1, r1                          @ 0x08017E6C
    add.w r0, r2, r1, lsl #2             @ 0x08017E6E
    ldr r0, [r0, #0x54]                  @ 0x08017E72
    ldr r0, [r0, #8]                     @ 0x08017E74
    ldr r1, [r2, #0x10]                  @ 0x08017E76
    ldr r1, [r1, #0x14]                  @ 0x08017E78
    ands r0, r1                          @ 0x08017E7A
    bx lr                                @ 0x08017E7C
@ [v31-audit] fn_08017e7e: otgfs_read_daint_out (16 B): returns ((DAINT & DAINTMSK) >> 16) & 0xFFFF.
.global fn_08017e7e
.thumb_func
fn_08017e7e:
    movs r1, r0                          @ 0x08017E7E
    ldr r0, [r1, #0x10]                  @ 0x08017E80
    ldr r0, [r0, #0x18]                  @ 0x08017E82
    ldr r1, [r1, #0x10]                  @ 0x08017E84
    ldr r1, [r1, #0x1c]                  @ 0x08017E86
    ands r0, r1                          @ 0x08017E88
    uxth r0, r0                          @ 0x08017E8A
    bx lr                                @ 0x08017E8C
@ [v31-audit] fn_08017e8e: otgfs_ep0_out_start (22 B): arms OTGFS DOEPTSIZ0 for next SETUP packet.
.global fn_08017e8e
.thumb_func
fn_08017e8e:
    movs r1, #0                          @ 0x08017E8E
    orrs r1, r1, #0x60000000             @ 0x08017E90
    orrs r1, r1, #0x80000                @ 0x08017E94
    movs r2, #0x18                       @ 0x08017E98
    bfi r1, r2, #0, #7                   @ 0x08017E9A
    ldr r0, [r0, #0x54]                  @ 0x08017E9E
    str r1, [r0, #0x10]                  @ 0x08017EA0
    bx lr                                @ 0x08017EA2
@ fn_08017ea4 & fn_08017ec6 (strspn/strcspn, 0-caller) removed in v00.31
@ fn_08017ee8..08018024 (IAR soft-float __aeabi_ui2f/fdiv/cfcmple/cfrcmple, 352 B) removed in v00.31 (D1)
@ [v31-audit] fn_08018048: usb_hw_bsp_init (132 B): sets OTGFS USB clock div, enables OTGFS AHB clock and NVIC IRQ 67.
.global fn_08018048
.thumb_func
fn_08018048:
    push {r7, lr}                        @ 0x08018048
    ldr.n r0, .L_lit_08018134            @ 0x0801804A | SRAM: SystemCoreClock initialized to 0x02DC6C00 (48,000,000 Hz); deref'd by C9>=10 fault (0x2000028C)
    ldr r0, [r0]                         @ 0x0801804C
    ldr.n r1, .L_lit_08018138            @ 0x0801804E
    cmp r0, r1                           @ 0x08018050
    beq.n .L_0801806e                    @ 0x08018052
    ldr.n r1, .L_lit_0801813c            @ 0x08018054
    cmp r0, r1                           @ 0x08018056
    beq.n .L_08018078                    @ 0x08018058
    ldr.n r1, .L_lit_08018140            @ 0x0801805A
    cmp r0, r1                           @ 0x0801805C
    beq.n .L_08018080                    @ 0x0801805E
    ldr.n r1, .L_lit_08018144            @ 0x08018060
    cmp r0, r1                           @ 0x08018062
    beq.n .L_0801808a                    @ 0x08018064
    ldr.n r1, .L_lit_08018148            @ 0x08018066
    cmp r0, r1                           @ 0x08018068
    beq.n .L_08018094                    @ 0x0801806A
    b.n .L_0801809e                      @ 0x0801806C
.L_0801806e:
    movs.w r0, #0x400000                 @ 0x0801806E
    bl fn_08016a1c                       @ 0x08018072
    b.n .L_0801809e                      @ 0x08018076
.L_08018078:
    movs r0, #0                          @ 0x08018078
    bl fn_08016a1c                       @ 0x0801807A
    b.n .L_0801809e                      @ 0x0801807E
.L_08018080:
    movs.w r0, #0xc00000                 @ 0x08018080
    bl fn_08016a1c                       @ 0x08018084
    b.n .L_0801809e                      @ 0x08018088
.L_0801808a:
    movs.w r0, #0x800000                 @ 0x0801808A
    bl fn_08016a1c                       @ 0x0801808E
    b.n .L_0801809e                      @ 0x08018092
.L_08018094:
    movs.w r0, #0x8400000                @ 0x08018094
    bl fn_08016a1c                       @ 0x08018098
    b.n .L_0801809e                      @ 0x0801809C
.L_0801809e:
    movs r1, #1                          @ 0x0801809E
    mov.w r0, #0x1000                    @ 0x080180A0
    bl fn_08016bd6                       @ 0x080180A4
    movs r0, #0x43                       @ 0x080180A8
    strb.w r0, [sp]                      @ 0x080180AA
    movs r0, #1                          @ 0x080180AE
    strb.w r0, [sp, #1]                  @ 0x080180B0
    movs r0, #0                          @ 0x080180B4
    strb.w r0, [sp, #2]                  @ 0x080180B6
    movs r0, #1                          @ 0x080180BA
    strb.w r0, [sp, #3]                  @ 0x080180BC
    mov r0, sp                           @ 0x080180C0
    bl fn_0801660e                       @ 0x080180C2
    bl fn_080180cc                       @ 0x080180C6
    pop {r0, pc}                         @ 0x080180CA
@ [v31-audit] fn_080180cc: usb_hw_gpio_stub (2 B): empty no-op stub (bx lr) called once from fn_08018048.
.global fn_080180cc
.thumb_func
fn_080180cc:
    bx lr                                @ 0x080180CC
@ [v31-audit] fn_080180ce: delay_ms_20us (44 B): blocking millisecond delay using 20 us RAM_TICK_20US.
.global fn_080180ce
.thumb_func
fn_080180ce:
    push {r4, r5, r6, r7}                @ 0x080180CE
    movs r2, r0                          @ 0x080180D0
    ldr.n r3, .L_lit_0801814c            @ 0x080180D2 | SRAM: Monotonic 50 kHz (20 us) tick counter incremented in SysTick_Handler (0x20003F20)
    ldrd r4, r5, [r3]                    @ 0x080180D4
.L_080180d8:
    movs r0, r4                          @ 0x080180D8
    movs r1, r5                          @ 0x080180DA
    ldrd r6, r7, [r3]                    @ 0x080180DC
    subs r6, r6, r0                      @ 0x080180E0
    sbcs r7, r1                          @ 0x080180E2
    movs r0, #0x32                       @ 0x080180E4
    mul r0, r0, r2                       @ 0x080180E6
    movs r1, #0                          @ 0x080180EA
    cmp r1, r7                           @ 0x080180EC
    bhi.n .L_080180d8                    @ 0x080180EE
    blo.n .L_080180f6                    @ 0x080180F0
    cmp r0, r6                           @ 0x080180F2
    bhs.n .L_080180d8                    @ 0x080180F4
.L_080180f6:
    pop {r4, r5, r6, r7}                 @ 0x080180F6
    bx lr                                @ 0x080180F8
@ [v31-audit] fn_080180fa: delay_us_20us (86 B): blocking microsecond delay using 20 us RAM_TICK_20US.
.global fn_080180fa
.thumb_func
fn_080180fa:
    push.w {r3, r4, r6, r7, r8, sb}      @ 0x080180FA
    movs r1, #0x14                       @ 0x080180FE
    udiv r0, r0, r1                      @ 0x08018100
    cmp r0, #0                           @ 0x08018104
    bne.n .L_0801810a                    @ 0x08018106
    movs r0, #1                          @ 0x08018108
.L_0801810a:
    ldr.n r4, .L_lit_0801814c            @ 0x0801810A | SRAM: Monotonic 50 kHz (20 us) tick counter incremented in SysTick_Handler (0x20003F20)
    ldrd r2, r3, [r4]                    @ 0x0801810C
.L_08018110:
    movs r6, r2                          @ 0x08018110
    movs r7, r3                          @ 0x08018112
    ldrd r8, sb, [r4]                    @ 0x08018114
    subs.w r6, r8, r6                    @ 0x08018118
    sbcs.w r7, sb, r7                    @ 0x0801811C
    movs r1, #0                          @ 0x08018120
    cmp r1, r7                           @ 0x08018122
    bhi.n .L_08018110                    @ 0x08018124
    blo.n .L_0801812c                    @ 0x08018126
    cmp r0, r6                           @ 0x08018128
    bhs.n .L_08018110                    @ 0x0801812A
.L_0801812c:
    pop.w {r0, r4, r6, r7, r8, sb}       @ 0x0801812C
    bx lr                                @ 0x08018130
    .p2alignw 2, 0x0000         @ align pool/data to 4 bytes
.L_lit_08018134:
    .word RAM_SYSTEM_CORE_CLOCK     @ SRAM: SystemCoreClock initialized to 0x02DC6C00 (48,000,000 Hz); deref'd by C9>=10 fault (0x2000028C)
.L_lit_08018138:
    .word 0x02DC6C00                @ 0x02DC6C00
.L_lit_0801813c:
    .word 0x044AA200                @ 0x044AA200
.L_lit_08018140:
    .word 0x05B8D800                @ 0x05B8D800
.L_lit_08018144:
    .word 0x07270E00                @ 0x07270E00
.L_lit_08018148:
    .word 0x08954400                @ 0x08954400
.L_lit_0801814c:
    .word RAM_TICK_20US             @ SRAM: Monotonic 50 kHz (20 us) tick counter incremented in SysTick_Handler (0x20003F20)
@ ro_font_12x16_bitmap (2280 B, unreferenced since 10_rodata redirects 12x16 desc to 5x8) removed in v00.31

