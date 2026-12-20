#include "v31_core.h"

#ifdef __GNUC__
#define V31_NOINLINE __attribute__((noinline))
#else
#define V31_NOINLINE
#endif

/* ---- Constant Lookup Tables (.rodata only; ZERO mutable globals / ZERO .data) ---- */

/* Strictly descending 20 us Break->Make keybed thresholds [120, 64, 32, 0] (D-002) */
static const uint16_t kKeyCurves[V31_NUM_CURVES][4] = {
    { 4800u, 1000u,  400u,  140u }, /* 0: NORM (stock defaults) */
    { 7200u, 2200u,  950u,  350u }, /* 1: SOFT (easier high velocity) */
    { 3000u,  620u,  240u,   80u }, /* 2: HARD (stiffer dynamic range) */
    {12000u, 9000u, 5000u, 1800u }, /* 3: FLAT (compressed high/loud) */
};

/* Metronome subdivision intervals on 96-tick 4/4 bar at 24 PPQN (D-004) */
static const uint8_t kSubdivTicks[V31_NUM_SUBDIVS] = {
    24u, /* 1/4   */
    16u, /* 1/4T  */
    12u, /* 1/8   */
     8u, /* 1/8T  */
     6u, /* 1/16  */
     4u, /* 1/16T */
};

/* Shared ARP / Looper Quantize swing offsets for physical keys 19..23 (G4..B4): 50..64% */
static const uint8_t kSwingLut[5] = {
    0u, 5u, 9u, 11u, 14u
};

/* 6 per-channel SAM2635 snapshot FX CC numbers (D-013) */
static const uint8_t kFxCC[V31_NUM_FX] = {
    74u, /* V31_FX_FILTER  */
    71u, /* V31_FX_RESO    */
    91u, /* V31_FX_REVERB  */
    93u, /* V31_FX_CHORUS  */
    73u, /* V31_FX_ATTACK  */
    72u, /* V31_FX_RELEASE */
};

/* Default live FX values (neutral filter/reso/env, dry reverb/chorus) */
static const uint8_t kDefaultFx[V31_NUM_FX] = {
    64u, 64u, 0u, 0u, 64u, 64u
};

/* Neutral GS Rhythm Part FX defaults for Drum loops (matching live Ch 10, D-023) */
static const uint8_t kDrumNeutralFx[V31_NUM_FX] = {
    64u, 64u, 40u, 0u, 64u, 64u
};

/* 10 valid GS Drum Kit Program Change values (strictly kit_idx < 10) */
static const uint8_t kDrumKitPcLut[10] = {
    0u, 8u, 16u, 24u, 25u, 32u, 40u, 48u, 56u, 127u
};

/* Chord Pads Major diatonic triads (Bank A: root-pos, Bank B: smooth 1-octave voice-led) */
static const uint8_t kChordOffsets[V31_NUM_PADS][3] = {
    {  0u,  4u,  7u }, /* PAD 1: I     */
    {  2u,  5u,  9u }, /* PAD 2: ii    */
    {  4u,  7u, 11u }, /* PAD 3: iii   */
    {  5u,  9u, 12u }, /* PAD 4: IV    */
    {  7u, 11u, 14u }, /* PAD 5: V     */
    {  9u, 12u, 16u }, /* PAD 6: vi    */
    { 11u, 14u, 17u }, /* PAD 7: vii°  */
    { 12u, 16u, 19u }, /* PAD 8: I+8va */
};

/* ---- Freestanding Helpers (zero libc dependencies, compact Thumb-2) ---- */

static V31_NOINLINE void v31_zero_bytes(void *dst, uint32_t len) {
    volatile uint8_t *p = (volatile uint8_t *)dst;
    for (uint32_t i = 0u; i < len; ++i) {
        p[i] = 0u;
    }
}

static uint8_t v31_clamp_u7(int32_t v) {
    if (v < 0) {
        return 0u;
    }
    if (v > 127) {
        return 127u;
    }
    return (uint8_t)v;
}

static V31_NOINLINE uint8_t v31_nr_def_op(V31State *st, uint8_t slot, uint8_t op) {
    const uint64_t bit = (1ULL << slot);
    const uint8_t had = ((st->nr_deferred_mask & bit) != 0u) ? 1u : 0u;
    if (op == 1u) {
        st->nr_deferred_mask |= bit;
    } else if (op == 2u) {
        st->nr_deferred_mask &= ~bit;
    }
    return had;
}
static uint16_t v31_calc_dur(uint32_t elapsed, uint16_t start_tick) {
    uint32_t d = (elapsed > start_tick) ? (elapsed - start_tick) : 1u;
    if (d > 0xFFFEu) {
        d = 0xFFFEu;
    }
    return (uint16_t)d;
}

/* ---- I/O Callback Wrappers (noinline saves ~400 B of duplicated null checks) ---- */

#ifdef V31_DIRECT_IO
static V31_NOINLINE void v31_emit_midi3_raw(uint8_t status, uint8_t d1, uint8_t d2) {
    v31_hw_send_midi3(status, d1, d2, V31_DST_BOTH);
}

static V31_NOINLINE void v31_emit_midi2_raw(uint8_t status, uint8_t d1) {
    v31_hw_send_midi2(status, d1, V31_DST_BOTH);
}

static V31_NOINLINE void v31_emit_note_off_raw(uint8_t ch, uint8_t note) {
    v31_emit_midi3_raw((uint8_t)(0x80u | ch), note, 0u);
}

static V31_NOINLINE void v31_emit_note_on_raw(uint8_t ch, uint8_t note, uint8_t vel) {
    v31_emit_midi3_raw((uint8_t)(0x90u | ch), note, vel);
}

static V31_NOINLINE void v31_emit_cc_raw(uint8_t ch, uint8_t cc, uint8_t val) {
    v31_emit_midi3_raw((uint8_t)(0xB0u | ch), cc, val);
}

#define v31_emit_midi3(st, s, d1, d2)   v31_emit_midi3_raw((s), (d1), (d2))
#define v31_emit_midi2(st, s, d1)       v31_emit_midi2_raw((s), (d1))
#define v31_emit_note_off(st, ch, n)    v31_emit_note_off_raw((ch), (n))
#define v31_emit_note_on(st, ch, n, v)  v31_emit_note_on_raw((ch), (n), (v))
#define v31_emit_cc(st, ch, cc, v)      v31_emit_cc_raw((ch), (cc), (v))
#else
static V31_NOINLINE void v31_emit_midi3(const V31State *st, uint8_t status, uint8_t d1, uint8_t d2) {
    if (st->io.send_midi3 != 0) {
        st->io.send_midi3(st->io.user_ctx, status, d1, d2, V31_DST_BOTH);
    }
}

static V31_NOINLINE void v31_emit_midi2(const V31State *st, uint8_t status, uint8_t d1) {
    if (st->io.send_midi2 != 0) {
        st->io.send_midi2(st->io.user_ctx, status, d1, V31_DST_BOTH);
    }
}

static V31_NOINLINE void v31_emit_note_off(const V31State *st, uint8_t ch, uint8_t note) {
    v31_emit_midi3(st, (uint8_t)(0x80u | ch), note, 0u);
}

static V31_NOINLINE void v31_emit_note_on(const V31State *st, uint8_t ch, uint8_t note, uint8_t vel) {
    v31_emit_midi3(st, (uint8_t)(0x90u | ch), note, vel);
}

static V31_NOINLINE void v31_emit_cc(const V31State *st, uint8_t ch, uint8_t cc, uint8_t val) {
    v31_emit_midi3(st, (uint8_t)(0xB0u | ch), cc, val);
}
#endif

static void v31_set_toast(V31State *st, V31ToastType type) {
    st->toast_type = (uint8_t)type;
    st->toast_active = (type != V31_TOAST_NONE) ? 1u : 0u;
}

static void v31_clear_full_toast(V31State *st) {
    if (st->toast_active != 0u &&
        (st->toast_type == V31_TOAST_LOOPS_FULL || st->toast_type == V31_TOAST_MEM_FULL)) {
        v31_clear_toast(st);
    }
}

/* ---- Pure Table / Lookup Helpers ---- */

uint8_t v31_metro_subdiv_ticks(V31Subdiv subdiv) {
    const uint8_t idx = ((uint8_t)subdiv < V31_NUM_SUBDIVS) ? (uint8_t)subdiv : 0u;
    return kSubdivTicks[idx];
}

uint8_t v31_drum_kit_pc(uint8_t kit_idx) {
    if (kit_idx >= 10u) {
        kit_idx = 9u;
    }
    return kDrumKitPcLut[kit_idx];
}

uint8_t v31_fx_cc_number(V31FxIndex fx_idx) {
    const uint8_t idx = ((uint8_t)fx_idx < V31_NUM_FX) ? (uint8_t)fx_idx : 0u;
    return kFxCC[idx];
}

uint8_t v31_drum_neutral_fx(V31FxIndex fx_idx) {
    const uint8_t idx = ((uint8_t)fx_idx < V31_NUM_FX) ? (uint8_t)fx_idx : 0u;
    return kDrumNeutralFx[idx];
}

void v31_get_chord_notes(uint8_t bank, uint8_t pad_idx, uint8_t base_note, uint8_t out_notes[3]) {
    const uint8_t p = (pad_idx < V31_NUM_PADS) ? pad_idx : 0u;
    const uint8_t *offs = kChordOffsets[p];
    const uint8_t wrap = (bank != 0u && p < 7u) ? 1u : 0u;
    const uint8_t rot = (wrap == 0u) ? 0u : ((p >= 5u) ? 1u : ((p >= 3u) ? 2u : 0u));
    for (uint8_t i = 0u; i < 3u; ++i) {
        uint8_t idx = (uint8_t)(i + rot);
        if (idx >= 3u) {
            idx = (uint8_t)(idx - 3u);
        }
        uint8_t o = offs[idx];
        if (wrap != 0u && o >= 12u) {
            o = (uint8_t)(o - 12u);
        }
        uint16_t n = (uint16_t)base_note + (uint16_t)o;
        out_notes[i] = (n <= 127u) ? (uint8_t)n : 127u;
    }
}

