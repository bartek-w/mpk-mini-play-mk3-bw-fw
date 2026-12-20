#include "ad21_fw.h"

#define DBG_STATUS_OK       0u
#define DBG_STATUS_ERR_ARG  1u
#define DBG_STATUS_ERR_FULL 2u

#define AD21_KEY_SCAN_RING_ADDR   0x200029C0u
#define AD21_KEY_RING_WR          (*(volatile uint8_t *)0x20003FCEu)
#define AD21_KEY_RING_RD          (*(volatile uint8_t *)0x20003FCFu)
#define AD21_BLACK_KEY_MASK       0x0054A54Au

/* Zero-initialized globals placed in .mod_bss (0x20005020..0x20007FFF, cleared by mod_crt_init). */
static struct {
    uint32_t adc_override_mask;
    uint8_t  sustain_override; /* 0 = hardware PA6, 1 = virtual down, 2 = virtual up */
    uint8_t  virt_pressed[10]; /* bitmask of virtually held rows per matrix column 0..9 */
    uint16_t adc_override_val[17];
} g_dbg;

typedef struct __attribute__((packed)) { uint16_t v; } dbg_unaligned_u16_t;
typedef struct __attribute__((packed)) { uint32_t v; } dbg_unaligned_u32_t;

static uint32_t irq_save_disable(void) {
    uint32_t primask;
    __asm__ volatile("mrs %0, primask\ncpsid i" : "=r"(primask) :: "memory");
    return primask;
}

static void irq_restore(uint32_t primask) {
    __asm__ volatile("msr primask, %0" :: "r"(primask) : "memory");
}

static inline void write_u16_le(uint8_t *dst, uint16_t v) {
    ((dbg_unaligned_u16_t *)dst)->v = v;
}

static inline void write_u32_le(uint8_t *dst, uint32_t v) {
    ((dbg_unaligned_u32_t *)dst)->v = v;
}

static inline void write_u64_le(uint8_t *dst, uint64_t v) {
    write_u32_le(dst, (uint32_t)v);
    write_u32_le(dst + 4u, (uint32_t)(v >> 32u));
}

/* Hooked by adc_get_channel in 05_timers_adc_pads_and_favs.s */
uint16_t mod_adc_get_channel(uint8_t ch) {
    if (ch < 17u && (g_dbg.adc_override_mask & (1u << ch)) != 0u) {
        return g_dbg.adc_override_val[ch];
    }
    return *(const volatile uint16_t *)(0x20003B40u + ((uint32_t)ch << 3u));
}

/* Hooked by sustain_pedal_poll in 01_keybed_and_arp.s */
uint8_t mod_read_sustain_pin(uint32_t gpio_base, uint16_t pin_mask) {
    if (g_dbg.sustain_override == 1u) {
        return 0u; /* Active-LOW sustain pedal pressed */
    }
    if (g_dbg.sustain_override == 2u) {
        return 1u; /* HIGH sustain pedal released */
    }
    return fn_0800c428(gpio_base, pin_mask);
}

static uint8_t ring_free_slots_locked(void) {
    const uint8_t wr = AD21_KEY_RING_WR;
    const uint8_t rd = AD21_KEY_RING_RD;
    return (uint8_t)((rd - wr - 1u) & 0x1Fu);
}

static void ring_push_locked(uint8_t col, uint8_t cur_rows, uint8_t diff, uint64_t tick) {
    const uint8_t wr = AD21_KEY_RING_WR;
    volatile uint8_t *entry = (volatile uint8_t *)(AD21_KEY_SCAN_RING_ADDR + ((uint32_t)(wr & 0x1Fu) << 4u));
    entry[0] = col;
    entry[1] = cur_rows;
    entry[2] = diff;
    entry[3] = 0u;
    *(volatile uint32_t *)(entry + 4u) = 0u;
    *(volatile uint32_t *)(entry + 8u) = (uint32_t)tick;
    *(volatile uint32_t *)(entry + 12u) = (uint32_t)(tick >> 32u);
    AD21_KEY_RING_WR = (uint8_t)((wr + 1u) & 0x1Fu);
}

