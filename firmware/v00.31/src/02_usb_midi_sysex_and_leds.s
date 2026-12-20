@ =============================================================================
@ 02_usb_midi_sysex_and_leds.s — USB-MIDI packet TX/RX, SysEx handler, Note Repeat & 74HC595 LED PWM
@ Stock range: 0x0800C454..0x0800E0E7 (7316 bytes)
@ =============================================================================
.syntax unified
.cpu cortex-m4
.thumb
.include "hw_regs.inc"
.include "sram_map.inc"

.section .app_code.02, "ax", %progbits
    .p2align 2


@ usb_midi_enqueue_pkt (actually AT32 BSP gpio_pin_remap_config, 928 B) removed in v00.31 (K1);
@ its 3 constant boot calls in 05_timers_adc_pads_and_favs.s were replaced with direct IOMUX RMW writes.
.global fn_0800c7f4
.thumb_func
fn_0800c7f4:
    movs r0, #0                          @ 0x0800C7F4
    ldr.w r1, .L_lit_0800d178            @ 0x0800C7F6 | SRAM: Unit MIDI SysEx Device ID byte (0x20003FEF)
    strb r0, [r1]                        @ 0x0800C7FA
    movs r0, #0                          @ 0x0800C7FC
    ldr.w r1, .L_lit_0800d17c            @ 0x0800C7FE | SRAM: USB-MIDI TX ring write offset (& 0x1FF) (0x20003FA8)
    strh r0, [r1]                        @ 0x0800C802
    movs r0, #0                          @ 0x0800C804
    ldr.w r1, .L_lit_0800d180            @ 0x0800C806 | SRAM: USB-MIDI TX ring read offset (& 0x1FF) (0x20003FAA)
    strh r0, [r1]                        @ 0x0800C80A
    movs r0, #0                          @ 0x0800C80C
    ldr.w r1, .L_lit_0800d184            @ 0x0800C80E | SRAM: 1 when external USB-MIDI 0xF8 Clock is locking Arp/NR (0x20003FF3)
    strb r0, [r1]                        @ 0x0800C812
    bx lr                                @ 0x0800C814

@ ---- usb_midi_send_note_on (stock 0x0800C816) ----
@ Emit USB-MIDI Note On (CIN 0x09)
.global usb_midi_send_note_on
.thumb_func
usb_midi_send_note_on:
    push {r4, r5, r6}                    @ 0x0800C816
    movs r3, r1                          @ 0x0800C818
    sxth r3, r3                          @ 0x0800C81A
    cmp r3, #0x80                        @ 0x0800C81C
    blt.n .L_0800c824                    @ 0x0800C81E
    movs r1, #0x7f                       @ 0x0800C820
    b.n .L_0800c82e                      @ 0x0800C822
.L_0800c824:
    movs r3, r1                          @ 0x0800C824
    sxth r3, r3                          @ 0x0800C826
    cmp r3, #0                           @ 0x0800C828
    bpl.n .L_0800c82e                    @ 0x0800C82A
    movs r1, #0                          @ 0x0800C82C