/* ---- Velocity Curves (D-002) ---- */

#ifndef __arm__
static uint8_t v31_stock_pad_lut_eval(uint32_t x) {
    /* Byte-for-byte match to stock ro_pad_vel_lut (0x0801ACA4..0x0801AD23) */
    if (x == 0u) {
        return 0u;
    }
    if (x <= 84u) {
        return (uint8_t)((x + 1u) >> 1u);
    }
    if (x <= 95u) {
        return (uint8_t)(42u + ((x - 84u) << 1u));
    }
    return (uint8_t)(65u + ((x - 96u) << 1u));
}
#endif

void v31_get_key_curve_thresh(V31VelCurve curve, uint16_t out_thresh[4]) {
    const uint8_t c = (uint8_t)curve & 3u;
    for (uint8_t i = 0u; i < 4u; ++i) {
        out_thresh[i] = kKeyCurves[c][i];
    }
}

void v31_build_pad_curve_lut(V31VelCurve curve, const uint8_t *stock_pad_lut, uint8_t out_lut[128]) {
    const uint8_t c = (uint8_t)curve & 3u;
    out_lut[0] = 0u;
    for (uint32_t x = 1u; x < 128u; ++x) {
        uint32_t v;
        if (c == V31_CURVE_NORM) {
#ifndef __arm__
            v = (stock_pad_lut != 0) ? stock_pad_lut[x] : v31_stock_pad_lut_eval(x);
#else
            v = stock_pad_lut[x];
#endif
        } else if (c == V31_CURVE_SOFT) {
            const uint32_t d = 127u - x;
            v = 127u - (d * d) / 127u;
        } else if (c == V31_CURVE_HARD) {
            v = (x * x * x) / (127u * 127u);
        } else {
            /* V31_CURVE_FLAT: loud tightly compressed curve (117..127), monotonic & >= SOFT */
            v = 116u + (x * 11u + 126u) / 127u;
        }
        if (v < 1u) {
            v = 1u;
        } else if (v > 127u) {
            v = 127u;
        }
        out_lut[x] = (uint8_t)v;
    }
}

void v31_set_key_curve(V31State *st, V31VelCurve curve) {
    const uint8_t c = (uint8_t)curve & 3u;
    st->key_curve = c;
    v31_get_key_curve_thresh((V31VelCurve)c, st->key_curve_thresh);
#ifdef V31_DIRECT_IO
    v31_hw_on_key_curve_changed(st->key_curve_thresh);
#else
    if (st->io.on_key_curve_changed != 0) {
        st->io.on_key_curve_changed(st->io.user_ctx, st->key_curve_thresh);
    }
#endif
}

void v31_set_pad_curve(V31State *st, V31VelCurve curve) {
    const uint8_t c = (uint8_t)curve & 3u;
    st->pad_curve = c;
    v31_build_pad_curve_lut((V31VelCurve)c, st->stock_pad_lut, st->pad_vel_lut);
#ifdef V31_DIRECT_IO
    v31_hw_on_pad_curve_changed(st->pad_vel_lut);
#else
    if (st->io.on_pad_curve_changed != 0) {
        st->io.on_pad_curve_changed(st->io.user_ctx, st->pad_vel_lut);
    }
#endif
}

/* ---- Metronome Internal & Public Logic (D-004, D-010, D-014, D-015) ---- */

static V31_NOINLINE void v31_metro_flush_note(V31State *st) {
    if (st->metro_active_note != 0xFFu) {
        v31_emit_note_off(st, V31_CH_METRONOME, st->metro_active_note);
        st->metro_active_note = 0xFFu;
        st->metro_gate_rem = 0u;
    }
}

static V31_NOINLINE void v31_metro_ensure_init(V31State *st) {
    if (!st->metro_init_sent) {
        v31_emit_midi2(st, (uint8_t)(0xC0u | V31_CH_METRONOME), V31_METRO_PROGRAM);
        v31_emit_cc(st, V31_CH_METRONOME, 7u, st->metro_vol);
        st->metro_init_sent = 1u;
    }
}

static void v31_metro_restore_vol_if_zero(V31State *st) {
    if (st->metro_vol == 0u) {
        st->metro_vol = (st->metro_last_nonzero_vol > 0u) ? st->metro_last_nonzero_vol : V31_METRO_DEFAULT_VOL;
        if (st->metro_init_sent) {
            v31_emit_cc(st, V31_CH_METRONOME, 7u, st->metro_vol);
        }
    }
}

static V31_NOINLINE void v31_set_internal_sounds_cb(V31State *st, uint8_t on) {
    const uint8_t want = on ? 1u : 0u;
    if (st->internal_sounds_on != want) {
        st->internal_sounds_on = want;
#ifdef V31_DIRECT_IO
        v31_hw_on_internal_sounds_changed(want);
#else
        if (st->io.on_internal_sounds_changed != 0) {
            st->io.on_internal_sounds_changed(st->io.user_ctx, want);
        }
#endif
    }
}

static V31_NOINLINE void v31_enter_state_b(V31State *st) {
    /* Turn Internal Sounds ON first so SAM2635 receives subsequent PC 115 / CC 7 (D-020) */
    v31_set_internal_sounds_cb(st, 1u);
    st->metro_user_enabled = 1u;
    v31_metro_restore_vol_if_zero(st);
    v31_metro_ensure_init(st);
}

void v31_metro_toggle(V31State *st) {
    if (st->metro_user_enabled != 0u) {
        st->metro_user_enabled = 0u;
        if (st->metro_temp_unmuted == 0u) {
            v31_metro_flush_note(st);
        }
    } else {
        v31_enter_state_b(st);
    }
#ifndef __arm__
    if (st->int_sounds_held == 0u) {
        v31_set_toast(st, V31_TOAST_METRO);
    }
#endif
}

void v31_metro_set_subdiv(V31State *st, V31Subdiv subdiv) {
    if ((uint8_t)subdiv < V31_NUM_SUBDIVS) {
        st->metro_subdiv = (uint8_t)subdiv;
#ifndef __arm__
        if (st->int_sounds_held == 0u) {
            v31_set_toast(st, V31_TOAST_METRO);
        }
#endif
    }
}

void v31_metro_set_volume(V31State *st, uint8_t vol) {
    const uint8_t v = (vol > 127u) ? 127u : vol;
    const uint8_t prev = st->metro_vol;
    st->metro_vol = v;
    if (v == 0u) {
        st->metro_user_enabled = 0u;
        if (st->metro_temp_unmuted == 0u) {
            v31_metro_flush_note(st);
        }
        v31_emit_cc(st, V31_CH_METRONOME, 7u, 0u);
    } else {
        if (st->int_sounds_held == 0u) {
            st->metro_last_nonzero_vol = v;
        }
        if (prev == 0u) {
            /* 0 -> >0 enters State B (Internal Sounds ON + Metronome ON, D-020) */
            v31_set_internal_sounds_cb(st, 1u);
            st->metro_user_enabled = 1u;
        }
        if (!st->metro_init_sent) {
            v31_metro_ensure_init(st);
        } else {
            v31_emit_cc(st, V31_CH_METRONOME, 7u, v);
        }
    }
#ifndef __arm__
    if (st->int_sounds_held == 0u) {
        v31_set_toast(st, V31_TOAST_METRO);
    }
#endif
}

void v31_on_internal_sounds_long_press(V31State *st) {
    if (st->int_sounds_held == 0u || st->fav_held != 0u ||
        st->int_sounds_used != 0u || st->int_sounds_long_fired != 0u) {
        return;
    }
    st->int_sounds_long_fired = 1u;
    st->int_sounds_used = 1u;
    v31_enter_state_b(st);
}

uint8_t v31_on_internal_sounds_button(V31State *st, uint8_t pressed) {
    if (pressed != 0u) {
        st->int_sounds_held = 1u;
        st->int_sounds_used = (st->fav_held != 0u) ? 1u : 0u;
        st->int_sounds_long_fired = 0u;
        return 0u;
    }
    const uint8_t was_used = (st->int_sounds_used != 0u || st->int_sounds_long_fired != 0u) ? 1u : 0u;
    if (was_used != 0u && st->metro_vol > 0u) {
        st->metro_last_nonzero_vol = st->metro_vol;
    }
    st->int_sounds_held = 0u;
    st->int_sounds_used = 0u;
    st->int_sounds_long_fired = 0u;
#ifndef __arm__
    if (st->toast_type == V31_TOAST_METRO) {
        v31_clear_toast(st);
    }
#endif
    if (st->fav_held != 0u || was_used != 0u) {
        return was_used;
    }
    /* Clean short press (< 650 ms, no combo, fav_held == 0, D-020):
     *   A (OFF/OFF) -> C (ON/OFF)
     *   B (ON/ON)   -> C (ON/OFF)
     *   C (ON/OFF)  -> A (OFF/OFF)
     */
    if (st->internal_sounds_on == 0u) {
        st->metro_user_enabled = 0u;
        v31_set_internal_sounds_cb(st, 1u);
    } else {
        const uint8_t was_metro = st->metro_user_enabled;
        st->metro_user_enabled = 0u;
        if (st->metro_temp_unmuted == 0u) {
            v31_metro_flush_note(st);
        }
        if (was_metro == 0u) {
            v31_set_internal_sounds_cb(st, 0u);
        }
    }
    return 0u;
}

void v31_metro_adjust_volume(V31State *st, int16_t delta) {
    v31_metro_set_volume(st, v31_clamp_u7((int32_t)st->metro_vol + (int32_t)delta));
}

