#include "mod_v31.h"
#include "v31_core.h"
#include "ad21_fw.h"
#include <stddef.h>

/* ---- Verified Stock AT32F415RBT7 SRAM Addresses (from v00.26 disassembly) ---- */
#define OLED_VRAM                 ((volatile uint8_t *)0x20002DC0u)
#define RAM_KEYBED_CURVE_U16      ((volatile uint16_t *)0x20000058u)
#define RAM_ARP_INIT_FLAG         (*(volatile uint8_t *)0x2000042Du)
#define RAM_ARP_OCT_STATE         (*(volatile uint8_t *)0x2000042Eu)
#define RAM_USB_CONN_STATE        (*(const volatile uint8_t *)0x20000546u)
#define RAM_ARP_NOTE_LIST_A       ((volatile uint16_t *)0x200016C8u)
#define RAM_KEYBED_KEY_STATES     ((volatile uint8_t *)0x20002380u)
#define RAM_USB_TX_RING           ((volatile uint8_t *)0x20002BC0u)
#define RAM_PAD_STATES_BASE       0x200031C0u
#define RAM_PAD_STATE_STRIDE      0x30u
#define RAM_KNOB_SAM_FX_U16       ((const volatile uint16_t *)0x20003C4Au)
#define RAM_LIVE_ARP_NR_CFG       ((volatile uint8_t *)0x20003DD8u)
#define RAM_LIVE_BPM_U16          (*(volatile uint16_t *)0x20003DE8u)
#define RAM_ARP_LAST_CLK_INDEX    (*(volatile uint32_t *)0x20003F48u)
#define RAM_MIDI_CLK_PPQN_CNT     (*(const volatile uint32_t *)0x20003F60u)
#define RAM_ARP_PPQN_POS          (*(volatile uint32_t *)0x20003F64u)
#define RAM_ARP_TICK_PERIOD       (*(const volatile uint32_t *)0x20003F68u)
#define RAM_ARP_ACTIVE_NOTES      (*(volatile uint16_t *)0x20003F9Cu)
#define RAM_KEYBED_SEMITONE_SHIFT (*(volatile uint16_t *)0x20003F9Eu)
#define RAM_ARP_STEP_IDX          (*(volatile uint16_t *)0x20003FA0u)
#define RAM_ARP_PHASE_CUR         (*(volatile uint16_t *)0x20003FA2u)
#define RAM_USB_TX_WR             (*(volatile uint16_t *)0x20003FA8u)
#define RAM_USB_TX_RD             (*(const volatile uint16_t *)0x20003FAAu)
#define RAM_ARP_BTN_HELD          (*(volatile uint8_t *)0x20003FAEu)
#define RAM_ARP_SEC_MODIFIED      (*(volatile uint8_t *)0x20003FAFu)
#define RAM_FAV_BTN_HELD          (*(const volatile uint8_t *)0x20003FB0u)
#define RAM_INT_SOUNDS_SUPPRESS   (*(volatile uint8_t *)0x20003FB6u)
#define RAM_FL_SHIFT_SUPPRESS     (*(volatile uint8_t *)0x20003FB7u)
#define RAM_UI_SCREEN_MODE        (*(volatile uint8_t *)0x20003FB9u)
#define RAM_OLED_DIRTY_FLAG       (*(volatile uint8_t *)0x20003FBBu)
#define RAM_KEYBED_OCTAVE         (*(volatile uint8_t *)0x20003FD1u)
#define RAM_KEYBED_TRANSPOSE      (*(const volatile uint8_t *)0x20003FD2u)
#define RAM_HELD_KEYS_CNT         (*(volatile uint8_t *)0x20003FD4u)
#define RAM_ARP_NOTE_HELD_FLAG    (*(volatile uint8_t *)0x20003FD5u)
#define RAM_TAP_HELD_FLAG         (*(volatile uint8_t *)0x20003FD6u)
#define RAM_TAP_LED_ACTIVE        (*(const volatile uint8_t *)0x20003FD7u)
#define RAM_ARP_GATE_ACTIVE       (*(const volatile uint8_t *)0x20003FD9u)
#define RAM_ARP_STEP_ACTIVE       (*(volatile uint8_t *)0x20003FDDu)
#define RAM_EXT_MIDI_CLK_ACTIVE   (*(const volatile uint8_t *)0x20003FF3u)
#define RAM_OLED_DMA_FSM          (*(const volatile uint8_t *)0x20003FF5u)
#define RAM_PAD_BANK_CUR          (*(volatile uint8_t *)0x20003FF6u)
#define RAM_FULL_LEVEL_ACTIVE     (*(const volatile uint8_t *)0x20003FF9u)
#define RAM_NR_ACTIVE             (*(volatile uint8_t *)0x20003FFAu)
#define RAM_ARP_DIV_CUR           (*(volatile uint8_t *)0x20004000u)
#define RAM_ARP_SWING_CUR         (*(volatile uint8_t *)0x20004001u)
#define RAM_INTERNAL_SOUNDS_ON    (*(const volatile uint8_t *)0x20004003u)
#define RAM_KEYS_DRUMS_MODE       (*(const volatile uint8_t *)0x20004004u)
#define RAM_LIVE_VOICE            (*(const volatile uint8_t *)0x20004005u)
#define RAM_LIVE_DRUM_KIT         (*(const volatile uint8_t *)0x20004006u)

/* Front-panel button matrix IDs */
#define BTN_ID_PAD_BANK           1u
#define BTN_ID_INTERNAL_SOUNDS    2u
#define BTN_ID_FAVORITES          3u
#define BTN_ID_DRUMS              4u
#define BTN_ID_KEYS               5u
#define BTN_ID_FULL_LEVEL         8u
#define BTN_ID_NOTE_REPEAT        9u
#define BTN_ID_OCT_MINUS          10u
#define BTN_ID_OCT_PLUS           11u
#define BTN_ID_ARP                12u
#define BTN_ID_TAP_TEMPO          13u

#define LED_PAD_BANK_A            0u
#define LED_PAD_BANK_B            1u
#define LED_INTERNAL_SOUNDS       5u
#define LED_OCT_MINUS             9u
#define LED_ARP                   10u
#define LED_TAP_TEMPO             11u
#define LED_OCT_PLUS              12u
#define LED_NOTE_REPEAT           13u

/* Timings in 50 kHz (20 us) SysTick ticks */
#define V31_TOAST_TICKS           60000u  /* 1.2 s */
#define V31_TOAST_FULL_TICKS      75000u  /* 1.5 s */
#define V31_RETAKE_TOAST_TICKS    25000u  /* 500 ms */
#define V31_LONG_PRESS_TICKS      32500u  /* 650 ms */
#define V31_DELETE_WARN_TICKS     100000u /* 2.0 s */
#define V31_DELETE_CONFIRM_TICKS  200000u /* 4.0 s (2.0 s after DELETE warn) */
#define V31_RAPID_BLINK_TICKS     5000u   /* 100 ms */
#define V31_BEAT_PULSE_TICKS      5000u   /* 100 ms */
#define V31_SEL_BLINK_TICKS       10000u  /* 200 ms */
#define V31_SAM_RESYNC_GAP_TICKS  750u    /* 15 ms stagger per loop on IntSounds ON */

#define V31_EV_Q_CAP              16u
#define V31_EV_Q_MASK             (V31_EV_Q_CAP - 1u)
#define V31_NOINLINE              __attribute__((noinline))

/* External stock firmware helpers */
extern const uint8_t ro_font_5x8_bitmap[];
extern const uint8_t ro_pad_curve_aux_lut[160];
extern const uint8_t ro_sam_voice_vel_floor_lut[128];
extern void sam_send_note_on(uint8_t ch, int16_t note, uint8_t vel);
extern void sam_send_cc(uint8_t ch, uint8_t cc, uint8_t val);
extern void sam_set_internal_sounds(uint8_t on);
extern void stock_fn_0800fbe0(void);
extern void fn_0800bd1e(uint8_t force);
extern void arp_scheduler_tick(void);
extern void fn_08010928(void *arp_cfg);
extern void fn_08010ad4(void *arp_cfg);
extern void fn_080136bc(void);
extern void fn_08013778(void);
extern void fn_08014f7c(void);

typedef struct {
    uint8_t a; /* pad_idx or is_on */
    uint8_t b; /* pressed or note */
    uint8_t c; /* vel */
} V31IsrEv;

typedef struct {
    uint8_t  locked;
    uint8_t  dir;
    uint16_t val;
} V31KnobTakeover;

typedef struct {
    /* Hot byte flags first (offset 0..23 -> 16-bit Thumb LDRB/STRB off single base ptr) */
    uint8_t  rapid_blink_phase;
    uint8_t  sel_blink_phase;
    uint8_t  last_nr_led;
    uint8_t  last_int_sounds_led;
    uint8_t  last_tap_led;
    uint8_t  last_pad_led_mode;
    uint8_t  oled_dirty;
    uint8_t  last_oled_screen;
    uint8_t  last_oled_rec_phase;
    uint8_t  last_oled_bar_tick;
    uint8_t  last_bar_fill_w;
    uint8_t  last_oled_mem_pct;
    uint8_t  last_clk_tick;
    uint8_t  idle_metro_beat;
    uint8_t  idle_metro_drawn;
    uint8_t  idle_quant_drawn;
    uint8_t  oct_minus_held;
    uint8_t  oct_plus_held;
    uint8_t  sam_resync_mask;
    uint8_t  ext_sub_tick;
    uint8_t  ext_clk_locked;
    uint8_t  _pad0;
    uint16_t last_oled_big_num;
    uint16_t last_stock_bpm;
    uint16_t _pad1;
    uint32_t last_clk_tick32;
    uint32_t clk96_acc;
    uint32_t next_tick96;
    uint32_t cur_tick96;
    uint32_t last_ext_ppqn;
    uint32_t ext_sub_last_tick32;
    uint32_t toast_until32;
    uint32_t last_rapid_blink_tick;
    uint32_t last_sel_blink_tick;
    uint32_t last_resync_tick;
    uint32_t int_sounds_down_tick;
    uint32_t beat_led_until32;
    uint32_t last_metro_sig;
    uint8_t  last_pad_leds[V31_NUM_PADS];
    uint32_t nr_pad_down_tick[V31_NUM_PADS];
} ModV31State;

typedef struct {
    uint8_t  wr;
    uint8_t  rd;
    V31IsrEv ev[V31_EV_Q_CAP];
} V31EvQueue;

typedef struct {
    uint8_t    pad_suppress_at_mask;
    uint8_t    nr_step_pending;
    uint8_t    fav_loaded_pending;
    uint8_t    _pad;
    V31EvQueue pad_q;
    V31EvQueue arp_q;
} V31IsrState;

/* ---- Zero-initialized .mod_bss State (ZERO .data!) ---- */
uint8_t g_v31_pad_vel_lut[128];

static V31State g_v31;
static ModV31State g_m;
static V31KnobTakeover g_v31_drum_fx_takeover[V31_NUM_FX];
static volatile V31IsrState g_isr;

/* ---- Const .rodata Tables (single packed string block avoids split literal pools) ---- */
typedef struct {
    char curves[V31_NUM_CURVES][5];
    char subdivs[V31_NUM_SUBDIVS][6];
    char rec[4];
    char count_in[9];
    char get_ready[10];
    char delete_l[9];
    char hold_2s[8];
    char sp_mute[6];
    char sp_play[6];
    char vol_sp[5];
    char arm[4];
    char wait_bar_1[11];
    char wait_next_bar[14];
    char q_off[6];
    char swing_sp[7];
    char loops_full[17];
    char mem_full[17];
    char del_first[20];
    char metro_on[11];
    char metro_off[11];
    char sp3_bpm_sp[8];
    char bpm_col[6];
    char key_curve[12];
    char pad_curve[12];
    char retake_l[9];
    char mem_sp[5];
    char quant_strs[4][5];
    char quant_detail[4][10];
    char quantize[9];
    char dashes[4];
} OledStrs;

_Static_assert(sizeof(OledStrs) <= 65535u, "OledStrs offsets must fit in uint16_t");

static const OledStrs kOledStrs = {
    { "NORM", "SOFT", "HARD", "FLAT" },
    { "1/4", "1/4T", "1/8", "1/8T", "1/16", "1/16T" },
    "REC",
    "COUNT IN",
    "GET READY",
    "DELETE L",
    "HOLD 2S",
    " MUTE",
    " PLAY",
    "VOL ",
    "ARM",
    "WAIT BAR 1",
    "WAIT NEXT BAR",
    "Q OFF",
    "SWING ",
    "ALL 8 LOOPS FULL",
    "LOOP MEMORY FULL",
    "DELETE A LOOP FIRST",
    "METRO ON  ",
    "METRO OFF ",
    "   BPM ",
    "BPM: ",
    "KEY CURVE: ",
    "PAD CURVE: ",
    "RETAKE L",
    "MEM ",
    { "OFF", "50%", "75%", "100%" },
    { "OFF", "SOFT 50%", "SOFT 75%", "HARD 100%" },
    "QUANTIZE",
    "---",
};
#define OS(field) ((uint16_t)offsetof(OledStrs, field))
#define OS_L      ((uint16_t)(offsetof(OledStrs, delete_l) + 7u))
static const uint8_t kSwingLut[5] = { 0u, 5u, 9u, 11u, 14u };

/* ---- Low-Level Helpers ---- */
static inline uint32_t ad21_read_tick_20us_u32(void) {
    return *(const volatile uint32_t *)0x20003F20u;
}
static inline uint32_t v31_irq_save(void) {
    uint32_t pm;
    __asm__ volatile("mrs %0, primask\ncpsid i" : "=r"(pm) :: "memory");
    return pm;
}

static inline void v31_irq_restore(uint32_t pm) {
    __asm__ volatile("msr primask, %0" :: "r"(pm) : "memory");
}