static void virt_apply_and_push_locked(uint8_t col, uint8_t mask, uint8_t pressed, uint64_t tick) {
    if (pressed != 0u) {
        g_dbg.virt_pressed[col] |= mask;
    } else {
        g_dbg.virt_pressed[col] &= (uint8_t)~mask;
    }
    ring_push_locked(col, (uint8_t)~g_dbg.virt_pressed[col], mask, tick);
}

static uint8_t push_matrix_events(uint8_t count, uint8_t col0, uint8_t col1, uint8_t mask,
                                  uint8_t pressed, uint64_t t0, uint64_t t1, uint8_t *free_after) {
    uint8_t status = DBG_STATUS_OK;
    const uint32_t pm = irq_save_disable();
    if (ring_free_slots_locked() < count) {
        status = DBG_STATUS_ERR_FULL;
    } else {
        virt_apply_and_push_locked(col0, mask, pressed, t0);
        if (count == 2u) {
            virt_apply_and_push_locked(col1, mask, pressed, t1);
        }
    }
    *free_after = ring_free_slots_locked();
    irq_restore(pm);
    return status;
}

static uint32_t keybed_vel_to_dt_ticks(uint8_t key_idx, uint8_t velocity) {
    static const uint16_t kBaseDt[4] = {4800u, 1000u, 400u, 140u};
    static const uint8_t kVel[4] = {120u, 64u, 32u, 0u};
    uint32_t p[4];
    const uint32_t scale = (((AD21_BLACK_KEY_MASK >> key_idx) & 1u) != 0u)
        ? (uint32_t)(*(const volatile uint8_t *)0x2000042Cu) : 10u;
    for (uint32_t i = 0u; i < 4u; ++i) {
        p[i] = ((uint32_t)kBaseDt[i] * scale) / 10u;
    }
    uint32_t v_target = 128u - (uint32_t)velocity;
    if (v_target < 1u) {
        v_target = 1u;
    } else if (v_target > 120u) {
        v_target = 120u;
    }
    if (v_target == 1u) {
        const uint32_t half = p[3] / 2u;
        return (half > 10u) ? half : 10u;
    }
    if (v_target >= kVel[0]) {
        return p[0] + 100u;
    }
    for (uint32_t seg = 0u; seg < 3u; ++seg) {
        const uint32_t hi_v = kVel[seg];
        const uint32_t lo_v = kVel[seg + 1u];
        if (v_target >= lo_v && v_target <= hi_v) {
            const uint32_t hi_dt = p[seg];
            const uint32_t lo_dt = p[seg + 1u];
            const uint32_t dt = lo_dt + ((v_target - lo_v) * (hi_dt - lo_dt)) / (hi_v - lo_v);
            return (dt > 10u) ? dt : 10u;
        }
    }
    return 1000u;
}

static uint8_t handle_dbg_info(uint8_t *tx) {
    tx[4] = *(const volatile uint8_t *)0x0801FFF6u;
    tx[5] = *(const volatile uint8_t *)0x0801FFF7u;
    write_u32_le(&tx[6], ad21_hook_flags);
    write_u32_le(&tx[10], (uint32_t)(uintptr_t)__iar_lz77_end);
    write_u32_le(&tx[14], (uint32_t)(uintptr_t)&__mod_bss_end);
    write_u32_le(&tx[18], g_dbg.adc_override_mask);
    tx[22] = g_dbg.sustain_override;
    write_u64_le(&tx[23], ad21_read_tick_20us());
    return DBG_STATUS_OK;
}