static V31_NOINLINE void v31_metro_tick(V31State *st, uint8_t bar_tick) {
    /* Always service active Woodblock gate Note Off so DAWs/SAM never see hung clicks */
    if (st->metro_active_note != 0xFFu) {
        if (st->metro_gate_rem > 0u) {
            st->metro_gate_rem--;
        }
        if (st->metro_gate_rem == 0u) {
            v31_metro_flush_note(st);
        }
    }

    if (!v31_metro_is_audible(st) || (bar_tick % kSubdivTicks[st->metro_subdiv]) != 0u) {
        return;
    }

    v31_metro_flush_note(st);
    v31_metro_ensure_init(st);

    uint8_t note = V31_METRO_NOTE_SUBDIV;
    uint8_t vel  = V31_METRO_VEL_SUBDIV;
    if (bar_tick == 0u) {
        note = V31_METRO_NOTE_DOWNBEAT;
        vel  = V31_METRO_VEL_DOWNBEAT;
    } else if ((bar_tick % V31_TICKS_PER_BEAT) == 0u) {
        note = V31_METRO_NOTE_BEAT;
        vel  = V31_METRO_VEL_BEAT;
    }

    v31_emit_note_on(st, V31_CH_METRONOME, note, vel);
    st->metro_active_note = note;
    st->metro_gate_rem = V31_METRO_GATE_TICKS;
}

/* ---- Looper Internal & Public Logic (D-005..D-015) ---- */

static V31_NOINLINE void v31_loop_flush_notes(V31State *st, uint8_t slot) {
    V31LoopSlot *lp = &st->loops[slot];
    const uint8_t ch = (uint8_t)(V31_CH_LOOP_BASE + slot);
    for (uint8_t v = 0u; v < V31_LOOP_MAX_POLY; ++v) {
        if (lp->active[v].rem_ticks != 0u) {
            v31_emit_note_off(st, ch, lp->active[v].note);
            lp->active[v].rem_ticks = 0u;
            lp->active[v].note = 0u;
        }
    }
}

void v31_loop_apply_channel_setup_targets(V31State *st, uint8_t slot, uint8_t targets) {
    if (slot >= V31_NUM_LOOPS || !st->loops[slot].occupied) {
        return;
    }
    const V31LoopSlot *lp = &st->loops[slot];
    const uint8_t ch = (uint8_t)(V31_CH_LOOP_BASE + slot);
    const uint8_t is_drum = (lp->kind == V31_KIND_DRUMS) ? 1u : 0u;
    const uint8_t pc = is_drum ? v31_drum_kit_pc(lp->program) : (lp->program & 0x7Fu);
    const uint8_t eff_vol = v31_loop_effective_volume(st, slot);

    /* GS part mode goes to SAM2635 USART1 only (NEVER 0xF5!) */
#ifdef V31_DIRECT_IO
    if ((targets & V31_DST_SAM) != 0u) {
        v31_hw_send_sam_gs_part_mode(ch, is_drum);
    }
    v31_hw_send_midi2((uint8_t)(0xC0u | ch), pc, targets);
    const uint8_t cc_st = (uint8_t)(0xB0u | ch);
    for (uint8_t f = 0u; f < V31_NUM_FX; ++f) {
        v31_hw_send_midi3(cc_st, kFxCC[f], lp->fx[f], targets);
    }
    v31_hw_send_midi3(cc_st, 7u, eff_vol, targets);
#else
    if ((targets & V31_DST_SAM) != 0u && st->io.send_sam_gs_part_mode != 0) {
        st->io.send_sam_gs_part_mode(st->io.user_ctx, ch, is_drum);
    }
    if (st->io.send_midi2 != 0) {
        st->io.send_midi2(st->io.user_ctx, (uint8_t)(0xC0u | ch), pc, targets);
    }
    if (st->io.send_midi3 != 0) {
        const uint8_t cc_st = (uint8_t)(0xB0u | ch);
        for (uint8_t f = 0u; f < V31_NUM_FX; ++f) {
            st->io.send_midi3(st->io.user_ctx, cc_st, kFxCC[f], lp->fx[f], targets);
        }
        st->io.send_midi3(st->io.user_ctx, cc_st, 7u, eff_vol, targets);
    }
#endif
}

void v31_loop_apply_channel_setup(V31State *st, uint8_t slot) {
    v31_loop_apply_channel_setup_targets(st, slot, V31_DST_BOTH);
}

static V31_NOINLINE void v31_enter_count_in(V31State *st) {
    st->rec_phase = V31_REC_COUNT_IN;
    st->rec_ticks = 0u;
    if (st->metro_user_enabled == 0u) {
        st->metro_temp_unmuted = 1u;
        v31_metro_restore_vol_if_zero(st);
        v31_metro_ensure_init(st);
    }
}

static V31_NOINLINE void v31_record_note_on(V31State *st, V31LoopKind engine, uint8_t note, uint8_t vel);

static V31_NOINLINE void v31_enter_recording(V31State *st) {
    st->rec_phase = V31_REC_RECORDING;
    st->rec_ticks = 0u;
    st->rec_start_idx = st->pool_used;
    st->rec_count = 0u;
    st->rec_kind = V31_KIND_NONE;
    /* Snapshot live voice, drum kit, and 6 per-channel FX (Keys + Drums) at recording start (D-013, D-027) */
    st->rec_program_melodic = st->live_melodic_program & 0x7Fu;
    st->rec_program_drum = (st->live_drum_kit < 10u) ? st->live_drum_kit : 9u;
    for (uint8_t f = 0u; f < V31_NUM_FX; ++f) {
        st->rec_fx_snap[f] = st->live_fx[f] & 0x7Fu;
        st->rec_drum_fx_snap[f] = st->drums_fx[f] & 0x7Fu;
    }

    /* D-031: Align any live pre-start held keys / Chord Pads / drum pads to start_tick = 0 */
    for (uint8_t s = 0u; s < V31_HELD_SLOTS && st->rec_phase == V31_REC_RECORDING; ++s) {
        const V31HeldSlot *hs = &st->held[s];
        if (hs->ch == 0xFFu || hs->count == 0u) {
            continue;
        }
        if (v31_nr_def_op(st, s, 0u) != 0u) {
            continue;
        }
        /* Skip DRUMS-mode PADS A/B chord-root audition keys */
        if (s < V31_NUM_KEYS && st->focus_mode == V31_FOCUS_DRUMS && hs->ch == V31_CH_LIVE_KEYS) {
            continue;
        }
        /* Skip NR-managed drums when Drums NR is active (v31_on_drums_nr_step fires Beat 1 at tick 0) */
        if (hs->ch == V31_CH_LIVE_DRUMS && st->drums_nr_enabled != 0u) {
            continue;
        }
        /* Skip Arp-managed melodic keys when Keys Arp is active (arp_scheduler_tick fires Beat 1 at tick 0) */
        if (hs->ch == V31_CH_LIVE_KEYS && st->focus_mode == V31_FOCUS_KEYS && st->arp_enabled != 0u) {
            continue;
        }
        const V31LoopKind eng = (hs->ch == V31_CH_LIVE_DRUMS) ? V31_KIND_DRUMS : V31_KIND_MELODIC;
        if (st->rec_kind != V31_KIND_NONE && st->rec_kind != (uint8_t)eng) {
            continue;
        }
        for (uint8_t i = 0u; i < hs->count && st->rec_phase == V31_REC_RECORDING; ++i) {
            const uint8_t n = hs->notes[i] & 0x7Fu;
            uint8_t dup = 0u;
            for (uint16_t j = 0u; j < st->rec_count; ++j) {
                if (st->pool[st->rec_start_idx + j].note == n) {
                    dup = 1u;
                    break;
                }
            }
            if (dup == 0u) {
                v31_record_note_on(st, eng, n, hs->vel);
            }
        }
    }
}

uint8_t v31_free_memory_pct(const V31State *st) {
    if (st->pool_used >= V31_MAX_NOTES) {
        return 0u;
    }
    const uint32_t pct = ((uint32_t)(V31_MAX_NOTES - st->pool_used) * 100u) / V31_MAX_NOTES;
    return (pct == 0u) ? 1u : (uint8_t)pct;
}

uint8_t v31_is_phrase_synced(const V31State *st, uint16_t *out_max_len, uint16_t *out_ref_tick) {
    uint16_t max_len = 0u;
    uint16_t ref_tick = 0u;
    for (uint8_t s = 0u; s < V31_NUM_LOOPS; ++s) {
        const V31LoopSlot *lp = &st->loops[s];
        if (lp->occupied != 0u && lp->muted == 0u && lp->length_ticks >= V31_TICKS_PER_BAR) {
            if (lp->length_ticks > max_len) {
                max_len = lp->length_ticks;
                ref_tick = lp->play_tick;
            }
        }
    }
    if (max_len <= V31_TICKS_PER_BAR) {
        return 0u;
    }
    for (uint8_t s = 0u; s < V31_NUM_LOOPS; ++s) {
        const V31LoopSlot *lp = &st->loops[s];
        if (lp->occupied != 0u && lp->muted == 0u && lp->length_ticks >= V31_TICKS_PER_BAR) {
            if ((max_len % lp->length_ticks) != 0u ||
                lp->play_tick != (uint16_t)(ref_tick % lp->length_ticks)) {
                return 0u;
            }
        }
    }
    if (out_max_len != 0) {
        *out_max_len = max_len;
    }
    if (out_ref_tick != 0) {
        *out_ref_tick = ref_tick;
    }
    return 1u;
}

uint8_t v31_can_enter_count_in_now(const V31State *st) {
    uint16_t max_len = 0u;
    uint16_t ref_tick = 0u;
    if (v31_is_phrase_synced(st, &max_len, &ref_tick) == 0u) {
        return 1u;
    }
    return (ref_tick == (uint16_t)(max_len - V31_TICKS_PER_BAR)) ? 1u : 0u;
}