static V31_NOINLINE char *append_str(char *dst, const char *end, const char *src) {
    while (src != 0 && *src != '\0' && dst < end) {
        *dst++ = *src++;
    }
    *dst = '\0';
    return dst;
}

static V31_NOINLINE char *append_u32(char *dst, const char *end, uint32_t v) {
    char tmp[10];
    uint8_t n = 0u;
    do {
        tmp[n++] = (char)('0' + (v % 10u));
        v /= 10u;
    } while (v != 0u && n < sizeof(tmp));
    while (n > 0u && dst < end) {
        *dst++ = tmp[--n];
    }
    *dst = '\0';
    return dst;
}

/* ---- Non-Blocking USB MIDI TX (drops cleanly when USB disconnected, D-015) ---- */
static V31_NOINLINE void v31_usb_tx_pkt(uint8_t cin, uint8_t b0, uint8_t b1, uint8_t b2) {
    if (RAM_USB_CONN_STATE != 3u) {
        return;
    }
    const uint32_t pm = v31_irq_save();
    const uint16_t wr = (uint16_t)(RAM_USB_TX_WR & 0x1FCu);
    const uint16_t nxt = (uint16_t)((wr + 4u) & 0x1FFu);
    if (nxt != RAM_USB_TX_RD) {
        volatile uint8_t *slot = RAM_USB_TX_RING + wr;
        slot[0] = cin;
        slot[1] = b0;
        slot[2] = b1;
        slot[3] = b2;
        RAM_USB_TX_WR = nxt;
    }
    v31_irq_restore(pm);
}

/* ---- Direct Hardware I/O (called directly by v31_core under V31_DIRECT_IO) ---- */
void v31_hw_send_sam_gs_part_mode(uint8_t midi_ch, uint8_t is_drum) {
    if (RAM_INTERNAL_SOUNDS_ON == 0u) {
        return;
    }
    const uint8_t ch = midi_ch & 0x0Fu;
    const uint8_t p = (ch == 9u) ? 0u : ((ch < 9u) ? (uint8_t)(ch + 1u) : ch);
    const uint8_t p_byte = (uint8_t)(0x10u | p);
    const uint8_t val = is_drum ? 0x01u : 0x00u;
    const uint8_t sum = (uint8_t)((0x40u + p_byte + 0x15u + val) & 0x7Fu);
    const uint8_t cksum = (uint8_t)((128u - sum) & 0x7Fu);
    const uint8_t syx[11] = {
        0xF0u, 0x41u, 0x10u, 0x42u, 0x12u, 0x40u, p_byte, 0x15u, val, cksum, 0xF7u
    };
    sam_uart_enqueue(11u, syx);
}

void v31_hw_send_midi3(uint8_t status, uint8_t d1, uint8_t d2, uint8_t targets) {
    const uint8_t hi = status & 0xF0u;
    const uint8_t ch = status & 0x0Fu;
    if ((targets & V31_DST_SAM) != 0u && RAM_INTERNAL_SOUNDS_ON != 0u) {
        if (hi == 0x90u && d2 > 0u) {
            uint8_t sam_vel = d2;
            /* B2 / D-023: apply exact stock Ch 1 SAM2635 velocity floor to Melodic loop channels Ch 2..9 */
            if (ch >= V31_CH_LOOP_BASE && ch < (V31_CH_LOOP_BASE + V31_NUM_LOOPS)) {
                const V31LoopSlot *lp = &g_v31.loops[ch - V31_CH_LOOP_BASE];
                if (lp->kind == V31_KIND_MELODIC) {
                    const uint8_t fl = (uint8_t)(ro_sam_voice_vel_floor_lut[lp->program & 0x7Fu] & 0x7Fu);
                    sam_vel = (uint8_t)(fl + (((uint32_t)(127u - fl) * (uint32_t)d2) / 127u));
                }
            }
            sam_send_note_on(ch, (int16_t)d1, sam_vel);
        } else {
            const uint8_t buf[3] = { status, d1, d2 };
            sam_uart_enqueue(3u, buf);
        }
    }
    if ((targets & V31_DST_USB) != 0u) {
        v31_usb_tx_pkt((uint8_t)(hi >> 4u), status, d1, d2);
    }
}

void v31_hw_send_midi2(uint8_t status, uint8_t d1, uint8_t targets) {
    const uint8_t hi = status & 0xF0u;
    if ((targets & V31_DST_SAM) != 0u && RAM_INTERNAL_SOUNDS_ON != 0u) {
        const uint8_t buf[2] = { status, d1 };
        sam_uart_enqueue(2u, buf);
    }
    if ((targets & V31_DST_USB) != 0u) {
        v31_usb_tx_pkt((uint8_t)(hi >> 4u), status, d1, 0u);
    }
}

void v31_hw_on_key_curve_changed(const uint16_t thresh[4]) {
    const uint32_t pm = v31_irq_save();
    for (uint8_t i = 0u; i < 4u; ++i) {
        RAM_KEYBED_CURVE_U16[i] = thresh[i];
    }
    v31_irq_restore(pm);
}

void v31_hw_on_pad_curve_changed(const uint8_t lut[128]) {
    const uint32_t pm = v31_irq_save();
    for (uint32_t i = 0u; i < 128u; ++i) {
        g_v31_pad_vel_lut[i] = lut[i];
    }
    v31_irq_restore(pm);
}

void v31_hw_on_keys_octave_changed(int8_t oct) {
    int16_t oct_u8 = (int16_t)oct + 4;
    if (oct_u8 < 0) {
        oct_u8 = 0;
    } else if (oct_u8 > 8) {
        oct_u8 = 8;
    }
    RAM_KEYBED_OCTAVE = (uint8_t)oct_u8;
    RAM_KEYBED_SEMITONE_SHIFT = (uint16_t)(oct_u8 * 12 + (int16_t)RAM_KEYBED_TRANSPOSE - 12);

    if (oct == 0) {
        fn_0800e09e(LED_OCT_PLUS, 0u);
        fn_0800e09e(LED_OCT_MINUS, 0u);
    } else if (oct > 0) {
        fn_0800e09e(LED_OCT_MINUS, 0u);
        fn_0800e05c(LED_OCT_PLUS, (uint8_t)oct, 0x30D4u, 0u, 32u);
    } else {
        fn_0800e09e(LED_OCT_PLUS, 0u);
        fn_0800e05c(LED_OCT_MINUS, (uint8_t)(-oct), 0x30D4u, 0u, 32u);
    }
}

void v31_hw_on_internal_sounds_changed(uint8_t on) {
    const uint8_t want = on ? 1u : 0u;
    if ((RAM_INTERNAL_SOUNDS_ON ? 1u : 0u) != want) {
        fn_08013778();
        sam_set_internal_sounds(want);
        fn_08014f7c();
    }
}

/* ---- Live Pad FSR ADC -> Velocity for Drums Note Repeat (D-029) ---- */
static uint8_t pad_adc_to_vel(uint16_t adc) {
    if (adc <= 500u) {
        return (g_v31_pad_vel_lut[1] != 0u) ? g_v31_pad_vel_lut[1] : 1u;
    }
    uint32_t idx = ((uint32_t)(adc - 500u) * 127u) / 3400u;
    if (idx > 127u) {
        idx = 127u;
    } else if (idx == 0u) {
        idx = 1u;
    }
    const uint8_t v = g_v31_pad_vel_lut[idx];
    return (v != 0u) ? v : 1u;
}

/* ---- Live Synth Metadata & Stock State Sync ---- */
static V31_NOINLINE void sync_live_synth_meta(void) {
    v31_set_live_melodic_program(&g_v31, RAM_LIVE_VOICE);
    v31_set_live_drum_kit(&g_v31, RAM_LIVE_DRUM_KIT);
    for (uint8_t f = 0u; f < V31_NUM_FX; ++f) {
        v31_set_live_fx(&g_v31, (V31FxIndex)f, (uint8_t)(RAM_KNOB_SAM_FX_U16[(uint32_t)f * 2u] & 0x7Fu));
        v31_set_drums_fx(&g_v31, (V31FxIndex)f, (uint8_t)(g_v31_drum_fx_takeover[f].val & 0x7Fu));
    }
}

/* ---- Focus-Aware DRUMS 6-FX Soft-Takeover & CC Routing (D-027) ---- */
void *mod_v31_knob_takeover_ptr(void *stock_ptr, uint8_t int_on, uint8_t bank, uint8_t knob) {
    if (int_on != 0u && RAM_KEYS_DRUMS_MODE != 0u) {
        const uint8_t idx = (uint8_t)((bank << 2u) + knob);
        if (idx < V31_NUM_FX) {
            return (void *)&g_v31_drum_fx_takeover[idx];
        }
    }
    return stock_ptr;
}

void mod_v31_knob_send_fx_cc(uint8_t cc, uint8_t val) {
    const uint8_t ch = (RAM_KEYS_DRUMS_MODE != 0u) ? V31_CH_LIVE_DRUMS : V31_CH_LIVE_KEYS;
    sam_send_cc(ch, cc, val);
    usb_midi_send_cc(ch, cc, val);
}

void mod_v31_arm_drum_fx_takeover(void) {
    for (uint8_t k = 0u; k < 4u; ++k) {
        const uint16_t pot = (uint16_t)(mod_adc_get_channel(ro_knob_adc_lut[k]) >> 5u);
        for (uint8_t idx = k; idx < V31_NUM_FX; idx = (uint8_t)(idx + 4u)) {
            V31KnobTakeover *t = &g_v31_drum_fx_takeover[idx];
            if (t->val < pot) {
                t->locked = 1u;
                t->dir = 1u; /* "<-" turn left */
            } else if (pot < t->val) {
                t->locked = 1u;
                t->dir = 0u; /* "->" turn right */
            } else {
                t->locked = 0u;
            }
        }
    }
}

static V31_NOINLINE void sync_arp_and_pab_leds(void) {
    fn_0800e09e(LED_ARP, v31_get_arp_led(&g_v31));
    uint8_t l0 = 0u;
    uint8_t l1 = 0u;
    v31_get_pads_ab_leds(&g_v31, &l0, &l1);
    led_set_brightness(LED_PAD_BANK_A, l0);
    led_set_brightness(LED_PAD_BANK_B, l1);
}

static V31_NOINLINE void arm_toast_timer(void) {
    if (g_v31.toast_active != 0u) {
        uint32_t dur = V31_TOAST_TICKS;
        if (g_v31.toast_type == V31_TOAST_RETAKE) {
            dur = V31_RETAKE_TOAST_TICKS;
        } else if (g_v31.toast_type == V31_TOAST_LOOPS_FULL ||
                   g_v31.toast_type == V31_TOAST_MEM_FULL) {
            dur = V31_TOAST_FULL_TICKS;
        }
        uint32_t until32 = ad21_read_tick_20us_u32() + dur;
        if (until32 == 0u) {
            until32 = 1u;
        }
        g_m.toast_until32 = until32;
        g_m.oled_dirty = 1u;
    }
}

static V31_NOINLINE void sync_pad_leds(uint8_t force) {
    if (RAM_FAV_BTN_HELD != 0u || g_v31.fav_held != 0u) {
        g_m.last_pad_led_mode = (uint8_t)V31_PAD_LED_STOCK;
        return;
    }
    uint8_t lvls[V31_NUM_PADS];
    const V31PadLedMode mode = v31_get_pad_leds(&g_v31, g_m.sel_blink_phase, lvls);
    if (mode == V31_PAD_LED_STOCK) {
        if (g_m.last_pad_led_mode != (uint8_t)V31_PAD_LED_STOCK) {
            for (uint8_t p = 0u; p < V31_NUM_PADS; ++p) {
                const uint8_t held_now = (g_v31.held[V31_NUM_KEYS + p].ch != 0xFFu) ? 32u : 0u;
                led_set_brightness(ro_pad_led_lut[p], held_now);
                g_m.last_pad_leds[p] = held_now;
            }
        }
        g_m.last_pad_led_mode = (uint8_t)V31_PAD_LED_STOCK;
        return;
    }

    const uint8_t mode_changed = (g_m.last_pad_led_mode != (uint8_t)mode) ? 1u : 0u;
    for (uint8_t p = 0u; p < V31_NUM_PADS; ++p) {
        if (force != 0u || mode_changed != 0u || g_m.last_pad_leds[p] != lvls[p]) {
            led_set_brightness(ro_pad_led_lut[p], lvls[p]);
            g_m.last_pad_leds[p] = lvls[p];
        }
    }
    g_m.last_pad_led_mode = (uint8_t)mode;
}

static V31_NOINLINE void led_sync_cached(uint8_t led, uint8_t lvl, uint8_t *cache, uint8_t force) {
    if (force != 0u || lvl != *cache) {
        led_set_brightness(led, lvl);
        *cache = lvl;
    }
}

static void sync_nr_led(uint8_t force) {
    led_sync_cached(LED_NOTE_REPEAT, v31_get_note_repeat_led(&g_v31, g_m.rapid_blink_phase),
                    &g_m.last_nr_led, force);
}

static uint8_t beat_pulse_active(uint32_t now32) {
    return (g_m.beat_led_until32 != 0u && (int32_t)(g_m.beat_led_until32 - now32) > 0) ? 1u : 0u;
}

static void sync_int_sounds_led(uint8_t force, uint8_t beat_on) {
    led_sync_cached(LED_INTERNAL_SOUNDS, v31_get_int_sounds_led(&g_v31, beat_on),
                    &g_m.last_int_sounds_led, force);
}

static V31_NOINLINE void sync_tap_tempo_led(uint8_t beat_on) {
    if (RAM_TAP_LED_ACTIVE != 0u) {
        g_m.last_tap_led = 0xFFu;
        return;
    }
    const uint8_t active = ((RAM_LIVE_ARP_NR_CFG[0] != 0u || RAM_NR_ACTIVE != 0u) &&
                            RAM_LIVE_ARP_NR_CFG[7] == 0u) ? 1u : 0u;
    const uint8_t lvl = (active != 0u && beat_on != 0u) ? V31_LED_BRIGHT : V31_LED_OFF;
    led_sync_cached(LED_TAP_TEMPO, lvl, &g_m.last_tap_led, 0u);
}