static uint8_t handle_dbg_mem_peek(const volatile uint8_t *rx, uint8_t *tx,
                                   uint32_t base_addr, uint32_t max_len) {
    const uint16_t off = (uint16_t)rx[3] | ((uint16_t)rx[4] << 8u);
    const uint8_t len = rx[5];
    if (len < 1u || len > 24u || ((uint32_t)off + (uint32_t)len) > max_len) {
        return DBG_STATUS_ERR_ARG;
    }
    tx[4] = rx[3];
    tx[5] = rx[4];
    tx[6] = len;
    const volatile uint8_t *src = (const volatile uint8_t *)base_addr + off;
    for (uint8_t i = 0u; i < len; ++i) {
        tx[7u + i] = src[i];
    }
    return DBG_STATUS_OK;
}

static uint8_t handle_dbg_leds(uint8_t *tx) {
    const uint8_t srclr_n = (uint8_t)(((*(const volatile uint32_t *)0x40010C0Cu) >> 11u) & 1u);
    const volatile uint8_t *pwm = (const volatile uint8_t *)0x20003BC8u;
    for (uint8_t led = 0u; led < 24u; ++led) {
        uint8_t lvl = 0u;
        if (srclr_n != 0u) {
            const uint8_t byte_idx = (uint8_t)(led >> 3u);
            const uint8_t bit_mask = (uint8_t)(1u << (led & 7u));
            for (uint8_t f = 0u; f < 32u; ++f) {
                if ((pwm[(uint32_t)f * 3u + byte_idx] & bit_mask) == 0u) {
                    ++lvl;
                }
            }
        }
        tx[4u + led] = lvl;
    }
    tx[28] = srclr_n;
    return DBG_STATUS_OK;
}

static uint8_t handle_dbg_state(const volatile uint8_t *rx, uint8_t *tx) {
    static const uint16_t kPage0Offs[21] = {
        0x4004u, 0x4005u, 0x4006u, 0x4003u, /* tx[5..8]: KEYS_DRUMS, VOICE, KIT, INT_SOUNDS */
        0x0000u, 0x0000u,                   /* tx[9..10]: overwritten with GPIO ODR bits */
        0x3DE8u, 0x3DE9u,                   /* tx[11..12]: LIVE_BPM_U16 LE */
        0x3FD1u, 0x3FF6u, 0x3FE4u, 0x3FF9u, /* tx[13..16]: OCT, PAD_BANK, KNOB_BANK, FULL_LVL */
        0x3DD8u, 0x3FFAu, 0x3FFDu, 0x3FB9u, /* tx[17..20]: ARP, NR, FAV_SLOT, UI_SCREEN */
        0x3FD4u, 0x3FD8u, 0x3FA6u, 0x3FFEu, /* tx[21..24]: HELD_KEYS, SUSTAIN, VOL_CC7, BATT_LOW */
        0x0546u,                            /* tx[25]: USB_CONN_STATE */
    };
    const uint8_t page = rx[3];
    tx[4] = page;
    if (page == 0u) {
        const volatile uint8_t *sram = (const volatile uint8_t *)0x20000000u;
        for (uint8_t i = 0u; i < 21u; ++i) {
            tx[5u + i] = sram[kPage0Offs[i]];
        }
        tx[9]  = (uint8_t)(((*(const volatile uint32_t *)0x4001080Cu) >> 15u) & 1u); /* amp_muted */
        tx[10] = (uint8_t)(((*(const volatile uint32_t *)0x4001140Cu) >> 2u) & 1u);  /* sam_reset_n */
        tx[23] &= 0x7Fu;                                                             /* VOLUME_CC7 */
        return DBG_STATUS_OK;
    }
    if (page == 1u) {
        const volatile uint8_t *preset = (const volatile uint8_t *)0x20003740u;
        for (uint8_t i = 0u; i < 16u; ++i) {
            tx[5u + i] = preset[i];
        }
        const volatile uint16_t *fx_base = (const volatile uint16_t *)0x20003C4Au;
        for (uint8_t i = 0u; i < 6u; ++i) {
            tx[21u + i] = (uint8_t)(fx_base[(uint32_t)i * 2u] & 0x7Fu);
        }
        return DBG_STATUS_OK;
    }
    return DBG_STATUS_ERR_ARG;
}