uint8_t v31_arm_slot(V31State *st, uint8_t slot) {
    if (st->rec_phase != V31_REC_IDLE || slot >= V31_NUM_LOOPS ||
        st->loops[slot].occupied != 0u) {
        return 0u;
    }
    if (st->pool_used >= V31_MAX_NOTES) {
        st->nr_quant_view = 0u;
        v31_set_toast(st, V31_TOAST_MEM_FULL);
        return 0u;
    }
    st->rec_slot = slot;
    st->rec_kind = V31_KIND_NONE;
    st->rec_count = 0u;
    st->selected_loop = -1;
    st->delete_warn_loop = -1;
    st->nr_quant_view = 0u;
    v31_clear_full_toast(st);
    if (st->bar_tick == 0u && v31_can_enter_count_in_now(st) != 0u) {
        v31_enter_count_in(st);
    } else {
        st->rec_phase = V31_REC_ARMED_WAIT_BAR;
        st->rec_ticks = 0u;
    }
    return 1u;
}

uint8_t v31_arm_first_empty(V31State *st) {
    if (st->rec_phase != V31_REC_IDLE) {
        return 0u;
    }
    if (st->pool_used >= V31_MAX_NOTES) {
        st->nr_quant_view = 0u;
        v31_set_toast(st, V31_TOAST_MEM_FULL);
        return 0u;
    }
    for (uint8_t s = 0u; s < V31_NUM_LOOPS; ++s) {
        if (st->loops[s].occupied == 0u) {
            return v31_arm_slot(st, s);
        }
    }
    st->nr_quant_view = 0u;
    v31_set_toast(st, V31_TOAST_LOOPS_FULL);
    return 0u; /* All 8 slots occupied -> full-screen alert */
}

void v31_cancel_recording(V31State *st) {
    if (st->rec_phase == V31_REC_IDLE) {
        return;
    }
    if (st->rec_phase == V31_REC_RECORDING) {
        st->pool_used = st->rec_start_idx;
    }
    if (st->metro_temp_unmuted != 0u) {
        st->metro_temp_unmuted = 0u;
        if (st->metro_user_enabled == 0u) {
            v31_metro_flush_note(st);
        }
    }
    st->rec_phase = V31_REC_IDLE;
    st->rec_kind = V31_KIND_NONE;
    st->rec_count = 0u;
    st->rec_ticks = 0u;
    if (st->toast_type == V31_TOAST_RETAKE) {
        v31_clear_toast(st);
    }
}

static V31_NOINLINE void v31_close_pitch_open(V31State *st, uint8_t note) {
    V31NoteEvent *ev = &st->pool[st->rec_start_idx];
    for (uint16_t i = 0u; i < st->rec_count; ++i, ++ev) {
        if (ev->dur_ticks == V31_DUR_OPEN && ev->note == note) {
            ev->dur_ticks = v31_calc_dur(st->rec_ticks, ev->start_tick);
        }
    }
}

static V31_NOINLINE uint16_t v31_quantize_events(V31NoteEvent *arr, uint16_t kept,
                                                 uint32_t length_ticks, uint8_t qmode,
                                                 uint8_t strength, uint8_t swing_offset) {
    const uint32_t step = (uint32_t)kSubdivTicks[(uint8_t)(qmode - 1u)];
    const uint32_t pair = step << 1u;
    const uint32_t sw = (swing_offset <= 25u) ? (uint32_t)swing_offset : 0u;
    uint32_t odd_off = (pair * (50u + sw) + 50u) / 100u;
    if (odd_off < 1u) {
        odd_off = 1u;
    } else if (odd_off >= pair) {
        odd_off = pair - 1u;
    }
    uint16_t out_n = 0u;
    for (uint16_t i = 0u; i < kept; ++i) {
        const uint32_t t_raw = (uint32_t)arr[i].start_tick;
        const uint32_t base = (t_raw / pair) * pair;
        const uint32_t rem = t_raw - base;
        uint32_t g;
        if (rem <= odd_off) {
            const uint32_t d0 = rem;
            const uint32_t d1 = odd_off - rem;
            g = (d0 < d1) ? base : (base + odd_off);
        } else {
            const uint32_t d1 = rem - odd_off;
            const uint32_t d2 = pair - rem;
            g = (d1 < d2) ? (base + odd_off) : (base + pair);
        }
        const int32_t d = (int32_t)g - (int32_t)t_raw;
        uint32_t t_new;
        if (strength >= 3u) {
            t_new = g;
        } else if (strength == 2u) {
            t_new = (uint32_t)((int32_t)t_raw + (d * 3) / 4);
        } else {
            t_new = (uint32_t)((int32_t)t_raw + (d / 2));
        }
        if (t_new >= length_ticks) {
            t_new -= length_ticks;
        }
        arr[i].start_tick = (uint16_t)t_new;
        uint16_t dup = out_n;
        for (uint16_t j = 0u; j < out_n; ++j) {
            if (arr[j].start_tick == arr[i].start_tick && arr[j].note == arr[i].note) {
                dup = j;
                break;
            }
        }
        if (dup < out_n) {
            if (arr[i].vel > arr[dup].vel) {
                arr[dup].vel = arr[i].vel;
            }
            if (arr[i].dur_ticks > arr[dup].dur_ticks) {
                arr[dup].dur_ticks = arr[i].dur_ticks;
            }
        } else {
            if (out_n != i) {
                arr[out_n] = arr[i];
            }
            out_n++;
        }
    }
    return out_n;
}

static V31_NOINLINE void v31_trim_same_pitch_overlaps(V31NoteEvent *arr, uint16_t count,
                                                      uint32_t length_ticks) {
    for (uint16_t i = 0u; i < count; ++i) {
        const uint32_t a_start = arr[i].start_tick;
        const uint8_t note = arr[i].note;
        uint32_t min_gap = length_ticks;
        for (uint16_t j = 0u; j < count; ++j) {
            if (j == i || arr[j].note != note) {
                continue;
            }
            const uint32_t b_start = arr[j].start_tick;
            if (b_start == a_start) {
                continue;
            }
            const uint32_t d = (b_start > a_start)
                ? (b_start - a_start)
                : (length_ticks - a_start + b_start);
            if (d < min_gap) {
                min_gap = d;
            }
        }
        if (arr[i].dur_ticks >= min_gap) {
            arr[i].dur_ticks = (min_gap > 1u) ? (uint16_t)(min_gap - 1u) : 1u;
        }
    }
}

void v31_stop_recording(V31State *st) {
    if (st->rec_phase != V31_REC_RECORDING) {
        v31_cancel_recording(st);
        return;
    }

    const uint32_t elapsed = st->rec_ticks;
    const uint16_t base = st->rec_start_idx;
    const uint16_t cnt = st->rec_count;

    /* Bar-1 < 0.5 bar OR zero notes captured -> discard & leave slot empty (D-011) */
    if (elapsed < V31_HALF_BAR_TICKS || cnt == 0u || st->rec_kind == V31_KIND_NONE) {
        v31_cancel_recording(st);
        return;
    }

    const uint32_t full_bars = elapsed / V31_TICKS_PER_BAR;
    const uint8_t is_trim = ((elapsed % V31_TICKS_PER_BAR) < V31_HALF_BAR_TICKS) ? 1u : 0u;
    uint32_t length_ticks = (is_trim ? full_bars : (full_bars + 1u)) * V31_TICKS_PER_BAR;
    if (length_ticks > V31_MAX_LOOP_TICKS) {
        length_ticks = V31_MAX_LOOP_TICKS;
    }

    /* Single pass: close held notes in-place (zero alloc, D-015) + apply D-011 start bounds
     * (#1: clamp dur_ticks only to length_ticks BEFORE quantization wraps near-end notes to Beat 1) */
    uint16_t kept = 0u;
    V31NoteEvent *src = &st->pool[base];
    V31NoteEvent *dst = src;
    for (uint16_t i = 0u; i < cnt; ++i, ++src) {
        uint16_t dur = (src->dur_ticks == V31_DUR_OPEN) ? v31_calc_dur(elapsed, src->start_tick) : src->dur_ticks;
        if ((uint32_t)src->start_tick < length_ticks) {
            if (dur > length_ticks) {
                dur = (uint16_t)length_ticks;
            }
            if (dur == 0u) {
                dur = 1u;
            }
            *dst = *src;
            dst->dur_ticks = dur;
            dst++;
            kept++;
        }
    }
    st->pool_used = (uint16_t)(base + kept);
    if (kept == 0u) {
        v31_cancel_recording(st);
        return;
    }

    /* Soft/full swung quantization (50%/75%/100%) + in-place (start_tick, note) collision dedup */
    if (st->quantize_mode != 0u && st->quantize_mode <= V31_NUM_SUBDIVS &&
        st->quantize_strength != 0u) {
        kept = v31_quantize_events(&st->pool[base], kept, length_ticks,
                                   st->quantize_mode, st->quantize_strength, st->swing_offset);
        st->pool_used = (uint16_t)(base + kept);
    }

    /* Clean legato same-pitch overlap auto-trim (ALWAYS runs on every committed loop, #5) */
    v31_trim_same_pitch_overlaps(&st->pool[base], kept, length_ticks);

    /* Commit slot */
    const uint8_t slot = st->rec_slot;
    V31LoopSlot *lp = &st->loops[slot];
    v31_zero_bytes(lp, (uint32_t)sizeof(*lp));
    lp->start_idx = base;
    lp->count = kept;
    lp->length_ticks = (uint16_t)length_ticks;
    lp->play_tick = (uint16_t)((elapsed + 1u) % length_ticks);
    lp->occupied = 1u;
    lp->kind = st->rec_kind;
    lp->program = (st->rec_kind == V31_KIND_DRUMS) ? st->rec_program_drum : st->rec_program_melodic;
    lp->volume = V31_LOOP_DEFAULT_VOL;
    for (uint8_t f = 0u; f < V31_NUM_FX; ++f) {
        lp->fx[f] = (st->rec_kind == V31_KIND_DRUMS) ? st->rec_drum_fx_snap[f] : st->rec_fx_snap[f];
    }

    st->rec_phase = V31_REC_IDLE;
    st->rec_kind = V31_KIND_NONE;
    st->rec_count = 0u;
    st->rec_ticks = 0u;
    st->metro_temp_unmuted = 0u;

    /* Apply GS part mode, voice/kit PC, 6 FX snapshot CCs, and CC 7 to Ch 2..9 */
    v31_loop_apply_channel_setup(st, slot);
}