static V31_NOINLINE void flush_stock_arp(void) {
    uint8_t had_note = 0u;
    uint8_t note = 0u;
    const uint32_t pm = v31_irq_save();
    if (RAM_LIVE_ARP_NR_CFG[1] != 0u && RAM_ARP_OCT_STATE == 0u) {
        const uint16_t idx = RAM_ARP_STEP_IDX;
        note = (uint8_t)(RAM_ARP_NOTE_LIST_A[(uint32_t)idx * 2u] & 0x7Fu);
        had_note = 1u;
    }
    RAM_LIVE_ARP_NR_CFG[1] = 0u;
    RAM_ARP_ACTIVE_NOTES = 0u;
    RAM_ARP_STEP_IDX = 0u;
    RAM_ARP_PHASE_CUR = 0u;
    /* D-025: preserve RAM_ARP_OCT_STATE so master 96-PPQN half-step phase stays locked */
    RAM_HELD_KEYS_CNT = 0u;
    for (uint8_t k = 0u; k < V31_NUM_KEYS; ++k) {
        volatile uint8_t *ks = &RAM_KEYBED_KEY_STATES[(uint32_t)k << 5u];
        ks[0] = 0u;
        ks[0x1Au] = 0u;
        ks[0x1Bu] = 0u;
    }
    g_isr.arp_q.wr = g_isr.arp_q.rd;
    v31_irq_restore(pm);

    if (had_note != 0u) {
        v31_on_arp_note_off(&g_v31, note);
    }
}

/* ---- Minimalistic 128x32 OLED Rendering (D-003, D-010, D-012, D-014, D-021, D-022) ---- */
static inline uint8_t oled_owns_screen_for(V31OledScreen scr) {
    if (scr == V31_OLED_FULLSCREEN_BAR) {
        return 1u;
    }
    if (RAM_FAV_BTN_HELD != 0u || RAM_ARP_BTN_HELD != 0u) {
        return 0u;
    }
    return (scr != V31_OLED_STOCK) ? 1u : 0u;
}

uint8_t mod_v31_oled_owns_screen(void) {
    return oled_owns_screen_for(v31_get_oled_screen(&g_v31));
}

static void wait_oled_dma_idle(void) {
    if (RAM_OLED_DMA_FSM == 0u) {
        return;
    }
    const uint32_t t0 = ad21_read_tick_20us_u32();
    while (RAM_OLED_DMA_FSM != 1u &&
           (uint32_t)(ad21_read_tick_20us_u32() - t0) < 100u) { /* max ~2 ms */
    }
}

static V31_NOINLINE void vram_zero(uint16_t off, uint8_t len) {
    volatile uint8_t *p = &OLED_VRAM[off];
    for (uint8_t i = 0u; i < len; ++i) {
        p[i] = 0u;
    }
}

static V31_NOINLINE void draw_bar_strip(uint8_t fill_w, uint8_t thick, uint8_t segs) {
    if (fill_w > 128u) {
        fill_w = 128u;
    }
    if (fill_w == g_m.last_bar_fill_w) {
        return;
    }
    g_m.last_bar_fill_w = fill_w;

    if (segs < 1u) {
        segs = 1u;
    } else if (segs > 16u) {
        segs = 16u;
    }

    const uint8_t p2_fill = thick ? 0xE0u : 0x80u;
    const uint8_t p3_fill = thick ? 0x07u : 0x03u;
    volatile uint8_t *row2 = &OLED_VRAM[256u];
    uint8_t next_i = 1u;
    uint8_t next_tx = (segs > 1u) ? (uint8_t)(128u / segs) : 127u;
    for (uint8_t x = 0u; x < 128u; ++x) {
        uint8_t b2 = (x < fill_w) ? p2_fill : 0x00u;
        uint8_t b3 = (x < fill_w) ? p3_fill : 0x01u;
        if (x == 0u || x == 127u || (next_i < segs && x == next_tx)) {
            b2 |= 0x0Eu;
            b3 |= 0x70u;
            if (next_i < segs && x == next_tx) {
                next_i++;
                if (next_i < segs) {
                    next_tx = (uint8_t)(((uint32_t)next_i * 128u) / segs);
                }
            }
        }
        row2[x] = b2;
        row2[x + 128u] = b3;
    }
}

static V31_NOINLINE void draw_str(uint8_t x, uint8_t y, const char *s) {
    oled_draw_string(x, y, s, ro_oled_font_5x8_desc, 0u);
}

static V31_NOINLINE char *append_os(char *dst, const char *end, uint16_t off) {
    return append_str(dst, end, ((const char *)&kOledStrs) + off);
}

static V31_NOINLINE void draw_os(uint8_t x, uint8_t y, uint16_t off) {
    draw_str(x, y, ((const char *)&kOledStrs) + off);
}

static V31_NOINLINE void draw_label_u32(uint8_t x, uint8_t y, uint16_t prefix_off, uint32_t val) {
    char buf[20];
    char *const end = &buf[sizeof(buf) - 1u];
    char *p = append_os(buf, end, prefix_off);
    append_u32(p, end, val);
    draw_str(x, y, buf);
}

static V31_NOINLINE void draw_label_pct(uint8_t x, uint8_t y, uint16_t prefix_off, uint32_t val) {
    char buf[16];
    char *const end = &buf[sizeof(buf) - 2u];
    char *p = append_os(buf, end, prefix_off);
    p = append_u32(p, end, val);
    *p++ = '%';
    *p = '\0';
    draw_str(x, y, buf);
}

static V31_NOINLINE void draw_label_str(uint8_t x, uint8_t y, uint16_t prefix_off, uint16_t suffix_off) {
    char buf[24];
    char *const end = &buf[sizeof(buf) - 1u];
    char *p = append_os(buf, end, prefix_off);
    append_os(p, end, suffix_off);
    draw_str(x, y, buf);
}

static V31_NOINLINE void format_quant_label(uint8_t qmode, uint8_t qstr, char *buf) {
    char *const end = buf + 11;
    buf[0] = 'Q';
    char *p = append_os(buf + 1, end,
                        (uint16_t)(OS(subdivs) + (uint16_t)(((uint8_t)(qmode - 1u) % V31_NUM_SUBDIVS) * 6u)));
    if (qstr == 1u || qstr == 2u) {
        *p++ = ' ';
        append_os(p, end, (uint16_t)(OS(quant_strs) + (uint16_t)(qstr * 5u)));
    }
}

static V31_NOINLINE void draw_status_circle(uint8_t solid) {
    const uint8_t mid = solid ? 0x7Eu : 0x42u;
    volatile uint8_t *vram = OLED_VRAM;
    vram[0u] = 0x3Cu;
    for (uint8_t x = 1u; x <= 4u; ++x) {
        vram[x] = mid;
    }
    vram[5u] = 0x3Cu;
}

static V31_NOINLINE void draw_mem_header(uint8_t mem_pct) {
    char buf[10];
    char *const end = &buf[sizeof(buf) - 2u];
    char *p = append_os(buf, end, OS(mem_sp));
    p = append_u32(p, end, mem_pct);
    *p++ = '%';
    *p = '\0';
    vram_zero(80u, 48u);
    const uint8_t len = (uint8_t)(p - buf);
    draw_str((uint8_t)(128u - (uint8_t)(len * 6u)), 0u, buf);
}

static V31_NOINLINE void draw_2x_num_right(uint32_t val) {
    char buf[6];
    char *const end = &buf[sizeof(buf) - 1u];
    char *p_end = append_u32(buf, end, val);
    const uint8_t len = (uint8_t)(p_end - buf);
    volatile uint8_t *row1 = &OLED_VRAM[128u];
    for (uint8_t x = 88u; x < 124u; ++x) {
        row1[x] &= 0x01u;
        row1[x + 128u] &= 0x80u;
    }
    const uint8_t cx = (len <= 3u) ? (uint8_t)(124u - (uint8_t)(len * 12u)) : 88u;
    volatile uint8_t *p = &row1[cx];
    for (uint8_t i = 0u; i < len; ++i) {
        const uint8_t *glyph = &ro_font_5x8_bitmap[(uint16_t)((uint8_t)buf[i] - 0x20u) * 5u];
        for (uint8_t col = 0u; col < 5u; ++col) {
            uint32_t m = 0u;
            for (uint32_t b = (uint32_t)(glyph[col] & 0x7Fu), s = 6u; b != 0u; b >>= 1u, s <<= 2u) {
                if ((b & 1u) != 0u) {
                    m |= s;
                }
            }
            const uint8_t lo = (uint8_t)m;
            const uint8_t hi = (uint8_t)(m >> 8u);
            p[0] |= lo;
            p[1] |= lo;
            p[128] |= hi;
            p[129] |= hi;
            p += 2;
        }
        p += 2;
    }
}

static V31_NOINLINE void draw_overview_pad_grid(void) {
    /* Right-side 2x4 pad map (x=73..125, Pages 0..2, 11x9 cells, 3 px gaps):
     * Top = PAD 5..8 (y=1..9: P0=0xFE, P1=0x03), Bottom = PAD 1..4 (y=13..21: P1=0xE0, P2=0x3F) */
    for (uint8_t idx = 0u; idx < 8u; ++idx) {
        const uint8_t top = (idx >= 4u) ? 1u : 0u;
        const uint8_t x0 = (uint8_t)(73u + (uint8_t)((idx & 3u) * 14u));
        const V31LoopSlot *lp = &g_v31.loops[idx];
        volatile uint8_t *pa = &OLED_VRAM[(top ? 0u : 128u) + x0];
        volatile uint8_t *pb = pa + 128u;
        const uint8_t full_a = top ? 0xFEu : 0xE0u;
        const uint8_t full_b = top ? 0x03u : 0x3Fu;
        const uint8_t edge_a = top ? 0x02u : 0x20u;
        const uint8_t edge_b = top ? 0x02u : 0x20u;
        for (uint8_t dx = 0u; dx < 11u; ++dx) {
            uint8_t ba = 0u;
            uint8_t bb = 0u;
            if (lp->occupied == 0u) {
                if (dx >= 3u && dx <= 7u) {
                    if (top != 0u) {
                        ba = 0x20u;
                    } else {
                        bb = 0x02u;
                    }
                }
            } else if (lp->muted != 0u) {
                const uint8_t side = (dx == 0u || dx == 10u) ? 1u : 0u;
                ba = side ? full_a : edge_a;
                bb = side ? full_b : edge_b;
            } else {
                ba = full_a;
                bb = full_b;
            }
            pa[dx] |= ba;
            pb[dx] |= bb;
        }
    }
}

static V31_NOINLINE void draw_metro_bars_page3(uint8_t anim_key) {
    const uint8_t num_bars = (uint8_t)(anim_key >> 4u);
    const uint8_t active_step = (uint8_t)(anim_key & 0x0Fu);
    const uint8_t start_x = (num_bars == 6u) ? 8u : 16u;
    const uint8_t pitch_x = (num_bars == 6u) ? 20u : 28u;
    volatile uint8_t *row3 = &OLED_VRAM[384u];
    for (uint8_t x = 0u; x < 128u; ++x) {
        uint8_t b = 0u;
        if (x >= start_x) {
            const uint8_t rel = (uint8_t)(x - start_x);
            const uint8_t idx = (uint8_t)(rel / pitch_x);
            const uint8_t off = (uint8_t)(rel % pitch_x);
            if (idx < num_bars && off < 12u) {
                if (idx == active_step) {
                    b = (idx == 0u) ? 0xF0u : 0xE0u;
                } else {
                    b = 0x80u;
                }
            }
        }
        row3[x] = b;
    }
}

static V31_NOINLINE uint8_t get_metro_visual_state(uint8_t always_active) {
    const uint8_t num_bars = (g_v31.metro_subdiv == V31_SUBDIV_1_4T) ? 6u : 4u;
    uint8_t active_step = 0x0Fu;
    if (always_active != 0u || g_v31.metro_user_enabled != 0u) {
        uint8_t clk_t = g_m.last_clk_tick;
        if (always_active != 0u && g_v31.rec_phase == V31_REC_COUNT_IN) {
            clk_t = (g_v31.rec_ticks > 0u) ? (uint8_t)(g_v31.rec_ticks - 1u) : 0u;
        }
        active_step = (num_bars == 6u)
            ? (uint8_t)((clk_t / 16u) % 6u)
            : (uint8_t)((clk_t / 24u) & 3u);
    }
    return (uint8_t)((num_bars << 4u) | active_step);
}