static uint8_t handle_dbg_matrix_inject(const volatile uint8_t *rx, uint8_t *tx) {
    const uint8_t action = rx[3];
    const uint8_t p0 = rx[4];
    const uint8_t p1 = rx[5];
    tx[4] = action;
    tx[5] = p0;
    tx[6] = p1;

    uint8_t status = DBG_STATUS_OK;
    uint8_t free_after = 0u;

    if (action == 1u || action == 2u) {
        if (p0 >= 12u) {
            return DBG_STATUS_ERR_ARG;
        }
        const uint8_t col = (uint8_t)(8u + (p0 >= 6u));
        const uint8_t row = (uint8_t)(p0 >= 6u ? (p0 - 6u) : p0);
        const uint64_t now = ad21_read_tick_20us();
        status = push_matrix_events(1u, col, 0u, (uint8_t)(1u << row),
                                    (action == 1u) ? 1u : 0u, now, 0ULL, &free_after);
    } else if (action == 3u || action == 4u) {
        if (p0 >= 25u || (action == 3u && (p1 < 1u || p1 > 127u))) {
            return DBG_STATUS_ERR_ARG;
        }
        const uint8_t raw = (uint8_t)(27u - p0);
        const uint8_t mask = (uint8_t)(1u << (raw & 7u));
        const uint8_t break_col = (uint8_t)((raw >> 3u) * 2u);
        const uint8_t make_col = (uint8_t)(break_col + 1u);
        const uint64_t now = ad21_read_tick_20us();
        if (action == 3u) {
            const uint32_t dt = keybed_vel_to_dt_ticks(p0, p1);
            const uint64_t break_tick = (now > (uint64_t)dt) ? (now - (uint64_t)dt) : 0ULL;
            status = push_matrix_events(2u, break_col, make_col, mask, 1u,
                                        break_tick, break_tick + (uint64_t)dt, &free_after);
        } else {
            status = push_matrix_events(2u, make_col, break_col, mask, 0u,
                                        now, now + 20ULL, &free_after);
        }
    } else if (action == 5u) {
        static const uint8_t kReleaseColOrder[10] = {1u, 3u, 5u, 7u, 0u, 2u, 4u, 6u, 8u, 9u};
        const uint64_t now = ad21_read_tick_20us();
        const uint32_t pm = irq_save_disable();
        for (uint8_t idx = 0u; idx < 10u && status == DBG_STATUS_OK; ++idx) {
            const uint8_t col = kReleaseColOrder[idx];
            uint8_t held = g_dbg.virt_pressed[col];
            for (uint8_t row = 0u; row < 8u && held != 0u; ++row) {
                const uint8_t mask = (uint8_t)(1u << row);
                if ((held & mask) == 0u) {
                    continue;
                }
                if (ring_free_slots_locked() < 1u) {
                    status = DBG_STATUS_ERR_FULL;
                    break;
                }
                held &= (uint8_t)~mask;
                virt_apply_and_push_locked(col, mask, 0u, now);
            }
        }
        free_after = ring_free_slots_locked();
        irq_restore(pm);
    } else {
        return DBG_STATUS_ERR_ARG;
    }

    tx[7] = free_after;
    return status;
}

static uint8_t handle_dbg_adc_override(const volatile uint8_t *rx, uint8_t *tx) {
    const uint8_t mode = rx[3];
    const uint8_t ch = rx[4];
    const uint16_t val = (uint16_t)(((uint16_t)rx[5] | ((uint16_t)rx[6] << 8u)) & 0x0FFFu);

    if (mode == 0u) {
        if (ch >= 17u) {
            return DBG_STATUS_ERR_ARG;
        }
        g_dbg.adc_override_mask &= ~(1u << ch);
    } else if (mode == 1u) {
        /* Reject ch 16 (Battery ADC) writes so remote debug cannot trigger low-battery powerdown. */
        if (ch >= 16u) {
            return DBG_STATUS_ERR_ARG;
        }
        g_dbg.adc_override_val[ch] = val;
        g_dbg.adc_override_mask |= (1u << ch);
    } else if (mode == 2u) {
        g_dbg.adc_override_mask = 0u;
    } else {
        return DBG_STATUS_ERR_ARG;
    }

    tx[4] = mode;
    tx[5] = ch;
    const uint16_t eff = (ch < 17u) ? mod_adc_get_channel(ch) : 0u;
    write_u16_le(&tx[6], eff);
    write_u32_le(&tx[8], g_dbg.adc_override_mask);
    return DBG_STATUS_OK;
}

