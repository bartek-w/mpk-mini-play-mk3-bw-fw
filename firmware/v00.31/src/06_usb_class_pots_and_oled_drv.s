@ =============================================================================
@ 06_usb_class_pots_and_oled_drv.s — USB HID/MIDI class, Knobs/Joystick/Encoder/Volume, DMA utils & SSD1306 SPI2 driver
@ Stock range: 0x08014380..0x08016697 (8984 bytes)
@ =============================================================================
.syntax unified
.cpu cortex-m4
.thumb
.include "hw_regs.inc"
.include "sram_map.inc"

.section .app_code.06, "ax", %progbits
    .p2align 2


@ ---- usbd_ad21_class_init (stock 0x08014380) ----
@ USB class init: opens EPs 0x81/0x01 (HID) and 0x83/0x02 (MIDI) maxpkt 32 B
.global usbd_ad21_class_init
.thumb_func
usbd_ad21_class_init:
    push {r4, lr}                        @ 0x08014380
    movs r4, r0                          @ 0x08014382
    movs r3, #3                          @ 0x08014384
    movs r2, #0x20                       @ 0x08014386
    movs r1, #0x81                       @ 0x08014388
    movs r0, r4                          @ 0x0801438A
    bl fn_080145be                       @ 0x0801438C
    movs r3, #3                          @ 0x08014390
    movs r2, #0x20                       @ 0x08014392
    movs r1, #1                          @ 0x08014394
    movs r0, r4                          @ 0x08014396
    bl fn_080145be                       @ 0x08014398
    movs r3, #2                          @ 0x0801439C
    movs r2, #0x20                       @ 0x0801439E
    movs r1, #0x83                       @ 0x080143A0
    movs r0, r4                          @ 0x080143A2
    bl fn_080145be                       @ 0x080143A4
    movs r3, #2                          @ 0x080143A8
    movs r2, #0x20                       @ 0x080143AA
    movs r1, #2                          @ 0x080143AC
    movs r0, r4                          @ 0x080143AE
    bl fn_080145be                       @ 0x080143B0
    movs r0, #1                          @ 0x080143B4
    ldr.n r1, .L_lit_080144fc            @ 0x080143B6 | SRAM: USB EP 0x83 MIDI TX idle flag (1=ready, 0=busy) (0x20000430)
    strb r0, [r1]                        @ 0x080143B8
    movs r0, #0                          @ 0x080143BA
    ldr.n r1, .L_lit_08014500            @ 0x080143BC | SRAM: USB EP 0x02 MIDI RX pending flag (1=packet ready) (0x20004019)
    strb r0, [r1]                        @ 0x080143BE
    movs r3, #0x20                       @ 0x080143C0
    ldr.n r2, .L_lit_08014504            @ 0x080143C2 | SRAM: 32 B EP 0x02 USB-MIDI bulk OUT RX staging buffer (0x20003D78)
    movs r1, #2                          @ 0x080143C4
    movs r0, r4                          @ 0x080143C6
    bl usbd_ept_recv                     @ 0x080143C8 | Arm OUT endpoint RX buffer [M3/M4 HLE hook]
    movs r0, #0                          @ 0x080143CC
    ldr.n r1, .L_lit_08014508            @ 0x080143CE | SRAM: USB EP 0x01 HID RX pending flag (1=report ready) (0x2000401A)
    strb r0, [r1]                        @ 0x080143D0
    movs r3, #0x20                       @ 0x080143D2
    ldr.n r2, .L_lit_0801450c            @ 0x080143D4 | SRAM: 32 B EP 0x01 HID OUT RX staging buffer (0x20003D98)
    movs r1, #1                          @ 0x080143D6
    movs r0, r4                          @ 0x080143D8
    bl usbd_ept_recv                     @ 0x080143DA | Arm OUT endpoint RX buffer [M3/M4 HLE hook]
    movs r0, #0                          @ 0x080143DE
    pop {r4, pc}                         @ 0x080143E0
@ [v31-audit] fn_080143e2: usbd_ad21_class_clear (40 B): USB class de-init closing MIDI/HID endpoints.
.global fn_080143e2
.thumb_func
fn_080143e2:
    push {r4, lr}                        @ 0x080143E2
    movs r4, r0                          @ 0x080143E4
    movs r1, #0x81                       @ 0x080143E6
    movs r0, r4                          @ 0x080143E8
    bl fn_08014622                       @ 0x080143EA
    movs r1, #1                          @ 0x080143EE
    movs r0, r4                          @ 0x080143F0
    bl fn_08014622                       @ 0x080143F2
    movs r1, #0x83                       @ 0x080143F6
    movs r0, r4                          @ 0x080143F8
    bl fn_08014622                       @ 0x080143FA
    movs r1, #2                          @ 0x080143FE
    movs r0, r4                          @ 0x08014400
    bl fn_08014622                       @ 0x08014402
    movs r0, #0                          @ 0x08014406
    pop {r4, pc}                         @ 0x08014408