static V31_NOINLINE void render_v31_oled(V31OledScreen scr, uint8_t full_redraw,
                                         uint32_t metro_sig, uint32_t now32) {
    char line[24];
    char *const el = &line[sizeof(line) - 1u];
    const uint8_t mem_pct = v31_free_memory_pct(&g_v31);

    if (full_redraw != 0u) {
        wait_oled_dma_idle();
        oled_clear_vram();
        g_m.last_bar_fill_w = 0xFFu;
        g_m.last_oled_mem_pct = 0xFFu;
        g_m.last_oled_big_num = 0xFFFFu;
        g_m.idle_metro_beat = 0xFFu;

        if (scr == V31_OLED_FULLSCREEN_BAR) {
            const uint8_t is_rec = (g_v31.rec_phase == V31_REC_RECORDING) ? 1u : 0u;
            draw_status_circle(is_rec);
            draw_os(9u, 0u, is_rec ? OS(rec) : OS(count_in));
            draw_label_u32(61u, 0u, OS_L, (uint32_t)g_v31.rec_slot + 1u);
            draw_mem_header(mem_pct);
            g_m.last_oled_mem_pct = mem_pct;
            if (is_rec == 0u) {
                draw_os(9u, 16u, OS(get_ready));
            }
        } else if (scr == V31_OLED_LOOPER_DELETE_WARN && g_v31.delete_warn_loop >= 0) {
            draw_label_u32(0u, 0u, OS(delete_l), (uint32_t)g_v31.delete_warn_loop + 1u);
            draw_os(80u, 0u, OS(hold_2s));
        } else if (scr == V31_OLED_LOOPER_SELECTED && g_v31.selected_loop >= 0) {
            const uint8_t s = (uint8_t)g_v31.selected_loop;
            const V31LoopSlot *lp = &g_v31.loops[s];
            char *p = append_os(line, el, OS_L);
            p = append_u32(p, el, (uint32_t)s + 1u);
            append_os(p, el, lp->muted ? OS(sp_mute) : OS(sp_play));
            draw_str(0u, 0u, line);
            draw_label_u32(74u, 0u, OS(vol_sp), lp->volume);
        } else if (scr == V31_OLED_LOOPER_OVERVIEW) {
            if (g_v31.rec_phase == V31_REC_ARMED_WAIT_BAR) {
                draw_os(9u, 0u, OS(arm));
                draw_label_u32(61u, 0u, OS_L, (uint32_t)g_v31.rec_slot + 1u);
                draw_os(9u, 16u, v31_is_phrase_synced(&g_v31, 0, 0) ? OS(wait_bar_1) : OS(wait_next_bar));
                draw_mem_header(mem_pct);
            } else {
                draw_label_pct(0u, 0u, OS(mem_sp), mem_pct);
                draw_label_pct(0u, 8u, OS(vol_sp), g_v31.looper_master_vol);
                if (g_v31.quantize_mode != 0u && g_v31.quantize_strength != 0u) {
                    format_quant_label(g_v31.quantize_mode, g_v31.quantize_strength, line);
                    draw_str(0u, 16u, line);
                } else {
                    draw_os(0u, 16u, OS(q_off));
                }
                draw_overview_pad_grid();
            }
            g_m.last_oled_mem_pct = mem_pct;
        } else if (scr == V31_OLED_LOOPER_QUANT) {
            const uint8_t qstr = (g_v31.quantize_mode != 0u && g_v31.quantize_strength <= 3u)
                ? g_v31.quantize_strength : 0u;
            const uint8_t qx = (qstr == 0u) ? 110u : ((qstr == 3u) ? 74u : 80u);
            const uint8_t sw = (g_v31.swing_offset <= 25u) ? g_v31.swing_offset : 0u;
            draw_os(0u, 0u, OS(quantize));
            draw_os(qx, 0u, (uint16_t)(OS(quant_detail) + (uint16_t)(qstr * 10u)));
            if (qstr != 0u) {
                draw_os(0u, 8u, (uint16_t)(OS(subdivs) +
                        (uint16_t)(((uint8_t)(g_v31.quantize_mode - 1u) % V31_NUM_SUBDIVS) * 6u)));
            } else {
                draw_os(0u, 8u, OS(dashes));
            }
            draw_label_pct(74u, 8u, OS(swing_sp), 50u + (uint32_t)sw);
        } else if (scr == V31_OLED_METRO_DETAIL) {
            draw_label_str(0u, 0u, g_v31.metro_user_enabled ? OS(metro_on) : OS(metro_off),
                           (uint16_t)(OS(subdivs) + (uint16_t)((g_v31.metro_subdiv % V31_NUM_SUBDIVS) * 6u)));
            char *q = append_os(line, el, OS(vol_sp));
            q = append_u32(q, el, g_v31.metro_vol);
            q = append_os(q, el, OS(sp3_bpm_sp));
            append_u32(q, el, g_v31.bpm);
            draw_str(0u, 16u, line);
            g_m.last_metro_sig = metro_sig;
        } else if (scr == V31_OLED_TOAST) {
            if (g_v31.toast_type == V31_TOAST_BPM) {
                draw_label_u32(24u, 10u, OS(bpm_col), g_v31.bpm);
            } else if (g_v31.toast_type == V31_TOAST_KEY_CURVE) {
                draw_label_str(4u, 10u, OS(key_curve), (uint16_t)(OS(curves) + (uint16_t)((g_v31.key_curve & 3u) * 5u)));
            } else if (g_v31.toast_type == V31_TOAST_PAD_CURVE) {
                draw_label_str(4u, 10u, OS(pad_curve), (uint16_t)(OS(curves) + (uint16_t)((g_v31.pad_curve & 3u) * 5u)));
            } else if (g_v31.toast_type == V31_TOAST_RETAKE) {
                draw_label_u32(36u, 10u, OS(retake_l), (uint32_t)g_v31.rec_slot + 1u);
            } else if (g_v31.toast_type == V31_TOAST_LOOPS_FULL) {
                draw_os(16u, 4u, OS(loops_full));
                draw_os(7u, 18u, OS(del_first));
            } else if (g_v31.toast_type == V31_TOAST_MEM_FULL) {
                draw_os(16u, 4u, OS(mem_full));
                draw_os(7u, 18u, OS(del_first));
            }
        }
    }

    /* Update dynamic sub-regions in-place (ZERO oled_clear_vram calls on steady animation ticks!) */
    if (scr == V31_OLED_FULLSCREEN_BAR || scr == V31_OLED_LOOPER_OVERVIEW ||
        scr == V31_OLED_LOOPER_QUANT || scr == V31_OLED_METRO_DETAIL) {
        const uint8_t anim_key = get_metro_visual_state((scr != V31_OLED_METRO_DETAIL) ? 1u : 0u);
        if (full_redraw != 0u || anim_key != g_m.idle_metro_beat) {
            draw_metro_bars_page3(anim_key);
            g_m.idle_metro_beat = anim_key;
        }
        if (scr == V31_OLED_FULLSCREEN_BAR) {
            uint16_t big_num;
            if (g_v31.rec_phase == V31_REC_RECORDING) {
                if (mem_pct != g_m.last_oled_mem_pct) {
                    draw_mem_header(mem_pct);
                    g_m.last_oled_mem_pct = mem_pct;
                }
                big_num = (uint16_t)(1u + (g_v31.rec_ticks / V31_TICKS_PER_BAR));
            } else {
                const uint8_t num_bars = (uint8_t)(anim_key >> 4u);
                const uint8_t active_step = (uint8_t)(anim_key & 0x0Fu);
                big_num = (active_step < num_bars)
                    ? (uint16_t)(num_bars - active_step)
                    : (uint16_t)num_bars;
            }
            if (big_num != g_m.last_oled_big_num) {
                draw_2x_num_right(big_num);
                g_m.last_oled_big_num = big_num;
            }
        }
    } else if (scr == V31_OLED_LOOPER_DELETE_WARN && g_v31.delete_warn_loop >= 0) {
        const uint8_t p = (uint8_t)g_v31.delete_warn_loop;
        const uint32_t held_t = (uint32_t)(now32 - g_m.nr_pad_down_tick[p]);
        const uint32_t span = V31_DELETE_CONFIRM_TICKS - V31_DELETE_WARN_TICKS;
        uint32_t rem = (held_t > V31_DELETE_WARN_TICKS) ? (held_t - V31_DELETE_WARN_TICKS) : 0u;
        if (rem > span) {
            rem = span;
        }
        draw_bar_strip((uint8_t)((rem * 128u) / span), 1u, 2u);
    } else if (scr == V31_OLED_LOOPER_SELECTED && g_v31.selected_loop >= 0) {
        const V31LoopSlot *lp = &g_v31.loops[(uint8_t)g_v31.selected_loop];
        const uint8_t fill_w = (lp->length_ticks > 0u)
            ? (uint8_t)(((uint32_t)lp->play_tick * 128u) / lp->length_ticks)
            : 0u;
        uint32_t bars = lp->length_ticks / V31_TICKS_PER_BAR;
        if (bars < 1u) {
            bars = 1u;
        } else if (bars > 16u) {
            bars = 16u;
        }
        draw_bar_strip(fill_w, 0u, (uint8_t)bars);
    }

    RAM_OLED_DIRTY_FLAG = 0u;
    RAM_UI_SCREEN_MODE = 2u;
    g_m.oled_dirty = 0u;
    g_m.last_oled_bar_tick = g_v31.bar_tick;
}

static V31_NOINLINE void invalidate_idle_overlay(void) {
    g_m.idle_metro_beat = 0xFFu;
    g_m.idle_metro_drawn = 0u;
    g_m.idle_quant_drawn = 0u;
}

static V31_NOINLINE void update_idle_metro_anim(void) {
    const uint8_t dirty = RAM_OLED_DIRTY_FLAG;
    const uint8_t mode = RAM_UI_SCREEN_MODE;
    const uint8_t is_stock_idle =
        (RAM_FAV_BTN_HELD == 0u && RAM_ARP_BTN_HELD == 0u &&
         (dirty == 1u || dirty == 8u) &&
         (mode == 1u || mode == 2u)) ? 1u : 0u;
    if (is_stock_idle == 0u) {
        invalidate_idle_overlay();
        return;
    }
    if (g_v31.metro_user_enabled != 0u) {
        const uint8_t anim_key = get_metro_visual_state(0u);
        const uint8_t first_x = ((anim_key >> 4u) == 6u) ? 8u : 16u;
        if (anim_key != g_m.idle_metro_beat || g_m.idle_metro_drawn == 0u || OLED_VRAM[384u + first_x] == 0u) {
            draw_metro_bars_page3(anim_key);
            g_m.idle_metro_beat = anim_key;
            g_m.idle_metro_drawn = 1u;
        }
    } else if (g_m.idle_metro_drawn != 0u) {
        vram_zero(384u, 128u);
        g_m.idle_metro_drawn = 0u;
        g_m.idle_metro_beat = 0xFFu;
    }

    /* Idle screen active quantization badge (#4):
     * - Internal Sounds ON:  Page 0 x=0..59 (flush top-left, symmetric with "001" at x=110)
     * - Internal Sounds OFF: Page 2 x=0..59 (left of "BPM:120" at x=65, clear of "FAV: ...") */
    const uint8_t int_on = g_v31.internal_sounds_on;
    const uint8_t qy = int_on ? 0u : 16u;
    const uint16_t qoff = int_on ? 0u : 256u;
    if (g_v31.quantize_mode != 0u && g_v31.quantize_strength != 0u) {
        const uint8_t sig = (uint8_t)(g_v31.quantize_mode |
                                      (uint8_t)(g_v31.quantize_strength << 3u) |
                                      (uint8_t)(int_on << 5u));
        if (g_m.idle_quant_drawn != sig || OLED_VRAM[qoff] == 0u) {
            vram_zero(qoff, 62u);
            char qbuf[12];
            format_quant_label(g_v31.quantize_mode, g_v31.quantize_strength, qbuf);
            draw_str(0u, qy, qbuf);
            g_m.idle_quant_drawn = sig;
        }
    } else if (g_m.idle_quant_drawn != 0u) {
        const uint16_t old_off = ((g_m.idle_quant_drawn & 0x20u) != 0u) ? 0u : 256u;
        vram_zero(old_off, 62u);
        g_m.idle_quant_drawn = 0u;
    }
}

static V31_NOINLINE void reset_stock_oled_cache(void) {
    g_m.last_oled_screen = (uint8_t)V31_OLED_STOCK;
    g_m.last_oled_rec_phase = 0xFFu;
    g_m.last_bar_fill_w = 0xFFu;
    invalidate_idle_overlay();
}

static V31_NOINLINE void restore_stock_oled(void) {
    if (RAM_FAV_BTN_HELD == 0u && RAM_ARP_BTN_HELD == 0u) {
        RAM_OLED_DIRTY_FLAG = 0u;
        stock_fn_0800fbe0();
    }
}

static V31_NOINLINE void show_stock_arp_nr_popup(void) {
    if (v31_get_oled_screen(&g_v31) != V31_OLED_FULLSCREEN_BAR) {
        if (g_v31.focus_mode == V31_FOCUS_DRUMS) {
            fn_08010ad4((void *)RAM_LIVE_ARP_NR_CFG);
        } else {
            fn_08010928((void *)RAM_LIVE_ARP_NR_CFG);
        }
    }
}

/* Roland GS Voice Reserve (40 01 10): reserve 2 voices for Part 16 (Ch 16 Metronome) */
static const uint8_t kGsMetroVoiceReserve[26] = {
    0xF0u, 0x41u, 0x10u, 0x42u, 0x12u, 0x40u, 0x01u, 0x10u,
    0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 2u,
    0x2Du, 0xF7u
};

static void v31_emit_sam_metro_voice_reserve(void) {
    if (RAM_INTERNAL_SOUNDS_ON != 0u) {
        sam_uart_enqueue(26u, kGsMetroVoiceReserve);
    }
}

/* ---- SAM-Only Loop Setup Resync (when INTERNAL SOUNDS turns ON) ---- */
static void resync_one_loop_to_sam(uint8_t slot) {
    if (RAM_INTERNAL_SOUNDS_ON != 0u) {
        v31_loop_apply_channel_setup_targets(&g_v31, slot, V31_DST_SAM);
    }
}

/* ---- True-Triplet Arp/NR Division & Swing Helper (D-025) ---- */
static void compute_arp_nr_div_swing(uint8_t div, uint8_t swing, uint8_t *out_d, uint8_t *out_w) {
    const uint8_t shift = (uint8_t)((div & 7u) >> 1u);
    /* Exact triplet base: 64/32/16/8 @ 96-PPQN (fixes stock Akai's buggy 0x48 = 72/36/18/9) */
    const uint8_t base = (uint8_t)(((div & 1u) != 0u ? 64u : 96u) >> shift);
    uint8_t sw = swing;
    if (sw > 25u) {
        sw = 25u;
    }
    uint8_t d = (uint8_t)(((uint32_t)base * (50u + (uint32_t)sw)) / 100u);
    if (d == 0u) {
        d = 1u;
    } else if (d >= base) {
        d = (uint8_t)(base - 1u);
    }
    *out_d = d;
    *out_w = (uint8_t)(base - d);
}