static uint8_t handle_dbg_encoder(const volatile uint8_t *rx, uint8_t *tx) {
    const int8_t delta = (int8_t)rx[3];
    if (delta == 0 || delta < -64 || delta > 64) {
        return DBG_STATUS_ERR_ARG;
    }
    const uint64_t now = ad21_read_tick_20us();
    const uint32_t pm = irq_save_disable();
    volatile int8_t *enc_accum = (volatile int8_t *)0x20003FE7u;
    int32_t next = (int32_t)(*enc_accum) + (int32_t)delta;
    if (next > 127) {
        next = 127;
    } else if (next < -127) {
        next = -127;
    }
    *enc_accum = (int8_t)next;
    *(volatile uint64_t *)0x20003EC0u = now - 3000ULL;
    irq_restore(pm);
    tx[4] = (uint8_t)(int8_t)next;
    return DBG_STATUS_OK;
}

static uint8_t handle_dbg_sustain(const volatile uint8_t *rx, uint8_t *tx) {
    const uint8_t mode = rx[3];
    if (mode > 2u) {
        return DBG_STATUS_ERR_ARG;
    }
    g_dbg.sustain_override = mode;
    tx[4] = mode;
    return DBG_STATUS_OK;
}

void mod_usb_hid_poll_rx(void) {
    mod_sw_bootloader_tick();

    if (AD21_USB_HID_RX_FLAG != 1u) {
        return;
    }
    AD21_USB_HID_RX_FLAG = 0u;

    const volatile uint8_t *rx = AD21_USB_HID_RX_BUF;
    if (rx[0] != 0x55u || rx[1] != 0x4Fu) {
        return;
    }

    uint8_t *tx = AD21_USB_HID_TX_BUF;
    for (uint32_t i = 0u; i < 32u; ++i) {
        tx[i] = 0u;
    }
    tx[0] = 0x55u;
    tx[1] = 0x49u;

    if (mod_sw_bootloader_handle_hid(rx, tx) != 0u) {
        return;
    }

    const uint8_t cmd = rx[2];
    if (cmd < 0xD0u || cmd > 0xD8u) {
        return;
    }

    tx[2] = cmd;
    uint8_t status = DBG_STATUS_ERR_ARG;
    switch (cmd) {
        case 0xD0u:
            status = handle_dbg_info(tx);
            break;
        case 0xD1u:
            status = handle_dbg_mem_peek(rx, tx, 0x20002DC0u, 512u);
            break;
        case 0xD2u:
            status = handle_dbg_leds(tx);
            break;
        case 0xD3u:
            status = handle_dbg_state(rx, tx);
            break;
        case 0xD4u:
            status = handle_dbg_mem_peek(rx, tx, 0x20000000u, 0x8000u);
            break;
        case 0xD5u:
            status = handle_dbg_matrix_inject(rx, tx);
            break;
        case 0xD6u:
            status = handle_dbg_adc_override(rx, tx);
            break;
        case 0xD7u:
            status = handle_dbg_encoder(rx, tx);
            break;
        case 0xD8u:
            status = handle_dbg_sustain(rx, tx);
            break;
        default:
            status = DBG_STATUS_ERR_ARG;
            break;
    }
    tx[3] = status;
    usbd_send_ep(0x81u, tx, 32u);
}