static V31_NOINLINE void v31_record_note_on(V31State *st, V31LoopKind engine, uint8_t note, uint8_t vel) {
    if (st->rec_phase != V31_REC_RECORDING) {
        return;
    }
    if (st->rec_kind == V31_KIND_NONE) {
        st->rec_kind = (uint8_t)engine;
    } else if (st->rec_kind != (uint8_t)engine) {
        return;
    }

    v31_close_pitch_open(st, note);

    if (st->pool_used >= V31_MAX_NOTES) {
        v31_stop_recording(st);
        return;
    }

    V31NoteEvent *dst = &st->pool[st->pool_used];
    dst->start_tick = (uint16_t)st->rec_ticks;
    dst->dur_ticks  = V31_DUR_OPEN;
    dst->note       = note & 0x7Fu;
    dst->vel        = (vel == 0u) ? 1u : (vel & 0x7Fu);

    st->rec_count++;
    st->pool_used++;

    /* 0% memory-full safeguard (D-015): auto-finalize immediately when pool hits 0% free */
    if (st->pool_used >= V31_MAX_NOTES) {
        v31_stop_recording(st);
    }
}

static void v31_record_note_off(V31State *st, V31LoopKind engine, uint8_t note) {
    if (st->rec_phase == V31_REC_RECORDING && st->rec_kind == (uint8_t)engine) {
        v31_close_pitch_open(st, note);
    }
}

void v31_delete_loop(V31State *st, uint8_t slot) {
    if (slot >= V31_NUM_LOOPS || st->loops[slot].occupied == 0u) {
        return;
    }
    v31_loop_flush_notes(st, slot);

    V31LoopSlot *del = &st->loops[slot];
    const uint16_t del_start = del->start_idx;
    const uint16_t del_count = del->count;
    if (del_count > 0u) {
        V31NoteEvent *dst = &st->pool[del_start];
        const V31NoteEvent *src = dst + del_count;
        const uint16_t move_n = (uint16_t)(st->pool_used - (uint16_t)(del_start + del_count));
        for (uint16_t i = 0u; i < move_n; ++i) {
            dst[i] = src[i];
        }
        st->pool_used = (uint16_t)(st->pool_used - del_count);
        for (uint8_t j = 0u; j < V31_NUM_LOOPS; ++j) {
            V31LoopSlot *oj = &st->loops[j];
            if (j != slot && oj->occupied != 0u && oj->start_idx > del_start) {
                oj->start_idx = (uint16_t)(oj->start_idx - del_count);
            }
        }
        if (st->rec_phase == V31_REC_RECORDING && st->rec_start_idx > del_start) {
            st->rec_start_idx = (uint16_t)(st->rec_start_idx - del_count);
        }
    }

    v31_zero_bytes(del, (uint32_t)sizeof(*del));
    if (st->selected_loop == (int8_t)slot) {
        st->selected_loop = -1;
    }
    if (st->delete_warn_loop == (int8_t)slot) {
        st->delete_warn_loop = -1;
    }
}

void v31_loop_set_muted(V31State *st, uint8_t slot, uint8_t muted) {
    if (slot >= V31_NUM_LOOPS || st->loops[slot].occupied == 0u) {
        return;
    }
    const uint8_t m = muted ? 1u : 0u;
    if (st->loops[slot].muted == m) {
        return;
    }
    st->loops[slot].muted = m;
    if (m != 0u) {
        v31_loop_flush_notes(st, slot);
    }
}

uint8_t v31_loop_effective_volume(const V31State *st, uint8_t slot) {
    if (slot >= V31_NUM_LOOPS) {
        return 0u;
    }
    const uint32_t eff = ((uint32_t)st->loops[slot].volume * (uint32_t)st->looper_master_vol + 50u) / 100u;
    return (eff > 127u) ? 127u : (uint8_t)eff;
}

void v31_loop_set_volume(V31State *st, uint8_t slot, uint8_t vol) {
    if (slot >= V31_NUM_LOOPS || st->loops[slot].occupied == 0u) {
        return;
    }
    const uint8_t v = (vol > 127u) ? 127u : vol;
    st->loops[slot].volume = v;
    v31_emit_cc(st, (uint8_t)(V31_CH_LOOP_BASE + slot), 7u, v31_loop_effective_volume(st, slot));
}

void v31_loop_adjust_volume(V31State *st, uint8_t slot, int16_t delta) {
    if (slot < V31_NUM_LOOPS && st->loops[slot].occupied != 0u) {
        if (delta != 0) {
            v31_loop_set_muted(st, slot, 0u);
        }
        v31_loop_set_volume(st, slot, v31_clamp_u7((int32_t)st->loops[slot].volume + (int32_t)delta));
    }
}

void v31_looper_set_master_volume(V31State *st, uint8_t vol) {
    st->looper_master_vol = (vol > 127u) ? 127u : vol;
    for (uint8_t s = 0u; s < V31_NUM_LOOPS; ++s) {
        if (st->loops[s].occupied != 0u) {
            v31_emit_cc(st, (uint8_t)(V31_CH_LOOP_BASE + s), 7u,
                        v31_loop_effective_volume(st, s));
        }
    }
}

void v31_looper_adjust_master_volume(V31State *st, int16_t delta) {
    v31_looper_set_master_volume(st, v31_clamp_u7((int32_t)st->looper_master_vol + (int32_t)delta));
}

static V31_NOINLINE void v31_loop_tick_slot(V31State *st, uint8_t slot) {
    V31LoopSlot *lp = &st->loops[slot];
    if (lp->occupied == 0u || lp->length_ticks == 0u) {
        return;
    }

    const uint8_t ch = (uint8_t)(V31_CH_LOOP_BASE + slot);
    const uint16_t pt = lp->play_tick;

    /* 1. Service due Note Offs first (including sustained notes wrapping across bar/loop) */
    V31ActiveNote *act = lp->active;
    for (uint8_t v = 0u; v < V31_LOOP_MAX_POLY; ++v) {
        if (act[v].rem_ticks != 0u && --act[v].rem_ticks == 0u) {
            v31_emit_note_off(st, ch, act[v].note);
        }
    }

    /* 2. Emit Note Ons at current play_tick when unmuted */
    if (lp->muted == 0u) {
        const V31NoteEvent *ev = &st->pool[lp->start_idx];
        for (uint16_t i = 0u; i < lp->count; ++i, ++ev) {
            if (ev->start_tick != pt) {
                continue;
            }
            uint8_t pick = 0u;
            uint16_t min_rem = 0xFFFFu;
            for (uint8_t v = 0u; v < V31_LOOP_MAX_POLY; ++v) {
                const uint16_t rem = act[v].rem_ticks;
                if (rem != 0u && act[v].note == ev->note) {
                    pick = v;
                    break;
                }
                if (rem < min_rem) {
                    min_rem = rem;
                    pick = v;
                }
            }
            if (act[pick].rem_ticks != 0u) {
                v31_emit_note_off(st, ch, act[pick].note);
            }
            v31_emit_note_on(st, ch, ev->note, ev->vel);
            act[pick].note = ev->note;
            act[pick].rem_ticks = (ev->dur_ticks > 0u) ? ev->dur_ticks : 1u;
        }
    }

    /* 3. Advance per-loop play_tick strictly on BPM clock (independent of global bar length, D-009) */
    lp->play_tick = (uint16_t)((pt + 1u) % lp->length_ticks);
}

/* ---- Master 24 PPQN Clock Tick ---- */

void v31_set_bpm(V31State *st, uint16_t bpm) {
    if (bpm < V31_BPM_MIN) {
        bpm = V31_BPM_MIN;
    } else if (bpm > V31_BPM_MAX) {
        bpm = V31_BPM_MAX;
    }
    st->bpm = bpm;
    v31_set_toast(st, V31_TOAST_BPM);
}

void v31_adjust_bpm(V31State *st, int16_t delta) {
    int32_t next = (int32_t)st->bpm + (int32_t)delta;
    if (next < (int32_t)V31_BPM_MIN) {
        next = (int32_t)V31_BPM_MIN;
    } else if (next > (int32_t)V31_BPM_MAX) {
        next = (int32_t)V31_BPM_MAX;
    }
    v31_set_bpm(st, (uint16_t)next);
}

void v31_on_clock_tick(V31State *st) {
    const uint8_t t = st->bar_tick;
    uint8_t just_entered_rec = 0u;

    /* 1. Downbeat transitions for 3-phase arm -> count-in -> recording (D-010, F7) */
    if (t == 0u) {
        if (st->rec_phase == V31_REC_ARMED_WAIT_BAR) {
            if (v31_can_enter_count_in_now(st) != 0u) {
                v31_enter_count_in(st);
            }
        } else if (st->rec_phase == V31_REC_COUNT_IN && st->rec_ticks >= V31_TICKS_PER_BAR) {
            v31_enter_recording(st);
            just_entered_rec = 1u;
        }
    }

    /* 2. Advance recording elapsed tick BEFORE playback/metronome on ticks after 'start' */
    if (st->rec_phase == V31_REC_RECORDING && !just_entered_rec) {
        st->rec_ticks++;
        if (st->rec_ticks >= V31_MAX_LOOP_TICKS) {
            const uint8_t rec_s = st->rec_slot;
            v31_stop_recording(st);
            if (st->loops[rec_s].occupied != 0u) {
                st->loops[rec_s].play_tick = 0u;
            }
        }
    }

    /* 3. Metronome click (fires 'start' downbeat click FIRST, then auto-mutes temp unmute!) */
    v31_metro_tick(st, t);
    if (just_entered_rec && st->metro_temp_unmuted != 0u) {
        st->metro_temp_unmuted = 0u;
    }

    /* 4. Advance all occupied loops (each using its own length_ticks) */
    for (uint8_t s = 0u; s < V31_NUM_LOOPS; ++s) {
        if (st->loops[s].occupied != 0u) {
            v31_loop_tick_slot(st, s);
        }
    }

    /* 5. Advance count-in counter & master 96-tick 4/4 bar framing clock */
    if (st->rec_phase == V31_REC_COUNT_IN) {
        st->rec_ticks++;
    }
    st->bar_tick = (uint8_t)((t + 1u) % V31_TICKS_PER_BAR);
}