static void sync_arp_nr_div_swing(uint8_t force_resync) {
    uint8_t d = 48u;
    uint8_t w = 48u;
    compute_arp_nr_div_swing(RAM_LIVE_ARP_NR_CFG[2], RAM_LIVE_ARP_NR_CFG[5], &d, &w);
    if (RAM_ARP_DIV_CUR != d || RAM_ARP_SWING_CUR != w) {
        RAM_ARP_DIV_CUR = d;
        RAM_ARP_SWING_CUR = w;
        if (force_resync != 0u) {
            RAM_ARP_NOTE_HELD_FLAG = 1u;
        }
    }
}

/* ---- Lifecycle Hooks ---- */
void mod_v31_early_init(void) {
    v31_core_init(&g_v31, 0, ro_pad_vel_lut);
    v31_set_drum_pad_note_lut(&g_v31, ro_pad_curve_aux_lut);
    for (uint8_t f = 0u; f < V31_NUM_FX; ++f) {
        g_v31_drum_fx_takeover[f].locked = 0u;
        g_v31_drum_fx_takeover[f].dir = 0u;
        g_v31_drum_fx_takeover[f].val = v31_drum_neutral_fx((V31FxIndex)f);
    }
    g_m.last_clk_tick32 = ad21_read_tick_20us_u32();
    g_m.last_nr_led = 0xFFu;
    g_m.last_int_sounds_led = 0xFFu;
    g_m.last_tap_led = 0xFFu;
    reset_stock_oled_cache();
    g_m.last_metro_sig = 0xFFFFFFFFu;
}

static V31_NOINLINE void sync_stock_preset_fields(uint8_t is_boot) {
    sync_live_synth_meta();
    g_v31.arp_enabled = (RAM_LIVE_ARP_NR_CFG[0] != 0u) ? 1u : 0u;
    g_v31.keys_drum_pad_bank = (RAM_PAD_BANK_CUR != 0u) ? 1u : 0u;
    const uint8_t oct_u8 = RAM_KEYBED_OCTAVE;
    const int8_t oct_rel = (oct_u8 <= 8u) ? (int8_t)((int8_t)oct_u8 - 4) : 0;
    g_v31.keys_octave = oct_rel;
    if (is_boot != 0u || g_v31.focus_mode == V31_FOCUS_KEYS) {
        g_v31.active_octave = oct_rel;
    } else {
        g_v31.active_octave = 0;
        v31_hw_on_keys_octave_changed(0);
    }
    uint16_t bpm = RAM_LIVE_BPM_U16;
    if (bpm >= V31_BPM_MIN && bpm <= V31_BPM_MAX) {
        g_v31.bpm = bpm;
        g_m.last_stock_bpm = bpm;
    } else if (is_boot != 0u) {
        g_v31.bpm = V31_BPM_DEFAULT;
        g_m.last_stock_bpm = V31_BPM_DEFAULT;
        RAM_LIVE_BPM_U16 = V31_BPM_DEFAULT;
    }
    const uint8_t stock_sw = RAM_LIVE_ARP_NR_CFG[5];
    g_v31.swing_offset = (stock_sw <= 25u) ? stock_sw : 0u;
    sync_arp_nr_div_swing(0u);
}

void mod_v31_post_boot_sync(void) {
    g_isr.fav_loaded_pending = 0u;
    v31_sync_internal_sounds_hw(&g_v31, RAM_INTERNAL_SOUNDS_ON);
    g_v31.drums_nr_enabled = (RAM_NR_ACTIVE != 0u) ? 1u : 0u;
    sync_stock_preset_fields(1u);
    g_m.next_tick96 = 0u;
    g_m.cur_tick96 = 0u;
    g_m.clk96_acc = 0u;
    g_m.last_clk_tick32 = ad21_read_tick_20us_u32();
    g_m.last_ext_ppqn = RAM_MIDI_CLK_PPQN_CNT;
    g_m.ext_sub_tick = 0u;
    g_m.ext_sub_last_tick32 = g_m.last_clk_tick32;
    g_m.ext_clk_locked = 0u;
    RAM_ARP_PPQN_POS = 0u;
    RAM_ARP_LAST_CLK_INDEX = 0u;
    RAM_ARP_OCT_STATE = 1u;
    RAM_ARP_STEP_ACTIVE = 1u;
    RAM_ARP_INIT_FLAG = 0u;
    RAM_TAP_HELD_FLAG = 0u;
    RAM_ARP_NOTE_HELD_FLAG = 0u;
    v31_emit_sam_metro_voice_reserve();
    mod_v31_arm_drum_fx_takeover();
    sync_arp_and_pab_leds();
    sync_nr_led(1u);
    sync_int_sounds_led(1u, 0u);
}

static V31_NOINLINE void apply_fav_loaded_sync(void) {
    sync_stock_preset_fields(0u);
    if (RAM_LIVE_ARP_NR_CFG[7] == 0u) {
        /* Undo fav_load_slot's arp_nr_recalc_period(0) & RAM_TAP_HELD_FLAG=1 clobber (D-025) */
        RAM_ARP_PPQN_POS = g_m.cur_tick96;
        RAM_TAP_HELD_FLAG = 0u;
        RAM_ARP_NOTE_HELD_FLAG = 1u;
    }
    sync_arp_and_pab_leds();
}

void mod_v31_on_fav_loaded(void) {
    /* Defer g_v31 mutation out of TMR3 ISR to main-loop mod_v31_tick() */
    g_isr.fav_loaded_pending = 1u;
}

/* ---- Master Volume (Universal Master Volume SysEx, D-005 / CUJ-19) ---- */
void mod_v31_set_master_volume(uint8_t vol) {
    const uint8_t v = (vol > 127u) ? 127u : vol;
    const uint8_t syx[8] = { 0xF0u, 0x7Fu, 0x7Fu, 0x04u, 0x01u, 0x00u, v, 0xF7u };
    sam_uart_enqueue(8u, syx);
}

void mod_v31_on_internal_sounds_changed(uint8_t on) {
    const uint32_t now32 = ad21_read_tick_20us_u32();
    v31_sync_internal_sounds_hw(&g_v31, on);
    if (on != 0u) {
        g_v31.metro_init_sent = 0u;
        v31_emit_sam_metro_voice_reserve();
        sync_live_synth_meta();
        for (uint8_t f = 0u; f < V31_NUM_FX; ++f) {
            sam_send_cc(V31_CH_LIVE_DRUMS, v31_fx_cc_number((V31FxIndex)f), g_v31.drums_fx[f]);
        }
        uint8_t mask = 0u;
        for (uint8_t s = 0u; s < V31_NUM_LOOPS; ++s) {
            if (g_v31.loops[s].occupied != 0u) {
                mask |= (uint8_t)(1u << s);
            }
        }
        g_m.sam_resync_mask = mask;
        g_m.last_resync_tick = now32 - V31_SAM_RESYNC_GAP_TICKS;
    } else {
        v31_flush_all_live_held(&g_v31);
        g_m.sam_resync_mask = 0u;
    }
    invalidate_idle_overlay();
    sync_int_sounds_led(1u, beat_pulse_active(now32));
}

/* ---- Lock-Free Pad FSR Queue Drain (also invoked before button edge transitions) ---- */
static V31_NOINLINE void drain_pad_queue(uint32_t now32) {
    volatile V31EvQueue *q = &g_isr.pad_q;
    while (q->rd != q->wr) {
        const uint8_t rd = q->rd;
        const uint8_t pad = q->ev[rd].a;
        const uint8_t pressed = q->ev[rd].b;
        const uint8_t vel = q->ev[rd].c;
        q->rd = (uint8_t)((rd + 1u) & V31_EV_Q_MASK);

        const V31ActionResult res = v31_on_pad_event(&g_v31, pad, pressed, vel);
        if (res == V31_ACT_SECONDARY) {
            if (g_v31.fl_shift_suppress != 0u) {
                RAM_FL_SHIFT_SUPPRESS = 1u;
            }
            arm_toast_timer();
            sync_pad_leds(1u);
        } else if (res == V31_ACT_LOOPER) {
            if (pressed != 0u && pad < V31_NUM_PADS &&
                (g_v31.nr_pad_pressed_mask & (uint8_t)(1u << pad)) != 0u) {
                g_m.nr_pad_down_tick[pad] = now32;
            }
            if (pressed != 0u && g_v31.toast_active != 0u &&
                g_v31.toast_type == V31_TOAST_MEM_FULL) {
                arm_toast_timer();
            }
            sync_pad_leds(1u);
            sync_nr_led(1u);
            g_m.oled_dirty = 1u;
        }
    }
}

/* ---- Button Handlers (03_buttons_factory_and_snake.s) ---- */
uint8_t mod_v31_on_btn_press(uint8_t btn_id) {
    const uint32_t now32 = ad21_read_tick_20us_u32();
    drain_pad_queue(now32);
    sync_live_synth_meta();

    if (btn_id == BTN_ID_FAVORITES) {
        v31_on_favorites_button(&g_v31, 1u);
        g_m.last_pad_led_mode = (uint8_t)V31_PAD_LED_STOCK;
        if (g_v31.int_sounds_held != 0u) {
            RAM_INT_SOUNDS_SUPPRESS = 1u;
            g_m.last_oled_screen = (uint8_t)V31_OLED_STOCK;
        }
        return 0u;
    }
    if (btn_id == BTN_ID_INTERNAL_SOUNDS) {
        v31_sync_internal_sounds_hw(&g_v31, RAM_INTERNAL_SOUNDS_ON);
        v31_on_internal_sounds_button(&g_v31, 1u);
        g_m.int_sounds_down_tick = now32;
        if (RAM_FAV_BTN_HELD == 0u) {
            g_m.oled_dirty = 1u;
        }
        return 0u;
    }
    if (btn_id == BTN_ID_FULL_LEVEL) {
        v31_on_full_level_button(&g_v31, 1u);
        if (g_v31.fl_shift_suppress != 0u) {
            RAM_FL_SHIFT_SUPPRESS = 1u;
            if (g_v31.toast_active != 0u &&
                (g_v31.toast_type == V31_TOAST_LOOPS_FULL ||
                 g_v31.toast_type == V31_TOAST_MEM_FULL)) {
                arm_toast_timer();
            }
            g_m.rapid_blink_phase = 1u;
            g_m.last_rapid_blink_tick = now32;
            sync_pad_leds(1u);
            sync_nr_led(1u);
            g_m.oled_dirty = 1u;
            return 1u;
        }
        sync_pad_leds(1u);
        return 0u;
    }
    if (btn_id == BTN_ID_NOTE_REPEAT) {
        v31_on_note_repeat_button(&g_v31, 1u);
        if (g_v31.int_sounds_used != 0u) {
            RAM_INT_SOUNDS_SUPPRESS = 1u;
            sync_int_sounds_led(1u, beat_pulse_active(now32));
        }
        if (g_v31.fl_shift_suppress != 0u) {
            RAM_FL_SHIFT_SUPPRESS = 1u;
        }
        if (g_v31.toast_active != 0u &&
            (g_v31.toast_type == V31_TOAST_RETAKE ||
             g_v31.toast_type == V31_TOAST_LOOPS_FULL ||
             g_v31.toast_type == V31_TOAST_MEM_FULL)) {
            arm_toast_timer();
        }
        g_m.rapid_blink_phase = 1u;
        g_m.last_rapid_blink_tick = now32;
        g_m.sel_blink_phase = 1u;
        g_m.last_sel_blink_tick = now32;
        sync_pad_leds(1u);
        sync_nr_led(1u);
        g_m.oled_dirty = 1u;
        return 1u;
    }
    if (btn_id == BTN_ID_DRUMS) {
        if (!v31_set_focus_mode(&g_v31, V31_FOCUS_DRUMS)) {
            return 1u; /* Blocked during RECORDING (D-019) */
        }
        flush_stock_arp();
        sync_arp_and_pab_leds();
        mod_v31_arm_drum_fx_takeover();
        sync_pad_leds(1u);
        return 0u;
    }
    if (btn_id == BTN_ID_KEYS) {
        if (!v31_set_focus_mode(&g_v31, V31_FOCUS_KEYS)) {
            return 1u; /* Blocked during RECORDING (D-019) */
        }
        RAM_PAD_BANK_CUR = g_v31.keys_drum_pad_bank;
        fn_080136bc();
        sync_arp_and_pab_leds();
        sync_pad_leds(1u);
        fn_08014f7c();
        return 0u;
    }
    if (btn_id == BTN_ID_PAD_BANK) {
        v31_on_pads_ab_button(&g_v31, 1u);
        if (g_v31.focus_mode == V31_FOCUS_KEYS) {
            RAM_PAD_BANK_CUR = g_v31.keys_drum_pad_bank;
            fn_080136bc();
            sync_arp_and_pab_leds();
        }
        return 1u;
    }
    if (btn_id == BTN_ID_OCT_MINUS) {
        g_m.oct_minus_held = 1u;
        if (g_m.oct_plus_held != 0u) {
            v31_reset_octave(&g_v31);
        } else {
            v31_shift_octave(&g_v31, -1);
        }
        return 1u;
    }
    if (btn_id == BTN_ID_OCT_PLUS) {
        g_m.oct_plus_held = 1u;
        if (g_m.oct_minus_held != 0u) {
            v31_reset_octave(&g_v31);
        } else {
            v31_shift_octave(&g_v31, 1);
        }
        return 1u;
    }
    if (btn_id == BTN_ID_ARP) {
        RAM_ARP_SEC_MODIFIED = 0u;
        RAM_ARP_BTN_HELD = 1u;
        show_stock_arp_nr_popup();
        return 1u;
    }
    return 0u;
}

