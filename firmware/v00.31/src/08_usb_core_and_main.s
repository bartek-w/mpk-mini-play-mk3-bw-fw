@ =============================================================================
@ 08_usb_core_and_main.s — Artery OTGFS1 device core driver, main(), OTGFS1 IRQ, battery & HID handlers
@ Stock range: 0x08018A38..0x0801A017 (5600 bytes)
@ =============================================================================
.syntax unified
.cpu cortex-m4
.thumb
.include "hw_regs.inc"
.include "sram_map.inc"

.section .app_code.08, "ax", %progbits
    .p2align 2


@ ---- usbd_core_irq_service (stock 0x08018A38) ----
@ Artery OTGFS1 device core interrupt dispatcher
.global usbd_core_irq_service
.thumb_func
usbd_core_irq_service:
    push {r4, r5, r6, lr}                @ 0x08018A38
    movs r5, r0                          @ 0x08018A3A
    movs r6, #0                          @ 0x08018A3C
    movs r0, r5                          @ 0x08018A3E
    bl fn_080178ae                       @ 0x08018A40
    cmp r0, #0                           @ 0x08018A44
    beq.n .L_08018b2a                    @ 0x08018A46
    movs r0, r5                          @ 0x08018A48
    bl fn_080178c2                       @ 0x08018A4A
    movs r4, r0                          @ 0x08018A4E
    cmp r4, #0                           @ 0x08018A50
    bne.n .L_08018a58                    @ 0x08018A52
    movs r0, #0                          @ 0x08018A54
    b.n .L_08018b2c                      @ 0x08018A56
.L_08018a58:
    ubfx r0, r4, #0x13, #1               @ 0x08018A58
    cmp r0, #0                           @ 0x08018A5C
    beq.n .L_08018a68                    @ 0x08018A5E
    movs r0, r5                          @ 0x08018A60
    bl fn_08018cf2                       @ 0x08018A62
    orrs r6, r0                          @ 0x08018A66
.L_08018a68:
    ubfx r0, r4, #0x12, #1               @ 0x08018A68
    cmp r0, #0                           @ 0x08018A6C
    beq.n .L_08018a78                    @ 0x08018A6E
    movs r0, r5                          @ 0x08018A70
    bl fn_08018c2a                       @ 0x08018A72
    orrs r6, r0                          @ 0x08018A76