/* ---- Unified Live Held-Note Tracking & Focus/Octave/Chord Logic (D-016..D-019) ---- */

static uint8_t v31_is_note_held_elsewhere(V31State *st, uint8_t ch, uint8_t note, uint8_t skip_slot) {
    for (uint8_t s = 0u; s < V31_HELD_SLOTS; ++s) {
        if (s == skip_slot || st->held[s].ch != ch || v31_nr_def_op(st, s, 0u) != 0u) {
            continue;
        }
        for (uint8_t j = 0u; j < st->held[s].count; ++j) {
            if (st->held[s].notes[j] == note) {
                return 1u;
            }
        }
    }
    return 0u;
}

static V31_NOINLINE void v31_release_held(V31State *st, uint8_t slot, uint8_t forward_rec) {
    V31HeldSlot *hs = &st->held[slot];
    if (v31_nr_def_op(st, slot, 2u) != 0u) {
        hs->ch = 0xFFu;
        hs->count = 0u;
        return;
    }
    const uint8_t ch = hs->ch;
    const uint8_t cnt = hs->count;
    if (ch != 0xFFu && cnt != 0u) {
        const V31LoopKind eng = (ch == V31_CH_LIVE_DRUMS) ? V31_KIND_DRUMS : V31_KIND_MELODIC;
        for (uint8_t i = 0u; i < cnt; ++i) {
            const uint8_t n = hs->notes[i];
            if (!v31_is_note_held_elsewhere(st, ch, n, slot)) {
                v31_emit_note_off(st, ch, n);
                if (forward_rec) {
                    v31_record_note_off(st, eng, n);
                }
            }
        }
    }
    hs->ch = 0xFFu;
    hs->count = 0u;
}

static V31_NOINLINE void v31_latch_deferred_drum(V31State *st, uint8_t slot, uint8_t note, uint8_t vel) {
    v31_release_held(st, slot, 1u);
    V31HeldSlot *hs = &st->held[slot];
    hs->ch = V31_CH_LIVE_DRUMS;
    hs->count = 1u;
    hs->vel = vel;
    hs->notes[0] = note;
    v31_nr_def_op(st, slot, 1u);
}

static V31_NOINLINE void v31_play_held_notes(V31State *st, uint8_t slot, uint8_t ch,
                                             const uint8_t *notes, uint8_t count,
                                             uint8_t vel, uint8_t record) {
    v31_release_held(st, slot, record);
    V31HeldSlot *hs = &st->held[slot];
    const V31LoopKind eng = (ch == V31_CH_LIVE_DRUMS) ? V31_KIND_DRUMS : V31_KIND_MELODIC;
    hs->ch = ch;
    hs->count = count;
    hs->vel = vel;
    for (uint8_t i = 0u; i < count; ++i) {
        hs->notes[i] = notes[i];
        v31_emit_note_on(st, ch, notes[i], vel);
        if (record) {
            v31_record_note_on(st, eng, notes[i], vel);
        }
    }
}

void v31_flush_all_live_held(V31State *st) {
    for (uint8_t s = 0u; s < V31_HELD_SLOTS; ++s) {
        v31_release_held(st, s, 1u);
    }
    st->nr_deferred_mask = 0u;
}

uint8_t v31_set_focus_mode(V31State *st, V31FocusMode focus) {
    /* Disallowed/ignored throughout active RECORDING (D-019) */
    if (st->rec_phase == V31_REC_RECORDING) {
        return 0u;
    }
    const uint8_t target = (focus == V31_FOCUS_DRUMS) ? (uint8_t)V31_FOCUS_DRUMS : (uint8_t)V31_FOCUS_KEYS;
    if (st->focus_mode == target) {
        return 1u;
    }

    /* Clean focus transition: flush all held single/chord notes on outgoing channels (D-016) */
    v31_flush_all_live_held(st);
    st->pab_held = 0u;
    st->pab_used = 0u;

    if (target == V31_FOCUS_DRUMS) {
        st->keys_octave = st->active_octave;
        st->active_octave = 0;
    } else {
        st->active_octave = st->keys_octave;
    }
    st->focus_mode = target;
#ifdef V31_DIRECT_IO
    v31_hw_on_keys_octave_changed(st->active_octave);
#else
    if (st->io.on_keys_octave_changed != 0) {
        st->io.on_keys_octave_changed(st->io.user_ctx, st->active_octave);
    }
#endif
    return 1u;
}

void v31_shift_octave(V31State *st, int8_t delta) {
    int16_t next = (int16_t)st->active_octave + (int16_t)delta;
    const int16_t lo = (st->focus_mode == V31_FOCUS_DRUMS) ? V31_DRUMS_OCT_MIN : V31_KEYS_OCT_MIN;
    const int16_t hi = (st->focus_mode == V31_FOCUS_DRUMS) ? V31_DRUMS_OCT_MAX : V31_KEYS_OCT_MAX;
    if (next < lo) {
        next = lo;
    } else if (next > hi) {
        next = hi;
    }
    st->active_octave = (int8_t)next;
    if (st->focus_mode == V31_FOCUS_KEYS) {
        st->keys_octave = st->active_octave;
    }
#ifdef V31_DIRECT_IO
    v31_hw_on_keys_octave_changed(st->active_octave);
#else
    if (st->io.on_keys_octave_changed != 0) {
        st->io.on_keys_octave_changed(st->io.user_ctx, st->active_octave);
    }
#endif
}

void v31_reset_octave(V31State *st) {
    st->active_octave = 0;
    if (st->focus_mode == V31_FOCUS_KEYS) {
        st->keys_octave = 0;
    }
#ifdef V31_DIRECT_IO
    v31_hw_on_keys_octave_changed(0);
#else
    if (st->io.on_keys_octave_changed != 0) {
        st->io.on_keys_octave_changed(st->io.user_ctx, 0);
    }
#endif
}

V31ActionResult v31_on_arp_note_on(V31State *st, uint8_t note, uint8_t vel) {
    if (st->focus_mode != V31_FOCUS_KEYS || v31_is_engine_blocked(st, V31_KIND_MELODIC)) {
        return V31_ACT_BLOCKED;
    }
    const uint8_t n = note & 0x7Fu;
    const uint8_t v = (vel == 0u) ? 1u : (vel & 0x7Fu);
    v31_emit_note_on(st, V31_CH_LIVE_KEYS, n, v);
    v31_record_note_on(st, V31_KIND_MELODIC, n, v);
    return V31_ACT_PLAYED;
}

void v31_on_arp_note_off(V31State *st, uint8_t note) {
    const uint8_t n = note & 0x7Fu;
    v31_emit_note_off(st, V31_CH_LIVE_KEYS, n);
    v31_record_note_off(st, V31_KIND_MELODIC, n);
}

void v31_on_drums_nr_step(V31State *st, uint8_t vel) {
    if (st->drums_nr_enabled == 0u || v31_is_engine_blocked(st, V31_KIND_DRUMS)) {
        return;
    }
    /* DRUMS mode: repeat held drum keys [0..24]; KEYS mode: repeat held drum pads [25..32].
     * Chord Pads (Ch 1) are NEVER touched (D-019, D-024). */
    const uint8_t start = (st->focus_mode == V31_FOCUS_DRUMS) ? 0u : V31_NUM_KEYS;
    const uint8_t end   = (st->focus_mode == V31_FOCUS_DRUMS) ? V31_NUM_KEYS : V31_HELD_SLOTS;
    for (uint8_t s = start; s < end; ++s) {
        if (st->held[s].ch == V31_CH_LIVE_DRUMS && st->held[s].count == 1u) {
            const uint8_t n = st->held[s].notes[0];
            const uint8_t v = (vel != 0u) ? (uint8_t)(vel & 0x7Fu)
                                          : (st->held[s].vel ? st->held[s].vel : 1u);
            if (v31_nr_def_op(st, s, 2u) == 0u) {
                v31_emit_note_off(st, V31_CH_LIVE_DRUMS, n);
                v31_record_note_off(st, V31_KIND_DRUMS, n);
            }
            v31_emit_note_on(st, V31_CH_LIVE_DRUMS, n, v);
            v31_record_note_on(st, V31_KIND_DRUMS, n, v);
        }
    }
}

/* ---- Physical Input & Button Handlers ---- */