uint8_t mod_v31_on_btn_release(uint8_t btn_id) {
    const uint32_t now32 = ad21_read_tick_20us_u32();
    drain_pad_queue(now32);
    if (btn_id == BTN_ID_FAVORITES) {
        v31_on_favorites_button(&g_v31, 0u);
        return 0u; /* Post-release wrapper calls mod_v31_on_post_fav_release() */
    }
    if (btn_id == BTN_ID_INTERNAL_SOUNDS) {
        const uint8_t prev_int = RAM_INTERNAL_SOUNDS_ON ? 1u : 0u;
        v31_on_internal_sounds_button(&g_v31, 0u);
        /* v31_on_internal_sounds_button already ran exact 3-state A/B/C transition via callback */
        RAM_INT_SOUNDS_SUPPRESS = 1u;
        sync_int_sounds_led(1u, beat_pulse_active(now32));
        if (RAM_FAV_BTN_HELD == 0u) {
            if (v31_get_oled_screen(&g_v31) == V31_OLED_STOCK) {
                reset_stock_oled_cache();
                if ((RAM_INTERNAL_SOUNDS_ON ? 1u : 0u) == prev_int) {
                    restore_stock_oled();
                }
            } else {
                g_m.oled_dirty = 1u;
            }
        }
        return 0u;
    }
    if (btn_id == BTN_ID_FULL_LEVEL) {
        const uint8_t sup = v31_on_full_level_button(&g_v31, 0u);
        if (sup != 0u) {
            RAM_FL_SHIFT_SUPPRESS = 1u;
        }
        sync_pad_leds(1u);
        return 0u;
    }
    if (btn_id == BTN_ID_NOTE_REPEAT) {
        v31_on_note_repeat_button(&g_v31, 0u);
        sync_pad_leds(1u);
        sync_nr_led(1u);
        if (v31_get_oled_screen(&g_v31) == V31_OLED_STOCK) {
            reset_stock_oled_cache();
            restore_stock_oled();
        } else {
            g_m.oled_dirty = 1u;
        }
        return 1u;
    }
    if (btn_id == BTN_ID_PAD_BANK) {
        if (g_v31.focus_mode == V31_FOCUS_DRUMS) {
            v31_on_pads_ab_button(&g_v31, 0u);
            sync_arp_and_pab_leds();
        }
        return 1u;
    }
    if (btn_id == BTN_ID_OCT_MINUS) {
        g_m.oct_minus_held = 0u;
        return 1u;
    }
    if (btn_id == BTN_ID_OCT_PLUS) {
        g_m.oct_plus_held = 0u;
        return 1u;
    }
    if (btn_id == BTN_ID_ARP) {
        RAM_ARP_BTN_HELD = 0u;
        if (RAM_ARP_SEC_MODIFIED == 0u) {
            v31_on_arp_button_toggle(&g_v31);
            if (g_v31.focus_mode == V31_FOCUS_KEYS) {
                if (g_v31.arp_enabled != 0u) {
                    v31_flush_all_live_held(&g_v31);
                }
                flush_stock_arp();
                RAM_LIVE_ARP_NR_CFG[0] = g_v31.arp_enabled;
            } else {
                RAM_NR_ACTIVE = g_v31.drums_nr_enabled;
            }
            sync_arp_and_pab_leds();
        }
        RAM_ARP_SEC_MODIFIED = 0u;
        if (mod_v31_oled_owns_screen() != 0u) {
            g_m.oled_dirty = 1u;
        } else {
            reset_stock_oled_cache();
            restore_stock_oled();
        }
        return 1u;
    }
    return 0u;
}

void mod_v31_on_post_fav_release(void) {
    sync_pad_leds(1u);
    sync_int_sounds_led(1u, beat_pulse_active(ad21_read_tick_20us_u32()));
    invalidate_idle_overlay();
    if (mod_v31_oled_owns_screen() != 0u) {
        g_m.oled_dirty = 1u;
    }
}

/* ---- Keybed Intercept (01_keybed_and_arp.s) ---- */
uint8_t mod_v31_on_key(uint8_t key_idx, uint8_t *key_state) {
    if (key_idx >= V31_NUM_KEYS || key_state == 0) {
        return 0u;
    }
    const uint8_t pressed = key_state[0];
    const uint8_t vel = key_state[0x18];

    /* Priority 1: ARP ON/OFF held -> focus-aware Arp (KEYS) or Note Repeat (DRUMS) params (D-008, D-017) */
    if (RAM_ARP_BTN_HELD != 0u) {
        if (pressed == 0u && g_v31.held[key_idx].ch != 0xFFu) {
            v31_on_key_event(&g_v31, key_idx, 0u, 0u);
            return 1u;
        }
        if (g_v31.focus_mode == V31_FOCUS_KEYS) {
            return 0u; /* Stock handles all 25 Arp secondary keys + LED 10 + Arp popup */
        }
        if (pressed != 0u) {
            RAM_ARP_SEC_MODIFIED = 1u;
            uint8_t changed = 0u;
            if (key_idx < 8u) {
                RAM_LIVE_ARP_NR_CFG[2] = key_idx;
                sync_arp_nr_div_swing(0u);
                fn_0800bd1e(1u);
                changed = 1u;
            } else if (key_idx >= 19u && key_idx <= 23u) {
                const uint8_t sw = kSwingLut[key_idx - 19u];
                RAM_LIVE_ARP_NR_CFG[5] = sw;
                g_v31.swing_offset = sw;
                sync_arp_nr_div_swing(0u);
                fn_0800bd1e(1u);
                changed = 1u;
            } else if (key_idx == 24u) {
                if (RAM_LIVE_ARP_NR_CFG[7] == 0u) {
                    RAM_LIVE_ARP_NR_CFG[7] = 1u;
                    *(volatile uint8_t *)0x20004002u = 1u;
                } else {
                    RAM_LIVE_ARP_NR_CFG[7] = 0u;
                    fn_0800bd1e(1u);
                }
                changed = 1u;
            }
            if (changed != 0u) {
                fn_0800e05c(LED_ARP, 3u, 0x1388u, 0u, v31_get_arp_led(&g_v31));
                if (v31_get_oled_screen(&g_v31) != V31_OLED_FULLSCREEN_BAR) {
                    fn_08010ad4((void *)RAM_LIVE_ARP_NR_CFG);
                }
            }
        }
        return 1u;
    }

    /* Priority 2: INTERNAL SOUNDS + [C3..F3] metronome subdivision (raw physical key_idx 0..5, D-017) */
    if (g_v31.int_sounds_held != 0u && g_v31.fav_held == 0u && key_idx < V31_NUM_SUBDIVS) {
        v31_on_key_event(&g_v31, key_idx, pressed, vel);
        if (g_v31.int_sounds_used != 0u) {
            RAM_INT_SOUNDS_SUPPRESS = 1u;
            g_m.oled_dirty = 1u;
        }
        return 1u;
    }

    /* Priority 2b: NOTE REPEAT + [C3..F3] quantize or [G4..B4] shared swing (IDLE, !FAV; before stock Arp!) */
    if (g_v31.nr_held != 0u && g_v31.rec_phase == V31_REC_IDLE && g_v31.fav_held == 0u &&
        (key_idx < V31_NUM_SUBDIVS || (key_idx >= 19u && key_idx <= 23u))) {
        v31_on_key_event(&g_v31, key_idx, pressed, vel);
        if (pressed != 0u) {
            if (key_idx >= 19u && key_idx <= 23u) {
                RAM_LIVE_ARP_NR_CFG[5] = g_v31.swing_offset;
                sync_arp_nr_div_swing(1u);
            }
            g_m.oled_dirty = 1u;
            sync_pad_leds(1u);
        }
        return 1u;
    }

    /* Priority 3: DRUMS mode -> PADS A/B audition OR Ch 10 drum keys (Arp suspended, D-016..D-019) */
    if (g_v31.focus_mode == V31_FOCUS_DRUMS) {
        v31_on_key_event(&g_v31, key_idx, pressed, vel);
        return 1u;
    }

    /* Priority 4: KEYS mode with Keyboard Arp ON -> delegate to stock Arp (with Drum-loop lockout) */
    if (v31_is_arp_effective(&g_v31)) {
        if (pressed != 0u && v31_is_engine_blocked(&g_v31, V31_KIND_MELODIC)) {
            return 1u;
        }
        return 0u;
    }

    /* Priority 5: KEYS mode direct melodic play -> v31_core (Ch 1, USB + SAM + recording) */
    v31_on_key_event(&g_v31, key_idx, pressed, vel);
    return 1u;
}

/* ---- TMR3 ISR Hooks (Lock-Free Ring Enqueue, NEVER touch V31State!) ---- */
static V31_NOINLINE void ev_q_push_isr(volatile V31EvQueue *q, uint8_t a, uint8_t b, uint8_t c) {
    const uint8_t wr = q->wr;
    const uint8_t nxt = (uint8_t)((wr + 1u) & V31_EV_Q_MASK);
    if (nxt != q->rd) {
        q->ev[wr].a = a;
        q->ev[wr].b = b;
        q->ev[wr].c = c;
        q->wr = nxt;
    }
}

static V31_NOINLINE void arp_q_push_isr(uint8_t is_on, int16_t note, uint8_t vel) {
    if (g_v31.focus_mode != V31_FOCUS_KEYS) {
        return;
    }
    if (note < 0) note = 0;
    else if (note > 127) note = 127;
    ev_q_push_isr(&g_isr.arp_q, is_on, (uint8_t)note, vel);
}

void mod_v31_on_arp_note_on_isr(int16_t note, uint8_t vel) {
    arp_q_push_isr(1u, note, vel);
}

void mod_v31_on_arp_note_off_isr(int16_t note) {
    arp_q_push_isr(0u, note, 0u);
}

void mod_v31_on_nr_gate_isr(uint8_t gate_on) {
    if (gate_on == 1u && g_v31.drums_nr_enabled != 0u) {
        g_isr.nr_step_pending = 1u;
    }
}

uint8_t mod_v31_on_pad_hit_isr(uint8_t pad_idx, uint8_t vel) {
    if (pad_idx >= V31_NUM_PADS || RAM_FAV_BTN_HELD != 0u) {
        return 0u;
    }
    ev_q_push_isr(&g_isr.pad_q, pad_idx, 1u, vel);
    const uint8_t bit = (uint8_t)(1u << pad_idx);
    if (g_v31.nr_held != 0u || g_v31.fl_held != 0u) {
        if (g_v31.fl_held != 0u && g_v31.nr_held == 0u && g_v31.fav_held == 0u) {
            RAM_FL_SHIFT_SUPPRESS = 1u;
        }
        g_isr.pad_suppress_at_mask |= bit;
        return 1u; /* Skip stock LED, AT, and Note On */
    }
    if (g_v31.focus_mode == V31_FOCUS_DRUMS) {
        g_isr.pad_suppress_at_mask |= bit;
        if (!v31_is_engine_blocked(&g_v31, V31_KIND_MELODIC)) {
            led_set_brightness(ro_pad_led_lut[pad_idx], 32u);
        }
        return 1u; /* Chord Pads: tactile LED only, no stock AT or Ch 10 drum */
    }
    if (v31_is_engine_blocked(&g_v31, V31_KIND_DRUMS)) {
        g_isr.pad_suppress_at_mask |= bit;
        return 1u; /* Opposite surface locked out during Melodic loop recording */
    }
    g_isr.pad_suppress_at_mask &= (uint8_t)~bit;
    return 2u; /* Let stock update pad LED & AT timer, skip stock Note On */
}

uint8_t mod_v31_on_pad_rel_isr(uint8_t pad_idx) {
    if (pad_idx >= V31_NUM_PADS || RAM_FAV_BTN_HELD != 0u) {
        return 0u;
    }
    ev_q_push_isr(&g_isr.pad_q, pad_idx, 0u, 0u);
    const uint8_t bit = (uint8_t)(1u << pad_idx);
    const uint8_t was_sup = ((g_isr.pad_suppress_at_mask & bit) != 0u) ? 1u : 0u;
    g_isr.pad_suppress_at_mask &= (uint8_t)~bit;
    if (g_v31.nr_held != 0u || g_v31.fl_held != 0u) {
        return 1u;
    }
    if (was_sup != 0u) {
        led_set_brightness(ro_pad_led_lut[pad_idx], 0u);
        return 1u;
    }
    return 2u; /* Let stock clear LED & flush AT-0, skip stock Note Off */
}

uint8_t mod_v31_on_at_skip_pad(uint8_t pad_idx) {
    if (pad_idx >= V31_NUM_PADS) {
        return 1u;
    }
    if (g_v31.nr_held != 0u || g_v31.fl_held != 0u || g_v31.fav_held != 0u ||
        g_v31.focus_mode == V31_FOCUS_DRUMS ||
        (g_isr.pad_suppress_at_mask & (uint8_t)(1u << pad_idx)) != 0u) {
        return 1u;
    }
    return 0u;
}

/* ---- Encoder & Tempo Hooks (06_usb_class_pots_and_oled_drv.s, 03_buttons_factory_and_snake.s) ---- */
uint8_t mod_v31_on_encoder_pre(int8_t delta) {
    if (delta == 0) {
        return 0u;
    }
    if ((g_v31.int_sounds_held != 0u && g_v31.fav_held == 0u) || g_v31.nr_held != 0u) {
        int32_t scaled = (int32_t)delta * 4;
        if (scaled > 127) scaled = 127;
        else if (scaled < -127) scaled = -127;
        const V31ActionResult res = v31_on_encoder(&g_v31, (int8_t)scaled);
        if (res == V31_ACT_METRONOME) {
            RAM_INT_SOUNDS_SUPPRESS = 1u;
            g_m.oled_dirty = 1u;
            sync_int_sounds_led(1u, beat_pulse_active(ad21_read_tick_20us_u32()));
        } else if (res == V31_ACT_LOOPER) {
            g_m.oled_dirty = 1u;
            sync_pad_leds(0u);
        }
        return 1u; /* Always consume encoder while INTERNAL SOUNDS or NOTE REPEAT held */
    }
    return 0u;
}