.L_08018a78:
    ubfx r0, r4, #1, #1                  @ 0x08018A78
    cmp r0, #0                           @ 0x08018A7C
    beq.n .L_08018a8a                    @ 0x08018A7E
    movs r0, #0                          @ 0x08018A80
    orrs r0, r0, #2                      @ 0x08018A82
    ldr r1, [r5, #0xc]                   @ 0x08018A86
    str r0, [r1, #0x14]                  @ 0x08018A88
.L_08018a8a:
    movs r0, r4                          @ 0x08018A8A
    lsrs r0, r0, #0x1f                   @ 0x08018A8C
    cmp r0, #0                           @ 0x08018A8E
    beq.n .L_08018a9a                    @ 0x08018A90
    movs r0, r5                          @ 0x08018A92
    bl fn_08018b70                       @ 0x08018A94
    orrs r6, r0                          @ 0x08018A98
.L_08018a9a:
    ubfx r0, r4, #0xb, #1                @ 0x08018A9A
    cmp r0, #0                           @ 0x08018A9E
    beq.n .L_08018aaa                    @ 0x08018AA0
    movs r0, r5                          @ 0x08018AA2
    bl fn_08018bba                       @ 0x08018AA4
    orrs r6, r0                          @ 0x08018AA8
.L_08018aaa:
    ubfx r0, r4, #3, #1                  @ 0x08018AAA
    cmp r0, #0                           @ 0x08018AAE
    beq.n .L_08018aba                    @ 0x08018AB0
    movs r0, r5                          @ 0x08018AB2
    bl fn_08018d7a                       @ 0x08018AB4
    orrs r6, r0                          @ 0x08018AB8
.L_08018aba:
    ubfx r0, r4, #4, #1                  @ 0x08018ABA
    cmp r0, #0                           @ 0x08018ABE
    beq.n .L_08018aca                    @ 0x08018AC0
    movs r0, r5                          @ 0x08018AC2
    bl fn_08018d98                       @ 0x08018AC4
    orrs r6, r0                          @ 0x08018AC8
.L_08018aca:
    ubfx r0, r4, #0xc, #1                @ 0x08018ACA
    cmp r0, #0                           @ 0x08018ACE
    beq.n .L_08018ada                    @ 0x08018AD0
    movs r0, r5                          @ 0x08018AD2
    bl fn_08018ee6                       @ 0x08018AD4
    orrs r6, r0                          @ 0x08018AD8
.L_08018ada:
    ubfx r0, r4, #0xd, #1                @ 0x08018ADA
    cmp r0, #0                           @ 0x08018ADE
    beq.n .L_08018aea                    @ 0x08018AE0
    movs r0, r5                          @ 0x08018AE2
    bl fn_08018f8c                       @ 0x08018AE4
    orrs r6, r0                          @ 0x08018AE8
.L_08018aea:
    ubfx r0, r4, #0x14, #1               @ 0x08018AEA
    cmp r0, #0                           @ 0x08018AEE
    beq.n .L_08018afa                    @ 0x08018AF0
    movs r0, r5                          @ 0x08018AF2
    bl fn_0801908e                       @ 0x08018AF4
    orrs r6, r0                          @ 0x08018AF8
.L_08018afa:
    ubfx r0, r4, #0x15, #1               @ 0x08018AFA
    cmp r0, #0                           @ 0x08018AFE
    beq.n .L_08018b0a                    @ 0x08018B00
    movs r0, r5                          @ 0x08018B02
    bl fn_080190aa                       @ 0x08018B04
    orrs r6, r0                          @ 0x08018B08
.L_08018b0a:
    ubfx r0, r4, #0x1e, #1               @ 0x08018B0A
    cmp r0, #0                           @ 0x08018B0E
    beq.n .L_08018b1a                    @ 0x08018B10
    movs r0, r5                          @ 0x08018B12
    bl fn_08018b2e                       @ 0x08018B14
    orrs r6, r0                          @ 0x08018B18
.L_08018b1a:
    ubfx r0, r4, #2, #1                  @ 0x08018B1A
    cmp r0, #0                           @ 0x08018B1E
    beq.n .L_08018b2a                    @ 0x08018B20
    movs r0, r5                          @ 0x08018B22
    bl fn_08018b4c                       @ 0x08018B24
    orrs r6, r0                          @ 0x08018B28
.L_08018b2a:
    movs r0, r6                          @ 0x08018B2A
.L_08018b2c:
    pop {r4, r5, r6, pc}                 @ 0x08018B2C
@ [v31-audit] fn_08018b2e: usbd_irq_wkup_handler (30 B): OTGFS Wakeup IRQ handler.
.global fn_08018b2e
.thumb_func
fn_08018b2e:
    push {r4, lr}                        @ 0x08018B2E
    movs r4, r0                          @ 0x08018B30
    movs r0, r4                          @ 0x08018B32
    ldr.w r1, .L_lit_080190c8            @ 0x08018B34 | SRAM: Pointer to RAM_USBD_CORE_OPS (0x200003B4)
    ldr r1, [r1]                         @ 0x08018B38
    ldr r1, [r1, #0x24]                  @ 0x08018B3A
    blx r1                               @ 0x08018B3C
    movs r0, #0                          @ 0x08018B3E
    orrs r0, r0, #0x40000000             @ 0x08018B40
    ldr r1, [r4, #0xc]                   @ 0x08018B44
    str r0, [r1, #0x14]                  @ 0x08018B46
    movs r0, #1                          @ 0x08018B48
    pop {r4, pc}                         @ 0x08018B4A
@ [v31-audit] fn_08018b4c: usbd_irq_suspend_handler (36 B): OTGFS USB Suspend IRQ handler.
.global fn_08018b4c
.thumb_func
fn_08018b4c:
    push {r3, r4, r5, lr}                @ 0x08018B4C
    movs r4, r0                          @ 0x08018B4E
    ldr r0, [r4, #0xc]                   @ 0x08018B50
    ldr r5, [r0, #4]                     @ 0x08018B52
    ubfx r0, r5, #2, #1                  @ 0x08018B54
    cmp r0, #0                           @ 0x08018B58
    beq.n .L_08018b68                    @ 0x08018B5A
    movs r0, r4                          @ 0x08018B5C
    ldr.w r1, .L_lit_080190c8            @ 0x08018B5E | SRAM: Pointer to RAM_USBD_CORE_OPS (0x200003B4)
    ldr r1, [r1]                         @ 0x08018B62
    ldr r1, [r1, #0x28]                  @ 0x08018B64
    blx r1                               @ 0x08018B66
.L_08018b68:
    ldr r0, [r4, #0xc]                   @ 0x08018B68
    str r5, [r0, #4]                     @ 0x08018B6A
    movs r0, #1                          @ 0x08018B6C
    pop {r1, r4, r5, pc}                 @ 0x08018B6E
@ [v31-audit] fn_08018b70: usbd_irq_sof_handler (74 B): OTGFS Start-of-Frame IRQ handler.
.global fn_08018b70
.thumb_func
fn_08018b70:
    push {r4, lr}                        @ 0x08018B70
    movs r4, r0                          @ 0x08018B72
    ldrb r0, [r4, #0xa]                  @ 0x08018B74
    cmp r0, #0                           @ 0x08018B76
    beq.n .L_08018b8e                    @ 0x08018B78
    ldr.w r0, [r4, #0x10c]               @ 0x08018B7A
    ldr r0, [r0]                         @ 0x08018B7E
    bics r0, r0, #2                      @ 0x08018B80
    lsrs r0, r0, #1                      @ 0x08018B84
    lsls r0, r0, #1                      @ 0x08018B86
    ldr.w r1, [r4, #0x10c]               @ 0x08018B88
    str r0, [r1]                         @ 0x08018B8C
.L_08018b8e:
    movs r0, #0                          @ 0x08018B8E
    orrs r0, r0, #1                      @ 0x08018B90
    ldr r1, [r4, #0x10]                  @ 0x08018B94
    ldr r1, [r1, #4]                     @ 0x08018B96
    bics.w r0, r1, r0                    @ 0x08018B98
    ldr r1, [r4, #0x10]                  @ 0x08018B9C
    str r0, [r1, #4]                     @ 0x08018B9E
    movs r0, r4                          @ 0x08018BA0
    ldr.w r1, .L_lit_080190c8            @ 0x08018BA2 | SRAM: Pointer to RAM_USBD_CORE_OPS (0x200003B4)
    ldr r1, [r1]                         @ 0x08018BA6
    ldr r1, [r1, #0x18]                  @ 0x08018BA8
    blx r1                               @ 0x08018BAA
    movs r0, #0                          @ 0x08018BAC
    orrs r0, r0, #0x80000000             @ 0x08018BAE
    ldr r1, [r4, #0xc]                   @ 0x08018BB2
    str r0, [r1, #0x14]                  @ 0x08018BB4
    movs r0, #1                          @ 0x08018BB6
    pop {r4, pc}                         @ 0x08018BB8
@ [v31-audit] fn_08018bba: usbd_irq_rxflvl_handler (112 B): OTGFS RXFLVL FIFO pop handler (SETUP/OUT payload).
.global fn_08018bba
.thumb_func
fn_08018bba:
    push {r2, r3, r4, lr}                @ 0x08018BBA
    movs r4, r0                          @ 0x08018BBC
    movs r0, #0                          @ 0x08018BBE
    strb.w r0, [sp]                      @ 0x08018BC0
    ldrb.w r0, [r4, #0x112]              @ 0x08018BC4
    strb.w r0, [sp]                      @ 0x08018BC8
    movs r0, r4                          @ 0x08018BCC
    ldr.w r1, .L_lit_080190c8            @ 0x08018BCE | SRAM: Pointer to RAM_USBD_CORE_OPS (0x200003B4)
    ldr r1, [r1]                         @ 0x08018BD2
    ldr r1, [r1, #0x14]                  @ 0x08018BD4
    blx r1                               @ 0x08018BD6
    ldr r0, [r4, #0x10]                  @ 0x08018BD8
    ldr r1, [r0, #8]                     @ 0x08018BDA
    movs r0, #0                          @ 0x08018BDC
    orrs r0, r0, #0x800                  @ 0x08018BDE
    ldr r2, [r4, #0xc]                   @ 0x08018BE2
    str r0, [r2, #0x14]                  @ 0x08018BE4
    ldrb r0, [r4, #0xa]                  @ 0x08018BE6
    cmp r0, #0                           @ 0x08018BE8
    beq.n .L_08018c26                    @ 0x08018BEA
    lsls r0, r1, #0x1f                   @ 0x08018BEC
    bpl.n .L_08018c26                    @ 0x08018BEE
    ldrb.w r0, [r4, #0x115]              @ 0x08018BF0
    cmp r0, #1                           @ 0x08018BF4
    bne.n .L_08018c26                    @ 0x08018BF6
    ldrb.w r0, [sp]                      @ 0x08018BF8
    cmp r0, #3                           @ 0x08018BFC
    bne.n .L_08018c26                    @ 0x08018BFE
    movs r0, #0                          @ 0x08018C00
    orrs r0, r0, #1                      @ 0x08018C02
    ldr.w r1, [r4, #0x10c]               @ 0x08018C06
    ldr r1, [r1]                         @ 0x08018C0A
    orrs r1, r0                          @ 0x08018C0C
    ldr.w r2, [r4, #0x10c]               @ 0x08018C0E
    str r1, [r2]                         @ 0x08018C12
    orrs r0, r0, #2                      @ 0x08018C14
    ldr.w r1, [r4, #0x10c]               @ 0x08018C18
    ldr r1, [r1]                         @ 0x08018C1C
    orrs r0, r1                          @ 0x08018C1E
    ldr.w r1, [r4, #0x10c]               @ 0x08018C20
    str r0, [r1]                         @ 0x08018C24
.L_08018c26:
    movs r0, #1                          @ 0x08018C26
    pop {r1, r2, r4, pc}                 @ 0x08018C28
@ [v31-audit] fn_08018c2a: usbd_irq_inept_handler (200 B): OTGFS IN-endpoint interrupt handler.
.global fn_08018c2a
.thumb_func
fn_08018c2a:
    push {r3, r4, r5, r6, r7, lr}        @ 0x08018C2A
    movs r5, r0                          @ 0x08018C2C
    movs r6, #0                          @ 0x08018C2E
    movs r0, #0                          @ 0x08018C30
    movs r0, r5                          @ 0x08018C32
    bl fn_08017e7e                       @ 0x08018C34
    movs r4, r0                          @ 0x08018C38
    b.n .L_08018cea                      @ 0x08018C3A
.L_08018c3c:
    lsls r0, r4, #0x1f                   @ 0x08018C3C
    bpl.n .L_08018ce6                    @ 0x08018C3E
    movs r1, r6                          @ 0x08018C40
    uxtb r1, r1                          @ 0x08018C42
    movs r0, r5                          @ 0x08018C44
    bl fn_08019118                       @ 0x08018C46
    movs r7, r0                          @ 0x08018C4A
    lsls r0, r7, #0x1f                   @ 0x08018C4C
    bpl.n .L_08018c7e                    @ 0x08018C4E
    movs r0, #1                          @ 0x08018C50
    lsls r0, r6                          @ 0x08018C52
    ldr r1, [r5, #0x10]                  @ 0x08018C54
    ldr r1, [r1, #0x34]                  @ 0x08018C56
    bics.w r0, r1, r0                    @ 0x08018C58
    ldr r1, [r5, #0x10]                  @ 0x08018C5C
    str r0, [r1, #0x34]                  @ 0x08018C5E
    movs r7, #0                          @ 0x08018C60
    orrs r7, r7, #1                      @ 0x08018C62
    add.w r0, r5, r6, lsl #2             @ 0x08018C66
    ldr r0, [r0, #0x18]                  @ 0x08018C6A
    str r7, [r0, #8]                     @ 0x08018C6C
    movs r1, r6                          @ 0x08018C6E
    uxtb r1, r1                          @ 0x08018C70
    movs r0, r5                          @ 0x08018C72
    ldr.w r2, .L_lit_080190c8            @ 0x08018C74 | SRAM: Pointer to RAM_USBD_CORE_OPS (0x200003B4)
    ldr r2, [r2]                         @ 0x08018C78
    ldr r2, [r2, #4]                     @ 0x08018C7A
    blx r2                               @ 0x08018C7C
.L_08018c7e:
    ubfx r0, r7, #3, #1                  @ 0x08018C7E
    cmp r0, #0                           @ 0x08018C82
    beq.n .L_08018c94                    @ 0x08018C84
    movs r7, #0                          @ 0x08018C86
    orrs r7, r7, #8                      @ 0x08018C88
    add.w r0, r5, r6, lsl #2             @ 0x08018C8C
    ldr r0, [r0, #0x18]                  @ 0x08018C90
    str r7, [r0, #8]                     @ 0x08018C92
.L_08018c94:
    ubfx r0, r7, #4, #1                  @ 0x08018C94
    cmp r0, #0                           @ 0x08018C98
    beq.n .L_08018caa                    @ 0x08018C9A
    movs r7, #0                          @ 0x08018C9C
    orrs r7, r7, #0x10                   @ 0x08018C9E
    add.w r0, r5, r6, lsl #2             @ 0x08018CA2
    ldr r0, [r0, #0x18]                  @ 0x08018CA6
    str r7, [r0, #8]                     @ 0x08018CA8
.L_08018caa:
    ubfx r0, r7, #6, #1                  @ 0x08018CAA
    cmp r0, #0                           @ 0x08018CAE
    beq.n .L_08018cc0                    @ 0x08018CB0
    movs r7, #0                          @ 0x08018CB2
    orrs r7, r7, #0x40                   @ 0x08018CB4
    add.w r0, r5, r6, lsl #2             @ 0x08018CB8
    ldr r0, [r0, #0x18]                  @ 0x08018CBC
    str r7, [r0, #8]                     @ 0x08018CBE
.L_08018cc0:
    ubfx r0, r7, #1, #1                  @ 0x08018CC0
    cmp r0, #0                           @ 0x08018CC4
    beq.n .L_08018cd6                    @ 0x08018CC6
    movs r7, #0                          @ 0x08018CC8
    orrs r7, r7, #2                      @ 0x08018CCA
    add.w r0, r5, r6, lsl #2             @ 0x08018CCE
    ldr r0, [r0, #0x18]                  @ 0x08018CD2
    str r7, [r0, #8]                     @ 0x08018CD4
.L_08018cd6:
    ubfx r0, r7, #7, #1                  @ 0x08018CD6
    cmp r0, #0                           @ 0x08018CDA
    beq.n .L_08018ce6                    @ 0x08018CDC
    movs r1, r6                          @ 0x08018CDE
    movs r0, r5                          @ 0x08018CE0
    bl fn_08018e38                       @ 0x08018CE2
.L_08018ce6:
    .inst.n 0x1C76              @ adds r6, r6, #1                  ; 0x08018CE6
    lsrs r4, r4, #1                      @ 0x08018CE8
.L_08018cea:
    cmp r4, #0                           @ 0x08018CEA
    bne.n .L_08018c3c                    @ 0x08018CEC
    movs r0, #1                          @ 0x08018CEE
    pop {r1, r4, r5, r6, r7, pc}         @ 0x08018CF0
@ [v31-audit] fn_08018cf2: usbd_irq_outept_handler (136 B): OTGFS OUT-endpoint interrupt handler.
.global fn_08018cf2
.thumb_func
fn_08018cf2:
    push {r3, r4, r5, r6, r7, lr}        @ 0x08018CF2
    movs r5, r0                          @ 0x08018CF4
    movs r6, #0                          @ 0x08018CF6
    movs r0, #0                          @ 0x08018CF8
    movs r0, r5                          @ 0x08018CFA
    bl fn_08017e5a                       @ 0x08018CFC
    movs r4, r0                          @ 0x08018D00
    b.n .L_08018d72                      @ 0x08018D02
.L_08018d04:
    lsls r0, r4, #0x1f                   @ 0x08018D04
    bpl.n .L_08018d6e                    @ 0x08018D06
    movs r1, r6                          @ 0x08018D08
    uxtb r1, r1                          @ 0x08018D0A
    movs r0, r5                          @ 0x08018D0C
    bl fn_08017e6a                       @ 0x08018D0E
    movs r7, r0                          @ 0x08018D12
    lsls r0, r7, #0x1f                   @ 0x08018D14
    bpl.n .L_08018d36                    @ 0x08018D16
    movs r7, #0                          @ 0x08018D18
    orrs r7, r7, #1                      @ 0x08018D1A
    add.w r0, r5, r6, lsl #2             @ 0x08018D1E
    ldr r0, [r0, #0x54]                  @ 0x08018D22
    str r7, [r0, #8]                     @ 0x08018D24
    movs r1, r6                          @ 0x08018D26
    uxtb r1, r1                          @ 0x08018D28
    movs r0, r5                          @ 0x08018D2A
    ldr.w r2, .L_lit_080190c8            @ 0x08018D2C | SRAM: Pointer to RAM_USBD_CORE_OPS (0x200003B4)
    ldr r2, [r2]                         @ 0x08018D30
    ldr r2, [r2]                         @ 0x08018D32
    blx r2                               @ 0x08018D34
.L_08018d36:
    ubfx r0, r7, #1, #1                  @ 0x08018D36
    cmp r0, #0                           @ 0x08018D3A
    beq.n .L_08018d4c                    @ 0x08018D3C
    movs r7, #0                          @ 0x08018D3E
    orrs r7, r7, #2                      @ 0x08018D40
    add.w r0, r5, r6, lsl #2             @ 0x08018D44
    ldr r0, [r0, #0x54]                  @ 0x08018D48
    str r7, [r0, #8]                     @ 0x08018D4A
.L_08018d4c:
    ubfx r0, r7, #3, #1                  @ 0x08018D4C
    cmp r0, #0                           @ 0x08018D50
    beq.n .L_08018d6e                    @ 0x08018D52
    movs r0, r5                          @ 0x08018D54
    ldr.w r1, .L_lit_080190c8            @ 0x08018D56 | SRAM: Pointer to RAM_USBD_CORE_OPS (0x200003B4)
    ldr r1, [r1]                         @ 0x08018D5A
    ldr r1, [r1, #8]                     @ 0x08018D5C
    blx r1                               @ 0x08018D5E
    movs r0, #0                          @ 0x08018D60
    orrs r0, r0, #8                      @ 0x08018D62
    add.w r1, r5, r6, lsl #2             @ 0x08018D66
    ldr r1, [r1, #0x54]                  @ 0x08018D6A
    str r0, [r1, #8]                     @ 0x08018D6C
.L_08018d6e:
    .inst.n 0x1C76              @ adds r6, r6, #1                  ; 0x08018D6E
    lsrs r4, r4, #1                      @ 0x08018D70
.L_08018d72:
    cmp r4, #0                           @ 0x08018D72
    bne.n .L_08018d04                    @ 0x08018D74
    movs r0, #1                          @ 0x08018D76
    pop {r1, r4, r5, r6, r7, pc}         @ 0x08018D78
@ [v31-audit] fn_08018d7a: usbd_irq_iso_in_incplt_handler (30 B): clears OTGFS incomplete ISO IN flag.
.global fn_08018d7a
.thumb_func
fn_08018d7a:
    push {r4, lr}                        @ 0x08018D7A
    movs r4, r0                          @ 0x08018D7C
    movs r0, r4                          @ 0x08018D7E
    ldr.w r1, .L_lit_080190c8            @ 0x08018D80 | SRAM: Pointer to RAM_USBD_CORE_OPS (0x200003B4)
    ldr r1, [r1]                         @ 0x08018D84
    ldr r1, [r1, #0xc]                   @ 0x08018D86
    blx r1                               @ 0x08018D88
    movs r0, #0                          @ 0x08018D8A
    orrs r0, r0, #8                      @ 0x08018D8C
    ldr r1, [r4, #0xc]                   @ 0x08018D90
    str r0, [r1, #0x14]                  @ 0x08018D92
    movs r0, #1                          @ 0x08018D94
    pop {r4, pc}                         @ 0x08018D96
@ [v31-audit] fn_08018d98: usbd_irq_iso_out_incplt_handler (160 B): clears OTGFS incomplete ISO OUT flag.
.global fn_08018d98
.thumb_func
fn_08018d98:
    push {r3, r4, r5, r6, r7, lr}        @ 0x08018D98
    movs r4, r0                          @ 0x08018D9A
    movs r5, #0                          @ 0x08018D9C
    orrs r5, r5, #0x10                   @ 0x08018D9E
    ldr r0, [r4, #0xc]                   @ 0x08018DA2
    ldr r0, [r0, #0x18]                  @ 0x08018DA4
    bics r0, r5                          @ 0x08018DA6
    ldr r1, [r4, #0xc]                   @ 0x08018DA8
    str r0, [r1, #0x18]                  @ 0x08018DAA
    ldr r0, [r4, #0xc]                   @ 0x08018DAC
    ldr r6, [r0, #0x20]                  @ 0x08018DAE
    ands r1, r6, #0xf                    @ 0x08018DB0
    movs r0, #0x28                       @ 0x08018DB4
    muls r1, r0, r1                      @ 0x08018DB6
    add.w r0, r4, r1                     @ 0x08018DB8
    adds.w r7, r0, #0x374                @ 0x08018DBC
    movs r0, r6                          @ 0x08018DC0
    lsrs r0, r0, #0x11                   @ 0x08018DC2
    ands r0, r0, #0xf                    @ 0x08018DC4
    cmp r0, #1                           @ 0x08018DC8
    beq.n .L_08018dde                    @ 0x08018DCA
    cmp r0, #2                           @ 0x08018DCC
    beq.n .L_08018de0                    @ 0x08018DCE
    cmp r0, #3                           @ 0x08018DD0
    beq.n .L_08018e0e                    @ 0x08018DD2
    cmp r0, #4                           @ 0x08018DD4
    beq.n .L_08018e10                    @ 0x08018DD6
    cmp r0, #6                           @ 0x08018DD8
    beq.n .L_08018e12                    @ 0x08018DDA
    b.n .L_08018e2a                      @ 0x08018DDC
.L_08018dde:
    b.n .L_08018e2a                      @ 0x08018DDE
.L_08018de0:
    movs r0, r6                          @ 0x08018DE0
    lsls r0, r0, #0x11                   @ 0x08018DE2
    lsrs r0, r0, #0x15                   @ 0x08018DE4
    cmp r0, #0                           @ 0x08018DE6
    beq.n .L_08018e0c                    @ 0x08018DE8
    ubfx r2, r6, #4, #0xb                @ 0x08018DEA
    uxth r2, r2                          @ 0x08018DEE
    ldr r1, [r7, #0xc]                   @ 0x08018DF0
    movs r0, r4                          @ 0x08018DF2
    bl fn_08017688                       @ 0x08018DF4
    ldr r0, [r7, #0xc]                   @ 0x08018DF8
    ubfx r1, r6, #4, #0xb                @ 0x08018DFA
    add r0, r1                           @ 0x08018DFE
    str r0, [r7, #0xc]                   @ 0x08018E00
    ldr r1, [r7, #0x18]                  @ 0x08018E02
    ubfx r0, r6, #4, #0xb                @ 0x08018E04
    adds r1, r0, r1                      @ 0x08018E08
    str r1, [r7, #0x18]                  @ 0x08018E0A
.L_08018e0c:
    b.n .L_08018e2a                      @ 0x08018E0C
.L_08018e0e:
    b.n .L_08018e2a                      @ 0x08018E0E
.L_08018e10:
    b.n .L_08018e2a                      @ 0x08018E10
.L_08018e12:
    movs r2, #8                          @ 0x08018E12
    addw r1, r4, #0x5cc                  @ 0x08018E14
    movs r0, r4                          @ 0x08018E18
    bl fn_08017688                       @ 0x08018E1A
    ldr r1, [r7, #0x18]                  @ 0x08018E1E
    ubfx r0, r6, #4, #0xb                @ 0x08018E20
    adds r1, r0, r1                      @ 0x08018E24
    str r1, [r7, #0x18]                  @ 0x08018E26
    b.n .L_08018e2a                      @ 0x08018E28
.L_08018e2a:
    ldr r0, [r4, #0xc]                   @ 0x08018E2A
    ldr r0, [r0, #0x18]                  @ 0x08018E2C
    orrs r5, r0                          @ 0x08018E2E
    ldr r0, [r4, #0xc]                   @ 0x08018E30
    str r5, [r0, #0x18]                  @ 0x08018E32
    movs r0, #1                          @ 0x08018E34
    pop {r1, r4, r5, r6, r7, pc}         @ 0x08018E36
@ [v31-audit] fn_08018e38: usbd_write_empty_txfifo (174 B): pumps remaining IN packet words into OTGFS TX FIFO.
.global fn_08018e38
.thumb_func
fn_08018e38:
    push.w {r4, r5, r6, r7, r8, lr}      @ 0x08018E38
    movs r4, r0                          @ 0x08018E3C
    movs r5, r1                          @ 0x08018E3E
    movs r0, #0                          @ 0x08018E40
    movs r0, #0                          @ 0x08018E42
    movs r0, #0x28                       @ 0x08018E44
    mul r0, r0, r5                       @ 0x08018E46
    add r0, r4                           @ 0x08018E4A
    adds.w r6, r0, #0x11c                @ 0x08018E4C
    ldr r0, [r6, #0x14]                  @ 0x08018E50
    ldr r7, [r6, #0x18]                  @ 0x08018E52
    subs r7, r0, r7                      @ 0x08018E54
    ldr r0, [r6, #8]                     @ 0x08018E56
    cmp r0, r7                           @ 0x08018E58
    bhs.n .L_08018e5e                    @ 0x08018E5A
    ldr r7, [r6, #8]                     @ 0x08018E5C
.L_08018e5e:
    .inst.n 0x1CFF              @ adds r7, r7, #3                  ; 0x08018E5E
    lsrs r7, r7, #2                      @ 0x08018E60
    add.w r0, r4, r5, lsl #2             @ 0x08018E62
    ldr r0, [r0, #0x18]                  @ 0x08018E66
    ldr r0, [r0, #0x18]                  @ 0x08018E68
    b.n .L_08018ecc                      @ 0x08018E6A
.L_08018e6c:
    ldr r0, [r6, #0x14]                  @ 0x08018E6C
    ldr.w r8, [r6, #0x18]                @ 0x08018E6E
    subs.w r8, r0, r8                    @ 0x08018E72
    ldr r0, [r6, #8]                     @ 0x08018E76
    cmp r0, r8                           @ 0x08018E78
    bhs.n .L_08018e80                    @ 0x08018E7A
    ldr.w r8, [r6, #8]                   @ 0x08018E7C
.L_08018e80:
    adds.w r7, r8, #3                    @ 0x08018E80
    lsrs r7, r7, #2                      @ 0x08018E84
    mov r3, r8                           @ 0x08018E86
    uxth r3, r3                          @ 0x08018E88
    movs r2, r5                          @ 0x08018E8A
    uxtb r2, r2                          @ 0x08018E8C
    ldr r1, [r6, #0xc]                   @ 0x08018E8E
    movs r0, r4                          @ 0x08018E90
    bl fn_08017654                       @ 0x08018E92
    ldr r0, [r6, #0xc]                   @ 0x08018E96
    add r0, r8                           @ 0x08018E98
    str r0, [r6, #0xc]                   @ 0x08018E9A
    ldr r0, [r6, #0x18]                  @ 0x08018E9C
    adds.w r8, r8, r0                    @ 0x08018E9E
    str.w r8, [r6, #0x18]                @ 0x08018EA2
    add.w r0, r4, r5, lsl #2             @ 0x08018EA6
    ldr r0, [r0, #0x18]                  @ 0x08018EAA
    ldr r0, [r0, #0x18]                  @ 0x08018EAC
    ldr r1, [r6, #0x14]                  @ 0x08018EAE
    ldr r2, [r6, #0x18]                  @ 0x08018EB0
    cmp r1, r2                           @ 0x08018EB2
    bne.n .L_08018ecc                    @ 0x08018EB4
    movs r2, #1                          @ 0x08018EB6
    ldrsb.w r1, [r6]                     @ 0x08018EB8
    lsls.w r1, r2, r1                    @ 0x08018EBC
    ldr r2, [r4, #0x10]                  @ 0x08018EC0
    ldr r2, [r2, #0x34]                  @ 0x08018EC2
    bics.w r1, r2, r1                    @ 0x08018EC4
    ldr r2, [r4, #0x10]                  @ 0x08018EC8
    str r1, [r2, #0x34]                  @ 0x08018ECA
.L_08018ecc:
    uxth r0, r0                          @ 0x08018ECC
    cmp r7, r0                           @ 0x08018ECE
    bhs.n .L_08018ee0                    @ 0x08018ED0
    ldr r0, [r6, #0x18]                  @ 0x08018ED2
    ldr r1, [r6, #0x14]                  @ 0x08018ED4
    cmp r0, r1                           @ 0x08018ED6
    bhs.n .L_08018ee0                    @ 0x08018ED8
    ldr r0, [r6, #0x14]                  @ 0x08018EDA
    cmp r0, #0                           @ 0x08018EDC
    bne.n .L_08018e6c                    @ 0x08018EDE
.L_08018ee0:
    movs r0, #1                          @ 0x08018EE0
    pop.w {r4, r5, r6, r7, r8, pc}       @ 0x08018EE2
@ [v31-audit] fn_08018ee6: usbd_irq_reset_handler (166 B): OTGFS USB Bus Reset handler.
.global fn_08018ee6
.thumb_func
fn_08018ee6:
    push {r3, r4, r5, r6, r7, lr}        @ 0x08018EE6
    movs r4, r0                          @ 0x08018EE8
    movs r1, #0                          @ 0x08018EEA
    movs r5, #0                          @ 0x08018EEC
    movs r6, #0                          @ 0x08018EEE
    movs r7, #0                          @ 0x08018EF0
    movs r0, #0                          @ 0x08018EF2
    movs r0, #0                          @ 0x08018EF4
    orrs r1, r1, #1                      @ 0x08018EF6
    ldr r0, [r4, #0x10]                  @ 0x08018EFA
    ldr r0, [r0, #4]                     @ 0x08018EFC
    bics.w r1, r0, r1                    @ 0x08018EFE
    ldr r0, [r4, #0x10]                  @ 0x08018F02
    str r1, [r0, #4]                     @ 0x08018F04
    movs r1, #0                          @ 0x08018F06
    movs r0, r4                          @ 0x08018F08
    bl fn_080177de                       @ 0x08018F0A
    movs r0, #0                          @ 0x08018F0E
    b.n .L_08018f26                      @ 0x08018F10
.L_08018f12:
    movs r1, #0xff                       @ 0x08018F12
    add.w r2, r4, r0, lsl #2             @ 0x08018F14
    ldr r2, [r2, #0x18]                  @ 0x08018F18
    str r1, [r2, #8]                     @ 0x08018F1A
    add.w r2, r4, r0, lsl #2             @ 0x08018F1C
    ldr r2, [r2, #0x54]                  @ 0x08018F20
    str r1, [r2, #8]                     @ 0x08018F22
    .inst.n 0x1C40              @ adds r0, r0, #1                  ; 0x08018F24
.L_08018f26:
    ldrb r1, [r4, #1]                    @ 0x08018F26
    cmp r0, r1                           @ 0x08018F28
    blo.n .L_08018f12                    @ 0x08018F2A
    movs.w r0, #-1                       @ 0x08018F2C
    ldr r1, [r4, #0x10]                  @ 0x08018F30
    str r0, [r1, #0x18]                  @ 0x08018F32
    movs r0, #1                          @ 0x08018F34
    bfi r5, r0, #0, #0x10                @ 0x08018F36
    bfi r5, r0, #0x10, #0x10             @ 0x08018F3A
    ldr r0, [r4, #0x10]                  @ 0x08018F3E
    str r5, [r0, #0x1c]                  @ 0x08018F40
    orrs r6, r6, #8                      @ 0x08018F42
    orrs r6, r6, #1                      @ 0x08018F46
    orrs r6, r6, #2                      @ 0x08018F4A
    ldr r0, [r4, #0x10]                  @ 0x08018F4E
    str r6, [r0, #0x14]                  @ 0x08018F50
    orrs r7, r7, #1                      @ 0x08018F52
    orrs r7, r7, #8                      @ 0x08018F56
    orrs r7, r7, #2                      @ 0x08018F5A
    ldr r0, [r4, #0x10]                  @ 0x08018F5E
    str r7, [r0, #0x10]                  @ 0x08018F60
    ldr r0, [r4, #0x10]                  @ 0x08018F62
    ldr r0, [r0]                         @ 0x08018F64
    bics r0, r0, #0x7f0                  @ 0x08018F66
    ldr r1, [r4, #0x10]                  @ 0x08018F6A
    str r0, [r1]                         @ 0x08018F6C
    movs r0, r4                          @ 0x08018F6E
    bl fn_08017e8e                       @ 0x08018F70
    movs r0, #0                          @ 0x08018F74
    orrs r0, r0, #0x1000                 @ 0x08018F76
    ldr r1, [r4, #0xc]                   @ 0x08018F7A
    str r0, [r1, #0x14]                  @ 0x08018F7C
    movs r0, r4                          @ 0x08018F7E
    ldr.n r1, .L_lit_080190c8            @ 0x08018F80 | SRAM: Pointer to RAM_USBD_CORE_OPS (0x200003B4)
    ldr r1, [r1]                         @ 0x08018F82
    ldr r1, [r1, #0x10]                  @ 0x08018F84
    blx r1                               @ 0x08018F86
    movs r0, #1                          @ 0x08018F88
    pop {r1, r4, r5, r6, r7, pc}         @ 0x08018F8A
@ [v31-audit] fn_08018f8c: usbd_irq_enum_done_handler (40 B, v00.31 D5): fixed 48 MHz FS (speed=1, mps=64, TRDT=5).
.global fn_08018f8c
.thumb_func
fn_08018f8c:
    push {r4, lr}
    movs r4, r0
    bl fn_08017ab8                       @ usb_ep0_setup_mps(udev)
    movs r0, #1
    strb r0, [r4, #2]                    @ udev->speed = FS (1)
    movs r0, #0x40
    strh r0, [r4, #4]                    @ udev->mps = 64
    ldr r1, [r4, #0xc]                   @ OTGFS_GLOBAL
    ldr r0, [r1, #0xc]                   @ GUSBCFG
    bics r0, r0, #0x3c00                 @ clear TRDT[13:10]
    orrs r0, r0, #0x1400                 @ TRDT = 5 (48 MHz HCLK >= 32 MHz)
    str r0, [r1, #0xc]                   @ write GUSBCFG
    mov.w r0, #0x2000                    @ GINTSTS_ENUMDONE
    str r0, [r1, #0x14]                  @ clear ENUMDONE
    movs r0, #1
    pop {r4, pc}
@ [v31-audit] fn_0801908e: usbd_irq_discon_handler (28 B): OTGFS disconnect IRQ handler.
.global fn_0801908e
.thumb_func
fn_0801908e:
    push {r3, r4, r5, lr}                @ 0x0801908E
    movs r4, r0                          @ 0x08019090
    movs r5, #0                          @ 0x08019092
    movs r0, r4                          @ 0x08019094
    ldr.n r1, .L_lit_080190c8            @ 0x08019096 | SRAM: Pointer to RAM_USBD_CORE_OPS (0x200003B4)
    ldr r1, [r1]                         @ 0x08019098
    ldr r1, [r1, #0x1c]                  @ 0x0801909A
    blx r1                               @ 0x0801909C
    orrs r5, r5, #0x100000               @ 0x0801909E
    ldr r0, [r4, #0xc]                   @ 0x080190A2
    str r5, [r0, #0x14]                  @ 0x080190A4
    movs r0, #1                          @ 0x080190A6
    pop {r1, r4, r5, pc}                 @ 0x080190A8
@ [v31-audit] fn_080190aa: usbd_irq_otg_handler (110 B): OTGFS GOTGINT session-end / VBUS-drop handler.
.global fn_080190aa
.thumb_func
fn_080190aa:
    push {r3, r4, r5, lr}                @ 0x080190AA
    movs r4, r0                          @ 0x080190AC
    movs r5, #0                          @ 0x080190AE
    movs r0, r4                          @ 0x080190B0
    ldr.n r1, .L_lit_080190c8            @ 0x080190B2 | SRAM: Pointer to RAM_USBD_CORE_OPS (0x200003B4)
    ldr r1, [r1]                         @ 0x080190B4
    ldr r1, [r1, #0x20]                  @ 0x080190B6
    blx r1                               @ 0x080190B8
    orrs r5, r5, #0x200000               @ 0x080190BA
    ldr r0, [r4, #0xc]                   @ 0x080190BE
    str r5, [r0, #0x14]                  @ 0x080190C0
    movs r0, #1                          @ 0x080190C2
    pop {r1, r4, r5, pc}                 @ 0x080190C4
    .p2alignw 2, 0x0000         @ align pool/data to 4 bytes
.L_lit_080190c8:
    .word RAM_USBD_CORE_OPS_PTR     @ SRAM: Pointer to RAM_USBD_CORE_OPS (0x200003B4)
@ .L_lit_080190cc..08019114 (76 B dead HCLK TRDT range literals) removed in v00.31 (D5)
@ [v31-audit] fn_08019118: usbd_set_txfifo_empty_mask (32 B): sets/clears DIEPEMPMSK bit.
.global fn_08019118
.thumb_func
fn_08019118:
    ldr r2, [r0, #0x10]                  @ 0x08019118
    ldr r2, [r2, #0x10]                  @ 0x0801911A
    ldr r3, [r0, #0x10]                  @ 0x0801911C
    ldr r3, [r3, #0x34]                  @ 0x0801911E
    lsrs r3, r1                          @ 0x08019120
    lsls r3, r3, #7                      @ 0x08019122
    ands r3, r3, #0x80                   @ 0x08019124
    orrs r2, r3                          @ 0x08019128
    uxtb r1, r1                          @ 0x0801912A
    add.w r0, r0, r1, lsl #2             @ 0x0801912C
    ldr r0, [r0, #0x18]                  @ 0x08019130
    ldr r0, [r0, #8]                     @ 0x08019132
    ands r0, r2                          @ 0x08019134
    bx lr                                @ 0x08019136
@ [v31-audit] fn_08019138: usbd_std_dev_req (88 B): dispatches standard USB Device requests.
.global fn_08019138
.thumb_func
fn_08019138:
    push {r4, lr}                        @ 0x08019138
    movs r4, #0                          @ 0x0801913A
    ldrb r2, [r1, #1]                    @ 0x0801913C
    cmp r2, #0                           @ 0x0801913E
    beq.n .L_08019174                    @ 0x08019140
    cmp r2, #1                           @ 0x08019142
    beq.n .L_08019180                    @ 0x08019144
    cmp r2, #3                           @ 0x08019146
    beq.n .L_0801917a                    @ 0x08019148
    cmp r2, #5                           @ 0x0801914A
    beq.n .L_08019162                    @ 0x0801914C
    cmp r2, #6                           @ 0x0801914E
    beq.n .L_0801915c                    @ 0x08019150
    cmp r2, #8                           @ 0x08019152
    beq.n .L_0801916e                    @ 0x08019154
    cmp r2, #9                           @ 0x08019156
    beq.n .L_08019168                    @ 0x08019158
    b.n .L_08019186                      @ 0x0801915A
.L_0801915c:
    bl fn_08019380                       @ 0x0801915C
    b.n .L_0801918a                      @ 0x08019160
.L_08019162:
    bl fn_0801948e                       @ 0x08019162
    b.n .L_0801918a                      @ 0x08019166
.L_08019168:
    bl fn_080194e6                       @ 0x08019168
    b.n .L_0801918a                      @ 0x0801916C
.L_0801916e:
    bl fn_08019592                       @ 0x0801916E
    b.n .L_0801918a                      @ 0x08019172
.L_08019174:
    bl fn_080195ca                       @ 0x08019174
    b.n .L_0801918a                      @ 0x08019178
.L_0801917a:
    bl fn_080195fa                       @ 0x0801917A
    b.n .L_0801918a                      @ 0x0801917E
.L_08019180:
    bl fn_080196a0                       @ 0x08019180
    b.n .L_0801918a                      @ 0x08019184
.L_08019186:
    bl fn_08019718                       @ 0x08019186
.L_0801918a:
    movs r0, r4                          @ 0x0801918A
    uxtb r0, r0                          @ 0x0801918C
    pop {r4, pc}                         @ 0x0801918E
@ [v31-audit] fn_08019190: usbd_std_interface_req (82 B): dispatches standard USB Interface requests.
.global fn_08019190
.thumb_func
fn_08019190:
    push {r4, r5, r6, lr}                @ 0x08019190
    movs r4, r0                          @ 0x08019192
    movs r5, r1                          @ 0x08019194
    movs r6, #0                          @ 0x08019196
    ldrb.w r0, [r4, #0x112]              @ 0x08019198
    cmp r0, #3                           @ 0x0801919C
    bne.n .L_080191d4                    @ 0x0801919E
    ldrb r0, [r5, #4]                    @ 0x080191A0
    cmp r0, #4                           @ 0x080191A2
    bge.n .L_080191ca                    @ 0x080191A4
    movs r1, r5                          @ 0x080191A6
    movs r0, r4                          @ 0x080191A8
    ldr.w r2, [r4, #0x5e4]               @ 0x080191AA
    ldr r2, [r2, #8]                     @ 0x080191AE
    blx r2                               @ 0x080191B0
    movs r6, r0                          @ 0x080191B2
    ldrh r0, [r5, #6]                    @ 0x080191B4
    cmp r0, #0                           @ 0x080191B6
    bne.n .L_080191d2                    @ 0x080191B8
    movs r0, r6                          @ 0x080191BA
    uxtb r0, r0                          @ 0x080191BC
    cmp r0, #0                           @ 0x080191BE
    bne.n .L_080191d2                    @ 0x080191C0
    movs r0, r4                          @ 0x080191C2
    bl fn_08017590                       @ 0x080191C4
    b.n .L_080191d2                      @ 0x080191C8
.L_080191ca:
    movs r1, r5                          @ 0x080191CA
    movs r0, r4                          @ 0x080191CC
    bl fn_08019718                       @ 0x080191CE
.L_080191d2:
    b.n .L_080191dc                      @ 0x080191D2
.L_080191d4:
    movs r1, r5                          @ 0x080191D4
    movs r0, r4                          @ 0x080191D6
    bl fn_08019718                       @ 0x080191D8
.L_080191dc:
    movs r0, r6                          @ 0x080191DC
    uxtb r0, r0                          @ 0x080191DE
    pop {r4, r5, r6, pc}                 @ 0x080191E0
@ [v31-audit] fn_080191e2: usbd_std_endpoint_req (414 B): dispatches standard USB Endpoint requests (GET_STATUS/HALT).
.global fn_080191e2
.thumb_func
fn_080191e2:
    push {r4, r5, r6, lr}                @ 0x080191E2
    movs r5, r0                          @ 0x080191E4
    movs r6, r1                          @ 0x080191E6
    movs r4, #0                          @ 0x080191E8
    ldrh r1, [r6, #4]                    @ 0x080191EA
    ldrb r0, [r6]                        @ 0x080191EC
    ands r0, r0, #0x60                   @ 0x080191EE
    cmp r0, #0x20                        @ 0x080191F2
    bne.n .L_08019208                    @ 0x080191F4
    movs r1, r6                          @ 0x080191F6
    movs r0, r5                          @ 0x080191F8
    ldr.w r2, [r5, #0x5e4]               @ 0x080191FA
    ldr r2, [r2, #8]                     @ 0x080191FE
    blx r2                               @ 0x08019200
    movs r0, r4                          @ 0x08019202
    uxtb r0, r0                          @ 0x08019204
    b.n .L_0801937e                      @ 0x08019206
.L_08019208:
    ldrb r0, [r6, #1]                    @ 0x08019208
    cmp r0, #0                           @ 0x0801920A
    beq.n .L_080192e0                    @ 0x0801920C
    cmp r0, #1                           @ 0x0801920E
    beq.n .L_0801927c                    @ 0x08019210
    cmp r0, #3                           @ 0x08019212
    bne.w .L_0801937a                    @ 0x08019214
    ldrb.w r0, [r5, #0x112]              @ 0x08019218
    cmp r0, #2                           @ 0x0801921C
    beq.n .L_08019226                    @ 0x0801921E
    cmp r0, #3                           @ 0x08019220
    beq.n .L_08019240                    @ 0x08019222
    b.n .L_08019272                      @ 0x08019224
.L_08019226:
    movs r0, r1                          @ 0x08019226
    uxtb r0, r0                          @ 0x08019228
    cmp r0, #0                           @ 0x0801922A
    beq.n .L_0801923e                    @ 0x0801922C
    movs r0, r1                          @ 0x0801922E
    uxtb r0, r0                          @ 0x08019230
    cmp r0, #0x80                        @ 0x08019232
    beq.n .L_0801923e                    @ 0x08019234
    uxtb r1, r1                          @ 0x08019236
    movs r0, r5                          @ 0x08019238
    bl fn_080146ec                       @ 0x0801923A
.L_0801923e:
    b.n .L_0801927a                      @ 0x0801923E
.L_08019240:
    ldrh r0, [r6, #2]                    @ 0x08019240
    cmp r0, #0                           @ 0x08019242
    bne.n .L_0801925e                    @ 0x08019244
    movs r0, r1                          @ 0x08019246
    uxtb r0, r0                          @ 0x08019248
    cmp r0, #0                           @ 0x0801924A
    beq.n .L_0801925e                    @ 0x0801924C
    movs r0, r1                          @ 0x0801924E
    uxtb r0, r0                          @ 0x08019250
    cmp r0, #0x80                        @ 0x08019252
    beq.n .L_0801925e                    @ 0x08019254
    uxtb r1, r1                          @ 0x08019256
    movs r0, r5                          @ 0x08019258
    bl fn_080146ec                       @ 0x0801925A
.L_0801925e:
    movs r1, r6                          @ 0x0801925E
    movs r0, r5                          @ 0x08019260
    ldr.w r2, [r5, #0x5e4]               @ 0x08019262
    ldr r2, [r2, #8]                     @ 0x08019266
    blx r2                               @ 0x08019268
    movs r0, r5                          @ 0x0801926A
    bl fn_08017590                       @ 0x0801926C
    b.n .L_0801927a                      @ 0x08019270
.L_08019272:
    movs r1, r6                          @ 0x08019272
    movs r0, r5                          @ 0x08019274
    bl fn_08019718                       @ 0x08019276
.L_0801927a:
    b.n .L_0801937a                      @ 0x0801927A
.L_0801927c:
    ldrb.w r0, [r5, #0x112]              @ 0x0801927C
    cmp r0, #2                           @ 0x08019280
    beq.n .L_0801928a                    @ 0x08019282
    cmp r0, #3                           @ 0x08019284
    beq.n .L_080192a4                    @ 0x08019286
    b.n .L_080192d6                      @ 0x08019288
.L_0801928a:
    movs r0, r1                          @ 0x0801928A
    uxtb r0, r0                          @ 0x0801928C
    cmp r0, #0                           @ 0x0801928E
    beq.n .L_080192a2                    @ 0x08019290
    movs r0, r1                          @ 0x08019292
    uxtb r0, r0                          @ 0x08019294
    cmp r0, #0x80                        @ 0x08019296
    beq.n .L_080192a2                    @ 0x08019298
    uxtb r1, r1                          @ 0x0801929A
    movs r0, r5                          @ 0x0801929C
    bl fn_080146ec                       @ 0x0801929E
.L_080192a2:
    b.n .L_080192de                      @ 0x080192A2
.L_080192a4:
    ldrh r0, [r6, #2]                    @ 0x080192A4
    cmp r0, #0                           @ 0x080192A6
    bne.n .L_080192d4                    @ 0x080192A8
    movs r0, r1                          @ 0x080192AA
    uxtb r0, r0                          @ 0x080192AC
    cmp r0, #0                           @ 0x080192AE
    beq.n .L_080192ce                    @ 0x080192B0
    movs r0, r1                          @ 0x080192B2
    uxtb r0, r0                          @ 0x080192B4
    cmp r0, #0x80                        @ 0x080192B6
    beq.n .L_080192ce                    @ 0x080192B8
    uxtb r1, r1                          @ 0x080192BA
    movs r0, r5                          @ 0x080192BC
    bl fn_08014736                       @ 0x080192BE
    movs r1, r6                          @ 0x080192C2
    movs r0, r5                          @ 0x080192C4
    ldr.w r2, [r5, #0x5e4]               @ 0x080192C6
    ldr r2, [r2, #8]                     @ 0x080192CA
    blx r2                               @ 0x080192CC
.L_080192ce:
    movs r0, r5                          @ 0x080192CE
    bl fn_08017590                       @ 0x080192D0
.L_080192d4:
    b.n .L_080192de                      @ 0x080192D4
.L_080192d6:
    movs r1, r6                          @ 0x080192D6
    movs r0, r5                          @ 0x080192D8
    bl fn_08019718                       @ 0x080192DA
.L_080192de:
    b.n .L_0801937a                      @ 0x080192DE
.L_080192e0:
    ldrb.w r0, [r5, #0x112]              @ 0x080192E0
    cmp r0, #2                           @ 0x080192E4
    beq.n .L_080192ee                    @ 0x080192E6
    cmp r0, #3                           @ 0x080192E8
    beq.n .L_08019308                    @ 0x080192EA
    b.n .L_08019370                      @ 0x080192EC
.L_080192ee:
    movs r0, r1                          @ 0x080192EE
    uxtb r0, r0                          @ 0x080192F0
    cmp r0, #0                           @ 0x080192F2
    beq.n .L_08019306                    @ 0x080192F4
    movs r0, r1                          @ 0x080192F6
    uxtb r0, r0                          @ 0x080192F8
    cmp r0, #0x80                        @ 0x080192FA
    beq.n .L_08019306                    @ 0x080192FC
    uxtb r1, r1                          @ 0x080192FE
    movs r0, r5                          @ 0x08019300
    bl fn_080146ec                       @ 0x08019302
.L_08019306:
    b.n .L_08019378                      @ 0x08019306
.L_08019308:
    movs r0, r1                          @ 0x08019308
    uxtb r0, r0                          @ 0x0801930A
    lsls r0, r0, #0x18                   @ 0x0801930C
    bpl.n .L_0801933a                    @ 0x0801930E
    uxtb r1, r1                          @ 0x08019310
    ands r1, r1, #0x7f                   @ 0x08019312
    movs r0, #0x28                       @ 0x08019316
    muls r1, r0, r1                      @ 0x08019318
    add.w r0, r5, r1                     @ 0x0801931A
    ldrb.w r0, [r0, #0x11e]              @ 0x0801931E
    cmp r0, #0                           @ 0x08019322
    beq.n .L_08019330                    @ 0x08019324
    movs r0, #1                          @ 0x08019326
    ldr.w r1, .L_lit_0801968c            @ 0x08019328 | SRAM: OTGFS device core state / EP config word (0x20003F80)
    str r0, [r1]                         @ 0x0801932C
    b.n .L_08019362                      @ 0x0801932E
.L_08019330:
    movs r0, #0                          @ 0x08019330
    ldr.w r1, .L_lit_0801968c            @ 0x08019332 | SRAM: OTGFS device core state / EP config word (0x20003F80)
    str r0, [r1]                         @ 0x08019336
    b.n .L_08019362                      @ 0x08019338
.L_0801933a:
    lsls r0, r1, #0x18                   @ 0x0801933A
    bmi.n .L_08019362                    @ 0x0801933C
    uxtb r1, r1                          @ 0x0801933E
    movs r0, #0x28                       @ 0x08019340
    muls r1, r0, r1                      @ 0x08019342
    add.w r0, r5, r1                     @ 0x08019344
    ldrb.w r0, [r0, #0x376]              @ 0x08019348
    cmp r0, #0                           @ 0x0801934C
    beq.n .L_0801935a                    @ 0x0801934E
    movs r0, #1                          @ 0x08019350
    ldr.w r1, .L_lit_0801968c            @ 0x08019352 | SRAM: OTGFS device core state / EP config word (0x20003F80)
    str r0, [r1]                         @ 0x08019356
    b.n .L_08019362                      @ 0x08019358
.L_0801935a:
    movs r0, #0                          @ 0x0801935A
    ldr.w r1, .L_lit_0801968c            @ 0x0801935C | SRAM: OTGFS device core state / EP config word (0x20003F80)
    str r0, [r1]                         @ 0x08019360
.L_08019362:
    movs r2, #2                          @ 0x08019362
    ldr.w r1, .L_lit_0801968c            @ 0x08019364 | SRAM: OTGFS device core state / EP config word (0x20003F80)
    movs r0, r5                          @ 0x08019368
    bl fn_08017538                       @ 0x0801936A
    b.n .L_08019378                      @ 0x0801936E
.L_08019370:
    movs r1, r6                          @ 0x08019370
    movs r0, r5                          @ 0x08019372
    bl fn_08019718                       @ 0x08019374
.L_08019378:
    b.n .L_0801937a                      @ 0x08019378
.L_0801937a:
    movs r0, r4                          @ 0x0801937A
    uxtb r0, r0                          @ 0x0801937C
.L_0801937e:
    pop {r4, r5, r6, pc}                 @ 0x0801937E
@ [v31-audit] fn_08019380: usbd_std_get_descriptor (270 B): handles USB GET_DESCRIPTOR (Device/Config/String/Qualifier).
.global fn_08019380
.thumb_func
fn_08019380:
    push {r3, r4, r5, lr}                @ 0x08019380
    movs r4, r0                          @ 0x08019382
    movs r5, r1                          @ 0x08019384
    ldrh r0, [r5, #6]                    @ 0x08019386
    strh.w r0, [sp]                      @ 0x08019388
    ldrh r0, [r5, #2]                    @ 0x0801938C
    uxth r0, r0                          @ 0x0801938E
    lsrs r0, r0, #8                      @ 0x08019390
    uxtb r0, r0                          @ 0x08019392
    cmp r0, #1                           @ 0x08019394
    beq.n .L_080193aa                    @ 0x08019396
    cmp r0, #2                           @ 0x08019398
    beq.n .L_080193d0                    @ 0x0801939A
    cmp r0, #3                           @ 0x0801939C
    beq.n .L_080193e6                    @ 0x0801939E
    cmp r0, #6                           @ 0x080193A0
    beq.n .L_0801945c                    @ 0x080193A2
    cmp r0, #7                           @ 0x080193A4
    beq.n .L_08019466                    @ 0x080193A6
    b.n .L_08019470                      @ 0x080193A8
.L_080193aa:
    mov r1, sp                           @ 0x080193AA
    ldrb r0, [r4, #2]                    @ 0x080193AC
    ldr.w r2, [r4, #0x5ec]               @ 0x080193AE
    ldr r2, [r2]                         @ 0x080193B2
    blx r2                               @ 0x080193B4
.L_080193b6:
    ldrh.w r1, [sp]                      @ 0x080193B6
    cmp r1, #0                           @ 0x080193BA
    beq.n .L_0801948c                    @ 0x080193BC
    ldrh r1, [r5, #6]                    @ 0x080193BE
    cmp r1, #0                           @ 0x080193C0
    beq.n .L_0801948c                    @ 0x080193C2
    ldrh.w r1, [sp]                      @ 0x080193C4
    ldrh r2, [r5, #6]                    @ 0x080193C8
    cmp r1, r2                           @ 0x080193CA
    bhs.n .L_0801947a                    @ 0x080193CC
    b.n .L_08019480                      @ 0x080193CE
.L_080193d0:
    mov r1, sp                           @ 0x080193D0
    ldrb r0, [r4, #2]                    @ 0x080193D2
    ldr.w r2, [r4, #0x5e4]               @ 0x080193D4
    ldr r2, [r2, #0x28]                  @ 0x080193D8
    blx r2                               @ 0x080193DA
    movs r1, #2                          @ 0x080193DC
    strb r1, [r0, #1]                    @ 0x080193DE
    str.w r0, [r4, #0x5f0]               @ 0x080193E0
    b.n .L_080193b6                      @ 0x080193E4
.L_080193e6:
    ldrb r0, [r5, #2]                    @ 0x080193E6
    cmp r0, #0                           @ 0x080193E8
    beq.n .L_080193fe                    @ 0x080193EA
    cmp r0, #2                           @ 0x080193EC
    beq.n .L_0801941a                    @ 0x080193EE
    blo.n .L_0801940c                    @ 0x080193F0
    cmp r0, #4                           @ 0x080193F2
    beq.n .L_08019436                    @ 0x080193F4
    blo.n .L_08019428                    @ 0x080193F6
    cmp r0, #5                           @ 0x080193F8
    beq.n .L_08019444                    @ 0x080193FA
    b.n .L_08019452                      @ 0x080193FC
.L_080193fe:
    mov r1, sp                           @ 0x080193FE
    ldrb r0, [r4, #2]                    @ 0x08019400
    ldr.w r2, [r4, #0x5ec]               @ 0x08019402
    ldr r2, [r2, #4]                     @ 0x08019406
    blx r2                               @ 0x08019408
.L_0801940a:
    b.n .L_080193b6                      @ 0x0801940A
.L_0801940c:
    mov r1, sp                           @ 0x0801940C
    ldrb r0, [r4, #2]                    @ 0x0801940E
    ldr.w r2, [r4, #0x5ec]               @ 0x08019410
    ldr r2, [r2, #8]                     @ 0x08019414
    blx r2                               @ 0x08019416
    b.n .L_0801940a                      @ 0x08019418
.L_0801941a:
    mov r1, sp                           @ 0x0801941A
    ldrb r0, [r4, #2]                    @ 0x0801941C
    ldr.w r2, [r4, #0x5ec]               @ 0x0801941E
    ldr r2, [r2, #0xc]                   @ 0x08019422
    blx r2                               @ 0x08019424
    b.n .L_0801940a                      @ 0x08019426
.L_08019428:
    mov r1, sp                           @ 0x08019428
    ldrb r0, [r4, #2]                    @ 0x0801942A
    ldr.w r2, [r4, #0x5ec]               @ 0x0801942C
    ldr r2, [r2, #0x10]                  @ 0x08019430
    blx r2                               @ 0x08019432
    b.n .L_0801940a                      @ 0x08019434
.L_08019436:
    mov r1, sp                           @ 0x08019436
    ldrb r0, [r4, #2]                    @ 0x08019438
    ldr.w r2, [r4, #0x5ec]               @ 0x0801943A
    ldr r2, [r2, #0x14]                  @ 0x0801943E
    blx r2                               @ 0x08019440
    b.n .L_0801940a                      @ 0x08019442
.L_08019444:
    mov r1, sp                           @ 0x08019444
    ldrb r0, [r4, #2]                    @ 0x08019446
    ldr.w r2, [r4, #0x5ec]               @ 0x08019448
    ldr r2, [r2, #0x18]                  @ 0x0801944C
    blx r2                               @ 0x0801944E
    b.n .L_0801940a                      @ 0x08019450
.L_08019452:
    movs r1, r5                          @ 0x08019452
    movs r0, r4                          @ 0x08019454
    bl fn_08019718                       @ 0x08019456
    b.n .L_0801948c                      @ 0x0801945A
.L_0801945c:
    movs r1, r5                          @ 0x0801945C
    movs r0, r4                          @ 0x0801945E
    bl fn_08019718                       @ 0x08019460
    b.n .L_0801948c                      @ 0x08019464
.L_08019466:
    movs r1, r5                          @ 0x08019466
    movs r0, r4                          @ 0x08019468
    bl fn_08019718                       @ 0x0801946A
    b.n .L_0801948c                      @ 0x0801946E
.L_08019470:
    movs r1, r5                          @ 0x08019470
    movs r0, r4                          @ 0x08019472
    bl fn_08019718                       @ 0x08019474
    b.n .L_0801948c                      @ 0x08019478
.L_0801947a:
    ldrh r1, [r5, #6]                    @ 0x0801947A
    strh.w r1, [sp]                      @ 0x0801947C
.L_08019480:
    ldrh.w r2, [sp]                      @ 0x08019480
    movs r1, r0                          @ 0x08019484
    movs r0, r4                          @ 0x08019486
    bl fn_08017538                       @ 0x08019488
.L_0801948c:
    pop {r0, r4, r5, pc}                 @ 0x0801948C
@ [v31-audit] fn_0801948e: usbd_std_set_address (88 B): handles USB SET_ADDRESS.
.global fn_0801948e
.thumb_func
fn_0801948e:
    push {r3, r4, r5, lr}                @ 0x0801948E
    movs r5, r0                          @ 0x08019490
    ldrh r0, [r1, #4]                    @ 0x08019492
    cmp r0, #0                           @ 0x08019494
    bne.n .L_080194de                    @ 0x08019496
    ldrh r0, [r1, #6]                    @ 0x08019498
    cmp r0, #0                           @ 0x0801949A
    bne.n .L_080194de                    @ 0x0801949C
    ldrb r4, [r1, #2]                    @ 0x0801949E
    ands r4, r4, #0x7f                   @ 0x080194A0
    ldrb.w r0, [r5, #0x112]              @ 0x080194A4
    cmp r0, #3                           @ 0x080194A8
    bne.n .L_080194b4                    @ 0x080194AA
    movs r0, r5                          @ 0x080194AC
    bl fn_08019718                       @ 0x080194AE
    b.n .L_080194e4                      @ 0x080194B2
.L_080194b4:
    strb.w r4, [r5, #0x114]              @ 0x080194B4
    movs r1, r4                          @ 0x080194B8
    uxtb r1, r1                          @ 0x080194BA
    movs r0, r5                          @ 0x080194BC
    bl fn_0801479e                       @ 0x080194BE
    movs r0, r5                          @ 0x080194C2
    bl fn_08017590                       @ 0x080194C4
    uxtb r4, r4                          @ 0x080194C8
    cmp r4, #0                           @ 0x080194CA
    beq.n .L_080194d6                    @ 0x080194CC
    movs r0, #2                          @ 0x080194CE
    strb.w r0, [r5, #0x112]              @ 0x080194D0
    b.n .L_080194e4                      @ 0x080194D4
.L_080194d6:
    movs r0, #1                          @ 0x080194D6
    strb.w r0, [r5, #0x112]              @ 0x080194D8
    b.n .L_080194e4                      @ 0x080194DC
.L_080194de:
    movs r0, r5                          @ 0x080194DE
    bl fn_08019718                       @ 0x080194E0
.L_080194e4:
    pop {r0, r4, r5, pc}                 @ 0x080194E4
@ [v31-audit] fn_080194e6: usbd_std_set_config (172 B): handles USB SET_CONFIGURATION.
.global fn_080194e6
.thumb_func
fn_080194e6:
    push {r3, r4, r5, lr}                @ 0x080194E6
    movs r4, r0                          @ 0x080194E8
    ldr.n r5, .L_lit_08019690            @ 0x080194EA | SRAM: Last .bss byte: OTGFS EP status byte (0x2000401B)
    ldrh r0, [r1, #2]                    @ 0x080194EC
    strb r0, [r5]                        @ 0x080194EE
    ldrb r0, [r5]                        @ 0x080194F0
    cmp r0, #2                           @ 0x080194F2
    blt.n .L_080194fe                    @ 0x080194F4
    movs r0, r4                          @ 0x080194F6
    bl fn_08019718                       @ 0x080194F8
    b.n .L_08019590                      @ 0x080194FC
.L_080194fe:
    ldrb.w r0, [r4, #0x112]              @ 0x080194FE
    cmp r0, #2                           @ 0x08019502
    beq.n .L_0801950c                    @ 0x08019504
    cmp r0, #3                           @ 0x08019506
    beq.n .L_08019536                    @ 0x08019508
    b.n .L_0801958a                      @ 0x0801950A
.L_0801950c:
    ldrb r0, [r5]                        @ 0x0801950C
    cmp r0, #0                           @ 0x0801950E
    beq.n .L_0801952e                    @ 0x08019510
    ldrb r0, [r5]                        @ 0x08019512
    strb.w r0, [r4, #0x110]              @ 0x08019514
    movs r0, #3                          @ 0x08019518
    strb.w r0, [r4, #0x112]              @ 0x0801951A
    ldrb r1, [r5]                        @ 0x0801951E
    movs r0, r4                          @ 0x08019520
    bl fn_08019a1e                       @ 0x08019522
    movs r0, r4                          @ 0x08019526
    bl fn_08017590                       @ 0x08019528
    b.n .L_08019534                      @ 0x0801952C
.L_0801952e:
    movs r0, r4                          @ 0x0801952E
    bl fn_08017590                       @ 0x08019530
.L_08019534:
    b.n .L_08019590                      @ 0x08019534
.L_08019536:
    ldrb r0, [r5]                        @ 0x08019536
    cmp r0, #0                           @ 0x08019538
    bne.n .L_08019558                    @ 0x0801953A
    movs r0, #2                          @ 0x0801953C
    strb.w r0, [r4, #0x112]              @ 0x0801953E
    ldrb r0, [r5]                        @ 0x08019542
    strb.w r0, [r4, #0x110]              @ 0x08019544
    ldrb r1, [r5]                        @ 0x08019548
    movs r0, r4                          @ 0x0801954A
    bl fn_08019a3a                       @ 0x0801954C
    movs r0, r4                          @ 0x08019550
    bl fn_08017590                       @ 0x08019552
    b.n .L_08019588                      @ 0x08019556
.L_08019558:
    ldrb r0, [r5]                        @ 0x08019558
    ldrb.w r1, [r4, #0x110]              @ 0x0801955A
    cmp r0, r1                           @ 0x0801955E
    beq.n .L_08019582                    @ 0x08019560
    ldrb.w r1, [r4, #0x110]              @ 0x08019562
    movs r0, r4                          @ 0x08019566
    bl fn_08019a3a                       @ 0x08019568
    ldrb r0, [r5]                        @ 0x0801956C
    strb.w r0, [r4, #0x110]              @ 0x0801956E
    ldrb r1, [r5]                        @ 0x08019572
    movs r0, r4                          @ 0x08019574
    bl fn_08019a1e                       @ 0x08019576
    movs r0, r4                          @ 0x0801957A
    bl fn_08017590                       @ 0x0801957C
    b.n .L_08019588                      @ 0x08019580
.L_08019582:
    movs r0, r4                          @ 0x08019582
    bl fn_08017590                       @ 0x08019584
.L_08019588:
    b.n .L_08019590                      @ 0x08019588
.L_0801958a:
    movs r0, r4                          @ 0x0801958A
    bl fn_08019718                       @ 0x0801958C
.L_08019590:
    pop {r0, r4, r5, pc}                 @ 0x08019590
@ [v31-audit] fn_08019592: usbd_std_get_config (56 B): handles USB GET_CONFIGURATION.
.global fn_08019592
.thumb_func
fn_08019592:
    push {r7, lr}                        @ 0x08019592
    ldrh r2, [r1, #6]                    @ 0x08019594
    cmp r2, #1                           @ 0x08019596
    beq.n .L_080195a0                    @ 0x08019598
    bl fn_08019718                       @ 0x0801959A
    b.n .L_080195c8                      @ 0x0801959E
.L_080195a0:
    ldrb.w r2, [r0, #0x112]              @ 0x080195A0
    cmp r2, #2                           @ 0x080195A4
    beq.n .L_080195ae                    @ 0x080195A6
    cmp r2, #3                           @ 0x080195A8
    beq.n .L_080195b8                    @ 0x080195AA
    b.n .L_080195c4                      @ 0x080195AC
.L_080195ae:
    movs r2, #1                          @ 0x080195AE
    ldr.n r1, .L_lit_08019694            @ 0x080195B0 | SRAM: OTGFS device core state variable 2 (0x20003F84)
    bl fn_08017538                       @ 0x080195B2
    b.n .L_080195c8                      @ 0x080195B6
.L_080195b8:
    movs r2, #1                          @ 0x080195B8
    adds.w r1, r0, #0x110                @ 0x080195BA
    bl fn_08017538                       @ 0x080195BE
    b.n .L_080195c8                      @ 0x080195C2
.L_080195c4:
    bl fn_08019718                       @ 0x080195C4
.L_080195c8:
    pop {r0, pc}                         @ 0x080195C8
@ [v31-audit] fn_080195ca: usbd_std_get_status (48 B): handles USB GET_STATUS (Device).
.global fn_080195ca
.thumb_func
fn_080195ca:
    push {r7, lr}                        @ 0x080195CA
    ldrb.w r2, [r0, #0x112]              @ 0x080195CC
    .inst.n 0x1E92              @ subs r2, r2, #2                  ; 0x080195D0
    cmp r2, #1                           @ 0x080195D2
    bhi.n .L_080195f4                    @ 0x080195D4
    ldr.n r1, .L_lit_08019698            @ 0x080195D6 | SRAM: OTGFS device core state variable 3 (0x20003F88)
    movs r2, #0                          @ 0x080195D8
    str r2, [r1]                         @ 0x080195DA
    ldr.w r2, [r0, #0x118]               @ 0x080195DC
    cmp r2, #0                           @ 0x080195E0
    beq.n .L_080195ec                    @ 0x080195E2
    ldr r2, [r1]                         @ 0x080195E4
    orrs r2, r2, #2                      @ 0x080195E6
    str r2, [r1]                         @ 0x080195EA
.L_080195ec:
    movs r2, #2                          @ 0x080195EC
    bl fn_08017538                       @ 0x080195EE
    b.n .L_080195f8                      @ 0x080195F2
.L_080195f4:
    bl fn_08019718                       @ 0x080195F4
.L_080195f8:
    pop {r0, pc}                         @ 0x080195F8
@ [v31-audit] fn_080195fa: usbd_std_set_feature (38 B, v00.31 D5): handles DEVICE_REMOTE_WAKEUP (wValue==1), STALLs unsupported features (HS Test Mode removed).
.global fn_080195fa
.thumb_func
fn_080195fa:
    push {r4, lr}                        @ 0x080195FA
    movs r4, r0                          @ 0x080195FC
    ldrh r0, [r1, #2]                    @ 0x08019600 | setup->wValue
    cmp r0, #1                           @ 0x08019602 | USB_FEATURE_DEVICE_REMOTE_WAKEUP
    bne.n .L_0801961e                    @ 0x08019604
    movs r0, #1                          @ 0x08019606
    str.w r0, [r4, #0x118]               @ 0x08019608
    movs r0, r4                          @ 0x0801960C
    ldr.w r2, [r4, #0x5e4]               @ 0x0801960E
    ldr r2, [r2, #8]                     @ 0x08019612
    blx r2                               @ 0x08019614
    movs r0, r4                          @ 0x08019616
    bl fn_08017590                       @ 0x08019618
    pop {r4, pc}
.L_0801961e:
    movs r0, r4
    bl fn_08019718                       @ usbd_ctrl_unsupport -> STALL EP0
    pop {r4, pc}
    .p2alignw 2, 0x0000         @ align pool/data to 4 bytes
.L_lit_0801968c:
    .word RAM_USB_OTGFS_STATE1      @ SRAM: OTGFS device core state / EP config word (0x20003F80)
.L_lit_08019690:
    .word RAM_USB_OTG_STATE_BYTE    @ SRAM: Last .bss byte: OTGFS EP status byte (0x2000401B)
.L_lit_08019694:
    .word RAM_USB_OTGFS_STATE2      @ SRAM: OTGFS device core state variable 2 (0x20003F84)
.L_lit_08019698:
    .word RAM_USB_OTGFS_STATE3      @ SRAM: OTGFS device core state variable 3 (0x20003F88)
@ [v31-audit] fn_080196a0: usbd_std_clear_feature (52 B): handles USB CLEAR_FEATURE (Device).
.global fn_080196a0
.thumb_func
fn_080196a0:
    push {r4, lr}                        @ 0x080196A0
    movs r4, r0                          @ 0x080196A2
    ldrb.w r0, [r4, #0x112]              @ 0x080196A4
    .inst.n 0x1E80              @ subs r0, r0, #2                  ; 0x080196A8
    cmp r0, #1                           @ 0x080196AA
    bhi.n .L_080196cc                    @ 0x080196AC
    ldrh r0, [r1, #2]                    @ 0x080196AE
    cmp r0, #1                           @ 0x080196B0
    bne.n .L_080196ca                    @ 0x080196B2
    movs r0, #0                          @ 0x080196B4
    str.w r0, [r4, #0x118]               @ 0x080196B6
    movs r0, r4                          @ 0x080196BA
    ldr.w r2, [r4, #0x5e4]               @ 0x080196BC
    ldr r2, [r2, #8]                     @ 0x080196C0
    blx r2                               @ 0x080196C2
    movs r0, r4                          @ 0x080196C4
    bl fn_08017590                       @ 0x080196C6
.L_080196ca:
    b.n .L_080196d2                      @ 0x080196CA
.L_080196cc:
    movs r0, r4                          @ 0x080196CC
    bl fn_08019718                       @ 0x080196CE
.L_080196d2:
    pop {r4, pc}                         @ 0x080196D2
@ [v31-audit] fn_080196d4: usbd_parse_setup_packet (68 B): unpacks 8-byte USB SETUP packet.
.global fn_080196d4
.thumb_func
fn_080196d4:
    ldrb.w r2, [r0, #0x5cc]              @ 0x080196D4
    strb r2, [r1]                        @ 0x080196D8
    ldrb.w r2, [r0, #0x5cd]              @ 0x080196DA
    strb r2, [r1, #1]                    @ 0x080196DE
    ldrb.w r2, [r0, #0x5ce]              @ 0x080196E0
    ldrb.w r3, [r0, #0x5cf]              @ 0x080196E4
    lsls r3, r3, #8                      @ 0x080196E8
    adds r2, r3, r2                      @ 0x080196EA
    strh r2, [r1, #2]                    @ 0x080196EC
    ldrb.w r2, [r0, #0x5d0]              @ 0x080196EE
    ldrb.w r3, [r0, #0x5d1]              @ 0x080196F2
    lsls r3, r3, #8                      @ 0x080196F6
    adds r2, r3, r2                      @ 0x080196F8
    strh r2, [r1, #4]                    @ 0x080196FA
    ldrb.w r2, [r0, #0x5d2]              @ 0x080196FC
    ldrb.w r3, [r0, #0x5d3]              @ 0x08019700
    lsls r3, r3, #8                      @ 0x08019704
    adds r2, r3, r2                      @ 0x08019706
    strh r2, [r1, #6]                    @ 0x08019708
    ldrh r1, [r1, #6]                    @ 0x0801970A
    str.w r1, [r0, #0x140]               @ 0x0801970C
    movs r1, #1                          @ 0x08019710
    strb.w r1, [r0, #0x111]              @ 0x08019712
    bx lr                                @ 0x08019716
@ [v31-audit] fn_08019718: usbd_ctrl_unsupport (28 B): STALLs EP0 IN/OUT and re-arms SETUP.
.global fn_08019718
.thumb_func
fn_08019718:
    push {r4, lr}                        @ 0x08019718
    movs r4, r0                          @ 0x0801971A
    movs r1, #0x80                       @ 0x0801971C
    movs r0, r4                          @ 0x0801971E
    bl fn_080146ec                       @ 0x08019720
    movs r1, #0                          @ 0x08019724
    movs r0, r4                          @ 0x08019726
    bl fn_080146ec                       @ 0x08019728
    movs r0, r4                          @ 0x0801972C
    bl fn_08017e8e                       @ 0x0801972E
    pop {r4, pc}                         @ 0x08019732

@ ---- usb_desc_ascii_to_utf16le (stock 0x08019734) ----
@ Convert ASCII NUL-terminated string into USB UTF-16LE descriptor
.global usb_desc_ascii_to_utf16le
.thumb_func
usb_desc_ascii_to_utf16le:
    push {r3, r4, r5, r6, r7, lr}        @ 0x08019734
    movs r4, r0                          @ 0x08019736
    movs r5, r1                          @ 0x08019738
    movs r7, r2                          @ 0x0801973A
    movs r6, #0                          @ 0x0801973C
    cmp r4, #0                           @ 0x0801973E
    beq.n .L_08019780                    @ 0x08019740
    movs r0, r4                          @ 0x08019742
    bl strlen                            @ v00.31 (K6): use shared strlen in 06 instead of duplicate fn_08019782
    lsls r0, r0, #1                      @ 0x08019748
    .inst.n 0x1C80              @ adds r0, r0, #2                  ; 0x0801974A
    strh r0, [r7]                        @ 0x0801974C
    ldrh r0, [r7]                        @ 0x0801974E
    movs r1, r6                          @ 0x08019750
    uxtb r1, r1                          @ 0x08019752
    strb r0, [r5, r1]                    @ 0x08019754
    .inst.n 0x1C76              @ adds r6, r6, #1                  ; 0x08019756
    movs r0, #3                          @ 0x08019758
    movs r1, r6                          @ 0x0801975A
    uxtb r1, r1                          @ 0x0801975C
    strb r0, [r5, r1]                    @ 0x0801975E
    .inst.n 0x1C76              @ adds r6, r6, #1                  ; 0x08019760
    b.n .L_0801977a                      @ 0x08019762
.L_08019764:
    ldrb r0, [r4]                        @ 0x08019764
    movs r1, r6                          @ 0x08019766
    uxtb r1, r1                          @ 0x08019768
    strb r0, [r5, r1]                    @ 0x0801976A
    .inst.n 0x1C64              @ adds r4, r4, #1                  ; 0x0801976C
    .inst.n 0x1C76              @ adds r6, r6, #1                  ; 0x0801976E
    movs r0, #0                          @ 0x08019770
    movs r1, r6                          @ 0x08019772
    uxtb r1, r1                          @ 0x08019774
    strb r0, [r5, r1]                    @ 0x08019776
    .inst.n 0x1C76              @ adds r6, r6, #1                  ; 0x08019778
.L_0801977a:
    ldrb r0, [r4]                        @ 0x0801977A
    cmp r0, #0                           @ 0x0801977C
    bne.n .L_08019764                    @ 0x0801977E
.L_08019780:
    pop {r0, r4, r5, r6, r7, pc}         @ 0x08019780
@ v00.31 (K6): fn_08019782 (duplicate strlen) removed

@ ---- usbd_init (stock 0x08019798) ----
@ Initialize OTGFS USB device stack & descriptors [M3/M4 HLE hook]
.global usbd_init
.thumb_func
usbd_init:
    push.w {r4, r5, r6, r7, r8, lr}      @ 0x08019798
    movs r4, r0                          @ 0x0801979C
    movs r5, r1                          @ 0x0801979E
    movs r6, r2                          @ 0x080197A0
    movs r7, r3                          @ 0x080197A2
    ldr.w r8, [sp, #0x18]                @ 0x080197A4
    movs r0, r4                          @ 0x080197A8
    bl fn_08018048                       @ 0x080197AA
    movs r0, r4                          @ 0x080197AE
    bl fn_080197d6                       @ 0x080197B0
    str.w r7, [r4, #0x5e4]               @ 0x080197B4
    str.w r8, [r4, #0x5e8]               @ 0x080197B8
    str.w r6, [r4, #0x5ec]               @ 0x080197BC
    movs r1, r5                          @ 0x080197C0
    uxtb r1, r1                          @ 0x080197C2
    movs r0, r4                          @ 0x080197C4
    bl fn_08014524                       @ 0x080197C6
    ldr.w r0, [r4, #0x5e8]               @ 0x080197CA
    ldr r0, [r0]                         @ 0x080197CE
    blx r0                               @ 0x080197D0
    pop.w {r4, r5, r6, r7, r8, pc}       @ 0x080197D2
@ [v31-audit] fn_080197d6: usbd_dummy_nop (4 B): empty bx lr stub.
.global fn_080197d6
.thumb_func
fn_080197d6:
    movs r0, #0                          @ 0x080197D6
    bx lr                                @ 0x080197D8
@ [v31-audit] fn_080197da: usbd_setup_stage_handler (82 B): parses SETUP and routes by recipient (Device/Interface/Endpoint).
.global fn_080197da
.thumb_func
fn_080197da:
    push {r2, r3, r4, lr}                @ 0x080197DA
    movs r4, r0                          @ 0x080197DC
    mov r1, sp                           @ 0x080197DE
    movs r0, r4                          @ 0x080197E0
    bl fn_080196d4                       @ 0x080197E2
    ldrb.w r0, [sp]                      @ 0x080197E6
    ands r0, r0, #0x1f                   @ 0x080197EA
    uxtb r0, r0                          @ 0x080197EE
    cmp r0, #0                           @ 0x080197F0
    beq.n .L_080197fc                    @ 0x080197F2
    cmp r0, #2                           @ 0x080197F4
    beq.n .L_08019810                    @ 0x080197F6
    blo.n .L_08019806                    @ 0x080197F8
    b.n .L_0801981a                      @ 0x080197FA
.L_080197fc:
    mov r1, sp                           @ 0x080197FC
    movs r0, r4                          @ 0x080197FE
    bl fn_08019138                       @ 0x08019800
    b.n .L_08019828                      @ 0x08019804
.L_08019806:
    mov r1, sp                           @ 0x08019806
    movs r0, r4                          @ 0x08019808
    bl fn_08019190                       @ 0x0801980A
    b.n .L_08019828                      @ 0x0801980E
.L_08019810:
    mov r1, sp                           @ 0x08019810
    movs r0, r4                          @ 0x08019812
    bl fn_080191e2                       @ 0x08019814
    b.n .L_08019828                      @ 0x08019818
.L_0801981a:
    ldrb.w r1, [sp]                      @ 0x0801981A
    ands r1, r1, #0x80                   @ 0x0801981E
    movs r0, r4                          @ 0x08019822
    bl fn_080146ec                       @ 0x08019824
.L_08019828:
    movs r0, #0                          @ 0x08019828
    pop {r1, r2, r4, pc}                 @ 0x0801982A
@ [v31-audit] fn_0801982c: usbd_data_out_stage_handler (136 B): handles EP0 control OUT / class OUT completion.
.global fn_0801982c
.thumb_func
fn_0801982c:
    push {r4, lr}                        @ 0x0801982C
    movs r4, r0                          @ 0x0801982E
    movs r0, r1                          @ 0x08019830
    uxtb r0, r0                          @ 0x08019832
    cmp r0, #0                           @ 0x08019834
    bne.n .L_08019892                    @ 0x08019836
    adds.w r1, r4, #0x374                @ 0x08019838
    ldrb.w r0, [r4, #0x111]              @ 0x0801983C
    cmp r0, #3                           @ 0x08019840
    bne.n .L_080198b0                    @ 0x08019842
    ldr r0, [r1, #8]                     @ 0x08019844
    ldr r2, [r1, #0x1c]                  @ 0x08019846
    cmp r0, r2                           @ 0x08019848
    bhs.n .L_0801986e                    @ 0x0801984A
    ldr r2, [r1, #0x1c]                  @ 0x0801984C
    ldr r0, [r1, #8]                     @ 0x0801984E
    subs r2, r2, r0                      @ 0x08019850
    str r2, [r1, #0x1c]                  @ 0x08019852
    ldr r0, [r1, #0x1c]                  @ 0x08019854
    ldr r2, [r1, #8]                     @ 0x08019856
    cmp r0, r2                           @ 0x08019858
    bhs.n .L_08019860                    @ 0x0801985A
    ldr r2, [r1, #0x1c]                  @ 0x0801985C
    b.n .L_08019862                      @ 0x0801985E
.L_08019860:
    ldr r2, [r1, #8]                     @ 0x08019860
.L_08019862:
    uxth r2, r2                          @ 0x08019862
    ldr r1, [r1, #0xc]                   @ 0x08019864
    movs r0, r4                          @ 0x08019866
    bl fn_0801757a                       @ 0x08019868
    b.n .L_080198b0                      @ 0x0801986C
.L_0801986e:
    ldr.w r0, [r4, #0x5e4]               @ 0x0801986E
    ldr r0, [r0, #0x10]                  @ 0x08019872
    cmp r0, #0                           @ 0x08019874
    beq.n .L_0801988a                    @ 0x08019876
    ldrb.w r0, [r4, #0x112]              @ 0x08019878
    cmp r0, #3                           @ 0x0801987C
    bne.n .L_0801988a                    @ 0x0801987E
    movs r0, r4                          @ 0x08019880
    ldr.w r1, [r4, #0x5e4]               @ 0x08019882
    ldr r1, [r1, #0x10]                  @ 0x08019886
    blx r1                               @ 0x08019888
.L_0801988a:
    movs r0, r4                          @ 0x0801988A
    bl fn_08017590                       @ 0x0801988C
    b.n .L_080198b0                      @ 0x08019890
.L_08019892:
    ldr.w r0, [r4, #0x5e4]               @ 0x08019892
    ldr r0, [r0, #0x18]                  @ 0x08019896
    cmp r0, #0                           @ 0x08019898
    beq.n .L_080198b0                    @ 0x0801989A
    ldrb.w r0, [r4, #0x112]              @ 0x0801989C
    cmp r0, #3                           @ 0x080198A0
    bne.n .L_080198b0                    @ 0x080198A2
    uxtb r1, r1                          @ 0x080198A4
    movs r0, r4                          @ 0x080198A6
    ldr.w r2, [r4, #0x5e4]               @ 0x080198A8
    ldr r2, [r2, #0x18]                  @ 0x080198AC
    blx r2                               @ 0x080198AE
.L_080198b0:
    movs r0, #0                          @ 0x080198B0
    pop {r4, pc}                         @ 0x080198B2
@ [v31-audit] fn_080198b4: usbd_data_in_stage_handler (216 B): handles EP0 control IN continuation / class IN completion.
.global fn_080198b4
.thumb_func
fn_080198b4:
    push {r3, r4, r5, lr}                @ 0x080198B4
    movs r4, r0                          @ 0x080198B6
    movs r0, r1                          @ 0x080198B8
    uxtb r0, r0                          @ 0x080198BA
    cmp r0, #0                           @ 0x080198BC
    bne.n .L_0801996a                    @ 0x080198BE
    adds.w r5, r4, #0x11c                @ 0x080198C0
    ldrb.w r0, [r4, #0x111]              @ 0x080198C4
    cmp r0, #2                           @ 0x080198C8
    bne.n .L_08019988                    @ 0x080198CA (v00.31 D5: dead HS test mode check removed)
    ldr r0, [r5, #8]                     @ 0x080198CC
    ldr r1, [r5, #0x1c]                  @ 0x080198CE
    cmp r0, r1                           @ 0x080198D0
    bhs.n .L_080198f6                    @ 0x080198D2
    ldr r1, [r5, #0x1c]                  @ 0x080198D4
    ldr r0, [r5, #8]                     @ 0x080198D6
    subs r1, r1, r0                      @ 0x080198D8
    str r1, [r5, #0x1c]                  @ 0x080198DA
    ldr r2, [r5, #0x1c]                  @ 0x080198DC
    uxth r2, r2                          @ 0x080198DE
    ldr r1, [r5, #0xc]                   @ 0x080198E0
    movs r0, r4                          @ 0x080198E2
    bl fn_08017564                       @ 0x080198E4
    movs r3, #0                          @ 0x080198E8
    movs r2, #0                          @ 0x080198EA
    movs r1, #0                          @ 0x080198EC
    movs r0, r4                          @ 0x080198EE
    bl usbd_ept_recv                     @ 0x080198F0 | Arm OUT endpoint RX buffer [M3/M4 HLE hook]
    b.n .L_08019988                      @ 0x080198F4
.L_080198f6:
    ldr r0, [r5, #0x20]                  @ 0x080198F6
    ldr r1, [r5, #8]                     @ 0x080198F8
    udiv r2, r0, r1                      @ 0x080198FA
    mls r0, r1, r2, r0                   @ 0x080198FE
    cmp r0, #0                           @ 0x08019902
    bne.n .L_08019932                    @ 0x08019904
    ldr r0, [r5, #0x20]                  @ 0x08019906
    ldr r1, [r5, #8]                     @ 0x08019908
    cmp r0, r1                           @ 0x0801990A
    blo.n .L_08019932                    @ 0x0801990C
    ldr r0, [r5, #0x20]                  @ 0x0801990E
    ldr r1, [r5, #0x24]                  @ 0x08019910
    cmp r0, r1                           @ 0x08019912
    bhs.n .L_08019932                    @ 0x08019914
    movs r2, #0                          @ 0x08019916
    movs r1, #0                          @ 0x08019918
    movs r0, r4                          @ 0x0801991A
    bl fn_08017564                       @ 0x0801991C
    movs r0, #0                          @ 0x08019920
    str r0, [r5, #0x24]                  @ 0x08019922
    movs r3, #0                          @ 0x08019924
    movs r2, #0                          @ 0x08019926
    movs r1, #0                          @ 0x08019928
    movs r0, r4                          @ 0x0801992A
    bl usbd_ept_recv                     @ 0x0801992C | Arm OUT endpoint RX buffer [M3/M4 HLE hook]
    b.n .L_08019988                      @ 0x08019930
.L_08019932:
    ldr.w r0, [r4, #0x5e4]               @ 0x08019932
    ldr r0, [r0, #0xc]                   @ 0x08019936
    cmp r0, #0                           @ 0x08019938
    beq.n .L_0801994e                    @ 0x0801993A
    ldrb.w r0, [r4, #0x112]              @ 0x0801993C
    cmp r0, #3                           @ 0x08019940
    bne.n .L_0801994e                    @ 0x08019942
    movs r0, r4                          @ 0x08019944
    ldr.w r1, [r4, #0x5e4]               @ 0x08019946
    ldr r1, [r1, #0xc]                   @ 0x0801994A
    blx r1                               @ 0x0801994C
.L_0801994e:
    movs r0, r4                          @ 0x0801994E
    bl fn_080175b4                       @ 0x08019950
    b.n .L_08019988                      @ v00.31 D5: dead HS test mode check removed
.L_0801996a:
    ldr.w r0, [r4, #0x5e4]               @ 0x0801996A
    ldr r0, [r0, #0x14]                  @ 0x0801996E
    cmp r0, #0                           @ 0x08019970
    beq.n .L_08019988                    @ 0x08019972
    ldrb.w r0, [r4, #0x112]              @ 0x08019974
    cmp r0, #3                           @ 0x08019978
    bne.n .L_08019988                    @ 0x0801997A
    uxtb r1, r1                          @ 0x0801997C
    movs r0, r4                          @ 0x0801997E
    ldr.w r2, [r4, #0x5e4]               @ 0x08019980
    ldr r2, [r2, #0x14]                  @ 0x08019984
    blx r2                               @ 0x08019986
.L_08019988:
    movs r0, #0                          @ 0x08019988
    pop {r1, r4, r5, pc}                 @ 0x0801998A
@ fn_0801998c (usbd_set_hs_test_mode, 16 B) removed in v00.31 (D5)
@ [v31-audit] fn_0801999c: usbd_reset_callback (48 B): opens EP0 IN/OUT (64 B MPS) and resets class state.
.global fn_0801999c
.thumb_func
fn_0801999c:
    push {r4, lr}                        @ 0x0801999C
    movs r4, r0                          @ 0x0801999E
    movs r3, #0                          @ 0x080199A0
    movs r2, #0x40                       @ 0x080199A2
    movs r1, #0                          @ 0x080199A4
    movs r0, r4                          @ 0x080199A6
    bl fn_080145be                       @ 0x080199A8
    movs r3, #0                          @ 0x080199AC
    movs r2, #0x40                       @ 0x080199AE
    movs r1, #0x80                       @ 0x080199B0
    movs r0, r4                          @ 0x080199B2
    bl fn_080145be                       @ 0x080199B4
    movs r0, #1                          @ 0x080199B8
    strb.w r0, [r4, #0x112]              @ 0x080199BA
    ldrb r0, [r4, #2]                    @ 0x080199BE
    ldr.w r1, [r4, #0x5e8]               @ 0x080199C0
    ldr r1, [r1, #4]                     @ 0x080199C4
    blx r1                               @ 0x080199C6
    movs r0, #0                          @ 0x080199C8
    pop {r4, pc}                         @ 0x080199CA
@ [v31-audit] fn_080199cc: usbd_suspend_callback (30 B): saves conn_state and invokes suspend callback.
.global fn_080199cc
.thumb_func
fn_080199cc:
    push {r4, lr}                        @ 0x080199CC
    movs r4, r0                          @ 0x080199CE
    ldr.w r0, [r4, #0x5e8]               @ 0x080199D0
    ldr r0, [r0, #0x10]                  @ 0x080199D4
    blx r0                               @ 0x080199D6
    ldrb.w r0, [r4, #0x113]              @ 0x080199D8
    strb.w r0, [r4, #0x112]              @ 0x080199DC
    movs r0, #3                          @ 0x080199E0
    strb.w r0, [r4, #0x112]              @ 0x080199E2
    movs r0, #0                          @ 0x080199E6
    pop {r4, pc}                         @ 0x080199E8
@ [v31-audit] fn_080199ea: usbd_wakeup_callback (28 B): restores conn_state and invokes wakeup callback.
.global fn_080199ea
.thumb_func
fn_080199ea:
    push {r7, lr}                        @ 0x080199EA
    ldrb.w r1, [r0, #0x112]              @ 0x080199EC
    strb.w r1, [r0, #0x113]              @ 0x080199F0
    movs r1, #4                          @ 0x080199F4
    strb.w r1, [r0, #0x112]              @ 0x080199F6
    ldr.w r0, [r0, #0x5e8]               @ 0x080199FA
    ldr r0, [r0, #0xc]                   @ 0x080199FE
    blx r0                               @ 0x08019A00
    movs r0, #0                          @ 0x08019A02
    pop {r1, pc}                         @ 0x08019A04
@ [v31-audit] fn_08019a06: usbd_sof_callback (24 B): invokes class SOF handler if non-NULL.
.global fn_08019a06
.thumb_func
fn_08019a06:
    push {r7, lr}                        @ 0x08019A06
    ldr.w r1, [r0, #0x5e4]               @ 0x08019A08
    ldr r1, [r1, #0x1c]                  @ 0x08019A0C
    cmp r1, #0                           @ 0x08019A0E
    beq.n .L_08019a1a                    @ 0x08019A10
    ldr.w r1, [r0, #0x5e4]               @ 0x08019A12
    ldr r1, [r1, #0x1c]                  @ 0x08019A16
    blx r1                               @ 0x08019A18
.L_08019a1a:
    movs r0, #0                          @ 0x08019A1A
    pop {r1, pc}                         @ 0x08019A1C
@ [v31-audit] fn_08019a1e: usbd_class_init_wrapper (28 B): invokes class init_handler and user configured callback.
.global fn_08019a1e
.thumb_func
fn_08019a1e:
    push {r4, lr}                        @ 0x08019A1E
    movs r4, r0                          @ 0x08019A20
    uxtb r1, r1                          @ 0x08019A22
    movs r0, r4                          @ 0x08019A24
    ldr.w r2, [r4, #0x5e4]               @ 0x08019A26
    ldr r2, [r2]                         @ 0x08019A2A
    blx r2                               @ 0x08019A2C
    ldr.w r0, [r4, #0x5e8]               @ 0x08019A2E
    ldr r0, [r0, #8]                     @ 0x08019A32
    blx r0                               @ 0x08019A34
    movs r0, #0                          @ 0x08019A36
    pop {r4, pc}                         @ 0x08019A38
@ [v31-audit] fn_08019a3a: usbd_class_clear_wrapper (16 B): invokes class clear_handler.
.global fn_08019a3a
.thumb_func
fn_08019a3a:
    push {r7, lr}                        @ 0x08019A3A
    uxtb r1, r1                          @ 0x08019A3C
    ldr.w r2, [r0, #0x5e4]               @ 0x08019A3E
    ldr r2, [r2, #4]                     @ 0x08019A42
    blx r2                               @ 0x08019A44
    movs r0, #0                          @ 0x08019A46
    pop {r1, pc}                         @ 0x08019A48
@ [v31-audit] fn_08019a4a: usbd_iso_in_incplt_wrapper (14 B): invokes class iso_in_incplt handler.
.global fn_08019a4a
.thumb_func
fn_08019a4a:
    push {r7, lr}                        @ 0x08019A4A
    ldr.w r1, [r0, #0x5e4]               @ 0x08019A4C
    ldr r1, [r1, #0x20]                  @ 0x08019A50
    blx r1                               @ 0x08019A52
    movs r0, #0                          @ 0x08019A54
    pop {r1, pc}                         @ 0x08019A56
@ [v31-audit] fn_08019a58: usbd_iso_out_incplt_wrapper (14 B): invokes class iso_out_incplt handler.
.global fn_08019a58
.thumb_func
fn_08019a58:
    push {r7, lr}                        @ 0x08019A58
    ldr.w r1, [r0, #0x5e4]               @ 0x08019A5A
    ldr r1, [r1, #0x24]                  @ 0x08019A5E
    blx r1                               @ 0x08019A60
    movs r0, #0                          @ 0x08019A62
    pop {r1, pc}                         @ 0x08019A64
@ [v31-audit] fn_08019a66: usbd_connect_callback (22 B): marks udev connected and invokes user callback.
.global fn_08019a66
.thumb_func
fn_08019a66:
    push {r4, lr}                        @ 0x08019A66
    movs r4, r0                          @ 0x08019A68
    ldr.w r0, [r4, #0x5e8]               @ 0x08019A6A
    ldr r0, [r0, #0x14]                  @ 0x08019A6E
    blx r0                               @ 0x08019A70
    movs r0, #1                          @ 0x08019A72
    strb.w r0, [r4, #0x115]              @ 0x08019A74
    movs r0, #0                          @ 0x08019A78
    pop {r4, pc}                         @ 0x08019A7A
@ [v31-audit] fn_08019a7c: usbd_disconnect_callback (36 B): clears connected state and invokes class clear + user callback.
.global fn_08019a7c
.thumb_func
fn_08019a7c:
    push {r4, lr}                        @ 0x08019A7C
    movs r4, r0                          @ 0x08019A7E
    ldr.w r0, [r4, #0x5e8]               @ 0x08019A80
    ldr r0, [r0, #0x18]                  @ 0x08019A84
    blx r0                               @ 0x08019A86
    movs r1, #0                          @ 0x08019A88
    movs r0, r4                          @ 0x08019A8A
    ldr.w r2, [r4, #0x5e4]               @ 0x08019A8C
    ldr r2, [r2, #4]                     @ 0x08019A90
    blx r2                               @ 0x08019A92
    movs r0, #0                          @ 0x08019A94
    strb.w r0, [r4, #0x115]              @ 0x08019A96
    movs r0, #0                          @ 0x08019A9A
    pop {r4, pc}                         @ 0x08019A9C
    movs r0, r0                          @ 0x08019A9E

@ ---- main (stock 0x08019AA0) ----
@ Application main(): init HW/presets/USB/SAM2635, boot splash, infinite main poll loop (0x08019CB6)
.global main
.thumb_func
main:
    push.w {r3, r4, r5, r6, r7, r8, sb, lr} @ 8-byte aligned; [sp] reserved for usbd_init 5th arg
    mov.w r1, #0xa000                    @ 0x08019AB0
    movs.w r0, #0x8000000                @ 0x08019AB4
    bl fn_0801666e                       @ 0x08019AB8 (SCB->VTOR = 0x0800A000)
@ v00.31 (R2): app_bootloader_self_update check & call removed
.L_08019ad8:
    bl fn_080138b8                       @ 0x08019AD8
    bl fn_08012100                       @ 0x08019ADC
    bl mod_crt_init                      @ Zero-initialize upper SRAM .mod_bss (0x20005020..0x20007FFF)
    bl mod_v31_early_init                @ v00.31: initialize v31_core & RAM pad velocity LUT before TMR3 starts
    ldr.n r5, .L_lit_08019da4            @ 0x08019AE0 | SRAM: Monotonic 50 kHz (20 us) tick counter incremented in SysTick_Handler (0x20003F20)
    ldrd r0, r1, [r5]                    @ 0x08019AE2
.global main_boot_wait_0
main_boot_wait_0:
.L_08019ae6:
    movs r2, r0                          @ 0x08019AE6
    movs r3, r1                          @ 0x08019AE8
    ldrd r6, r7, [r5]                    @ 0x08019AEA
    subs r2, r6, r2                      @ 0x08019AEE
    sbcs.w r3, r7, r3                    @ 0x08019AF0
    movw r6, #0x1388                     @ 0x08019AF4
    movs r7, #0                          @ 0x08019AF8
    cmp r3, r7                           @ 0x08019AFA
    blo.n .L_08019ae6                    @ 0x08019AFC
    bhi.n .L_08019b04                    @ 0x08019AFE
    cmp r2, r6                           @ 0x08019B00
    blo.n .L_08019ae6                    @ 0x08019B02
.L_08019b04:
    movs r1, #4                          @ 0x08019B04
    ldr.n r0, .L_lit_08019da8            @ 0x08019B06 | HW/Fixed: GPIOD (PD2 SAM2635 RESET_N active-LOW) (0x40011400)
    bl fn_0800c442                       @ 0x08019B08
    ldrd r0, r1, [r5]                    @ 0x08019B0C
.global main_boot_wait_1
.global main_boot_wait_2
.global main_boot_wait_3
main_boot_wait_1:
main_boot_wait_2:
main_boot_wait_3:
.L_08019b10:
    movs r2, r0                          @ 0x08019B10
    movs r3, r1                          @ 0x08019B12
    ldrd r6, r7, [r5]                    @ 0x08019B14
    subs r2, r6, r2                      @ 0x08019B18
    sbcs.w r3, r7, r3                    @ 0x08019B1A
    movw r6, #0x1388                     @ 0x08019B1E
    movs r7, #0                          @ 0x08019B22
    cmp r3, r7                           @ 0x08019B24
    blo.n .L_08019b10                    @ 0x08019B26
    bhi.n .L_08019b2e                    @ 0x08019B28
    cmp r2, r6                           @ 0x08019B2A
    blo.n .L_08019b10                    @ 0x08019B2C
.L_08019b2e:
    bl led_clear_all                     @ 0x08019B2E | Clear all 24 LEDs in PWM buffer
    bl oled_init                         @ 0x08019B32 | Full SSD1306 startup sequence, GPIO/SPI2/DMA1_Ch5 init 
@ v00.31 (R2, R3): "Upgrade - Completed" banner, main_boot_wait_2/3 & NOTE REPEAT+TAP TEMPO OLED burn-in test removed
.L_08019c44:
    ldr.n r4, .L_lit_08019dc8            @ 0x08019C44 | SRAM: OTGFS USB device stack handle (`udev`, +0x112=0x20000546 conn_state) (0x20000434)
    ldr.n r0, .L_lit_08019dcc            @ 0x08019C46 | SRAM: USBD user lifecycle callback table (0x20000408)
    str r0, [sp]                         @ 0x08019C48
    ldr.n r3, .L_lit_08019dd0            @ 0x08019C4A | SRAM: OTGFS USB device class handler vtable (init/clear/setup/in/out) (0x200002A0)
    ldr.n r2, .L_lit_08019dd4            @ 0x08019C4C | SRAM: USBD descriptor getter vtable (device/lang/mfr/prod/sn/cfg) (0x200003B8)
    movs r1, #1                          @ 0x08019C4E
    movs r0, r4                          @ 0x08019C50
    bl usbd_init                         @ 0x08019C52 | Initialize OTGFS USB device stack & descriptors [M3/M4 
    bl fn_0800c7f4                       @ 0x08019C56
    bl fn_08019e0a                       @ 0x08019C5A
    bl fn_080142f8                       @ 0x08019C66
    movs r1, r0                          @ 0x08019C6A
    uxtb r1, r1                          @ 0x08019C6C
    cmp r1, #8                           @ 0x08019C6E
    blt.n .L_08019c74                    @ 0x08019C70
    movs r0, #0                          @ 0x08019C72
.L_08019c74:
    movs r1, #0                          @ 0x08019C74
    uxtb r0, r0                          @ 0x08019C76
    bl fav_load_slot                     @ 0x08019C78 | Wear-leveled read of 215-byte preset from Flash page 0x
    bl fn_08012eac                       @ 0x08019C7C
    bl fn_080147d0                       @ 0x08019C80
    bl keybed_hw_init_vars               @ 0x08019C84 | Initialize keybed scan state & timing variables
    bl btn_fsm_init                      @ 0x08019C88 | Initialize 12 front-panel button debounce state structs
    bl sam_boot_init                     @ 0x08019C8C | Send SAM2635 boot stream: CODEC Port 0x12=0x0079 (0 dB)
    bl mod_v31_post_boot_sync            @ v00.31: sync loaded Favorite/SAM state & default LEDs
    movs r0, #1                          @ 0x08019C90
    ldr.n r1, .L_lit_08019dd8            @ 0x08019C92 | SRAM: Boot OLED splash / standalone auto-enable state (0x20003FEE)
    strb r0, [r1]                        @ 0x08019C94
    ldrd r0, r1, [r5]                    @ 0x08019C96
    ldr.n r2, .L_lit_08019ddc            @ 0x08019C9A | SRAM: 50 ms / 10 ms encoder detent throttle timestamp (0x20003EC8)
    strd r0, r1, [r2]                    @ 0x08019C9C
.L_08019caa:
    movs r0, #1                          @ 0x08019CAA
    ldr.n r1, .L_lit_08019de0            @ 0x08019CAC | SRAM: 1 to enable SysTick MatrixScan + LedPwm (0x20003FEC)
    strb r0, [r1]                        @ 0x08019CAE

@ ---- main_loop_head (stock 0x08019CB6, Factory Test & Snake removed in v00.26) ----
.global main_loop_head
.thumb_func
main_loop_head:
.L_08019cca:
    bl fn_0800dee0                       @ 0x08019CCA
    bl knobs_poll_service                @ 0x08019CCE | Scan K1..K4 w/ soft-takeover: Bank A (CC 74/71/91/93) &
    bl fn_0800a486                       @ 0x08019CD2
    bl battery_monitor_poll              @ 0x08019CD6 | Sample PA5 ADC ch16: < 0xA6B -> PA15 AMP_MUTE=1, +200 m
    bl fn_08011228                       @ 0x08019CDA
    bl usb_hid_poll_rx                   @ 0x08019CDE | Poll RAM_USB_HID_RX_FLAG (55 4F <cmd>) -> reply 55 49 E
    bl mod_v31_tick                      @ v00.31: 24 PPQN master clock, Looper, Metronome, ISR queues, LED/OLED
    ldr.n r0, .L_lit_08019dd8            @ 0x08019CE2 | SRAM: Boot OLED splash / standalone auto-enable state (0x20003FEE)
    ldrb r1, [r0]                        @ 0x08019CE4
    cmp r1, #1                           @ 0x08019CE6
    bne.n main_loop_head                 @ 0x08019CE8
    ldrb.w r1, [r4, #0x112]              @ 0x08019CEA
    cmp r1, #3                           @ 0x08019CEE
    bne.n main_standalone_check          @ 0x08019CF0
    movs r1, #0                          @ 0x08019CF2
    strb r1, [r0]                        @ 0x08019CF4
    b.n main_loop_head                   @ 0x08019CF6

@ ---- main_standalone_check (stock 0x08019CF8) ----
@ 1 s USB-disconnect check -> auto-enable Internal Sounds (Voice 0 + Kit 0)
.global main_standalone_check
.thumb_func
main_standalone_check:
    ldr.n r1, .L_lit_08019ddc            @ 0x08019CF8 | SRAM: 50 ms / 10 ms encoder detent throttle timestamp (0x20003EC8)
    ldrd r2, r3, [r1]                    @ 0x08019CFA
    ldrd r8, sb, [r5]                    @ 0x08019CFE
    subs.w r2, r8, r2                    @ 0x08019D02
    sbcs.w r3, sb, r3                    @ 0x08019D06
    movw r8, #0xc351                     @ 0x08019D0A
    movs.w sb, #0                        @ 0x08019D0E
    cmp r3, sb                           @ 0x08019D12
    blo.n main_loop_head                 @ 0x08019D14
    bhi.n .L_08019d1c                    @ 0x08019D16
    cmp r2, r8                           @ 0x08019D18
    blo.n main_loop_head                 @ 0x08019D1A
.L_08019d1c:
    movs r1, #0                          @ 0x08019D1C
    strb r1, [r0]                        @ 0x08019D1E
    ldr.n r0, .L_lit_08019de8            @ 0x08019D20 | SRAM: 1 when Internal Sounds speaker/SAM2635 output is ON (0x20004003)
    ldrb r0, [r0]                        @ 0x08019D22
    cmp r0, #0                           @ 0x08019D24
    bne.n main_loop_head                 @ 0x08019D26
    movs r1, #0                          @ 0x08019D28
    movs r0, #0                          @ 0x08019D2A
    bl sam_select_voice_or_kit           @ 0x08019D2C | Send Ch1 B0 00 00 C0 <pc> or Ch10 C9 <lut[kit]> (polls 
    movs r1, #0                          @ 0x08019D30
    movs r0, #1                          @ 0x08019D32
    bl sam_select_voice_or_kit           @ 0x08019D34 | Send Ch1 B0 00 00 C0 <pc> or Ch10 C9 <lut[kit]> (polls 
    movs r0, #1                          @ 0x08019D38
    bl sam_set_internal_sounds           @ 0x08019D3A | Toggle Internal Sounds: PA15 AMP_MUTE LOW/HIGH, LED 5, 
    b.n main_loop_head                   @ 0x08019D3E

@ ---- OTGFS1_IRQHandler (stock 0x08019D40) ----
@ USB OTGFS1 IRQ 67 handler -> calls usbd_core_irq_service(&udev)
.global OTGFS1_IRQHandler
.thumb_func
OTGFS1_IRQHandler:
    push {r7, lr}                        @ 0x08019D40
    ldr.n r0, .L_lit_08019dc8            @ 0x08019D42 | SRAM: OTGFS USB device stack handle (`udev`, +0x112=0x20000546 conn_state) (0x20000434)
    bl usbd_core_irq_service             @ 0x08019D44 | Artery OTGFS1 device core interrupt dispatcher
    pop {r0, pc}                         @ 0x08019D48

@ v00.31 (R2): app_bootloader_self_update removed
    .p2alignw 2, 0x0000         @ align literal pool to 4 bytes
.L_lit_08019da4:
    .word RAM_TICK_20US             @ SRAM: Monotonic 50 kHz (20 us) tick counter incremented in SysTick_Handler (0x20003F20)
.L_lit_08019da8:
    .word HW_GPIOD_BASE             @ HW/Fixed: GPIOD (PD2 SAM2635 RESET_N active-LOW) (0x40011400)
.L_lit_08019dc8:
    .word RAM_USBD_UDEV             @ SRAM: OTGFS USB device stack handle (`udev`, +0x112=0x20000546 conn_state) (0x20000434)
.L_lit_08019dcc:
    .word RAM_USBD_USER_CB          @ SRAM: USBD user lifecycle callback table (0x20000408)
.L_lit_08019dd0:
    .word RAM_USBD_CLASS_CB         @ SRAM: OTGFS USB device class handler vtable (init/clear/setup/in/out) (0x200002A0)
.L_lit_08019dd4:
    .word RAM_USBD_DESC_CB          @ SRAM: USBD descriptor getter vtable (device/lang/mfr/prod/sn/cfg) (0x200003B8)
.L_lit_08019dd8:
    .word RAM_BOOT_SPLASH_STATE     @ SRAM: Boot OLED splash / standalone auto-enable state (0x20003FEE)
.L_lit_08019ddc:
    .word RAM_ENC_THROTTLE_TICK     @ SRAM: 50 ms / 10 ms encoder detent throttle timestamp (0x20003EC8)
.L_lit_08019de0:
    .word RAM_SYSTICK_SCAN_EN       @ SRAM: 1 to enable SysTick MatrixScan + LedPwm (0x20003FEC)
.L_lit_08019de8:
    .word RAM_INTERNAL_SOUNDS_ON    @ SRAM: 1 when Internal Sounds speaker/SAM2635 output is ON (0x20004003)
@ [v31-audit] fn_08019df0: nvic_system_reset (26 B): writes SCB->AIRCR SYSRESETREQ; sole caller is battery_monitor_poll.
.global fn_08019df0
.thumb_func
fn_08019df0:
    dsb sy                               @ 0x08019DF0
    ldr.n r1, .L_lit_08019f94            @ 0x08019DF4 | HW/Fixed: Application Interrupt and Reset Control Register (0xE000ED0C)
    ldr r2, [r1]                         @ 0x08019DF6
    ands r2, r2, #0x700                  @ 0x08019DF8
    ldr.n r0, .L_lit_08019f98            @ 0x08019DFC
    orrs r2, r0                          @ 0x08019DFE
    str r2, [r1]                         @ 0x08019E00
    dsb sy                               @ 0x08019E02
.L_08019e06:
    nop                                  @ 0x08019E06
    b.n .L_08019e06                      @ 0x08019E08
@ [v31-audit] fn_08019e0a: battery_monitor_init (8 B): zeroes RAM_BATT_LOW_STATE at boot.
.global fn_08019e0a
.thumb_func
fn_08019e0a:
    movs r0, #0                          @ 0x08019E0A
    ldr.n r1, .L_lit_08019f9c            @ 0x08019E0C | SRAM: Low-battery shutdown state (0=OK, 1=warning/mute, 2=SAM powered down) (0x20003FFE)
    strb r0, [r1]                        @ 0x08019E0E
    bx lr                                @ 0x08019E10

@ ---- battery_monitor_poll (stock 0x08019E12) ----
@ Sample PA5 ADC ch16: < 0xA6B -> PA15 AMP_MUTE=1, +200 ms PD2 RESET_N=0, reset >= 0xB64
.global battery_monitor_poll
.thumb_func
battery_monitor_poll:
    push {r3, r4, r5, r6, r7, lr}        @ 0x08019E12
    ldr.n r4, .L_lit_08019fa0            @ 0x08019E14 | SRAM: Battery ADC monitor sample timestamp (0x20003F08)
    ldrd r0, r1, [r4]                    @ 0x08019E16
    ldr.n r5, .L_lit_08019fa4            @ 0x08019E1A | SRAM: Monotonic 50 kHz (20 us) tick counter incremented in SysTick_Handler (0x20003F20)
    ldrd r2, r3, [r5]                    @ 0x08019E1C
    subs r0, r2, r0                      @ 0x08019E20
    sbcs.w r1, r3, r1                    @ 0x08019E22
    cmp r1, #0                           @ 0x08019E26
    blo.w .L_08019f92                    @ 0x08019E28
    bhi.n .L_08019e34                    @ 0x08019E2C
    cmp r0, #0x33                        @ 0x08019E2E
    blo.w .L_08019f92                    @ 0x08019E30
.L_08019e34:
    ldrd r0, r1, [r5]                    @ 0x08019E34
    strd r0, r1, [r4]                    @ 0x08019E38
    movs r0, #0x10                       @ 0x08019E3C
    bl adc_get_channel                   @ 0x08019E3E | Return filtered 12-bit ADC value for logical channel 0.
    movs r7, r0                          @ 0x08019E42
    ldr.n r6, .L_lit_08019f9c            @ 0x08019E44 | SRAM: Low-battery shutdown state (0=OK, 1=warning/mute, 2=SAM powered down) (0x20003FFE)
    ldrb r0, [r6]                        @ 0x08019E46
    cmp r0, #0                           @ 0x08019E48
    beq.n .L_08019e5c                    @ 0x08019E4A
    cmp r0, #2                           @ 0x08019E4C
    beq.n .L_08019ec8                    @ 0x08019E4E
    blo.n .L_08019e76                    @ 0x08019E50
    cmp r0, #4                           @ 0x08019E52
    beq.w .L_08019f78                    @ 0x08019E54
    blo.n .L_08019f00                    @ 0x08019E58
    b.n .L_08019f92                      @ 0x08019E5A
.L_08019e5c:
    uxth r7, r7                          @ 0x08019E5C
    movw r0, #0xb26                      @ 0x08019E5E
    cmp r7, r0                           @ 0x08019E62
    bge.n .L_08019e74                    @ 0x08019E64
    ldrd r0, r1, [r5]                    @ 0x08019E66
    ldr.n r2, .L_lit_08019fa8            @ 0x08019E6A | SRAM: Low-battery shutdown 2-stage PA15->PD2 timer (0x20003F10)
    strd r0, r1, [r2]                    @ 0x08019E6C
    movs r0, #1                          @ 0x08019E70
    strb r0, [r6]                        @ 0x08019E72
.L_08019e74:
    b.n .L_08019f92                      @ 0x08019E74
.L_08019e76:
    movs r0, r7                          @ 0x08019E76
    uxth r0, r0                          @ 0x08019E78
    movw r1, #0xb65                      @ 0x08019E7A
    cmp r0, r1                           @ 0x08019E7E
    blt.n .L_08019e88                    @ 0x08019E80
    movs r0, #0                          @ 0x08019E82
    strb r0, [r6]                        @ 0x08019E84
    b.n .L_08019ec6                      @ 0x08019E86
.L_08019e88:
    uxth r7, r7                          @ 0x08019E88
    movw r0, #0xa6b                      @ 0x08019E8A
    cmp r7, r0                           @ 0x08019E8E
    bge.n .L_08019ea2                    @ 0x08019E90
    ldrd r0, r1, [r5]                    @ 0x08019E92
    ldr.n r2, .L_lit_08019fa8            @ 0x08019E96 | SRAM: Low-battery shutdown 2-stage PA15->PD2 timer (0x20003F10)
    strd r0, r1, [r2]                    @ 0x08019E98
    movs r0, #3                          @ 0x08019E9C
    strb r0, [r6]                        @ 0x08019E9E
    b.n .L_08019ec6                      @ 0x08019EA0
.L_08019ea2:
    ldr.n r0, .L_lit_08019fa8            @ 0x08019EA2 | SRAM: Low-battery shutdown 2-stage PA15->PD2 timer (0x20003F10)
    ldrd r0, r1, [r0]                    @ 0x08019EA4
    ldrd r2, r3, [r5]                    @ 0x08019EA8
    subs r0, r2, r0                      @ 0x08019EAC
    sbcs.w r1, r3, r1                    @ 0x08019EAE
    movw r2, #0x1389                     @ 0x08019EB2
    movs r3, #0                          @ 0x08019EB6
    cmp r1, r3                           @ 0x08019EB8
    blo.n .L_08019ec6                    @ 0x08019EBA
    bhi.n .L_08019ec2                    @ 0x08019EBC
    cmp r0, r2                           @ 0x08019EBE
    blo.n .L_08019ec6                    @ 0x08019EC0
.L_08019ec2:
    movs r0, #2                          @ 0x08019EC2
    strb r0, [r6]                        @ 0x08019EC4
.L_08019ec6:
    b.n .L_08019f92                      @ 0x08019EC6
.L_08019ec8:
    movs r0, #1                          @ 0x08019EC8
    bl fn_0801171c                       @ 0x08019ECA
    movs r0, r7                          @ 0x08019ECE
    uxth r0, r0                          @ 0x08019ED0
    movw r1, #0xb65                      @ 0x08019ED2
    cmp r0, r1                           @ 0x08019ED6
    blt.n .L_08019ee6                    @ 0x08019ED8
    movs r0, #0                          @ 0x08019EDA
    bl fn_0801171c                       @ 0x08019EDC
    movs r0, #0                          @ 0x08019EE0
    strb r0, [r6]                        @ 0x08019EE2
    b.n .L_08019efe                      @ 0x08019EE4
.L_08019ee6:
    uxth r7, r7                          @ 0x08019EE6
    movw r0, #0xa6b                      @ 0x08019EE8
    cmp r7, r0                           @ 0x08019EEC
    bge.n .L_08019efe                    @ 0x08019EEE
    ldrd r0, r1, [r5]                    @ 0x08019EF0
    ldr.n r2, .L_lit_08019fa8            @ 0x08019EF4 | SRAM: Low-battery shutdown 2-stage PA15->PD2 timer (0x20003F10)
    strd r0, r1, [r2]                    @ 0x08019EF6
    movs r0, #3                          @ 0x08019EFA
    strb r0, [r6]                        @ 0x08019EFC
.L_08019efe:
    b.n .L_08019f92                      @ 0x08019EFE
.L_08019f00:
    uxth r7, r7                          @ 0x08019F00
    movw r0, #0xa6c                      @ 0x08019F02
    cmp r7, r0                           @ 0x08019F06
    blt.n .L_08019f10                    @ 0x08019F08
    movs r0, #2                          @ 0x08019F0A
    strb r0, [r6]                        @ 0x08019F0C
    b.n .L_08019f76                      @ 0x08019F0E
.L_08019f10:
    ldr.n r0, .L_lit_08019fa8            @ 0x08019F10 | SRAM: Low-battery shutdown 2-stage PA15->PD2 timer (0x20003F10)
    ldrd r0, r1, [r0]                    @ 0x08019F12
    ldrd r2, r3, [r5]                    @ 0x08019F16
    subs r0, r2, r0                      @ 0x08019F1A
    sbcs.w r1, r3, r1                    @ 0x08019F1C
    movw r2, #0x1389                     @ 0x08019F20
    movs r3, #0                          @ 0x08019F24
    cmp r1, r3                           @ 0x08019F26
    blo.n .L_08019f76                    @ 0x08019F28
    bhi.n .L_08019f30                    @ 0x08019F2A
    cmp r0, r2                           @ 0x08019F2C
    blo.n .L_08019f76                    @ 0x08019F2E
.L_08019f30:
    mov.w r1, #0x8000                    @ 0x08019F30
    ldr.n r0, .L_lit_08019fac            @ 0x08019F34 | HW/Fixed: GPIOA (PA0..2 ADC muxes, PA3..4 Enc, PA5 Batt, PA6 Sust, PA15 AMP_MUTE) (0x40010800)
    bl fn_0800c442                       @ 0x08019F36
    mov.w r1, #0x800                     @ 0x08019F3A
    ldr.n r0, .L_lit_08019fb0            @ 0x08019F3E | HW/Fixed: GPIOB (PB0..2 Mux, PB3..5 SPI1 LEDs, PB6..7 USART1, PB8..9 BtnCols, PB10..15 OLED/SRCLR) (0x40010C00)
    bl fn_0800c448                       @ 0x08019F40
    ldrd r0, r1, [r5]                    @ 0x08019F44
    strd r0, r1, [r4]                    @ 0x08019F48
.L_08019f4c:
    ldrd r0, r1, [r4]                    @ 0x08019F4C
    ldrd r2, r3, [r5]                    @ 0x08019F50
    subs r0, r2, r0                      @ 0x08019F54
    sbcs.w r1, r3, r1                    @ 0x08019F56
    movw r2, #0x2710                     @ 0x08019F5A
    movs r3, #0                          @ 0x08019F5E
    cmp r1, r3                           @ 0x08019F60
    blo.n .L_08019f4c                    @ 0x08019F62
    bhi.n .L_08019f6a                    @ 0x08019F64
    cmp r0, r2                           @ 0x08019F66
    blo.n .L_08019f4c                    @ 0x08019F68
.L_08019f6a:
    movs r1, #4                          @ 0x08019F6A
    ldr.n r0, .L_lit_08019fb4            @ 0x08019F6C | HW/Fixed: GPIOD (PD2 SAM2635 RESET_N active-LOW) (0x40011400)
    bl fn_0800c448                       @ 0x08019F6E
    movs r0, #4                          @ 0x08019F72
    strb r0, [r6]                        @ 0x08019F74
.L_08019f76:
    b.n .L_08019f92                      @ 0x08019F76
.L_08019f78:
    bl fn_080118a2                       @ 0x08019F78
.L_08019f7c:
    movs r0, #0x10                       @ 0x08019F7C
    bl adc_get_channel                   @ 0x08019F7E | Return filtered 12-bit ADC value for logical channel 0.
    uxth r0, r0                          @ 0x08019F82
    movw r1, #0xb64                      @ 0x08019F84
    cmp r0, r1                           @ 0x08019F88
    blt.n .L_08019f7c                    @ 0x08019F8A
    cpsid i                              @ 0x08019F8C
    bl fn_08019df0                       @ 0x08019F8E
.L_08019f92:
    pop {r0, r4, r5, r6, r7, pc}         @ 0x08019F92
    .p2alignw 2, 0x0000         @ align literal pool to 4 bytes
.L_lit_08019f94:
    .word PPB_SCB_AIRCR             @ HW/Fixed: Application Interrupt and Reset Control Register (0xE000ED0C)
.L_lit_08019f98:
    .word 0x05FA0004                @ 0x05FA0004
.L_lit_08019f9c:
    .word RAM_BATT_LOW_SHUTDOWN     @ SRAM: Low-battery shutdown state (0=OK, 1=warning/mute, 2=SAM powered down) (0x20003FFE)
.L_lit_08019fa0:
    .word RAM_BATT_SAMPLE_TICK      @ SRAM: Battery ADC monitor sample timestamp (0x20003F08)
.L_lit_08019fa4:
    .word RAM_TICK_20US             @ SRAM: Monotonic 50 kHz (20 us) tick counter incremented in SysTick_Handler (0x20003F20)
.L_lit_08019fa8:
    .word RAM_BATT_SHUTDOWN_TICK    @ SRAM: Low-battery shutdown 2-stage PA15->PD2 timer (0x20003F10)
.L_lit_08019fac:
    .word HW_GPIOA_BASE             @ HW/Fixed: GPIOA (PA0..2 ADC muxes, PA3..4 Enc, PA5 Batt, PA6 Sust, PA15 AMP_MUTE) (0x40010800)
.L_lit_08019fb0:
    .word HW_GPIOB_BASE             @ HW/Fixed: GPIOB (PB0..2 Mux, PB3..5 SPI1 LEDs, PB6..7 USART1, PB8..9 BtnCols, PB10..15 OLED/SRCLR) (0x40010C00)
.L_lit_08019fb4:
    .word HW_GPIOD_BASE             @ HW/Fixed: GPIOD (PD2 SAM2635 RESET_N active-LOW) (0x40011400)

@ ---- usb_hid_poll_rx (tail-call to mod_usb_hid_poll_rx) ----
@ Handles 55 4F C4 -> 55 49 E4 plus guarded 55 4F B0 AD21BOOT -> 55 49 F0 & SW Bootloader reboot
.global usb_hid_poll_rx
.thumb_func
usb_hid_poll_rx:
    b.w mod_usb_hid_poll_rx