V31ActionResult v31_on_key_event(V31State *st, uint8_t key_idx, uint8_t pressed, uint8_t vel) {
    if (key_idx >= V31_NUM_KEYS) {
        return V31_ACT_IGNORED;
    }

    /* Design note: Unintended simultaneous modifier chords (e.g., holding NOTE REPEAT +
     * INTERNAL SOUNDS or NOTE REPEAT + FAVORITES together) are intentionally undefined /
     * low-priority — do not complicate logic or docs with extra cross-modifier guards.
     *
     * Priority 1: INTERNAL SOUNDS + [C3..F3] metronome subdivision (not during SAVE TO FAV, D-017) */
    if (st->int_sounds_held != 0u && st->fav_held == 0u && key_idx < V31_NUM_SUBDIVS) {
        if (pressed != 0u) {
            st->int_sounds_used = 1u;
            v31_metro_set_subdiv(st, (V31Subdiv)key_idx);
        } else {
            v31_release_held(st, key_idx, 1u);
        }
        return V31_ACT_SECONDARY;
    }

    /* Priority 1b: NOTE REPEAT + [C3..F3] quantize division/strength OR [G4..B4] shared swing (IDLE, !FAV) */
    if (st->nr_held != 0u && st->rec_phase == V31_REC_IDLE && st->fav_held == 0u &&
        (key_idx < V31_NUM_SUBDIVS || (key_idx >= 19u && key_idx <= 23u))) {
        if (pressed != 0u) {
            if (key_idx < V31_NUM_SUBDIVS) {
                const uint8_t target = (uint8_t)(key_idx + 1u);
                if (st->quantize_mode != target) {
                    st->quantize_mode = target;
                    st->quantize_strength = 1u; /* 50% Pocket */
                } else if (st->quantize_strength < 3u) {
                    st->quantize_strength++;    /* 50% -> 75% -> 100% */
                } else {
                    st->quantize_mode = 0u;
                    st->quantize_strength = 0u; /* OFF */
                }
            } else {
                st->swing_offset = kSwingLut[key_idx - 19u];
            }
            st->selected_loop = -1;
            st->delete_warn_loop = -1;
            st->nr_quant_view = 1u;
            v31_clear_full_toast(st);
        } else {
            v31_release_held(st, key_idx, 1u);
        }
        return V31_ACT_LOOPER;
    }

    if (pressed == 0u) {
        const uint8_t is_audition = (st->focus_mode == V31_FOCUS_DRUMS && st->held[key_idx].ch == V31_CH_LIVE_KEYS) ? 1u : 0u;
        v31_release_held(st, key_idx, (uint8_t)(!is_audition));
        return V31_ACT_PLAYED;
    }

    const uint8_t v = (vel == 0u) ? 1u : (vel & 0x7Fu);

    /* Priority 2: DRUMS mode + PADS A/B held -> root selection & PAD 1 triad audition on Ch 1 (D-018) */
    if (st->focus_mode == V31_FOCUS_DRUMS && st->pab_held != 0u) {
        st->pab_used = 1u;
        st->chord_base_note = (uint8_t)(V31_KEYS_BASE_NOTE + key_idx);
        if (v31_is_engine_blocked(st, V31_KIND_MELODIC)) {
            return V31_ACT_BLOCKED;
        }
        uint8_t notes[3];
        v31_get_chord_notes(st->chord_bank, 0u, st->chord_base_note, notes);
        v31_play_held_notes(st, key_idx, V31_CH_LIVE_KEYS, notes, 3u, v, 0u);
        return V31_ACT_SECONDARY;
    }

    /* Priority 3: Standard live key routing (KEYS -> Ch 1, DRUMS -> Ch 10) */
    const uint8_t is_drums = (st->focus_mode == V31_FOCUS_DRUMS) ? 1u : 0u;
    const V31LoopKind eng = is_drums ? V31_KIND_DRUMS : V31_KIND_MELODIC;
    const uint8_t ch = is_drums ? V31_CH_LIVE_DRUMS : V31_CH_LIVE_KEYS;
    const int16_t note = (int16_t)((is_drums ? V31_DRUMS_BASE_NOTE : V31_KEYS_BASE_NOTE) +
                                   (int16_t)key_idx + (int16_t)st->active_octave * 12);

    if (note < 0 || note > 127) {
        return V31_ACT_IGNORED;
    }
    if (v31_is_engine_blocked(st, eng)) {
        return V31_ACT_BLOCKED;
    }
    const uint8_t n8 = (uint8_t)note;
    if (v31_is_drums_nr_for_keys(st)) {
        v31_latch_deferred_drum(st, key_idx, n8, v);
        return V31_ACT_PLAYED;
    }
    v31_play_held_notes(st, key_idx, ch, &n8, 1u, v, 1u);
    return V31_ACT_PLAYED;
}

static V31_NOINLINE void v31_clear_one_nr_pad(V31State *st, uint8_t pad_idx) {
    const uint8_t inv = (uint8_t)~(1u << pad_idx);
    st->nr_pad_pressed_mask &= inv;
    st->nr_pad_long_fired_mask &= inv;
    st->nr_pad_consumed_mask &= inv;
    st->nr_pad_hold_stage[pad_idx] = 0u;
    if (st->delete_warn_loop == (int8_t)pad_idx) {
        st->delete_warn_loop = -1;
    }
}

V31ActionResult v31_on_pad_event(V31State *st, uint8_t pad_idx, uint8_t pressed, uint8_t vel) {
    if (pad_idx >= V31_NUM_PADS) {
        return V31_ACT_IGNORED;
    }
    const uint8_t mask = (uint8_t)(1u << pad_idx);
    const uint8_t slot = (uint8_t)(V31_NUM_KEYS + pad_idx);

    /* Priority 0: FAVORITES held -> yield pads to stock Favorites / SAVE TO FAV; flush release only */
    if (st->fav_held != 0u) {
        if (pressed == 0u) {
            v31_clear_one_nr_pad(st, pad_idx);
            v31_release_held(st, slot, 1u);
        }
        return V31_ACT_IGNORED;
    }

    /* Instant Pad Override: clear sticky quantize view and any LOOPS_FULL/MEM_FULL alert on pad press */
    if (pressed != 0u) {
        st->nr_quant_view = 0u;
        v31_clear_full_toast(st);
    }

    /* Priority 1: FULL LEVEL + PAD 1..8 velocity curve selection (D-002) */
    if (st->fl_held != 0u && st->nr_held == 0u) {
        if (pressed != 0u) {
            st->fl_shift_suppress = 1u;
            if (pad_idx < 4u) {
                v31_set_key_curve(st, (V31VelCurve)pad_idx);
                v31_set_toast(st, V31_TOAST_KEY_CURVE);
            } else {
                v31_set_pad_curve(st, (V31VelCurve)(pad_idx - 4u));
                v31_set_toast(st, V31_TOAST_PAD_CURVE);
            }
        } else {
            v31_release_held(st, slot, 1u);
        }
        return V31_ACT_SECONDARY;
    }

    /* Priority 2: NOTE REPEAT held Looper pad overlay (D-008, D-012, D-028) */
    if (st->nr_held != 0u) {
        V31LoopSlot *lp = &st->loops[pad_idx];
        if (pressed != 0u) {
            st->nr_pad_consumed_mask |= mask;
            if (lp->occupied == 0u) {
                st->delete_warn_loop = -1;
                v31_arm_slot(st, pad_idx);
            } else {
                st->nr_pad_pressed_mask |= mask;
                st->nr_pad_long_fired_mask &= (uint8_t)~mask;
                st->nr_pad_hold_stage[pad_idx] = 0u;
            }
            return V31_ACT_LOOPER;
        }
        if ((st->nr_pad_pressed_mask & mask) != 0u) {
            const uint8_t stage = st->nr_pad_hold_stage[pad_idx];
            v31_clear_one_nr_pad(st, pad_idx);
            if (stage == 0u && lp->occupied != 0u) {
                /* Short tap (< 650 ms): toggle mute/unmute AND select (D-028) */
                st->selected_loop = (int8_t)pad_idx;
                v31_loop_set_muted(st, pad_idx, (uint8_t)!lp->muted);
            }
            return V31_ACT_LOOPER;
        }
        if ((st->nr_pad_consumed_mask & mask) != 0u) {
            st->nr_pad_consumed_mask &= (uint8_t)~mask;
            return V31_ACT_LOOPER;
        }
        v31_release_held(st, slot, 1u);
        return V31_ACT_PLAYED;
    }

    /* Priority 3: Standard Pad Release / Press */
    if (pressed == 0u) {
        v31_clear_one_nr_pad(st, pad_idx);
        v31_release_held(st, slot, 1u);
        return V31_ACT_PLAYED;
    }

    const uint8_t v = (vel == 0u) ? 1u : (vel & 0x7Fu);

    if (st->focus_mode == V31_FOCUS_KEYS) {
        if (v31_is_engine_blocked(st, V31_KIND_DRUMS)) {
            return V31_ACT_BLOCKED;
        }
        const uint8_t note = v31_resolve_drum_pad_note(st, pad_idx);
        if (v31_is_drums_nr_for_pads(st)) {
            v31_latch_deferred_drum(st, slot, note, v);
        } else {
            v31_play_held_notes(st, slot, V31_CH_LIVE_DRUMS, &note, 1u, v, 1u);
        }
        return V31_ACT_PLAYED;
    }

    /* DRUMS mode: PAD 1..8 -> Chord Pads (diatonic triads on Ch 1, D-017/D-018) */
    if (v31_is_engine_blocked(st, V31_KIND_MELODIC)) {
        return V31_ACT_BLOCKED;
    }
    uint8_t notes[3];
    v31_get_chord_notes(st->chord_bank, pad_idx, st->chord_base_note, notes);
    v31_play_held_notes(st, slot, V31_CH_LIVE_KEYS, notes, 3u, v, 1u);
    return V31_ACT_PLAYED;
}

V31ActionResult v31_on_pad_hold_stage(V31State *st, uint8_t pad_idx, uint8_t stage) {
    if (pad_idx >= V31_NUM_PADS || st->nr_held == 0u || st->fav_held != 0u ||
        st->loops[pad_idx].occupied == 0u || stage == 0u || stage <= st->nr_pad_hold_stage[pad_idx]) {
        return V31_ACT_IGNORED;
    }
    st->nr_pad_hold_stage[pad_idx] = stage;
    st->nr_pad_long_fired_mask |= (uint8_t)(1u << pad_idx);
    st->nr_quant_view = 0u;
    if (stage == 1u) {
        /* Tier 1 (650 ms): select loop WITHOUT muting/unmuting (D-028) */
        st->selected_loop = (int8_t)pad_idx;
    } else if (stage == 2u) {
        /* Tier 2 (2.0 s): show DELETE confirmation warning on OLED (D-028) */
        st->selected_loop = (int8_t)pad_idx;
        st->delete_warn_loop = (int8_t)pad_idx;
    } else {
        /* Tier 3 (4.0 s): confirm delete & reclaim pool memory (D-028) */
        st->delete_warn_loop = -1;
        v31_delete_loop(st, pad_idx);
    }
    return V31_ACT_LOOPER;
}