void mod_v31_on_bpm_changed(void) {
    const uint16_t bpm = RAM_LIVE_BPM_U16;
    g_m.last_stock_bpm = bpm;
    v31_set_bpm(&g_v31, bpm);
    if (RAM_ARP_BTN_HELD != 0u && v31_get_oled_screen(&g_v31) != V31_OLED_FULLSCREEN_BAR) {
        show_stock_arp_nr_popup();
        g_v31.toast_active = 0u;
    } else {
        arm_toast_timer();
    }
}

void mod_v31_on_tap_tempo(void) {
    if (RAM_LIVE_ARP_NR_CFG[7] != 0u) {
        return; /* External clock active */
    }
    /* Undo tap_tempo_press's arp_nr_recalc_period(0) & RAM_TAP_HELD_FLAG=1 clobber (D-025) */
    RAM_ARP_PPQN_POS = g_m.cur_tick96;
    RAM_TAP_HELD_FLAG = 0u;
    mod_v31_on_bpm_changed();
}

static V31_NOINLINE void drain_arp_and_nr_events(void) {
    volatile V31EvQueue *q = &g_isr.arp_q;
    while (q->rd != q->wr) {
        const uint8_t rd = q->rd;
        const uint8_t is_on = q->ev[rd].a;
        const uint8_t note = q->ev[rd].b;
        const uint8_t vel = q->ev[rd].c;
        q->rd = (uint8_t)((rd + 1u) & V31_EV_Q_MASK);

        if (is_on != 0u) {
            v31_on_arp_note_on(&g_v31, note, vel);
        } else {
            v31_on_arp_note_off(&g_v31, note);
        }
    }
    if (g_isr.nr_step_pending != 0u) {
        g_isr.nr_step_pending = 0u;
        const uint8_t fl_vel = RAM_FULL_LEVEL_ACTIVE ? 127u : 0u;
        if (g_v31.focus_mode == V31_FOCUS_KEYS && fl_vel == 0u) {
            for (uint8_t p = 0u; p < V31_NUM_PADS; ++p) {
                if (g_v31.held[V31_NUM_KEYS + p].ch == V31_CH_LIVE_DRUMS) {
                    const uint16_t adc = *(const volatile uint16_t *)(RAM_PAD_STATES_BASE + (uint32_t)p * RAM_PAD_STATE_STRIDE);
                    v31_set_pad_live_vel(&g_v31, p, pad_adc_to_vel(adc));
                }
            }
        }
        v31_on_drums_nr_step(&g_v31, fl_vel);
    }
}

static V31_NOINLINE void run_arp_scheduler_sync(void) {
    if (RAM_ARP_GATE_ACTIVE == 0u) {
        arp_scheduler_tick();
    }
    drain_arp_and_nr_events();
}

static V31_NOINLINE void step_v31_clock(uint32_t now32) {
    const uint8_t t = g_v31.bar_tick;
    g_m.last_clk_tick = t;
    if ((t % V31_TICKS_PER_BEAT) == 0u) {
        uint32_t until32 = now32 + V31_BEAT_PULSE_TICKS;
        if (until32 == 0u) {
            until32 = 1u;
        }
        g_m.beat_led_until32 = until32;
    }
    v31_on_clock_tick(&g_v31);
}

static V31_NOINLINE void step_master_tick96(uint32_t now32) {
    const uint32_t t96 = g_m.next_tick96++;
    g_m.cur_tick96 = t96;
    RAM_ARP_PPQN_POS = t96;
    if ((t96 & 3u) == 0u) {
        step_v31_clock(now32); /* FIRST: transitions COUNT_IN->RECORDING (rec_ticks=0), emits Metronome & Loops */
    }
    run_arp_scheduler_sync();  /* SECOND: fires Arp/NR at exact same tick96 & records Beat 1 at start_tick=0 */
}

/* ---- Main-Loop Service Tick (called every iteration of main_loop_head) ---- */
void mod_v31_tick(void) {
    const uint32_t now32 = ad21_read_tick_20us_u32();

    /* 0. Service deferred Favorite-load sync from TMR3 ISR */
    if (g_isr.fav_loaded_pending != 0u) {
        g_isr.fav_loaded_pending = 0u;
        apply_fav_loaded_sync();
    }

    /* 1. Sync live voice, drum kit, 6 FX knobs, stock BPM, and shared ARP/NR swing into v31_core */
    sync_live_synth_meta();
    const uint16_t stock_bpm = RAM_LIVE_BPM_U16;
    if (stock_bpm != g_m.last_stock_bpm && stock_bpm >= V31_BPM_MIN && stock_bpm <= V31_BPM_MAX) {
        g_m.last_stock_bpm = stock_bpm;
        g_v31.bpm = stock_bpm;
    }
    const uint8_t stock_sw = RAM_LIVE_ARP_NR_CFG[5];
    g_v31.swing_offset = (stock_sw <= 25u) ? stock_sw : 0u;

    /* 2. Drain lock-free Pad FSR event queue from TMR3 ISR */
    drain_pad_queue(now32);

    /* 3. Check NOTE REPEAT + PAD N 3-tier hold (650 ms select, 2.0 s DELETE warn, 4.0 s delete, D-028) */
    if (g_v31.nr_held != 0u && g_v31.fav_held == 0u && g_v31.nr_pad_pressed_mask != 0u) {
        for (uint8_t p = 0u; p < V31_NUM_PADS; ++p) {
            const uint8_t bit = (uint8_t)(1u << p);
            if ((g_v31.nr_pad_pressed_mask & bit) != 0u) {
                const uint32_t held_t = (uint32_t)(now32 - g_m.nr_pad_down_tick[p]);
                uint8_t stage = 0u;
                if (held_t >= V31_DELETE_CONFIRM_TICKS) {
                    stage = 3u;
                } else if (held_t >= V31_DELETE_WARN_TICKS) {
                    stage = 2u;
                } else if (held_t >= V31_LONG_PRESS_TICKS) {
                    stage = 1u;
                }
                if (stage > g_v31.nr_pad_hold_stage[p]) {
                    v31_on_pad_hold_stage(&g_v31, p, stage);
                    sync_pad_leds(1u);
                    g_m.oled_dirty = 1u;
                }
            }
        }
    }

    /* 5b. Check INTERNAL SOUNDS long-press (>= 650 ms, no combo, fav_held == 0) -> State B (D-020) */
    if (g_v31.int_sounds_held != 0u && g_v31.fav_held == 0u && RAM_FAV_BTN_HELD == 0u &&
        g_v31.int_sounds_used == 0u && g_v31.int_sounds_long_fired == 0u &&
        (uint32_t)(now32 - g_m.int_sounds_down_tick) >= V31_LONG_PRESS_TICKS) {
        v31_on_internal_sounds_long_press(&g_v31);
        RAM_INT_SOUNDS_SUPPRESS = 1u;
        g_m.oled_dirty = 1u;
        sync_int_sounds_led(1u, beat_pulse_active(now32));
    }

    /* 6. Staggered SAM2635 loop channel resync after INTERNAL SOUNDS turns ON */
    if (g_m.sam_resync_mask != 0u &&
        (uint32_t)(now32 - g_m.last_resync_tick) >= V31_SAM_RESYNC_GAP_TICKS) {
        g_m.last_resync_tick = now32;
        for (uint8_t s = 0u; s < V31_NUM_LOOPS; ++s) {
            const uint8_t bit = (uint8_t)(1u << s);
            if ((g_m.sam_resync_mask & bit) != 0u) {
                g_m.sam_resync_mask &= (uint8_t)~bit;
                resync_one_loop_to_sam(s);
                break;
            }
        }
    }

    /* 7. Unified Exact-Rational 96-PPQN Master Clock & Synchronous Arp/NR Dispatch (D-025) */
    sync_arp_nr_div_swing(1u);
    if (RAM_LIVE_ARP_NR_CFG[7] != 0u && RAM_EXT_MIDI_CLK_ACTIVE != 0u) {
        const uint32_t cur_ext = RAM_MIDI_CLK_PPQN_CNT;
        if (g_m.ext_clk_locked == 0u || cur_ext != g_m.last_ext_ppqn) {
            const uint8_t was_locked = g_m.ext_clk_locked;
            const uint32_t prev_ext = g_m.last_ext_ppqn;
            g_m.ext_clk_locked = 1u;
            g_m.last_ext_ppqn = cur_ext;
            g_m.ext_sub_tick = 0u;
            g_m.ext_sub_last_tick32 = now32;
            if (was_locked == 0u || cur_ext < prev_ext) {
                RAM_ARP_PPQN_POS = cur_ext << 2u;
                if (was_locked != 0u) {
                    RAM_TAP_HELD_FLAG = 1u; /* 0xFA Start reset */
                }
                run_arp_scheduler_sync();
            } else {
                uint32_t diff = cur_ext - prev_ext;
                uint32_t ext_pos = prev_ext;
                if (diff > 8u) {
                    ext_pos = cur_ext - 8u;
                    diff = 8u;
                }
                while (diff > 0u) {
                    ext_pos++;
                    step_v31_clock(now32);
                    RAM_ARP_PPQN_POS = ext_pos << 2u;
                    run_arp_scheduler_sync();
                    diff--;
                }
            }
        } else {
            /* Interpolate +1, +2, +3 sub-ticks between 0xF8 pulses using RAM_ARP_TICK_PERIOD */
            const uint32_t sub_per = RAM_ARP_TICK_PERIOD;
            if (sub_per > 0u && g_m.ext_sub_tick < 3u &&
                (uint32_t)(now32 - g_m.ext_sub_last_tick32) >= sub_per) {
                g_m.ext_sub_last_tick32 = now32;
                g_m.ext_sub_tick++;
                RAM_ARP_PPQN_POS = (cur_ext << 2u) + (uint32_t)g_m.ext_sub_tick;
            }
            run_arp_scheduler_sync();
        }
        g_m.last_clk_tick32 = now32;
    } else {
        if (g_m.ext_clk_locked != 0u) {
            g_m.ext_clk_locked = 0u;
            RAM_ARP_PPQN_POS = g_m.cur_tick96;
            RAM_TAP_HELD_FLAG = 0u;
            RAM_ARP_NOTE_HELD_FLAG = 1u;
            g_m.clk96_acc = 0u;
            g_m.last_clk_tick32 = now32;
        }
        g_m.last_ext_ppqn = RAM_MIDI_CLK_PPQN_CNT;
        /* Pre-tick sync: resyncs key/pad press before next t96 edge & flushes Arp-stop Note Offs */
        if (g_m.next_tick96 > 0u) {
            RAM_ARP_PPQN_POS = g_m.cur_tick96;
            run_arp_scheduler_sync();
        }
        uint32_t dt = now32 - g_m.last_clk_tick32;
        g_m.last_clk_tick32 = now32;
        if (dt > 25000u) {
            dt = 25000u; /* Cap after long blocking flash/boot waits */
        }
        g_m.clk96_acc += dt * (uint32_t)g_v31.bpm;
        uint8_t steps = 0u;
        while (g_m.clk96_acc >= 31250u && steps < 32u) {
            g_m.clk96_acc -= 31250u;
            step_master_tick96(now32);
            steps++;
        }
        if (g_m.clk96_acc >= 31250u) {
            g_m.clk96_acc %= 31250u;
        }
    }

    /* 8. Beat-synced LED 5 & LED 11, Rapid NOTE REPEAT LED (~100 ms), Selected Pad LED (~200 ms) */
    const uint8_t beat_on = beat_pulse_active(now32);
    sync_int_sounds_led(0u, beat_on);
    sync_tap_tempo_led(beat_on);

    if ((uint32_t)(now32 - g_m.last_rapid_blink_tick) >= V31_RAPID_BLINK_TICKS) {
        g_m.last_rapid_blink_tick = now32;
        g_m.rapid_blink_phase ^= 1u;
    }
    sync_nr_led(0u);

    if ((uint32_t)(now32 - g_m.last_sel_blink_tick) >= V31_SEL_BLINK_TICKS) {
        g_m.last_sel_blink_tick = now32;
        g_m.sel_blink_phase ^= 1u;
    }
    sync_pad_leds(0u);

    /* 9. Toast expiry, Blink-Free Looper/Metro OLED refresh, & Idle Visual Metronome Animation */
    if (g_v31.toast_active != 0u && g_m.toast_until32 != 0u &&
        (int32_t)(g_m.toast_until32 - now32) <= 0) {
        v31_clear_toast(&g_v31);
        g_m.toast_until32 = 0u;
        g_m.oled_dirty = 1u;
    }

    const V31OledScreen scr = v31_get_oled_screen(&g_v31);
    if (oled_owns_screen_for(scr) != 0u) {
        g_m.idle_metro_drawn = 0u;
        g_m.idle_quant_drawn = 0u;
        const uint8_t has_page3_metro = (scr == V31_OLED_METRO_DETAIL ||
                                         scr == V31_OLED_LOOPER_OVERVIEW ||
                                         scr == V31_OLED_LOOPER_QUANT ||
                                         scr == V31_OLED_FULLSCREEN_BAR) ? 1u : 0u;
        if (has_page3_metro == 0u) {
            g_m.idle_metro_beat = 0xFFu;
        }
        const uint8_t phase_changed = ((scr == V31_OLED_FULLSCREEN_BAR ||
                                        scr == V31_OLED_LOOPER_OVERVIEW) &&
                                       g_v31.rec_phase != g_m.last_oled_rec_phase) ? 1u : 0u;
        const uint32_t metro_sig = ((uint32_t)g_v31.metro_user_enabled << 24u) |
                                   ((uint32_t)g_v31.metro_subdiv << 16u) |
                                   ((uint32_t)g_v31.metro_vol << 8u) |
                                   ((uint32_t)g_v31.bpm & 0xFFu);
        const uint8_t metro_changed = (scr == V31_OLED_METRO_DETAIL &&
                                       metro_sig != g_m.last_metro_sig) ? 1u : 0u;
        const uint8_t full_redraw = (g_m.oled_dirty != 0u ||
                                     g_m.last_oled_screen != (uint8_t)scr ||
                                     phase_changed != 0u ||
                                     metro_changed != 0u) ? 1u : 0u;
        uint8_t anim_dirty = 0u;
        if (has_page3_metro != 0u && full_redraw == 0u) {
            if (get_metro_visual_state((scr != V31_OLED_METRO_DETAIL) ? 1u : 0u) != g_m.idle_metro_beat) {
                anim_dirty = 1u;
            }
            if (scr == V31_OLED_FULLSCREEN_BAR && g_v31.rec_phase == V31_REC_RECORDING) {
                if (v31_free_memory_pct(&g_v31) != g_m.last_oled_mem_pct ||
                    (uint16_t)(1u + (g_v31.rec_ticks / V31_TICKS_PER_BAR)) != g_m.last_oled_big_num) {
                    anim_dirty = 1u;
                }
            }
        }
        if (full_redraw != 0u ||
            (scr == V31_OLED_LOOPER_SELECTED && g_v31.bar_tick != g_m.last_oled_bar_tick) ||
            scr == V31_OLED_LOOPER_DELETE_WARN ||
            anim_dirty != 0u) {
            render_v31_oled(scr, full_redraw, metro_sig, now32);
            g_m.last_oled_screen = (uint8_t)scr;
            g_m.last_oled_rec_phase = g_v31.rec_phase;
        }
    } else {
        if (g_m.last_oled_screen != (uint8_t)V31_OLED_STOCK) {
            reset_stock_oled_cache();
            restore_stock_oled();
        }
        update_idle_metro_anim();
    }
}

