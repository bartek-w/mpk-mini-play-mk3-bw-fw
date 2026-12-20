#ifndef V31_CORE_H
#define V31_CORE_H

#include <stdint.h>

#ifdef __cplusplus
extern "C" {
#endif

/* ---- Fixed Architectural Constants (v00.31 Specification D-001..D-019) ---- */
#define V31_NUM_LOOPS           8u
#define V31_NUM_PADS            8u
#define V31_NUM_KEYS            25u
#define V31_NUM_CURVES          4u
#define V31_NUM_SUBDIVS         6u
#define V31_NUM_FX              6u

#define V31_TICKS_PER_BEAT      24u
#define V31_BEATS_PER_BAR       4u
#define V31_TICKS_PER_BAR       96u
#define V31_HALF_BAR_TICKS      48u
#define V31_MAX_LOOP_TICKS      61440u /* 640 bars max (fits cleanly in uint16_t) */

#define V31_MAX_NOTES           1400u  /* 1400 * 6 B = 8,400 B shared event pool */
#define V31_LOOP_MAX_POLY       12u    /* Max simultaneous active voices per loop */
#define V31_DUR_OPEN            0xFFFFu

/* MIDI output target bitmask */
#define V31_DST_SAM             (1u << 0)
#define V31_DST_USB             (1u << 1)
#define V31_DST_BOTH            (V31_DST_SAM | V31_DST_USB)

/* Fixed 16-channel SAM2635 Port-1 / USB MIDI map (0-indexed) */
#define V31_CH_LIVE_KEYS        0u     /* Ch 1: Live Melodic Instrument */
#define V31_CH_LOOP_BASE        1u     /* Ch 2..Ch 9: Loops 1..8 (idx + 1) */
#define V31_CH_LIVE_DRUMS       9u     /* Ch 10: Live Drums */
#define V31_CH_METRONOME        15u    /* Ch 16: Metronome (GM 116 Woodblock) */

/* Metronome defaults & 3-tier Woodblock clicks */
#define V31_METRO_PROGRAM       115u   /* GM 116 Woodblock (0-based PC 115) */
#define V31_METRO_DEFAULT_VOL   100u   /* ~80% */
#define V31_METRO_GATE_TICKS    2u     /* Short gate so Woodblock never hangs */
#define V31_METRO_NOTE_DOWNBEAT 76u    /* Beat 1: High accented Woodblock */
#define V31_METRO_VEL_DOWNBEAT  120u
#define V31_METRO_NOTE_BEAT     71u    /* Beats 2-4: Medium Woodblock */
#define V31_METRO_VEL_BEAT      96u
#define V31_METRO_NOTE_SUBDIV   67u    /* Off-beat subdivisions: Soft/lower */
#define V31_METRO_VEL_SUBDIV    64u

/* Loop default volume (unified GM/GS CC 7 = 100 matching live Ch 1 & Ch 10, D-026) */
#define V31_LOOP_DEFAULT_VOL          100u
#define V31_LOOPER_MASTER_DEFAULT_VOL 100u

/* BPM limits (D-014) */
#define V31_BPM_MIN             40u
#define V31_BPM_MAX             240u
#define V31_BPM_DEFAULT         120u

/* Keybed & Chord Pad pitch constants (D-017, D-018) */
#define V31_KEYS_OCT_MIN        (-4)
#define V31_KEYS_OCT_MAX        (4)
#define V31_DRUMS_OCT_MIN       (-3)
#define V31_DRUMS_OCT_MAX       (5)
#define V31_KEYS_BASE_NOTE      48     /* C3 */
#define V31_DRUMS_BASE_NOTE     36     /* C2 (GM Kick) */
#define V31_CHORD_DEFAULT_BASE  48u    /* C3 */

/* LED brightness levels (0..32 PWM) */
#define V31_LED_OFF             0u
#define V31_LED_DIM             5u
#define V31_LED_CURVE_DIM       4u
#define V31_LED_BRIGHT          32u

/* Action return codes */
typedef enum {
    V31_ACT_IGNORED   = 0,
    V31_ACT_PLAYED    = 1,
    V31_ACT_BLOCKED   = 2,
    V31_ACT_SECONDARY = 3,
    V31_ACT_LOOPER    = 4,
    V31_ACT_METRONOME = 5,
} V31ActionResult;

/* Velocity curves (D-002: uniform NORM/SOFT/HARD/FLAT for keys & pads) */
typedef enum {
    V31_CURVE_NORM = 0,
    V31_CURVE_SOFT = 1,
    V31_CURVE_HARD = 2,
    V31_CURVE_FLAT = 3,
} V31VelCurve;

/* Metronome subdivisions on 96-tick 4/4 bar (D-004) */
typedef enum {
    V31_SUBDIV_1_4   = 0, /* 24 ticks */
    V31_SUBDIV_1_4T  = 1, /* 16 ticks */
    V31_SUBDIV_1_8   = 2, /* 12 ticks */
    V31_SUBDIV_1_8T  = 3, /* 8 ticks */
    V31_SUBDIV_1_16  = 4, /* 6 ticks */
    V31_SUBDIV_1_16T = 5, /* 4 ticks */
} V31Subdiv;

/* Focus mode (D-016..D-019) */
typedef enum {
    V31_FOCUS_KEYS  = 0,
    V31_FOCUS_DRUMS = 1,
} V31FocusMode;

/* Loop engine lock kind (D-013, D-019) */
typedef enum {
    V31_KIND_NONE    = 0,
    V31_KIND_MELODIC = 1,
    V31_KIND_DRUMS   = 2,
} V31LoopKind;

/* 3-phase arming / count-in / recording state (D-010) */
typedef enum {
    V31_REC_IDLE           = 0,
    V31_REC_ARMED_WAIT_BAR = 1,
    V31_REC_COUNT_IN       = 2,
    V31_REC_RECORDING      = 3,
} V31RecPhase;

/* 6 per-channel SAM2635 snapshot FX indices (D-013) */
typedef enum {
    V31_FX_FILTER  = 0, /* CC 74 */
    V31_FX_RESO    = 1, /* CC 71 */
    V31_FX_REVERB  = 2, /* CC 91 */
    V31_FX_CHORUS  = 3, /* CC 93 */
    V31_FX_ATTACK  = 4, /* CC 73 */
    V31_FX_RELEASE = 5, /* CC 72 */
} V31FxIndex;

/* Pad LED ownership mode */
typedef enum {
    V31_PAD_LED_STOCK  = 0, /* Stock drum-pad reactivity or yielded to FAVORITES */
    V31_PAD_LED_LOOPER = 1, /* Looper status overlay (ONLY while NOTE REPEAT held & !FAV) */
    V31_PAD_LED_CURVES = 2, /* Velocity curve shift preview (FULL LEVEL held & !FAV & !NR) */
} V31PadLedMode;

/* 3-state INTERNAL SOUNDS / Metronome state (D-020) */
typedef enum {
    V31_INT_STATE_A = 0, /* Internal Sounds OFF, Metronome OFF (LED 5 dim) */
    V31_INT_STATE_B = 1, /* Internal Sounds ON,  Metronome ON  (LED 5 beat blink) */
    V31_INT_STATE_C = 2, /* Internal Sounds ON,  Metronome OFF (LED 5 solid bright) */
} V31IntSoundsState;

/* OLED screen selection (D-003, D-010, D-012, D-021, D-028) */
typedef enum {
    V31_OLED_STOCK              = 0,
    V31_OLED_TOAST              = 1,
    V31_OLED_LOOPER_OVERVIEW    = 2,
    V31_OLED_LOOPER_SELECTED    = 3,
    V31_OLED_FULLSCREEN_BAR     = 4,
    V31_OLED_METRO_DETAIL       = 5,
    V31_OLED_LOOPER_DELETE_WARN = 6,
    V31_OLED_LOOPER_QUANT       = 7,
} V31OledScreen;

/* Toast category for minimalistic status feedback */
typedef enum {
    V31_TOAST_NONE       = 0,
    V31_TOAST_KEY_CURVE  = 1,
    V31_TOAST_PAD_CURVE  = 2,
    V31_TOAST_BPM        = 3,
    V31_TOAST_METRO      = 4,
    V31_TOAST_RETAKE     = 5,
    V31_TOAST_QUANT      = 6,
    V31_TOAST_LOOPS_FULL = 7,
    V31_TOAST_MEM_FULL   = 8,
} V31ToastType;

/* Dependency-injected I/O callbacks (zero hardcoded MMIO/ASM addresses on host;
 * on ARM firmware, V31_DIRECT_IO replaces indirect function pointers with direct calls) */
#if defined(__arm__) && !defined(V31_DIRECT_IO)
#define V31_DIRECT_IO 1
#endif

typedef struct {
    void *user_ctx;
    void (*send_midi3)(void *ctx, uint8_t status, uint8_t d1, uint8_t d2, uint8_t targets);
    void (*send_midi2)(void *ctx, uint8_t status, uint8_t d1, uint8_t targets);
    void (*send_sam_gs_part_mode)(void *ctx, uint8_t midi_ch, uint8_t is_drum);
    void (*on_key_curve_changed)(void *ctx, const uint16_t thresh[4]);
    void (*on_pad_curve_changed)(void *ctx, const uint8_t lut[128]);
    void (*on_keys_octave_changed)(void *ctx, int8_t oct);
    void (*on_internal_sounds_changed)(void *ctx, uint8_t on);
} V31IoCallbacks;

#ifdef V31_DIRECT_IO
void v31_hw_send_midi3(uint8_t status, uint8_t d1, uint8_t d2, uint8_t targets);
void v31_hw_send_midi2(uint8_t status, uint8_t d1, uint8_t targets);
void v31_hw_send_sam_gs_part_mode(uint8_t midi_ch, uint8_t is_drum);
void v31_hw_on_key_curve_changed(const uint16_t thresh[4]);
void v31_hw_on_pad_curve_changed(const uint8_t lut[128]);
void v31_hw_on_keys_octave_changed(int8_t oct);
void v31_hw_on_internal_sounds_changed(uint8_t on);
#endif

/* Compact sustained-note event (6 bytes; 0xFFFF duration = open/held during recording) */
typedef struct {
    uint16_t start_tick;
    uint16_t dur_ticks;
    uint8_t  note;
    uint8_t  vel;
} V31NoteEvent;

/* Active sounding voice tracker for a single loop channel */
typedef struct {
    uint16_t rem_ticks; /* 0 = inactive */
    uint8_t  note;
    uint8_t  _pad;
} V31ActiveNote;

/* Live held note tracker for a single physical key (0..24) or pad (25..32) */
#define V31_HELD_SLOTS (V31_NUM_KEYS + V31_NUM_PADS)
typedef struct {
    uint8_t ch;       /* 0xFF = not held */
    uint8_t count;    /* 0, 1, or 3 */
    uint8_t vel;      /* Held strike velocity (1..127) */
    uint8_t notes[3];
} V31HeldSlot;

/* Per-slot loop metadata + 6-FX snapshot + active voice table */
typedef struct {
    uint16_t start_idx;
    uint16_t count;
    uint16_t length_ticks;
    uint16_t play_tick;
    uint8_t  occupied;
    uint8_t  muted;
    uint8_t  kind;     /* V31LoopKind */
    uint8_t  program;  /* GM 0..127 (melodic) or drum kit idx 0..9 (drums) */
    uint8_t  volume;   /* CC 7 (0..127) */
    uint8_t  _pad;
    uint8_t  fx[V31_NUM_FX];
    V31ActiveNote active[V31_LOOP_MAX_POLY];
} V31LoopSlot;

/* Complete zero-initialized (.bss) firmware core state.
 * Layout note: hot scalars live in the first ~128 B for 16-bit Thumb LDRB/STRB;
 * large arrays (loops[], pool[]) sit at the end so scalar accesses never need wide offsets. */
typedef struct {
    /* ---- Hot scalars & latches (offset 0..~96 B) ---- */
    uint8_t      bar_tick;
    uint8_t      rec_phase;           /* V31RecPhase */
    uint8_t      rec_slot;            /* 0..7 */
    uint8_t      rec_kind;            /* V31LoopKind */
    uint8_t      rec_program_melodic; /* Snapshot live GM program at rec start */
    uint8_t      rec_program_drum;    /* Snapshot live drum kit (0..9) at rec start */

    /* Metronome (Ch 16, GM 116 Woodblock) */
    uint8_t      metro_user_enabled;
    uint8_t      metro_temp_unmuted;
    uint8_t      metro_subdiv;          /* V31Subdiv */
    uint8_t      metro_vol;             /* 0..127 */
    uint8_t      metro_last_nonzero_vol;/* 1..127 */
    uint8_t      metro_init_sent;
    uint8_t      metro_active_note;     /* 0xFF if none */
    uint8_t      metro_gate_rem;

    /* Velocity curve indices */
    uint8_t      key_curve;             /* V31VelCurve */
    uint8_t      pad_curve;             /* V31VelCurve */

    /* Focus mode, octave memory, Chord Pads, Arp/NR flags */
    uint8_t      focus_mode;            /* V31FocusMode */
    int8_t       keys_octave;           /* Saved KEYS octave (-4..+4) */
    int8_t       active_octave;         /* Active keybed octave */
    uint8_t      keys_drum_pad_bank;    /* 0 = Bank A, 1 = Bank B (KEYS mode) */
    uint8_t      chord_bank;            /* 0 = Major A, 1 = Smooth Voice-Led Major B (DRUMS mode) */
    uint8_t      chord_base_note;       /* Boot default 48 (C3) */
    uint8_t      arp_enabled;           /* Independent KEYS Arpeggiator flag */
    uint8_t      drums_nr_enabled;      /* Independent DRUMS Note Repeat flag */

    /* Button modifier / overlay latches */
    uint8_t      nr_held;
    uint8_t      fl_held;
    uint8_t      fl_shift_suppress;
    uint8_t      int_sounds_held;
    uint8_t      int_sounds_used;
    uint8_t      int_sounds_long_fired;
    uint8_t      internal_sounds_on;
    uint8_t      pab_held;
    uint8_t      pab_used;
    uint8_t      fav_held;
    int8_t       selected_loop;         /* -1 = none, 0..7 = selected */
    int8_t       delete_warn_loop;      /* -1 = none, 0..7 = 2s..4s DELETE warn active (D-028) */
    uint8_t      nr_consumed;           /* 1 if NOTE REPEAT was consumed by NR+FL combo (D-028) */
    uint8_t      nr_pad_pressed_mask;
    uint8_t      nr_pad_long_fired_mask;

    /* Live synth metadata & toast */
    uint8_t      live_melodic_program;  /* 0..127 */
    uint8_t      live_drum_kit;         /* 0..9 */
    uint8_t      toast_type;            /* V31ToastType */
    uint8_t      toast_active;
    uint8_t      nr_pad_consumed_mask;  /* Pads pressed under NOTE REPEAT (incl. empty arm) */
    uint8_t      quantize_mode;         /* 0 = OFF, 1..6 = 1/4, 1/4T, 1/8, 1/8T, 1/16, 1/16T */
    uint8_t      quantize_strength;     /* 0 = OFF, 1 = 50%, 2 = 75%, 3 = 100% */
    uint8_t      swing_offset;          /* Shared ARP/Quantize swing offset: 0,5,9,11,14 (50..64%) */
    uint8_t      nr_quant_view;         /* 1 = sticky NOTE REPEAT Quantize OLED screen active */
    uint8_t      looper_master_vol;     /* Global looper volume multiplier: 0..127% (default 100%) */

    uint16_t     bpm;
    uint16_t     pool_used;
    uint16_t     rec_start_idx;
    uint16_t     rec_count;
    uint32_t     rec_ticks;
    uint64_t     nr_deferred_mask;      /* Quantized Drums NR: held slots awaiting first grid hit */

    uint8_t      rec_fx_snap[V31_NUM_FX];
    uint8_t      rec_drum_fx_snap[V31_NUM_FX];
    uint8_t      live_fx[V31_NUM_FX];
    uint8_t      drums_fx[V31_NUM_FX];
    uint8_t      nr_pad_hold_stage[V31_NUM_PADS]; /* 0=<650ms, 1=select, 2=2s warn, 3=4s delete */
    uint16_t     key_curve_thresh[4];

#ifndef V31_DIRECT_IO
    V31IoCallbacks io;
#endif
    const uint8_t *stock_pad_lut;     /* Optional external 128-B stock LUT (NULL = built-in formula) */
    const uint8_t *drum_pad_note_lut; /* Optional 160-B (10 kits x 16 pads) stock drum note LUT (NULL = 36+bank*8+pad) */

    /* Live held physical notes: [0..24] = keys, [25..32] = pads */
    V31HeldSlot  held[V31_HELD_SLOTS];

    /* Active RAM pad velocity LUT */
    uint8_t      pad_vel_lut[128];

    /* 8 loop slots (Ch 2..Ch 9) */
    V31LoopSlot  loops[V31_NUM_LOOPS];

    /* Shared contiguous event pool (placed last for compact Thumb-2 offsets) */
    V31NoteEvent pool[V31_MAX_NOTES];
} V31State;

/* ---- Lifecycle & Configuration ---- */
void v31_core_init(V31State *st, const V31IoCallbacks *io, const uint8_t *stock_pad_lut);

/* Live synth metadata setters (adapter calls whenever live voice/kit/knobs change) */
static inline void v31_set_live_melodic_program(V31State *st, uint8_t prog) {
    st->live_melodic_program = (uint8_t)(prog & 0x7Fu);
}
static inline void v31_set_live_drum_kit(V31State *st, uint8_t kit_idx) {
    st->live_drum_kit = (kit_idx < 10u) ? kit_idx : 9u;
}
static inline void v31_set_drum_pad_note_lut(V31State *st, const uint8_t *lut) {
    st->drum_pad_note_lut = lut;
}
static inline void v31_set_live_fx(V31State *st, V31FxIndex fx_idx, uint8_t val) {
    if ((uint8_t)fx_idx < V31_NUM_FX) {
        st->live_fx[fx_idx] = (uint8_t)(val & 0x7Fu);
    }
}
static inline void v31_set_drums_fx(V31State *st, V31FxIndex fx_idx, uint8_t val) {
    if ((uint8_t)fx_idx < V31_NUM_FX) {
        st->drums_fx[fx_idx] = (uint8_t)(val & 0x7Fu);
    }
}

/* ---- Velocity Curves (D-002) ---- */
void v31_set_key_curve(V31State *st, V31VelCurve curve);
void v31_set_pad_curve(V31State *st, V31VelCurve curve);
void v31_get_key_curve_thresh(V31VelCurve curve, uint16_t out_thresh[4]);
void v31_build_pad_curve_lut(V31VelCurve curve, const uint8_t *stock_pad_lut, uint8_t out_lut[128]);

/* ---- Tempo & Master 24 PPQN Clock (D-004, D-009, D-010, D-014) ---- */
void v31_set_bpm(V31State *st, uint16_t bpm);
void v31_adjust_bpm(V31State *st, int16_t delta);
void v31_on_clock_tick(V31State *st);

/* ---- Metronome (D-004, D-010, D-014, D-015) ---- */
void v31_metro_toggle(V31State *st);
void v31_metro_set_subdiv(V31State *st, V31Subdiv subdiv);
void v31_metro_set_volume(V31State *st, uint8_t vol);
void v31_metro_adjust_volume(V31State *st, int16_t delta);
uint8_t v31_metro_subdiv_ticks(V31Subdiv subdiv);
static inline uint8_t v31_metro_is_audible(const V31State *st) {
    return (st->metro_user_enabled != 0u || st->metro_temp_unmuted != 0u) ? 1u : 0u;
}

/* ---- Looper Direct Operations (D-005..D-015) ---- */
uint8_t v31_arm_slot(V31State *st, uint8_t slot);
uint8_t v31_arm_first_empty(V31State *st);
uint8_t v31_is_phrase_synced(const V31State *st, uint16_t *out_max_len, uint16_t *out_ref_tick);
uint8_t v31_can_enter_count_in_now(const V31State *st);
void v31_cancel_recording(V31State *st);
void v31_stop_recording(V31State *st);
void v31_delete_loop(V31State *st, uint8_t slot);
void v31_loop_set_muted(V31State *st, uint8_t slot, uint8_t muted);
void v31_loop_set_volume(V31State *st, uint8_t slot, uint8_t vol);
void v31_loop_adjust_volume(V31State *st, uint8_t slot, int16_t delta);
uint8_t v31_loop_effective_volume(const V31State *st, uint8_t slot);
void v31_looper_set_master_volume(V31State *st, uint8_t vol);
void v31_looper_adjust_master_volume(V31State *st, int16_t delta);
void v31_loop_apply_channel_setup_targets(V31State *st, uint8_t slot, uint8_t targets);
void v31_loop_apply_channel_setup(V31State *st, uint8_t slot);
uint8_t v31_free_memory_pct(const V31State *st);
uint8_t v31_drum_kit_pc(uint8_t kit_idx);
uint8_t v31_fx_cc_number(V31FxIndex fx_idx);
uint8_t v31_drum_neutral_fx(V31FxIndex fx_idx);
static inline uint8_t v31_is_engine_blocked(const V31State *st, V31LoopKind engine) {
    return (st->rec_phase == V31_REC_RECORDING &&
            st->rec_kind != V31_KIND_NONE &&
            st->rec_kind != (uint8_t)engine) ? 1u : 0u;
}

/* ---- Focus Mode, Octave, Chord Pads, Arp & Drums NR (D-008, D-016..D-019) ---- */
uint8_t v31_set_focus_mode(V31State *st, V31FocusMode focus);
void v31_shift_octave(V31State *st, int8_t delta);
void v31_reset_octave(V31State *st);
void v31_flush_all_live_held(V31State *st);
V31ActionResult v31_on_arp_note_on(V31State *st, uint8_t note, uint8_t vel);
void v31_on_arp_note_off(V31State *st, uint8_t note);
static inline void v31_on_arp_button_toggle(V31State *st) {
    if (st->focus_mode == V31_FOCUS_KEYS) {
        st->arp_enabled ^= 1u;
    } else {
        st->drums_nr_enabled ^= 1u;
    }
}
static inline uint8_t v31_is_arp_effective(const V31State *st) {
    return (st->focus_mode == V31_FOCUS_KEYS && st->arp_enabled != 0u) ? 1u : 0u;
}
static inline uint8_t v31_is_drums_nr_for_keys(const V31State *st) {
    return (st->focus_mode == V31_FOCUS_DRUMS && st->drums_nr_enabled != 0u) ? 1u : 0u;
}
static inline uint8_t v31_is_drums_nr_for_pads(const V31State *st) {
    return (st->focus_mode == V31_FOCUS_KEYS && st->drums_nr_enabled != 0u) ? 1u : 0u;
}
static inline uint8_t v31_are_chord_pads_affected_by_arp_or_nr(const V31State *st) {
    (void)st;
    return 0u;
}
void v31_on_drums_nr_step(V31State *st, uint8_t vel);
static inline void v31_set_pad_live_vel(V31State *st, uint8_t pad_idx, uint8_t vel) {
    if (pad_idx < V31_NUM_PADS && st->held[V31_NUM_KEYS + pad_idx].ch == V31_CH_LIVE_DRUMS) {
        const uint8_t v = (uint8_t)(vel & 0x7Fu);
        st->held[V31_NUM_KEYS + pad_idx].vel = (v == 0u) ? 1u : v;
    }
}
void v31_get_chord_notes(uint8_t bank, uint8_t pad_idx, uint8_t base_note, uint8_t out_notes[3]);
static inline uint8_t v31_drum_pad_note(uint8_t pad_bank, uint8_t pad_idx) {
    return (uint8_t)(((pad_bank != 0u) ? 44u : 36u) + (pad_idx & 7u));
}

static inline uint8_t v31_resolve_drum_pad_note(const V31State *st, uint8_t pad_idx) {
    const uint8_t p = (uint8_t)(pad_idx & 7u);
    const uint8_t bank = (st->keys_drum_pad_bank != 0u) ? 1u : 0u;
    if (st->drum_pad_note_lut != 0) {
        const uint8_t kit = (st->live_drum_kit < 10u) ? st->live_drum_kit : 9u;
        return (uint8_t)(st->drum_pad_note_lut[(uint32_t)kit * 16u + (uint32_t)bank * 8u + p] & 0x7Fu);
    }
    return v31_drum_pad_note(bank, p);
}

/* ---- Physical Control & Button Handlers ---- */
V31ActionResult v31_on_key_event(V31State *st, uint8_t key_idx, uint8_t pressed, uint8_t vel);
V31ActionResult v31_on_pad_event(V31State *st, uint8_t pad_idx, uint8_t pressed, uint8_t vel);
V31ActionResult v31_on_pad_hold_stage(V31State *st, uint8_t pad_idx, uint8_t stage);
V31ActionResult v31_on_pad_long_press(V31State *st, uint8_t pad_idx);
V31ActionResult v31_on_note_repeat_button(V31State *st, uint8_t pressed);
uint8_t v31_on_full_level_button(V31State *st, uint8_t pressed);
uint8_t v31_on_internal_sounds_button(V31State *st, uint8_t pressed);
void v31_on_internal_sounds_long_press(V31State *st);
static inline void v31_sync_internal_sounds_hw(V31State *st, uint8_t on) {
    st->internal_sounds_on = on ? 1u : 0u;
    if (st->internal_sounds_on == 0u) {
        st->metro_user_enabled = 0u;
    }
}
void v31_on_pads_ab_button(V31State *st, uint8_t pressed);
void v31_on_favorites_button(V31State *st, uint8_t pressed);
V31ActionResult v31_on_encoder(V31State *st, int8_t delta);
static inline void v31_clear_toast(V31State *st) {
    st->toast_type = V31_TOAST_NONE;
    st->toast_active = 0u;
}

/* ---- LED & OLED State Computation ---- */
V31PadLedMode v31_get_pad_leds(const V31State *st, uint8_t blink_phase, uint8_t out_levels[V31_NUM_PADS]);
static inline uint8_t v31_get_note_repeat_led(const V31State *st, uint8_t rapid_blink_phase) {
    if (st->rec_phase != V31_REC_IDLE) {
        return rapid_blink_phase ? V31_LED_BRIGHT : V31_LED_OFF;
    }
    return (st->nr_held != 0u) ? V31_LED_BRIGHT : V31_LED_OFF;
}
static inline uint8_t v31_get_arp_led(const V31State *st) {
    const uint8_t on = (st->focus_mode == V31_FOCUS_DRUMS) ? st->drums_nr_enabled : st->arp_enabled;
    return on ? V31_LED_BRIGHT : V31_LED_OFF;
}
static inline void v31_get_pads_ab_leds(const V31State *st, uint8_t *led0_a, uint8_t *led1_b) {
    const uint8_t bank = (st->focus_mode == V31_FOCUS_DRUMS) ? st->chord_bank : st->keys_drum_pad_bank;
    if (led0_a != 0) {
        *led0_a = (bank == 0u) ? V31_LED_BRIGHT : V31_LED_OFF;
    }
    if (led1_b != 0) {
        *led1_b = (bank != 0u) ? V31_LED_BRIGHT : V31_LED_OFF;
    }
}
static inline V31IntSoundsState v31_get_int_sounds_state(const V31State *st) {
    if (st->internal_sounds_on == 0u) {
        return V31_INT_STATE_A;
    }
    return (st->metro_user_enabled != 0u) ? V31_INT_STATE_B : V31_INT_STATE_C;
}
static inline uint8_t v31_get_int_sounds_led(const V31State *st, uint8_t beat_pulse) {
    if (st->internal_sounds_on == 0u) {
        return V31_LED_OFF;
    }
    if (st->metro_user_enabled != 0u) {
        return beat_pulse ? V31_LED_BRIGHT : V31_LED_OFF;
    }
    return V31_LED_BRIGHT;
}
V31OledScreen v31_get_oled_screen(const V31State *st);

#ifdef __cplusplus
}
#endif

#endif /* V31_CORE_H */