@ [v31-audit] fn_0801440a: usbd_ad21_class_setup (86 B): USB class SETUP handler serving HID & HID Report descriptors.
.global fn_0801440a
.thumb_func
fn_0801440a:
    push {r4, lr}                        @ 0x0801440A
    movs r2, #0                          @ 0x0801440C
    movs r3, #0                          @ 0x0801440E
    ldrb r4, [r1]                        @ 0x08014410
    tst.w r4, #0x60                      @ 0x08014412
    bne.n .L_0801445c                    @ 0x08014416
    ldrb r4, [r1, #1]                    @ 0x08014418
    cmp r4, #6                           @ 0x0801441A
    bne.n .L_0801445c                    @ 0x0801441C
    ldrh r4, [r1, #2]                    @ 0x0801441E
    uxth r4, r4                          @ 0x08014420
    lsrs r4, r4, #8                      @ 0x08014422
    uxth r4, r4                          @ 0x08014424
    cmp r4, #0x22                        @ 0x08014426
    bne.n .L_0801443a                    @ 0x08014428
    ldrh r2, [r1, #6]                    @ 0x0801442A
    cmp r2, #0x35                        @ 0x0801442C
    blo.n .L_08014434                    @ 0x0801442E
    movs r2, #0x34                       @ 0x08014430
    b.n .L_08014436                      @ 0x08014432
.L_08014434:
    ldrh r2, [r1, #6]                    @ 0x08014434
.L_08014436:
    ldr.n r3, .L_lit_08014510            @ 0x08014436 | SRAM: HID Vendor Report Descriptor (UsagePage 0xFFA0, 32 B IN/OUT) (0x20000354)
    b.n .L_08014454                      @ 0x08014438
.L_0801443a:
    ldrh r4, [r1, #2]                    @ 0x0801443A
    uxth r4, r4                          @ 0x0801443C
    lsrs r4, r4, #8                      @ 0x0801443E
    uxth r4, r4                          @ 0x08014440
    cmp r4, #0x21                        @ 0x08014442
    bne.n .L_08014454                    @ 0x08014444
    ldr.n r3, .L_lit_08014514            @ 0x08014446 | SRAM: Embedded HID descriptor inside USB Config Descriptor (+0x12) (0x200002DE)
    ldrh r2, [r1, #6]                    @ 0x08014448
    cmp r2, #0xa                         @ 0x0801444A
    blt.n .L_08014452                    @ 0x0801444C
    movs r2, #9                          @ 0x0801444E
    b.n .L_08014454                      @ 0x08014450
.L_08014452:
    ldrh r2, [r1, #6]                    @ 0x08014452
.L_08014454:
    uxth r2, r2                          @ 0x08014454
    movs r1, r3                          @ 0x08014456
    bl fn_08017538                       @ 0x08014458
.L_0801445c:
    movs r0, #0                          @ 0x0801445C
    pop {r4, pc}                         @ 0x0801445E
@ [v31-audit] fn_08014460: usbd_ad21_get_cfg_desc (8 B): returns RAM_USB_CONFIG_DESC ptr and length 133 B.
.global fn_08014460
.thumb_func
fn_08014460:
    movs r0, #0x85                       @ 0x08014460
    strh r0, [r1]                        @ 0x08014462
    ldr.n r0, .L_lit_08014518            @ 0x08014464 | SRAM: Full USB Configuration Descriptor (133 B: IF0 HID + IF1 Audio + IF2 MIDI) (0x200002CC)
    bx lr                                @ 0x08014466
@ [v31-audit] fn_08014468: usbd_ad21_in_handler (40 B): USB IN complete callback flushing TX FIFO and setting RAM_USB_MIDI_TX_READY=1.
.global fn_08014468
.thumb_func
fn_08014468:
    push {r7, lr}                        @ 0x08014468
    movs r2, r1                          @ 0x0801446A
    uxtb r2, r2                          @ 0x0801446C
    cmp r2, #3                           @ 0x0801446E
    bne.n .L_08014480                    @ 0x08014470
    movs r1, #0x83                       @ 0x08014472
    bl fn_08014780                       @ 0x08014474
    movs r0, #1                          @ 0x08014478
    ldr.n r1, .L_lit_080144fc            @ 0x0801447A | SRAM: USB EP 0x83 MIDI TX idle flag (1=ready, 0=busy) (0x20000430)
    strb r0, [r1]                        @ 0x0801447C
    b.n .L_0801448c                      @ 0x0801447E
.L_08014480:
    uxtb r1, r1                          @ 0x08014480
    cmp r1, #1                           @ 0x08014482
    bne.n .L_0801448c                    @ 0x08014484
    movs r1, #0x81                       @ 0x08014486
    bl fn_08014780                       @ 0x08014488
.L_0801448c:
    movs r0, #0                          @ 0x0801448C
    pop {r1, pc}                         @ 0x0801448E
@ [v31-audit] fn_08014490: usbd_ad21_out_handler (60 B): USB OUT complete callback latching MIDI/HID RX flags and re-arming OUT EP.
.global fn_08014490
.thumb_func
fn_08014490:
    push {r7, lr}                        @ 0x08014490
    movs r2, r1                          @ 0x08014492
    uxtb r2, r2                          @ 0x08014494
    cmp r2, #2                           @ 0x08014496
    bne.n .L_080144b2                    @ 0x08014498
    uxtb r1, r1                          @ 0x0801449A
    movs r2, #0x28                       @ 0x0801449C
    muls r1, r2, r1                      @ 0x0801449E
    add r0, r1                           @ 0x080144A0
    ldr.w r0, [r0, #0x38c]               @ 0x080144A2
    ldr.n r1, .L_lit_0801451c            @ 0x080144A6 | SRAM: USB EP 0x02 received MIDI byte count (up to 32 B) (0x20004018)
    strb r0, [r1]                        @ 0x080144A8
    movs r0, #1                          @ 0x080144AA
    ldr.n r1, .L_lit_08014500            @ 0x080144AC | SRAM: USB EP 0x02 MIDI RX pending flag (1=packet ready) (0x20004019)
    strb r0, [r1]                        @ 0x080144AE
    b.n .L_080144c8                      @ 0x080144B0
.L_080144b2:
    uxtb r1, r1                          @ 0x080144B2
    cmp r1, #1                           @ 0x080144B4
    bne.n .L_080144c8                    @ 0x080144B6
    movs r3, #0x20                       @ 0x080144B8
    ldr.n r2, .L_lit_0801450c            @ 0x080144BA | SRAM: 32 B EP 0x01 HID OUT RX staging buffer (0x20003D98)
    movs r1, #1                          @ 0x080144BC
    bl usbd_ept_recv                     @ 0x080144BE | Arm OUT endpoint RX buffer [M3/M4 HLE hook]
    movs r0, #1                          @ 0x080144C2
    ldr.n r1, .L_lit_08014508            @ 0x080144C4 | SRAM: USB EP 0x01 HID RX pending flag (1=report ready) (0x2000401A)
    strb r0, [r1]                        @ 0x080144C6
.L_080144c8:
    movs r0, #0                          @ 0x080144C8
    pop {r1, pc}                         @ 0x080144CA

@ ---- usbd_send_ep (stock 0x080144CC) ----
@ Send IN packet via OTGFS EP (r0=ep 0x81/0x83, r1=buf, r2=len) [M3/M4 HLE hook]
.global usbd_send_ep
.thumb_func
usbd_send_ep:
    push {r3, r4, r5, lr}                @ 0x080144CC
    movs r3, r2                          @ 0x080144CE
    ldr.n r4, .L_lit_08014520            @ 0x080144D0 | SRAM: OTGFS USB device stack handle (`udev`, +0x112=0x20000546 conn_state) (0x20000434)
    ldrb.w r2, [r4, #0x112]              @ 0x080144D2
    cmp r2, #3                           @ 0x080144D6
    bne.n .L_080144f6                    @ 0x080144D8
    movs r2, r0                          @ 0x080144DA
    uxtb r2, r2                          @ 0x080144DC
    cmp r2, #0x83                        @ 0x080144DE
    bne.n .L_080144e8                    @ 0x080144E0
    movs r2, #0                          @ 0x080144E2
    ldr.n r5, .L_lit_080144fc            @ 0x080144E4 | SRAM: USB EP 0x83 MIDI TX idle flag (1=ready, 0=busy) (0x20000430)
    strb r2, [r5]                        @ 0x080144E6
.L_080144e8:
    uxth r3, r3                          @ 0x080144E8
    movs r2, r1                          @ 0x080144EA
    movs r1, r0                          @ 0x080144EC
    uxtb r1, r1                          @ 0x080144EE
    movs r0, r4                          @ 0x080144F0
    bl fn_080146ac                       @ 0x080144F2
.L_080144f6:
    movs r0, #0                          @ 0x080144F6
    pop {r1, r4, r5, pc}                 @ 0x080144F8
    .p2alignw 2, 0x0000         @ align pool/data to 4 bytes
.L_lit_080144fc:
    .word RAM_USB_MIDI_TX_READY     @ SRAM: USB EP 0x83 MIDI TX idle flag (1=ready, 0=busy) (0x20000430)
.L_lit_08014500:
    .word RAM_USB_MIDI_RX_FLAG      @ SRAM: USB EP 0x02 MIDI RX pending flag (1=packet ready) (0x20004019)
.L_lit_08014504:
    .word RAM_USB_MIDI_RX_BUF       @ SRAM: 32 B EP 0x02 USB-MIDI bulk OUT RX staging buffer (0x20003D78)
.L_lit_08014508:
    .word RAM_USB_HID_RX_FLAG       @ SRAM: USB EP 0x01 HID RX pending flag (1=report ready) (0x2000401A)
.L_lit_0801450c:
    .word RAM_USB_HID_RX_BUF        @ SRAM: 32 B EP 0x01 HID OUT RX staging buffer (0x20003D98)
.L_lit_08014510:
    .word RAM_USB_HID_REPORT_DESC   @ SRAM: HID Vendor Report Descriptor (UsagePage 0xFFA0, 32 B IN/OUT) (0x20000354)
.L_lit_08014514:
    .word RAM_USB_HID_DESC          @ SRAM: Embedded HID descriptor inside USB Config Descriptor (+0x12) (0x200002DE)
.L_lit_08014518:
    .word RAM_USB_CONFIG_DESC       @ SRAM: Full USB Configuration Descriptor (133 B: IF0 HID + IF1 Audio + IF2 MIDI) (0x200002CC)
.L_lit_0801451c:
    .word RAM_USB_MIDI_RX_LEN       @ SRAM: USB EP 0x02 received MIDI byte count (up to 32 B) (0x20004018)
.L_lit_08014520:
    .word RAM_USBD_UDEV             @ SRAM: OTGFS USB device stack handle (`udev`, +0x112=0x20000546 conn_state) (0x20000434)
@ [v31-audit] fn_08014524: usbd_core_init (154 B): Artery USBD core init (OTGFS global/device regs, FIFOs, IRQ masks).
.global fn_08014524
.thumb_func
fn_08014524:
    push {r4, lr}                        @ 0x08014524
    movs r4, r0                          @ 0x08014526
    uxtb r1, r1                          @ 0x08014528
    movs r0, r4                          @ 0x0801452A
    bl fn_080176b0                       @ 0x0801452C
    movs r0, #1                          @ 0x08014530
    strb.w r0, [r4, #0x112]              @ 0x08014532
    movs r0, #0                          @ 0x08014536
    strb.w r0, [r4, #0x114]              @ 0x08014538
    movs r0, #0                          @ 0x0801453C
    b.n .L_08014566                      @ 0x0801453E
.L_08014540:
    movs r1, #0x28                       @ 0x08014540
    mul r1, r1, r0                       @ 0x08014542
    add r1, r4                           @ 0x08014546
    adds.w r1, r1, #0x11c                @ 0x08014548
    movs r2, #1                          @ 0x0801454C
    strb r2, [r1, #1]                    @ 0x0801454E
    strb r0, [r1]                        @ 0x08014550
    strh r0, [r1, #6]                    @ 0x08014552
    movs r2, #0                          @ 0x08014554
    strb r2, [r1, #3]                    @ 0x08014556
    movs r2, #0x40                       @ 0x08014558
    str r2, [r1, #8]                     @ 0x0801455A
    movs r2, #0                          @ 0x0801455C
    str r2, [r1, #0xc]                   @ 0x0801455E
    movs r2, #0                          @ 0x08014560
    str r2, [r1, #0x14]                  @ 0x08014562
    .inst.n 0x1C40              @ adds r0, r0, #1                  ; 0x08014564
.L_08014566:
    ldrb r1, [r4, #1]                    @ 0x08014566
    cmp r0, r1                           @ 0x08014568
    blo.n .L_08014540                    @ 0x0801456A
    movs r0, #0                          @ 0x0801456C
    b.n .L_08014596                      @ 0x0801456E
.L_08014570:
    movs r1, #0x28                       @ 0x08014570
    mul r1, r1, r0                       @ 0x08014572
    add r1, r4                           @ 0x08014576
    adds.w r1, r1, #0x374                @ 0x08014578
    movs r2, #0                          @ 0x0801457C
    strb r2, [r1, #1]                    @ 0x0801457E
    strb r0, [r1]                        @ 0x08014580
    strh r0, [r1, #6]                    @ 0x08014582
    movs r2, #0                          @ 0x08014584
    strb r2, [r1, #3]                    @ 0x08014586
    movs r2, #0x40                       @ 0x08014588
    str r2, [r1, #8]                     @ 0x0801458A
    movs r2, #0                          @ 0x0801458C
    str r2, [r1, #0xc]                   @ 0x0801458E
    movs r2, #0                          @ 0x08014590
    str r2, [r1, #0x14]                  @ 0x08014592
    .inst.n 0x1C40              @ adds r0, r0, #1                  ; 0x08014594
.L_08014596:
    ldrb r1, [r4, #1]                    @ 0x08014596
    cmp r0, r1                           @ 0x08014598
    blo.n .L_08014570                    @ 0x0801459A
    movs r0, r4                          @ 0x0801459C
    bl fn_080177c4                       @ 0x0801459E
    movs r0, r4                          @ 0x080145A2
    bl fn_08017768                       @ 0x080145A4
    movs r1, #0                          @ 0x080145A8
    movs r0, r4                          @ 0x080145AA
    bl fn_0801786c                       @ 0x080145AC
    movs r0, r4                          @ 0x080145B0
    bl fn_080178e2                       @ 0x080145B2
    movs r0, r4                          @ 0x080145B6
    bl fn_080177ac                       @ 0x080145B8
    pop {r4, pc}                         @ 0x080145BC
@ [v31-audit] fn_080145be: usbd_ept_open (100 B): opens USB IN/OUT endpoint in udev and hardware.
.global fn_080145be
.thumb_func
fn_080145be:
    push {r3, r4, r5, lr}                @ 0x080145BE
    movs r4, r1                          @ 0x080145C0
    uxtb r4, r4                          @ 0x080145C2
    lsls r4, r4, #0x18                   @ 0x080145C4
    bpl.n .L_080145de                    @ 0x080145C6
    movs r5, r1                          @ 0x080145C8
    uxtb r5, r5                          @ 0x080145CA
    ands r5, r5, #0x7f                   @ 0x080145CC
    movs r4, #0x28                       @ 0x080145D0
    muls r5, r4, r5                      @ 0x080145D2
    add.w r4, r0, r5                     @ 0x080145D4
    adds.w r4, r4, #0x11c                @ 0x080145D8
    b.n .L_080145f2                      @ 0x080145DC
.L_080145de:
    movs r5, r1                          @ 0x080145DE
    uxtb r5, r5                          @ 0x080145E0
    ands r5, r5, #0x7f                   @ 0x080145E2
    movs r4, #0x28                       @ 0x080145E6
    muls r5, r4, r5                      @ 0x080145E8
    add.w r4, r0, r5                     @ 0x080145EA
    adds.w r4, r4, #0x374                @ 0x080145EE
.L_080145f2:
    ands r5, r1, #0x7f                   @ 0x080145F2
    strb r5, [r4]                        @ 0x080145F6
    uxtb r1, r1                          @ 0x080145F8
    lsrs r1, r1, #7                      @ 0x080145FA
    strb r1, [r4, #1]                    @ 0x080145FC
    uxth r2, r2                          @ 0x080145FE
    str r2, [r4, #8]                     @ 0x08014600
    strb r3, [r4, #3]                    @ 0x08014602
    ldrb r1, [r4, #1]                    @ 0x08014604
    cmp r1, #0                           @ 0x08014606
    beq.n .L_0801460e                    @ 0x08014608
    ldrb r1, [r4]                        @ 0x0801460A
    strh r1, [r4, #6]                    @ 0x0801460C
.L_0801460e:
    uxtb r3, r3                          @ 0x0801460E
    cmp r3, #2                           @ 0x08014610
    bne.n .L_08014618                    @ 0x08014612
    movs r1, #0                          @ 0x08014614
    strb r1, [r4, #4]                    @ 0x08014616
.L_08014618:
    movs r1, r4                          @ 0x08014618
    bl fn_08017b08                       @ 0x0801461A
    movs r0, #0                          @ 0x0801461E
    pop {r1, r4, r5, pc}                 @ 0x08014620
@ [v31-audit] fn_08014622: usbd_ept_close (74 B): closes USB IN/OUT endpoint in udev and hardware.
.global fn_08014622
.thumb_func
fn_08014622:
    push {r7, lr}                        @ 0x08014622
    movs r2, r1                          @ 0x08014624
    movs r1, r2                          @ 0x08014626
    uxtb r1, r1                          @ 0x08014628
    lsls r1, r1, #0x18                   @ 0x0801462A
    bpl.n .L_08014644                    @ 0x0801462C
    movs r3, r2                          @ 0x0801462E
    uxtb r3, r3                          @ 0x08014630
    ands r3, r3, #0x7f                   @ 0x08014632
    movs r1, #0x28                       @ 0x08014636
    muls r3, r1, r3                      @ 0x08014638
    add.w r1, r0, r3                     @ 0x0801463A
    adds.w r1, r1, #0x11c                @ 0x0801463E
    b.n .L_08014658                      @ 0x08014642
.L_08014644:
    movs r3, r2                          @ 0x08014644
    uxtb r3, r3                          @ 0x08014646
    ands r3, r3, #0x7f                   @ 0x08014648
    movs r1, #0x28                       @ 0x0801464C
    muls r3, r1, r3                      @ 0x0801464E
    add.w r1, r0, r3                     @ 0x08014650
    adds.w r1, r1, #0x374                @ 0x08014654
.L_08014658:
    ands r3, r2, #0x7f                   @ 0x08014658
    strb r3, [r1]                        @ 0x0801465C
    uxtb r2, r2                          @ 0x0801465E
    lsrs r2, r2, #7                      @ 0x08014660
    strb r2, [r1, #1]                    @ 0x08014662
    bl fn_08017b7c                       @ 0x08014664
    movs r0, #0                          @ 0x08014668
    pop {r1, pc}                         @ 0x0801466A

@ ---- usbd_ept_recv (stock 0x0801466C) ----
@ Arm OUT endpoint RX buffer [M3/M4 HLE hook]
.global usbd_ept_recv
.thumb_func
usbd_ept_recv:
    push {r3, r4, r5, lr}                @ 0x0801466C
    movs r4, r1                          @ 0x0801466E
    movs r5, r4                          @ 0x08014670
    uxtb r5, r5                          @ 0x08014672
    ands r5, r5, #0x7f                   @ 0x08014674
    movs r1, #0x28                       @ 0x08014678
    muls r5, r1, r5                      @ 0x0801467A
    add.w r1, r0, r5                     @ 0x0801467C
    adds.w r1, r1, #0x374                @ 0x08014680
    str r2, [r1, #0xc]                   @ 0x08014684
    uxth r3, r3                          @ 0x08014686
    str r3, [r1, #0x14]                  @ 0x08014688
    movs r2, #0                          @ 0x0801468A
    str r2, [r1, #0x18]                  @ 0x0801468C
    movs r2, #0                          @ 0x0801468E
    strb r2, [r1, #1]                    @ 0x08014690
    ands r4, r4, #0x7f                   @ 0x08014692
    strb r4, [r1]                        @ 0x08014696
    ldrb r2, [r1]                        @ 0x08014698
    cmp r2, #0                           @ 0x0801469A
    bne.n .L_080146a4                    @ 0x0801469C
    bl fn_08017d18                       @ 0x0801469E
    b.n .L_080146a8                      @ 0x080146A2
.L_080146a4:
    bl fn_08017bd2                       @ 0x080146A4
.L_080146a8:
    movs r0, #0                          @ 0x080146A8
    pop {r1, r4, r5, pc}                 @ 0x080146AA
@ [v31-audit] fn_080146ac: usbd_ept_send (64 B): starts USB IN transfer on EP0 or EPn.
.global fn_080146ac
.thumb_func
fn_080146ac:
    push {r3, r4, r5, lr}                @ 0x080146AC
    movs r4, r1                          @ 0x080146AE
    movs r5, r4                          @ 0x080146B0
    uxtb r5, r5                          @ 0x080146B2
    ands r5, r5, #0x7f                   @ 0x080146B4
    movs r1, #0x28                       @ 0x080146B8
    muls r5, r1, r5                      @ 0x080146BA
    add.w r1, r0, r5                     @ 0x080146BC
    adds.w r1, r1, #0x11c                @ 0x080146C0
    movs r5, #1                          @ 0x080146C4
    strb r5, [r1, #1]                    @ 0x080146C6
    ands r4, r4, #0x7f                   @ 0x080146C8
    strb r4, [r1]                        @ 0x080146CC
    str r2, [r1, #0xc]                   @ 0x080146CE
    str r2, [r1, #0x10]                  @ 0x080146D0
    movs r2, #0                          @ 0x080146D2
    str r2, [r1, #0x18]                  @ 0x080146D4
    str r3, [r1, #0x14]                  @ 0x080146D6
    ldrb r2, [r1]                        @ 0x080146D8
    cmp r2, #0                           @ 0x080146DA
    bne.n .L_080146e4                    @ 0x080146DC
    bl fn_08017d18                       @ 0x080146DE
    b.n .L_080146e8                      @ 0x080146E2
.L_080146e4:
    bl fn_08017bd2                       @ 0x080146E4
.L_080146e8:
    movs r0, #0                          @ 0x080146E8
    pop {r1, r4, r5, pc}                 @ 0x080146EA
@ [v31-audit] fn_080146ec: usbd_ept_stall (74 B): sets STALL on IN/OUT endpoint.
.global fn_080146ec
.thumb_func
fn_080146ec:
    push {r7, lr}                        @ 0x080146EC
    movs r2, r1                          @ 0x080146EE
    uxtb r2, r2                          @ 0x080146F0
    lsls r2, r2, #0x18                   @ 0x080146F2
    bpl.n .L_0801470c                    @ 0x080146F4
    movs r3, r1                          @ 0x080146F6
    uxtb r3, r3                          @ 0x080146F8
    ands r3, r3, #0x7f                   @ 0x080146FA
    movs r2, #0x28                       @ 0x080146FE
    muls r3, r2, r3                      @ 0x08014700
    add.w r2, r0, r3                     @ 0x08014702
    adds.w r2, r2, #0x11c                @ 0x08014706
    b.n .L_0801471c                      @ 0x0801470A
.L_0801470c:
    movs r3, r1                          @ 0x0801470C
    uxtb r3, r3                          @ 0x0801470E
    movs r2, #0x28                       @ 0x08014710
    muls r3, r2, r3                      @ 0x08014712
    add.w r2, r0, r3                     @ 0x08014714
    adds.w r2, r2, #0x374                @ 0x08014718
.L_0801471c:
    movs r3, #1                          @ 0x0801471C
    strb r3, [r2, #2]                    @ 0x0801471E
    ands r3, r1, #0x7f                   @ 0x08014720
    strb r3, [r2]                        @ 0x08014724
    uxtb r1, r1                          @ 0x08014726
    lsrs r1, r1, #7                      @ 0x08014728
    strb r1, [r2, #1]                    @ 0x0801472A
    movs r1, r2                          @ 0x0801472C
    bl fn_08017dde                       @ 0x0801472E
    movs r0, #0                          @ 0x08014732
    pop {r1, pc}                         @ 0x08014734
@ [v31-audit] fn_08014736: usbd_ept_clear_stall (74 B): clears STALL and resets DATA0 PID on IN/OUT endpoint.
.global fn_08014736
.thumb_func
fn_08014736:
    push {r7, lr}                        @ 0x08014736
    movs r2, r1                          @ 0x08014738
    uxtb r2, r2                          @ 0x0801473A
    lsls r2, r2, #0x18                   @ 0x0801473C
    bpl.n .L_08014756                    @ 0x0801473E
    movs r3, r1                          @ 0x08014740
    uxtb r3, r3                          @ 0x08014742
    ands r3, r3, #0x7f                   @ 0x08014744
    movs r2, #0x28                       @ 0x08014748
    muls r3, r2, r3                      @ 0x0801474A
    add.w r2, r0, r3                     @ 0x0801474C
    adds.w r2, r2, #0x11c                @ 0x08014750
    b.n .L_08014766                      @ 0x08014754
.L_08014756:
    movs r3, r1                          @ 0x08014756
    uxtb r3, r3                          @ 0x08014758
    movs r2, #0x28                       @ 0x0801475A
    muls r3, r2, r3                      @ 0x0801475C
    add.w r2, r0, r3                     @ 0x0801475E
    adds.w r2, r2, #0x374                @ 0x08014762
.L_08014766:
    movs r3, #0                          @ 0x08014766
    strb r3, [r2, #2]                    @ 0x08014768
    ands r3, r1, #0x7f                   @ 0x0801476A
    strb r3, [r2]                        @ 0x0801476E
    uxtb r1, r1                          @ 0x08014770
    lsrs r1, r1, #7                      @ 0x08014772
    strb r1, [r2, #1]                    @ 0x08014774
    movs r1, r2                          @ 0x08014776
    bl fn_08017e1c                       @ 0x08014778
    movs r0, #0                          @ 0x0801477C
    pop {r1, pc}                         @ 0x0801477E
@ [v31-audit] fn_08014780: usbd_flush_fifo (30 B): flushes OTGFS TX or RX FIFO by endpoint direction.
.global fn_08014780
.thumb_func
fn_08014780:
    push {r7, lr}                        @ 0x08014780
    movs r2, r1                          @ 0x08014782
    uxtb r2, r2                          @ 0x08014784
    lsls r2, r2, #0x18                   @ 0x08014786
    bpl.n .L_08014796                    @ 0x08014788
    uxtb r1, r1                          @ 0x0801478A
    ands r1, r1, #0x7f                   @ 0x0801478C
    bl fn_080177de                       @ 0x08014790
    b.n .L_0801479a                      @ 0x08014794
.L_08014796:
    bl fn_08017826                       @ 0x08014796
.L_0801479a:
    movs r0, #0                          @ 0x0801479A
    pop {r1, pc}                         @ 0x0801479C
@ [v31-audit] fn_0801479e: usbd_get_recv_len (20 B): returns received OUT packet byte count for endpoint.
.global fn_0801479e
.thumb_func
fn_0801479e:
    movs r2, #0                          @ 0x0801479E
    uxtb r1, r1                          @ 0x080147A0
    bfi r2, r1, #4, #7                   @ 0x080147A2
    ldr r1, [r0, #0x10]                  @ 0x080147A6
    ldr r1, [r1]                         @ 0x080147A8
    orrs r2, r1                          @ 0x080147AA
    ldr r0, [r0, #0x10]                  @ 0x080147AC
    str r2, [r0]                         @ 0x080147AE
    bx lr                                @ 0x080147B0
@ [v31-audit] fn_080147b2: usbd_user_cb_init (2 B): no-op USBD user callback (bx lr).
.global fn_080147b2
.thumb_func
fn_080147b2:
    bx lr                                @ 0x080147B2
@ [v31-audit] fn_080147b4: usbd_user_cb_reset (18 B): no-op USBD user reset speed switch.
.global fn_080147b4
.thumb_func
fn_080147b4:
    uxtb r0, r0                          @ 0x080147B4
    cmp r0, #0                           @ 0x080147B6
    beq.n .L_080147c0                    @ 0x080147B8
    cmp r0, #1                           @ 0x080147BA
    beq.n .L_080147c2                    @ 0x080147BC
    b.n .L_080147c4                      @ 0x080147BE
.L_080147c0:
    b.n .L_080147c4                      @ 0x080147C0
.L_080147c2:
    b.n .L_080147c4                      @ 0x080147C2
.L_080147c4:
    bx lr                                @ 0x080147C4
@ [v31-audit] fn_080147c6: usbd_user_cb_configured (2 B): no-op USBD user callback (bx lr).
.global fn_080147c6
.thumb_func
fn_080147c6:
    bx lr                                @ 0x080147C6
@ [v31-audit] fn_080147c8: usbd_user_cb_suspend (2 B): no-op USBD user callback (bx lr).
.global fn_080147c8
.thumb_func
fn_080147c8:
    bx lr                                @ 0x080147C8
@ [v31-audit] fn_080147ca: usbd_user_cb_resume (2 B): no-op USBD user callback (bx lr).
.global fn_080147ca
.thumb_func
fn_080147ca:
    bx lr                                @ 0x080147CA
@ [v31-audit] fn_080147cc: usbd_user_cb_connect (2 B): no-op USBD user callback (bx lr).
.global fn_080147cc
.thumb_func
fn_080147cc:
    bx lr                                @ 0x080147CC
@ [v31-audit] fn_080147ce: usbd_user_cb_disconnect (2 B): no-op USBD user callback (bx lr).
.global fn_080147ce
.thumb_func
fn_080147ce:
    bx lr                                @ 0x080147CE
@ [v31-audit] fn_080147d0: controls_init (94 B): boot-inits knobs, encoder PA3/4, joystick, and preset state.
.global fn_080147d0
.thumb_func
fn_080147d0:
    push {r3, r4, r5, r6, r7, lr}        @ 0x080147D0
    bl fn_0801482e                       @ 0x080147D2
    movs r0, #0                          @ 0x080147D6
    ldr.w r1, .L_lit_08015058            @ 0x080147D8 | SRAM: Encoder quadrature edge stability counter (0x20003FE7)
    strb r0, [r1]                        @ 0x080147DC
    movs r0, #0                          @ 0x080147DE
    ldr.w r1, .L_lit_0801505c            @ 0x080147E0 | SRAM: Encoder quadrature previous state (1=CCW, 2=CW) (0x20003FE6)
    strb r0, [r1]                        @ 0x080147E4
    ldr.w r0, .L_lit_08015060            @ 0x080147E6 | HW/Fixed: GPIOA (PA0..2 ADC muxes, PA3..4 Enc, PA5 Batt, PA6 Sust, PA15 AMP_MUTE) (0x40010800)
    bl fn_0800c43c                       @ 0x080147EA
    ubfx r0, r0, #3, #2                  @ 0x080147EE
    ldr.w r1, .L_lit_08015064            @ 0x080147F2 | SRAM: Previous PA3/PA4 quadrature pin sample (0x20003FE5)
    strb r0, [r1]                        @ 0x080147F6
    ldr.w r6, .L_lit_08015068            @ 0x080147F8 | SRAM: Current Knob scanning index (0..3) (0x20003FE2)
    movs r0, #0                          @ 0x080147FC
    strb r0, [r6]                        @ 0x080147FE
    ldr.w r7, .L_lit_0801506c            @ 0x08014800 | SRAM: Monotonic 50 kHz (20 us) tick counter incremented in SysTick_Handler (0x20003F20)
    ldrd r4, r5, [r7]                    @ 0x08014804
    b.n .L_0801480e                      @ 0x08014808
.L_0801480a:
    bl knobs_poll_service                @ 0x0801480A | Scan K1..K4 w/ soft-takeover: Bank A (CC 74/71/91/93) &
.L_0801480e:
    movs r0, r4                          @ 0x0801480E
    movs r1, r5                          @ 0x08014810
    ldrd r2, r3, [r7]                    @ 0x08014812
    subs r0, r2, r0                      @ 0x08014816
    sbcs.w r1, r3, r1                    @ 0x08014818
    cmp r1, #0                           @ 0x0801481C
    blo.n .L_0801480a                    @ 0x0801481E
    bhi.n .L_08014828                    @ 0x08014820
    cmp.w r0, #0x3e8                     @ 0x08014822
    blo.n .L_0801480a                    @ 0x08014826
.L_08014828:
    movs r0, #0                          @ 0x08014828
    strb r0, [r6]                        @ 0x0801482A
    pop {r0, r4, r5, r6, r7, pc}         @ 0x0801482C
@ [v31-audit] fn_0801482e: preset_apply_knobs_and_joy (480 B): loads active preset knob CCs/ranges/LEDs & joystick config and arms soft-takeover.
.global fn_0801482e
.thumb_func
fn_0801482e:
    push.w {r4, r5, r6, r7, r8, lr}      @ 0x0801482E
    ldr.w r4, .L_lit_08015070            @ 0x08014832 | SRAM: Active 215-byte AD21 preset RAM mirror (+205=voice, +206=drum_kit) (0x20003740)
    ldrb r0, [r4, #0x12]                 @ 0x08014836
    ldr.w r1, .L_lit_08015074            @ 0x08014838 | SRAM: Active MIDI channel for Keybed + Knobs in Controller mode (0..15) (0x20003FE3)
    strb r0, [r1]                        @ 0x0801483C
    movs r0, #0                          @ 0x0801483E
    ldr.w r1, .L_lit_08015078            @ 0x08014840 | SRAM: Active MIDI channel for Pads in Controller mode (default 9 = Ch 10) (0x20003FE4)
    strb r0, [r1]                        @ 0x08014844
    movs r1, #0x20                       @ 0x08014846
    movs r0, #6                          @ 0x08014848
    bl led_set_brightness                @ 0x0801484A | Set LED brightness 0..32 (clamps backlit panel LEDs 2..
    movs r1, #0                          @ 0x0801484E
    movs r0, #7                          @ 0x08014850
    bl led_set_brightness                @ 0x08014852 | Set LED brightness 0..32 (clamps backlit panel LEDs 2..
    movs r5, #0                          @ 0x08014856
    b.n .L_080148de                      @ 0x08014858
.L_0801485a:
    ldr.w r1, .L_lit_0801507c            @ 0x0801485A | SRAM: Preset SysEx write / knob refresh staging struct (0x20003CE8)
    movs r2, r5                          @ 0x0801485E
    uxtb r2, r2                          @ 0x08014860
    movs r0, #0x18                       @ 0x08014862
    muls r2, r0, r2                      @ 0x08014864
    add r1, r2                           @ 0x08014866
    movs r2, r6                          @ 0x08014868
    uxtb r2, r2                          @ 0x0801486A
    movs r0, #6                          @ 0x0801486C
    muls r2, r0, r2                      @ 0x0801486E
    add.w r7, r1, r2                     @ 0x08014870
    ldr.w r0, .L_lit_08015080            @ 0x08014874 | .rodata -> ro_knob_adc_lut (0x0801BA1C)
    movs r1, r6                          @ 0x08014878
    uxtb r1, r1                          @ 0x0801487A
    ldrb r0, [r0, r1]                    @ 0x0801487C
    bl adc_get_channel                   @ 0x0801487E | Return filtered 12-bit ADC value for logical channel 0.
    uxth r0, r0                          @ 0x08014882
    lsrs r0, r0, #5                      @ 0x08014884
    strh r0, [r7]                        @ 0x08014886
    movs r0, #0x13                       @ 0x08014888
    movs r1, #0x4c                       @ 0x0801488A
    movs r2, r5                          @ 0x0801488C
    uxtb r2, r2                          @ 0x0801488E
    muls r2, r1, r2                      @ 0x08014890
    add r2, r4                           @ 0x08014892
    movs r3, r6                          @ 0x08014894
    uxtb r3, r3                          @ 0x08014896
    muls r3, r0, r3                      @ 0x08014898
    add r2, r3                           @ 0x0801489A
    ldrb.w r2, [r2, #0x35]               @ 0x0801489C
    strb r2, [r7, #2]                    @ 0x080148A0
    movs r2, r5                          @ 0x080148A2
    uxtb r2, r2                          @ 0x080148A4
    muls r2, r1, r2                      @ 0x080148A6
    add r2, r4                           @ 0x080148A8
    movs r3, r6                          @ 0x080148AA
    uxtb r3, r3                          @ 0x080148AC
    muls r3, r0, r3                      @ 0x080148AE
    add r2, r3                           @ 0x080148B0
    ldrb.w r2, [r2, #0x36]               @ 0x080148B2
    strb r2, [r7, #3]                    @ 0x080148B6
    movs r2, r5                          @ 0x080148B8
    uxtb r2, r2                          @ 0x080148BA
    mul r1, r1, r2                       @ 0x080148BC
    add r1, r4                           @ 0x080148C0
    movs r2, r6                          @ 0x080148C2
    uxtb r2, r2                          @ 0x080148C4
    mul r0, r0, r2                       @ 0x080148C6
    add r0, r1                           @ 0x080148CA
    ldrb.w r0, [r0, #0x37]               @ 0x080148CC
    strb r0, [r7, #4]                    @ 0x080148D0
    .inst.n 0x1C76              @ adds r6, r6, #1                  ; 0x080148D2
.L_080148d4:
    movs r0, r6                          @ 0x080148D4
    uxtb r0, r0                          @ 0x080148D6
    cmp r0, #4                           @ 0x080148D8
    blt.n .L_0801485a                    @ 0x080148DA
    .inst.n 0x1C6D              @ adds r5, r5, #1                  ; 0x080148DC
.L_080148de:
    movs r0, r5                          @ 0x080148DE
    uxtb r0, r0                          @ 0x080148E0
    cmp r0, #2                           @ 0x080148E2
    bge.n .L_080148ea                    @ 0x080148E4
    movs r6, #0                          @ 0x080148E6
    b.n .L_080148d4                      @ 0x080148E8
.L_080148ea:
    adds r4, #0xcf                       @ 0x080148EA
    movs r5, #0                          @ 0x080148EC
    b.n .L_0801496e                      @ 0x080148EE
.L_080148f0:
    ldr.w r7, .L_lit_08015608            @ 0x080148F0 | SRAM: Knobs Bank A/B + Live SAM FX values & soft-takeover states (64 B) (0x20003C28)
    movs r0, r5                          @ 0x080148F4
    uxtb r0, r0                          @ 0x080148F6
    lsls r0, r0, #4                      @ 0x080148F8
    add r0, r7                           @ 0x080148FA
    movs r1, r6                          @ 0x080148FC
    uxtb r1, r1                          @ 0x080148FE
    movs r2, #0                          @ 0x08014900
    strb.w r2, [r0, r1, lsl #2]          @ 0x08014902
    movs r0, r5                          @ 0x08014906
    uxtb r0, r0                          @ 0x08014908
    lsls r0, r0, #4                      @ 0x0801490A
    add r0, r7                           @ 0x0801490C
    movs r1, r6                          @ 0x0801490E
    uxtb r1, r1                          @ 0x08014910
    add.w r8, r0, r1, lsl #2             @ 0x08014912
    ldr.w r0, .L_lit_08015080            @ 0x08014916 | .rodata -> ro_knob_adc_lut (0x0801BA1C)
    movs r1, r6                          @ 0x0801491A
    uxtb r1, r1                          @ 0x0801491C
    ldrb r0, [r0, r1]                    @ 0x0801491E
    bl adc_get_channel                   @ 0x08014920 | Return filtered 12-bit ADC value for logical channel 0.
    uxth r0, r0                          @ 0x08014924
    lsrs r0, r0, #5                      @ 0x08014926
    strh.w r0, [r8, #2]                  @ 0x08014928
    movs r0, r5                          @ 0x0801492C
    uxtb r0, r0                          @ 0x0801492E
    lsls r0, r0, #4                      @ 0x08014930
    add r0, r7                           @ 0x08014932
    movs r1, r6                          @ 0x08014934
    uxtb r1, r1                          @ 0x08014936
    add.w r0, r0, r1, lsl #2             @ 0x08014938
    movs r1, #0                          @ 0x0801493C
    strb.w r1, [r0, #0x20]               @ 0x0801493E
    movs r0, r5                          @ 0x08014942
    uxtb r0, r0                          @ 0x08014944
    lsls r0, r0, #4                      @ 0x08014946
    add r0, r7                           @ 0x08014948
    movs r1, r6                          @ 0x0801494A
    uxtb r1, r1                          @ 0x0801494C
    add.w r0, r0, r1, lsl #2             @ 0x0801494E
    movs r1, r5                          @ 0x08014952
    uxtb r1, r1                          @ 0x08014954
    add.w r1, r4, r1, lsl #2             @ 0x08014956
    movs r2, r6                          @ 0x0801495A
    uxtb r2, r2                          @ 0x0801495C
    ldrb r1, [r1, r2]                    @ 0x0801495E
    strh r1, [r0, #0x22]                 @ 0x08014960
    .inst.n 0x1C76              @ adds r6, r6, #1                  ; 0x08014962
.L_08014964:
    movs r0, r6                          @ 0x08014964
    uxtb r0, r0                          @ 0x08014966
    cmp r0, #4                           @ 0x08014968
    blt.n .L_080148f0                    @ 0x0801496A
    .inst.n 0x1C6D              @ adds r5, r5, #1                  ; 0x0801496C
.L_0801496e:
    movs r0, r5                          @ 0x0801496E
    uxtb r0, r0                          @ 0x08014970
    cmp r0, #2                           @ 0x08014972
    bge.n .L_0801497a                    @ 0x08014974
    movs r6, #0                          @ 0x08014976
    b.n .L_08014964                      @ 0x08014978
.L_0801497a:
    bl fn_08014f7c                       @ 0x0801497A
    ldr.w r4, .L_lit_08015608            @ 0x0801497E | SRAM: Knobs Bank A/B + Live SAM FX values & soft-takeover states (64 B) (0x20003C28)
    ldrh r2, [r4, #0x22]                 @ 0x08014982
    uxtb r2, r2                          @ 0x08014984
    movs r1, #0x4a                       @ 0x08014986
    movs r0, #0                          @ 0x08014988
    bl sam_send_cc                       @ 0x0801498A | Emit 3-byte CC/RPN/NRPN message to SAM2635 USART1
    ldrh r2, [r4, #0x26]                 @ 0x0801498E
    uxtb r2, r2                          @ 0x08014990
    movs r1, #0x47                       @ 0x08014992
    movs r0, #0                          @ 0x08014994
    bl sam_send_cc                       @ 0x08014996 | Emit 3-byte CC/RPN/NRPN message to SAM2635 USART1
    ldrh r2, [r4, #0x2a]                 @ 0x0801499A
    uxtb r2, r2                          @ 0x0801499C
    movs r1, #0x5b                       @ 0x0801499E
    movs r0, #0                          @ 0x080149A0
    bl sam_send_cc                       @ 0x080149A2 | Emit 3-byte CC/RPN/NRPN message to SAM2635 USART1
    ldrh r2, [r4, #0x2e]                 @ 0x080149A6
    uxtb r2, r2                          @ 0x080149A8
    movs r1, #0x5d                       @ 0x080149AA
    movs r0, #0                          @ 0x080149AC
    bl sam_send_cc                       @ 0x080149AE | Emit 3-byte CC/RPN/NRPN message to SAM2635 USART1
    ldrh r2, [r4, #0x32]                 @ 0x080149B2
    uxtb r2, r2                          @ 0x080149B4
    movs r1, #0x49                       @ 0x080149B6
    movs r0, #0                          @ 0x080149B8
    bl sam_send_cc                       @ 0x080149BA | Emit 3-byte CC/RPN/NRPN message to SAM2635 USART1
    ldrh r2, [r4, #0x36]                 @ 0x080149BE
    uxtb r2, r2                          @ 0x080149C0
    movs r1, #0x48                       @ 0x080149C2
    movs r0, #0                          @ 0x080149C4
    bl sam_send_cc                       @ 0x080149C6 | Emit 3-byte CC/RPN/NRPN message to SAM2635 USART1
    movs r2, #0x37                       @ 0x080149CA
    movs r1, #0x63                       @ 0x080149CC
    movs r0, #0                          @ 0x080149CE
    bl sam_send_cc                       @ 0x080149D0 | Emit 3-byte CC/RPN/NRPN message to SAM2635 USART1
    movs r2, #0                          @ 0x080149D4
    movs r1, #0x62                       @ 0x080149D6
    movs r0, #0                          @ 0x080149D8
    bl sam_send_cc                       @ 0x080149DA | Emit 3-byte CC/RPN/NRPN message to SAM2635 USART1
    ldrh r2, [r4, #0x3a]                 @ 0x080149DE
    uxtb r2, r2                          @ 0x080149E0
    movs r1, #6                          @ 0x080149E2
    movs r0, #0                          @ 0x080149E4
    bl sam_send_cc                       @ 0x080149E6 | Emit 3-byte CC/RPN/NRPN message to SAM2635 USART1
    movs r2, #0x37                       @ 0x080149EA
    movs r1, #0x63                       @ 0x080149EC
    movs r0, #0                          @ 0x080149EE
    bl sam_send_cc                       @ 0x080149F0 | Emit 3-byte CC/RPN/NRPN message to SAM2635 USART1
    movs r2, #3                          @ 0x080149F4
    movs r1, #0x62                       @ 0x080149F6
    movs r0, #0                          @ 0x080149F8
    bl sam_send_cc                       @ 0x080149FA | Emit 3-byte CC/RPN/NRPN message to SAM2635 USART1
    ldrh r2, [r4, #0x3e]                 @ 0x080149FE
    uxtb r2, r2                          @ 0x08014A00
    movs r1, #6                          @ 0x08014A02
    movs r0, #0                          @ 0x08014A04
    bl sam_send_cc                       @ 0x08014A06 | Emit 3-byte CC/RPN/NRPN message to SAM2635 USART1
    pop.w {r4, r5, r6, r7, r8, pc}       @ 0x08014A0A

@ ---- knobs_poll_service (stock 0x08014A0E) ----
@ Scan K1..K4 w/ soft-takeover: Bank A (CC 74/71/91/93) & Bank B (CC 73/72/NRPN 3700/3703)
.global knobs_poll_service
.thumb_func
knobs_poll_service:
    push.w {r1, r2, r3, r4, r5, r6, r7, r8, sb, sl, fp, lr} @ 0x08014A0E
    bl encoder_poll_service              @ 0x08014A12 | Decode PA3/PA4 Gray code encoder -> step Voice/Kit or B
    bl volume_pot_poll                   @ 0x08014A16 | Scan Master Volume pot (ADC ch11) -> sam_set_master_vol
    ldr.w r0, .L_lit_0801560c            @ 0x08014A1A | SRAM: Arp note gate ON/OFF flag (0x20003FD9)
    ldrb r0, [r0]                        @ 0x08014A1E
    cmp r0, #1                           @ 0x08014A20
    beq.w .L_08014ec8                    @ 0x08014A22
    movs r0, #0                          @ 0x08014A26
    bl joystick_poll_service             @ 0x08014A28 | Scan X/Y joystick (ADC ch12/ch14, ±0x12C deadzone -> Pi
    ldr.w r4, .L_lit_08015068            @ 0x08014A2C | SRAM: Current Knob scanning index (0..3) (0x20003FE2)
    ldr.w r0, .L_lit_08015080            @ 0x08014A30 | .rodata -> ro_knob_adc_lut (0x0801BA1C)
    ldrb r1, [r4]                        @ 0x08014A34
    ldrb r0, [r0, r1]                    @ 0x08014A36
    bl adc_get_channel                   @ 0x08014A38 | Return filtered 12-bit ADC value for logical channel 0.
    movs r5, r0                          @ 0x08014A3C
    uxth r5, r5                          @ 0x08014A3E
    lsrs r5, r5, #5                      @ 0x08014A40
    ldr.w r0, .L_lit_08015610            @ 0x08014A42 | SRAM: Knob polling timestamp / last mux step (0x20003E28)
    movs r1, r5                          @ 0x08014A46
    ldrb r2, [r4]                        @ 0x08014A48
    ldrh.w r2, [r0, r2, lsl #1]          @ 0x08014A4A
    uxth r1, r1                          @ 0x08014A4E
    cmp r1, r2                           @ 0x08014A50
    beq.n .L_08014a5c                    @ 0x08014A52
    ldrb r1, [r4]                        @ 0x08014A54
    strh.w r5, [r0, r1, lsl #1]          @ 0x08014A56
    b.n .L_08014eb8                      @ 0x08014A5A
.L_08014a5c:
    movs.w ip, #6                        @ 0x08014A5C
    ldr.w r6, .L_lit_08015078            @ 0x08014A60 | SRAM: Active MIDI channel for Pads in Controller mode (default 9 = Ch 10) (0x20003FE4)
    ldr.w lr, .L_lit_0801507c            @ 0x08014A64 | SRAM: Preset SysEx write / knob refresh staging struct (0x20003CE8)
    ldrb r1, [r6]                        @ 0x08014A68
    movs r0, #0x18                       @ 0x08014A6A
    muls r1, r0, r1                      @ 0x08014A6C
    add.w r0, lr, r1                     @ 0x08014A6E
    ldrb r1, [r4]                        @ 0x08014A72
    mul r1, ip, r1                       @ 0x08014A74
    add.w r7, r0, r1                     @ 0x08014A78
    movs r0, r5                          @ 0x08014A7C
    ldrh r1, [r7]                        @ 0x08014A7E
    uxth r0, r0                          @ 0x08014A80
    cmp r0, r1                           @ 0x08014A82
    beq.w .L_08014eb8                    @ 0x08014A84
    ldr.w r8, .L_lit_08015614            @ 0x08014A88 | SRAM: Knob ADC settle / 2 ms cooldown timestamp (0x20003EB0)
    ldrd r2, r3, [r8]                    @ 0x08014A8C
    ldr.w sb, .L_lit_0801506c            @ 0x08014A90 | SRAM: Monotonic 50 kHz (20 us) tick counter incremented in SysTick_Handler (0x20003F20)
    ldrd r0, r1, [sb]                    @ 0x08014A94
    mov sl, r0                           @ 0x08014A98
    mov fp, r1                           @ 0x08014A9A
    movs r0, r2                          @ 0x08014A9C
    movs r1, r3                          @ 0x08014A9E
    mov r2, sl                           @ 0x08014AA0
    mov r3, fp                           @ 0x08014AA2
    subs r0, r2, r0                      @ 0x08014AA4
    sbcs.w r1, r3, r1                    @ 0x08014AA6
    cmp r1, #0                           @ 0x08014AAA
    blo.w .L_08014eb8                    @ 0x08014AAC
    bhi.n .L_08014ab8                    @ 0x08014AB0
    cmp r0, #0x64                        @ 0x08014AB2
    blo.w .L_08014eb8                    @ 0x08014AB4
.L_08014ab8:
    ldrd r0, r1, [sb]                    @ 0x08014AB8
    strd r0, r1, [r8]                    @ 0x08014ABC
    ldrb r0, [r4]                        @ 0x08014AC0
    mul r0, ip, r0                       @ 0x08014AC2
    strh.w r5, [lr, r0]                  @ 0x08014AC6
    ldrb r0, [r4]                        @ 0x08014ACA
    mul ip, ip, r0                       @ 0x08014ACC
    add.w r0, lr, ip                     @ 0x08014AD0
    strh r5, [r0, #0x18]                 @ 0x08014AD4
    ldr.w r0, .L_lit_08015618            @ 0x08014AD6 | SRAM: 1 to enable SysTick MatrixScan + LedPwm (0x20003FEC)
    ldrb r0, [r0]                        @ 0x08014ADA
    cmp r0, #0                           @ 0x08014ADC
    beq.w .L_08014ec8                    @ 0x08014ADE
    ldr.w r0, .L_lit_0801561c            @ 0x08014AE2 | SRAM: 1 when Internal Sounds speaker/SAM2635 output is ON (0x20004003)
    ldr.w r1, .L_lit_08015608            @ 0x08014AE6 | SRAM: Knobs Bank A/B + Live SAM FX values & soft-takeover states (64 B) (0x20003C28)
    ldrb r2, [r0]                        @ 0x08014AEA
    lsls r2, r2, #5                      @ 0x08014AEC
    add r1, r2                           @ 0x08014AEE
    ldrb r2, [r6]                        @ 0x08014AF0
    lsls r2, r2, #4                      @ 0x08014AF2
    add r1, r2                           @ 0x08014AF4
    ldrb r2, [r4]                        @ 0x08014AF6
    add.w r8, r1, r2, lsl #2             @ 0x08014AF8
    mov r0, r8                           @ v00.31 D-027: redirect DRUMS focus 6-FX takeover pointer
    ldr.w r1, .L_lit_0801561c            @ &RAM_INTERNAL_SOUNDS_ON
    ldrb r1, [r1]                        @ int_on
    ldrb r2, [r6]                        @ bank
    ldrb r3, [r4]                        @ knob
    bl mod_v31_knob_takeover_ptr
    mov r8, r0
    ldr.w r0, .L_lit_0801561c            @ restore r0 = &RAM_INTERNAL_SOUNDS_ON
    ldrb.w r1, [r8]                      @ 0x08014AFC
    cmp r1, #1                           @ 0x08014B00
    bne.w .L_08014c94                    @ 0x08014B02
    ldrb r0, [r0]                        @ 0x08014B06
    cmp r0, #0                           @ 0x08014B08
    beq.n .L_08014c1c                    @ v00.31 (F5): skip Controller-mode knob OLED popup, keep soft-takeover pickup
.L_08014b5e:
    ldrb r0, [r6]                        @ 0x08014B5E
    cmp r0, #0                           @ 0x08014B60
    bne.n .L_08014bbe                    @ 0x08014B62
    ldrb r0, [r4]                        @ 0x08014B64
    cmp r0, #0                           @ 0x08014B66
    beq.n .L_08014b76                    @ 0x08014B68
    cmp r0, #2                           @ 0x08014B6A
    beq.n .L_08014b9a                    @ 0x08014B6C
    blo.n .L_08014b88                    @ 0x08014B6E
    cmp r0, #3                           @ 0x08014B70
    beq.n .L_08014bac                    @ 0x08014B72
    b.n .L_08014c1c                      @ 0x08014B74
.L_08014b76:
    movs r2, #1                          @ 0x08014B76
    ldrh.w r1, [r8, #2]                  @ 0x08014B78
    uxtb r1, r1                          @ 0x08014B7C
    ldr.w r0, .L_lit_08015620            @ 0x08014B7E | .rodata -> ro_str_filter_0801b9fc (0x0801B9FC)
    bl fn_08010d7c                       @ 0x08014B82
    b.n .L_08014c1c                      @ 0x08014B86
.L_08014b88:
    movs r2, #1                          @ 0x08014B88
    ldrh.w r1, [r8, #2]                  @ 0x08014B8A
    uxtb r1, r1                          @ 0x08014B8E
    ldr.w r0, .L_lit_080157d0            @ 0x08014B90 | .rodata -> ro_str_resonance_0801b62c (0x0801B62C)
    bl fn_08010d7c                       @ 0x08014B94
    b.n .L_08014c1c                      @ 0x08014B98
.L_08014b9a:
    movs r2, #1                          @ 0x08014B9A
    ldrh.w r1, [r8, #2]                  @ 0x08014B9C
    uxtb r1, r1                          @ 0x08014BA0
    ldr.w r0, .L_lit_080157d4            @ 0x08014BA2 | .rodata -> ro_str_reverb_amt_0801b638 (0x0801B638)
    bl fn_08010d7c                       @ 0x08014BA6
    b.n .L_08014c1c                      @ 0x08014BAA
.L_08014bac:
    movs r2, #1                          @ 0x08014BAC
    ldrh.w r1, [r8, #2]                  @ 0x08014BAE
    uxtb r1, r1                          @ 0x08014BB2
    ldr.w r0, .L_lit_080157d8            @ 0x08014BB4 | .rodata -> ro_str_chorus_amt_0801b644 (0x0801B644)
    bl fn_08010d7c                       @ 0x08014BB8
    b.n .L_08014c1c                      @ 0x08014BBC
.L_08014bbe:
    ldrb r0, [r6]                        @ 0x08014BBE
    cmp r0, #1                           @ 0x08014BC0
    bne.n .L_08014c1c                    @ 0x08014BC2
    ldrb r0, [r4]                        @ 0x08014BC4
    cmp r0, #0                           @ 0x08014BC6
    beq.n .L_08014bd6                    @ 0x08014BC8
    cmp r0, #2                           @ 0x08014BCA
    beq.n .L_08014bfa                    @ 0x08014BCC
    blo.n .L_08014be8                    @ 0x08014BCE
    cmp r0, #3                           @ 0x08014BD0
    beq.n .L_08014c0c                    @ 0x08014BD2
    b.n .L_08014c1c                      @ 0x08014BD4
.L_08014bd6:
    movs r2, #1                          @ 0x08014BD6
    ldrh.w r1, [r8, #2]                  @ 0x08014BD8
    uxtb r1, r1                          @ 0x08014BDC
    ldr.w r0, .L_lit_08015814            @ 0x08014BDE | .rodata -> ro_str_attack_time_0801b650 (0x0801B650)
    bl fn_08010d7c                       @ 0x08014BE2
    b.n .L_08014c1c                      @ 0x08014BE6
.L_08014be8:
    movs r2, #1                          @ 0x08014BE8
    ldrh.w r1, [r8, #2]                  @ 0x08014BEA
    uxtb r1, r1                          @ 0x08014BEE
    ldr.w r0, .L_lit_08015818            @ 0x08014BF0 | .rodata -> ro_str_release_time_0801b29c (0x0801B29C)
    bl fn_08010d7c                       @ 0x08014BF4
    b.n .L_08014c1c                      @ 0x08014BF8
.L_08014bfa:
    movs r2, #1                          @ 0x08014BFA
    ldrh.w r1, [r8, #2]                  @ 0x08014BFC
    uxtb r1, r1                          @ 0x08014C00
    ldr.w r0, .L_lit_0801581c            @ 0x08014C02 | .rodata -> ro_str_eq_low_0801ba04 (0x0801BA04)
    bl fn_08010d7c                       @ 0x08014C06
    b.n .L_08014c1c                      @ 0x08014C0A
.L_08014c0c:
    movs r2, #1                          @ 0x08014C0C
    ldrh.w r1, [r8, #2]                  @ 0x08014C0E
    uxtb r1, r1                          @ 0x08014C12
    ldr.w r0, .L_lit_08015820            @ 0x08014C14 | .rodata -> ro_str_eq_high_0801ba0c (0x0801BA0C)
    bl fn_08010d7c                       @ 0x08014C18
.L_08014c1c:
    ldrb.w r0, [r8, #1]                  @ 0x08014C1C
    cmp r0, #0                           @ 0x08014C20
    bne.n .L_08014c5c                    @ 0x08014C22
    ldr.w r6, .L_lit_08015824            @ 0x08014C24 | .rodata -> ro_oled_font_12x16_desc (0x0801B9EC)
    movs r0, #0                          @ 0x08014C28
    str r0, [sp]                         @ 0x08014C2A
    movs r3, r6                          @ 0x08014C2C
    adr.n r2, .L_adr_08014ecc            @ 0x08014C2E
    movs r1, #0x10                       @ 0x08014C30
    movs r0, #0x64                       @ 0x08014C32
    bl v31_knobs_oled_draw_string        @ v00.31: guard soft-takeover arrow draw over Looper OLED
    ldrh.w r0, [r8, #2]                  @ 0x08014C38
    uxth r5, r5                          @ 0x08014C3C
    cmp r5, r0                           @ 0x08014C3E
    blo.w .L_08014eb8                    @ 0x08014C40
    movs r0, #0                          @ 0x08014C44
    str r0, [sp]                         @ 0x08014C46
    movs r3, r6                          @ 0x08014C48
    adr.n r2, .L_adr_08014f74            @ 0x08014C4A
    movs r1, #0x10                       @ 0x08014C4C
    movs r0, #0x64                       @ 0x08014C4E
    bl v31_knobs_oled_draw_string        @ v00.31: guard soft-takeover clear draw over Looper OLED
    movs r0, #0                          @ 0x08014C54
    strb.w r0, [r8]                      @ 0x08014C56
    b.n .L_08014eb8                      @ 0x08014C5A
.L_08014c5c:
    ldr.w r6, .L_lit_08015824            @ 0x08014C5C | .rodata -> ro_oled_font_12x16_desc (0x0801B9EC)
    movs r0, #0                          @ 0x08014C60
    str r0, [sp]                         @ 0x08014C62
    movs r3, r6                          @ 0x08014C64
    adr.n r2, .L_adr_08014f78            @ 0x08014C66
    movs r1, #0x10                       @ 0x08014C68
    movs r0, #0x64                       @ 0x08014C6A
    bl v31_knobs_oled_draw_string        @ v00.31: guard soft-takeover arrow draw over Looper OLED
    ldrh.w r0, [r8, #2]                  @ 0x08014C70
    uxth r5, r5                          @ 0x08014C74
    cmp r0, r5                           @ 0x08014C76
    blo.w .L_08014eb8                    @ 0x08014C78
    movs r0, #0                          @ 0x08014C7C
    str r0, [sp]                         @ 0x08014C7E
    movs r3, r6                          @ 0x08014C80
    adr.n r2, .L_adr_08014f74            @ 0x08014C82
    movs r1, #0x10                       @ 0x08014C84
    movs r0, #0x64                       @ 0x08014C86
    bl v31_knobs_oled_draw_string        @ v00.31: guard soft-takeover clear draw over Looper OLED
    movs r0, #0                          @ 0x08014C8C
    strb.w r0, [r8]                      @ 0x08014C8E
    b.n .L_08014eb8                      @ 0x08014C92
.L_08014c94:
    strh.w r5, [r8, #2]                  @ 0x08014C94
    ldrb r0, [r0]                        @ 0x08014C98
    cmp r0, #0                           @ 0x08014C9A
    bne.n .L_08014d00                    @ 0x08014C9C
    uxth r5, r5                          @ 0x08014C9E
    ldrb r1, [r7, #4]                    @ 0x08014CA0
    ldrb r0, [r7, #3]                    @ 0x08014CA2
    subs r1, r1, r0                      @ 0x08014CA4
    muls r5, r1, r5                      @ 0x08014CA6
    movs r0, #0x7f                       @ 0x08014CA8
    sdiv r5, r5, r0                      @ 0x08014CAA
    ldrb r0, [r7, #3]                    @ 0x08014CAE
    adds r5, r0, r5                      @ 0x08014CB0
    ldr.w r8, .L_lit_08015074            @ 0x08014CB2 | SRAM: Active MIDI channel for Keybed + Knobs in Controller mode (0..15) (0x20003FE3)
    movs r2, r5                          @ 0x08014CB6
    uxtb r2, r2                          @ 0x08014CB8
    ldrb r1, [r7, #2]                    @ 0x08014CBA
    ldrb.w r0, [r8]                      @ 0x08014CBC
    bl usb_midi_send_cc                  @ 0x08014CC0 | Emit USB-MIDI Control Change (CIN 0x0B)
    @ v00.31 (F5): removed Controller-mode knob CC OLED popup (fn_0800ffbc)
    b.n .L_08014eb8                      @ 0x08014CFE
.L_08014d00:
    ldrb r0, [r6]                        @ 0x08014D00
    cmp r0, #0                           @ 0x08014D02
    bne.n .L_08014db8                    @ 0x08014D04
    ldrb r0, [r4]                        @ 0x08014D06
    cmp r0, #0                           @ 0x08014D08
    beq.n .L_08014d18                    @ 0x08014D0A
    cmp r0, #2                           @ 0x08014D0C
    beq.n .L_08014d68                    @ 0x08014D0E
    blo.n .L_08014d40                    @ 0x08014D10
    cmp r0, #3                           @ 0x08014D12
    beq.n .L_08014d90                    @ 0x08014D14
    b.n .L_08014eb8                      @ 0x08014D16
.L_08014d18:
    movs r1, r5                          @ v00.31 D-027: focus-aware Ch 1 / Ch 10 CC 74 (Filter)
    uxtb r1, r1
    movs r0, #0x4a
    bl mod_v31_knob_send_fx_cc
    movs r2, #0                          @ 0x08014D30
    movs r1, r5                          @ 0x08014D32
    uxtb r1, r1                          @ 0x08014D34
    ldr.w r0, .L_lit_08015620            @ 0x08014D36 | .rodata -> ro_str_filter_0801b9fc (0x0801B9FC)
    bl fn_08010d7c                       @ 0x08014D3A
    b.n .L_08014eb8                      @ 0x08014D3E
.L_08014d40:
    movs r1, r5                          @ v00.31 D-027: focus-aware Ch 1 / Ch 10 CC 71 (Resonance)
    uxtb r1, r1
    movs r0, #0x47
    bl mod_v31_knob_send_fx_cc
    movs r2, #0                          @ 0x08014D58
    movs r1, r5                          @ 0x08014D5A
    uxtb r1, r1                          @ 0x08014D5C
    ldr.w r0, .L_lit_080157d0            @ 0x08014D5E | .rodata -> ro_str_resonance_0801b62c (0x0801B62C)
    bl fn_08010d7c                       @ 0x08014D62
    b.n .L_08014eb8                      @ 0x08014D66
.L_08014d68:
    movs r1, r5                          @ v00.31 D-027: focus-aware Ch 1 / Ch 10 CC 91 (Reverb Amt)
    uxtb r1, r1
    movs r0, #0x5b
    bl mod_v31_knob_send_fx_cc
    movs r2, #0                          @ 0x08014D80
    movs r1, r5                          @ 0x08014D82
    uxtb r1, r1                          @ 0x08014D84
    ldr.w r0, .L_lit_080157d4            @ 0x08014D86 | .rodata -> ro_str_reverb_amt_0801b638 (0x0801B638)
    bl fn_08010d7c                       @ 0x08014D8A
    b.n .L_08014eb8                      @ 0x08014D8E
.L_08014d90:
    movs r1, r5                          @ v00.31 D-027: focus-aware Ch 1 / Ch 10 CC 93 (Chorus Amt)
    uxtb r1, r1
    movs r0, #0x5d
    bl mod_v31_knob_send_fx_cc
    movs r2, #0                          @ 0x08014DA8
    movs r1, r5                          @ 0x08014DAA
    uxtb r1, r1                          @ 0x08014DAC
    ldr.w r0, .L_lit_080157d8            @ 0x08014DAE | .rodata -> ro_str_chorus_amt_0801b644 (0x0801B644)
    bl fn_08010d7c                       @ 0x08014DB2
    b.n .L_08014eb8                      @ 0x08014DB6
.L_08014db8:
    ldrb r0, [r4]                        @ 0x08014DB8
    cmp r0, #0                           @ 0x08014DBA
    beq.n .L_08014dca                    @ 0x08014DBC
    cmp r0, #2                           @ 0x08014DBE
    beq.n .L_08014e1a                    @ 0x08014DC0
    blo.n .L_08014df2                    @ 0x08014DC2
    cmp r0, #3                           @ 0x08014DC4
    beq.n .L_08014e6a                    @ 0x08014DC6
    b.n .L_08014eb8                      @ 0x08014DC8
.L_08014dca:
    movs r1, r5                          @ v00.31 D-027: focus-aware Ch 1 / Ch 10 CC 73 (Attack)
    uxtb r1, r1
    movs r0, #0x49
    bl mod_v31_knob_send_fx_cc
    movs r2, #0                          @ 0x08014DE2
    movs r1, r5                          @ 0x08014DE4
    uxtb r1, r1                          @ 0x08014DE6
    ldr.w r0, .L_lit_08015814            @ 0x08014DE8 | .rodata -> ro_str_attack_time_0801b650 (0x0801B650)
    bl fn_08010d7c                       @ 0x08014DEC
    b.n .L_08014eb8                      @ 0x08014DF0
.L_08014df2:
    movs r1, r5                          @ v00.31 D-027: focus-aware Ch 1 / Ch 10 CC 72 (Release)
    uxtb r1, r1
    movs r0, #0x48
    bl mod_v31_knob_send_fx_cc
    movs r2, #0                          @ 0x08014E0A
    movs r1, r5                          @ 0x08014E0C
    uxtb r1, r1                          @ 0x08014E0E
    ldr.w r0, .L_lit_08015818            @ 0x08014E10 | .rodata -> ro_str_release_time_0801b29c (0x0801B29C)
    bl fn_08010d7c                       @ 0x08014E14
    b.n .L_08014eb8                      @ 0x08014E18
.L_08014e1a:
    movs r2, #0x37                       @ 0x08014E1A
    movs r1, #0x63                       @ 0x08014E1C
    movs r0, #0                          @ 0x08014E1E
    bl sam_send_cc                       @ 0x08014E20 | Emit 3-byte CC/RPN/NRPN message to SAM2635 USART1
    movs r2, #0                          @ 0x08014E24
    movs r1, #0x62                       @ 0x08014E26
    movs r0, #0                          @ 0x08014E28
    bl sam_send_cc                       @ 0x08014E2A | Emit 3-byte CC/RPN/NRPN message to SAM2635 USART1
    movs r2, r5                          @ 0x08014E2E
    uxtb r2, r2                          @ 0x08014E30
    movs r1, #6                          @ 0x08014E32
    movs r0, #0                          @ 0x08014E34
    bl sam_send_cc                       @ 0x08014E36 | Emit 3-byte CC/RPN/NRPN message to SAM2635 USART1
    movs r2, #0x37                       @ 0x08014E3A
    movs r1, #0x63                       @ 0x08014E3C
    movs r0, #0                          @ 0x08014E3E
    bl usb_midi_send_cc                  @ 0x08014E40 | Emit USB-MIDI Control Change (CIN 0x0B)
    movs r2, #0                          @ 0x08014E44
    movs r1, #0x62                       @ 0x08014E46
    movs r0, #0                          @ 0x08014E48
    bl usb_midi_send_cc                  @ 0x08014E4A | Emit USB-MIDI Control Change (CIN 0x0B)
    movs r2, r5                          @ 0x08014E4E
    uxtb r2, r2                          @ 0x08014E50
    movs r1, #6                          @ 0x08014E52
    movs r0, #0                          @ 0x08014E54
    bl usb_midi_send_cc                  @ 0x08014E56 | Emit USB-MIDI Control Change (CIN 0x0B)
    movs r2, #0                          @ 0x08014E5A
    movs r1, r5                          @ 0x08014E5C
    uxtb r1, r1                          @ 0x08014E5E
    ldr.w r0, .L_lit_0801581c            @ 0x08014E60 | .rodata -> ro_str_eq_low_0801ba04 (0x0801BA04)
    bl fn_08010d7c                       @ 0x08014E64
    b.n .L_08014eb8                      @ 0x08014E68
.L_08014e6a:
    movs r2, #0x37                       @ 0x08014E6A
    movs r1, #0x63                       @ 0x08014E6C
    movs r0, #0                          @ 0x08014E6E
    bl sam_send_cc                       @ 0x08014E70 | Emit 3-byte CC/RPN/NRPN message to SAM2635 USART1
    movs r2, #3                          @ 0x08014E74
    movs r1, #0x62                       @ 0x08014E76
    movs r0, #0                          @ 0x08014E78
    bl sam_send_cc                       @ 0x08014E7A | Emit 3-byte CC/RPN/NRPN message to SAM2635 USART1
    movs r2, r5                          @ 0x08014E7E
    uxtb r2, r2                          @ 0x08014E80
    movs r1, #6                          @ 0x08014E82
    movs r0, #0                          @ 0x08014E84
    bl sam_send_cc                       @ 0x08014E86 | Emit 3-byte CC/RPN/NRPN message to SAM2635 USART1
    movs r2, #0x37                       @ 0x08014E8A
    movs r1, #0x63                       @ 0x08014E8C
    movs r0, #0                          @ 0x08014E8E
    bl usb_midi_send_cc                  @ 0x08014E90 | Emit USB-MIDI Control Change (CIN 0x0B)
    movs r2, #3                          @ 0x08014E94
    movs r1, #0x62                       @ 0x08014E96
    movs r0, #0                          @ 0x08014E98
    bl usb_midi_send_cc                  @ 0x08014E9A | Emit USB-MIDI Control Change (CIN 0x0B)
    movs r2, r5                          @ 0x08014E9E
    uxtb r2, r2                          @ 0x08014EA0
    movs r1, #6                          @ 0x08014EA2
    movs r0, #0                          @ 0x08014EA4
    bl usb_midi_send_cc                  @ 0x08014EA6 | Emit USB-MIDI Control Change (CIN 0x0B)
    movs r2, #0                          @ 0x08014EAA
    movs r1, r5                          @ 0x08014EAC
    uxtb r1, r1                          @ 0x08014EAE
    ldr.w r0, .L_lit_08015820            @ 0x08014EB0 | .rodata -> ro_str_eq_high_0801ba0c (0x0801BA0C)
    bl fn_08010d7c                       @ 0x08014EB4
.L_08014eb8:
    ldrb r0, [r4]                        @ 0x08014EB8
    .inst.n 0x1C40              @ adds r0, r0, #1                  ; 0x08014EBA
    strb r0, [r4]                        @ 0x08014EBC
    ldrb r0, [r4]                        @ 0x08014EBE
    cmp r0, #4                           @ 0x08014EC0
    blt.n .L_08014ec8                    @ 0x08014EC2
    movs r0, #0                          @ 0x08014EC4
    strb r0, [r4]                        @ 0x08014EC6
.L_08014ec8:
    pop.w {r0, r1, r2, r4, r5, r6, r7, r8, sb, sl, fp, pc} @ 0x08014EC8
@ --- Inline inline_str: ADR ASCII literal "->" (knob soft-takeover turn right) (0x08014ECC..0x08014ECF) ---
    .p2alignw 2, 0x0000         @ align inline data to 4 bytes
.L_adr_08014ecc:
    .byte 0x2D, 0x3E, 0x00, 0x00  @ "->"

@ [v31-audit] fn_08014ed0: knob_bank_toggle (172 B): toggles Knob Bank A/B, updates LEDs, refreshes takeover snapshot.
.global fn_08014ed0
.thumb_func
fn_08014ed0:
    push {r3, r4, r5, r6, r7, lr}        @ 0x08014ED0
    ldr.n r4, .L_lit_08015078            @ 0x08014ED2 | SRAM: Active MIDI channel for Pads in Controller mode (default 9 = Ch 10) (0x20003FE4)
    ldrb r0, [r4]                        @ 0x08014ED4
    cmp r0, #0                           @ 0x08014ED6
    bne.n .L_08014ef0                    @ 0x08014ED8
    movs r0, #1                          @ 0x08014EDA
    strb r0, [r4]                        @ 0x08014EDC
    movs r1, #0                          @ 0x08014EDE
    movs r0, #6                          @ 0x08014EE0
    bl led_set_brightness                @ 0x08014EE2 | Set LED brightness 0..32 (clamps backlit panel LEDs 2..
    movs r1, #0x20                       @ 0x08014EE6
    movs r0, #7                          @ 0x08014EE8
    bl led_set_brightness                @ 0x08014EEA | Set LED brightness 0..32 (clamps backlit panel LEDs 2..
    b.n .L_08014f04                      @ 0x08014EEE
.L_08014ef0:
    movs r0, #0                          @ 0x08014EF0
    strb r0, [r4]                        @ 0x08014EF2
    movs r1, #0x20                       @ 0x08014EF4
    movs r0, #6                          @ 0x08014EF6
    bl led_set_brightness                @ 0x08014EF8 | Set LED brightness 0..32 (clamps backlit panel LEDs 2..
    movs r1, #0                          @ 0x08014EFC
    movs r0, #7                          @ 0x08014EFE
    bl led_set_brightness                @ 0x08014F00 | Set LED brightness 0..32 (clamps backlit panel LEDs 2..
.L_08014f04:
    movs r1, #0                          @ 0x08014F04
    b.n .L_08014f68                      @ 0x08014F06
.L_08014f08:
    ldr.n r2, .L_lit_0801507c            @ 0x08014F08 | SRAM: Preset SysEx write / knob refresh staging struct (0x20003CE8)
    ldrb r3, [r4]                        @ 0x08014F0A
    movs r0, #0x18                       @ 0x08014F0C
    muls r3, r0, r3                      @ 0x08014F0E
    add r2, r3                           @ 0x08014F10
    movs r3, r1                          @ 0x08014F12
    uxtb r3, r3                          @ 0x08014F14
    movs r0, #6                          @ 0x08014F16
    muls r3, r0, r3                      @ 0x08014F18
    add.w r0, r2, r3                     @ 0x08014F1A
    movs r2, #0x13                       @ 0x08014F1E
    movs r3, #0x4c                       @ 0x08014F20
    ldr.w r5, .L_lit_08015a1c            @ 0x08014F22 | SRAM: Active 215-byte AD21 preset RAM mirror (+205=voice, +206=drum_kit) (0x20003740)
    ldrb r6, [r4]                        @ 0x08014F26
    muls r6, r3, r6                      @ 0x08014F28
    add r6, r5                           @ 0x08014F2A
    movs r7, r1                          @ 0x08014F2C
    uxtb r7, r7                          @ 0x08014F2E
    muls r7, r2, r7                      @ 0x08014F30
    add r6, r7                           @ 0x08014F32
    ldrb.w r6, [r6, #0x35]               @ 0x08014F34
    strb r6, [r0, #2]                    @ 0x08014F38
    ldrb r6, [r4]                        @ 0x08014F3A
    muls r6, r3, r6                      @ 0x08014F3C
    add r6, r5                           @ 0x08014F3E
    movs r7, r1                          @ 0x08014F40
    uxtb r7, r7                          @ 0x08014F42
    muls r7, r2, r7                      @ 0x08014F44
    add r6, r7                           @ 0x08014F46
    ldrb.w r6, [r6, #0x36]               @ 0x08014F48
    strb r6, [r0, #3]                    @ 0x08014F4C
    ldrb r6, [r4]                        @ 0x08014F4E
    mul r3, r3, r6                       @ 0x08014F50
    add r3, r5                           @ 0x08014F54
    movs r5, r1                          @ 0x08014F56
    uxtb r5, r5                          @ 0x08014F58
    mul r2, r2, r5                       @ 0x08014F5A
    add r2, r3                           @ 0x08014F5E
    ldrb.w r2, [r2, #0x37]               @ 0x08014F60
    strb r2, [r0, #4]                    @ 0x08014F64
    .inst.n 0x1C49              @ adds r1, r1, #1                  ; 0x08014F66
.L_08014f68:
    movs r0, r1                          @ 0x08014F68
    uxtb r0, r0                          @ 0x08014F6A
    cmp r0, #4                           @ 0x08014F6C
    blt.n .L_08014f08                    @ 0x08014F6E
    pop {r0, r4, r5, r6, r7, pc}         @ 0x08014F70
    .p2alignw 2, 0x0000         @ align pool/data to 4 bytes
@ --- Inline inline_str_group2: ADR ASCII literals "  ", "<-" (knob soft-takeover blank / left) (0x08014F74..0x08014F7B) ---
.L_adr_08014f74:
    .byte 0x20, 0x20, 0x00, 0x00  @ "  "
.L_adr_08014f78:
    .byte 0x3C, 0x2D, 0x00, 0x00  @ "<-"

@ [v31-audit] fn_08014f7c: knobs_arm_soft_takeover (268 B): samples 4 knob ADCs, computes pickup direction for Controller & SAM FX banks, calls mod_v31_arm_drum_fx_takeover.
.global fn_08014f7c
.thumb_func
fn_08014f7c:
    push {r4, r5, r6, lr}                @ 0x08014F7C
    movs r4, #0                          @ 0x08014F7E
    b.n .L_08014fe6                      @ 0x08014F80
.L_08014f82:
    ldrb r0, [r3]                        @ 0x08014F82
    lsls r0, r0, #5                      @ 0x08014F84
    add r0, r2                           @ 0x08014F86
    ldrb r1, [r1]                        @ 0x08014F88
    lsls r1, r1, #4                      @ 0x08014F8A
    add r0, r1                           @ 0x08014F8C
    movs r1, r4                          @ 0x08014F8E
    uxtb r1, r1                          @ 0x08014F90
    movs r2, #0                          @ 0x08014F92
    strb.w r2, [r0, r1, lsl #2]          @ 0x08014F94
    b.n .L_08014fe4                      @ 0x08014F98
.L_08014f9a:
    ldrb r5, [r3]                        @ 0x08014F9A
    lsls r5, r5, #5                      @ 0x08014F9C
    add r5, r2                           @ 0x08014F9E
    ldrb r6, [r1]                        @ 0x08014FA0
    lsls r6, r6, #4                      @ 0x08014FA2
    add r5, r6                           @ 0x08014FA4
    movs r6, r4                          @ 0x08014FA6
    uxtb r6, r6                          @ 0x08014FA8
    add.w r5, r5, r6, lsl #2             @ 0x08014FAA
    ldrh r5, [r5, #2]                    @ 0x08014FAE
    uxth r0, r0                          @ 0x08014FB0
    cmp r0, r5                           @ 0x08014FB2
    bhs.n .L_08014f82                    @ 0x08014FB4
    ldrb r0, [r3]                        @ 0x08014FB6
    lsls r0, r0, #5                      @ 0x08014FB8
    add r0, r2                           @ 0x08014FBA
    ldrb r5, [r1]                        @ 0x08014FBC
    lsls r5, r5, #4                      @ 0x08014FBE
    add r0, r5                           @ 0x08014FC0
    movs r5, r4                          @ 0x08014FC2
    uxtb r5, r5                          @ 0x08014FC4
    movs r6, #1                          @ 0x08014FC6
    strb.w r6, [r0, r5, lsl #2]          @ 0x08014FC8
    ldrb r0, [r3]                        @ 0x08014FCC
    lsls r0, r0, #5                      @ 0x08014FCE
    add r0, r2                           @ 0x08014FD0
    ldrb r1, [r1]                        @ 0x08014FD2
    lsls r1, r1, #4                      @ 0x08014FD4
    add r0, r1                           @ 0x08014FD6
    movs r1, r4                          @ 0x08014FD8
    uxtb r1, r1                          @ 0x08014FDA
    add.w r0, r0, r1, lsl #2             @ 0x08014FDC
    movs r1, #0                          @ 0x08014FE0
    strb r1, [r0, #1]                    @ 0x08014FE2
.L_08014fe4:
    .inst.n 0x1C64              @ adds r4, r4, #1                  ; 0x08014FE4
.L_08014fe6:
    movs r0, r4                          @ 0x08014FE6
    uxtb r0, r0                          @ 0x08014FE8
    cmp r0, #4                           @ 0x08014FEA
    bge.n .L_08015056                    @ 0x08014FEC
    ldr.n r0, .L_lit_08015080            @ 0x08014FEE | .rodata -> ro_knob_adc_lut (0x0801BA1C)
    movs r1, r4                          @ 0x08014FF0
    uxtb r1, r1                          @ 0x08014FF2
    ldrb r0, [r0, r1]                    @ 0x08014FF4
    bl adc_get_channel                   @ 0x08014FF6 | Return filtered 12-bit ADC value for logical channel 0.
    uxth r0, r0                          @ 0x08014FFA
    lsrs r0, r0, #5                      @ 0x08014FFC
    ldr.n r1, .L_lit_08015078            @ 0x08014FFE | SRAM: Active MIDI channel for Pads in Controller mode (default 9 = Ch 10) (0x20003FE4)
    ldr.w r3, .L_lit_0801561c            @ 0x08015000 | SRAM: 1 when Internal Sounds speaker/SAM2635 output is ON (0x20004003)
    ldr.w r2, .L_lit_08015608            @ 0x08015004 | SRAM: Knobs Bank A/B + Live SAM FX values & soft-takeover states (64 B) (0x20003C28)
    ldrb r5, [r3]                        @ 0x08015008
    lsls r5, r5, #5                      @ 0x0801500A
    add r5, r2                           @ 0x0801500C
    ldrb r6, [r1]                        @ 0x0801500E
    lsls r6, r6, #4                      @ 0x08015010
    add r5, r6                           @ 0x08015012
    movs r6, r4                          @ 0x08015014
    uxtb r6, r6                          @ 0x08015016
    add.w r5, r5, r6, lsl #2             @ 0x08015018
    ldrh r5, [r5, #2]                    @ 0x0801501C
    movs r6, r0                          @ 0x0801501E
    uxth r6, r6                          @ 0x08015020
    cmp r5, r6                           @ 0x08015022
    bhs.n .L_08014f9a                    @ 0x08015024
    ldrb r0, [r3]                        @ 0x08015026
    lsls r0, r0, #5                      @ 0x08015028
    add r0, r2                           @ 0x0801502A
    ldrb r5, [r1]                        @ 0x0801502C
    lsls r5, r5, #4                      @ 0x0801502E
    add r0, r5                           @ 0x08015030
    movs r5, r4                          @ 0x08015032
    uxtb r5, r5                          @ 0x08015034
    movs r6, #1                          @ 0x08015036
    strb.w r6, [r0, r5, lsl #2]          @ 0x08015038
    ldrb r0, [r3]                        @ 0x0801503C
    lsls r0, r0, #5                      @ 0x0801503E
    add r0, r2                           @ 0x08015040
    ldrb r1, [r1]                        @ 0x08015042
    lsls r1, r1, #4                      @ 0x08015044
    add r0, r1                           @ 0x08015046
    movs r1, r4                          @ 0x08015048
    uxtb r1, r1                          @ 0x0801504A
    add.w r0, r0, r1, lsl #2             @ 0x0801504C
    movs r1, #1                          @ 0x08015050
    strb r1, [r0, #1]                    @ 0x08015052
    b.n .L_08014fe4                      @ 0x08015054
.L_08015056:
    bl mod_v31_arm_drum_fx_takeover      @ v00.31 D-027: arm DRUMS 6-FX soft-takeover alongside Keys
    pop {r4, r5, r6, pc}                 @ 0x08015056
    .p2alignw 2, 0x0000         @ align literal pool to 4 bytes
.L_lit_08015058:
    .word RAM_ENC_SETTLE_CNT        @ SRAM: Encoder quadrature edge stability counter (0x20003FE7)
.L_lit_0801505c:
    .word RAM_ENC_PREV_DIR          @ SRAM: Encoder quadrature previous state (1=CCW, 2=CW) (0x20003FE6)
.L_lit_08015060:
    .word HW_GPIOA_BASE             @ HW/Fixed: GPIOA (PA0..2 ADC muxes, PA3..4 Enc, PA5 Batt, PA6 Sust, PA15 AMP_MUTE) (0x40010800)
.L_lit_08015064:
    .word RAM_ENC_LAST_PINS         @ SRAM: Previous PA3/PA4 quadrature pin sample (0x20003FE5)
.L_lit_08015068:
    .word RAM_KNOB_CUR_IDX          @ SRAM: Current Knob scanning index (0..3) (0x20003FE2)
.L_lit_0801506c:
    .word RAM_TICK_20US             @ SRAM: Monotonic 50 kHz (20 us) tick counter incremented in SysTick_Handler (0x20003F20)
.L_lit_08015070:
    .word RAM_ACTIVE_PRESET         @ SRAM: Active 215-byte AD21 preset RAM mirror (+205=voice, +206=drum_kit) (0x20003740)
.L_lit_08015074:
    .word RAM_LIVE_KEYS_CH          @ SRAM: Active MIDI channel for Keybed + Knobs in Controller mode (0..15) (0x20003FE3)
.L_lit_08015078:
    .word RAM_LIVE_PADS_CH          @ SRAM: Active MIDI channel for Pads in Controller mode (default 9 = Ch 10) (0x20003FE4)
.L_lit_0801507c:
    .word RAM_SYS_TEMP_STATE        @ SRAM: Preset SysEx write / knob refresh staging struct (0x20003CE8)
.L_lit_08015080:
    .word ro_knob_adc_lut           @ .rodata -> ro_knob_adc_lut (0x0801BA1C)

@ ---- joystick_poll_service (stock 0x08015084) ----
@ Scan X/Y joystick (ADC ch12/ch14, ±0x12C deadzone -> Pitch Bend / CC 1 / CC 11)
.global joystick_poll_service
.thumb_func
joystick_poll_service:
    push.w {r0, r1, r2, r3, r4, r5, r6, r7, r8, sb, sl, lr} @ 0x08015084
    movs r4, r0                          @ 0x08015088
    ldr.w r5, .L_lit_08015a20            @ 0x0801508A | SRAM: Joystick polling axis toggle (0x20003FE8)
    ldrb r0, [r5]                        @ 0x0801508E
    cmp r0, #0                           @ 0x08015090
    bne.n .L_0801509e                    @ 0x08015092
    movs r0, #0xc                        @ 0x08015094
    bl adc_get_channel                   @ 0x08015096 | Return filtered 12-bit ADC value for logical channel 0.
    movs r7, r0                          @ 0x0801509A
    b.n .L_080150a6                      @ 0x0801509C
.L_0801509e:
    movs r0, #0xe                        @ 0x0801509E
    bl adc_get_channel                   @ 0x080150A0 | Return filtered 12-bit ADC value for logical channel 0.
    movs r7, r0                          @ 0x080150A4
.L_080150a6:
    ldr.w r1, .L_lit_08015a24            @ 0x080150A6 | SRAM: Joystick X axis working accumulator (0x20003F54)
    movs r0, r7                          @ 0x080150AA
    ldrb r2, [r5]                        @ 0x080150AC
    ldrh.w r2, [r1, r2, lsl #1]          @ 0x080150AE
    uxth r0, r0                          @ 0x080150B2
    cmp r0, r2                           @ 0x080150B4
    beq.n .L_080150c8                    @ 0x080150B6
    movs r0, r4                          @ 0x080150B8
    uxtb r0, r0                          @ 0x080150BA
    cmp r0, #0                           @ 0x080150BC
    bne.n .L_080150c8                    @ 0x080150BE
    ldrb r0, [r5]                        @ 0x080150C0
    strh.w r7, [r1, r0, lsl #1]          @ 0x080150C2
    b.n .L_080155fa                      @ 0x080150C6
.L_080150c8:
    ldr.w ip, .L_lit_08015a28            @ 0x080150C8 | SRAM: Joystick Y axis working accumulator (0x20003F58)
    movs r0, r7                          @ 0x080150CC
    ldrb r1, [r5]                        @ 0x080150CE
    ldrh.w r1, [ip, r1, lsl #1]          @ 0x080150D0
    uxth r0, r0                          @ 0x080150D4
    cmp r0, r1                           @ 0x080150D6
    bne.n .L_080150e4                    @ 0x080150D8
    movs r0, r4                          @ 0x080150DA
    uxtb r0, r0                          @ 0x080150DC
    cmp r0, #1                           @ 0x080150DE
    bne.w .L_080155fa                    @ 0x080150E0
.L_080150e4:
    movs r0, r4                          @ 0x080150E4
    uxtb r0, r0                          @ 0x080150E6
    cmp r0, #0                           @ 0x080150E8
    bne.n .L_080150f2                    @ 0x080150EA
    movs r0, #0x32                       @ 0x080150EC
    movs r1, #0                          @ 0x080150EE
    b.n .L_080150f6                      @ 0x080150F0
.L_080150f2:
    movs r0, #0                          @ 0x080150F2
    movs r1, #0                          @ 0x080150F4
.L_080150f6:
    ldr.w sl, .L_lit_08015a2c            @ 0x080150F6 | SRAM: Joystick polling timestamp (0x20003EB8)
    ldrd r8, sb, [sl]                    @ 0x080150FA
    ldr.w lr, .L_lit_08015624            @ 0x080150FE | SRAM: Monotonic 50 kHz (20 us) tick counter incremented in SysTick_Handler (0x20003F20)
    ldrd r2, r3, [lr]                    @ 0x08015102
    strd r2, r3, [sp]                    @ 0x08015106
    mov r2, r8                           @ 0x0801510A
    mov r3, sb                           @ 0x0801510C
    ldrd r8, sb, [sp]                    @ 0x0801510E
    subs.w r2, r8, r2                    @ 0x08015112
    sbcs.w r3, sb, r3                    @ 0x08015116
    cmp r3, r1                           @ 0x0801511A
    blo.w .L_080155fa                    @ 0x0801511C
    bhi.n .L_08015128                    @ 0x08015120
    cmp r2, r0                           @ 0x08015122
    blo.w .L_080155fa                    @ 0x08015124
.L_08015128:
    ldrd r0, r1, [lr]                    @ 0x08015128
    strd r0, r1, [sl]                    @ 0x0801512C
    ldrb r0, [r5]                        @ 0x08015130
    strh.w r7, [ip, r0, lsl #1]          @ 0x08015132
    ldrb r0, [r5]                        @ 0x08015136
    cmp r0, #0                           @ 0x08015138
    bne.n .L_08015162                    @ 0x0801513A
    ldr.w r0, .L_lit_08015a30            @ 0x0801513C | SRAM: Joystick X center calibration (ADC ch 12, default ~0x0800) (0x20003F94)
    ldrh r1, [r0]                        @ 0x08015140
    adds.w r1, r1, #0x12c                @ 0x08015142
    ldrh r0, [r0]                        @ 0x08015146
    subs.w r2, r0, #0x12c                @ 0x08015148
    ldr.w r0, .L_lit_0801561c            @ 0x0801514C | SRAM: 1 when Internal Sounds speaker/SAM2635 output is ON (0x20004003)
    ldrb r0, [r0]                        @ 0x08015150
    cmp r0, #0                           @ 0x08015152
    bne.n .L_0801515e                    @ 0x08015154
    ldr.w r6, .L_lit_08015a34            @ 0x08015156 | SRAM: Active preset +0x1F (31): Joystick X axis controller-mode mapping (0x2000375F)
    ldrb r0, [r6]                        @ 0x0801515A
    b.n .L_08015186                      @ 0x0801515C
.L_0801515e:
    movs r0, #2                          @ 0x0801515E
    b.n .L_08015186                      @ 0x08015160
.L_08015162:
    ldr.w r0, .L_lit_08015a38            @ 0x08015162 | SRAM: Joystick Y center calibration (ADC ch 14, default ~0x0800) (0x20003F96)
    ldrh r1, [r0]                        @ 0x08015166
    adds.w r1, r1, #0x12c                @ 0x08015168
    ldrh r0, [r0]                        @ 0x0801516C
    subs.w r2, r0, #0x12c                @ 0x0801516E
    ldr.w r0, .L_lit_0801561c            @ 0x08015172 | SRAM: 1 when Internal Sounds speaker/SAM2635 output is ON (0x20004003)
    ldrb r0, [r0]                        @ 0x08015176
    cmp r0, #0                           @ 0x08015178
    bne.n .L_08015184                    @ 0x0801517A
    ldr.w r6, .L_lit_08015a3c            @ 0x0801517C | SRAM: Active preset +0x22 (34): Joystick Y axis controller-mode mapping (0x20003762)
    ldrb r0, [r6]                        @ 0x08015180
    b.n .L_08015186                      @ 0x08015182
.L_08015184:
    movs r0, #0                          @ 0x08015184
.L_08015186:
    movs r3, r0                          @ 0x08015186
    uxtb r3, r3                          @ 0x08015188
    cmp r3, #0                           @ 0x0801518A
    bne.n .L_0801527e                    @ 0x0801518C
    movs r0, r1                          @ 0x0801518E
    movs r3, r7                          @ 0x08015190
    uxth r0, r0                          @ 0x08015192
    uxth r3, r3                          @ 0x08015194
    cmp r0, r3                           @ 0x08015196
    bhs.n .L_080151c8                    @ 0x08015198
    uxth r7, r7                          @ 0x0801519A
    movs r0, r1                          @ 0x0801519C
    uxth r0, r0                          @ 0x0801519E
    subs r7, r7, r0                      @ 0x080151A0
    movw r0, #0x1fff                     @ 0x080151A2
    muls r7, r0, r7                      @ 0x080151A6
    movw r0, #0xf37                      @ 0x080151A8
    uxth r1, r1                          @ 0x080151AC
    subs r1, r0, r1                      @ 0x080151AE
    sdiv r6, r7, r1                      @ 0x080151B0
    adds.w r6, r6, #0x2000               @ 0x080151B4
    movs r0, r6                          @ 0x080151B8
    uxth r0, r0                          @ 0x080151BA
    cmp.w r0, #0x4000                    @ 0x080151BC
    blt.n .L_080151f6                    @ 0x080151C0
    movw r6, #0x3fff                     @ 0x080151C2
    b.n .L_080151f6                      @ 0x080151C6
.L_080151c8:
    movs r0, r2                          @ 0x080151C8
    movs r1, r7                          @ 0x080151CA
    uxth r0, r0                          @ 0x080151CC
    uxth r1, r1                          @ 0x080151CE
    cmp r0, r1                           @ 0x080151D0
    blo.n .L_080151f2                    @ 0x080151D2
    movs r0, r7                          @ 0x080151D4
    uxth r0, r0                          @ 0x080151D6
    cmp r0, #0x64                        @ 0x080151D8
    bge.n .L_080151de                    @ 0x080151DA
    movs r7, #0x64                       @ 0x080151DC
.L_080151de:
    uxth r7, r7                          @ 0x080151DE
    subs r7, #0x64                       @ 0x080151E0
    movw r0, #0x1fff                     @ 0x080151E2
    muls r7, r0, r7                      @ 0x080151E6
    uxth r2, r2                          @ 0x080151E8
    subs r2, #0x64                       @ 0x080151EA
    sdiv r6, r7, r2                      @ 0x080151EC
    b.n .L_080151f6                      @ 0x080151F0
.L_080151f2:
    mov.w r6, #0x2000                    @ 0x080151F2
.L_080151f6:
    ldr.w r0, .L_lit_08015a40            @ 0x080151F6 | SRAM: Last sent Pitch Bend / Joystick CC cache (0x20003F5C)
    movs r1, r6                          @ 0x080151FA
    ldrb r2, [r5]                        @ 0x080151FC
    ldrh.w r2, [r0, r2, lsl #1]          @ 0x080151FE
    uxth r1, r1                          @ 0x08015202
    cmp r1, r2                           @ 0x08015204
    beq.w .L_080155fa                    @ 0x08015206
    ldrb r1, [r5]                        @ 0x0801520A
    strh.w r6, [r0, r1, lsl #1]          @ 0x0801520C
    ldr.w r7, .L_lit_08015a44            @ 0x08015210 | SRAM: USB/Joystick state word (0x20003F50)
    ldrb r0, [r5]                        @ 0x08015214
    strh.w r6, [r7, r0, lsl #1]          @ 0x08015216
    uxtb r4, r4                          @ 0x0801521A
    cmp r4, #0                           @ 0x0801521C
    bne.w .L_080155fa                    @ 0x0801521E
    ldr.w r0, .L_lit_0801561c            @ 0x08015222 | SRAM: 1 when Internal Sounds speaker/SAM2635 output is ON (0x20004003)
    ldrb r0, [r0]                        @ 0x08015226
    cmp r0, #0                           @ 0x08015228
    bne.n .L_0801525a                    @ 0x0801522A
    ldr.w r4, .L_lit_08015a48            @ 0x0801522C | SRAM: Active MIDI channel for Keybed + Knobs in Controller mode (0..15) (0x20003FE3)
    movs r1, r6                          @ 0x08015230
    uxth r1, r1                          @ 0x08015232
    ldrb r0, [r4]                        @ 0x08015234
    bl usb_midi_send_pb                  @ 0x08015236 | Emit USB-MIDI Pitch Bend (CIN 0x0E)
    @ v00.31 (F1): removed Controller-mode Joystick OLED popup (fn_08010344)
    b.n .L_080155fa                      @ 0x08015258
.L_0801525a:
    movs r1, r6                          @ 0x0801525A
    uxth r1, r1                          @ 0x0801525C
    movs r0, #0                          @ 0x0801525E
    bl sam_send_pb                       @ 0x08015260 | Emit 3-byte Pitch Bend to SAM2635 USART1
    movs r1, r6                          @ 0x08015264
    uxth r1, r1                          @ 0x08015266
    movs r0, #0                          @ 0x08015268
    bl usb_midi_send_pb                  @ 0x0801526A | Emit USB-MIDI Pitch Bend (CIN 0x0E)
    @ v00.31 (F4): removed Internal-Sounds-ON Joystick Pitch OLED popup (fn_08010f28)
    b.n .L_080155fa                      @ 0x0801527C
.L_0801527e:
    movs r3, r0                          @ 0x0801527E
    uxtb r3, r3                          @ 0x08015280
    cmp r3, #1                           @ 0x08015282
    bne.n .L_08015346                    @ 0x08015284
    movs r0, r1                          @ 0x08015286
    movs r3, r7                          @ 0x08015288
    uxth r0, r0                          @ 0x0801528A
    uxth r3, r3                          @ 0x0801528C
    cmp r0, r3                           @ 0x0801528E
    bhs.n .L_080152b8                    @ 0x08015290
    uxth r7, r7                          @ 0x08015292
    movs r0, r1                          @ 0x08015294
    uxth r0, r0                          @ 0x08015296
    subs r7, r7, r0                      @ 0x08015298
    movs r0, #0x3f                       @ 0x0801529A
    muls r7, r0, r7                      @ 0x0801529C
    movw r0, #0xf37                      @ 0x0801529E
    uxth r1, r1                          @ 0x080152A2
    subs r1, r0, r1                      @ 0x080152A4
    sdiv r2, r7, r1                      @ 0x080152A6
    adds r2, #0x40                       @ 0x080152AA
    movs r0, r2                          @ 0x080152AC
    uxth r0, r0                          @ 0x080152AE
    cmp r0, #0x80                        @ 0x080152B0
    blt.n .L_080152e2                    @ 0x080152B2
    movs r2, #0x7f                       @ 0x080152B4
    b.n .L_080152e2                      @ 0x080152B6
.L_080152b8:
    movs r0, r2                          @ 0x080152B8
    movs r1, r7                          @ 0x080152BA
    uxth r0, r0                          @ 0x080152BC
    uxth r1, r1                          @ 0x080152BE
    cmp r0, r1                           @ 0x080152C0
    blo.n .L_080152e0                    @ 0x080152C2
    movs r0, r7                          @ 0x080152C4
    uxth r0, r0                          @ 0x080152C6
    cmp r0, #0x64                        @ 0x080152C8
    bge.n .L_080152ce                    @ 0x080152CA
    movs r7, #0x64                       @ 0x080152CC
.L_080152ce:
    uxth r7, r7                          @ 0x080152CE
    subs r7, #0x64                       @ 0x080152D0
    movs r0, #0x3f                       @ 0x080152D2
    muls r7, r0, r7                      @ 0x080152D4
    uxth r2, r2                          @ 0x080152D6
    subs r2, #0x64                       @ 0x080152D8
    sdiv r2, r7, r2                      @ 0x080152DA
    b.n .L_080152e2                      @ 0x080152DE
.L_080152e0:
    movs r2, #0x40                       @ 0x080152E0
.L_080152e2:
    ldr.w r0, .L_lit_08015a40            @ 0x080152E2 | SRAM: Last sent Pitch Bend / Joystick CC cache (0x20003F5C)
    movs r1, r2                          @ 0x080152E6
    ldrb r3, [r5]                        @ 0x080152E8
    ldrh.w r3, [r0, r3, lsl #1]          @ 0x080152EA
    uxth r1, r1                          @ 0x080152EE
    cmp r1, r3                           @ 0x080152F0
    beq.w .L_080155fa                    @ 0x080152F2
    ldrb r1, [r5]                        @ 0x080152F6
    strh.w r2, [r0, r1, lsl #1]          @ 0x080152F8
    ldr.w r7, .L_lit_08015a44            @ 0x080152FC | SRAM: USB/Joystick state word (0x20003F50)
    ldrb r0, [r5]                        @ 0x08015300
    strh.w r2, [r7, r0, lsl #1]          @ 0x08015302
    uxtb r4, r4                          @ 0x08015306
    cmp r4, #0                           @ 0x08015308
    bne.w .L_080155fa                    @ 0x0801530A
    ldr.n r0, .L_lit_0801561c            @ 0x0801530E | SRAM: 1 when Internal Sounds speaker/SAM2635 output is ON (0x20004003)
    ldrb r0, [r0]                        @ 0x08015310
    cmp r0, #0                           @ 0x08015312
    bne.w .L_080155fa                    @ 0x08015314
    ldr.w r4, .L_lit_08015a48            @ 0x08015318 | SRAM: Active MIDI channel for Keybed + Knobs in Controller mode (0..15) (0x20003FE3)
    uxtb r2, r2                          @ 0x0801531C
    ldrb r1, [r6, #1]                    @ 0x0801531E
    ldrb r0, [r4]                        @ 0x08015320
    bl usb_midi_send_cc                  @ 0x08015322 | Emit USB-MIDI Control Change (CIN 0x0B)
    @ v00.31 (F1): removed Controller-mode Joystick OLED popup (fn_08010344)
    b.n .L_080155fa                      @ 0x08015344
.L_08015346:
    uxtb r0, r0                          @ 0x08015346
    cmp r0, #2                           @ 0x08015348
    bne.w .L_080155fa                    @ 0x0801534A
    movs r0, r1                          @ 0x0801534E
    movs r3, r7                          @ 0x08015350
    uxth r0, r0                          @ 0x08015352
    uxth r3, r3                          @ 0x08015354
    cmp r0, r3                           @ 0x08015356
    bhs.n .L_08015410                    @ 0x08015358
    uxth r7, r7                          @ 0x0801535A
    movs r0, r1                          @ 0x0801535C
    uxth r0, r0                          @ 0x0801535E
    subs r7, r7, r0                      @ 0x08015360
    movs r0, #0x7f                       @ 0x08015362
    muls r7, r0, r7                      @ 0x08015364
    movw r0, #0xf37                      @ 0x08015366
    uxth r1, r1                          @ 0x0801536A
    subs r1, r0, r1                      @ 0x0801536C
    sdiv r7, r7, r1                      @ 0x0801536E
    movs r0, r7                          @ 0x08015372
    uxth r0, r0                          @ 0x08015374
    cmp r0, #0x80                        @ 0x08015376
    blt.n .L_0801537c                    @ 0x08015378
    movs r7, #0x7f                       @ 0x0801537A
.L_0801537c:
    ldr.w r0, .L_lit_08015a40            @ 0x0801537C | SRAM: Last sent Pitch Bend / Joystick CC cache (0x20003F5C)
    movs r1, r7                          @ 0x08015380
    ldrb r2, [r5]                        @ 0x08015382
    ldrh.w r2, [r0, r2, lsl #1]          @ 0x08015384
    uxth r1, r1                          @ 0x08015388
    cmp r1, r2                           @ 0x0801538A
    beq.w .L_080155fa                    @ 0x0801538C
    ldrb r1, [r5]                        @ 0x08015390
    strh.w r7, [r0, r1, lsl #1]          @ 0x08015392
    ldr.w r8, .L_lit_08015a44            @ 0x08015396 | SRAM: USB/Joystick state word (0x20003F50)
    ldrb r0, [r5]                        @ 0x0801539A
    strh.w r7, [r8, r0, lsl #1]          @ 0x0801539C
    uxtb r4, r4                          @ 0x080153A0
    cmp r4, #0                           @ 0x080153A2
    bne.w .L_080155fa                    @ 0x080153A4
    ldr.n r0, .L_lit_0801561c            @ 0x080153A8 | SRAM: 1 when Internal Sounds speaker/SAM2635 output is ON (0x20004003)
    ldrb r0, [r0]                        @ 0x080153AA
    cmp r0, #0                           @ 0x080153AC
    bne.n .L_080153e4                    @ 0x080153AE
    ldr.w r4, .L_lit_08015a48            @ 0x080153B0 | SRAM: Active MIDI channel for Keybed + Knobs in Controller mode (0..15) (0x20003FE3)
    movs r2, r7                          @ 0x080153B4
    uxtb r2, r2                          @ 0x080153B6
    ldrb r1, [r6, #2]                    @ 0x080153B8
    ldrb r0, [r4]                        @ 0x080153BA
    bl usb_midi_send_cc                  @ 0x080153BC | Emit USB-MIDI Control Change (CIN 0x0B)
    @ v00.31 (F1): removed Controller-mode Joystick OLED popup (fn_08010344)
    b.n .L_080155fa                      @ 0x080153E2
.L_080153e4:
    movs r2, r7                          @ 0x080153E4
    uxtb r2, r2                          @ 0x080153E6
    movs r1, #1                          @ 0x080153E8
    movs r0, #0                          @ 0x080153EA
    bl sam_send_cc                       @ 0x080153EC | Emit 3-byte CC/RPN/NRPN message to SAM2635 USART1
    movs r2, r7                          @ 0x080153F0
    uxtb r2, r2                          @ 0x080153F2
    movs r1, #1                          @ 0x080153F4
    movs r0, #0                          @ 0x080153F6
    bl usb_midi_send_cc                  @ 0x080153F8 | Emit USB-MIDI Control Change (CIN 0x0B)
    @ v00.31 (F4): removed Internal-Sounds-ON Joystick Modwheel OLED popup (fn_08010f28)
    b.n .L_080155fa                      @ 0x0801540E
.L_08015410:
    movs r0, r2                          @ 0x08015410
    movs r1, r7                          @ 0x08015412
    uxth r0, r0                          @ 0x08015414
    uxth r1, r1                          @ 0x08015416
    cmp r0, r1                           @ 0x08015418
    blo.n .L_080154dc                    @ 0x0801541A
    movs r0, r7                          @ 0x0801541C
    uxth r0, r0                          @ 0x0801541E
    cmp r0, #0x64                        @ 0x08015420
    bge.n .L_08015426                    @ 0x08015422
    movs r7, #0x64                       @ 0x08015424
.L_08015426:
    uxth r7, r7                          @ 0x08015426
    subs r7, #0x64                       @ 0x08015428
    movs r0, #0x7f                       @ 0x0801542A
    muls r7, r0, r7                      @ 0x0801542C
    uxth r2, r2                          @ 0x0801542E
    subs r2, #0x64                       @ 0x08015430
    sdiv r7, r7, r2                      @ 0x08015432
    ldr.w r0, .L_lit_08015a40            @ 0x08015436 | SRAM: Last sent Pitch Bend / Joystick CC cache (0x20003F5C)
    movs r1, r7                          @ 0x0801543A
    ldrb r2, [r5]                        @ 0x0801543C
    ldrh.w r2, [r0, r2, lsl #1]          @ 0x0801543E
    uxth r1, r1                          @ 0x08015442
    cmp r1, r2                           @ 0x08015444
    beq.w .L_080155fa                    @ 0x08015446
    ldrb r1, [r5]                        @ 0x0801544A
    strh.w r7, [r0, r1, lsl #1]          @ 0x0801544C
    ldr.n r0, .L_lit_0801561c            @ 0x08015450 | SRAM: 1 when Internal Sounds speaker/SAM2635 output is ON (0x20004003)
    ldrb r0, [r0]                        @ 0x08015452
    cmp r0, #0                           @ 0x08015454
    bne.n .L_080154a2                    @ 0x08015456
    rsbs.w r7, r7, #0x7f                 @ 0x08015458
    ldr.w r8, .L_lit_08015a44            @ 0x0801545C | SRAM: USB/Joystick state word (0x20003F50)
    ldrb r0, [r5]                        @ 0x08015460
    strh.w r7, [r8, r0, lsl #1]          @ 0x08015462
    uxtb r4, r4                          @ 0x08015466
    cmp r4, #0                           @ 0x08015468
    bne.w .L_080155fa                    @ 0x0801546A
    ldr.w r4, .L_lit_08015a48            @ 0x0801546E | SRAM: Active MIDI channel for Keybed + Knobs in Controller mode (0..15) (0x20003FE3)
    movs r2, r7                          @ 0x08015472
    uxtb r2, r2                          @ 0x08015474
    ldrb r1, [r6, #1]                    @ 0x08015476
    ldrb r0, [r4]                        @ 0x08015478
    bl usb_midi_send_cc                  @ 0x0801547A | Emit USB-MIDI Control Change (CIN 0x0B)
    @ v00.31 (F1): removed Controller-mode Joystick OLED popup (fn_08010344)
    b.n .L_080155fa                      @ 0x080154A0
.L_080154a2:
    ldr.w r6, .L_lit_08015a44            @ 0x080154A2 | SRAM: USB/Joystick state word (0x20003F50)
    ldrb r0, [r5]                        @ 0x080154A6
    strh.w r7, [r6, r0, lsl #1]          @ 0x080154A8
    uxtb r4, r4                          @ 0x080154AC
    cmp r4, #0                           @ 0x080154AE
    bne.w .L_080155fa                    @ 0x080154B0
    movs r2, r7                          @ 0x080154B4
    uxtb r2, r2                          @ 0x080154B6
    movs r1, #0xb                        @ 0x080154B8
    movs r0, #0                          @ 0x080154BA
    bl sam_send_cc                       @ 0x080154BC | Emit 3-byte CC/RPN/NRPN message to SAM2635 USART1
    movs r2, r7                          @ 0x080154C0
    uxtb r2, r2                          @ 0x080154C2
    movs r1, #0xb                        @ 0x080154C4
    movs r0, #0                          @ 0x080154C6
    bl usb_midi_send_cc                  @ 0x080154C8 | Emit USB-MIDI Control Change (CIN 0x0B)
    @ v00.31 (F4): removed Internal-Sounds-ON Joystick Expression OLED popup (fn_08010f28)
    b.n .L_080155fa                      @ 0x080154DA
.L_080154dc:
    movw r7, #0xffff                     @ 0x080154DC
    ldr.w r8, .L_lit_08015a40            @ 0x080154E0 | SRAM: Last sent Pitch Bend / Joystick CC cache (0x20003F5C)
    movs r0, r7                          @ 0x080154E4
    ldrb r1, [r5]                        @ 0x080154E6
    ldrh.w r1, [r8, r1, lsl #1]          @ 0x080154E8
    uxth r0, r0                          @ 0x080154EC
    cmp r0, r1                           @ 0x080154EE
    beq.w .L_080155fa                    @ 0x080154F0
    ldr.n r0, .L_lit_0801561c            @ 0x080154F4 | SRAM: 1 when Internal Sounds speaker/SAM2635 output is ON (0x20004003)
    ldrb r0, [r0]                        @ 0x080154F6
    cmp r0, #0                           @ 0x080154F8
    bne.n .L_08015578                    @ 0x080154FA
    ldr.w sb, .L_lit_08015a44            @ 0x080154FC | SRAM: USB/Joystick state word (0x20003F50)
    movs r0, #0                          @ 0x08015500
    ldrb r1, [r5]                        @ 0x08015502
    strh.w r0, [sb, r1, lsl #1]          @ 0x08015504
    uxtb r4, r4                          @ 0x08015508
    cmp r4, #0                           @ 0x0801550A
    bne.n .L_080155f4                    @ 0x0801550C
    ldr.w r4, .L_lit_08015a48            @ 0x0801550E | SRAM: Active MIDI channel for Keybed + Knobs in Controller mode (0..15) (0x20003FE3)
    movs r2, #0                          @ 0x08015512
    ldrb r1, [r6, #1]                    @ 0x08015514
    ldrb r0, [r4]                        @ 0x08015516
    bl usb_midi_send_cc                  @ 0x08015518 | Emit USB-MIDI Control Change (CIN 0x0B)
    movs r2, #0                          @ 0x0801551C
    ldrb r1, [r6, #2]                    @ 0x0801551E
    ldrb r0, [r4]                        @ 0x08015520
    bl usb_midi_send_cc                  @ 0x08015522 | Emit USB-MIDI Control Change (CIN 0x0B)
    @ v00.31 (F1): removed Controller-mode Joystick center-return OLED popups (fn_08010344)
    b.n .L_080155f4                      @ 0x08015576
.L_08015578:
    movs r0, r4                          @ 0x08015578
    uxtb r0, r0                          @ 0x0801557A
    cmp r0, #0                           @ 0x0801557C
    bne.n .L_080155a8                    @ 0x0801557E
    movs r2, #0                          @ 0x08015580
    movs r1, #1                          @ 0x08015582
    movs r0, #0                          @ 0x08015584
    bl sam_send_cc                       @ 0x08015586 | Emit 3-byte CC/RPN/NRPN message to SAM2635 USART1
    movs r2, #0x7f                       @ 0x0801558A
    movs r1, #0xb                        @ 0x0801558C
    movs r0, #0                          @ 0x0801558E
    bl sam_send_cc                       @ 0x08015590 | Emit 3-byte CC/RPN/NRPN message to SAM2635 USART1
    movs r2, #0                          @ 0x08015594
    movs r1, #1                          @ 0x08015596
    movs r0, #0                          @ 0x08015598
    bl usb_midi_send_cc                  @ 0x0801559A | Emit USB-MIDI Control Change (CIN 0x0B)
    movs r2, #0x7f                       @ 0x0801559E
    movs r1, #0xb                        @ 0x080155A0
    movs r0, #0                          @ 0x080155A2
    bl usb_midi_send_cc                  @ 0x080155A4 | Emit USB-MIDI Control Change (CIN 0x0B)
.L_080155a8:
    ldrb r0, [r5]                        @ 0x080155A8
    ldrh.w r0, [r8, r0, lsl #1]          @ 0x080155AA
    cmp r0, #0x40                        @ 0x080155AE
    bge.n .L_080155d4                    @ 0x080155B0
    ldr.w r0, .L_lit_08015a44            @ 0x080155B2 | SRAM: USB/Joystick state word (0x20003F50)
    movs r1, #0                          @ 0x080155B6
    ldrb r2, [r5]                        @ 0x080155B8
    strh.w r1, [r0, r2, lsl #1]          @ 0x080155BA
    @ v00.31 (F4): removed Internal-Sounds-ON Joystick Modwheel center-return OLED popup (fn_08010f28)
    b.n .L_080155f4                      @ 0x080155D2
.L_080155d4:
    ldr.w r0, .L_lit_08015a44            @ 0x080155D4 | SRAM: USB/Joystick state word (0x20003F50)
    movs r1, #0x7f                       @ 0x080155D8
    ldrb r2, [r5]                        @ 0x080155DA
    strh.w r1, [r0, r2, lsl #1]          @ 0x080155DC
    @ v00.31 (F4): removed Internal-Sounds-ON Joystick Expression center-return OLED popup (fn_08010f28)
.L_080155f4:
    ldrb r0, [r5]                        @ 0x080155F4
    strh.w r7, [r8, r0, lsl #1]          @ 0x080155F6
.L_080155fa:
    ldrb r0, [r5]                        @ 0x080155FA
    .inst.n 0x1C40              @ adds r0, r0, #1                  ; 0x080155FC
    ands r0, r0, #1                      @ 0x080155FE
    strb r0, [r5]                        @ 0x08015602
    pop.w {r0, r1, r2, r3, r4, r5, r6, r7, r8, sb, sl, pc} @ 0x08015604
    .p2alignw 2, 0x0000         @ align literal pool to 4 bytes
.L_lit_08015608:
    .word RAM_KNOB_TAKEOVER_STATE   @ SRAM: Knobs Bank A/B + Live SAM FX values & soft-takeover states (64 B) (0x20003C28)
.L_lit_0801560c:
    .word RAM_ARP_GATE_ACTIVE       @ SRAM: Arp note gate ON/OFF flag (0x20003FD9)
.L_lit_08015610:
    .word RAM_KNOB_SCAN_STATE       @ SRAM: Knob polling timestamp / last mux step (0x20003E28)
.L_lit_08015614:
    .word RAM_KNOB_COOLDOWN_TICK    @ SRAM: Knob ADC settle / 2 ms cooldown timestamp (0x20003EB0)
.L_lit_08015618:
    .word RAM_SYSTICK_SCAN_EN       @ SRAM: 1 to enable SysTick MatrixScan + LedPwm (0x20003FEC)
.L_lit_0801561c:
    .word RAM_INTERNAL_SOUNDS_ON    @ SRAM: 1 when Internal Sounds speaker/SAM2635 output is ON (0x20004003)
.L_lit_08015620:
    .word ro_str_filter_0801b9fc    @ .rodata -> ro_str_filter_0801b9fc (0x0801B9FC)
.L_lit_08015624:
    .word RAM_TICK_20US             @ SRAM: Monotonic 50 kHz (20 us) tick counter incremented in SysTick_Handler (0x20003F20)

@ ---- encoder_poll_service (stock 0x08015628) ----
@ Decode PA3/PA4 Gray code encoder -> step Voice/Kit or BPM
.global encoder_poll_service
.thumb_func
encoder_poll_service:
    push {r3, r4, r5, r6, r7, lr}        @ 0x08015628
    ldr.w r0, .L_lit_08015a58            @ 0x0801562A | HW/Fixed: GPIOA (PA0..2 ADC muxes, PA3..4 Enc, PA5 Batt, PA6 Sust, PA15 AMP_MUTE) (0x40010800)
    bl fn_0800c43c                       @ 0x0801562E
    ubfx r0, r0, #3, #2                  @ 0x08015632
    ldr.w r1, .L_lit_08015a5c            @ 0x08015636 | SRAM: Previous PA3/PA4 quadrature pin sample (0x20003FE5)
    movs r2, r0                          @ 0x0801563A
    ldrb r3, [r1]                        @ 0x0801563C
    uxtb r2, r2                          @ 0x0801563E
    cmp r2, r3                           @ 0x08015640
    beq.n .L_08015688                    @ 0x08015642
    movs r2, r0                          @ 0x08015644
    uxtb r2, r2                          @ 0x08015646
    cmp r2, #3                           @ 0x08015648
    bne.n .L_0801567e                    @ 0x0801564A
    ldr.w r2, .L_lit_08015a60            @ 0x0801564C | SRAM: Encoder quadrature previous state (1=CCW, 2=CW) (0x20003FE6)
    ldrb r3, [r2]                        @ 0x08015650
    cmp r3, #3                           @ 0x08015652
    blt.n .L_08015678                    @ 0x08015654
    ldrb r3, [r1]                        @ 0x08015656
    cmp r3, #1                           @ 0x08015658
    bne.n .L_08015668                    @ 0x0801565A
    ldr.w r3, .L_lit_08015a64            @ 0x0801565C | SRAM: Encoder quadrature edge stability counter (0x20003FE7)
    ldrb r4, [r3]                        @ 0x08015660
    .inst.n 0x1E64              @ subs r4, r4, #1                  ; 0x08015662
    strb r4, [r3]                        @ 0x08015664
    b.n .L_08015678                      @ 0x08015666
.L_08015668:
    ldrb r3, [r1]                        @ 0x08015668
    cmp r3, #2                           @ 0x0801566A
    bne.n .L_08015678                    @ 0x0801566C
    ldr.w r3, .L_lit_08015a64            @ 0x0801566E | SRAM: Encoder quadrature edge stability counter (0x20003FE7)
    ldrb r4, [r3]                        @ 0x08015672
    .inst.n 0x1C64              @ adds r4, r4, #1                  ; 0x08015674
    strb r4, [r3]                        @ 0x08015676
.L_08015678:
    movs r3, #0                          @ 0x08015678
    strb r3, [r2]                        @ 0x0801567A
    b.n .L_08015688                      @ 0x0801567C
.L_0801567e:
    ldr.w r2, .L_lit_08015a60            @ 0x0801567E | SRAM: Encoder quadrature previous state (1=CCW, 2=CW) (0x20003FE6)
    ldrb r3, [r2]                        @ 0x08015682
    .inst.n 0x1C5B              @ adds r3, r3, #1                  ; 0x08015684
    strb r3, [r2]                        @ 0x08015686
.L_08015688:
    strb r0, [r1]                        @ 0x08015688
    ldr.w r4, .L_lit_08015a64            @ 0x0801568A | SRAM: Encoder quadrature edge stability counter (0x20003FE7)
    ldrsb.w r0, [r4]                     @ 0x0801568E
    cmp r0, #0                           @ 0x08015692
    beq.w .L_080157ce                    @ 0x08015694
    bl mod_v31_on_encoder_pre            @ v00.31: INTERNAL SOUNDS (metronome vol) or NOTE REPEAT (loop vol)
    cmp r0, #0
    beq.n .L_v31_enc_stock
    movs r0, #0
    strb r0, [r4]
    b.w .L_080157ce
.L_v31_enc_stock:
    ldr.w r0, .L_lit_08015a68            @ 0x08015698 | SRAM: Active Knob Bank (0 = Bank A, 1 = Bank B) (0x20003FB8)
    ldrb r0, [r0]                        @ 0x0801569C
    cmp r0, #1                           @ 0x0801569E
    beq.n .L_080156b6                    @ 0x080156A0
    ldr.w r0, .L_lit_08015a6c            @ 0x080156A2 | SRAM: 1 while ARP button is held (0x20003FAE)
    ldrb r0, [r0]                        @ 0x080156A6
    cmp r0, #1                           @ 0x080156A8
    bne.n .L_08015754                    @ v00.31: only TAP TEMPO or ARP adjusts BPM (NR is Looper)
.L_080156b6:
    ldr.w r0, .L_lit_08015a74            @ 0x080156B6 | SRAM: Encoder idle / fast-step timestamp (0x20003EC0)
    ldrd r2, r3, [r0]                    @ 0x080156BA
    ldr.w r1, .L_lit_08015a78            @ 0x080156BE | SRAM: Monotonic 50 kHz (20 us) tick counter incremented in SysTick_Handler (0x20003F20)
    ldrd r6, r7, [r1]                    @ 0x080156C2
    subs r2, r6, r2                      @ 0x080156C6
    sbcs.w r3, r7, r3                    @ 0x080156C8
    movw r6, #0x1f5                      @ 0x080156CC
    movs r7, #0                          @ 0x080156D0
    cmp r3, r7                           @ 0x080156D2
    blo.n .L_080157ce                    @ 0x080156D4
    bhi.n .L_080156dc                    @ 0x080156D6
    cmp r2, r6                           @ 0x080156D8
    blo.n .L_080157ce                    @ 0x080156DA
.L_080156dc:
    ldrd r2, r3, [r1]                    @ 0x080156DC
    strd r2, r3, [r0]                    @ 0x080156E0
    ldr.w r5, .L_lit_08015a7c            @ 0x080156E4 | SRAM: Live Arp/NR parameters mirror (div @+2, mode @+3, oct @+4, swing @+5, latch @+6, clk @+7) (0x20003DD8)
    ldrb r0, [r5, #7]                    @ 0x080156E8
    cmp r0, #0                           @ 0x080156EA
    bne.n .L_0801574e                    @ 0x080156EC
    movs r0, #1                          @ 0x080156EE
    ldr.w r1, .L_lit_08015a80            @ 0x080156F0 | SRAM: 1 if a secondary Arp parameter key was pressed while holding ARP (0x20003FAF)
    strb r0, [r1]                        @ 0x080156F4
    movs r0, #1                          @ 0x080156F6
    ldr.w r1, .L_lit_08015a84            @ 0x080156F8 | SRAM: 1 if secondary NR parameter key pressed while holding NR (0x20003FB2)
    strb r0, [r1]                        @ 0x080156FC
    ldrsh.w r0, [r5, #0x10]              @ 0x080156FE
    ldrsb.w r1, [r4]                     @ 0x08015702
    sxtab r0, r0, r1                     @ 0x08015706
    movs r1, r0                          @ 0x0801570A
    sxth r1, r1                          @ 0x0801570C
    cmp r1, #0xf1                        @ 0x0801570E
    blt.n .L_08015716                    @ 0x08015710
    movs r0, #0xf0                       @ 0x08015712
    b.n .L_08015720                      @ 0x08015714
.L_08015716:
    movs r1, r0                          @ 0x08015716
    sxth r1, r1                          @ 0x08015718
    cmp r1, #0x28                        @ v00.31: widen min BPM from 60 (0x3c) to 40 (0x28)
    bge.n .L_08015720                    @ 0x0801571C
    movs r0, #0x28                       @ v00.31: clamp min BPM to 40
.L_08015720:
    strh r0, [r5, #0x10]                 @ 0x08015720
    ldr.n r0, .L_lit_08015a88            @ 0x08015722
    ldrh r1, [r5, #0x10]                 @ 0x08015724
    udiv r0, r0, r1                      @ 0x08015726
    movs r1, #0x60                       @ 0x0801572A
    udiv r1, r0, r1                      @ 0x0801572C
    ldr.n r0, .L_lit_08015a8c            @ 0x08015730 | SRAM: Internal/External PPQN counter (0x20003F64)
    ldr r0, [r0]                         @ 0x08015732
    bl arp_nr_recalc_period              @ 0x08015734 | Compute 20 us ticks per step = (3,000,000 / bpm) / 96
    bl mod_v31_on_bpm_changed            @ v00.31: sync BPM & refresh Arp/NR popup or BPM toast
.L_0801574e:
    movs r0, #0                          @ 0x0801574E
    strb r0, [r4]                        @ 0x08015750
    b.n .L_080157ce                      @ 0x08015752
.L_08015754:
@ v00.31: dead 5s calibration encoder path (fn_0800bee0) removed
.L_08015798:
    ldr.n r0, .L_lit_08015a74            @ 0x08015798 | SRAM: Encoder idle / fast-step timestamp (0x20003EC0)
    ldrd r2, r3, [r0]                    @ 0x0801579A
    ldr.n r1, .L_lit_08015a78            @ 0x0801579E | SRAM: Monotonic 50 kHz (20 us) tick counter incremented in SysTick_Handler (0x20003F20)
    ldrd r6, r7, [r1]                    @ 0x080157A0
    subs r2, r6, r2                      @ 0x080157A4
    sbcs.w r3, r7, r3                    @ 0x080157A6
    movw r6, #0x9c5                      @ 0x080157AA
    movs r7, #0                          @ 0x080157AE
    cmp r3, r7                           @ 0x080157B0
    blo.n .L_080157ce                    @ 0x080157B2
    bhi.n .L_080157ba                    @ 0x080157B4
    cmp r2, r6                           @ 0x080157B6
    blo.n .L_080157ce                    @ 0x080157B8
.L_080157ba:
    ldrd r2, r3, [r1]                    @ 0x080157BA
    strd r2, r3, [r0]                    @ 0x080157BE
    ldrsb.w r0, [r4]                     @ 0x080157C2
    bl sam_browse_voice_or_kit           @ 0x080157C6 | Step live Keys voice (0..127) or Drum kit (0..9) from e
    movs r0, #0                          @ 0x080157CA
    strb r0, [r4]                        @ 0x080157CC
.L_080157ce:
    pop {r0, r4, r5, r6, r7, pc}         @ 0x080157CE
    .p2alignw 2, 0x0000         @ align literal pool to 4 bytes
.L_lit_080157d0:
    .word ro_str_resonance_0801b62c  @ .rodata -> ro_str_resonance_0801b62c (0x0801B62C)
.L_lit_080157d4:
    .word ro_str_reverb_amt_0801b638  @ .rodata -> ro_str_reverb_amt_0801b638 (0x0801B638)
.L_lit_080157d8:
    .word ro_str_chorus_amt_0801b644  @ .rodata -> ro_str_chorus_amt_0801b644 (0x0801B644)

@ ---- volume_pot_poll (stock 0x080157DC) ----
@ Scan Master Volume pot (ADC ch11) -> sam_set_master_volume (USART1 only)
.global volume_pot_poll
.thumb_func
volume_pot_poll:
    push {r7, lr}                        @ 0x080157DC
    ldr.n r0, .L_lit_08015a98            @ 0x080157DE | .rodata -> ro_knob_adc_lut (0x0801BA1C)
    ldrb r0, [r0, #4]                    @ 0x080157E0
    bl adc_get_channel                   @ 0x080157E2 | Return filtered 12-bit ADC value for logical channel 0.
    uxth r0, r0                          @ 0x080157E6
    lsrs r0, r0, #5                      @ 0x080157E8
    ldr.n r1, .L_lit_08015a9c            @ 0x080157EA | SRAM: Volume pot previous raw>>5 reading for 2-sample hysteresis (0x20003FA4)
    movs r2, r0                          @ 0x080157EC
    ldrh r3, [r1]                        @ 0x080157EE
    uxth r2, r2                          @ 0x080157F0
    cmp r2, r3                           @ 0x080157F2
    beq.n .L_080157fa                    @ 0x080157F4
    strh r0, [r1]                        @ 0x080157F6
    b.n .L_08015810                      @ 0x080157F8
.L_080157fa:
    ldr.n r1, .L_lit_08015aa0            @ 0x080157FA | SRAM: Volume pot last emitted 7-bit CC 7 value (0x20003FA6)
    movs r2, r0                          @ 0x080157FC
    ldrh r3, [r1]                        @ 0x080157FE
    uxth r2, r2                          @ 0x08015800
    cmp r2, r3                           @ 0x08015802
    beq.n .L_08015810                    @ 0x08015804
    strh r0, [r1]                        @ 0x08015806
    ldrh r0, [r1]                        @ 0x08015808
    uxtb r0, r0                          @ 0x0801580A
    bl sam_set_master_volume             @ 0x0801580C | Emit B9 07 <vol> + scaled Ch1 B0 07 <(vol * LUT[voice])
.L_08015810:
    pop {r0, pc}                         @ 0x08015810
    .p2alignw 2, 0x0000         @ align pool/data to 4 bytes
.L_lit_08015814:
    .word ro_str_attack_time_0801b650  @ .rodata -> ro_str_attack_time_0801b650 (0x0801B650)
.L_lit_08015818:
    .word ro_str_release_time_0801b29c  @ .rodata -> ro_str_release_time_0801b29c (0x0801B29C)
.L_lit_0801581c:
    .word ro_str_eq_low_0801ba04    @ .rodata -> ro_str_eq_low_0801ba04 (0x0801BA04)
.L_lit_08015820:
    .word ro_str_eq_high_0801ba0c   @ .rodata -> ro_str_eq_high_0801ba0c (0x0801BA0C)
.L_lit_08015824:
    .word ro_oled_font_5x8_desc     @ .rodata -> ro_oled_font_5x8_desc (K6 dedup from 12x16)

@ ---- sam_sync_preset_fx (stock 0x08015828) ----
@ Load per-voice 6B default FX from 0x0801A018 (if flag=1) & push FX CCs/NRPNs to SAM2635
.global sam_sync_preset_fx
.thumb_func
sam_sync_preset_fx:
    push {r3, r4, r5, lr}                @ 0x08015828
    movs r4, r0                          @ 0x0801582A
    ldr.n r0, .L_lit_08015a98            @ 0x0801582C | .rodata -> ro_knob_adc_lut (0x0801BA1C)
    ldrb r0, [r0, #4]                    @ 0x0801582E
    bl adc_get_channel                   @ 0x08015830 | Return filtered 12-bit ADC value for logical channel 0.
    uxth r0, r0                          @ 0x08015834
    lsrs r0, r0, #5                      @ 0x08015836
    uxtb r0, r0                          @ 0x08015838
    bl sam_set_master_volume             @ 0x0801583A | Emit B9 07 <vol> + scaled Ch1 B0 07 <(vol * LUT[voice])
    movs r0, #0xe                        @ 0x0801583E
    bl adc_get_channel                   @ 0x08015840 | Return filtered 12-bit ADC value for logical channel 0.
    movs r1, r0                          @ 0x08015844
    ldr.n r0, .L_lit_08015a38            @ 0x08015846 | SRAM: Joystick Y center calibration (ADC ch 14, default ~0x0800) (0x20003F96)
    ldrh r2, [r0]                        @ 0x08015848
    adds.w r2, r2, #0x12c                @ 0x0801584A
    ldrh r0, [r0]                        @ 0x0801584E
    subs.w r3, r0, #0x12c                @ 0x08015850
    movs r0, r2                          @ 0x08015854
    movs r5, r1                          @ 0x08015856
    uxth r0, r0                          @ 0x08015858
    uxth r5, r5                          @ 0x0801585A
    cmp r0, r5                           @ 0x0801585C
    bhs.n .L_08015880                    @ 0x0801585E
    uxth r1, r1                          @ 0x08015860
    movs r0, r2                          @ 0x08015862
    uxth r0, r0                          @ 0x08015864
    subs r1, r1, r0                      @ 0x08015866
    movw r0, #0x1fff                     @ 0x08015868
    muls r1, r0, r1                      @ 0x0801586C
    movw r0, #0xfff                      @ 0x0801586E
    uxth r2, r2                          @ 0x08015872
    subs r2, r0, r2                      @ 0x08015874
    sdiv r1, r1, r2                      @ 0x08015876
    adds.w r1, r1, #0x2000               @ 0x0801587A
    b.n .L_080158a0                      @ 0x0801587E
.L_08015880:
    movs r0, r3                          @ 0x08015880
    movs r2, r1                          @ 0x08015882
    uxth r0, r0                          @ 0x08015884
    uxth r2, r2                          @ 0x08015886
    cmp r0, r2                           @ 0x08015888
    blo.n .L_0801589c                    @ 0x0801588A
    uxth r1, r1                          @ 0x0801588C
    movw r0, #0x1fff                     @ 0x0801588E
    muls r1, r0, r1                      @ 0x08015892
    uxth r3, r3                          @ 0x08015894
    sdiv r1, r1, r3                      @ 0x08015896
    b.n .L_080158a0                      @ 0x0801589A
.L_0801589c:
    mov.w r1, #0x2000                    @ 0x0801589C
.L_080158a0:
    uxth r1, r1                          @ 0x080158A0
    movs r0, #0                          @ 0x080158A2
    bl sam_send_pb                       @ 0x080158A4 | Emit 3-byte Pitch Bend to SAM2635 USART1
    movs r0, #0xc                        @ 0x080158A8
    bl adc_get_channel                   @ 0x080158AA | Return filtered 12-bit ADC value for logical channel 0.
    movs r1, r0                          @ 0x080158AE
    ldr.n r0, .L_lit_08015a30            @ 0x080158B0 | SRAM: Joystick X center calibration (ADC ch 12, default ~0x0800) (0x20003F94)
    ldrh r2, [r0]                        @ 0x080158B2
    adds.w r2, r2, #0x12c                @ 0x080158B4
    ldrh r0, [r0]                        @ 0x080158B8
    subs.w r3, r0, #0x12c                @ 0x080158BA
    movs r0, r2                          @ 0x080158BE
    movs r5, r1                          @ 0x080158C0
    uxth r0, r0                          @ 0x080158C2
    uxth r5, r5                          @ 0x080158C4
    cmp r0, r5                           @ 0x080158C6
    bhs.n .L_080158f8                    @ 0x080158C8
    uxth r1, r1                          @ 0x080158CA
    movs r0, r2                          @ 0x080158CC
    uxth r0, r0                          @ 0x080158CE
    subs r1, r1, r0                      @ 0x080158D0
    movs r0, #0x7f                       @ 0x080158D2
    muls r1, r0, r1                      @ 0x080158D4
    movw r0, #0xfff                      @ 0x080158D6
    uxth r2, r2                          @ 0x080158DA
    subs r2, r0, r2                      @ 0x080158DC
    sdiv r2, r1, r2                      @ 0x080158DE
    uxtb r2, r2                          @ 0x080158E2
    movs r1, #1                          @ 0x080158E4
    movs r0, #0                          @ 0x080158E6
    bl sam_send_cc                       @ 0x080158E8 | Emit 3-byte CC/RPN/NRPN message to SAM2635 USART1
    movs r2, #0x7f                       @ 0x080158EC
    movs r1, #0xb                        @ 0x080158EE
    movs r0, #0                          @ 0x080158F0
    bl sam_send_cc                       @ 0x080158F2 | Emit 3-byte CC/RPN/NRPN message to SAM2635 USART1
    b.n .L_08015940                      @ 0x080158F6
.L_080158f8:
    movs r0, r3                          @ 0x080158F8
    movs r2, r1                          @ 0x080158FA
    uxth r0, r0                          @ 0x080158FC
    uxth r2, r2                          @ 0x080158FE
    cmp r0, r2                           @ 0x08015900
    blo.n .L_08015928                    @ 0x08015902
    uxth r1, r1                          @ 0x08015904
    movs r0, #0x7f                       @ 0x08015906
    muls r1, r0, r1                      @ 0x08015908
    uxth r3, r3                          @ 0x0801590A
    sdiv r5, r1, r3                      @ 0x0801590C
    movs r2, #0                          @ 0x08015910
    movs r1, #1                          @ 0x08015912
    movs r0, #0                          @ 0x08015914
    bl sam_send_cc                       @ 0x08015916 | Emit 3-byte CC/RPN/NRPN message to SAM2635 USART1
    movs r2, r5                          @ 0x0801591A
    uxtb r2, r2                          @ 0x0801591C
    movs r1, #0xb                        @ 0x0801591E
    movs r0, #0                          @ 0x08015920
    bl sam_send_cc                       @ 0x08015922 | Emit 3-byte CC/RPN/NRPN message to SAM2635 USART1
    b.n .L_08015940                      @ 0x08015926
.L_08015928:
    mov.w r0, #0x2000                    @ 0x08015928
    movs r2, #0                          @ 0x0801592C
    movs r1, #1                          @ 0x0801592E
    movs r0, #0                          @ 0x08015930
    bl sam_send_cc                       @ 0x08015932 | Emit 3-byte CC/RPN/NRPN message to SAM2635 USART1
    movs r2, #0x7f                       @ 0x08015936
    movs r1, #0xb                        @ 0x08015938
    movs r0, #0                          @ 0x0801593A
    bl sam_send_cc                       @ 0x0801593C | Emit 3-byte CC/RPN/NRPN message to SAM2635 USART1
.L_08015940:
    uxtb r4, r4                          @ 0x08015940
    cmp r4, #1                           @ 0x08015942
    bne.n .L_0801598a                    @ 0x08015944
    bl mod_v31_load_sam_default_fx       @ v00.31 (K7): decode lossless RLE/sparse per-voice FX defaults
.L_0801598a:
    bl fn_08014f7c                       @ 0x0801598A
    ldr.n r4, .L_lit_08015aa4            @ 0x0801598E | SRAM: Knobs Bank A/B + Live SAM FX values & soft-takeover states (64 B) (0x20003C28)
    ldrh r2, [r4, #0x22]                 @ 0x08015990
    uxtb r2, r2                          @ 0x08015992
    movs r1, #0x4a                       @ 0x08015994
    movs r0, #0                          @ 0x08015996
    bl sam_send_cc                       @ 0x08015998 | Emit 3-byte CC/RPN/NRPN message to SAM2635 USART1
    ldrh r2, [r4, #0x26]                 @ 0x0801599C
    uxtb r2, r2                          @ 0x0801599E
    movs r1, #0x47                       @ 0x080159A0
    movs r0, #0                          @ 0x080159A2
    bl sam_send_cc                       @ 0x080159A4 | Emit 3-byte CC/RPN/NRPN message to SAM2635 USART1
    ldrh r2, [r4, #0x2a]                 @ 0x080159A8
    uxtb r2, r2                          @ 0x080159AA
    movs r1, #0x5b                       @ 0x080159AC
    movs r0, #0                          @ 0x080159AE
    bl sam_send_cc                       @ 0x080159B0 | Emit 3-byte CC/RPN/NRPN message to SAM2635 USART1
    ldrh r2, [r4, #0x2e]                 @ 0x080159B4
    uxtb r2, r2                          @ 0x080159B6
    movs r1, #0x5d                       @ 0x080159B8
    movs r0, #0                          @ 0x080159BA
    bl sam_send_cc                       @ 0x080159BC | Emit 3-byte CC/RPN/NRPN message to SAM2635 USART1
    ldrh r2, [r4, #0x32]                 @ 0x080159C0
    uxtb r2, r2                          @ 0x080159C2
    movs r1, #0x49                       @ 0x080159C4
    movs r0, #0                          @ 0x080159C6
    bl sam_send_cc                       @ 0x080159C8 | Emit 3-byte CC/RPN/NRPN message to SAM2635 USART1
    ldrh r2, [r4, #0x36]                 @ 0x080159CC
    uxtb r2, r2                          @ 0x080159CE
    movs r1, #0x48                       @ 0x080159D0
    movs r0, #0                          @ 0x080159D2
    bl sam_send_cc                       @ 0x080159D4 | Emit 3-byte CC/RPN/NRPN message to SAM2635 USART1
    movs r2, #0x37                       @ 0x080159D8
    movs r1, #0x63                       @ 0x080159DA
    movs r0, #0                          @ 0x080159DC
    bl sam_send_cc                       @ 0x080159DE | Emit 3-byte CC/RPN/NRPN message to SAM2635 USART1
    movs r2, #0                          @ 0x080159E2
    movs r1, #0x62                       @ 0x080159E4
    movs r0, #0                          @ 0x080159E6
    bl sam_send_cc                       @ 0x080159E8 | Emit 3-byte CC/RPN/NRPN message to SAM2635 USART1
    ldrh r2, [r4, #0x3a]                 @ 0x080159EC
    uxtb r2, r2                          @ 0x080159EE
    movs r1, #6                          @ 0x080159F0
    movs r0, #0                          @ 0x080159F2
    bl sam_send_cc                       @ 0x080159F4 | Emit 3-byte CC/RPN/NRPN message to SAM2635 USART1
    movs r2, #0x37                       @ 0x080159F8
    movs r1, #0x63                       @ 0x080159FA
    movs r0, #0                          @ 0x080159FC
    bl sam_send_cc                       @ 0x080159FE | Emit 3-byte CC/RPN/NRPN message to SAM2635 USART1
    movs r2, #3                          @ 0x08015A02
    movs r1, #0x62                       @ 0x08015A04
    movs r0, #0                          @ 0x08015A06
    bl sam_send_cc                       @ 0x08015A08 | Emit 3-byte CC/RPN/NRPN message to SAM2635 USART1
    ldrh r2, [r4, #0x3e]                 @ 0x08015A0C
    uxtb r2, r2                          @ 0x08015A0E
    movs r1, #6                          @ 0x08015A10
    movs r0, #0                          @ 0x08015A12
    bl sam_send_cc                       @ 0x08015A14 | Emit 3-byte CC/RPN/NRPN message to SAM2635 USART1
    pop {r0, r4, r5, pc}                 @ 0x08015A18
    .p2alignw 2, 0x0000         @ align pool/data to 4 bytes
.L_lit_08015a1c:
    .word RAM_ACTIVE_PRESET         @ SRAM: Active 215-byte AD21 preset RAM mirror (+205=voice, +206=drum_kit) (0x20003740)
.L_lit_08015a20:
    .word RAM_JOY_ACTIVE_AXIS       @ SRAM: Joystick polling axis toggle (0x20003FE8)
.L_lit_08015a24:
    .word RAM_JOY_AXIS_X_FILTER     @ SRAM: Joystick X axis working accumulator (0x20003F54)
.L_lit_08015a28:
    .word RAM_JOY_AXIS_Y_FILTER     @ SRAM: Joystick Y axis working accumulator (0x20003F58)
.L_lit_08015a2c:
    .word RAM_JOY_SCAN_TICK         @ SRAM: Joystick polling timestamp (0x20003EB8)
.L_lit_08015a30:
    .word RAM_JOY_CENTER_X          @ SRAM: Joystick X center calibration (ADC ch 12, default ~0x0800) (0x20003F94)
.L_lit_08015a34:
    .word RAM_ACTIVE_PRESET_JOY_X   @ SRAM: Active preset +0x1F (31): Joystick X axis controller-mode mapping (0x2000375F)
.L_lit_08015a38:
    .word RAM_JOY_CENTER_Y          @ SRAM: Joystick Y center calibration (ADC ch 14, default ~0x0800) (0x20003F96)
.L_lit_08015a3c:
    .word RAM_ACTIVE_PRESET_JOY_Y   @ SRAM: Active preset +0x22 (34): Joystick Y axis controller-mode mapping (0x20003762)
.L_lit_08015a40:
    .word RAM_JOY_LAST_SENT         @ SRAM: Last sent Pitch Bend / Joystick CC cache (0x20003F5C)
.L_lit_08015a44:
    .word RAM_JOY_CALIB_OR_MIDI     @ SRAM: USB/Joystick state word (0x20003F50)
.L_lit_08015a48:
    .word RAM_LIVE_KEYS_CH          @ SRAM: Active MIDI channel for Keybed + Knobs in Controller mode (0..15) (0x20003FE3)
.L_lit_08015a58:
    .word HW_GPIOA_BASE             @ HW/Fixed: GPIOA (PA0..2 ADC muxes, PA3..4 Enc, PA5 Batt, PA6 Sust, PA15 AMP_MUTE) (0x40010800)
.L_lit_08015a5c:
    .word RAM_ENC_LAST_PINS         @ SRAM: Previous PA3/PA4 quadrature pin sample (0x20003FE5)
.L_lit_08015a60:
    .word RAM_ENC_PREV_DIR          @ SRAM: Encoder quadrature previous state (1=CCW, 2=CW) (0x20003FE6)
.L_lit_08015a64:
    .word RAM_ENC_SETTLE_CNT        @ SRAM: Encoder quadrature edge stability counter (0x20003FE7)
.L_lit_08015a68:
    .word RAM_KNOB_BANK_CUR         @ SRAM: Active Knob Bank (0 = Bank A, 1 = Bank B) (0x20003FB8)
.L_lit_08015a6c:
    .word RAM_ARP_BTN_HELD          @ SRAM: 1 while ARP button is held (0x20003FAE)
.L_lit_08015a74:
    .word RAM_ENC_SCAN_TICK         @ SRAM: Encoder idle / fast-step timestamp (0x20003EC0)
.L_lit_08015a78:
    .word RAM_TICK_20US             @ SRAM: Monotonic 50 kHz (20 us) tick counter incremented in SysTick_Handler (0x20003F20)
.L_lit_08015a7c:
    .word RAM_LIVE_ARP_NR_CFG       @ SRAM: Live Arp/NR parameters mirror (div @+2, mode @+3, oct @+4, swing @+5, latch @+6, clk @+7) (0x20003DD8)
.L_lit_08015a80:
    .word RAM_ARP_SEC_MODIFIED      @ SRAM: 1 if a secondary Arp parameter key was pressed while holding ARP (0x20003FAF)
.L_lit_08015a84:
    .word RAM_NR_SEC_MODIFIED       @ SRAM: 1 if secondary NR parameter key pressed while holding NR (0x20003FB2)
.L_lit_08015a88:
    .word 0x002DC6C0                @ 0x002DC6C0
.L_lit_08015a8c:
    .word RAM_ARP_PPQN_POS          @ SRAM: Internal/External PPQN counter (0x20003F64)
.L_lit_08015a98:
    .word ro_knob_adc_lut           @ .rodata -> ro_knob_adc_lut (0x0801BA1C)
.L_lit_08015a9c:
    .word RAM_VOL_POT_PREV          @ SRAM: Volume pot previous raw>>5 reading for 2-sample hysteresis (0x20003FA4)
.L_lit_08015aa0:
    .word RAM_VOL_POT_LAST          @ SRAM: Volume pot last emitted 7-bit CC 7 value (0x20003FA6)
.L_lit_08015aa4:
    .word RAM_KNOB_TAKEOVER_STATE   @ SRAM: Knobs Bank A/B + Live SAM FX values & soft-takeover states (64 B) (0x20003C28)
@ v00.31 (K7): .L_lit_08015aa8/5aac removed (decoded via mod_v31_load_sam_default_fx)
@ fn_08015ab0 & fn_08015afc (strtok/strcmp, 0-caller after factory test removal) removed in v00.31
@ --- Inline raw_half: ro_sam_ch10_pc_tmpl_a: Ch10 Program Change C9 00 (0x08015B0E..0x08015B0F) ---
.global ro_sam_ch10_pc_tmpl_a
ro_sam_ch10_pc_tmpl_a:
    .hword 0x00C9               @ bytes c9 00


@ ---- strlen (stock 0x08015B10) ----
@ Fast word-aligned C string length helper (called across UI/USB strings)
.global strlen
.thumb_func
strlen:
    add.w r3, r0, #1                     @ 0x08015B10
    lsls r1, r0, #0x1e                   @ 0x08015B14
    beq.n .L_08015b22                    @ 0x08015B16
.L_08015b18:
    ldrb r1, [r0], #1                    @ 0x08015B18
    lsls r2, r0, #0x1e                   @ 0x08015B1C
    cbz r1, .L_08015b42                  @ 0x08015B1E
    bne.n .L_08015b18                    @ 0x08015B20
.L_08015b22:
    ldr r2, [r0]                         @ 0x08015B22
.L_08015b24:
    sub.w r1, r2, #0x1010101             @ 0x08015B24
    bics r1, r2                          @ 0x08015B28
    ands r1, r1, #0x80808080             @ 0x08015B2A
    itt eq                               @ 0x08015B2E
    ldreq r2, [r0, #4]!                  @ 0x08015B30
    beq.n .L_08015b24                    @ 0x08015B34
    rev r1, r1                           @ 0x08015B36
    clz r1, r1                           @ 0x08015B38
    add.w r0, r0, r1, lsr #3             @ 0x08015B3C
    .inst.n 0x1C40              @ adds r0, r0, #1                  ; 0x08015B40
.L_08015b42:
    subs r0, r0, r3                      @ 0x08015B42
    bx lr                                @ 0x08015B44
@ v00.31 (K6): ro_sam_ch10_pc_tmpl_b merged into ro_sam_ch10_pc_tmpl_a

@ ---- dma_channel_reset (stock 0x08015B48) ----
@ Reset DMA1/DMA2 channel registers & clear interrupt flags
.global dma_channel_reset
.thumb_func
dma_channel_reset:
    ldr r2, [r0]                         @ 0x08015B48
    movw r1, #0xfffe                     @ 0x08015B4A
    ands r2, r1                          @ 0x08015B4E
    str r2, [r0]                         @ 0x08015B50
    movs r1, #0                          @ 0x08015B52
    str r1, [r0]                         @ 0x08015B54
    movs r1, #0                          @ 0x08015B56
    str r1, [r0, #4]                     @ 0x08015B58
    movs r1, #0                          @ 0x08015B5A
    str r1, [r0, #8]                     @ 0x08015B5C
    movs r1, #0                          @ 0x08015B5E
    str r1, [r0, #0xc]                   @ 0x08015B60
    ldr.n r1, .L_lit_08015cf8            @ 0x08015B62 | HW/Fixed: DMA1 Channel 1 CTRL (ADC1 -> RAM_ADC_DMA_RAW) (0x40020008)
    cmp r0, r1                           @ 0x08015B64
    bne.n .L_08015b74                    @ 0x08015B66
    ldr.n r0, .L_lit_08015cfc            @ 0x08015B68 | HW/Fixed: DMA1 interrupt flag clear register (0x40020004)
    ldr r1, [r0]                         @ 0x08015B6A
    orrs r1, r1, #0xf                    @ 0x08015B6C
    str r1, [r0]                         @ 0x08015B70
    b.n .L_08015c38                      @ 0x08015B72
.L_08015b74:
    ldr.n r1, .L_lit_08015d00            @ 0x08015B74 | HW/Fixed: DMA1 Channel 2 CTRL (0x4002001C)
    cmp r0, r1                           @ 0x08015B76
    bne.n .L_08015b86                    @ 0x08015B78
    ldr.n r0, .L_lit_08015cfc            @ 0x08015B7A | HW/Fixed: DMA1 interrupt flag clear register (0x40020004)
    ldr r1, [r0]                         @ 0x08015B7C
    orrs r1, r1, #0xf0                   @ 0x08015B7E
    str r1, [r0]                         @ 0x08015B82
    b.n .L_08015c38                      @ 0x08015B84
.L_08015b86:
    ldr.n r1, .L_lit_08015d04            @ 0x08015B86 | HW/Fixed: DMA1 Channel 3 CTRL (LED PWM SPI1 TX) (0x40020030)
    cmp r0, r1                           @ 0x08015B88
    bne.n .L_08015b98                    @ 0x08015B8A
    ldr.n r0, .L_lit_08015cfc            @ 0x08015B8C | HW/Fixed: DMA1 interrupt flag clear register (0x40020004)
    ldr r1, [r0]                         @ 0x08015B8E
    orrs r1, r1, #0xf00                  @ 0x08015B90
    str r1, [r0]                         @ 0x08015B94
    b.n .L_08015c38                      @ 0x08015B96
.L_08015b98:
    ldr.n r1, .L_lit_08015d08            @ 0x08015B98 | HW/Fixed: DMA1 Channel 4 CTRL (SAM2635 USART1 TX) (0x40020044)
    cmp r0, r1                           @ 0x08015B9A
    bne.n .L_08015baa                    @ 0x08015B9C
    ldr.n r0, .L_lit_08015cfc            @ 0x08015B9E | HW/Fixed: DMA1 interrupt flag clear register (0x40020004)
    ldr r1, [r0]                         @ 0x08015BA0
    orrs r1, r1, #0xf000                 @ 0x08015BA2
    str r1, [r0]                         @ 0x08015BA6
    b.n .L_08015c38                      @ 0x08015BA8
.L_08015baa:
    ldr.n r1, .L_lit_08015d0c            @ 0x08015BAA | HW/Fixed: DMA1 Channel 5 CTRL (SSD1306 SPI2 TX) (0x40020058)
    cmp r0, r1                           @ 0x08015BAC
    bne.n .L_08015bbc                    @ 0x08015BAE
    ldr.n r0, .L_lit_08015cfc            @ 0x08015BB0 | HW/Fixed: DMA1 interrupt flag clear register (0x40020004)
    ldr r1, [r0]                         @ 0x08015BB2
    orrs r1, r1, #0xf0000                @ 0x08015BB4
    str r1, [r0]                         @ 0x08015BB8
    b.n .L_08015c38                      @ 0x08015BBA
.L_08015bbc:
    ldr.n r1, .L_lit_08015d10            @ 0x08015BBC | HW/Fixed: DMA1 Channel 6 CTRL (0x4002006C)
    cmp r0, r1                           @ 0x08015BBE
    bne.n .L_08015bce                    @ 0x08015BC0
    ldr.n r0, .L_lit_08015cfc            @ 0x08015BC2 | HW/Fixed: DMA1 interrupt flag clear register (0x40020004)
    ldr r1, [r0]                         @ 0x08015BC4
    orrs r1, r1, #0xf00000               @ 0x08015BC6
    str r1, [r0]                         @ 0x08015BCA
    b.n .L_08015c38                      @ 0x08015BCC
.L_08015bce:
    ldr.n r1, .L_lit_08015d14            @ 0x08015BCE | HW/Fixed: DMA1 Channel 7 CTRL (0x40020080)
    cmp r0, r1                           @ 0x08015BD0
    bne.n .L_08015be0                    @ 0x08015BD2
    ldr.n r0, .L_lit_08015cfc            @ 0x08015BD4 | HW/Fixed: DMA1 interrupt flag clear register (0x40020004)
    ldr r1, [r0]                         @ 0x08015BD6
    orrs r1, r1, #0xf000000              @ 0x08015BD8
    str r1, [r0]                         @ 0x08015BDC
    b.n .L_08015c38                      @ 0x08015BDE
.L_08015be0:
    ldr.n r1, .L_lit_08015d18            @ 0x08015BE0 | HW/Fixed: DMA2 Channel 1 CTRL (0x40020408)
    cmp r0, r1                           @ 0x08015BE2
    bne.n .L_08015bf2                    @ 0x08015BE4
    ldr.n r0, .L_lit_08015d1c            @ 0x08015BE6 | HW/Fixed: DMA2 interrupt clear (0x40020404)
    ldr r1, [r0]                         @ 0x08015BE8
    orrs r1, r1, #0xf                    @ 0x08015BEA
    str r1, [r0]                         @ 0x08015BEE
    b.n .L_08015c38                      @ 0x08015BF0
.L_08015bf2:
    ldr.n r1, .L_lit_08015d20            @ 0x08015BF2 | HW/Fixed: DMA2 Channel 2 CTRL (0x4002041C)
    cmp r0, r1                           @ 0x08015BF4
    bne.n .L_08015c04                    @ 0x08015BF6
    ldr.n r0, .L_lit_08015d1c            @ 0x08015BF8 | HW/Fixed: DMA2 interrupt clear (0x40020404)
    ldr r1, [r0]                         @ 0x08015BFA
    orrs r1, r1, #0xf0                   @ 0x08015BFC
    str r1, [r0]                         @ 0x08015C00
    b.n .L_08015c38                      @ 0x08015C02
.L_08015c04:
    ldr.n r1, .L_lit_08015d24            @ 0x08015C04 | HW/Fixed: DMA2 Channel 3 CTRL (0x40020430)
    cmp r0, r1                           @ 0x08015C06
    bne.n .L_08015c16                    @ 0x08015C08
    ldr.n r0, .L_lit_08015d1c            @ 0x08015C0A | HW/Fixed: DMA2 interrupt clear (0x40020404)
    ldr r1, [r0]                         @ 0x08015C0C
    orrs r1, r1, #0xf00                  @ 0x08015C0E
    str r1, [r0]                         @ 0x08015C12
    b.n .L_08015c38                      @ 0x08015C14
.L_08015c16:
    ldr.n r1, .L_lit_08015d28            @ 0x08015C16 | HW/Fixed: DMA2 Channel 4 CTRL (0x40020444)
    cmp r0, r1                           @ 0x08015C18
    bne.n .L_08015c28                    @ 0x08015C1A
    ldr.n r0, .L_lit_08015d1c            @ 0x08015C1C | HW/Fixed: DMA2 interrupt clear (0x40020404)
    ldr r1, [r0]                         @ 0x08015C1E
    orrs r1, r1, #0xf000                 @ 0x08015C20
    str r1, [r0]                         @ 0x08015C24
    b.n .L_08015c38                      @ 0x08015C26
.L_08015c28:
    ldr.n r1, .L_lit_08015d2c            @ 0x08015C28 | HW/Fixed: DMA2 Channel 5 CTRL (0x40020458)
    cmp r0, r1                           @ 0x08015C2A
    bne.n .L_08015c38                    @ 0x08015C2C
    ldr.n r0, .L_lit_08015d1c            @ 0x08015C2E | HW/Fixed: DMA2 interrupt clear (0x40020404)
    ldr r1, [r0]                         @ 0x08015C30
    orrs r1, r1, #0xf0000                @ 0x08015C32
    str r1, [r0]                         @ 0x08015C36
.L_08015c38:
    bx lr                                @ 0x08015C38

@ ---- dma_channel_init (stock 0x08015C3A) ----
@ Configure DMA channel control, transfer count & addresses
.global dma_channel_init
.thumb_func
dma_channel_init:
    push {r4}                            @ 0x08015C3A
    movs r2, #0                          @ 0x08015C3C
    ldr r3, [r0]                         @ 0x08015C3E
    bfc r3, #4, #0xb                     @ 0x08015C40
    ldr r4, [r1, #8]                     @ 0x08015C44
    ldr r2, [r1, #0x20]                  @ 0x08015C46
    orrs r4, r2                          @ 0x08015C48
    ldr r2, [r1, #0x10]                  @ 0x08015C4A
    orrs r4, r2                          @ 0x08015C4C
    ldr r2, [r1, #0x14]                  @ 0x08015C4E
    orrs r4, r2                          @ 0x08015C50
    ldr r2, [r1, #0x18]                  @ 0x08015C52
    orrs r4, r2                          @ 0x08015C54
    ldr r2, [r1, #0x1c]                  @ 0x08015C56
    orrs r4, r2                          @ 0x08015C58
    ldr r2, [r1, #0x24]                  @ 0x08015C5A
    orrs r4, r2                          @ 0x08015C5C
    ldr r2, [r1, #0x28]                  @ 0x08015C5E
    orrs r4, r2                          @ 0x08015C60
    orrs r3, r4                          @ 0x08015C62
    str r3, [r0]                         @ 0x08015C64
    ldr r2, [r1, #0xc]                   @ 0x08015C66
    str r2, [r0, #4]                     @ 0x08015C68
    ldr r2, [r1]                         @ 0x08015C6A
    str r2, [r0, #8]                     @ 0x08015C6C
    ldr r1, [r1, #4]                     @ 0x08015C6E
    str r1, [r0, #0xc]                   @ 0x08015C70
    pop {r4}                             @ 0x08015C72
    bx lr                                @ 0x08015C74
@ [v31-audit] fn_08015c76: AT32 StdPeriph dma_default_para_init (46 B): fills default dma_init_type struct.
.global fn_08015c76
.thumb_func
fn_08015c76:
    movs r1, #0                          @ 0x08015C76
    str r1, [r0]                         @ 0x08015C78
    movs r1, #0                          @ 0x08015C7A
    str r1, [r0, #4]                     @ 0x08015C7C
    movs r1, #0                          @ 0x08015C7E
    str r1, [r0, #8]                     @ 0x08015C80
    movs r1, #0                          @ 0x08015C82
    str r1, [r0, #0xc]                   @ 0x08015C84
    movs r1, #0                          @ 0x08015C86
    str r1, [r0, #0x10]                  @ 0x08015C88
    movs r1, #0                          @ 0x08015C8A
    str r1, [r0, #0x14]                  @ 0x08015C8C
    movs r1, #0                          @ 0x08015C8E
    str r1, [r0, #0x18]                  @ 0x08015C90
    movs r1, #0                          @ 0x08015C92
    str r1, [r0, #0x1c]                  @ 0x08015C94
    movs r1, #0                          @ 0x08015C96
    str r1, [r0, #0x20]                  @ 0x08015C98
    movs r1, #0                          @ 0x08015C9A
    str r1, [r0, #0x24]                  @ 0x08015C9C
    movs r1, #0                          @ 0x08015C9E
    str r1, [r0, #0x28]                  @ 0x08015CA0
    bx lr                                @ 0x08015CA2

@ ---- dma_channel_enable (stock 0x08015CA4) ----
@ Enable or disable a DMA channel
.global dma_channel_enable
.thumb_func
dma_channel_enable:
    uxtb r1, r1                          @ 0x08015CA4
    cmp r1, #0                           @ 0x08015CA6
    beq.n .L_08015cb4                    @ 0x08015CA8
    ldr r1, [r0]                         @ 0x08015CAA
    orrs r1, r1, #1                      @ 0x08015CAC
    str r1, [r0]                         @ 0x08015CB0
    b.n .L_08015cbe                      @ 0x08015CB2
.L_08015cb4:
    ldr r2, [r0]                         @ 0x08015CB4
    movw r1, #0xfffe                     @ 0x08015CB6
    ands r2, r1                          @ 0x08015CBA
    str r2, [r0]                         @ 0x08015CBC
.L_08015cbe:
    bx lr                                @ 0x08015CBE
@ [v31-audit] fn_08015cc0: AT32 StdPeriph dma_data_number_set (6 B): writes DMA_Ch->dtcnt.
.global fn_08015cc0
.thumb_func
fn_08015cc0:
    uxth r1, r1                          @ 0x08015CC0
    str r1, [r0, #4]                     @ 0x08015CC2
    bx lr                                @ 0x08015CC4
@ [v31-audit] fn_08015cc6: AT32 StdPeriph dma_flag_get (32 B): tests flag bitmask in DMA1/DMA2 STS.
.global fn_08015cc6
.thumb_func
fn_08015cc6:
    movs r1, #0                          @ 0x08015CC6
    movs r1, #0                          @ 0x08015CC8
    lsls r1, r0, #3                      @ 0x08015CCA
    bpl.n .L_08015cd4                    @ 0x08015CCC
    ldr.n r1, .L_lit_08015d30            @ 0x08015CCE | HW/Fixed: DMA2 interrupt status (0x40020400)
    ldr r1, [r1]                         @ 0x08015CD0
    b.n .L_08015cd8                      @ 0x08015CD2
.L_08015cd4:
    ldr.n r1, .L_lit_08015d34            @ 0x08015CD4 | HW/Fixed: DMA1 interrupt status register (TC1=0x2, TC3=0x200, TC4=0x2000, TC5=0x20000) (0x40020000)
    ldr r1, [r1]                         @ 0x08015CD6
.L_08015cd8:
    tst r1, r0                           @ 0x08015CD8
    beq.n .L_08015ce0                    @ 0x08015CDA
    movs r0, #1                          @ 0x08015CDC
    b.n .L_08015ce2                      @ 0x08015CDE
.L_08015ce0:
    movs r0, #0                          @ 0x08015CE0
.L_08015ce2:
    uxtb r0, r0                          @ 0x08015CE2
    bx lr                                @ 0x08015CE4
@ [v31-audit] fn_08015ce6: AT32 StdPeriph dma_flag_clear (80 B): clears flag bitmask in DMA1/DMA2 CLR.
.global fn_08015ce6
.thumb_func
fn_08015ce6:
    lsls r1, r0, #3                      @ 0x08015CE6
    bpl.n .L_08015cf0                    @ 0x08015CE8
    ldr.n r1, .L_lit_08015d1c            @ 0x08015CEA | HW/Fixed: DMA2 interrupt clear (0x40020404)
    str r0, [r1]                         @ 0x08015CEC
    b.n .L_08015cf4                      @ 0x08015CEE
.L_08015cf0:
    ldr.n r1, .L_lit_08015cfc            @ 0x08015CF0 | HW/Fixed: DMA1 interrupt flag clear register (0x40020004)
    str r0, [r1]                         @ 0x08015CF2
.L_08015cf4:
    bx lr                                @ 0x08015CF4
    .p2alignw 2, 0x0000         @ align pool/data to 4 bytes
.L_lit_08015cf8:
    .word HW_DMA1_CH1_CTRL          @ HW/Fixed: DMA1 Channel 1 CTRL (ADC1 -> RAM_ADC_DMA_RAW) (0x40020008)
.L_lit_08015cfc:
    .word HW_DMA1_CLR               @ HW/Fixed: DMA1 interrupt flag clear register (0x40020004)
.L_lit_08015d00:
    .word HW_DMA1_CH2_CTRL          @ HW/Fixed: DMA1 Channel 2 CTRL (0x4002001C)
.L_lit_08015d04:
    .word HW_DMA1_CH3_CTRL          @ HW/Fixed: DMA1 Channel 3 CTRL (LED PWM SPI1 TX) (0x40020030)
.L_lit_08015d08:
    .word HW_DMA1_CH4_CTRL          @ HW/Fixed: DMA1 Channel 4 CTRL (SAM2635 USART1 TX) (0x40020044)
.L_lit_08015d0c:
    .word HW_DMA1_CH5_CTRL          @ HW/Fixed: DMA1 Channel 5 CTRL (SSD1306 SPI2 TX) (0x40020058)
.L_lit_08015d10:
    .word HW_DMA1_CH6_CTRL          @ HW/Fixed: DMA1 Channel 6 CTRL (0x4002006C)
.L_lit_08015d14:
    .word HW_DMA1_CH7_CTRL          @ HW/Fixed: DMA1 Channel 7 CTRL (0x40020080)
.L_lit_08015d18:
    .word HW_DMA2_CH1_CTRL          @ HW/Fixed: DMA2 Channel 1 CTRL (0x40020408)
.L_lit_08015d1c:
    .word HW_DMA2_CLR               @ HW/Fixed: DMA2 interrupt clear (0x40020404)
.L_lit_08015d20:
    .word HW_DMA2_CH2_CTRL          @ HW/Fixed: DMA2 Channel 2 CTRL (0x4002041C)
.L_lit_08015d24:
    .word HW_DMA2_CH3_CTRL          @ HW/Fixed: DMA2 Channel 3 CTRL (0x40020430)
.L_lit_08015d28:
    .word HW_DMA2_CH4_CTRL          @ HW/Fixed: DMA2 Channel 4 CTRL (0x40020444)
.L_lit_08015d2c:
    .word HW_DMA2_CH5_CTRL          @ HW/Fixed: DMA2 Channel 5 CTRL (0x40020458)
.L_lit_08015d30:
    .word HW_DMA2_STS               @ HW/Fixed: DMA2 interrupt status (0x40020400)
.L_lit_08015d34:
    .word HW_DMA1_STS               @ HW/Fixed: DMA1 interrupt status register (TC1=0x2, TC3=0x200, TC4=0x2000, TC5=0x20000) (0x40020000)
@ [v31-audit] fn_08015d38: AT32 StdPeriph spi_init (92 B): configures SPIx CTRL1 and clears I2SCTRL.
.global fn_08015d38
.thumb_func
fn_08015d38:
    push {r4}                            @ 0x08015D38
    movs r2, #0                          @ 0x08015D3A
    ldrh r3, [r0]                        @ 0x08015D3C
    ands r3, r3, #0x3040                 @ 0x08015D3E
    ldrh r2, [r1, #0xc]                  @ 0x08015D42
    lsls r2, r2, #0x10                   @ 0x08015D44
    bpl.n .L_08015d52                    @ 0x08015D46
    ldrh r2, [r0, #4]                    @ 0x08015D48
    orrs r2, r2, #0x100                  @ 0x08015D4A
    strh r2, [r0, #4]                    @ 0x08015D4E
    b.n .L_08015d5c                      @ 0x08015D50
.L_08015d52:
    ldrh r4, [r0, #4]                    @ 0x08015D52
    movw r2, #0xfeff                     @ 0x08015D54
    ands r4, r2                          @ 0x08015D58
    strh r4, [r0, #4]                    @ 0x08015D5A
.L_08015d5c:
    ldrh r4, [r1]                        @ 0x08015D5C
    ldrh r2, [r1, #2]                    @ 0x08015D5E
    orrs r4, r2                          @ 0x08015D60
    ldrh r2, [r1, #4]                    @ 0x08015D62
    orrs r4, r2                          @ 0x08015D64
    ldrh r2, [r1, #6]                    @ 0x08015D66
    orrs r4, r2                          @ 0x08015D68
    ldrh r2, [r1, #8]                    @ 0x08015D6A
    orrs r4, r2                          @ 0x08015D6C
    ldrh r2, [r1, #0xa]                  @ 0x08015D6E
    orrs r4, r2                          @ 0x08015D70
    ldrh r2, [r1, #0xc]                  @ 0x08015D72
    lsls r2, r2, #0x11                   @ 0x08015D74
    lsrs r2, r2, #0x11                   @ 0x08015D76
    orrs r4, r2                          @ 0x08015D78
    ldrh r2, [r1, #0xe]                  @ 0x08015D7A
    orrs r4, r2                          @ 0x08015D7C
    orrs r3, r4                          @ 0x08015D7E
    strh r3, [r0]                        @ 0x08015D80
    ldrh r3, [r0, #0x1c]                 @ 0x08015D82
    movw r2, #0xf7ff                     @ 0x08015D84
    ands r3, r2                          @ 0x08015D88
    strh r3, [r0, #0x1c]                 @ 0x08015D8A
    ldrh r1, [r1, #0x10]                 @ 0x08015D8C
    strh r1, [r0, #0x10]                 @ 0x08015D8E
    pop {r4}                             @ 0x08015D90
    bx lr                                @ 0x08015D92
@ [v31-audit] fn_08015d94: AT32 StdPeriph spi_default_para_init (38 B): fills default spi_init_type struct.
.global fn_08015d94
.thumb_func
fn_08015d94:
    movs r1, #0                          @ 0x08015D94
    strh r1, [r0]                        @ 0x08015D96
    movs r1, #0                          @ 0x08015D98
    strh r1, [r0, #2]                    @ 0x08015D9A
    movs r1, #0                          @ 0x08015D9C
    strh r1, [r0, #4]                    @ 0x08015D9E
    movs r1, #0                          @ 0x08015DA0
    strh r1, [r0, #6]                    @ 0x08015DA2
    movs r1, #0                          @ 0x08015DA4
    strh r1, [r0, #8]                    @ 0x08015DA6
    movs r1, #0                          @ 0x08015DA8
    strh r1, [r0, #0xa]                  @ 0x08015DAA
    movs r1, #0                          @ 0x08015DAC
    strh r1, [r0, #0xc]                  @ 0x08015DAE
    movs r1, #0                          @ 0x08015DB0
    strh r1, [r0, #0xe]                  @ 0x08015DB2
    movs r1, #7                          @ 0x08015DB4
    strh r1, [r0, #0x10]                 @ 0x08015DB6
    bx lr                                @ 0x08015DB8
@ [v31-audit] fn_08015dba: AT32 StdPeriph spi_enable (28 B): sets/clears SPI_CTRL1_SPIEN.
.global fn_08015dba
.thumb_func
fn_08015dba:
    uxtb r1, r1                          @ 0x08015DBA
    cmp r1, #0                           @ 0x08015DBC
    beq.n .L_08015dca                    @ 0x08015DBE
    ldrh r1, [r0]                        @ 0x08015DC0
    orrs r1, r1, #0x40                   @ 0x08015DC2
    strh r1, [r0]                        @ 0x08015DC6
    b.n .L_08015dd4                      @ 0x08015DC8
.L_08015dca:
    ldrh r2, [r0]                        @ 0x08015DCA
    movw r1, #0xffbf                     @ 0x08015DCC
    ands r2, r1                          @ 0x08015DD0
    strh r2, [r0]                        @ 0x08015DD2
.L_08015dd4:
    bx lr                                @ 0x08015DD4
@ [v31-audit] fn_08015dd6: AT32 StdPeriph spi_i2s_dma_transmitter_enable (24 B): sets/clears SPI_CTRL2_DMATEN.
.global fn_08015dd6
.thumb_func
fn_08015dd6:
    uxtb r2, r2                          @ 0x08015DD6
    cmp r2, #0                           @ 0x08015DD8
    beq.n .L_08015de4                    @ 0x08015DDA
    ldrh r2, [r0, #4]                    @ 0x08015DDC
    orrs r1, r2                          @ 0x08015DDE
    strh r1, [r0, #4]                    @ 0x08015DE0
    b.n .L_08015dec                      @ 0x08015DE2
.L_08015de4:
    ldrh r2, [r0, #4]                    @ 0x08015DE4
    bics.w r1, r2, r1                    @ 0x08015DE6
    strh r1, [r0, #4]                    @ 0x08015DEA
.L_08015dec:
    bx lr                                @ 0x08015DEC
@ [v31-audit] fn_08015dee: AT32 StdPeriph spi_i2s_data_transmit (4 B): writes halfword to SPIx->dt.
.global fn_08015dee
.thumb_func
fn_08015dee:
    strh r1, [r0, #0xc]                  @ 0x08015DEE
    bx lr                                @ 0x08015DF0
@ [v31-audit] fn_08015df2: AT32 StdPeriph spi_i2s_flag_get (18 B): tests flag in SPIx->sts.
.global fn_08015df2
.thumb_func
fn_08015df2:
    movs r2, #0                          @ 0x08015DF2
    ldrh r0, [r0, #8]                    @ 0x08015DF4
    tst r0, r1                           @ 0x08015DF6
    beq.n .L_08015dfe                    @ 0x08015DF8
    movs r0, #1                          @ 0x08015DFA
    b.n .L_08015e00                      @ 0x08015DFC
.L_08015dfe:
    movs r0, #0                          @ 0x08015DFE
.L_08015e00:
    uxtb r0, r0                          @ 0x08015E00
    bx lr                                @ 0x08015E02
@ fn_08015e04 (__aeabi_idiv0, 4 B) removed in v00.31 (K3): sole caller fn_0800e4e0 removed

@ ---- oled_spi2_hw_init (stock 0x08015E08) ----
@ Configure GPIOB/SPI2 pins & clocked 3 MHz master for SSD1306
.global oled_spi2_hw_init
.thumb_func
oled_spi2_hw_init:
    push {r4, r5, r6, lr}                @ 0x08015E08
    movs r4, r0                          @ 0x08015E0A
    ldr.w r5, .L_lit_08016528            @ 0x08015E0C | HW/Fixed: GPIOB (PB0..2 Mux, PB3..5 SPI1 LEDs, PB6..7 USART1, PB8..9 BtnCols, PB10..15 OLED/SRCLR) (0x40010C00)
    mov.w r1, #0x4000                    @ 0x08015E10
    movs r0, r5                          @ 0x08015E14
    bl fn_0800c448                       @ 0x08015E16
    mov.w r1, #0x1000                    @ 0x08015E1A
    movs r0, r5                          @ 0x08015E1E
    bl fn_0800c448                       @ 0x08015E20
.L_08015e24:
    ldr.w r6, .L_lit_0801652c            @ 0x08015E24 | HW/Fixed: SPI2 base (OLED SSD1306 3 MHz TX) (0x40003800)
    movs r1, #2                          @ 0x08015E28
    movs r0, r6                          @ 0x08015E2A
    bl fn_08015df2                       @ 0x08015E2C
    cmp r0, #0                           @ 0x08015E30
    beq.n .L_08015e24                    @ 0x08015E32
    uxtb r4, r4                          @ 0x08015E34
    movs r1, r4                          @ 0x08015E36
    uxth r1, r1                          @ 0x08015E38
    movs r0, r6                          @ 0x08015E3A
    bl fn_08015dee                       @ 0x08015E3C
.L_08015e40:
    movs r1, #0x80                       @ 0x08015E40
    movs r0, r6                          @ 0x08015E42
    bl fn_08015df2                       @ 0x08015E44
    cmp r0, #1                           @ 0x08015E48
    beq.n .L_08015e40                    @ 0x08015E4A
    mov.w r1, #0x1000                    @ 0x08015E4C
    movs r0, r5                          @ 0x08015E50
    bl fn_0800c442                       @ 0x08015E52
    pop {r4, r5, r6, pc}                 @ 0x08015E56

@ ---- oled_init (stock 0x08015E58) ----
@ Full SSD1306 startup sequence, GPIO/SPI2/DMA1_Ch5 init (called by main)
.global oled_init
.thumb_func
oled_init:
    push.w {r3, r4, r5, r6, r7, r8, sb, lr} @ 0x08015E58
    ldr.w r4, .L_lit_08016530            @ 0x08015E5C | SRAM: SSD1306 SPI2 DMA FSM state (0=idle, 2=2s origin cmd, 4=wait cmd TC5, etc.) (0x20003FF5)
    movs r0, #0                          @ 0x08015E60
    strb r0, [r4]                        @ 0x08015E62
    ldr.w r6, .L_lit_08016528            @ 0x08015E64 | HW/Fixed: GPIOB (PB0..2 Mux, PB3..5 SPI1 LEDs, PB6..7 USART1, PB8..9 BtnCols, PB10..15 OLED/SRCLR) (0x40010C00)
    mov.w r1, #0x400                     @ 0x08015E68
    movs r0, r6                          @ 0x08015E6C
    bl fn_0800c448                       @ 0x08015E6E
    ldr.w r5, .L_lit_08016534            @ 0x08015E72 | SRAM: Monotonic 50 kHz (20 us) tick counter incremented in SysTick_Handler (0x20003F20)
    ldrd r0, r1, [r5]                    @ 0x08015E76
.L_08015e7a:
    movs r2, r0                          @ 0x08015E7A
    movs r3, r1                          @ 0x08015E7C
    ldrd r8, sb, [r5]                    @ 0x08015E7E
    subs.w r2, r8, r2                    @ 0x08015E82
    sbcs.w r3, sb, r3                    @ 0x08015E86
    cmp r3, #0                           @ 0x08015E8A
    blo.n .L_08015e7a                    @ 0x08015E8C
    bhi.n .L_08015e94                    @ 0x08015E8E
    cmp r2, #0x65                        @ 0x08015E90
    blo.n .L_08015e7a                    @ 0x08015E92
.L_08015e94:
    mov.w r1, #0x400                     @ 0x08015E94
    movs r0, r6                          @ 0x08015E98
    bl fn_0800c442                       @ 0x08015E9A
    ldrd r0, r1, [r5]                    @ 0x08015E9E
.L_08015ea2:
    movs r2, r0                          @ 0x08015EA2
    movs r3, r1                          @ 0x08015EA4
    ldrd r6, r7, [r5]                    @ 0x08015EA6
    subs r2, r6, r2                      @ 0x08015EAA
    sbcs.w r3, r7, r3                    @ 0x08015EAC
    cmp r3, #0                           @ 0x08015EB0
    blo.n .L_08015ea2                    @ 0x08015EB2
    bhi.n .L_08015eba                    @ 0x08015EB4
    cmp r2, #0x65                        @ 0x08015EB6
    blo.n .L_08015ea2                    @ 0x08015EB8
.L_08015eba:
    movs r0, #0xae                       @ 0x08015EBA
    bl oled_spi2_hw_init                 @ 0x08015EBC | Configure GPIOB/SPI2 pins & clocked 3 MHz master for SS
    movs r0, #0                          @ 0x08015EC0
    bl oled_spi2_hw_init                 @ 0x08015EC2 | Configure GPIOB/SPI2 pins & clocked 3 MHz master for SS
    movs r0, #0x10                       @ 0x08015EC6
    bl oled_spi2_hw_init                 @ 0x08015EC8 | Configure GPIOB/SPI2 pins & clocked 3 MHz master for SS
    movs r0, #0x40                       @ 0x08015ECC
    bl oled_spi2_hw_init                 @ 0x08015ECE | Configure GPIOB/SPI2 pins & clocked 3 MHz master for SS
    movs r0, #0x81                       @ 0x08015ED2
    bl oled_spi2_hw_init                 @ 0x08015ED4 | Configure GPIOB/SPI2 pins & clocked 3 MHz master for SS
    ldr.w r6, .L_lit_08016538            @ 0x08015ED8 | SRAM: OLED boot initialization active flag (0x2000042F)
    ldrb r0, [r6]                        @ 0x08015EDC
    cmp r0, #1                           @ 0x08015EDE
    bne.n .L_08015eea                    @ 0x08015EE0
    movs r0, #0x9f                       @ 0x08015EE2
    bl oled_spi2_hw_init                 @ 0x08015EE4 | Configure GPIOB/SPI2 pins & clocked 3 MHz master for SS
    b.n .L_08015ef0                      @ 0x08015EE8
.L_08015eea:
    movs r0, #0xcf                       @ 0x08015EEA
    bl oled_spi2_hw_init                 @ 0x08015EEC | Configure GPIOB/SPI2 pins & clocked 3 MHz master for SS
.L_08015ef0:
    movs r0, #0xa6                       @ 0x08015EF0
    bl oled_spi2_hw_init                 @ 0x08015EF2 | Configure GPIOB/SPI2 pins & clocked 3 MHz master for SS
    movs r0, #0xa4                       @ 0x08015EF6
    bl oled_spi2_hw_init                 @ 0x08015EF8 | Configure GPIOB/SPI2 pins & clocked 3 MHz master for SS
    movs r0, #0xa8                       @ 0x08015EFC
    bl oled_spi2_hw_init                 @ 0x08015EFE | Configure GPIOB/SPI2 pins & clocked 3 MHz master for SS
    movs r0, #0x3f                       @ 0x08015F02
    bl oled_spi2_hw_init                 @ 0x08015F04 | Configure GPIOB/SPI2 pins & clocked 3 MHz master for SS
    movs r0, #0xd3                       @ 0x08015F08
    bl oled_spi2_hw_init                 @ 0x08015F0A | Configure GPIOB/SPI2 pins & clocked 3 MHz master for SS
    movs r0, #0                          @ 0x08015F0E
    bl oled_spi2_hw_init                 @ 0x08015F10 | Configure GPIOB/SPI2 pins & clocked 3 MHz master for SS
    movs r0, #0xd5                       @ 0x08015F14
    bl oled_spi2_hw_init                 @ 0x08015F16 | Configure GPIOB/SPI2 pins & clocked 3 MHz master for SS
    movs r0, #0x80                       @ 0x08015F1A
    bl oled_spi2_hw_init                 @ 0x08015F1C | Configure GPIOB/SPI2 pins & clocked 3 MHz master for SS
    movs r0, #0xd9                       @ 0x08015F20
    bl oled_spi2_hw_init                 @ 0x08015F22 | Configure GPIOB/SPI2 pins & clocked 3 MHz master for SS
    ldrb r0, [r6]                        @ 0x08015F26
    cmp r0, #1                           @ 0x08015F28
    bne.n .L_08015f34                    @ 0x08015F2A
    movs r0, #0x22                       @ 0x08015F2C
    bl oled_spi2_hw_init                 @ 0x08015F2E | Configure GPIOB/SPI2 pins & clocked 3 MHz master for SS
    b.n .L_08015f3a                      @ 0x08015F32
.L_08015f34:
    movs r0, #0xf1                       @ 0x08015F34
    bl oled_spi2_hw_init                 @ 0x08015F36 | Configure GPIOB/SPI2 pins & clocked 3 MHz master for SS
.L_08015f3a:
    movs r0, #0xda                       @ 0x08015F3A
    bl oled_spi2_hw_init                 @ 0x08015F3C | Configure GPIOB/SPI2 pins & clocked 3 MHz master for SS
    movs r0, #2                          @ 0x08015F40
    bl oled_spi2_hw_init                 @ 0x08015F42 | Configure GPIOB/SPI2 pins & clocked 3 MHz master for SS
    movs r0, #0xdb                       @ 0x08015F46
    bl oled_spi2_hw_init                 @ 0x08015F48 | Configure GPIOB/SPI2 pins & clocked 3 MHz master for SS
    movs r0, #0x20                       @ 0x08015F4C
    bl oled_spi2_hw_init                 @ 0x08015F4E | Configure GPIOB/SPI2 pins & clocked 3 MHz master for SS
    movs r0, #0x20                       @ 0x08015F52
    bl oled_spi2_hw_init                 @ 0x08015F54 | Configure GPIOB/SPI2 pins & clocked 3 MHz master for SS
    movs r0, #0                          @ 0x08015F58
    bl oled_spi2_hw_init                 @ 0x08015F5A | Configure GPIOB/SPI2 pins & clocked 3 MHz master for SS
    movs r0, #0xa0                       @ 0x08015F5E
    bl oled_spi2_hw_init                 @ 0x08015F60 | Configure GPIOB/SPI2 pins & clocked 3 MHz master for SS
    movs r0, #0xc0                       @ 0x08015F64
    bl oled_spi2_hw_init                 @ 0x08015F66 | Configure GPIOB/SPI2 pins & clocked 3 MHz master for SS
    movs r0, #0x8d                       @ 0x08015F6A
    bl oled_spi2_hw_init                 @ 0x08015F6C | Configure GPIOB/SPI2 pins & clocked 3 MHz master for SS
    ldrb r0, [r6]                        @ 0x08015F70
    cmp r0, #1                           @ 0x08015F72
    bne.n .L_08015f7e                    @ 0x08015F74
    movs r0, #0x10                       @ 0x08015F76
    bl oled_spi2_hw_init                 @ 0x08015F78 | Configure GPIOB/SPI2 pins & clocked 3 MHz master for SS
    b.n .L_08015f84                      @ 0x08015F7C
.L_08015f7e:
    movs r0, #0x14                       @ 0x08015F7E
    bl oled_spi2_hw_init                 @ 0x08015F80 | Configure GPIOB/SPI2 pins & clocked 3 MHz master for SS
.L_08015f84:
    movs r0, #0xaf                       @ 0x08015F84
    bl oled_spi2_hw_init                 @ 0x08015F86 | Configure GPIOB/SPI2 pins & clocked 3 MHz master for SS
    bl oled_clear_vram                   @ 0x08015F8A | Clear 512 B OLED framebuffer (RAM_OLED_VRAM)
    ldrd r0, r1, [r5]                    @ 0x08015F8E
    ldr.w r2, .L_lit_0801653c            @ 0x08015F92 | SRAM: 10 ms (500 ticks) OLED frame transfer cadence timestamp (0x20003EF0)
    strd r0, r1, [r2]                    @ 0x08015F96
    ldrd r0, r1, [r5]                    @ 0x08015F9A
    ldr.w r2, .L_lit_08016540            @ 0x08015F9E | SRAM: 2.0 s (0x186A1 ticks) OLED origin command DMA resync timestamp (0x20003EF8)
    strd r0, r1, [r2]                    @ 0x08015FA2
    movs r0, #2                          @ 0x08015FA6
    strb r0, [r4]                        @ 0x08015FA8
    pop.w {r0, r4, r5, r6, r7, r8, sb, pc} @ 0x08015FAA

@ ---- oled_dma_fsm_tick (stock 0x08015FAE) ----
@ 10 ms OLED DMA refresh FSM & 2.0 s origin resync from Flash 0x0801BACC
.global oled_dma_fsm_tick
.thumb_func
oled_dma_fsm_tick:
    push {r3, r4, r5, r6, r7, lr}        @ 0x08015FAE
    ldr.w r4, .L_lit_08016530            @ 0x08015FB0 | SRAM: SSD1306 SPI2 DMA FSM state (0=idle, 2=2s origin cmd, 4=wait cmd TC5, etc.) (0x20003FF5)
    ldrb r0, [r4]                        @ 0x08015FB4
    cmp r0, #1                           @ 0x08015FB6
    beq.n .L_08015fca                    @ 0x08015FB8
    blo.w .L_080160e4                    @ 0x08015FBA
    cmp r0, #3                           @ 0x08015FBE
    beq.n .L_0801606a                    @ 0x08015FC0
    blo.n .L_0801602e                    @ 0x08015FC2
    cmp r0, #4                           @ 0x08015FC4
    beq.n .L_080160a8                    @ 0x08015FC6
    b.n .L_080160e4                      @ 0x08015FC8
.L_08015fca:
    ldr.w r1, .L_lit_0801653c            @ 0x08015FCA | SRAM: 10 ms (500 ticks) OLED frame transfer cadence timestamp (0x20003EF0)
    ldrd r2, r3, [r1]                    @ 0x08015FCE
    ldr.w r0, .L_lit_08016534            @ 0x08015FD2 | SRAM: Monotonic 50 kHz (20 us) tick counter incremented in SysTick_Handler (0x20003F20)
    ldrd r6, r7, [r0]                    @ 0x08015FD6
    subs r2, r6, r2                      @ 0x08015FDA
    sbcs.w r3, r7, r3                    @ 0x08015FDC
    ldr.w r6, .L_lit_08016544            @ 0x08015FE0
    movs r7, #0                          @ 0x08015FE4
    cmp r3, r7                           @ 0x08015FE6
    blo.n .L_08015ffe                    @ 0x08015FE8
    bhi.n .L_08015ff0                    @ 0x08015FEA
    cmp r2, r6                           @ 0x08015FEC
    blo.n .L_08015ffe                    @ 0x08015FEE
.L_08015ff0:
    ldrd r2, r3, [r0]                    @ 0x08015FF0
    strd r2, r3, [r1]                    @ 0x08015FF4
    movs r0, #2                          @ 0x08015FF8
    strb r0, [r4]                        @ 0x08015FFA
    b.n .L_0801602c                      @ 0x08015FFC
.L_08015ffe:
    ldr.w r1, .L_lit_08016540            @ 0x08015FFE | SRAM: 2.0 s (0x186A1 ticks) OLED origin command DMA resync timestamp (0x20003EF8)
    ldrd r2, r3, [r1]                    @ 0x08016002
    ldrd r6, r7, [r0]                    @ 0x08016006
    subs r2, r6, r2                      @ 0x0801600A
    sbcs.w r3, r7, r3                    @ 0x0801600C
    movw r6, #0x1f5                      @ 0x08016010
    movs r7, #0                          @ 0x08016014
    cmp r3, r7                           @ 0x08016016
    blo.n .L_0801602c                    @ 0x08016018
    bhi.n .L_08016020                    @ 0x0801601A
    cmp r2, r6                           @ 0x0801601C
    blo.n .L_0801602c                    @ 0x0801601E
.L_08016020:
    ldrd r2, r3, [r0]                    @ 0x08016020
    strd r2, r3, [r1]                    @ 0x08016024
    movs r0, #3                          @ 0x08016028
    strb r0, [r4]                        @ 0x0801602A
.L_0801602c:
    b.n .L_080160e4                      @ 0x0801602C
.L_0801602e:
    ldr.w r5, .L_lit_08016528            @ 0x0801602E | HW/Fixed: GPIOB (PB0..2 Mux, PB3..5 SPI1 LEDs, PB6..7 USART1, PB8..9 BtnCols, PB10..15 OLED/SRCLR) (0x40010C00)
    mov.w r1, #0x4000                    @ 0x08016032
    movs r0, r5                          @ 0x08016036
    bl fn_0800c448                       @ 0x08016038
    ldr.w r0, .L_lit_08016548            @ 0x0801603C | .rodata -> ro_oled_resync_cmd_2s (0x0801BACC)
    ldr.w r1, .L_lit_0801654c            @ 0x08016040 | HW/Fixed: DMA1 Channel 5 CMADDR (0x40020064)
    str r0, [r1]                         @ 0x08016044
    ldr.w r6, .L_lit_08016550            @ 0x08016046 | HW/Fixed: DMA1 Channel 5 CTRL (SSD1306 SPI2 TX) (0x40020058)
    movs r1, #5                          @ 0x0801604A
    movs r0, r6                          @ 0x0801604C
    bl fn_08015cc0                       @ 0x0801604E
    mov.w r1, #0x1000                    @ 0x08016052
    movs r0, r5                          @ 0x08016056
    bl fn_0800c448                       @ 0x08016058
    movs r1, #1                          @ 0x0801605C
    movs r0, r6                          @ 0x0801605E
    bl dma_channel_enable                @ 0x08016060 | Enable or disable a DMA channel
    movs r0, #4                          @ 0x08016064
    strb r0, [r4]                        @ 0x08016066
    b.n .L_080160e4                      @ 0x08016068
.L_0801606a:
    ldr.w r5, .L_lit_08016528            @ 0x0801606A | HW/Fixed: GPIOB (PB0..2 Mux, PB3..5 SPI1 LEDs, PB6..7 USART1, PB8..9 BtnCols, PB10..15 OLED/SRCLR) (0x40010C00)
    mov.w r1, #0x4000                    @ 0x0801606E
    movs r0, r5                          @ 0x08016072
    bl fn_0800c442                       @ 0x08016074
    ldr.w r0, .L_lit_08016554            @ 0x08016078 | SRAM: SSD1306 128x32 OLED framebuffer (4 pages x 128 columns, LSB top) (0x20002DC0)
    ldr.w r1, .L_lit_0801654c            @ 0x0801607C | HW/Fixed: DMA1 Channel 5 CMADDR (0x40020064)
    str r0, [r1]                         @ 0x08016080
    ldr.w r6, .L_lit_08016550            @ 0x08016082 | HW/Fixed: DMA1 Channel 5 CTRL (SSD1306 SPI2 TX) (0x40020058)
    mov.w r1, #0x200                     @ 0x08016086
    movs r0, r6                          @ 0x0801608A
    bl fn_08015cc0                       @ 0x0801608C
    mov.w r1, #0x1000                    @ 0x08016090
    movs r0, r5                          @ 0x08016094
    bl fn_0800c448                       @ 0x08016096
    movs r1, #1                          @ 0x0801609A
    movs r0, r6                          @ 0x0801609C
    bl dma_channel_enable                @ 0x0801609E | Enable or disable a DMA channel
    movs r0, #4                          @ 0x080160A2
    strb r0, [r4]                        @ 0x080160A4
    b.n .L_080160e4                      @ 0x080160A6
.L_080160a8:
    movs.w r0, #0x20000                  @ 0x080160A8
    bl fn_08015cc6                       @ 0x080160AC
    cmp r0, #1                           @ 0x080160B0
    bne.n .L_080160e4                    @ 0x080160B2
    movs.w r0, #0x20000                  @ 0x080160B4
    bl fn_08015ce6                       @ 0x080160B8
    movs r1, #0                          @ 0x080160BC
    ldr.w r0, .L_lit_08016550            @ 0x080160BE | HW/Fixed: DMA1 Channel 5 CTRL (SSD1306 SPI2 TX) (0x40020058)
    bl dma_channel_enable                @ 0x080160C2 | Enable or disable a DMA channel
.L_080160c6:
    movs r1, #0x80                       @ 0x080160C6
    ldr.w r0, .L_lit_0801652c            @ 0x080160C8 | HW/Fixed: SPI2 base (OLED SSD1306 3 MHz TX) (0x40003800)
    bl fn_08015df2                       @ 0x080160CC
    cmp r0, #1                           @ 0x080160D0
    beq.n .L_080160c6                    @ 0x080160D2
    mov.w r1, #0x1000                    @ 0x080160D4
    ldr.w r0, .L_lit_08016528            @ 0x080160D8 | HW/Fixed: GPIOB (PB0..2 Mux, PB3..5 SPI1 LEDs, PB6..7 USART1, PB8..9 BtnCols, PB10..15 OLED/SRCLR) (0x40010C00)
    bl fn_0800c442                       @ 0x080160DC
    movs r0, #1                          @ 0x080160E0
    strb r0, [r4]                        @ 0x080160E2
.L_080160e4:
    pop {r0, r4, r5, r6, r7, pc}         @ 0x080160E4

@ ---- oled_clear_vram (stock 0x080160E6) ----
@ Clear 512 B OLED framebuffer (RAM_OLED_VRAM)
.global oled_clear_vram
.thumb_func
oled_clear_vram:
    movs r0, #0                          @ 0x080160E6
    b.n .L_080160f8                      @ 0x080160E8
.L_080160ea:
    movs r1, #0                          @ 0x080160EA
    ldr.w r2, .L_lit_08016554            @ 0x080160EC | SRAM: SSD1306 128x32 OLED framebuffer (4 pages x 128 columns, LSB top) (0x20002DC0)
    movs r3, r0                          @ 0x080160F0
    uxth r3, r3                          @ 0x080160F2
    strb r1, [r2, r3]                    @ 0x080160F4
    .inst.n 0x1C40              @ adds r0, r0, #1                  ; 0x080160F6
.L_080160f8:
    movs r1, r0                          @ 0x080160F8
    uxth r1, r1                          @ 0x080160FA
    cmp.w r1, #0x200                     @ 0x080160FC
    blt.n .L_080160ea                    @ 0x08016100
    bx lr                                @ 0x08016102

@ oled_set_pixel (0-caller, Snake removed) removed in v00.31

@ ---- oled_draw_char (stock 0x08016170; v00.31 D4: scroll_offset & multi-page stripped) ----
@ Render 1-page (8px) glyph using Font descriptor; AAPCS (r0=x, r1=y, r2=ch, r3=font, [sp]=ignored)
.global oled_draw_char
.thumb_func
oled_draw_char:
    push {r4, r5, r6, lr}
    uxth r0, r0                          @ x
    uxth r1, r1                          @ y
    lsrs r1, r1, #3                      @ page = y >> 3
    lsls r1, r1, #7                      @ page * 128
    ldr.n r4, .L_lit_08016554            @ RAM_OLED_VRAM
    adds r1, r4, r1                      @ row_ptr = RAM_OLED_VRAM + page * 128
    uxtb r2, r2                          @ ch
    ldrb r4, [r3, #0]                    @ w = font->width (5)
    ldrb r5, [r3, #2]                    @ first_ch (0x20)
    ldrb r6, [r3, #3]                    @ last_ch (0x7E)
    cmp r2, r5
    blo.n .L_odc_blank
    cmp r2, r6
    bhi.n .L_odc_blank
    subs r2, r2, r5
    muls r2, r4, r2                      @ (ch - first) * w
    ldr r6, [r3, #4]                     @ font->bitmap
    adds r6, r6, r2                      @ glyph_ptr
    b.n .L_odc_loop_init
.L_odc_blank:
    movs r6, #0                          @ out-of-range -> clear w+1 columns
.L_odc_loop_init:
    movs r5, #0                          @ col = 0 .. w (inclusive; col==w is 1px gap)
.L_odc_loop:
    cmp r0, #0x80
    bge.n .L_odc_done
    movs r2, #0
    cbz r6, .L_odc_store
    cmp r5, r4
    bhs.n .L_odc_store
    ldrb r2, [r6], #1
.L_odc_store:
    strb r2, [r1, r0]
    adds r0, r0, #1
    adds r5, r5, #1
    cmp r5, r4
    bls.n .L_odc_loop
.L_odc_done:
    pop {r4, r5, r6, pc}

@ ---- oled_draw_string (stock 0x080162F2; v00.31 D4: scroll_offset stripped) ----
@ Render NUL-terminated ASCII string on OLED; AAPCS (r0=x, r1=y, r2=str, r3=font, [sp]=ignored)
.global oled_draw_string
.thumb_func
oled_draw_string:
    push {r3, r4, r5, r6, r7, lr}
    uxth r4, r0                          @ x
    uxth r5, r1                          @ y
    movs r6, r2                          @ s
    movs r7, r3                          @ font
    cmp r5, #0x20
    bge.n .L_ods_done
.L_ods_loop:
    ldrb r2, [r6], #1                    @ ch = *s++
    cbz r2, .L_ods_done
    cmp r4, #0x80
    bge.n .L_ods_done
    movs r0, r4
    movs r1, r5
    movs r3, r7
    bl oled_draw_char
    ldrb r0, [r7, #0]                    @ font->width
    adds r0, r0, #1
    adds r4, r4, r0                      @ x += width + 1
    b.n .L_ods_loop
.L_ods_done:
    pop {r3, r4, r5, r6, r7, pc}

@ ---- oled_draw_bitmap (stock 0x08016384; v00.31 R3: invert==1 blit loop removed) ----
@ Blit raw monochrome bitmap into SSD1306 OLED framebuffer (r0=x, r1=y, r2=bmp, r3=ignored)
.global oled_draw_bitmap
.thumb_func
oled_draw_bitmap:
    push {r4, r5, r6, r7, lr}            @ 0x08016384
    ldrb r4, [r2]                        @ 0x08016386
    ldrb r5, [r2, #1]                    @ 0x08016388
    adds r6, r2, #2                      @ 0x0801638A
    movs r3, #0                          @ 0x08016392
    b.n .L_080163b6                      @ 0x08016394
.L_08016396:
    ldrb.w ip, [r6]                      @ 0x08016396
    strb.w ip, [r7]                      @ 0x0801639A
    .inst.n 0x1C76              @ adds r6, r6, #1                  ; 0x0801639E
    .inst.n 0x1C7F              @ adds r7, r7, #1                  ; 0x080163A0
    .inst.n 0x1C52              @ adds r2, r2, #1                  ; 0x080163A2
.L_080163a4:
    mov ip, r2                           @ 0x080163A4
    mov lr, r4                           @ 0x080163A6
    uxtb.w ip, ip                        @ 0x080163A8
    uxtb.w lr, lr                        @ 0x080163AC
    cmp ip, lr                           @ 0x080163B0
    blo.n .L_08016396                    @ 0x080163B2
    adds r3, #8                          @ 0x080163B4
.L_080163b6:
    movs r2, r3                          @ 0x080163B6
    movs r7, r5                          @ 0x080163B8
    uxtb r2, r2                          @ 0x080163BA
    uxtb r7, r7                          @ 0x080163BC
    cmp r2, r7                           @ 0x080163BE
    bhs.n .L_08016432                    @ 0x080163C0
    movs r2, r3                          @ 0x080163C2
    uxtb r2, r2                          @ 0x080163C4
    uxtah r2, r2, r1                     @ 0x080163C6
    movs r7, #8                          @ 0x080163CA
    sdiv r7, r2, r7                      @ 0x080163CC
    movs r2, #0x80                       @ 0x080163D0
    muls r7, r2, r7                      @ 0x080163D2
    uxtah r2, r7, r0                     @ 0x080163D4
    ldr.n r7, .L_lit_08016554            @ 0x080163D8 | SRAM: SSD1306 128x32 OLED framebuffer (4 pages x 128 columns, LSB top) (0x20002DC0)
    add r7, r2                           @ 0x080163DA
    movs r2, #0                          @ 0x080163DC
    b.n .L_080163a4                      @ 0x080163DE
.L_08016432:
    pop {r4, r5, r6, r7, pc}             @ 0x08016432
@ [v31-audit] fn_08016434: oled_fill_rect_page (44 B): fills horizontal span on single OLED VRAM page with byte pattern.
.global fn_08016434
.thumb_func
fn_08016434:
    push {r4}                            @ 0x08016434
    uxtb r0, r0                          @ 0x08016436
    lsrs r0, r0, #3                      @ 0x08016438
    uxtb r0, r0                          @ 0x0801643A
    movs r1, #0x80                       @ 0x0801643C
    smulbb r0, r0, r1                    @ 0x0801643E
    movs r1, #0                          @ 0x08016442
    b.n .L_08016454                      @ 0x08016444
.L_08016446:
    movs r2, #0                          @ 0x08016446
    ldr.n r3, .L_lit_08016554            @ 0x08016448 | SRAM: SSD1306 128x32 OLED framebuffer (4 pages x 128 columns, LSB top) (0x20002DC0)
    movs r4, r0                          @ 0x0801644A
    uxth r4, r4                          @ 0x0801644C
    strb r2, [r3, r4]                    @ 0x0801644E
    .inst.n 0x1C40              @ adds r0, r0, #1                  ; 0x08016450
    .inst.n 0x1C49              @ adds r1, r1, #1                  ; 0x08016452
.L_08016454:
    movs r2, r1                          @ 0x08016454
    uxth r2, r2                          @ 0x08016456
    cmp r2, #0x80                        @ 0x08016458
    blt.n .L_08016446                    @ 0x0801645A
    pop {r4}                             @ 0x0801645C
    bx lr                                @ 0x0801645E

@ v00.31 (R3): cal_reset_combo_handler (factory OLED burn-in test) removed
    .p2alignw 2, 0x0000         @ align pool/data to 4 bytes
.L_lit_08016528:
    .word HW_GPIOB_BASE             @ HW/Fixed: GPIOB (PB0..2 Mux, PB3..5 SPI1 LEDs, PB6..7 USART1, PB8..9 BtnCols, PB10..15 OLED/SRCLR) (0x40010C00)
.L_lit_0801652c:
    .word HW_SPI2_BASE              @ HW/Fixed: SPI2 base (OLED SSD1306 3 MHz TX) (0x40003800)
.L_lit_08016530:
    .word RAM_OLED_DMA_FSM          @ SRAM: SSD1306 SPI2 DMA FSM state (0=idle, 2=2s origin cmd, 4=wait cmd TC5, etc.) (0x20003FF5)
.L_lit_08016534:
    .word RAM_TICK_20US             @ SRAM: Monotonic 50 kHz (20 us) tick counter incremented in SysTick_Handler (0x20003F20)
.L_lit_08016538:
    .word RAM_OLED_BOOT_DELAY_FLAG  @ SRAM: OLED boot initialization active flag (0x2000042F)
.L_lit_0801653c:
    .word RAM_OLED_REFRESH_TICK     @ SRAM: 10 ms (500 ticks) OLED frame transfer cadence timestamp (0x20003EF0)
.L_lit_08016540:
    .word RAM_OLED_RESYNC_TICK      @ SRAM: 2.0 s (0x186A1 ticks) OLED origin command DMA resync timestamp (0x20003EF8)
.L_lit_08016544:
    .word 0x000186A1                @ 0x000186A1
.L_lit_08016548:
    .word ro_oled_resync_cmd_2s     @ .rodata -> ro_oled_resync_cmd_2s (0x0801BACC)
.L_lit_0801654c:
    .word HW_DMA1_CH5_MADDR         @ HW/Fixed: DMA1 Channel 5 CMADDR (0x40020064)
.L_lit_08016550:
    .word HW_DMA1_CH5_CTRL          @ HW/Fixed: DMA1 Channel 5 CTRL (SSD1306 SPI2 TX) (0x40020058)
.L_lit_08016554:
    .word RAM_OLED_VRAM             @ SRAM: SSD1306 128x32 OLED framebuffer (4 pages x 128 columns, LSB top) (0x20002DC0)
@ [v31-audit] fn_0801655c: IAR runtime __aeabi_memcpy (32 B): byte/alignment-fixup prologue falling through to fn_0801657c.
.global fn_0801655c
.thumb_func
fn_0801655c:
    cbz r2, .L_080165b8                  @ 0x0801655C
    lsls r3, r1, #0x1e                   @ 0x0801655E
    beq.n .L_08016574                    @ 0x08016560
.L_08016562:
    .inst.n 0x1E52              @ subs r2, r2, #1                  ; 0x08016562
    ldrb r3, [r1], #1                    @ 0x08016564
    strb r3, [r0], #1                    @ 0x08016568
    beq.w .L_080165b8                    @ 0x0801656C
    lsls r3, r1, #0x1e                   @ 0x08016570
    bne.n .L_08016562                    @ 0x08016572
.L_08016574:
    lsls r3, r0, #0x1e                   @ 0x08016574
    bne.w .L_080165ba                    @ 0x08016576
    nop                                  @ 0x0801657A
@ [v31-audit] fn_0801657c: IAR runtime __aeabi_memcpy4 (136 B): word-aligned fast memcpy body.
.global fn_0801657c
.thumb_func
fn_0801657c:
    subs r2, #0x10                       @ 0x0801657C
    blo.n .L_08016590                    @ 0x0801657E
    push {r4, r5}                        @ 0x08016580
.L_08016582:
    ldm.w r1!, {r3, r4, r5, ip}          @ 0x08016582
    subs r2, #0x10                       @ 0x08016586
    stm.w r0!, {r3, r4, r5, ip}          @ 0x08016588
    bhs.n .L_08016582                    @ 0x0801658C
    pop {r4, r5}                         @ 0x0801658E
.L_08016590:
    lsls r3, r2, #0x1d                   @ 0x08016590
    itt hs                               @ 0x08016592
    ldmhs.w r1!, {r3, ip}                @ 0x08016594
    stmhs.w r0!, {r3, ip}                @ 0x08016598
    itt mi                               @ 0x0801659C
    ldrmi r3, [r1], #4                   @ 0x0801659E
    strmi r3, [r0], #4                   @ 0x080165A2
    lsls r2, r2, #0x1f                   @ 0x080165A6
    itt hs                               @ 0x080165A8
    ldrhhs r2, [r1], #2                  @ 0x080165AA
    strhhs r2, [r0], #2                  @ 0x080165AE
    itt mi                               @ 0x080165B2
    ldrbmi r3, [r1]                      @ 0x080165B4
    strbmi r3, [r0]                      @ 0x080165B6
.L_080165b8:
    bx lr                                @ 0x080165B8
.L_080165ba:
    .inst.n 0x1F12              @ subs r2, r2, #4                  ; 0x080165BA
    blo.n .L_080165ee                    @ 0x080165BC
    lsls r3, r3, #1                      @ 0x080165BE
    bne.n .L_080165d6                    @ 0x080165C0
.L_080165c2:
    ldr r3, [r1], #4                     @ 0x080165C2
    strh r3, [r0], #2                    @ 0x080165C6
    lsrs r3, r3, #0x10                   @ 0x080165CA
    .inst.n 0x1F12              @ subs r2, r2, #4                  ; 0x080165CC
    strh r3, [r0], #2                    @ 0x080165CE
    bhs.n .L_080165c2                    @ 0x080165D2
    b.n .L_080165ee                      @ 0x080165D4
.L_080165d6:
    ldr r3, [r1], #4                     @ 0x080165D6
    strb r3, [r0], #1                    @ 0x080165DA
    lsrs r3, r3, #8                      @ 0x080165DE
    strh r3, [r0], #2                    @ 0x080165E0
    lsrs r3, r3, #0x10                   @ 0x080165E4
    .inst.n 0x1F12              @ subs r2, r2, #4                  ; 0x080165E6
    strb r3, [r0], #1                    @ 0x080165E8
    bhs.n .L_080165d6                    @ 0x080165EC
.L_080165ee:
    it lo                                @ 0x080165EE
    .inst.n 0x1D12              @ addlo r2, r2, #4                 ; 0x080165F0
.L_080165f2:
    .inst.n 0x1E52              @ subs r2, r2, #1                  ; 0x080165F2
    itt hs                               @ 0x080165F4
    ldrbhs r3, [r1], #1                  @ 0x080165F6
    strbhs r3, [r0], #1                  @ 0x080165FA
    bhi.n .L_080165f2                    @ 0x080165FE
    bx lr                                @ 0x08016600
    movs r0, r0                          @ 0x08016602
@ [v31-audit] fn_08016604: AT32 StdPeriph nvic_priority_group_config (10 B): writes SCB->AIRCR PRIGROUP.
.global fn_08016604
.thumb_func
fn_08016604:
    ldr.n r1, .L_lit_0801667c            @ 0x08016604
    orrs r0, r1                          @ 0x08016606
    ldr.n r1, .L_lit_08016680            @ 0x08016608 | HW/Fixed: Application Interrupt and Reset Control Register (0xE000ED0C)
    str r0, [r1]                         @ 0x0801660A
    bx lr                                @ 0x0801660C
@ [v31-audit] fn_0801660e: AT32 StdPeriph nvic_init (96 B): configures NVIC IRQ priority and ISER/ICER.
.global fn_0801660e
.thumb_func
fn_0801660e:
    movs r1, #0                          @ 0x0801660E
    movs r1, #0                          @ 0x08016610
    movs r3, #0xf                        @ 0x08016612
    ldrb r1, [r0, #3]                    @ 0x08016614
    cmp r1, #0                           @ 0x08016616
    beq.n .L_08016658                    @ 0x08016618
    ldr.n r1, .L_lit_08016680            @ 0x0801661A | HW/Fixed: Application Interrupt and Reset Control Register (0xE000ED0C)
    ldr r1, [r1]                         @ 0x0801661C
    ands r1, r1, #0x700                  @ 0x0801661E
    rsbs.w r1, r1, #0x700                @ 0x08016622
    lsrs r1, r1, #8                      @ 0x08016626
    rsbs.w r2, r1, #4                    @ 0x08016628
    lsrs r3, r1                          @ 0x0801662C
    ldrb r1, [r0, #1]                    @ 0x0801662E
    lsls.w r2, r1, r2                    @ 0x08016630
    ldrb r1, [r0, #2]                    @ 0x08016634
    ands r3, r1                          @ 0x08016636
    orrs r2, r3                          @ 0x08016638
    lsls r2, r2, #4                      @ 0x0801663A
    ldr.n r1, .L_lit_08016684            @ 0x0801663C | HW/Fixed: NVIC Interrupt Priority Register 0 (0xE000E400)
    ldrb r3, [r0]                        @ 0x0801663E
    strb r2, [r1, r3]                    @ 0x08016640
    movs r1, #1                          @ 0x08016642
    ldrb r2, [r0]                        @ 0x08016644
    ands r2, r2, #0x1f                   @ 0x08016646
    lsls r1, r2                          @ 0x0801664A
    ldr.n r2, .L_lit_08016688            @ 0x0801664C | HW/Fixed: NVIC Interrupt Set-Enable Register 0 (0xE000E100)
    ldrb r0, [r0]                        @ 0x0801664E
    asrs r0, r0, #5                      @ 0x08016650
    str.w r1, [r2, r0, lsl #2]           @ 0x08016652
    b.n .L_0801666c                      @ 0x08016656
.L_08016658:
    movs r1, #1                          @ 0x08016658
    ldrb r2, [r0]                        @ 0x0801665A
    ands r2, r2, #0x1f                   @ 0x0801665C
    lsls r1, r2                          @ 0x08016660
    ldr.n r2, .L_lit_0801668c            @ 0x08016662 | HW/Fixed: NVIC Interrupt Clear-Enable Register 0 (0xE000E180)
    ldrb r0, [r0]                        @ 0x08016664
    asrs r0, r0, #5                      @ 0x08016666
    str.w r1, [r2, r0, lsl #2]           @ 0x08016668
.L_0801666c:
    bx lr                                @ 0x0801666C
@ [v31-audit] fn_0801666e: AT32 StdPeriph nvic_vector_table_set (42 B): writes SCB->VTOR.
.global fn_0801666e
.thumb_func
fn_0801666e:
    ldr.n r2, .L_lit_08016690            @ 0x0801666E | HW/Fixed: SCB->VTOR TBLOFF 29-bit address mask (~0xE000007F in fn_0801666e) (0x1FFFFF80)
    ands r1, r2                          @ 0x08016670
    orrs r0, r1                          @ 0x08016672
    ldr.n r1, .L_lit_08016694            @ 0x08016674 | HW/Fixed: System Control Block Vector Table Offset Register (0x0800A000) (0xE000ED08)
    str r0, [r1]                         @ 0x08016676
    bx lr                                @ 0x08016678
    .p2alignw 2, 0x0000         @ align pool/data to 4 bytes
.L_lit_0801667c:
    .word 0x05FA0000                @ 0x05FA0000
.L_lit_08016680:
    .word PPB_SCB_AIRCR             @ HW/Fixed: Application Interrupt and Reset Control Register (0xE000ED0C)
.L_lit_08016684:
    .word PPB_NVIC_IPR0             @ HW/Fixed: NVIC Interrupt Priority Register 0 (0xE000E400)
.L_lit_08016688:
    .word PPB_NVIC_ISER0            @ HW/Fixed: NVIC Interrupt Set-Enable Register 0 (0xE000E100)
.L_lit_0801668c:
    .word PPB_NVIC_ICER0            @ HW/Fixed: NVIC Interrupt Clear-Enable Register 0 (0xE000E180)
.L_lit_08016690:
    .word NVIC_VECTTAB_TBLOFF_MASK  @ HW/Fixed: SCB->VTOR TBLOFF 29-bit address mask (~0xE000007F in fn_0801666e) (0x1FFFFF80)
.L_lit_08016694:
    .word PPB_SCB_VTOR              @ HW/Fixed: System Control Block Vector Table Offset Register (0x0800A000) (0xE000ED08)

.thumb_func
v31_knobs_oled_draw_string:
    push {r0, r1, r2, r3, r4, lr}
    ldr.n r0, .L_lit_v31_kods_int_on     @ v00.31 (F5): never draw takeover arrows in Controller mode (INT SOUNDS OFF)
    ldrb r0, [r0]
    cmp r0, #0
    beq.n .L_v31_kods_skip
    bl mod_v31_oled_owns_screen
    cmp r0, #0
    beq.n .L_v31_kods_draw
.L_v31_kods_skip:
    pop {r0, r1, r2, r3, r4, pc}
.L_v31_kods_draw:
    pop {r0, r1, r2, r3, r4, lr}
    b.w oled_draw_string
    .p2alignw 2, 0x0000
.L_lit_v31_kods_int_on:
    .word RAM_INTERNAL_SOUNDS_ON