/* ---- K7: Lossless RLE + 4-bit sparse SAM2635 per-voice default FX table (395 B vs 768 B) ----
 * Each run: hdr = ((count - 1) << 4) | mask, Filter(CC74), Release(CC72),
 * followed by optional exception bytes for bits {0:Res!=0, 1:Rev!=0x0A, 2:Cho!=0, 3:Atk!=0}.
 * Decodes bit-identical 6-byte defaults for all 128 GM voices (0..127).
 */
static const uint8_t kSamDefaultFxRle[395] = {
    0x02u, 0x43u, 0x38u, 0x23u, 0x02u, 0x66u, 0x38u, 0x0Eu, 0x01u, 0x55u, 0x38u, 0x3Fu, 0x03u, 0x55u, 0x38u, 0x3Fu,
    0x23u, 0x00u, 0x65u, 0x41u, 0x07u, 0x32u, 0x41u, 0x1Cu, 0x0Fu, 0x1Eu, 0x00u, 0x39u, 0x39u, 0x06u, 0x47u, 0x1Eu,
    0x16u, 0x17u, 0x02u, 0x7Fu, 0x1Fu, 0x23u, 0x02u, 0x44u, 0x3Cu, 0x23u, 0x02u, 0x7Fu, 0x44u, 0x0Fu, 0x02u, 0x7Fu,
    0x41u, 0x1Au, 0x03u, 0x7Fu, 0x43u, 0x4Au, 0x1Au, 0x02u, 0x7Fu, 0x3Fu, 0x1Au, 0x02u, 0x7Fu, 0x43u, 0x1Au, 0x06u,
    0x7Fu, 0x3Au, 0x19u, 0x18u, 0x00u, 0x7Fu, 0x3Au, 0x00u, 0x7Fu, 0x3Fu, 0x00u, 0x7Fu, 0x3Eu, 0x10u, 0x7Fu, 0x00u,
    0x00u, 0x7Fu, 0x3Fu, 0x00u, 0x5Cu, 0x3Du, 0x00u, 0x5Cu, 0x00u, 0x00u, 0x30u, 0x41u, 0x60u, 0x43u, 0x41u, 0x20u,
    0x4Cu, 0x41u, 0x08u, 0x4Cu, 0x41u, 0x42u, 0x30u, 0x4Cu, 0x41u, 0x30u, 0x7Fu, 0x38u, 0x04u, 0x7Fu, 0x38u, 0x23u,
    0x04u, 0x7Fu, 0x41u, 0x14u, 0x02u, 0x7Fu, 0x38u, 0x1Eu, 0x02u, 0x4Cu, 0x37u, 0x1Au, 0x06u, 0x4Cu, 0x32u, 0x1Au,
    0x14u, 0x06u, 0x4Cu, 0x37u, 0x1Au, 0x19u, 0x0Eu, 0x4Cu, 0x37u, 0x1Eu, 0x1Eu, 0x42u, 0x0Fu, 0x4Cu, 0x50u, 0x2Eu,
    0x1Eu, 0x32u, 0x50u, 0x0Eu, 0x4Cu, 0x3Cu, 0x23u, 0x1Bu, 0x3Fu, 0x0Au, 0x4Cu, 0x3Cu, 0x1Au, 0x47u, 0x0Fu, 0x50u,
    0x4Bu, 0x5Au, 0x5Cu, 0x55u, 0x55u, 0x02u, 0x50u, 0x3Cu, 0x28u, 0x40u, 0x50u, 0x3Cu, 0x02u, 0x50u, 0x3Cu, 0x1Eu,
    0x0Cu, 0x32u, 0x41u, 0x14u, 0x44u, 0x0Au, 0x3Bu, 0x50u, 0x19u, 0x44u, 0x10u, 0x50u, 0x40u, 0x10u, 0x32u, 0x40u,
    0x70u, 0x50u, 0x40u, 0x08u, 0x50u, 0x40u, 0x45u, 0x08u, 0x50u, 0x40u, 0x40u, 0x08u, 0x50u, 0x40u, 0x3Fu, 0x08u,
    0x50u, 0x40u, 0x45u, 0x01u, 0x42u, 0x41u, 0x46u, 0x05u, 0x2Eu, 0x41u, 0x46u, 0x18u, 0x00u, 0x7Fu, 0x44u, 0x00u,
    0x42u, 0x3Cu, 0x04u, 0x4Cu, 0x55u, 0x0Cu, 0x00u, 0x4Cu, 0x55u, 0x08u, 0x50u, 0x41u, 0x41u, 0x0Cu, 0x4Cu, 0x50u,
    0x1Cu, 0x41u, 0x0Eu, 0x42u, 0x55u, 0x34u, 0x22u, 0x41u, 0x0Au, 0x60u, 0x47u, 0x32u, 0x36u, 0x0Au, 0x65u, 0x4Cu,
    0x34u, 0x48u, 0x0Au, 0x65u, 0x32u, 0x37u, 0x46u, 0x0Eu, 0x42u, 0x51u, 0x44u, 0x2Du, 0x42u, 0x0Fu, 0x65u, 0x50u,
    0x4Bu, 0x58u, 0x3Eu, 0x48u, 0x0Au, 0x21u, 0x4Eu, 0x6Cu, 0x4Bu, 0x0Eu, 0x2Du, 0x50u, 0x65u, 0x4Eu, 0x48u, 0x0Eu,
    0x2Eu, 0x46u, 0x4Du, 0x56u, 0x48u, 0x06u, 0x3Eu, 0x32u, 0x20u, 0x24u, 0x0Fu, 0x28u, 0x3Cu, 0x5Cu, 0x3Cu, 0x1Au,
    0x47u, 0x0Fu, 0x28u, 0x50u, 0x2Fu, 0x5Au, 0x1Au, 0x48u, 0x0Eu, 0x38u, 0x40u, 0x3Fu, 0x3Bu, 0x44u, 0x0Fu, 0x7Fu,
    0x52u, 0x36u, 0x40u, 0x24u, 0x3Fu, 0x0Eu, 0x40u, 0x40u, 0x25u, 0x16u, 0x3Bu, 0x0Eu, 0x61u, 0x40u, 0x61u, 0x18u,
    0x4Eu, 0x07u, 0x3Au, 0x35u, 0x50u, 0x19u, 0x14u, 0x00u, 0x3Au, 0x35u, 0x10u, 0x6Cu, 0x35u, 0x00u, 0x3Au, 0x46u,
    0x00u, 0x3Au, 0x35u, 0x10u, 0x48u, 0x35u, 0x00u, 0x48u, 0x40u, 0x00u, 0x48u, 0x28u, 0x04u, 0x48u, 0x35u, 0x0Cu,
    0x00u, 0x48u, 0x35u, 0x00u, 0x48u, 0x2Du, 0x00u, 0x48u, 0x40u, 0x00u, 0x48u, 0x35u, 0x0Cu, 0x48u, 0x48u, 0x42u,
    0x40u, 0x10u, 0x48u, 0x35u, 0x08u, 0x7Fu, 0x50u, 0x2Du, 0x40u, 0x48u, 0x35u,
};

void mod_v31_load_sam_default_fx(void) {
    const uint8_t voice = (uint8_t)(RAM_LIVE_VOICE & 0x7Fu);
    const uint8_t *p = kSamDefaultFxRle;
    uint8_t idx = 0u;
    for (;;) {
        const uint8_t hdr = *p++;
        const uint8_t cnt = (uint8_t)((hdr >> 4u) + 1u);
        const uint8_t flt = *p++;
        const uint8_t rel = *p++;
        const uint8_t res = ((hdr & 1u) != 0u) ? *p++ : 0x00u;
        const uint8_t rev = ((hdr & 2u) != 0u) ? *p++ : 0x0Au;
        const uint8_t cho = ((hdr & 4u) != 0u) ? *p++ : 0x00u;
        const uint8_t atk = ((hdr & 8u) != 0u) ? *p++ : 0x00u;
        idx = (uint8_t)(idx + cnt);
        if (voice < idx) {
            volatile uint16_t *knobs = (volatile uint16_t *)(0x20003C28u + 0x22u);
            knobs[0]  = flt;
            knobs[2]  = res;
            knobs[4]  = rev;
            knobs[6]  = cho;
            knobs[8]  = atk;
            knobs[10] = rel;
            return;
        }
    }
}

/* ---- K2: Compact Arp note-list builder (replaces 1,572 B stock keybed_dispatch_note_event) ----
 * Rebuilds RAM_ARP_NOTE_LIST_B (0x20001D18, 4-byte {note_i16, is_on_u8, vel_u8} pairs:
 * Note-On followed by Note-Off) and RAM_ARP_ACTIVE_NOTES (0x20003F9C) with 100% bit-exact
 * parity to stock v00.23 across all 6 modes (0=UP, 1=DOWN, 2=EXCL, 3=INCL, 4=ORDER, 5=RAND)
 * and octaves 1..4 (cfg[4] = 0..3).
 */
void keybed_dispatch_note_event(void) {
    enum { ARP_LIST_CAP = 404u }; /* 0x650 B = 404 x 4 B (0x20001D18..0x20002367 before RAM_OLED_STR_FMT_BUF) */
    volatile uint8_t *cfg = RAM_LIVE_ARP_NR_CFG;
    const uint32_t mode = cfg[3];
    uint32_t count = 0u;

    if (mode <= 5u) {
        uint32_t *const list = (uint32_t *)0x20001D18u; /* RAM_ARP_NOTE_LIST_B */
        const uint8_t *const keys = (const uint8_t *)0x20002380u; /* RAM_KEYBED_KEY_STATES */
        const uint32_t octs = cfg[4];
        uint32_t shift = RAM_KEYBED_SEMITONE_SHIFT;
        uint32_t oct_step = 12u;

        if (mode == 1u) {
            /* DOWN: start at highest octave (base + 12*octs), scan keys 31..0, step -12 */
            shift += octs * 12u;
            oct_step = (uint32_t)(uint16_t)(-12);
        }

        /* Pass 1: base octave notes from active keys (order byte at key_state + 0x1B) */
        for (uint32_t i = 0u; i < 32u; ++i) {
            const uint32_t k = (mode == 1u) ? (31u - i) : i;
            const uint8_t *ks = keys + (k << 5);
            const uint32_t ord = ks[0x1Bu];
            if (ord != 0u) {
                const uint32_t idx = (mode == 4u) ? ((ord - 1u) << 1) : count;
                if (idx + 2u <= ARP_LIST_CAP && count + 2u <= ARP_LIST_CAP) {
                    const uint32_t n = (shift + k) & 0xFFFFu;
                    list[idx]      = n | (1u << 16) | ((uint32_t)ks[0x18u] << 24);
                    list[idx + 1u] = n;
                    count += 2u;
                }
            }
        }

        /* Pass 2: replicate previous octave +/-12 semitones across oct = 1..octs */
        uint32_t extra = octs * (count >> 1);
        const uint32_t *src = list;
        uint32_t *dst = list + count;
        while (extra-- != 0u && count + 2u <= ARP_LIST_CAP) {
            const uint32_t ev_on  = *src++;
            const uint32_t ev_off = *src++;
            *dst++ = ((ev_on + oct_step) & 0xFFFFu) | (1u << 16) | (ev_on & 0xFF000000u);
            *dst++ = (ev_off + oct_step) & 0xFFFFu;
            count += 2u;
        }

        /* Pass 3: mirror descending tail for EXCL (mode 2) and INCL (mode 3) */
        if (mode == 2u || mode == 3u) {
            const uint32_t drop = (mode == 2u) ? 4u : 0u;
            if (count > drop) {
                uint32_t rev = (count - drop) >> 1;
                const uint32_t *rsrc = dst - ((mode == 2u) ? 4u : 2u);
                while (rev-- != 0u && count + 2u <= ARP_LIST_CAP) {
                    *dst++ = rsrc[0];
                    *dst++ = rsrc[1];
                    rsrc -= 2;
                    count += 2u;
                }
            }
        }
    }

    RAM_ARP_ACTIVE_NOTES = (uint16_t)count;
    if (cfg[0] == 1u) {
        cfg[1] = 1u;
    }
}