.L_0800c82e:
    ldr.w r3, .L_lit_0800d17c            @ 0x0800C82E | SRAM: USB-MIDI TX ring write offset (& 0x1FF) (0x20003FA8)
    ldr.w r4, .L_lit_0800d188            @ 0x0800C832 | SRAM: USB-MIDI 4-byte packet TX ring buffer (512 B) (0x20002BC0)
    movs r5, #9                          @ 0x0800C836
    ldrh r6, [r3]                        @ 0x0800C838
    strb r5, [r4, r6]                    @ 0x0800C83A
    orrs r0, r0, #0x90                   @ 0x0800C83C
    ldrh r5, [r3]                        @ 0x0800C840
    add r5, r4                           @ 0x0800C842
    strb r0, [r5, #1]                    @ 0x0800C844
    ldrh r0, [r3]                        @ 0x0800C846
    add r0, r4                           @ 0x0800C848
    strb r1, [r0, #2]                    @ 0x0800C84A
    ldrh r0, [r3]                        @ 0x0800C84C
    add r0, r4                           @ 0x0800C84E
    strb r2, [r0, #3]                    @ 0x0800C850
    ldrh r0, [r3]                        @ 0x0800C852
    .inst.n 0x1D00              @ adds r0, r0, #4                  ; 0x0800C854
    lsls r0, r0, #0x17                   @ 0x0800C856
    lsrs r0, r0, #0x17                   @ 0x0800C858
    strh r0, [r3]                        @ 0x0800C85A
    pop {r4, r5, r6}                     @ 0x0800C85C
    bx lr                                @ 0x0800C85E

@ ---- usb_midi_send_note_off (stock 0x0800C860) ----
@ Emit USB-MIDI Note Off (CIN 0x08)
.global usb_midi_send_note_off
.thumb_func
usb_midi_send_note_off:
    push {r4, r5, r6}                    @ 0x0800C860
    movs r3, r1                          @ 0x0800C862
    sxth r3, r3                          @ 0x0800C864
    cmp r3, #0x80                        @ 0x0800C866
    blt.n .L_0800c86e                    @ 0x0800C868
    movs r1, #0x7f                       @ 0x0800C86A
    b.n .L_0800c878                      @ 0x0800C86C
.L_0800c86e:
    movs r3, r1                          @ 0x0800C86E
    sxth r3, r3                          @ 0x0800C870
    cmp r3, #0                           @ 0x0800C872
    bpl.n .L_0800c878                    @ 0x0800C874
    movs r1, #0                          @ 0x0800C876
.L_0800c878:
    ldr.w r3, .L_lit_0800d17c            @ 0x0800C878 | SRAM: USB-MIDI TX ring write offset (& 0x1FF) (0x20003FA8)
    ldr.w r4, .L_lit_0800d188            @ 0x0800C87C | SRAM: USB-MIDI 4-byte packet TX ring buffer (512 B) (0x20002BC0)
    movs r5, #8                          @ 0x0800C880
    ldrh r6, [r3]                        @ 0x0800C882
    strb r5, [r4, r6]                    @ 0x0800C884
    orrs r0, r0, #0x80                   @ 0x0800C886
    ldrh r5, [r3]                        @ 0x0800C88A
    add r5, r4                           @ 0x0800C88C
    strb r0, [r5, #1]                    @ 0x0800C88E
    ldrh r0, [r3]                        @ 0x0800C890
    add r0, r4                           @ 0x0800C892
    strb r1, [r0, #2]                    @ 0x0800C894
    ldrh r0, [r3]                        @ 0x0800C896
    add r0, r4                           @ 0x0800C898
    strb r2, [r0, #3]                    @ 0x0800C89A
    ldrh r0, [r3]                        @ 0x0800C89C
    .inst.n 0x1D00              @ adds r0, r0, #4                  ; 0x0800C89E
    lsls r0, r0, #0x17                   @ 0x0800C8A0
    lsrs r0, r0, #0x17                   @ 0x0800C8A2
    strh r0, [r3]                        @ 0x0800C8A4
    pop {r4, r5, r6}                     @ 0x0800C8A6
    bx lr                                @ 0x0800C8A8

@ ---- usb_midi_send_cc (stock 0x0800C8AA) ----
@ Emit USB-MIDI Control Change (CIN 0x0B)
.global usb_midi_send_cc
.thumb_func
usb_midi_send_cc:
    push {r4, r5, r6}                    @ 0x0800C8AA
    ldr.w r3, .L_lit_0800d17c            @ 0x0800C8AC | SRAM: USB-MIDI TX ring write offset (& 0x1FF) (0x20003FA8)
    ldr.w r4, .L_lit_0800d188            @ 0x0800C8B0 | SRAM: USB-MIDI 4-byte packet TX ring buffer (512 B) (0x20002BC0)
    movs r5, #0xb                        @ 0x0800C8B4
    ldrh r6, [r3]                        @ 0x0800C8B6
    strb r5, [r4, r6]                    @ 0x0800C8B8
    orrs r0, r0, #0xb0                   @ 0x0800C8BA
    ldrh r5, [r3]                        @ 0x0800C8BE
    add r5, r4                           @ 0x0800C8C0
    strb r0, [r5, #1]                    @ 0x0800C8C2
    ldrh r0, [r3]                        @ 0x0800C8C4
    add r0, r4                           @ 0x0800C8C6
    strb r1, [r0, #2]                    @ 0x0800C8C8
    ldrh r0, [r3]                        @ 0x0800C8CA
    add r0, r4                           @ 0x0800C8CC
    strb r2, [r0, #3]                    @ 0x0800C8CE
    ldrh r0, [r3]                        @ 0x0800C8D0
    .inst.n 0x1D00              @ adds r0, r0, #4                  ; 0x0800C8D2
    lsls r0, r0, #0x17                   @ 0x0800C8D4
    lsrs r0, r0, #0x17                   @ 0x0800C8D6
    strh r0, [r3]                        @ 0x0800C8D8
    pop {r4, r5, r6}                     @ 0x0800C8DA
    bx lr                                @ 0x0800C8DC

@ ---- usb_midi_send_poly_at (stock 0x0800C8DE) ----
@ Emit USB-MIDI Poly Aftertouch (CIN 0x0A)
.global usb_midi_send_poly_at
.thumb_func
usb_midi_send_poly_at:
    push {r4, r5, r6}                    @ 0x0800C8DE
    ldr.w r3, .L_lit_0800d17c            @ 0x0800C8E0 | SRAM: USB-MIDI TX ring write offset (& 0x1FF) (0x20003FA8)
    ldr.w r4, .L_lit_0800d188            @ 0x0800C8E4 | SRAM: USB-MIDI 4-byte packet TX ring buffer (512 B) (0x20002BC0)
    movs r5, #0xa                        @ 0x0800C8E8
    ldrh r6, [r3]                        @ 0x0800C8EA
    strb r5, [r4, r6]                    @ 0x0800C8EC
    orrs r0, r0, #0xa0                   @ 0x0800C8EE
    ldrh r5, [r3]                        @ 0x0800C8F2
    add r5, r4                           @ 0x0800C8F4
    strb r0, [r5, #1]                    @ 0x0800C8F6
    ldrh r0, [r3]                        @ 0x0800C8F8
    add r0, r4                           @ 0x0800C8FA
    strb r1, [r0, #2]                    @ 0x0800C8FC
    ldrh r0, [r3]                        @ 0x0800C8FE
    add r0, r4                           @ 0x0800C900
    strb r2, [r0, #3]                    @ 0x0800C902
    ldrh r0, [r3]                        @ 0x0800C904
    .inst.n 0x1D00              @ adds r0, r0, #4                  ; 0x0800C906
    lsls r0, r0, #0x17                   @ 0x0800C908
    lsrs r0, r0, #0x17                   @ 0x0800C90A
    strh r0, [r3]                        @ 0x0800C90C
    pop {r4, r5, r6}                     @ 0x0800C90E
    bx lr                                @ 0x0800C910

@ ---- usb_midi_send_ch_at (stock 0x0800C912) ----
@ Emit USB-MIDI Channel Aftertouch (CIN 0x0D)
.global usb_midi_send_ch_at
.thumb_func
usb_midi_send_ch_at:
    push {r4, r5}                        @ 0x0800C912
    ldr.w r2, .L_lit_0800d17c            @ 0x0800C914 | SRAM: USB-MIDI TX ring write offset (& 0x1FF) (0x20003FA8)
    ldr.w r3, .L_lit_0800d188            @ 0x0800C918 | SRAM: USB-MIDI 4-byte packet TX ring buffer (512 B) (0x20002BC0)
    movs r4, #0xd                        @ 0x0800C91C
    ldrh r5, [r2]                        @ 0x0800C91E
    strb r4, [r3, r5]                    @ 0x0800C920
    orrs r0, r0, #0xd0                   @ 0x0800C922
    ldrh r4, [r2]                        @ 0x0800C926
    add r4, r3                           @ 0x0800C928
    strb r0, [r4, #1]                    @ 0x0800C92A
    ldrh r0, [r2]                        @ 0x0800C92C
    add r0, r3                           @ 0x0800C92E
    strb r1, [r0, #2]                    @ 0x0800C930
    movs r0, #0                          @ 0x0800C932
    ldrh r1, [r2]                        @ 0x0800C934
    add r1, r3                           @ 0x0800C936
    strb r0, [r1, #3]                    @ 0x0800C938
    ldrh r0, [r2]                        @ 0x0800C93A
    .inst.n 0x1D00              @ adds r0, r0, #4                  ; 0x0800C93C
    lsls r0, r0, #0x17                   @ 0x0800C93E
    lsrs r0, r0, #0x17                   @ 0x0800C940
    strh r0, [r2]                        @ 0x0800C942
    pop {r4, r5}                         @ 0x0800C944
    bx lr                                @ 0x0800C946

@ ---- usb_midi_send_pb (stock 0x0800C948) ----
@ Emit USB-MIDI Pitch Bend (CIN 0x0E)
.global usb_midi_send_pb
.thumb_func
usb_midi_send_pb:
    push {r4, r5}                        @ 0x0800C948
    ldr.w r2, .L_lit_0800d17c            @ 0x0800C94A | SRAM: USB-MIDI TX ring write offset (& 0x1FF) (0x20003FA8)
    ldr.w r3, .L_lit_0800d188            @ 0x0800C94E | SRAM: USB-MIDI 4-byte packet TX ring buffer (512 B) (0x20002BC0)
    movs r4, #0xe                        @ 0x0800C952
    ldrh r5, [r2]                        @ 0x0800C954
    strb r4, [r3, r5]                    @ 0x0800C956
    orrs r0, r0, #0xe0                   @ 0x0800C958
    ldrh r4, [r2]                        @ 0x0800C95C
    add r4, r3                           @ 0x0800C95E
    strb r0, [r4, #1]                    @ 0x0800C960
    ands r0, r1, #0x7f                   @ 0x0800C962
    ldrh r4, [r2]                        @ 0x0800C966
    add r4, r3                           @ 0x0800C968
    strb r0, [r4, #2]                    @ 0x0800C96A
    uxth r1, r1                          @ 0x0800C96C
    asrs r1, r1, #7                      @ 0x0800C96E
    ands r1, r1, #0x7f                   @ 0x0800C970
    ldrh r0, [r2]                        @ 0x0800C974
    add r0, r3                           @ 0x0800C976
    strb r1, [r0, #3]                    @ 0x0800C978
    ldrh r0, [r2]                        @ 0x0800C97A
    .inst.n 0x1D00              @ adds r0, r0, #4                  ; 0x0800C97C
    lsls r0, r0, #0x17                   @ 0x0800C97E
    lsrs r0, r0, #0x17                   @ 0x0800C980
    strh r0, [r2]                        @ 0x0800C982
    pop {r4, r5}                         @ 0x0800C984
    bx lr                                @ 0x0800C986

@ ---- usb_midi_100us_service (stock 0x0800C988) ----
@ TMR3 100 us USB-MIDI RX poll + TX batch flush + 1 s MIDI Clock watchdog
.global usb_midi_100us_service
.thumb_func
usb_midi_100us_service:
    push {r3, r4, r5, lr}                @ 0x0800C988
    bl usb_midi_poll_rx                  @ 0x0800C98A | Parse incoming 4-byte USB-MIDI packets & reassemble Sys
    bl usb_midi_flush_tx                 @ 0x0800C98E | Batch up to 32 B from TX ring -> usbd_send_ep(0x83)
    ldr.w r0, .L_lit_0800d184            @ 0x0800C992 | SRAM: 1 when external USB-MIDI 0xF8 Clock is locking Arp/NR (0x20003FF3)
    ldrb r1, [r0]                        @ 0x0800C996
    cmp r1, #1                           @ 0x0800C998
    bne.n .L_0800c9c6                    @ 0x0800C99A
    ldr.w r1, .L_lit_0800d18c            @ 0x0800C99C | SRAM: 1 s external MIDI clock loss watchdog timestamp (0x20003ED8)
    ldrd r2, r3, [r1]                    @ 0x0800C9A0
    ldr.w r1, .L_lit_0800d190            @ 0x0800C9A4 | SRAM: Monotonic 50 kHz (20 us) tick counter incremented in SysTick_Handler (0x20003F20)
    ldrd r4, r5, [r1]                    @ 0x0800C9A8
    subs r2, r4, r2                      @ 0x0800C9AC
    sbcs.w r3, r5, r3                    @ 0x0800C9AE
    movw r4, #0xc351                     @ 0x0800C9B2
    movs r5, #0                          @ 0x0800C9B6
    cmp r3, r5                           @ 0x0800C9B8
    blo.n .L_0800c9c6                    @ 0x0800C9BA
    bhi.n .L_0800c9c2                    @ 0x0800C9BC
    cmp r2, r4                           @ 0x0800C9BE
    blo.n .L_0800c9c6                    @ 0x0800C9C0
.L_0800c9c2:
    movs r1, #0                          @ 0x0800C9C2
    strb r1, [r0]                        @ 0x0800C9C4
.L_0800c9c6:
    pop {r0, r4, r5, pc}                 @ 0x0800C9C6

@ ---- usb_midi_flush_tx (stock 0x0800C9C8) ----
@ Batch up to 32 B from TX ring -> usbd_send_ep(0x83)
.global usb_midi_flush_tx
.thumb_func
usb_midi_flush_tx:
    push {r3, r4, r5, lr}                @ 0x0800C9C8
    movs r2, #0                          @ 0x0800C9CA
    ldr.w r1, .L_lit_0800d194            @ 0x0800C9CC | SRAM: USB EP 0x83 MIDI TX idle flag (1=ready, 0=busy) (0x20000430)
    ldrb r0, [r1]                        @ 0x0800C9D0
    cmp r0, #0                           @ 0x0800C9D2
    bne.n .L_0800c9fc                    @ 0x0800C9D4
    ldr.w r0, .L_lit_0800d198            @ 0x0800C9D6 | SRAM: 5 ms (250 ticks) USB EP 0x83 IN completion watchdog (0x20003EE8)
    ldrd r2, r3, [r0]                    @ 0x0800C9DA
    ldr.w r0, .L_lit_0800d190            @ 0x0800C9DE | SRAM: Monotonic 50 kHz (20 us) tick counter incremented in SysTick_Handler (0x20003F20)
    ldrd r4, r5, [r0]                    @ 0x0800C9E2
    subs r2, r4, r2                      @ 0x0800C9E6
    sbcs.w r3, r5, r3                    @ 0x0800C9E8
    cmp r3, #0                           @ 0x0800C9EC
    blo.n .L_0800c9fa                    @ 0x0800C9EE
    bhi.n .L_0800c9f6                    @ 0x0800C9F0
    cmp r2, #0xfa                        @ 0x0800C9F2
    blo.n .L_0800c9fa                    @ 0x0800C9F4
.L_0800c9f6:
    movs r0, #1                          @ 0x0800C9F6
    strb r0, [r1]                        @ 0x0800C9F8
.L_0800c9fa:
    b.n .L_0800ca5a                      @ 0x0800C9FA
.L_0800c9fc:
    ldr.w r0, .L_lit_0800d190            @ 0x0800C9FC | SRAM: Monotonic 50 kHz (20 us) tick counter incremented in SysTick_Handler (0x20003F20)
    ldrd r0, r1, [r0]                    @ 0x0800CA00
    ldr.w r3, .L_lit_0800d198            @ 0x0800CA04 | SRAM: 5 ms (250 ticks) USB EP 0x83 IN completion watchdog (0x20003EE8)
    strd r0, r1, [r3]                    @ 0x0800CA08
    ldr.w r0, .L_lit_0800d17c            @ 0x0800CA0C | SRAM: USB-MIDI TX ring write offset (& 0x1FF) (0x20003FA8)
    ldr.w r1, .L_lit_0800d180            @ 0x0800CA10 | SRAM: USB-MIDI TX ring read offset (& 0x1FF) (0x20003FAA)
    ldrh r3, [r1]                        @ 0x0800CA14
    ldrh r4, [r0]                        @ 0x0800CA16
    cmp r3, r4                           @ 0x0800CA18
    beq.n .L_0800ca5a                    @ 0x0800CA1A
    b.n .L_0800ca3c                      @ 0x0800CA1C
.L_0800ca1e:
    ldr.w r3, .L_lit_0800d188            @ 0x0800CA1E | SRAM: USB-MIDI 4-byte packet TX ring buffer (512 B) (0x20002BC0)
    ldrh r4, [r1]                        @ 0x0800CA22
    ldrb r3, [r3, r4]                    @ 0x0800CA24
    ldr.w r4, .L_lit_0800d62c            @ 0x0800CA26 | SRAM: 32 B EP 0x83 USB-MIDI bulk IN transfer staging packet (0x20003D38)
    movs r5, r2                          @ 0x0800CA2A
    uxtb r5, r5                          @ 0x0800CA2C
    strb r3, [r4, r5]                    @ 0x0800CA2E
    .inst.n 0x1C52              @ adds r2, r2, #1                  ; 0x0800CA30
    ldrh r3, [r1]                        @ 0x0800CA32
    .inst.n 0x1C5B              @ adds r3, r3, #1                  ; 0x0800CA34
    lsls r3, r3, #0x17                   @ 0x0800CA36
    lsrs r3, r3, #0x17                   @ 0x0800CA38
    strh r3, [r1]                        @ 0x0800CA3A
.L_0800ca3c:
    ldrh r3, [r1]                        @ 0x0800CA3C
    ldrh r4, [r0]                        @ 0x0800CA3E
    cmp r3, r4                           @ 0x0800CA40
    beq.n .L_0800ca4c                    @ 0x0800CA42
    movs r3, r2                          @ 0x0800CA44
    uxtb r3, r3                          @ 0x0800CA46
    cmp r3, #0x20                        @ 0x0800CA48
    blt.n .L_0800ca1e                    @ 0x0800CA4A
.L_0800ca4c:
    uxtb r2, r2                          @ 0x0800CA4C
    uxth r2, r2                          @ 0x0800CA4E
    ldr.w r1, .L_lit_0800d62c            @ 0x0800CA50 | SRAM: 32 B EP 0x83 USB-MIDI bulk IN transfer staging packet (0x20003D38)
    movs r0, #0x83                       @ 0x0800CA54
    bl usbd_send_ep                      @ 0x0800CA56 | Send IN packet via OTGFS EP (r0=ep 0x81/0x83, r1=buf, r
.L_0800ca5a:
    pop {r0, r4, r5, pc}                 @ 0x0800CA5A

@ ---- usb_midi_poll_rx (stock 0x0800CA5C) ----
@ Parse incoming 4-byte USB-MIDI packets & reassemble SysEx into 0x20003640
.global usb_midi_poll_rx
.thumb_func
usb_midi_poll_rx:
    push {r3, r4, r5, r6, r7, lr}        @ 0x0800CA5C
    movs r5, #0                          @ 0x0800CA5E
    ldr.w r6, .L_lit_0800d630            @ 0x0800CA60 | SRAM: OTGFS USB device stack handle (`udev`, +0x112=0x20000546 conn_state) (0x20000434)
    ldrb.w r0, [r6, #0x112]              @ 0x0800CA64
    cmp r0, #3                           @ 0x0800CA68
    bne.w .L_0800cbba                    @ 0x0800CA6A
    ldr.w r7, .L_lit_0800d634            @ 0x0800CA6E | SRAM: USB EP 0x02 MIDI RX pending flag (1=packet ready) (0x20004019)
    ldrb r0, [r7]                        @ 0x0800CA72
    cmp r0, #1                           @ 0x0800CA74
    bne.w .L_0800cbba                    @ 0x0800CA76
    movs r4, #0                          @ 0x0800CA7A
    b.n .L_0800ca9e                      @ 0x0800CA7C
.L_0800ca7e:
    add.w r0, sp, #1                     @ 0x0800CA7E
    bl usb_midi_rx_channel_dispatch      @ 0x0800CA82 | Dispatch USB-MIDI Ch/RT msgs to SAM2635 (contains v0.23
.L_0800ca86:
    movs r0, r5                          @ 0x0800CA86
    uxtb r0, r0                          @ 0x0800CA88
    cmp r0, #0                           @ 0x0800CA8A
    beq.n .L_0800ca9e                    @ 0x0800CA8C
    ldr.w r0, .L_lit_0800d638            @ 0x0800CA8E | SRAM: Incoming USB-MIDI SysEx assembly buffer (0x20003640)
    bl sysex_dispatch                    @ 0x0800CA92 | Handle Universal Device Inquiry (0x06 01) & Akai F0 47 
    movs r0, #0                          @ 0x0800CA96
    ldr.w r1, .L_lit_0800d63c            @ 0x0800CA98 | SRAM: Incoming SysEx byte length in RAM_SYSEX_RX_BUF (0x20003FAC)
    strh r0, [r1]                        @ 0x0800CA9C
.L_0800ca9e:
    ldr.w r1, .L_lit_0800d640            @ 0x0800CA9E | SRAM: USB EP 0x02 received MIDI byte count (up to 32 B) (0x20004018)
    ldrb r0, [r1]                        @ 0x0800CAA2
    cmp r0, #4                           @ 0x0800CAA4
    blt.w .L_0800cba8                    @ 0x0800CAA6
    ldr.w r2, .L_lit_0800d644            @ 0x0800CAAA | SRAM: 32 B EP 0x02 USB-MIDI bulk OUT RX staging buffer (0x20003D78)
    movs r0, r4                          @ 0x0800CAAE
    uxtb r0, r0                          @ 0x0800CAB0
    ldrb r0, [r2, r0]                    @ 0x0800CAB2
    strb.w r0, [sp]                      @ 0x0800CAB4
    .inst.n 0x1C64              @ adds r4, r4, #1                  ; 0x0800CAB8
    mov r0, sp                           @ 0x0800CABA
    movs r3, r4                          @ 0x0800CABC
    uxtb r3, r3                          @ 0x0800CABE
    ldrb r3, [r2, r3]                    @ 0x0800CAC0
    strb r3, [r0, #1]                    @ 0x0800CAC2
    .inst.n 0x1C64              @ adds r4, r4, #1                  ; 0x0800CAC4
    movs r3, r4                          @ 0x0800CAC6
    uxtb r3, r3                          @ 0x0800CAC8
    ldrb r3, [r2, r3]                    @ 0x0800CACA
    strb r3, [r0, #2]                    @ 0x0800CACC
    .inst.n 0x1C64              @ adds r4, r4, #1                  ; 0x0800CACE
    movs r3, r4                          @ 0x0800CAD0
    uxtb r3, r3                          @ 0x0800CAD2
    ldrb r2, [r2, r3]                    @ 0x0800CAD4
    strb r2, [r0, #3]                    @ 0x0800CAD6
    .inst.n 0x1C64              @ adds r4, r4, #1                  ; 0x0800CAD8
    ldrb r2, [r1]                        @ 0x0800CADA
    .inst.n 0x1F12              @ subs r2, r2, #4                  ; 0x0800CADC
    strb r2, [r1]                        @ 0x0800CADE
    ldrb.w r1, [sp]                      @ 0x0800CAE0
    ands r1, r1, #0xf                    @ 0x0800CAE4
    uxtb r1, r1                          @ 0x0800CAE8
    cmp r1, #4                           @ 0x0800CAEA
    beq.n .L_0800cb32                    @ 0x0800CAEC
    blo.n .L_0800ca7e                    @ 0x0800CAEE
    cmp r1, #6                           @ 0x0800CAF0
    beq.n .L_0800cb68                    @ 0x0800CAF2
    blo.n .L_0800cb90                    @ 0x0800CAF4
    cmp r1, #7                           @ 0x0800CAF6
    bne.n .L_0800ca7e                    @ 0x0800CAF8
    movs r5, #1                          @ 0x0800CAFA
    ldr.w r1, .L_lit_0800d63c            @ 0x0800CAFC | SRAM: Incoming SysEx byte length in RAM_SYSEX_RX_BUF (0x20003FAC)
    ldr.w r2, .L_lit_0800d638            @ 0x0800CB00 | SRAM: Incoming USB-MIDI SysEx assembly buffer (0x20003640)
    ldrb r3, [r0, #1]                    @ 0x0800CB04
    ldrh.w ip, [r1]                      @ 0x0800CB06
    strb.w r3, [r2, ip]                  @ 0x0800CB0A
    ldrh r3, [r1]                        @ 0x0800CB0E
    .inst.n 0x1C5B              @ adds r3, r3, #1                  ; 0x0800CB10
    strh r3, [r1]                        @ 0x0800CB12
    ldrb r3, [r0, #2]                    @ 0x0800CB14
    ldrh.w ip, [r1]                      @ 0x0800CB16
    strb.w r3, [r2, ip]                  @ 0x0800CB1A
    ldrh r3, [r1]                        @ 0x0800CB1E
    .inst.n 0x1C5B              @ adds r3, r3, #1                  ; 0x0800CB20
    strh r3, [r1]                        @ 0x0800CB22
    ldrb r0, [r0, #3]                    @ 0x0800CB24
    ldrh r3, [r1]                        @ 0x0800CB26
    strb r0, [r2, r3]                    @ 0x0800CB28
    ldrh r0, [r1]                        @ 0x0800CB2A
    .inst.n 0x1C40              @ adds r0, r0, #1                  ; 0x0800CB2C
    strh r0, [r1]                        @ 0x0800CB2E
    b.n .L_0800ca86                      @ 0x0800CB30
.L_0800cb32:
    ldr.w r1, .L_lit_0800d63c            @ 0x0800CB32 | SRAM: Incoming SysEx byte length in RAM_SYSEX_RX_BUF (0x20003FAC)
    ldr.w r2, .L_lit_0800d638            @ 0x0800CB36 | SRAM: Incoming USB-MIDI SysEx assembly buffer (0x20003640)
    ldrb r3, [r0, #1]                    @ 0x0800CB3A
    ldrh.w ip, [r1]                      @ 0x0800CB3C
    strb.w r3, [r2, ip]                  @ 0x0800CB40
    ldrh r3, [r1]                        @ 0x0800CB44
    .inst.n 0x1C5B              @ adds r3, r3, #1                  ; 0x0800CB46
    strh r3, [r1]                        @ 0x0800CB48
    ldrb r3, [r0, #2]                    @ 0x0800CB4A
    ldrh.w ip, [r1]                      @ 0x0800CB4C
    strb.w r3, [r2, ip]                  @ 0x0800CB50
    ldrh r3, [r1]                        @ 0x0800CB54
    .inst.n 0x1C5B              @ adds r3, r3, #1                  ; 0x0800CB56
    strh r3, [r1]                        @ 0x0800CB58
    ldrb r0, [r0, #3]                    @ 0x0800CB5A
    ldrh r3, [r1]                        @ 0x0800CB5C
    strb r0, [r2, r3]                    @ 0x0800CB5E
    ldrh r0, [r1]                        @ 0x0800CB60
    .inst.n 0x1C40              @ adds r0, r0, #1                  ; 0x0800CB62
    strh r0, [r1]                        @ 0x0800CB64
    b.n .L_0800ca86                      @ 0x0800CB66
.L_0800cb68:
    movs r5, #1                          @ 0x0800CB68
    ldr.w r1, .L_lit_0800d63c            @ 0x0800CB6A | SRAM: Incoming SysEx byte length in RAM_SYSEX_RX_BUF (0x20003FAC)
    ldr.w r2, .L_lit_0800d638            @ 0x0800CB6E | SRAM: Incoming USB-MIDI SysEx assembly buffer (0x20003640)
    ldrb r3, [r0, #1]                    @ 0x0800CB72
    ldrh.w ip, [r1]                      @ 0x0800CB74
    strb.w r3, [r2, ip]                  @ 0x0800CB78
    ldrh r3, [r1]                        @ 0x0800CB7C
    .inst.n 0x1C5B              @ adds r3, r3, #1                  ; 0x0800CB7E
    strh r3, [r1]                        @ 0x0800CB80
    ldrb r0, [r0, #2]                    @ 0x0800CB82
    ldrh r3, [r1]                        @ 0x0800CB84
    strb r0, [r2, r3]                    @ 0x0800CB86
    ldrh r0, [r1]                        @ 0x0800CB88
    .inst.n 0x1C40              @ adds r0, r0, #1                  ; 0x0800CB8A
    strh r0, [r1]                        @ 0x0800CB8C
    b.n .L_0800ca86                      @ 0x0800CB8E
.L_0800cb90:
    movs r5, #1                          @ 0x0800CB90
    ldr.w r1, .L_lit_0800d63c            @ 0x0800CB92 | SRAM: Incoming SysEx byte length in RAM_SYSEX_RX_BUF (0x20003FAC)
    ldrb r0, [r0, #1]                    @ 0x0800CB96
    ldr.w r2, .L_lit_0800d638            @ 0x0800CB98 | SRAM: Incoming USB-MIDI SysEx assembly buffer (0x20003640)
    ldrh r3, [r1]                        @ 0x0800CB9C
    strb r0, [r2, r3]                    @ 0x0800CB9E
    ldrh r0, [r1]                        @ 0x0800CBA0
    .inst.n 0x1C40              @ adds r0, r0, #1                  ; 0x0800CBA2
    strh r0, [r1]                        @ 0x0800CBA4
    b.n .L_0800ca86                      @ 0x0800CBA6
.L_0800cba8:
    movs r0, #0                          @ 0x0800CBA8
    strb r0, [r7]                        @ 0x0800CBAA
    movs r3, #0x20                       @ 0x0800CBAC
    ldr.w r2, .L_lit_0800d644            @ 0x0800CBAE | SRAM: 32 B EP 0x02 USB-MIDI bulk OUT RX staging buffer (0x20003D78)
    movs r1, #2                          @ 0x0800CBB2
    movs r0, r6                          @ 0x0800CBB4
    bl usbd_ept_recv                     @ 0x0800CBB6 | Arm OUT endpoint RX buffer [M3/M4 HLE hook]
.L_0800cbba:
    pop {r0, r4, r5, r6, r7, pc}         @ 0x0800CBBA

@ ---- sysex_dispatch (stock 0x0800CBBC) ----
@ Handle Universal Device Inquiry (0x06 01) & Akai F0 47 7F 50 <cmd> SysEx
.global sysex_dispatch
.thumb_func
sysex_dispatch:
    push {r1, r2, r3, r4, r5, r6, r7, lr} @ 0x0800CBBC
    ldrb r1, [r0]                        @ 0x0800CBBE
    cmp r1, #0xf0                        @ 0x0800CBC0
    bne.w .L_0800d09e                    @ 0x0800CBC2
    ldrb r1, [r0, #1]                    @ 0x0800CBC6
    cmp r1, #0x7e                        @ 0x0800CBC8
    bne.n .L_0800cc88                    @ 0x0800CBCA
    ldrb r1, [r0, #3]                    @ 0x0800CBCC
    cmp r1, #6                           @ 0x0800CBCE
    bne.w .L_0800d09e                    @ 0x0800CBD0
    ldrb r1, [r0, #4]                    @ 0x0800CBD4
    cmp r1, #1                           @ 0x0800CBD6
    bne.w .L_0800d09e                    @ 0x0800CBD8
    ldr.w r4, .L_lit_0800d648            @ 0x0800CBDC | SRAM: SysEx reply assembly buffer (224 B Preset / 35 B Device Inquiry -> EP 0x83) (0x20003540)
    movs r1, r4                          @ 0x0800CBE0
    movs r2, #0xf0                       @ 0x0800CBE2
    strb r2, [r1]                        @ 0x0800CBE4
    .inst.n 0x1C49              @ adds r1, r1, #1                  ; 0x0800CBE6
    movs r2, #0x7e                       @ 0x0800CBE8
    strb r2, [r1]                        @ 0x0800CBEA
    .inst.n 0x1C49              @ adds r1, r1, #1                  ; 0x0800CBEC
    ldrb r0, [r0, #2]                    @ 0x0800CBEE
    strb r0, [r1]                        @ 0x0800CBF0
    adds r0, r1, #1                      @ 0x0800CBF2
    movs r1, #6                          @ 0x0800CBF4
    strb r1, [r0]                        @ 0x0800CBF6
    .inst.n 0x1C40              @ adds r0, r0, #1                  ; 0x0800CBF8
    movs r1, #2                          @ 0x0800CBFA
    strb r1, [r0]                        @ 0x0800CBFC
    .inst.n 0x1C40              @ adds r0, r0, #1                  ; 0x0800CBFE
    movs r1, #0x47                       @ 0x0800CC00
    strb r1, [r0]                        @ 0x0800CC02
    .inst.n 0x1C40              @ adds r0, r0, #1                  ; 0x0800CC04
    movs r1, #0x50                       @ 0x0800CC06
    strb r1, [r0]                        @ 0x0800CC08
    .inst.n 0x1C40              @ adds r0, r0, #1                  ; 0x0800CC0A
    movs r1, #0                          @ 0x0800CC0C
    strb r1, [r0]                        @ 0x0800CC0E
    .inst.n 0x1C40              @ adds r0, r0, #1                  ; 0x0800CC10
    movs r1, #0x19                       @ 0x0800CC12
    strb r1, [r0]                        @ 0x0800CC14
    .inst.n 0x1C40              @ adds r0, r0, #1                  ; 0x0800CC16
    ldr.w r1, .L_lit_0800d64c            @ 0x0800CC18 | HW/Fixed: Trailer BCD major version byte (0x00) (0x0801FFF6)
    ldrb r2, [r1]                        @ 0x0800CC1C
    uxtb r2, r2                          @ 0x0800CC1E
    lsrs r2, r2, #4                      @ 0x0800CC20
    strb r2, [r0]                        @ 0x0800CC22
    .inst.n 0x1C40              @ adds r0, r0, #1                  ; 0x0800CC24
    ldrb r1, [r1]                        @ 0x0800CC26
    ands r1, r1, #0xf                    @ 0x0800CC28
    strb r1, [r0]                        @ 0x0800CC2C
    .inst.n 0x1C40              @ adds r0, r0, #1                  ; 0x0800CC2E
    ldr.w r1, .L_lit_0800d650            @ 0x0800CC30 | HW/Fixed: Trailer BCD minor version byte (0x23 in v00.23, 0x24 in v00.24) (0x0801FFF7)
    ldrb r2, [r1]                        @ 0x0800CC34
    uxtb r2, r2                          @ 0x0800CC36
    lsrs r2, r2, #4                      @ 0x0800CC38
    strb r2, [r0]                        @ 0x0800CC3A
    .inst.n 0x1C40              @ adds r0, r0, #1                  ; 0x0800CC3C
    ldrb r1, [r1]                        @ 0x0800CC3E
    ands r1, r1, #0xf                    @ 0x0800CC40
    strb r1, [r0]                        @ 0x0800CC44
    .inst.n 0x1C40              @ adds r0, r0, #1                  ; 0x0800CC46
    ldr.w r1, .L_lit_0800d178            @ 0x0800CC48 | SRAM: Unit MIDI SysEx Device ID byte (0x20003FEF)
    ldrb r1, [r1]                        @ 0x0800CC4C
    strb r1, [r0]                        @ 0x0800CC4E
    .inst.n 0x1C40              @ adds r0, r0, #1                  ; 0x0800CC50
    movs r1, #0                          @ 0x0800CC52
    strb r1, [r0]                        @ 0x0800CC54
    .inst.n 0x1C40              @ adds r0, r0, #1                  ; 0x0800CC56
    movs r1, #0                          @ 0x0800CC58
    strb r1, [r0]                        @ 0x0800CC5A
    .inst.n 0x1C40              @ adds r0, r0, #1                  ; 0x0800CC5C
    movs r1, #0                          @ 0x0800CC5E
    strb r1, [r0]                        @ 0x0800CC60
    .inst.n 0x1C40              @ adds r0, r0, #1                  ; 0x0800CC62
    movs r1, #0                          @ 0x0800CC64
    strb r1, [r0]                        @ 0x0800CC66
    adds r5, r0, #1                      @ 0x0800CC68
    movs r0, r5                          @ 0x0800CC6A
    bl fn_08013b2e                       @ 0x0800CC6C
    adds.w r0, r5, #0x10                 @ 0x0800CC70
    movs r1, #0xf7                       @ 0x0800CC74
    strb r1, [r0]                        @ 0x0800CC76
    .inst.n 0x1C40              @ adds r0, r0, #1                  ; 0x0800CC78
    movs r1, r4                          @ 0x0800CC7A
    ldrb r0, [r4, #8]                    @ 0x0800CC7C
    adds r0, #0xa                        @ 0x0800CC7E
    uxth r0, r0                          @ 0x0800CC80
    bl usb_midi_send_sysex               @ 0x0800CC82 | Chunk SysEx buffer into USB-MIDI CIN 0x4/0x5/0x6/0x7 pa
    b.n .L_0800d09e                      @ 0x0800CC86
.L_0800cc88:
    ldrb r1, [r0, #1]                    @ 0x0800CC88
    cmp r1, #0x47                        @ 0x0800CC8A
    bne.w .L_0800cfc6                    @ 0x0800CC8C
    ldrb r1, [r0, #3]                    @ 0x0800CC90
    cmp r1, #0x50                        @ 0x0800CC92
    bne.w .L_0800cfc6                    @ 0x0800CC94
    ldrb r1, [r0, #4]                    @ 0x0800CC98
    cmp r1, #0x10                        @ 0x0800CC9A
    beq.w .L_0800ce50                    @ 0x0800CC9C
    cmp r1, #0x11                        @ 0x0800CCA0
    beq.w .L_0800cf3a                    @ 0x0800CCA2
    cmp r1, #0x13                        @ 0x0800CCA6
    beq.w .L_0800cf90                    @ 0x0800CCA8
    cmp r1, #0x60                        @ 0x0800CCAC
    beq.n .L_0800ccda                    @ 0x0800CCAE
    cmp r1, #0x62                        @ 0x0800CCB0
    beq.n .L_0800cd78                    @ 0x0800CCB2
    cmp r1, #0x64                        @ 0x0800CCB4
    beq.w .L_0800cdd8                    @ 0x0800CCB6
    cmp r1, #0x66                        @ 0x0800CCBA
    beq.w .L_0800cdfa                    @ 0x0800CCBC
    cmp r1, #0x68                        @ 0x0800CCC0
    beq.n .L_0800cd86                    @ 0x0800CCC2
    cmp r1, #0x79                        @ 0x0800CCC4
    bne.w .L_0800d09e                    @ 0x0800CCC6
    ldrb r1, [r0, #2]                    @ 0x0800CCCA
    ldr.w r2, .L_lit_0800d178            @ 0x0800CCCC | SRAM: Unit MIDI SysEx Device ID byte (0x20003FEF)
    strb r1, [r2]                        @ 0x0800CCD0
    .inst.n 0x1DC0              @ adds r0, r0, #7                  ; 0x0800CCD2
    bl fn_08013b10                       @ 0x0800CCD4
    b.n .L_0800d09e                      @ 0x0800CCD8
.L_0800ccda:
    ldrb r1, [r0, #8]                    @ 0x0800CCDA
    ldr.w r2, .L_lit_0800d654            @ 0x0800CCDC | SRAM: SysEx config/version inquiry field 0 (0x20003FF0)
    strb r1, [r2]                        @ 0x0800CCE0
    ldrb r1, [r0, #9]                    @ 0x0800CCE2
    ldr.w r2, .L_lit_0800d658            @ 0x0800CCE4 | SRAM: SysEx config/version inquiry field 1 (0x20003FF1)
    strb r1, [r2]                        @ 0x0800CCE8
    ldrb r0, [r0, #0xa]                  @ 0x0800CCEA
    ldr.w r1, .L_lit_0800d65c            @ 0x0800CCEC | SRAM: SysEx config/version inquiry field 2 (0x20003FF2)
    strb r0, [r1]                        @ 0x0800CCF0
    ldr.w r1, .L_lit_0800d648            @ 0x0800CCF2 | SRAM: SysEx reply assembly buffer (224 B Preset / 35 B Device Inquiry -> EP 0x83) (0x20003540)
    movs r0, r1                          @ 0x0800CCF6
    movs r2, #0xf0                       @ 0x0800CCF8
    strb r2, [r0]                        @ 0x0800CCFA
    .inst.n 0x1C40              @ adds r0, r0, #1                  ; 0x0800CCFC
    movs r2, #0x47                       @ 0x0800CCFE
    strb r2, [r0]                        @ 0x0800CD00
    .inst.n 0x1C40              @ adds r0, r0, #1                  ; 0x0800CD02
    ldr.w r2, .L_lit_0800d178            @ 0x0800CD04 | SRAM: Unit MIDI SysEx Device ID byte (0x20003FEF)
    ldrb r2, [r2]                        @ 0x0800CD08
    strb r2, [r0]                        @ 0x0800CD0A
    .inst.n 0x1C40              @ adds r0, r0, #1                  ; 0x0800CD0C
    movs r2, #0x50                       @ 0x0800CD0E
    strb r2, [r0]                        @ 0x0800CD10
    .inst.n 0x1C40              @ adds r0, r0, #1                  ; 0x0800CD12
    movs r2, #0x61                       @ 0x0800CD14
    strb r2, [r0]                        @ 0x0800CD16
    .inst.n 0x1C40              @ adds r0, r0, #1                  ; 0x0800CD18
    movs r2, #0                          @ 0x0800CD1A
    strb r2, [r0]                        @ 0x0800CD1C
    .inst.n 0x1C40              @ adds r0, r0, #1                  ; 0x0800CD1E
    movs r2, #6                          @ 0x0800CD20
    strb r2, [r0]                        @ 0x0800CD22
    adds r2, r0, #1                      @ 0x0800CD24
    movs r3, #0                          @ 0x0800CD26
    b.n .L_0800cd4a                      @ 0x0800CD28
.L_0800cd2a:
    ldr.w r4, .L_lit_0800d660            @ 0x0800CD2A | SRAM: Preset SysEx write / knob refresh staging struct (0x20003CE8)
    ldr.w r0, .L_lit_0800d664            @ 0x0800CD2E | SRAM: Active MIDI channel for Pads in Controller mode (default 9 = Ch 10) (0x20003FE4)
    ldrb r5, [r0]                        @ 0x0800CD32
    movs r0, #0x18                       @ 0x0800CD34
    muls r5, r0, r5                      @ 0x0800CD36
    add r4, r5                           @ 0x0800CD38
    movs r5, r3                          @ 0x0800CD3A
    uxtb r5, r5                          @ 0x0800CD3C
    movs r0, #6                          @ 0x0800CD3E
    muls r5, r0, r5                      @ 0x0800CD40
    ldrh r0, [r4, r5]                    @ 0x0800CD42
    strb r0, [r2]                        @ 0x0800CD44
    .inst.n 0x1C52              @ adds r2, r2, #1                  ; 0x0800CD46
    .inst.n 0x1C5B              @ adds r3, r3, #1                  ; 0x0800CD48
.L_0800cd4a:
    movs r0, r3                          @ 0x0800CD4A
    uxtb r0, r0                          @ 0x0800CD4C
    cmp r0, #4                           @ 0x0800CD4E
    blt.n .L_0800cd2a                    @ 0x0800CD50
    ldr.w r0, .L_lit_0800d668            @ 0x0800CD52 | SRAM: Live SAM2635 Keys GM voice index (0..127) (0x20004005)
    ldrb r0, [r0]                        @ 0x0800CD56
    strb r0, [r2]                        @ 0x0800CD58
    adds r0, r2, #1                      @ 0x0800CD5A
    ldr.w r2, .L_lit_0800d66c            @ 0x0800CD5C | SRAM: Live SAM2635 Drum kit index (0..9 -> LUT 0x0801B8FC) (0x20004006)
    ldrb r2, [r2]                        @ 0x0800CD60
    strb r2, [r0]                        @ 0x0800CD62
    .inst.n 0x1C40              @ adds r0, r0, #1                  ; 0x0800CD64
    movs r2, #0xf7                       @ 0x0800CD66
    strb r2, [r0]                        @ 0x0800CD68
    .inst.n 0x1C40              @ adds r0, r0, #1                  ; 0x0800CD6A
    ldrb r0, [r1, #6]                    @ 0x0800CD6C
    adds r0, #8                          @ 0x0800CD6E
    uxth r0, r0                          @ 0x0800CD70
    bl usb_midi_send_sysex               @ 0x0800CD72 | Chunk SysEx buffer into USB-MIDI CIN 0x4/0x5/0x6/0x7 pa
    b.n .L_0800d09e                      @ 0x0800CD76
.L_0800cd78:
    movs r1, #1                          @ 0x0800CD78
    ldrb r0, [r0, #7]                    @ 0x0800CD7A
    .inst.n 0x1E40              @ subs r0, r0, #1                  ; 0x0800CD7C
    uxtb r0, r0                          @ 0x0800CD7E
    bl fav_load_slot                     @ 0x0800CD80 | Wear-leveled read of 215-byte preset from Flash page 0x
    b.n .L_0800d09e                      @ 0x0800CD84
.L_0800cd86:
    ldr.w r1, .L_lit_0800d648            @ 0x0800CD86 | SRAM: SysEx reply assembly buffer (224 B Preset / 35 B Device Inquiry -> EP 0x83) (0x20003540)
    movs r0, r1                          @ 0x0800CD8A
    movs r2, #0xf0                       @ 0x0800CD8C
    strb r2, [r0]                        @ 0x0800CD8E
    .inst.n 0x1C40              @ adds r0, r0, #1                  ; 0x0800CD90
    movs r2, #0x47                       @ 0x0800CD92
    strb r2, [r0]                        @ 0x0800CD94
    .inst.n 0x1C40              @ adds r0, r0, #1                  ; 0x0800CD96
    ldr.w r2, .L_lit_0800d178            @ 0x0800CD98 | SRAM: Unit MIDI SysEx Device ID byte (0x20003FEF)
    ldrb r2, [r2]                        @ 0x0800CD9C
    strb r2, [r0]                        @ 0x0800CD9E
    .inst.n 0x1C40              @ adds r0, r0, #1                  ; 0x0800CDA0
    movs r2, #0x50                       @ 0x0800CDA2
    strb r2, [r0]                        @ 0x0800CDA4
    .inst.n 0x1C40              @ adds r0, r0, #1                  ; 0x0800CDA6
    movs r2, #0x69                       @ 0x0800CDA8
    strb r2, [r0]                        @ 0x0800CDAA
    .inst.n 0x1C40              @ adds r0, r0, #1                  ; 0x0800CDAC
    movs r2, #0                          @ 0x0800CDAE
    strb r2, [r0]                        @ 0x0800CDB0
    .inst.n 0x1C40              @ adds r0, r0, #1                  ; 0x0800CDB2
    movs r2, #1                          @ 0x0800CDB4
    strb r2, [r0]                        @ 0x0800CDB6
    .inst.n 0x1C40              @ adds r0, r0, #1                  ; 0x0800CDB8
    ldr.w r2, .L_lit_0800d670            @ 0x0800CDBA | SRAM: Active preset modified / Favorites dirty flag (0x20003FFD)
    ldrb r2, [r2]                        @ 0x0800CDBE
    .inst.n 0x1C52              @ adds r2, r2, #1                  ; 0x0800CDC0
    strb r2, [r0]                        @ 0x0800CDC2
    .inst.n 0x1C40              @ adds r0, r0, #1                  ; 0x0800CDC4
    movs r2, #0xf7                       @ 0x0800CDC6
    strb r2, [r0]                        @ 0x0800CDC8
    .inst.n 0x1C40              @ adds r0, r0, #1                  ; 0x0800CDCA
    ldrb r0, [r1, #6]                    @ 0x0800CDCC
    adds r0, #8                          @ 0x0800CDCE
    uxth r0, r0                          @ 0x0800CDD0
    bl usb_midi_send_sysex               @ 0x0800CDD2 | Chunk SysEx buffer into USB-MIDI CIN 0x4/0x5/0x6/0x7 pa
    b.n .L_0800d09e                      @ 0x0800CDD6
.L_0800cdd8:
    ldr.w r1, .L_lit_0800d63c            @ 0x0800CDD8 | SRAM: Incoming SysEx byte length in RAM_SYSEX_RX_BUF (0x20003FAC)
    ldrh r1, [r1]                        @ 0x0800CDDC
    cmp r1, #0xe0                        @ 0x0800CDDE
    bne.n .L_0800cdf8                    @ 0x0800CDE0
    adds.w r1, r0, #8                    @ 0x0800CDE2
    ldrb r0, [r0, #7]                    @ 0x0800CDE6
    bl fn_08013ccc                       @ 0x0800CDE8
    movs r0, #0xff                       @ 0x0800CDEC
    ldr.w r1, .L_lit_0800d674            @ 0x0800CDEE | SRAM: OLED idle/clock indicator flag (0x20003FBF)
    strb r0, [r1]                        @ 0x0800CDF2
    bl fn_0800fbe0                       @ 0x0800CDF4
.L_0800cdf8:
    b.n .L_0800d09e                      @ 0x0800CDF8
.L_0800cdfa:
    ldr.w r4, .L_lit_0800d648            @ 0x0800CDFA | SRAM: SysEx reply assembly buffer (224 B Preset / 35 B Device Inquiry -> EP 0x83) (0x20003540)
    movs r1, r4                          @ 0x0800CDFE
    movs r2, #0xf0                       @ 0x0800CE00
    strb r2, [r1]                        @ 0x0800CE02
    .inst.n 0x1C49              @ adds r1, r1, #1                  ; 0x0800CE04
    movs r2, #0x47                       @ 0x0800CE06
    strb r2, [r1]                        @ 0x0800CE08
    .inst.n 0x1C49              @ adds r1, r1, #1                  ; 0x0800CE0A
    ldr.w r2, .L_lit_0800d178            @ 0x0800CE0C | SRAM: Unit MIDI SysEx Device ID byte (0x20003FEF)
    ldrb r2, [r2]                        @ 0x0800CE10
    strb r2, [r1]                        @ 0x0800CE12
    .inst.n 0x1C49              @ adds r1, r1, #1                  ; 0x0800CE14
    movs r2, #0x50                       @ 0x0800CE16
    strb r2, [r1]                        @ 0x0800CE18
    .inst.n 0x1C49              @ adds r1, r1, #1                  ; 0x0800CE1A
    movs r2, #0x67                       @ 0x0800CE1C
    strb r2, [r1]                        @ 0x0800CE1E
    .inst.n 0x1C49              @ adds r1, r1, #1                  ; 0x0800CE20
    movs r2, #1                          @ 0x0800CE22
    strb r2, [r1]                        @ 0x0800CE24
    .inst.n 0x1C49              @ adds r1, r1, #1                  ; 0x0800CE26
    movs r2, #0x58                       @ 0x0800CE28
    strb r2, [r1]                        @ 0x0800CE2A
    .inst.n 0x1C49              @ adds r1, r1, #1                  ; 0x0800CE2C
    ldrb r2, [r0, #7]                    @ 0x0800CE2E
    strb r2, [r1]                        @ 0x0800CE30
    adds r5, r1, #1                      @ 0x0800CE32
    movs r1, r5                          @ 0x0800CE34
    ldrb r0, [r0, #7]                    @ 0x0800CE36
    bl fn_08013e82                       @ 0x0800CE38
    adds.w r0, r5, #0xd7                 @ 0x0800CE3C
    movs r1, #0xf7                       @ 0x0800CE40
    strb r1, [r0]                        @ 0x0800CE42
    .inst.n 0x1C40              @ adds r0, r0, #1                  ; 0x0800CE44
    movs r1, r4                          @ 0x0800CE46
    movs r0, #0xe0                       @ 0x0800CE48
    bl usb_midi_send_sysex               @ 0x0800CE4A | Chunk SysEx buffer into USB-MIDI CIN 0x4/0x5/0x6/0x7 pa
    b.n .L_0800d09e                      @ 0x0800CE4E
.L_0800ce50:
    ldrb r1, [r0, #6]                    @ 0x0800CE50
    cmp r1, #8                           @ 0x0800CE52
    bge.n .L_0800cf38                    @ 0x0800CE54
    ldrb r1, [r0, #6]                    @ 0x0800CE56
    movs r4, #0                          @ 0x0800CE58
    movs r2, r1                          @ 0x0800CE5A
    uxtb r2, r2                          @ 0x0800CE5C
    cmp r2, #4                           @ 0x0800CE5E
    blt.n .L_0800ce66                    @ 0x0800CE60
    .inst.n 0x1F09              @ subs r1, r1, #4                  ; 0x0800CE62
    movs r4, #1                          @ 0x0800CE64
.L_0800ce66:
    movs r3, #0                          @ 0x0800CE66
    b.n .L_0800ce98                      @ 0x0800CE68
.L_0800ce6a:
    ldr.w r5, .L_lit_0800d678            @ 0x0800CE6A | SRAM: Active 215-byte AD21 preset RAM mirror (+205=voice, +206=drum_kit) (0x20003740)
    movs r6, r4                          @ 0x0800CE6E
    uxtb r6, r6                          @ 0x0800CE70
    movs r2, #0x4c                       @ 0x0800CE72
    muls r6, r2, r6                      @ 0x0800CE74
    add r5, r6                           @ 0x0800CE76
    movs r6, r1                          @ 0x0800CE78
    uxtb r6, r6                          @ 0x0800CE7A
    movs r2, #0x13                       @ 0x0800CE7C
    muls r6, r2, r6                      @ 0x0800CE7E
    add.w r2, r5, r6                     @ 0x0800CE80
    movs r5, r3                          @ 0x0800CE84
    uxtb r5, r5                          @ 0x0800CE86
    add r2, r5                           @ 0x0800CE88
    movs r5, r3                          @ 0x0800CE8A
    uxtb r5, r5                          @ 0x0800CE8C
    add r5, r0                           @ 0x0800CE8E
    ldrb r5, [r5, #7]                    @ 0x0800CE90
    strb.w r5, [r2, #0x38]               @ 0x0800CE92
    .inst.n 0x1C5B              @ adds r3, r3, #1                  ; 0x0800CE96
.L_0800ce98:
    movs r2, r3                          @ 0x0800CE98
    uxtb r2, r2                          @ 0x0800CE9A
    ldrb r5, [r0, #5]                    @ 0x0800CE9C
    .inst.n 0x1E6D              @ subs r5, r5, #1                  ; 0x0800CE9E
    cmp r2, r5                           @ 0x0800CEA0
    bge.n .L_0800ced6                    @ 0x0800CEA2
    movs r2, r3                          @ 0x0800CEA4
    uxtb r2, r2                          @ 0x0800CEA6
    cmp r2, #0x10                        @ 0x0800CEA8
    bne.n .L_0800ce6a                    @ 0x0800CEAA
    b.n .L_0800ced6                      @ 0x0800CEAC
.L_0800ceae:
    ldr.w r2, .L_lit_0800d678            @ 0x0800CEAE | SRAM: Active 215-byte AD21 preset RAM mirror (+205=voice, +206=drum_kit) (0x20003740)
    movs r5, r4                          @ 0x0800CEB2
    uxtb r5, r5                          @ 0x0800CEB4
    movs r0, #0x4c                       @ 0x0800CEB6
    muls r5, r0, r5                      @ 0x0800CEB8
    add r2, r5                           @ 0x0800CEBA
    movs r5, r1                          @ 0x0800CEBC
    uxtb r5, r5                          @ 0x0800CEBE
    movs r0, #0x13                       @ 0x0800CEC0
    muls r5, r0, r5                      @ 0x0800CEC2
    add.w r0, r2, r5                     @ 0x0800CEC4
    movs r2, r3                          @ 0x0800CEC8
    uxtb r2, r2                          @ 0x0800CECA
    add r0, r2                           @ 0x0800CECC
    movs r2, #0                          @ 0x0800CECE
    strb.w r2, [r0, #0x38]               @ 0x0800CED0
    .inst.n 0x1C5B              @ adds r3, r3, #1                  ; 0x0800CED4
.L_0800ced6:
    movs r0, r3                          @ 0x0800CED6
    uxtb r0, r0                          @ 0x0800CED8
    cmp r0, #0x10                        @ 0x0800CEDA
    blt.n .L_0800ceae                    @ 0x0800CEDC
    @ v00.31 (F5): removed SysEx 0x10 custom knob-name OLED preview (fn_0800ffbc)
.L_0800cf38:
    b.n .L_0800d09e                      @ 0x0800CF38
.L_0800cf3a:
    movs r1, #0                          @ 0x0800CF3A
    b.n .L_0800cf52                      @ 0x0800CF3C
.L_0800cf3e:
    movs r2, r1                          @ 0x0800CF3E
    uxtb r2, r2                          @ 0x0800CF40
    add r2, r0                           @ 0x0800CF42
    ldrb r2, [r2, #6]                    @ 0x0800CF44
    ldr.w r3, .L_lit_0800d678            @ 0x0800CF46 | SRAM: Active 215-byte AD21 preset RAM mirror (+205=voice, +206=drum_kit) (0x20003740)
    movs r4, r1                          @ 0x0800CF4A
    uxtb r4, r4                          @ 0x0800CF4C
    strb r2, [r3, r4]                    @ 0x0800CF4E
    .inst.n 0x1C49              @ adds r1, r1, #1                  ; 0x0800CF50
.L_0800cf52:
    movs r2, r1                          @ 0x0800CF52
    ldrb r3, [r0, #5]                    @ 0x0800CF54
    uxtb r2, r2                          @ 0x0800CF56
    cmp r2, r3                           @ 0x0800CF58
    bhs.n .L_0800cf74                    @ 0x0800CF5A
    movs r2, r1                          @ 0x0800CF5C
    uxtb r2, r2                          @ 0x0800CF5E
    cmp r2, #0x10                        @ 0x0800CF60
    bne.n .L_0800cf3e                    @ 0x0800CF62
    b.n .L_0800cf74                      @ 0x0800CF64
.L_0800cf66:
    movs r0, #0                          @ 0x0800CF66
    ldr.w r2, .L_lit_0800d678            @ 0x0800CF68 | SRAM: Active 215-byte AD21 preset RAM mirror (+205=voice, +206=drum_kit) (0x20003740)
    movs r3, r1                          @ 0x0800CF6C
    uxtb r3, r3                          @ 0x0800CF6E
    strb r0, [r2, r3]                    @ 0x0800CF70
    .inst.n 0x1C49              @ adds r1, r1, #1                  ; 0x0800CF72
.L_0800cf74:
    movs r0, r1                          @ 0x0800CF74
    uxtb r0, r0                          @ 0x0800CF76
    cmp r0, #0x10                        @ 0x0800CF78
    blt.n .L_0800cf66                    @ 0x0800CF7A
    ldr.w r1, .L_lit_0800d678            @ 0x0800CF7C | SRAM: Active 215-byte AD21 preset RAM mirror (+205=voice, +206=drum_kit) (0x20003740)
    ldr.w r0, .L_lit_0800d670            @ 0x0800CF80 | SRAM: Active preset modified / Favorites dirty flag (0x20003FFD)
    ldrb r0, [r0]                        @ 0x0800CF84
    bl fav_save_slot                     @ 0x0800CF86 | Wear-leveled write/erase of 215-byte preset to Flash Fa
    bl fn_0800fbe0                       @ 0x0800CF8A
    b.n .L_0800d09e                      @ 0x0800CF8E
.L_0800cf90:
    ldrb r1, [r0, #6]                    @ 0x0800CF90
    ldrb r4, [r0, #7]                    @ 0x0800CF92
    orrs.w r4, r4, r1, lsl #7            @ 0x0800CF94
    ldrb r2, [r0, #8]                    @ 0x0800CF98
    ldrb r1, [r0, #9]                    @ 0x0800CF9A
    orrs.w r1, r1, r2, lsl #7            @ 0x0800CF9C
    ldrb r3, [r0, #0xa]                  @ 0x0800CFA0
    ldrb r2, [r0, #0xb]                  @ 0x0800CFA2
    orrs.w r2, r2, r3, lsl #7            @ 0x0800CFA4
    ldrb r5, [r0, #0xc]                  @ 0x0800CFA8
    ldrb r3, [r0, #0xd]                  @ 0x0800CFAA
    orrs.w r3, r3, r5, lsl #7            @ 0x0800CFAC
    ldrb r0, [r0, #0xe]                  @ 0x0800CFB0
    uxtb r0, r0                          @ 0x0800CFB2
    str r0, [sp]                         @ 0x0800CFB4
    uxth r3, r3                          @ 0x0800CFB6
    uxth r2, r2                          @ 0x0800CFB8
    uxth r1, r1                          @ 0x0800CFBA
    movs r0, r4                          @ 0x0800CFBC
    uxth r0, r0                          @ 0x0800CFBE
    bl fn_0800c114                       @ 0x0800CFC0
    b.n .L_0800d09e                      @ 0x0800CFC4
.L_0800cfc6:
    ldrb r1, [r0, #1]                    @ 0x0800CFC6
    cmp r1, #0x42                        @ 0x0800CFC8
    bne.n .L_0800d09e                    @ 0x0800CFCA
    ldrb r1, [r0, #2]                    @ 0x0800CFCC
    cmp r1, #0x72                        @ 0x0800CFCE
    bne.n .L_0800d01c                    @ 0x0800CFD0
    ldrb r1, [r0, #3]                    @ 0x0800CFD2
    cmp r1, #0x57                        @ 0x0800CFD4
    bne.n .L_0800d01c                    @ 0x0800CFD6
    ldrb r1, [r0, #4]                    @ 0x0800CFD8
    cmp r1, #0x72                        @ 0x0800CFDA
    bne.n .L_0800d01c                    @ 0x0800CFDC
    movs r1, #0                          @ 0x0800CFDE
    b.n .L_0800cff6                      @ 0x0800CFE0
.L_0800cfe2:
    movs r2, r1                          @ 0x0800CFE2
    uxtb r2, r2                          @ 0x0800CFE4
    add r2, r0                           @ 0x0800CFE6
    ldrb r2, [r2, #0xa]                  @ 0x0800CFE8
    ldr.w r3, .L_lit_0800dc2c            @ 0x0800CFEA | SRAM: 2 KiB RAM mirror for Last Page (0x0801F800) serials/cal/factory presets (0x20000EC8)
    movs r4, r1                          @ 0x0800CFEE
    uxtb r4, r4                          @ 0x0800CFF0
    strb r2, [r3, r4]                    @ 0x0800CFF2
    .inst.n 0x1C49              @ adds r1, r1, #1                  ; 0x0800CFF4
.L_0800cff6:
    movs r2, r1                          @ 0x0800CFF6
    uxtb r2, r2                          @ 0x0800CFF8
    cmp r2, #0xf                         @ 0x0800CFFA
    blt.n .L_0800cfe2                    @ 0x0800CFFC
    movs r0, #0                          @ 0x0800CFFE
    ldr.w r2, .L_lit_0800dc2c            @ 0x0800D000 | SRAM: 2 KiB RAM mirror for Last Page (0x0801F800) serials/cal/factory presets (0x20000EC8)
    uxtb r1, r1                          @ 0x0800D004
    strb r0, [r2, r1]                    @ 0x0800D006
    bl fn_08014058                       @ 0x0800D008
@ Factory Test & ATE SysEx helper (fn_0800f048) removed in v00.26
    b.n .L_0800d09e                      @ 0x0800D01A
.L_0800d01c:
    ldrb r1, [r0, #2]                    @ 0x0800D01C
    cmp r1, #0x72                        @ 0x0800D01E
    bne.n .L_0800d09e                    @ 0x0800D020
    ldrb r1, [r0, #3]                    @ 0x0800D022
    cmp r1, #0x52                        @ 0x0800D024
    bne.n .L_0800d09e                    @ 0x0800D026
    ldrb r1, [r0, #4]                    @ 0x0800D028
    cmp r1, #0x64                        @ 0x0800D02A
    bne.n .L_0800d09e                    @ 0x0800D02C
    ldr.w r1, .L_lit_0800d648            @ 0x0800D02E | SRAM: SysEx reply assembly buffer (224 B Preset / 35 B Device Inquiry -> EP 0x83) (0x20003540)
    movs r0, r1                          @ 0x0800D032
    movs r2, #0xf0                       @ 0x0800D034
    strb r2, [r0]                        @ 0x0800D036
    .inst.n 0x1C40              @ adds r0, r0, #1                  ; 0x0800D038
    movs r2, #0x42                       @ 0x0800D03A
    strb r2, [r0]                        @ 0x0800D03C
    .inst.n 0x1C40              @ adds r0, r0, #1                  ; 0x0800D03E
    movs r2, #0x72                       @ 0x0800D040
    strb r2, [r0]                        @ 0x0800D042
    .inst.n 0x1C40              @ adds r0, r0, #1                  ; 0x0800D044
    movs r2, #0x52                       @ 0x0800D046
    strb r2, [r0]                        @ 0x0800D048
    .inst.n 0x1C40              @ adds r0, r0, #1                  ; 0x0800D04A
    movs r2, #0x64                       @ 0x0800D04C
    strb r2, [r0]                        @ 0x0800D04E
    .inst.n 0x1C40              @ adds r0, r0, #1                  ; 0x0800D050
    movs r2, #0xf                        @ 0x0800D052
    strb r2, [r0]                        @ 0x0800D054
    .inst.n 0x1C40              @ adds r0, r0, #1                  ; 0x0800D056
    movs r2, #0                          @ 0x0800D058
    b.n .L_0800d06c                      @ 0x0800D05A
.L_0800d05c:
    ldr.w r3, .L_lit_0800dc2c            @ 0x0800D05C | SRAM: 2 KiB RAM mirror for Last Page (0x0801F800) serials/cal/factory presets (0x20000EC8)
    movs r4, r2                          @ 0x0800D060
    uxtb r4, r4                          @ 0x0800D062
    ldrb r3, [r3, r4]                    @ 0x0800D064
    strb r3, [r0]                        @ 0x0800D066
    .inst.n 0x1C40              @ adds r0, r0, #1                  ; 0x0800D068
    .inst.n 0x1C52              @ adds r2, r2, #1                  ; 0x0800D06A
.L_0800d06c:
    movs r3, r2                          @ 0x0800D06C
    uxtb r3, r3                          @ 0x0800D06E
    cmp r3, #0xf                         @ 0x0800D070
    blt.n .L_0800d05c                    @ 0x0800D072
    movs r2, #0xf7                       @ 0x0800D074
    strb r2, [r0]                        @ 0x0800D076
    .inst.n 0x1C40              @ adds r0, r0, #1                  ; 0x0800D078
    ldrb r0, [r1, #5]                    @ 0x0800D07A
    .inst.n 0x1DC0              @ adds r0, r0, #7                  ; 0x0800D07C
    uxth r0, r0                          @ 0x0800D07E
    bl usb_midi_send_sysex               @ 0x0800D080 | Chunk SysEx buffer into USB-MIDI CIN 0x4/0x5/0x6/0x7 pa
    b.n .L_0800d09e                      @ 0x0800D084
@ ATE ASCII SysEx dispatcher removed in v00.26
.L_0800d09e:
    pop {r0, r1, r2, r4, r5, r6, r7, pc} @ 0x0800D09E

@ ---- usb_midi_send_sysex (stock 0x0800D0A0) ----
@ Chunk SysEx buffer into USB-MIDI CIN 0x4/0x5/0x6/0x7 packets
.global usb_midi_send_sysex
.thumb_func
usb_midi_send_sysex:
    push {r4, r5}                        @ 0x0800D0A0
    movs r2, r0                          @ 0x0800D0A2
    b.n .L_0800d106                      @ 0x0800D0A4
.L_0800d0a6:
    ldr.n r0, .L_lit_0800d17c            @ 0x0800D0A6 | SRAM: USB-MIDI TX ring write offset (& 0x1FF) (0x20003FA8)
    ldr.n r3, .L_lit_0800d188            @ 0x0800D0A8 | SRAM: USB-MIDI 4-byte packet TX ring buffer (512 B) (0x20002BC0)
    movs r4, #4                          @ 0x0800D0AA
    ldrh r5, [r0]                        @ 0x0800D0AC
    strb r4, [r3, r5]                    @ 0x0800D0AE
    ldrb r4, [r1]                        @ 0x0800D0B0
    ldrh r5, [r0]                        @ 0x0800D0B2
    add r5, r3                           @ 0x0800D0B4
    strb r4, [r5, #1]                    @ 0x0800D0B6
    .inst.n 0x1C49              @ adds r1, r1, #1                  ; 0x0800D0B8
    ldrb r4, [r1]                        @ 0x0800D0BA
    ldrh r5, [r0]                        @ 0x0800D0BC
    add r5, r3                           @ 0x0800D0BE
    strb r4, [r5, #2]                    @ 0x0800D0C0
    .inst.n 0x1C49              @ adds r1, r1, #1                  ; 0x0800D0C2
    ldrb r4, [r1]                        @ 0x0800D0C4
    ldrh r0, [r0]                        @ 0x0800D0C6
    add r0, r3                           @ 0x0800D0C8
    strb r4, [r0, #3]                    @ 0x0800D0CA
    .inst.n 0x1C49              @ adds r1, r1, #1                  ; 0x0800D0CC
    .inst.n 0x1ED2              @ subs r2, r2, #3                  ; 0x0800D0CE
    b.n .L_0800d0fa                      @ 0x0800D0D0
.L_0800d0d2:
    ldr.n r2, .L_lit_0800d17c            @ 0x0800D0D2 | SRAM: USB-MIDI TX ring write offset (& 0x1FF) (0x20003FA8)
    ldr.n r3, .L_lit_0800d188            @ 0x0800D0D4 | SRAM: USB-MIDI 4-byte packet TX ring buffer (512 B) (0x20002BC0)
    movs r0, #7                          @ 0x0800D0D6
    ldrh r4, [r2]                        @ 0x0800D0D8
    strb r0, [r3, r4]                    @ 0x0800D0DA
    ldrb r0, [r1]                        @ 0x0800D0DC
    ldrh r4, [r2]                        @ 0x0800D0DE
    add r4, r3                           @ 0x0800D0E0
    strb r0, [r4, #1]                    @ 0x0800D0E2
    adds r0, r1, #1                      @ 0x0800D0E4
    ldrb r1, [r0]                        @ 0x0800D0E6
    ldrh r4, [r2]                        @ 0x0800D0E8
    add r4, r3                           @ 0x0800D0EA
    strb r1, [r4, #2]                    @ 0x0800D0EC
    adds r1, r0, #1                      @ 0x0800D0EE
    ldrb r0, [r1]                        @ 0x0800D0F0
    ldrh r2, [r2]                        @ 0x0800D0F2
    add r2, r3                           @ 0x0800D0F4
    strb r0, [r2, #3]                    @ 0x0800D0F6
.L_0800d0f8:
    movs r2, #0                          @ 0x0800D0F8
.L_0800d0fa:
    ldr.n r0, .L_lit_0800d17c            @ 0x0800D0FA | SRAM: USB-MIDI TX ring write offset (& 0x1FF) (0x20003FA8)
    ldrh r3, [r0]                        @ 0x0800D0FC
    .inst.n 0x1D1B              @ adds r3, r3, #4                  ; 0x0800D0FE
    lsls r3, r3, #0x17                   @ 0x0800D100
    lsrs r3, r3, #0x17                   @ 0x0800D102
    strh r3, [r0]                        @ 0x0800D104
.L_0800d106:
    movs r0, r2                          @ 0x0800D106
    uxth r0, r0                          @ 0x0800D108
    cmp r0, #0                           @ 0x0800D10A
    beq.n .L_0800d170                    @ 0x0800D10C
    movs r0, r2                          @ 0x0800D10E
    uxth r0, r0                          @ 0x0800D110
    cmp r0, #4                           @ 0x0800D112
    bge.n .L_0800d0a6                    @ 0x0800D114
    uxth r2, r2                          @ 0x0800D116
    cmp r2, #1                           @ 0x0800D118
    beq.n .L_0800d126                    @ 0x0800D11A
    blo.n .L_0800d0f8                    @ 0x0800D11C
    cmp r2, #3                           @ 0x0800D11E
    beq.n .L_0800d0d2                    @ 0x0800D120
    blo.n .L_0800d14a                    @ 0x0800D122
    b.n .L_0800d0f8                      @ 0x0800D124
.L_0800d126:
    ldr.n r0, .L_lit_0800d17c            @ 0x0800D126 | SRAM: USB-MIDI TX ring write offset (& 0x1FF) (0x20003FA8)
    ldr.n r2, .L_lit_0800d188            @ 0x0800D128 | SRAM: USB-MIDI 4-byte packet TX ring buffer (512 B) (0x20002BC0)
    movs r3, #5                          @ 0x0800D12A
    ldrh r4, [r0]                        @ 0x0800D12C
    strb r3, [r2, r4]                    @ 0x0800D12E
    ldrb r3, [r1]                        @ 0x0800D130
    ldrh r4, [r0]                        @ 0x0800D132
    add r4, r2                           @ 0x0800D134
    strb r3, [r4, #1]                    @ 0x0800D136
    movs r3, #0                          @ 0x0800D138
    ldrh r4, [r0]                        @ 0x0800D13A
    add r4, r2                           @ 0x0800D13C
    strb r3, [r4, #2]                    @ 0x0800D13E
    movs r3, #0                          @ 0x0800D140
    ldrh r0, [r0]                        @ 0x0800D142
    add r0, r2                           @ 0x0800D144
    strb r3, [r0, #3]                    @ 0x0800D146
    b.n .L_0800d0f8                      @ 0x0800D148
.L_0800d14a:
    ldr.n r0, .L_lit_0800d17c            @ 0x0800D14A | SRAM: USB-MIDI TX ring write offset (& 0x1FF) (0x20003FA8)
    ldr.n r2, .L_lit_0800d188            @ 0x0800D14C | SRAM: USB-MIDI 4-byte packet TX ring buffer (512 B) (0x20002BC0)
    movs r3, #6                          @ 0x0800D14E
    ldrh r4, [r0]                        @ 0x0800D150
    strb r3, [r2, r4]                    @ 0x0800D152
    ldrb r3, [r1]                        @ 0x0800D154
    ldrh r4, [r0]                        @ 0x0800D156
    add r4, r2                           @ 0x0800D158
    strb r3, [r4, #1]                    @ 0x0800D15A
    .inst.n 0x1C49              @ adds r1, r1, #1                  ; 0x0800D15C
    ldrb r3, [r1]                        @ 0x0800D15E
    ldrh r4, [r0]                        @ 0x0800D160
    add r4, r2                           @ 0x0800D162
    strb r3, [r4, #2]                    @ 0x0800D164
    movs r3, #0                          @ 0x0800D166
    ldrh r0, [r0]                        @ 0x0800D168
    add r0, r2                           @ 0x0800D16A
    strb r3, [r0, #3]                    @ 0x0800D16C
    b.n .L_0800d0f8                      @ 0x0800D16E
.L_0800d170:
    pop {r4, r5}                         @ 0x0800D170
    bx lr                                @ 0x0800D172
    movs r0, r0                          @ 0x0800D174
    .p2alignw 2, 0x0000         @ align pool/data to 4 bytes
.L_lit_0800d178:
    .word RAM_SYSEX_DEV_ID          @ SRAM: Unit MIDI SysEx Device ID byte (0x20003FEF)
.L_lit_0800d17c:
    .word RAM_USB_MIDI_TX_WR        @ SRAM: USB-MIDI TX ring write offset (& 0x1FF) (0x20003FA8)
.L_lit_0800d180:
    .word RAM_USB_MIDI_TX_RD        @ SRAM: USB-MIDI TX ring read offset (& 0x1FF) (0x20003FAA)
.L_lit_0800d184:
    .word RAM_EXT_MIDI_CLK_ACTIVE   @ SRAM: 1 when external USB-MIDI 0xF8 Clock is locking Arp/NR (0x20003FF3)
.L_lit_0800d188:
    .word RAM_USB_MIDI_TX_RING      @ SRAM: USB-MIDI 4-byte packet TX ring buffer (512 B) (0x20002BC0)
.L_lit_0800d18c:
    .word RAM_MIDI_CLK_TIMEOUT_TICK  @ SRAM: 1 s external MIDI clock loss watchdog timestamp (0x20003ED8)
.L_lit_0800d190:
    .word RAM_TICK_20US             @ SRAM: Monotonic 50 kHz (20 us) tick counter incremented in SysTick_Handler (0x20003F20)
.L_lit_0800d194:
    .word RAM_USB_MIDI_TX_READY     @ SRAM: USB EP 0x83 MIDI TX idle flag (1=ready, 0=busy) (0x20000430)
.L_lit_0800d198:
    .word RAM_USB_TX_WATCHDOG_TICK  @ SRAM: 5 ms (250 ticks) USB EP 0x83 IN completion watchdog (0x20003EE8)

@ ---- usb_midi_rx_channel_dispatch (stock 0x0800D19C) ----
@ Dispatch USB-MIDI Ch/RT msgs to SAM2635 (contains v0.23 C9>=10 fault & Ch2-9->Ch1 redirect)
.global usb_midi_rx_channel_dispatch
.thumb_func
usb_midi_rx_channel_dispatch:
    push.w {r4, r5, r6, r7, r8, lr}      @ 0x0800D19C
    movs r4, r0                          @ 0x0800D1A0
    ldrb r0, [r4]                        @ 0x0800D1A2
    ands r0, r0, #0xf0                   @ 0x0800D1A4
    uxtb r0, r0                          @ 0x0800D1A8
    cmp r0, #0x80                        @ 0x0800D1AA
    beq.n .L_0800d1dc                    @ 0x0800D1AC
    cmp r0, #0x90                        @ 0x0800D1AE
    beq.n .L_0800d1c8                    @ 0x0800D1B0
    cmp r0, #0xb0                        @ 0x0800D1B2
    beq.n .L_0800d24e                    @ 0x0800D1B4
    cmp r0, #0xc0                        @ 0x0800D1B6
    beq.n .L_0800d1f0                    @ 0x0800D1B8
    cmp r0, #0xe0                        @ 0x0800D1BA
    beq.w .L_0800d430                    @ 0x0800D1BC
    cmp r0, #0xf0                        @ 0x0800D1C0
    beq.w .L_0800d478                    @ 0x0800D1C2
    b.n .L_0800d628                      @ 0x0800D1C6
.L_0800d1c8:
    ldrb r2, [r4, #2]                    @ 0x0800D1C8
    ldrb r0, [r4, #1]                    @ 0x0800D1CA
    movs r1, r0                          @ 0x0800D1CC
    sxth r1, r1                          @ 0x0800D1CE
    ldrb r0, [r4]                        @ 0x0800D1D0
    ands r0, r0, #0xf                    @ 0x0800D1D2
    bl sam_send_note_on                  @ 0x0800D1D6 | Emit NoteOn to SAM2635 USART1 (Ch1 scales velocity via 
    b.n .L_0800d628                      @ 0x0800D1DA
.L_0800d1dc:
    ldrb r2, [r4, #2]                    @ 0x0800D1DC
    ldrb r0, [r4, #1]                    @ 0x0800D1DE
    movs r1, r0                          @ 0x0800D1E0
    sxth r1, r1                          @ 0x0800D1E2
    ldrb r0, [r4]                        @ 0x0800D1E4
    ands r0, r0, #0xf                    @ 0x0800D1E6
    bl sam_send_note_off                 @ 0x0800D1EA | Emit NoteOff to SAM2635 USART1
    b.n .L_0800d628                      @ 0x0800D1EE
.L_0800d1f0:
    ldrb r0, [r4]                        @ 0x0800D1F0
    ands r0, r0, #0xf                    @ 0x0800D1F2
    cmp r0, #9                           @ 0x0800D1F6
    bne.n .L_0800d224                    @ 0x0800D1F8
    movs r0, #1                          @ 0x0800D1FA
    ldr.w r1, .L_lit_0800dc30            @ 0x0800D1FC | SRAM: Live edit focus (0=Keys melodic voice, 1=Drums kit) (0x20004004)
    strb r0, [r1]                        @ 0x0800D200
    movs r1, #0                          @ 0x0800D202
    movs r0, #3                          @ 0x0800D204
    bl led_set_brightness                @ 0x0800D206 | Set LED brightness 0..32 (clamps backlit panel LEDs 2..
    movs r1, #0x20                       @ 0x0800D20A
    movs r0, #4                          @ 0x0800D20C
    bl led_set_brightness                @ 0x0800D20E | Set LED brightness 0..32 (clamps backlit panel LEDs 2..
    ldrb r1, [r4, #1]                    @ 0x0800D212
    movs r0, #1                          @ 0x0800D214
    bl sam_select_voice_or_kit           @ 0x0800D216 | Send Ch1 B0 00 00 C0 <pc> or Ch10 C9 <lut[kit]> (polls 
    ldrb r1, [r4, #1]                    @ 0x0800D21A
    movs r0, #1                          @ 0x0800D21C
    bl fn_08010c04                       @ 0x0800D21E
    b.n .L_0800d24c                      @ 0x0800D222
.L_0800d224:
    movs r0, #0                          @ 0x0800D224
    ldr.w r1, .L_lit_0800dc30            @ 0x0800D226 | SRAM: Live edit focus (0=Keys melodic voice, 1=Drums kit) (0x20004004)
    strb r0, [r1]                        @ 0x0800D22A
    movs r1, #0x20                       @ 0x0800D22C
    movs r0, #3                          @ 0x0800D22E
    bl led_set_brightness                @ 0x0800D230 | Set LED brightness 0..32 (clamps backlit panel LEDs 2..
    movs r1, #0                          @ 0x0800D234
    movs r0, #4                          @ 0x0800D236
    bl led_set_brightness                @ 0x0800D238 | Set LED brightness 0..32 (clamps backlit panel LEDs 2..
    ldrb r1, [r4, #1]                    @ 0x0800D23C
    movs r0, #0                          @ 0x0800D23E
    bl sam_select_voice_or_kit           @ 0x0800D240 | Send Ch1 B0 00 00 C0 <pc> or Ch10 C9 <lut[kit]> (polls 
    ldrb r1, [r4, #1]                    @ 0x0800D244
    movs r0, #0                          @ 0x0800D246
    bl fn_08010c04                       @ 0x0800D248
.L_0800d24c:
    b.n .L_0800d628                      @ 0x0800D24C
.L_0800d24e:
    ldrb r2, [r4, #2]                    @ 0x0800D24E
    ldrb r1, [r4, #1]                    @ 0x0800D250
    ldrb r0, [r4]                        @ 0x0800D252
    ands r0, r0, #0xf                    @ 0x0800D254
    bl sam_send_cc                       @ 0x0800D258 | Emit 3-byte CC/RPN/NRPN message to SAM2635 USART1
    @ v00.31 (F6-CC, F4): removed incoming USB-MIDI CC OLED popups (CC 1/11/74/71/91/93/73/72)
.L_0800d42e:
    b.n .L_0800d628                      @ 0x0800D42E
.L_0800d430:
    ldrb r0, [r4, #1]                    @ 0x0800D430
    ldrb r1, [r4, #2]                    @ 0x0800D432
    lsls r1, r1, #7                      @ 0x0800D434
    adds r0, r1, r0                      @ 0x0800D436
    movs r1, r0                          @ 0x0800D438
    uxth r1, r1                          @ 0x0800D43A
    ldrb r0, [r4]                        @ 0x0800D43C
    ands r0, r0, #0xf                    @ 0x0800D43E
    bl sam_send_pb                       @ 0x0800D442 | Emit 3-byte Pitch Bend to SAM2635 USART1
    @ v00.31 (F6-CC, F4): removed incoming USB-MIDI Pitch Bend OLED popup (fn_08010f28)
.L_0800d476:
    b.n .L_0800d628                      @ 0x0800D476
.L_0800d478:
    ldrb r0, [r4]                        @ 0x0800D478
    ands r0, r0, #0xf                    @ 0x0800D47A
    uxtb r0, r0                          @ 0x0800D47E
    cmp r0, #8                           @ 0x0800D480
    beq.n .L_0800d498                    @ 0x0800D482
    cmp r0, #0xa                         @ 0x0800D484
    beq.w .L_0800d5b2                    @ 0x0800D486
    cmp r0, #0xb                         @ 0x0800D48A
    beq.w .L_0800d616                    @ 0x0800D48C
    cmp r0, #0xc                         @ 0x0800D490
    beq.w .L_0800d620                    @ 0x0800D492
    b.n .L_0800d628                      @ 0x0800D496
.L_0800d498:
    ldr.w r4, .L_lit_0800dc64            @ 0x0800D498 | SRAM: 1 when external USB-MIDI 0xF8 Clock is locking Arp/NR (0x20003FF3)
    ldrb r0, [r4]                        @ 0x0800D49C
    cmp r0, #0                           @ 0x0800D49E
    bne.n .L_0800d4fa                    @ 0x0800D4A0
    movs r0, #0                          @ 0x0800D4A2
    ldr.w r1, .L_lit_0800dc68            @ 0x0800D4A4 | SRAM: External MIDI clock 24 PPQN divider (0x20003F60)
    str r0, [r1]                         @ 0x0800D4A8
    ldr.w r0, .L_lit_0800dc6c            @ 0x0800D4AA | SRAM: Monotonic 50 kHz (20 us) tick counter incremented in SysTick_Handler (0x20003F20)
    ldrd r2, r3, [r0]                    @ 0x0800D4AE
    ldr.w r0, .L_lit_0800dc70            @ 0x0800D4B2 | SRAM: Incoming external MIDI clock pulse timestamp (0x20003ED0)
    strd r2, r3, [r0]                    @ 0x0800D4B6
    ldrd r2, r3, [r0]                    @ 0x0800D4BA
    ldr.w r1, .L_lit_0800dc74            @ 0x0800D4BE | SRAM: 1 s external MIDI clock loss watchdog timestamp (0x20003ED8)
    strd r2, r3, [r1]                    @ 0x0800D4C2
    ldrd r0, r1, [r0]                    @ 0x0800D4C6
    ldr.w r2, .L_lit_0800dc78            @ 0x0800D4CA | SRAM: Measured external MIDI clock tick period (0x20003EE0)
    strd r0, r1, [r2]                    @ 0x0800D4CE
    ldr.w r0, .L_lit_0800dc7c            @ 0x0800D4D2 | SRAM: Live Arp/NR parameters mirror (div @+2, mode @+3, oct @+4, swing @+5, latch @+6, clk @+7) (0x20003DD8)
    ldrb r0, [r0, #7]                    @ 0x0800D4D6
    cmp r0, #1                           @ 0x0800D4D8
    bne.n .L_0800d4ee                    @ 0x0800D4DA
    mov.w r1, #0x104                     @ 0x0800D4DC
    movs r0, #0                          @ 0x0800D4E0
    bl arp_nr_recalc_period              @ 0x0800D4E2 | Compute 20 us ticks per step = (3,000,000 / bpm) / 96
    movs r0, #1                          @ 0x0800D4E6
    ldr.w r1, .L_lit_0800dc80            @ 0x0800D4E8 | SRAM: 1 while TAP TEMPO button is held (0x20003FD6)
    strb r0, [r1]                        @ 0x0800D4EC
.L_0800d4ee:
    movs r0, #1                          @ 0x0800D4EE
    ldr.w r1, .L_lit_0800dc84            @ 0x0800D4F0 | SRAM: USB-MIDI realtime clock start/continue flag (0x20003FF4)
    strb r0, [r1]                        @ 0x0800D4F4
    movs r0, #1                          @ 0x0800D4F6
    strb r0, [r4]                        @ 0x0800D4F8
.L_0800d4fa:
    ldr.w r0, .L_lit_0800dc84            @ 0x0800D4FA | SRAM: USB-MIDI realtime clock start/continue flag (0x20003FF4)
    ldrb r1, [r0]                        @ 0x0800D4FE
    cmp r1, #1                           @ 0x0800D500
    bne.n .L_0800d50a                    @ 0x0800D502
    movs r1, #0                          @ 0x0800D504
    strb r1, [r0]                        @ 0x0800D506
    b.n .L_0800d628                      @ 0x0800D508
.L_0800d50a:
    ldr.w r7, .L_lit_0800dc6c            @ 0x0800D50A | SRAM: Monotonic 50 kHz (20 us) tick counter incremented in SysTick_Handler (0x20003F20)
    ldrd r4, r5, [r7]                    @ 0x0800D50E
    ldr.w r0, .L_lit_0800dc74            @ 0x0800D512 | SRAM: 1 s external MIDI clock loss watchdog timestamp (0x20003ED8)
    strd r4, r5, [r0]                    @ 0x0800D516
    ldr.w r8, .L_lit_0800dc68            @ 0x0800D51A | SRAM: External MIDI clock 24 PPQN divider (0x20003F60)
    ldr.w r0, [r8]                       @ 0x0800D51E
    .inst.n 0x1C40              @ adds r0, r0, #1                  ; 0x0800D522
    str.w r0, [r8]                       @ 0x0800D524
    ldr.w r6, .L_lit_0800dc7c            @ 0x0800D528 | SRAM: Live Arp/NR parameters mirror (div @+2, mode @+3, oct @+4, swing @+5, latch @+6, clk @+7) (0x20003DD8)
    ldrb r0, [r6, #7]                    @ 0x0800D52C
    cmp r0, #1                           @ 0x0800D52E
    bne.n .L_0800d554                    @ 0x0800D530
    ldr.w r0, .L_lit_0800dc70            @ 0x0800D532 | SRAM: Incoming external MIDI clock pulse timestamp (0x20003ED0)
    ldrd r0, r1, [r0]                    @ 0x0800D536
    subs r2, r4, r0                      @ 0x0800D53A
    sbcs.w r3, r5, r1                    @ 0x0800D53C
    lsrs r2, r2, #2                      @ 0x0800D540
    orr.w r2, r2, r3, lsl #30            @ 0x0800D542
    lsrs r3, r3, #2                      @ 0x0800D546
    movs r1, r2                          @ 0x0800D548
    ldr.w r0, [r8]                       @ 0x0800D54A
    lsls r0, r0, #2                      @ 0x0800D54E
    bl arp_nr_recalc_period              @ 0x0800D550 | Compute 20 us ticks per step = (3,000,000 / bpm) / 96
.L_0800d554:
    movs r0, #0x18                       @ 0x0800D554
    ldr.w r1, [r8]                       @ 0x0800D556
    ldr.w r2, [r8]                       @ 0x0800D55A
    udiv r2, r2, r0                      @ 0x0800D55E
    mls r0, r0, r2, r1                   @ 0x0800D562
    cmp r0, #0                           @ 0x0800D566
    bne.n .L_0800d594                    @ 0x0800D568
    ldrb r0, [r6, #7]                    @ 0x0800D56A
    cmp r0, #1                           @ 0x0800D56C
    bne.n .L_0800d58c                    @ 0x0800D56E
    ldr.w r0, .L_lit_0800dc78            @ 0x0800D570 | SRAM: Measured external MIDI clock tick period (0x20003EE0)
    ldrd r0, r1, [r0]                    @ 0x0800D574
    ldrd r2, r3, [r7]                    @ 0x0800D578
    subs r2, r2, r0                      @ 0x0800D57C
    sbcs r3, r1                          @ 0x0800D57E
    ldr.w r0, .L_lit_0800dc88            @ 0x0800D580 | 3,000,000 (50 kHz ticks/min)
    @ v00.31 (K3): 32-bit hardware udiv replaces 64-bit fn_0800e4e0; guard delta_hi != 0 and delta_lo == 0
    cbnz r3, .L_ext_clk_bpm_zero
    cbz r2, .L_ext_clk_bpm_zero
    udiv r0, r0, r2
    b.n .L_ext_clk_bpm_store
.L_ext_clk_bpm_zero:
    movs r0, #0
.L_ext_clk_bpm_store:
    strh r0, [r6, #0x10]                 @ 0x0800D58A
.L_0800d58c:
    ldr.w r0, .L_lit_0800dc78            @ 0x0800D58C | SRAM: Measured external MIDI clock tick period (0x20003EE0)
    strd r4, r5, [r0]                    @ 0x0800D590
.L_0800d594:
    ldr.w r0, .L_lit_0800dc8c            @ 0x0800D594 | SRAM: Active Clock Source (0=Internal, 1=External) (0x20004002)
    ldrb r1, [r0]                        @ 0x0800D598
    cmp r1, #1                           @ 0x0800D59A
    bne.n .L_0800d5a8                    @ 0x0800D59C
    movs r1, #0                          @ 0x0800D59E
    strb r1, [r0]                        @ 0x0800D5A0
    movs r0, #1                          @ 0x0800D5A2
    bl fn_0800bd1e                       @ 0x0800D5A4
.L_0800d5a8:
    ldr.w r0, .L_lit_0800dc70            @ 0x0800D5A8 | SRAM: Incoming external MIDI clock pulse timestamp (0x20003ED0)
    strd r4, r5, [r0]                    @ 0x0800D5AC
    b.n .L_0800d628                      @ 0x0800D5B0
.L_0800d5b2:
    ldr.w r4, .L_lit_0800dc64            @ 0x0800D5B2 | SRAM: 1 when external USB-MIDI 0xF8 Clock is locking Arp/NR (0x20003FF3)
    ldrb r0, [r4]                        @ 0x0800D5B6
    cmp r0, #0                           @ 0x0800D5B8
    bne.n .L_0800d614                    @ 0x0800D5BA
    movs r0, #0                          @ 0x0800D5BC
    ldr.w r1, .L_lit_0800dc68            @ 0x0800D5BE | SRAM: External MIDI clock 24 PPQN divider (0x20003F60)
    str r0, [r1]                         @ 0x0800D5C2
    ldr.w r0, .L_lit_0800dc6c            @ 0x0800D5C4 | SRAM: Monotonic 50 kHz (20 us) tick counter incremented in SysTick_Handler (0x20003F20)
    ldrd r2, r3, [r0]                    @ 0x0800D5C8
    ldr.w r0, .L_lit_0800dc70            @ 0x0800D5CC | SRAM: Incoming external MIDI clock pulse timestamp (0x20003ED0)
    strd r2, r3, [r0]                    @ 0x0800D5D0
    ldrd r2, r3, [r0]                    @ 0x0800D5D4
    ldr.w r1, .L_lit_0800dc74            @ 0x0800D5D8 | SRAM: 1 s external MIDI clock loss watchdog timestamp (0x20003ED8)
    strd r2, r3, [r1]                    @ 0x0800D5DC
    ldrd r0, r1, [r0]                    @ 0x0800D5E0
    ldr.w r2, .L_lit_0800dc78            @ 0x0800D5E4 | SRAM: Measured external MIDI clock tick period (0x20003EE0)
    strd r0, r1, [r2]                    @ 0x0800D5E8
    ldr.w r0, .L_lit_0800dc7c            @ 0x0800D5EC | SRAM: Live Arp/NR parameters mirror (div @+2, mode @+3, oct @+4, swing @+5, latch @+6, clk @+7) (0x20003DD8)
    ldrb r0, [r0, #7]                    @ 0x0800D5F0
    cmp r0, #1                           @ 0x0800D5F2
    bne.n .L_0800d608                    @ 0x0800D5F4
    mov.w r1, #0x104                     @ 0x0800D5F6
    movs r0, #0                          @ 0x0800D5FA
    bl arp_nr_recalc_period              @ 0x0800D5FC | Compute 20 us ticks per step = (3,000,000 / bpm) / 96
    movs r0, #1                          @ 0x0800D600
    ldr.w r1, .L_lit_0800dc80            @ 0x0800D602 | SRAM: 1 while TAP TEMPO button is held (0x20003FD6)
    strb r0, [r1]                        @ 0x0800D606
.L_0800d608:
    movs r0, #1                          @ 0x0800D608
    ldr.w r1, .L_lit_0800dc84            @ 0x0800D60A | SRAM: USB-MIDI realtime clock start/continue flag (0x20003FF4)
    strb r0, [r1]                        @ 0x0800D60E
    movs r0, #1                          @ 0x0800D610
    strb r0, [r4]                        @ 0x0800D612
.L_0800d614:
    b.n .L_0800d628                      @ 0x0800D614
.L_0800d616:
    movs r0, #1                          @ 0x0800D616
    ldr.w r1, .L_lit_0800dc64            @ 0x0800D618 | SRAM: 1 when external USB-MIDI 0xF8 Clock is locking Arp/NR (0x20003FF3)
    strb r0, [r1]                        @ 0x0800D61C
    b.n .L_0800d628                      @ 0x0800D61E
.L_0800d620:
    movs r0, #0                          @ 0x0800D620
    ldr.w r1, .L_lit_0800dc64            @ 0x0800D622 | SRAM: 1 when external USB-MIDI 0xF8 Clock is locking Arp/NR (0x20003FF3)
    strb r0, [r1]                        @ 0x0800D626
.L_0800d628:
    pop.w {r4, r5, r6, r7, r8, pc}       @ 0x0800D628
    .p2alignw 2, 0x0000         @ align literal pool to 4 bytes
.L_lit_0800d62c:
    .word RAM_USB_MIDI_TX_DMA_PKT   @ SRAM: 32 B EP 0x83 USB-MIDI bulk IN transfer staging packet (0x20003D38)
.L_lit_0800d630:
    .word RAM_USBD_UDEV             @ SRAM: OTGFS USB device stack handle (`udev`, +0x112=0x20000546 conn_state) (0x20000434)
.L_lit_0800d634:
    .word RAM_USB_MIDI_RX_FLAG      @ SRAM: USB EP 0x02 MIDI RX pending flag (1=packet ready) (0x20004019)
.L_lit_0800d638:
    .word RAM_SYSEX_RX_BUF          @ SRAM: Incoming USB-MIDI SysEx assembly buffer (0x20003640)
.L_lit_0800d63c:
    .word RAM_SYSEX_RX_LEN          @ SRAM: Incoming SysEx byte length in RAM_SYSEX_RX_BUF (0x20003FAC)
.L_lit_0800d640:
    .word RAM_USB_MIDI_RX_LEN       @ SRAM: USB EP 0x02 received MIDI byte count (up to 32 B) (0x20004018)
.L_lit_0800d644:
    .word RAM_USB_MIDI_RX_BUF       @ SRAM: 32 B EP 0x02 USB-MIDI bulk OUT RX staging buffer (0x20003D78)
.L_lit_0800d648:
    .word RAM_SYSEX_TX_BUF          @ SRAM: SysEx reply assembly buffer (224 B Preset / 35 B Device Inquiry -> EP 0x83) (0x20003540)
.L_lit_0800d64c:
    .word FLASH_TRAILER_VER_MAJ     @ HW/Fixed: Trailer BCD major version byte (0x00) (0x0801FFF6)
.L_lit_0800d650:
    .word FLASH_TRAILER_VER_MIN     @ HW/Fixed: Trailer BCD minor version byte (0x23 in v00.23, 0x24 in v00.24) (0x0801FFF7)
.L_lit_0800d654:
    .word RAM_SYSEX_INQ_FLAG0       @ SRAM: SysEx config/version inquiry field 0 (0x20003FF0)
.L_lit_0800d658:
    .word RAM_SYSEX_INQ_FLAG1       @ SRAM: SysEx config/version inquiry field 1 (0x20003FF1)
.L_lit_0800d65c:
    .word RAM_SYSEX_INQ_FLAG2       @ SRAM: SysEx config/version inquiry field 2 (0x20003FF2)
.L_lit_0800d660:
    .word RAM_SYS_TEMP_STATE        @ SRAM: Preset SysEx write / knob refresh staging struct (0x20003CE8)
.L_lit_0800d664:
    .word RAM_LIVE_PADS_CH          @ SRAM: Active MIDI channel for Pads in Controller mode (default 9 = Ch 10) (0x20003FE4)
.L_lit_0800d668:
    .word RAM_LIVE_VOICE            @ SRAM: Live SAM2635 Keys GM voice index (0..127) (0x20004005)
.L_lit_0800d66c:
    .word RAM_LIVE_DRUM_KIT         @ SRAM: Live SAM2635 Drum kit index (0..9 -> LUT 0x0801B8FC) (0x20004006)
.L_lit_0800d670:
    .word RAM_PRESET_DIRTY_OR_INIT  @ SRAM: Active preset modified / Favorites dirty flag (0x20003FFD)
.L_lit_0800d674:
    .word RAM_OLED_BOOT_FLAG        @ SRAM: OLED idle/clock indicator flag (0x20003FBF)
.L_lit_0800d678:
    .word RAM_ACTIVE_PRESET         @ SRAM: Active 215-byte AD21 preset RAM mirror (+205=voice, +206=drum_kit) (0x20003740)
@ Factory Test & ATE SysEx parser (fn_0800d684..fn_0800dbcc) removed in v00.26
    .p2alignw 2, 0x0000         @ align pool/data to 4 bytes
.L_lit_0800dc2c:
    .word RAM_FLASH_SECTOR_CACHE    @ SRAM: 2 KiB RAM mirror for Last Page (0x0801F800) serials/cal/factory presets (0x20000EC8)
.L_lit_0800dc30:
    .word RAM_KEYS_DRUMS_MODE       @ SRAM: Live edit focus (0=Keys melodic voice, 1=Drums kit) (0x20004004)
.L_lit_0800dc64:
    .word RAM_EXT_MIDI_CLK_ACTIVE   @ SRAM: 1 when external USB-MIDI 0xF8 Clock is locking Arp/NR (0x20003FF3)
.L_lit_0800dc68:
    .word RAM_MIDI_CLK_PPQN_CNT     @ SRAM: External MIDI clock 24 PPQN divider (0x20003F60)
.L_lit_0800dc6c:
    .word RAM_TICK_20US             @ SRAM: Monotonic 50 kHz (20 us) tick counter incremented in SysTick_Handler (0x20003F20)
.L_lit_0800dc70:
    .word RAM_MIDI_CLK_PULSE_TICK   @ SRAM: Incoming external MIDI clock pulse timestamp (0x20003ED0)
.L_lit_0800dc74:
    .word RAM_MIDI_CLK_TIMEOUT_TICK  @ SRAM: 1 s external MIDI clock loss watchdog timestamp (0x20003ED8)
.L_lit_0800dc78:
    .word RAM_MIDI_CLK_PERIOD_TICK  @ SRAM: Measured external MIDI clock tick period (0x20003EE0)
.L_lit_0800dc7c:
    .word RAM_LIVE_ARP_NR_CFG       @ SRAM: Live Arp/NR parameters mirror (div @+2, mode @+3, oct @+4, swing @+5, latch @+6, clk @+7) (0x20003DD8)
.L_lit_0800dc80:
    .word RAM_TAP_HELD_FLAG         @ SRAM: 1 while TAP TEMPO button is held (0x20003FD6)
.L_lit_0800dc84:
    .word RAM_USB_MIDI_RT_FLAG      @ SRAM: USB-MIDI realtime clock start/continue flag (0x20003FF4)
.L_lit_0800dc88:
    .word 0x002DC6C0                @ 0x002DC6C0
.L_lit_0800dc8c:
    .word RAM_ARP_CLK_EXT_CUR       @ SRAM: Active Clock Source (0=Internal, 1=External) (0x20004002)
@ ATE literal pool entries (.L_lit_0800dc90..0800dcfc) removed in v00.26
@ fn_0800dd00 + arp_nr_update_clk_divider (0 callers; replaced by v00.31 unified master clock) removed in v00.31 (D6)

@ ---- arp_nr_recalc_period (stock 0x0800DD8A) ----
@ Compute 20 us ticks per step = (3,000,000 / bpm) / 96
.global arp_nr_recalc_period
.thumb_func
arp_nr_recalc_period:
    ldr.n r2, .L_lit_0800ddec            @ 0x0800DD8A | SRAM: Internal/External PPQN counter (0x20003F64)
    str r0, [r2]                         @ 0x0800DD8C
    ldr.n r0, .L_lit_0800dde8            @ 0x0800DD8E | SRAM: 20 us ticks per 1/96 note step ((3,000,000 / bpm) / 96) (0x20003F68)
    str r1, [r0]                         @ 0x0800DD90
    ldr.n r0, .L_lit_0800dde4            @ 0x0800DD92 | SRAM: Monotonic 50 kHz (20 us) tick counter incremented in SysTick_Handler (0x20003F20)
    ldrd r0, r1, [r0]                    @ 0x0800DD94
    ldr.n r2, .L_lit_0800dde0            @ 0x0800DD98 | SRAM: Internal Arp/NR sub-tick accumulator (0x20003F18)
    strd r0, r1, [r2]                    @ 0x0800DD9A
    movs r0, #0                          @ 0x0800DD9E
    ldr.n r1, .L_lit_0800ddf0            @ 0x0800DDA0 | SRAM: Internal 1/96 step divider counter (0x20003FFF)
    strb r0, [r1]                        @ 0x0800DDA2
    bx lr                                @ 0x0800DDA4

@ ---- nr_step_service (stock 0x0800DDA6) ----
@ Process Note Repeat swing/gate phase & triggers
.global nr_step_service
.thumb_func
nr_step_service:
    lsls r2, r0, #0x1f                   @ 0x0800DDA6
    bpl.n .L_0800ddb4                    @ 0x0800DDA8
    movs r2, #0x48                       @ 0x0800DDAA
    uxtb r0, r0                          @ 0x0800DDAC
    lsrs r0, r0, #1                      @ 0x0800DDAE
    asrs r2, r0                          @ 0x0800DDB0
    b.n .L_0800ddbc                      @ 0x0800DDB2
.L_0800ddb4:
    movs r2, #0x60                       @ 0x0800DDB4
    uxtb r0, r0                          @ 0x0800DDB6
    lsrs r0, r0, #1                      @ 0x0800DDB8
    asrs r2, r0                          @ 0x0800DDBA
.L_0800ddbc:
    adds r1, #0x32                       @ 0x0800DDBC
    ldr.n r3, .L_lit_0800ddf4            @ 0x0800DDBE | SRAM: Active Arp/NR time division index (0..7) (0x20004000)
    uxtb r1, r1                          @ 0x0800DDC0
    movs r0, r2                          @ 0x0800DDC2
    uxtb r0, r0                          @ 0x0800DDC4
    muls r1, r0, r1                      @ 0x0800DDC6
    movs r0, #0x64                       @ 0x0800DDC8
    sdiv r0, r1, r0                      @ 0x0800DDCA

@ ---- led_hw_spi1_init (stock 0x0800DDCE) ----
@ Configure GPIOB/SPI1/DMA1_Ch3 for 74HC595 24-LED PWM chain
.global led_hw_spi1_init
.thumb_func
led_hw_spi1_init:
    strb r0, [r3]                        @ 0x0800DDCE
    ldrb r0, [r3]                        @ 0x0800DDD0
    subs r2, r2, r0                      @ 0x0800DDD2
    ldr.n r0, .L_lit_0800ddf8            @ 0x0800DDD4 | SRAM: Active Arp/NR swing percentage offset (0..14 -> 50%..64%) (0x20004001)
    strb r2, [r0]                        @ 0x0800DDD6
    bx lr                                @ 0x0800DDD8
    .p2alignw 2, 0x0000         @ align pool/data to 4 bytes
.L_lit_0800dde0:
    .word RAM_CLK_SUBDIV_TICK       @ SRAM: Internal Arp/NR sub-tick accumulator (0x20003F18)
.L_lit_0800dde4:
    .word RAM_TICK_20US             @ SRAM: Monotonic 50 kHz (20 us) tick counter incremented in SysTick_Handler (0x20003F20)
.L_lit_0800dde8:
    .word RAM_ARP_TICK_PERIOD       @ SRAM: 20 us ticks per 1/96 note step ((3,000,000 / bpm) / 96) (0x20003F68)
.L_lit_0800ddec:
    .word RAM_ARP_PPQN_POS          @ SRAM: Internal/External PPQN counter (0x20003F64)
.L_lit_0800ddf0:
    .word RAM_CLK_SUBTICK_PHASE     @ SRAM: Internal 1/96 step divider counter (0x20003FFF)
.L_lit_0800ddf4:
    .word RAM_ARP_DIV_CUR           @ SRAM: Active Arp/NR time division index (0..7) (0x20004000)
.L_lit_0800ddf8:
    .word RAM_ARP_SWING_CUR         @ SRAM: Active Arp/NR swing percentage offset (0..14 -> 50%..64%) (0x20004001)

@ ---- led_clear_all (stock 0x0800DDFC) ----
@ Clear all 24 LEDs in PWM buffer
.global led_clear_all
.thumb_func
led_clear_all:
    push {r4, r5, r6, lr}                @ 0x0800DDFC
    movs r4, #0                          @ 0x0800DDFE
    b.n .L_0800de20                      @ 0x0800DE00
.L_0800de02:
    movs r1, #0                          @ 0x0800DE02
    ldr.n r2, .L_lit_0800e0bc            @ 0x0800DE04 | SRAM: 24 LED state structs (brightness, blink period, countdown ticks) (0x20002780)
    movs r3, r4                          @ 0x0800DE06
    uxtb r3, r3                          @ 0x0800DE08
    movs r0, #0x18                       @ 0x0800DE0A
    muls r3, r0, r3                      @ 0x0800DE0C
    add.w r0, r2, r3                     @ 0x0800DE0E
    strb r1, [r0, #2]                    @ 0x0800DE12
    movs r1, #0                          @ 0x0800DE14
    movs r0, r4                          @ 0x0800DE16
    uxtb r0, r0                          @ 0x0800DE18
    bl led_set_brightness                @ 0x0800DE1A | Set LED brightness 0..32 (clamps backlit panel LEDs 2..
    .inst.n 0x1C64              @ adds r4, r4, #1                  ; 0x0800DE1E
.L_0800de20:
    movs r0, r4                          @ 0x0800DE20
    uxtb r0, r0                          @ 0x0800DE22
    cmp r0, #0x18                        @ 0x0800DE24
    blt.n .L_0800de02                    @ 0x0800DE26
    movs r0, #1                          @ 0x0800DE28
    ldr.n r1, .L_lit_0800e0c0            @ 0x0800DE2A | SRAM: 74HC595 LedPwm DMA FSM state (1=start SPI1 DMA, 2=latch PB4 HIGH) (0x20003FE9)
    strb r0, [r1]                        @ 0x0800DE2C
    mov.w r1, #0x800                     @ 0x0800DE2E
    ldr.n r0, .L_lit_0800e0c4            @ 0x0800DE32 | HW/Fixed: GPIOB (PB0..2 Mux, PB3..5 SPI1 LEDs, PB6..7 USART1, PB8..9 BtnCols, PB10..15 OLED/SRCLR) (0x40010C00)
    bl fn_0800c442                       @ 0x0800DE34
    ldr.n r6, .L_lit_0800e0c8            @ 0x0800DE38 | SRAM: Monotonic 50 kHz (20 us) tick counter incremented in SysTick_Handler (0x20003F20)
    ldrd r4, r5, [r6]                    @ 0x0800DE3A
    b.n .L_0800de44                      @ 0x0800DE3E
.L_0800de40:
    bl led_pwm_10khz_tick                @ 0x0800DE40 | 10 kHz 32-frame 74HC595 SW-PWM DMA/PB4 latch FSM
.L_0800de44:
    movs r0, r4                          @ 0x0800DE44
    movs r1, r5                          @ 0x0800DE46
    ldrd r2, r3, [r6]                    @ 0x0800DE48
    subs r0, r2, r0                      @ 0x0800DE4C
    sbcs.w r1, r3, r1                    @ 0x0800DE4E
    cmp r1, #0                           @ 0x0800DE52
    blo.n .L_0800de40                    @ 0x0800DE54
    bhi.n .L_0800de5c                    @ 0x0800DE56
    cmp r0, #0x33                        @ 0x0800DE58
    blo.n .L_0800de40                    @ 0x0800DE5A
.L_0800de5c:
    pop {r4, r5, r6, pc}                 @ 0x0800DE5C

@ ---- led_pwm_10khz_tick (stock 0x0800DE5E) ----
@ 10 kHz 32-frame 74HC595 SW-PWM DMA/PB4 latch FSM
.global led_pwm_10khz_tick
.thumb_func
led_pwm_10khz_tick:
    push {r4, r5, r6, lr}                @ 0x0800DE5E
    ldr.n r4, .L_lit_0800e0c0            @ 0x0800DE60 | SRAM: 74HC595 LedPwm DMA FSM state (1=start SPI1 DMA, 2=latch PB4 HIGH) (0x20003FE9)
    ldrb r0, [r4]                        @ 0x0800DE62
    cmp r0, #1                           @ 0x0800DE64
    beq.n .L_0800de6e                    @ 0x0800DE66
    cmp r0, #2                           @ 0x0800DE68
    beq.n .L_0800deaa                    @ 0x0800DE6A
    b.n .L_0800dede                      @ 0x0800DE6C
.L_0800de6e:
    movs r1, #0x10                       @ 0x0800DE6E
    ldr.n r0, .L_lit_0800e0c4            @ 0x0800DE70 | HW/Fixed: GPIOB (PB0..2 Mux, PB3..5 SPI1 LEDs, PB6..7 USART1, PB8..9 BtnCols, PB10..15 OLED/SRCLR) (0x40010C00)
    bl fn_0800c448                       @ 0x0800DE72
    ldr.n r5, .L_lit_0800e0cc            @ 0x0800DE76 | SRAM: Current 74HC595 PWM frame index (0..31) (0x20003FEA)
    ldr.n r1, .L_lit_0800e0d0            @ 0x0800DE78 | SRAM: 74HC595 32-frame x 3-byte PWM shift-out DMA buffer (active-LOW bits) (0x20003BC8)
    ldrb r2, [r5]                        @ 0x0800DE7A
    movs r0, #3                          @ 0x0800DE7C
    muls r2, r0, r2                      @ 0x0800DE7E
    add.w r0, r1, r2                     @ 0x0800DE80
    ldr.n r1, .L_lit_0800e0d4            @ 0x0800DE84 | HW/Fixed: DMA1 Channel 3 CMADDR (0x4002003C)
    str r0, [r1]                         @ 0x0800DE86
    ldr.n r6, .L_lit_0800e0d8            @ 0x0800DE88 | HW/Fixed: DMA1 Channel 3 CTRL (LED PWM SPI1 TX) (0x40020030)
    movs r1, #3                          @ 0x0800DE8A
    movs r0, r6                          @ 0x0800DE8C
    bl fn_08015cc0                       @ 0x0800DE8E
    movs r1, #1                          @ 0x0800DE92
    movs r0, r6                          @ 0x0800DE94
    bl dma_channel_enable                @ 0x0800DE96 | Enable or disable a DMA channel
    ldrb r0, [r5]                        @ 0x0800DE9A
    .inst.n 0x1C40              @ adds r0, r0, #1                  ; 0x0800DE9C
    ands r0, r0, #0x1f                   @ 0x0800DE9E
    strb r0, [r5]                        @ 0x0800DEA2
    movs r0, #2                          @ 0x0800DEA4
    strb r0, [r4]                        @ 0x0800DEA6
    b.n .L_0800dede                      @ 0x0800DEA8
.L_0800deaa:
    mov.w r0, #0x200                     @ 0x0800DEAA
    bl fn_08015cc6                       @ 0x0800DEAE
    cmp r0, #1                           @ 0x0800DEB2
    bne.n .L_0800dede                    @ 0x0800DEB4
    mov.w r0, #0x200                     @ 0x0800DEB6
    bl fn_08015ce6                       @ 0x0800DEBA
    movs r1, #0                          @ 0x0800DEBE
    ldr.n r0, .L_lit_0800e0d8            @ 0x0800DEC0 | HW/Fixed: DMA1 Channel 3 CTRL (LED PWM SPI1 TX) (0x40020030)
    bl dma_channel_enable                @ 0x0800DEC2 | Enable or disable a DMA channel
.L_0800dec6:
    movs r1, #0x80                       @ 0x0800DEC6
    ldr.n r0, .L_lit_0800e0dc            @ 0x0800DEC8 | HW/Fixed: SPI1 base (74HC595 24-LED shift chain) (0x40013000)
    bl fn_08015df2                       @ 0x0800DECA
    cmp r0, #1                           @ 0x0800DECE
    beq.n .L_0800dec6                    @ 0x0800DED0
    movs r1, #0x10                       @ 0x0800DED2
    ldr.n r0, .L_lit_0800e0c4            @ 0x0800DED4 | HW/Fixed: GPIOB (PB0..2 Mux, PB3..5 SPI1 LEDs, PB6..7 USART1, PB8..9 BtnCols, PB10..15 OLED/SRCLR) (0x40010C00)
    bl fn_0800c442                       @ 0x0800DED6
    movs r0, #1                          @ 0x0800DEDA
    strb r0, [r4]                        @ 0x0800DEDC
.L_0800dede:
    pop {r4, r5, r6, pc}                 @ 0x0800DEDE
.global fn_0800dee0
.thumb_func
fn_0800dee0:
    push {r7, lr}                        @ 0x0800DEE0
    bl fn_0800dfce                       @ 0x0800DEE2
    pop {r0, pc}                         @ 0x0800DEE6

@ ---- led_set_brightness (stock 0x0800DEE8) ----
@ Set LED brightness 0..32 (clamps backlit panel LEDs 2..5,8..13 >= 4 in normal mode)
.global led_set_brightness
.thumb_func
led_set_brightness:
    push {r4, r5, r6, r7, lr}            @ 0x0800DEE8
    movs r2, r0                          @ 0x0800DEEA
    uxtb r2, r2                          @ 0x0800DEEC
    cmp r2, #0x18                        @ 0x0800DEEE
    bge.n .L_0800dfcc                    @ 0x0800DEF0
    ldr.n r3, .L_lit_0800e0bc            @ 0x0800DEF2 | SRAM: 24 LED state structs (brightness, blink period, countdown ticks) (0x20002780)
    movs r4, r0                          @ 0x0800DEF4
    uxtb r4, r4                          @ 0x0800DEF6
    movs r2, #0x18                       @ 0x0800DEF8
    muls r4, r2, r4                      @ 0x0800DEFA
    strb r1, [r3, r4]                    @ 0x0800DEFC
    @ v00.31 (D7): dead RAM_FACTORY_TEST_MODE check removed
    movs r2, r0                          @ 0x0800DF06
    uxtb r2, r2                          @ 0x0800DF08
    cmp r2, #0xe                         @ 0x0800DF0A
    bge.n .L_0800df38                    @ 0x0800DF0C
    movs r2, r0                          @ 0x0800DF0E
    uxtb r2, r2                          @ 0x0800DF10
    cmp r2, #0                           @ 0x0800DF12
    beq.n .L_0800df38                    @ 0x0800DF14
    movs r2, r0                          @ 0x0800DF16
    uxtb r2, r2                          @ 0x0800DF18
    cmp r2, #1                           @ 0x0800DF1A
    beq.n .L_0800df38                    @ 0x0800DF1C
    movs r2, r0                          @ 0x0800DF1E
    uxtb r2, r2                          @ 0x0800DF20
    cmp r2, #6                           @ 0x0800DF22
    beq.n .L_0800df38                    @ 0x0800DF24
    movs r2, r0                          @ 0x0800DF26
    uxtb r2, r2                          @ 0x0800DF28
    cmp r2, #7                           @ 0x0800DF2A
    beq.n .L_0800df38                    @ 0x0800DF2C
    movs r2, r1                          @ 0x0800DF2E
    uxtb r2, r2                          @ 0x0800DF30
    cmp r2, #5                           @ 0x0800DF32
    bge.n .L_0800df38                    @ 0x0800DF34
    movs r1, #4                          @ 0x0800DF36
.L_0800df38:
    movs r2, r0                          @ 0x0800DF38
    uxtb r2, r2                          @ 0x0800DF3A
    movs r3, #8                          @ 0x0800DF3C
    sdiv r3, r2, r3                      @ 0x0800DF3E
    uxtb r0, r0                          @ 0x0800DF42
    movs r2, #8                          @ 0x0800DF44
    movs r4, #1                          @ 0x0800DF46
    sdiv r5, r0, r2                      @ 0x0800DF48
    mls r0, r2, r5, r0                   @ 0x0800DF4C
    lsls.w r0, r4, r0                    @ 0x0800DF50
    movs r5, r0                          @ 0x0800DF54
    uxtb r5, r5                          @ 0x0800DF56
    mvns r5, r5                          @ 0x0800DF58
    movs r4, #0                          @ 0x0800DF5A
    b.n .L_0800df8e                      @ 0x0800DF5C
.L_0800df5e:
    ldr.n r6, .L_lit_0800e0d0            @ 0x0800DF5E | SRAM: 74HC595 32-frame x 3-byte PWM shift-out DMA buffer (active-LOW bits) (0x20003BC8)
    movs r7, r4                          @ 0x0800DF60
    uxtb r7, r7                          @ 0x0800DF62
    movs r2, #3                          @ 0x0800DF64
    muls r7, r2, r7                      @ 0x0800DF66
    add r7, r6                           @ 0x0800DF68
    mov ip, r3                           @ 0x0800DF6A
    uxtb.w ip, ip                        @ 0x0800DF6C
    mov lr, r4                           @ 0x0800DF70
    uxtb.w lr, lr                        @ 0x0800DF72
    movs r2, #3                          @ 0x0800DF76
    mul lr, r2, lr                       @ 0x0800DF78
    add.w r2, r6, lr                     @ 0x0800DF7C
    movs r6, r3                          @ 0x0800DF80
    uxtb r6, r6                          @ 0x0800DF82
    ldrb r2, [r2, r6]                    @ 0x0800DF84
    ands r2, r5                          @ 0x0800DF86
    strb.w r2, [r7, ip]                  @ 0x0800DF88
    .inst.n 0x1C64              @ adds r4, r4, #1                  ; 0x0800DF8C
.L_0800df8e:
    movs r2, r4                          @ 0x0800DF8E
    movs r6, r1                          @ 0x0800DF90
    uxtb r2, r2                          @ 0x0800DF92
    uxtb r6, r6                          @ 0x0800DF94
    cmp r2, r6                           @ 0x0800DF96
    blo.n .L_0800df5e                    @ 0x0800DF98
.L_0800df9a:
    movs r1, r4                          @ 0x0800DF9A
    uxtb r1, r1                          @ 0x0800DF9C
    cmp r1, #0x20                        @ 0x0800DF9E
    bge.n .L_0800dfcc                    @ 0x0800DFA0
    ldr.n r2, .L_lit_0800e0d0            @ 0x0800DFA2 | SRAM: 74HC595 32-frame x 3-byte PWM shift-out DMA buffer (active-LOW bits) (0x20003BC8)
    movs r5, r4                          @ 0x0800DFA4
    uxtb r5, r5                          @ 0x0800DFA6
    movs r1, #3                          @ 0x0800DFA8
    muls r5, r1, r5                      @ 0x0800DFAA
    add r5, r2                           @ 0x0800DFAC
    movs r6, r3                          @ 0x0800DFAE
    uxtb r6, r6                          @ 0x0800DFB0
    movs r7, r4                          @ 0x0800DFB2
    uxtb r7, r7                          @ 0x0800DFB4
    movs r1, #3                          @ 0x0800DFB6
    muls r7, r1, r7                      @ 0x0800DFB8
    add.w r1, r2, r7                     @ 0x0800DFBA
    movs r2, r3                          @ 0x0800DFBE
    uxtb r2, r2                          @ 0x0800DFC0
    ldrb r1, [r1, r2]                    @ 0x0800DFC2
    orrs r1, r0                          @ 0x0800DFC4
    strb r1, [r5, r6]                    @ 0x0800DFC6
    .inst.n 0x1C64              @ adds r4, r4, #1                  ; 0x0800DFC8
    b.n .L_0800df9a                      @ 0x0800DFCA
.L_0800dfcc:
    pop {r4, r5, r6, r7, pc}             @ 0x0800DFCC
.global fn_0800dfce
.thumb_func
fn_0800dfce:
    push {r4, r6, r7, lr}                @ 0x0800DFCE
    ldr.n r4, .L_lit_0800e0e4            @ 0x0800DFD0 | SRAM: LED global test / all-on mode flag (0x20003FEB)
    ldr.n r1, .L_lit_0800e0bc            @ 0x0800DFD2 | SRAM: 24 LED state structs (brightness, blink period, countdown ticks) (0x20002780)
    ldrb r2, [r4]                        @ 0x0800DFD4
    movs r0, #0x18                       @ 0x0800DFD6
    muls r2, r0, r2                      @ 0x0800DFD8
    add r1, r2                           @ 0x0800DFDA
    ldrb r0, [r1, #2]                    @ 0x0800DFDC
    cmp r0, #1                           @ 0x0800DFDE
    bne.n .L_0800e04a                    @ 0x0800DFE0
    ldrd r2, r3, [r1, #8]                @ 0x0800DFE2
    ldr.n r0, .L_lit_0800e0c8            @ 0x0800DFE6 | SRAM: Monotonic 50 kHz (20 us) tick counter incremented in SysTick_Handler (0x20003F20)
    ldrd r6, r7, [r0]                    @ 0x0800DFE8
    subs r2, r6, r2                      @ 0x0800DFEC
    sbcs.w r3, r7, r3                    @ 0x0800DFEE
    ldrd r6, r7, [r1, #0x10]             @ 0x0800DFF2
    cmp r7, r3                           @ 0x0800DFF6
    bhi.n .L_0800e04a                    @ 0x0800DFF8
    blo.n .L_0800e000                    @ 0x0800DFFA
    cmp r6, r2                           @ 0x0800DFFC
    bhs.n .L_0800e04a                    @ 0x0800DFFE
.L_0800e000:
    ldrd r2, r3, [r0]                    @ 0x0800E000
    strd r2, r3, [r1, #8]                @ 0x0800E004
    ldrb r0, [r1]                        @ 0x0800E008
    cmp r0, #0                           @ 0x0800E00A
    bne.n .L_0800e018                    @ 0x0800E00C
    movs r1, #0x20                       @ 0x0800E00E
    ldrb r0, [r4]                        @ 0x0800E010
    bl led_set_brightness                @ 0x0800E012 | Set LED brightness 0..32 (clamps backlit panel LEDs 2..
    b.n .L_0800e04a                      @ 0x0800E016
.L_0800e018:
    ldrb r0, [r1, #3]                    @ 0x0800E018
    cmp r0, #0xff                        @ 0x0800E01A
    beq.n .L_0800e042                    @ 0x0800E01C
    ldrb r0, [r1, #3]                    @ 0x0800E01E
    .inst.n 0x1E40              @ subs r0, r0, #1                  ; 0x0800E020
    strb r0, [r1, #3]                    @ 0x0800E022
    ldrb r0, [r1, #3]                    @ 0x0800E024
    cmp r0, #0                           @ 0x0800E026
    bne.n .L_0800e038                    @ 0x0800E028
    movs r0, #0                          @ 0x0800E02A
    strb r0, [r1, #2]                    @ 0x0800E02C
    ldrb r1, [r1, #1]                    @ 0x0800E02E
    ldrb r0, [r4]                        @ 0x0800E030
    bl led_set_brightness                @ 0x0800E032 | Set LED brightness 0..32 (clamps backlit panel LEDs 2..
    b.n .L_0800e04a                      @ 0x0800E036
.L_0800e038:
    movs r1, #0                          @ 0x0800E038
    ldrb r0, [r4]                        @ 0x0800E03A
    bl led_set_brightness                @ 0x0800E03C | Set LED brightness 0..32 (clamps backlit panel LEDs 2..
    b.n .L_0800e04a                      @ 0x0800E040
.L_0800e042:
    movs r1, #0                          @ 0x0800E042
    ldrb r0, [r4]                        @ 0x0800E044
    bl led_set_brightness                @ 0x0800E046 | Set LED brightness 0..32 (clamps backlit panel LEDs 2..
.L_0800e04a:
    ldrb r0, [r4]                        @ 0x0800E04A
    .inst.n 0x1C40              @ adds r0, r0, #1                  ; 0x0800E04C
    strb r0, [r4]                        @ 0x0800E04E
    ldrb r0, [r4]                        @ 0x0800E050
    cmp r0, #0x18                        @ 0x0800E052
    blt.n .L_0800e05a                    @ 0x0800E054
    movs r0, #0                          @ 0x0800E056
    strb r0, [r4]                        @ 0x0800E058
.L_0800e05a:
    pop {r4, r6, r7, pc}                 @ 0x0800E05A
.global fn_0800e05c
.thumb_func
fn_0800e05c:
    push.w {r4, r5, r6, r7, r8, lr}      @ 0x0800E05C
    mov r8, r0                           @ 0x0800E060
    movs r7, r1                          @ 0x0800E062
    movs r4, r2                          @ 0x0800E064
    movs r5, r3                          @ 0x0800E066
    ldr r6, [sp, #0x18]                  @ 0x0800E068
    movs r1, #0                          @ 0x0800E06A
    mov r0, r8                           @ 0x0800E06C
    uxtb r0, r0                          @ 0x0800E06E
    bl led_set_brightness                @ 0x0800E070 | Set LED brightness 0..32 (clamps backlit panel LEDs 2..
    ldr.n r1, .L_lit_0800e0bc            @ 0x0800E074 | SRAM: 24 LED state structs (brightness, blink period, countdown ticks) (0x20002780)
    uxtb.w r8, r8                        @ 0x0800E076
    movs r0, #0x18                       @ 0x0800E07A
    mul r8, r0, r8                       @ 0x0800E07C
    add.w r0, r1, r8                     @ 0x0800E080
    strb r7, [r0, #3]                    @ 0x0800E084
    ldr.n r1, .L_lit_0800e0c8            @ 0x0800E086 | SRAM: Monotonic 50 kHz (20 us) tick counter incremented in SysTick_Handler (0x20003F20)
    ldrd r2, r3, [r1]                    @ 0x0800E088
    strd r2, r3, [r0, #8]                @ 0x0800E08C
    strd r4, r5, [r0, #0x10]             @ 0x0800E090
    strb r6, [r0, #1]                    @ 0x0800E094
    movs r1, #1                          @ 0x0800E096
    strb r1, [r0, #2]                    @ 0x0800E098
    pop.w {r4, r5, r6, r7, r8, pc}       @ 0x0800E09A
.global fn_0800e09e
.thumb_func
fn_0800e09e:
    push {r3, r4, r5, lr}                @ 0x0800E09E
    movs r3, #0                          @ 0x0800E0A0
    ldr.n r4, .L_lit_0800e0bc            @ 0x0800E0A2 | SRAM: 24 LED state structs (brightness, blink period, countdown ticks) (0x20002780)
    movs r5, r0                          @ 0x0800E0A4
    uxtb r5, r5                          @ 0x0800E0A6
    movs r2, #0x18                       @ 0x0800E0A8
    muls r5, r2, r5                      @ 0x0800E0AA
    add.w r2, r4, r5                     @ 0x0800E0AC
    strb r3, [r2, #2]                    @ 0x0800E0B0
    uxtb r1, r1                          @ 0x0800E0B2
    uxtb r0, r0                          @ 0x0800E0B4
    bl led_set_brightness                @ 0x0800E0B6 | Set LED brightness 0..32 (clamps backlit panel LEDs 2..
    pop {r0, r4, r5, pc}                 @ 0x0800E0BA
    .p2alignw 2, 0x0000         @ align literal pool to 4 bytes
.L_lit_0800e0bc:
    .word RAM_LED_STATES            @ SRAM: 24 LED state structs (brightness, blink period, countdown ticks) (0x20002780)
.L_lit_0800e0c0:
    .word RAM_LED_PWM_FSM           @ SRAM: 74HC595 LedPwm DMA FSM state (1=start SPI1 DMA, 2=latch PB4 HIGH) (0x20003FE9)
.L_lit_0800e0c4:
    .word HW_GPIOB_BASE             @ HW/Fixed: GPIOB (PB0..2 Mux, PB3..5 SPI1 LEDs, PB6..7 USART1, PB8..9 BtnCols, PB10..15 OLED/SRCLR) (0x40010C00)
.L_lit_0800e0c8:
    .word RAM_TICK_20US             @ SRAM: Monotonic 50 kHz (20 us) tick counter incremented in SysTick_Handler (0x20003F20)
.L_lit_0800e0cc:
    .word RAM_LED_PWM_FRAME         @ SRAM: Current 74HC595 PWM frame index (0..31) (0x20003FEA)
.L_lit_0800e0d0:
    .word RAM_LED_PWM_RING          @ SRAM: 74HC595 32-frame x 3-byte PWM shift-out DMA buffer (active-LOW bits) (0x20003BC8)
.L_lit_0800e0d4:
    .word HW_DMA1_CH3_MADDR         @ HW/Fixed: DMA1 Channel 3 CMADDR (0x4002003C)
.L_lit_0800e0d8:
    .word HW_DMA1_CH3_CTRL          @ HW/Fixed: DMA1 Channel 3 CTRL (LED PWM SPI1 TX) (0x40020030)
.L_lit_0800e0dc:
    .word HW_SPI1_BASE              @ HW/Fixed: SPI1 base (74HC595 24-LED shift chain) (0x40013000)
.L_lit_0800e0e4:
    .word RAM_LED_GLOBAL_MODE       @ SRAM: LED global test / all-on mode flag (0x20003FEB)