V31ActionResult v31_on_pad_long_press(V31State *st, uint8_t pad_idx) {
    return v31_on_pad_hold_stage(st, pad_idx, 1u);
}

uint8_t v31_on_full_level_button(V31State *st, uint8_t pressed) {
    if (pressed != 0u) {
        st->fl_held = 1u;
        if (st->nr_held != 0u && st->fav_held == 0u) {
            /* Symmetric NOTE REPEAT + FULL LEVEL Quick Record (D-028) */
            st->fl_shift_suppress = 1u;
            st->nr_consumed = 1u;
            if (st->rec_phase == V31_REC_IDLE) {
                v31_arm_first_empty(st);
            }
        } else {
            st->fl_shift_suppress = 0u;
        }
        return 0u;
    }
    const uint8_t sup = st->fl_shift_suppress;
    st->fl_held = 0u;
    st->fl_shift_suppress = 0u;
    return sup;
}

static V31_NOINLINE void v31_clear_nr_pad_hold_state(V31State *st) {
    st->delete_warn_loop = -1;
    st->nr_pad_pressed_mask = 0u;
    st->nr_pad_long_fired_mask = 0u;
    st->nr_pad_consumed_mask = 0u;
    for (uint8_t p = 0u; p < V31_NUM_PADS; ++p) {
        st->nr_pad_hold_stage[p] = 0u;
    }
}

void v31_on_favorites_button(V31State *st, uint8_t pressed) {
    st->fav_held = pressed ? 1u : 0u;
    if (pressed != 0u) {
        st->nr_quant_view = 0u;
        if (st->int_sounds_held != 0u) {
            st->int_sounds_used = 1u;
        }
        v31_clear_nr_pad_hold_state(st);
    }
}

V31ActionResult v31_on_note_repeat_button(V31State *st, uint8_t pressed) {
    /* Note: Do not complicate logic or docs for arbitrary simultaneous modifier chords
     * (e.g., NOTE REPEAT + INTERNAL SOUNDS / FAVORITES beyond the explicit combos below). */
    if (pressed != 0u) {
        if (st->int_sounds_held != 0u && st->fav_held == 0u) {
            st->int_sounds_used = 1u;
            v31_metro_toggle(st);
            return V31_ACT_METRONOME;
        }
        if (st->fl_held != 0u && st->rec_phase == V31_REC_IDLE) {
            st->fl_shift_suppress = 1u;
            v31_arm_first_empty(st);
            return V31_ACT_LOOPER;
        }
        if (st->rec_phase == V31_REC_ARMED_WAIT_BAR || st->rec_phase == V31_REC_COUNT_IN) {
            if (st->fl_held != 0u) {
                st->fl_shift_suppress = 1u;
            }
            v31_cancel_recording(st);
            return V31_ACT_LOOPER;
        }
        if (st->rec_phase == V31_REC_RECORDING) {
            if (st->fl_held != 0u) {
                st->fl_shift_suppress = 1u;
                const uint8_t slot = st->rec_slot;
                v31_cancel_recording(st);
                v31_arm_slot(st, slot);
                v31_set_toast(st, V31_TOAST_RETAKE);
                return V31_ACT_LOOPER;
            }
            v31_stop_recording(st);
            return V31_ACT_LOOPER;
        }
        st->nr_held = 1u;
        st->nr_consumed = 0u;
        v31_clear_full_toast(st);
        v31_clear_nr_pad_hold_state(st);
        return V31_ACT_LOOPER;
    }

    st->nr_held = 0u;
    st->nr_consumed = 0u;
    st->nr_quant_view = 0u;
    st->selected_loop = -1;
    v31_clear_nr_pad_hold_state(st);
    return V31_ACT_LOOPER;
}

void v31_on_pads_ab_button(V31State *st, uint8_t pressed) {
    if (st->focus_mode == V31_FOCUS_KEYS) {
        if (pressed != 0u) {
            st->keys_drum_pad_bank ^= 1u;
        }
        return;
    }
    if (pressed != 0u) {
        st->pab_held = 1u;
        st->pab_used = 0u;
        return;
    }
    for (uint8_t k = 0u; k < V31_NUM_KEYS; ++k) {
        if (st->held[k].ch == V31_CH_LIVE_KEYS) {
            v31_release_held(st, k, 0u);
        }
    }
    if (st->pab_held != 0u && st->pab_used == 0u) {
        st->chord_bank ^= 1u;
    }
    st->pab_held = 0u;
    st->pab_used = 0u;
}

V31ActionResult v31_on_encoder(V31State *st, int8_t delta) {
    if (delta == 0) {
        return V31_ACT_IGNORED;
    }
    if (st->int_sounds_held != 0u && st->fav_held == 0u) {
        st->int_sounds_used = 1u;
        v31_metro_adjust_volume(st, (int16_t)delta);
        return V31_ACT_METRONOME;
    }
    if (st->nr_held != 0u && st->fav_held == 0u) {
        v31_clear_full_toast(st);
        if (st->selected_loop >= 0) {
            v31_loop_adjust_volume(st, (uint8_t)st->selected_loop, (int16_t)delta);
        } else {
            st->nr_quant_view = 0u;
            v31_looper_adjust_master_volume(st, (int16_t)delta);
        }
        return V31_ACT_LOOPER;
    }
    return V31_ACT_IGNORED;
}

/* ---- LED & OLED State Computation (Section 4.5 & 5.3) ---- */

V31PadLedMode v31_get_pad_leds(const V31State *st, uint8_t blink_phase, uint8_t out_levels[V31_NUM_PADS]) {
    if (st->fav_held != 0u) {
        return V31_PAD_LED_STOCK;
    }
    if (st->nr_held != 0u) {
        for (uint8_t p = 0u; p < V31_NUM_PADS; ++p) {
            uint8_t lvl = V31_LED_OFF;
            if (st->loops[p].occupied != 0u) {
                const uint8_t base_lvl = (st->loops[p].muted != 0u) ? V31_LED_DIM : V31_LED_BRIGHT;
                lvl = (st->selected_loop == (int8_t)p && blink_phase == 0u) ? V31_LED_OFF : base_lvl;
            }
            out_levels[p] = lvl;
        }
        return V31_PAD_LED_LOOPER;
    }
    if (st->fl_held != 0u) {
        for (uint8_t p = 0u; p < V31_NUM_PADS; ++p) {
            const uint8_t is_sel = (p < 4u) ? (p == st->key_curve) : ((uint8_t)(p - 4u) == st->pad_curve);
            out_levels[p] = is_sel ? V31_LED_BRIGHT : V31_LED_CURVE_DIM;
        }
        return V31_PAD_LED_CURVES;
    }
    return V31_PAD_LED_STOCK;
}

V31OledScreen v31_get_oled_screen(const V31State *st) {
    if (st->toast_active != 0u &&
        (st->toast_type == V31_TOAST_RETAKE ||
         st->toast_type == V31_TOAST_LOOPS_FULL ||
         st->toast_type == V31_TOAST_MEM_FULL)) {
        return V31_OLED_TOAST;
    }
    if (st->rec_phase == V31_REC_COUNT_IN || st->rec_phase == V31_REC_RECORDING) {
        return V31_OLED_FULLSCREEN_BAR;
    }
    if (st->int_sounds_held != 0u && st->fav_held == 0u) {
        return V31_OLED_METRO_DETAIL;
    }
    if (st->nr_held != 0u && st->delete_warn_loop >= 0) {
        return V31_OLED_LOOPER_DELETE_WARN;
    }
    if (st->nr_held != 0u && st->selected_loop >= 0) {
        return V31_OLED_LOOPER_SELECTED;
    }
    if (st->nr_held != 0u && st->nr_quant_view != 0u && st->rec_phase == V31_REC_IDLE) {
        return V31_OLED_LOOPER_QUANT;
    }
    if (st->nr_held != 0u || st->rec_phase == V31_REC_ARMED_WAIT_BAR) {
        return V31_OLED_LOOPER_OVERVIEW;
    }
    return (st->toast_active != 0u) ? V31_OLED_TOAST : V31_OLED_STOCK;
}

/* ---- Core Initialization ---- */

void v31_core_init(V31State *st, const V31IoCallbacks *io, const uint8_t *stock_pad_lut) {
    v31_zero_bytes(st, (uint32_t)sizeof(*st));

#ifdef V31_DIRECT_IO
    (void)io;
#else
    if (io != 0) {
        st->io = *io;
    }
#endif
    st->stock_pad_lut = stock_pad_lut;

    st->bpm = V31_BPM_DEFAULT;
    st->metro_subdiv = V31_SUBDIV_1_4;
    st->metro_vol = V31_METRO_DEFAULT_VOL;
    st->metro_last_nonzero_vol = V31_METRO_DEFAULT_VOL;
    st->metro_active_note = 0xFFu;
    st->chord_base_note = V31_CHORD_DEFAULT_BASE;
    st->selected_loop = -1;
    st->delete_warn_loop = -1;
    st->looper_master_vol = V31_LOOPER_MASTER_DEFAULT_VOL;

    for (uint8_t f = 0u; f < V31_NUM_FX; ++f) {
        st->live_fx[f] = kDefaultFx[f];
        st->drums_fx[f] = kDrumNeutralFx[f];
    }
    for (uint8_t s = 0u; s < V31_HELD_SLOTS; ++s) {
        st->held[s].ch = 0xFFu;
    }

    /* Reset volatile velocity curves to NORM on init/reboot (D-002) */
    v31_set_key_curve(st, V31_CURVE_NORM);
    v31_set_pad_curve(st, V31_CURVE_NORM);
}
