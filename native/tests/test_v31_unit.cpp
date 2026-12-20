#include "v31_core.h"

#include <array>
#include <cstdint>
#include <cstdio>
#include <cstdlib>
#include <cstring>
#include <iostream>
#include <vector>

namespace {

int g_checks = 0;

#define V31_CHECK(cond)                                                                         \
    do {                                                                                        \
        ++g_checks;                                                                             \
        if (!(cond)) {                                                                          \
            std::cerr << "FAIL [" << __FILE__ << ":" << __LINE__ << "] " #cond << "\n";         \
            std::exit(1);                                                                       \
        }                                                                                       \
    } while (0)

struct MidiEvent {
    uint8_t len;
    uint8_t status;
    uint8_t d1;
    uint8_t d2;
    uint8_t targets;
};

struct GsPartEvent {
    uint8_t midi_ch;
    uint8_t is_drum;
    uint16_t _pad;
};

struct TestRig {
    V31State st{};
    std::vector<MidiEvent> midi;
    std::vector<GsPartEvent> gs_parts;
    std::array<uint16_t, 4> last_key_curve{};
    std::array<uint8_t, 128> last_pad_lut{};
    int key_curve_cb_count = 0;
    int pad_curve_cb_count = 0;
    int oct_cb_count = 0;
    int int_sounds_cb_count = 0;
    int8_t last_oct = 0;
    uint8_t last_int_sounds_on = 0u;

    static void cb_midi3(void* ctx, uint8_t s, uint8_t d1, uint8_t d2, uint8_t targets) {
        V31_CHECK(s != 0xF5u); /* NEVER emit 0xF5 (SAM2635 USART1 RX lockup hazard) */
        auto* r = static_cast<TestRig*>(ctx);
        r->midi.push_back({3u, s, d1, d2, targets});
    }
    static void cb_midi2(void* ctx, uint8_t s, uint8_t d1, uint8_t targets) {
        V31_CHECK(s != 0xF5u); /* NEVER emit 0xF5 */
        auto* r = static_cast<TestRig*>(ctx);
        r->midi.push_back({2u, s, d1, 0u, targets});
    }
    static void cb_gs_part(void* ctx, uint8_t ch, uint8_t is_drum) {
        auto* r = static_cast<TestRig*>(ctx);
        r->gs_parts.push_back({ch, is_drum, 0u});
    }
    static void cb_key_curve(void* ctx, const uint16_t thresh[4]) {
        auto* r = static_cast<TestRig*>(ctx);
        for (int i = 0; i < 4; ++i) r->last_key_curve[i] = thresh[i];
        ++r->key_curve_cb_count;
    }
    static void cb_pad_curve(void* ctx, const uint8_t lut[128]) {
        auto* r = static_cast<TestRig*>(ctx);
        for (int i = 0; i < 128; ++i) r->last_pad_lut[i] = lut[i];
        ++r->pad_curve_cb_count;
    }
    static void cb_oct(void* ctx, int8_t oct) {
        auto* r = static_cast<TestRig*>(ctx);
        r->last_oct = oct;
        ++r->oct_cb_count;
    }
    static void cb_int_sounds(void* ctx, uint8_t on) {
        auto* r = static_cast<TestRig*>(ctx);
        r->last_int_sounds_on = on;
        ++r->int_sounds_cb_count;
    }

    void init(const uint8_t* stock_lut = nullptr) {
        midi.clear();
        gs_parts.clear();
        key_curve_cb_count = 0;
        pad_curve_cb_count = 0;
        oct_cb_count = 0;
        int_sounds_cb_count = 0;
        last_oct = 0;
        last_int_sounds_on = 0u;

        V31IoCallbacks io{};
        io.user_ctx = this;
        io.send_midi3 = &cb_midi3;
        io.send_midi2 = &cb_midi2;
        io.send_sam_gs_part_mode = &cb_gs_part;
        io.on_key_curve_changed = &cb_key_curve;
        io.on_pad_curve_changed = &cb_pad_curve;
        io.on_keys_octave_changed = &cb_oct;
        io.on_internal_sounds_changed = &cb_int_sounds;
        v31_core_init(&st, &io, stock_lut);
    }

    void clear_logs() {
        midi.clear();
        gs_parts.clear();
    }

    void tick(int n = 1) {
        for (int i = 0; i < n; ++i) {
            v31_on_clock_tick(&st);
        }
    }

    bool has_midi3(uint8_t status, uint8_t d1, uint8_t d2, uint8_t targets = V31_DST_BOTH) const {
        for (const auto& e : midi) {
            if (e.len == 3u && e.status == status && e.d1 == d1 && e.d2 == d2 && e.targets == targets) {
                return true;
            }
        }
        return false;
    }

    bool has_midi2(uint8_t status, uint8_t d1, uint8_t targets = V31_DST_BOTH) const {
        for (const auto& e : midi) {
            if (e.len == 2u && e.status == status && e.d1 == d1 && e.targets == targets) {
                return true;
            }
        }
        return false;
    }

    int count_status(uint8_t status) const {
        int c = 0;
        for (const auto& e : midi) {
            if (e.status == status) ++c;
        }
        return c;
    }

    /* Helper: arm empty slot at bar_tick==0, run 1-bar count-in + start downbeat into RECORDING */
    void enter_recording_at_downbeat(uint8_t slot) {
        V31_CHECK(st.bar_tick == 0u);
        V31_CHECK(v31_arm_slot(&st, slot) == 1u);
        V31_CHECK(st.rec_phase == V31_REC_COUNT_IN);
        tick(V31_TICKS_PER_BAR); /* 96 count-in ticks */
        V31_CHECK(st.rec_phase == V31_REC_COUNT_IN);
        tick(1); /* 'start' downbeat tick -> enters RECORDING at rec_ticks == 0 */
        V31_CHECK(st.rec_phase == V31_REC_RECORDING);
        V31_CHECK(st.rec_ticks == 0u);
    }
};

/* Exact stock ro_pad_vel_lut from 09_sam_tables_usb_str_and_crt.s (0x0801ACA4..0x0801AD23) */
constexpr uint8_t kStockRoPadVelLut[128] = {
    0x00, 0x01, 0x01, 0x02, 0x02, 0x03, 0x03, 0x04, 0x04, 0x05, 0x05, 0x06, 0x06, 0x07, 0x07, 0x08,
    0x08, 0x09, 0x09, 0x0A, 0x0A, 0x0B, 0x0B, 0x0C, 0x0C, 0x0D, 0x0D, 0x0E, 0x0E, 0x0F, 0x0F, 0x10,
    0x10, 0x11, 0x11, 0x12, 0x12, 0x13, 0x13, 0x14, 0x14, 0x15, 0x15, 0x16, 0x16, 0x17, 0x17, 0x18,
    0x18, 0x19, 0x19, 0x1A, 0x1A, 0x1B, 0x1B, 0x1C, 0x1C, 0x1D, 0x1D, 0x1E, 0x1E, 0x1F, 0x1F, 0x20,
    0x20, 0x21, 0x21, 0x22, 0x22, 0x23, 0x23, 0x24, 0x24, 0x25, 0x25, 0x26, 0x26, 0x27, 0x27, 0x28,
    0x28, 0x29, 0x29, 0x2A, 0x2A, 0x2C, 0x2E, 0x30, 0x32, 0x34, 0x36, 0x38, 0x3A, 0x3C, 0x3E, 0x40,
    0x41, 0x43, 0x45, 0x47, 0x49, 0x4B, 0x4D, 0x4F, 0x51, 0x53, 0x55, 0x57, 0x59, 0x5B, 0x5D, 0x5F,
    0x61, 0x63, 0x65, 0x67, 0x69, 0x6B, 0x6D, 0x6F, 0x71, 0x73, 0x75, 0x77, 0x79, 0x7B, 0x7D, 0x7F,
};

/* ============================================================================
 * Suite 1: v31_vel_curves_unit_tests
 * ============================================================================ */
void v31_vel_curves_unit_tests() {
    TestRig rig;
    rig.init(nullptr);

    /* Boot defaults: NORM for both keys and pads; NORM pad LUT matches stock ro_pad_vel_lut */
    V31_CHECK(rig.st.key_curve == V31_CURVE_NORM);
    V31_CHECK(rig.st.pad_curve == V31_CURVE_NORM);
    V31_CHECK(rig.key_curve_cb_count == 1);
    V31_CHECK(rig.pad_curve_cb_count == 1);
    for (int i = 0; i < 128; ++i) {
        V31_CHECK(rig.st.pad_vel_lut[i] == kStockRoPadVelLut[i]);
    }

    /* Key curves: strictly descending thresholds & FLAT > SOFT > NORM > HARD ordering */
    uint16_t k_norm[4], k_soft[4], k_hard[4], k_flat[4];
    v31_get_key_curve_thresh(V31_CURVE_NORM, k_norm);
    v31_get_key_curve_thresh(V31_CURVE_SOFT, k_soft);
    v31_get_key_curve_thresh(V31_CURVE_HARD, k_hard);
    v31_get_key_curve_thresh(V31_CURVE_FLAT, k_flat);
    for (const auto* arr : {k_norm, k_soft, k_hard, k_flat}) {
        V31_CHECK(arr[0] > arr[1] && arr[1] > arr[2] && arr[2] > arr[3] && arr[3] > 0u);
    }
    for (int i = 0; i < 4; ++i) {
        V31_CHECK(k_flat[i] > k_soft[i]);
        V31_CHECK(k_soft[i] > k_norm[i]);
        V31_CHECK(k_norm[i] > k_hard[i]);
    }

    /* Pad curves: monotonic 1..127, lut[0]==0, lut[127]==127, HARD <= NORM <= SOFT <= FLAT */
    uint8_t p_norm[128], p_soft[128], p_hard[128], p_flat[128];
    v31_build_pad_curve_lut(V31_CURVE_NORM, nullptr, p_norm);
    v31_build_pad_curve_lut(V31_CURVE_SOFT, nullptr, p_soft);
    v31_build_pad_curve_lut(V31_CURVE_HARD, nullptr, p_hard);
    v31_build_pad_curve_lut(V31_CURVE_FLAT, nullptr, p_flat);

    for (const auto* lut : {p_norm, p_soft, p_hard, p_flat}) {
        V31_CHECK(lut[0] == 0u);
        V31_CHECK(lut[127] == 127u);
        for (int x = 1; x < 128; ++x) {
            V31_CHECK(lut[x] >= 1u && lut[x] <= 127u);
            V31_CHECK(lut[x] >= lut[x - 1]);
        }
    }
    for (int x = 1; x < 128; ++x) {
        V31_CHECK(p_hard[x] <= p_norm[x]);
        V31_CHECK(p_norm[x] <= p_soft[x]);
        V31_CHECK(p_soft[x] <= p_flat[x]);
    }
    /* Strict separation across playing range & FLAT distinctly loud/compressed */
    for (int x : {16, 32, 64, 96}) {
        V31_CHECK(p_hard[x] < p_norm[x]);
        V31_CHECK(p_norm[x] < p_soft[x]);
        V31_CHECK(p_soft[x] < p_flat[x]);
    }
    V31_CHECK(p_flat[1] >= 110u && p_flat[1] > p_soft[1]);

    /* FULL LEVEL + PAD 1..4 selects key curves, suppresses Ch 10 audio & suppresses FL release toggle */
    rig.clear_logs();
    V31_CHECK(v31_on_full_level_button(&rig.st, 1u) == 0u);
    for (uint8_t p = 0; p < 4; ++p) {
        V31_CHECK(v31_on_pad_event(&rig.st, p, 1u, 100u) == V31_ACT_SECONDARY);
        V31_CHECK(v31_on_pad_event(&rig.st, p, 0u, 0u) == V31_ACT_SECONDARY);
        V31_CHECK(rig.st.key_curve == p);
        V31_CHECK(rig.st.toast_active == 1u && rig.st.toast_type == V31_TOAST_KEY_CURVE);
    }
    V31_CHECK(rig.midi.empty()); /* No drum notes leaked! */
    V31_CHECK(v31_on_full_level_button(&rig.st, 0u) == 1u); /* Release toggle suppressed */

    /* FULL LEVEL + PAD 5..8 selects pad curves, suppresses Ch 10 audio & FL release toggle */
    rig.clear_logs();
    V31_CHECK(v31_on_full_level_button(&rig.st, 1u) == 0u);
    for (uint8_t p = 4; p < 8; ++p) {
        V31_CHECK(v31_on_pad_event(&rig.st, p, 1u, 100u) == V31_ACT_SECONDARY);
        V31_CHECK(v31_on_pad_event(&rig.st, p, 0u, 0u) == V31_ACT_SECONDARY);
        V31_CHECK(rig.st.pad_curve == (p - 4u));
        V31_CHECK(rig.st.toast_active == 1u && rig.st.toast_type == V31_TOAST_PAD_CURVE);
    }
    V31_CHECK(rig.midi.empty());
    V31_CHECK(v31_on_full_level_button(&rig.st, 0u) == 1u);
    V31_CHECK(rig.last_pad_lut[64] == p_flat[64]);

    /* Bare FULL LEVEL press+release does NOT suppress toggle */
    V31_CHECK(v31_on_full_level_button(&rig.st, 1u) == 0u);
    V31_CHECK(v31_on_full_level_button(&rig.st, 0u) == 0u);

    /* Reboot/init resets both volatile curves to NORM */
    rig.init(kStockRoPadVelLut);
    V31_CHECK(rig.st.key_curve == V31_CURVE_NORM);
    V31_CHECK(rig.st.pad_curve == V31_CURVE_NORM);
    V31_CHECK(rig.last_pad_lut[64] == kStockRoPadVelLut[64]);
}

/* ============================================================================
 * Suite 2: v31_metronome_unit_tests
 * ============================================================================ */
void v31_metronome_unit_tests() {
    TestRig rig;
    rig.init();

    /* Default state: off, 1/4 subdiv, volume 100 (~80%), 120 BPM */
    V31_CHECK(rig.st.metro_user_enabled == 0u);
    V31_CHECK(rig.st.metro_vol == V31_METRO_DEFAULT_VOL);
    V31_CHECK(rig.st.bpm == 120u);

    /* Toggle ON via INTERNAL SOUNDS + NOTE REPEAT -> suppresses speaker toggle, sends PC 115 + CC 7 */
    V31_CHECK(v31_on_internal_sounds_button(&rig.st, 1u) == 0u);
    V31_CHECK(v31_on_note_repeat_button(&rig.st, 1u) == V31_ACT_METRONOME);
    V31_CHECK(v31_on_note_repeat_button(&rig.st, 0u) == V31_ACT_LOOPER);
    V31_CHECK(v31_on_internal_sounds_button(&rig.st, 0u) == 1u); /* Speaker toggle suppressed! */
    V31_CHECK(rig.st.metro_user_enabled == 1u);
    V31_CHECK(rig.has_midi2(0xCFu, V31_METRO_PROGRAM, V31_DST_BOTH));
    V31_CHECK(rig.has_midi3(0xBFu, 7u, V31_METRO_DEFAULT_VOL, V31_DST_BOTH));

    /* Bare INTERNAL SOUNDS tap does NOT suppress speaker toggle; steps B -> C -> A -> C */
    V31_CHECK(v31_get_int_sounds_state(&rig.st) == V31_INT_STATE_B);
    V31_CHECK(v31_on_internal_sounds_button(&rig.st, 1u) == 0u);
    V31_CHECK(v31_get_oled_screen(&rig.st) == V31_OLED_METRO_DETAIL);
    V31_CHECK(v31_on_internal_sounds_button(&rig.st, 0u) == 0u);
    V31_CHECK(v31_get_int_sounds_state(&rig.st) == V31_INT_STATE_C); /* B -> C: metro OFF, IntSounds stays ON */
    /* Re-enable metronome (C -> B) for subdivision tests below */
    v31_metro_toggle(&rig.st);
    V31_CHECK(v31_get_int_sounds_state(&rig.st) == V31_INT_STATE_B);

    /* Verify all 6 subdivisions (24, 16, 12, 8, 6, 4) & 3-tier Woodblock click hierarchy */
    const uint8_t expected_steps[6] = {24u, 16u, 12u, 8u, 6u, 4u};
    const int expected_hits[6] = {4, 6, 8, 12, 16, 24};
    for (uint8_t s = 0; s < 6; ++s) {
        /* Test in both KEYS and DRUMS mode to verify focus-mode invariance */
        V31_CHECK(v31_set_focus_mode(&rig.st, (s & 1u) ? V31_FOCUS_DRUMS : V31_FOCUS_KEYS) == 1u);
        V31_CHECK(v31_on_internal_sounds_button(&rig.st, 1u) == 0u);
        rig.clear_logs();
        V31_CHECK(v31_on_key_event(&rig.st, s, 1u, 100u) == V31_ACT_SECONDARY);
        V31_CHECK(v31_on_key_event(&rig.st, s, 0u, 0u) == V31_ACT_SECONDARY);
        V31_CHECK(rig.midi.empty()); /* No piano/drum note leaked! */
        V31_CHECK(v31_on_internal_sounds_button(&rig.st, 0u) == 1u); /* Speaker toggle suppressed */
        V31_CHECK(rig.st.metro_subdiv == s);
        V31_CHECK(v31_metro_subdiv_ticks((V31Subdiv)s) == expected_steps[s]);

        /* Align to bar_tick == 0 and run one full 96-tick bar */
        while (rig.st.bar_tick != 0u) rig.tick(1);
        int hits = 0;
        int offs = 0;
        for (int t = 0; t < 96; ++t) {
            rig.clear_logs();
            rig.tick(1);
            const bool should_fire = (t % expected_steps[s]) == 0;
            int on_cnt = 0;
            for (const auto& e : rig.midi) {
                if (e.status == 0x9Fu) {
                    ++on_cnt;
                    V31_CHECK(e.targets == V31_DST_BOTH);
                    if (t == 0) {
                        V31_CHECK(e.d1 == V31_METRO_NOTE_DOWNBEAT && e.d2 == V31_METRO_VEL_DOWNBEAT);
                    } else if ((t % 24) == 0) {
                        V31_CHECK(e.d1 == V31_METRO_NOTE_BEAT && e.d2 == V31_METRO_VEL_BEAT);
                    } else {
                        V31_CHECK(e.d1 == V31_METRO_NOTE_SUBDIV && e.d2 == V31_METRO_VEL_SUBDIV);
                    }
                } else if (e.status == 0x8Fu) {
                    ++offs;
                    V31_CHECK(e.targets == V31_DST_BOTH);
                }
            }
            V31_CHECK(on_cnt == (should_fire ? 1 : 0));
            hits += on_cnt;
        }
        V31_CHECK(hits == expected_hits[s]);
        V31_CHECK(offs == expected_hits[s]); /* Every click received a clean Note Off! */
    }

    /* BPM range 40..240 clamping & phase sync preservation */
    v31_set_bpm(&rig.st, 20u);
    V31_CHECK(rig.st.bpm == V31_BPM_MIN);
    v31_set_bpm(&rig.st, 300u);
    V31_CHECK(rig.st.bpm == V31_BPM_MAX);
    const uint8_t saved_bt = rig.st.bar_tick;
    v31_adjust_bpm(&rig.st, -100);
    V31_CHECK(rig.st.bpm == 140u);
    V31_CHECK(rig.st.bar_tick == saved_bt);
    V31_CHECK(rig.st.toast_active == 1u && rig.st.toast_type == V31_TOAST_BPM);

    /* Volume 0 auto-disable, last_nonzero_vol memory across click-by-click turn-down, 0 -> nonzero auto-enable, toggle restore */
    v31_metro_set_volume(&rig.st, 72u);
    V31_CHECK(rig.st.metro_vol == 72u && rig.st.metro_last_nonzero_vol == 72u);
    V31_CHECK(v31_on_internal_sounds_button(&rig.st, 1u) == 0u);
    for (int s = 0; s < 20; ++s) {
        V31_CHECK(v31_on_encoder(&rig.st, -4) == V31_ACT_METRONOME);
    }
    V31_CHECK(v31_on_internal_sounds_button(&rig.st, 0u) == 1u);
    V31_CHECK(rig.st.metro_vol == 0u);
    V31_CHECK(rig.st.metro_user_enabled == 0u);
    V31_CHECK(rig.st.metro_last_nonzero_vol == 72u);

    /* Turning up from 0 auto-enables */
    V31_CHECK(v31_on_internal_sounds_button(&rig.st, 1u) == 0u);
    V31_CHECK(v31_on_encoder(&rig.st, 12) == V31_ACT_METRONOME);
    V31_CHECK(v31_on_internal_sounds_button(&rig.st, 0u) == 1u);
    V31_CHECK(rig.st.metro_vol == 12u && rig.st.metro_user_enabled == 1u);
    V31_CHECK(rig.st.metro_last_nonzero_vol == 12u);

    /* Turn back to 0, then toggle ON -> restores last_nonzero_vol (12) */
    v31_metro_set_volume(&rig.st, 0u);
    V31_CHECK(rig.st.metro_user_enabled == 0u);
    rig.clear_logs();
    v31_metro_toggle(&rig.st);
    V31_CHECK(rig.st.metro_user_enabled == 1u && rig.st.metro_vol == 12u);
    V31_CHECK(rig.has_midi3(0xBFu, 7u, 12u, V31_DST_BOTH));

    /* COUNT_IN temporary unmute from vol==0 + immediate post-'start'-downbeat auto-mute */
    rig.init();
    v31_metro_set_volume(&rig.st, 0u); /* metro off, last_nonzero_vol stays default 100 */
    V31_CHECK(rig.st.metro_user_enabled == 0u && rig.st.metro_vol == 0u);
    rig.tick(20); /* Move mid-bar (bar_tick == 20) */
    V31_CHECK(v31_arm_slot(&rig.st, 0u) == 1u);
    V31_CHECK(rig.st.rec_phase == V31_REC_ARMED_WAIT_BAR);
    V31_CHECK(rig.st.metro_temp_unmuted == 0u);

    /* Remainder of current bar (76 ticks): silent */
    rig.clear_logs();
    rig.tick(76);
    V31_CHECK(rig.count_status(0x9Fu) == 0);
    V31_CHECK(rig.st.bar_tick == 0u);

    /* Tick 0 of COUNT_IN: enters COUNT_IN, restores vol=100, emits Beat 1 + Beats 2..4 (4 clicks) */
    rig.clear_logs();
    rig.tick(96);
    V31_CHECK(rig.st.rec_phase == V31_REC_COUNT_IN);
    V31_CHECK(rig.st.metro_temp_unmuted == 1u);
    V31_CHECK(rig.st.metro_vol == V31_METRO_DEFAULT_VOL);
    V31_CHECK(rig.count_status(0x9Fu) == 4);

    /* Next tick (downbeat entering RECORDING): MUST emit 'start' Beat 1 click, THEN immediately mute! */
    rig.clear_logs();
    rig.tick(1);
    V31_CHECK(rig.st.rec_phase == V31_REC_RECORDING);
    V31_CHECK(rig.has_midi3(0x9Fu, V31_METRO_NOTE_DOWNBEAT, V31_METRO_VEL_DOWNBEAT, V31_DST_BOTH));
    V31_CHECK(rig.st.metro_temp_unmuted == 0u);
    V31_CHECK(v31_metro_is_audible(&rig.st) == 0u);

    /* Remaining 95 ticks of Recording Bar 1: 'start' click gets Note Off, NO Beats 2-4 clicks! */
    rig.clear_logs();
    rig.tick(95);
    V31_CHECK(rig.count_status(0x8Fu) == 1);
    V31_CHECK(rig.count_status(0x9Fu) == 0);
    v31_cancel_recording(&rig.st);

    /* Canceling during COUNT_IN immediately restores muted state */
    rig.clear_logs();
    V31_CHECK(rig.st.bar_tick == 0u);
    V31_CHECK(v31_arm_slot(&rig.st, 0u) == 1u);
    V31_CHECK(rig.st.rec_phase == V31_REC_COUNT_IN && rig.st.metro_temp_unmuted == 1u);
    rig.tick(10);
    v31_cancel_recording(&rig.st);
    V31_CHECK(rig.st.rec_phase == V31_REC_IDLE);
    V31_CHECK(rig.st.metro_temp_unmuted == 0u && v31_metro_is_audible(&rig.st) == 0u);

    /* User metronome ON prior to arming stays ON during RECORDING */
    v31_metro_toggle(&rig.st);
    V31_CHECK(rig.st.metro_user_enabled == 1u);
    while (rig.st.bar_tick != 0u) rig.tick(1);
    rig.enter_recording_at_downbeat(0u);
    rig.clear_logs();
    rig.tick(95);
    V31_CHECK(rig.count_status(0x9Fu) == 3); /* Beats 2, 3, 4 stay audible! */
    v31_cancel_recording(&rig.st);

    /* CUJ-33: Exact-rational 96-PPQN accumulator (3,000,000 / 96 == 31,250, ZERO remainder)
     * across ALL BPMs 40..240 over a full 60 s window -> 0.000% drift, 0-tick error! */
    for (uint32_t bpm = V31_BPM_MIN; bpm <= V31_BPM_MAX; bpm += 5u) {
        uint32_t acc = 0u;
        uint32_t emitted96 = 0u;
        uint32_t emitted24 = 0u;
        for (uint32_t step = 0u; step < 60000u; ++step) { /* 60,000 * 50 = 3,000,000 ticks (60 s @ 50 kHz) */
            acc += 50u * bpm;
            while (acc >= 31250u) {
                acc -= 31250u;
                if ((emitted96 & 3u) == 0u) {
                    emitted24++;
                }
                emitted96++;
            }
        }
        V31_CHECK(emitted96 == 96u * bpm);
        V31_CHECK(emitted24 == 24u * bpm);
        V31_CHECK(acc == 0u);
    }

    /* True-triplet division & swing math (64/32/16/8 @ 96-PPQN for odd div, 96/48/24/12 for even):
     * every 2-step cycle ip = 2*(D+W) divides 384 (1 bar @ 96-PPQN) with ZERO remainder! */
    static const uint8_t kSwingOffsets[5] = { 0u, 5u, 9u, 11u, 14u };
    for (uint8_t div = 0u; div < 8u; ++div) {
        const uint8_t base = static_cast<uint8_t>(((div & 1u) != 0u ? 64u : 96u) >> (div >> 1u));
        for (uint8_t si = 0u; si < 5u; ++si) {
            const uint8_t d = static_cast<uint8_t>((static_cast<uint32_t>(base) * (50u + kSwingOffsets[si])) / 100u);
            const uint8_t w = static_cast<uint8_t>(base - d);
            const uint32_t ip = static_cast<uint32_t>(d + w) * 2u;
            V31_CHECK(d >= 1u && w >= 1u);
            V31_CHECK(static_cast<uint32_t>(d + w) == base);
            V31_CHECK((384u % ip) == 0u);
        }
        /* Zero-swing bar hit count matches exact musical subdivision */
        const uint32_t expected_hits_per_bar[8] = { 4u, 6u, 8u, 12u, 16u, 24u, 32u, 48u };
        V31_CHECK((384u / base) == expected_hits_per_bar[div]);
    }

    /* CUJ-33: Synchronous step_v31_clock() -> Arp/NR dispatch on COUNT_IN -> RECORDING downbeat
     * records Beat 1 at exact start_tick == 0 and all 8 beats at [0, 24, 48, 72, 96, 120, 144, 168]. */
    rig.init();
    v31_set_focus_mode(&rig.st, V31_FOCUS_DRUMS);
    v31_on_arp_button_toggle(&rig.st); /* Drums NR ON */
    V31_CHECK(v31_arm_slot(&rig.st, 0u) == 1u);
    V31_CHECK(rig.st.rec_phase == V31_REC_COUNT_IN);
    /* Press drum key mid-COUNT_IN (tick 48), hold across COUNT_IN -> 2 bars RECORDING */
    for (uint32_t t96 = 0u; t96 < 384u + 768u + 48u; ++t96) {
        if (t96 == 192u) {
            V31_CHECK(v31_on_key_event(&rig.st, 0u, 1u, 95u) == V31_ACT_PLAYED);
        }
        if ((t96 & 3u) == 0u) {
            v31_on_clock_tick(&rig.st);
        }
        if ((t96 % 96u) == 0u) {
            v31_on_drums_nr_step(&rig.st, 0u);
        }
    }
    v31_stop_recording(&rig.st);
    V31_CHECK(rig.st.loops[0].occupied == 1u);
    V31_CHECK(rig.st.loops[0].length_ticks == 192u);
    V31_CHECK(rig.st.loops[0].count == 8u);
    for (uint16_t i = 0u; i < 8u; ++i) {
        V31_CHECK(rig.st.pool[rig.st.loops[0].start_idx + i].start_tick == i * 24u);
    }
}

/* ============================================================================
 * Suite 3: v31_looper_pool_unit_tests
 * ============================================================================ */
void v31_looper_pool_unit_tests() {
    TestRig rig;
    rig.init();

    V31_CHECK(rig.st.pool_used == 0u);
    V31_CHECK(v31_free_memory_pct(&rig.st) == 100u);

    /* Record 4 distinct 1-bar loops into slots 0, 1, 2, 3 */
    for (uint8_t s = 0; s < 4; ++s) {
        while (rig.st.bar_tick != 0u) rig.tick(1);
        rig.enter_recording_at_downbeat(s);
        for (int n = 0; n < 5; ++n) {
            v31_on_key_event(&rig.st, (uint8_t)(s * 2 + n), 1u, 100u);
            rig.tick(4);
            v31_on_key_event(&rig.st, (uint8_t)(s * 2 + n), 0u, 0u);
            rig.tick(6);
        }
        /* Elapsed is 50 >= 48 -> stops and pads to 96 ticks */
        v31_stop_recording(&rig.st);
        V31_CHECK(rig.st.loops[s].occupied == 1u);
        V31_CHECK(rig.st.loops[s].count == 5u);
        V31_CHECK(rig.st.loops[s].length_ticks == 96u);
    }
    V31_CHECK(rig.st.pool_used == 20u);
    V31_CHECK(v31_free_memory_pct(&rig.st) < 100u);

    /* Select slot 1 via NOTE REPEAT + 650ms Tier 1 (without muting), then delete via Tier 3 (4s) */
    v31_on_note_repeat_button(&rig.st, 1u);
    v31_on_pad_event(&rig.st, 1u, 1u, 100u);
    V31_CHECK(v31_on_pad_long_press(&rig.st, 1u) == V31_ACT_LOOPER); /* Tier 1: select without muting */
    v31_on_pad_event(&rig.st, 1u, 0u, 0u);
    V31_CHECK(rig.st.selected_loop == 1 && rig.st.loops[1].muted == 0u);

    /* Advance until slot 1 has an active sounding note, then hold Tier 1 -> Tier 2 -> Tier 3 delete */
    while (rig.st.loops[1].play_tick != 0u) rig.tick(1);
    rig.tick(1); /* triggers note 0 of slot 1 (dur 4 ticks) */
    v31_on_pad_event(&rig.st, 1u, 1u, 100u);
    V31_CHECK(v31_on_pad_hold_stage(&rig.st, 1u, 1u) == V31_ACT_LOOPER);
    V31_CHECK(v31_on_pad_hold_stage(&rig.st, 1u, 2u) == V31_ACT_LOOPER);
    V31_CHECK(rig.st.delete_warn_loop == 1 && v31_get_oled_screen(&rig.st) == V31_OLED_LOOPER_DELETE_WARN);
    rig.clear_logs();
    V31_CHECK(v31_on_pad_hold_stage(&rig.st, 1u, 3u) == V31_ACT_LOOPER);
    V31_CHECK(rig.st.loops[1].occupied == 0u);
    V31_CHECK(rig.st.selected_loop == -1 && rig.st.delete_warn_loop == -1);
    V31_CHECK(rig.st.pool_used == 15u);
    V31_CHECK(rig.has_midi3(0x82u, 50u, 0u, V31_DST_BOTH)); /* Active note on Ch 3 flushed! */
    v31_on_pad_event(&rig.st, 1u, 0u, 0u);
    v31_on_note_repeat_button(&rig.st, 0u);

    /* Verify slots 2 and 3 compacted down cleanly and still play their exact original pitches */
    V31_CHECK(rig.st.loops[0].start_idx == 0u);
    V31_CHECK(rig.st.loops[2].start_idx == 5u);
    V31_CHECK(rig.st.loops[3].start_idx == 10u);
    rig.clear_logs();
    rig.tick(96);
    V31_CHECK(rig.has_midi3(0x93u, 52u, 100u, V31_DST_BOTH)); /* Slot 2 -> Ch 4, key 4 = MIDI 52 */
    V31_CHECK(rig.has_midi3(0x94u, 54u, 100u, V31_DST_BOTH)); /* Slot 3 -> Ch 5, key 6 = MIDI 54 */

    /* Delete remaining loops -> 100% memory reclamation */
    v31_delete_loop(&rig.st, 0u);
    v31_delete_loop(&rig.st, 2u);
    v31_delete_loop(&rig.st, 3u);
    V31_CHECK(rig.st.pool_used == 0u);
    V31_CHECK(v31_free_memory_pct(&rig.st) == 100u);

    /* Stress test: 20 repeated record + delete cycles across rotating slots -> 0 leaks */
    for (int cyc = 0; cyc < 20; ++cyc) {
        const uint8_t s = (uint8_t)(cyc % 8);
        if (rig.st.loops[s].occupied) v31_delete_loop(&rig.st, s);
        while (rig.st.bar_tick != 0u) rig.tick(1);
        rig.enter_recording_at_downbeat(s);
        for (int k = 0; k < 10; ++k) {
            v31_on_key_event(&rig.st, (uint8_t)(k % 12), 1u, 90u);
            rig.tick(5);
            v31_on_key_event(&rig.st, (uint8_t)(k % 12), 0u, 0u);
        }
        v31_stop_recording(&rig.st);
        V31_CHECK(rig.st.loops[s].occupied == 1u && rig.st.loops[s].count == 10u);
    }
    for (uint8_t s = 0; s < 8; ++s) v31_delete_loop(&rig.st, s);
    V31_CHECK(rig.st.pool_used == 0u && v31_free_memory_pct(&rig.st) == 100u);

    /* 0% memory-full auto-finalize Case A: >= 0.5 bar with held note open */
    rig.init();
    rig.enter_recording_at_downbeat(0u);
    /* Hold note 48 open at tick 0 */
    v31_on_key_event(&rig.st, 0u, 1u, 100u);
    rig.tick(50); /* elapsed == 50 >= 48 */
    /* Fill remaining slots up to V31_MAX_NOTES - 1 */
    while (rig.st.pool_used < V31_MAX_NOTES - 1u) {
        v31_on_key_event(&rig.st, 2u, 1u, 80u);
        v31_on_key_event(&rig.st, 2u, 0u, 0u);
    }
    V31_CHECK(v31_free_memory_pct(&rig.st) == 1u);
    /* Next note hits exact 0% free -> immediate auto-finalize! */
    v31_on_key_event(&rig.st, 4u, 1u, 110u);
    V31_CHECK(rig.st.rec_phase == V31_REC_IDLE);
    V31_CHECK(rig.st.loops[0].occupied == 1u);
    V31_CHECK(rig.st.loops[0].length_ticks == 96u);
    V31_CHECK(rig.st.pool_used == V31_MAX_NOTES);
    V31_CHECK(v31_free_memory_pct(&rig.st) == 0u);
    /* Verify held note 0 (MIDI 48) was closed cleanly in-place (dur == 50, NOT 0xFFFF!) */
    V31_CHECK(rig.st.pool[0].note == 48u && rig.st.pool[0].dur_ticks == 50u);
    /* Verify last note (MIDI 52) also closed cleanly (dur == 1) */
    V31_CHECK(rig.st.pool[V31_MAX_NOTES - 1u].note == 52u);
    V31_CHECK(rig.st.pool[V31_MAX_NOTES - 1u].dur_ticks == 1u);

    /* 0% memory-full Case B: Bar-1 < 0.5 bar discards cleanly */
    rig.init();
    rig.enter_recording_at_downbeat(0u);
    rig.tick(20); /* < 48 */
    for (uint32_t i = 0; i < V31_MAX_NOTES; ++i) {
        v31_on_key_event(&rig.st, 1u, 1u, 80u);
        v31_on_key_event(&rig.st, 1u, 0u, 0u);
    }
    V31_CHECK(rig.st.rec_phase == V31_REC_IDLE);
    V31_CHECK(rig.st.loops[0].occupied == 0u);
    V31_CHECK(rig.st.pool_used == 0u && v31_free_memory_pct(&rig.st) == 100u);

    /* 0% memory-full Case C: Bar-2 < 0.5 bar trims to 96 ticks and frees trailing notes */
    rig.init();
    rig.enter_recording_at_downbeat(0u);
    v31_on_key_event(&rig.st, 0u, 1u, 100u); /* tick 0 (kept) */
    rig.tick(110); /* 1 bar + 14 ticks (bar_rem = 14 < 48) */
    for (uint32_t i = 1; i < V31_MAX_NOTES; ++i) {
        v31_on_key_event(&rig.st, 2u, 1u, 80u);
        v31_on_key_event(&rig.st, 2u, 0u, 0u);
    }
    V31_CHECK(rig.st.rec_phase == V31_REC_IDLE);
    V31_CHECK(rig.st.loops[0].occupied == 1u);
    V31_CHECK(rig.st.loops[0].length_ticks == 96u);
    V31_CHECK(rig.st.loops[0].count == 1u); /* Trailing 1399 notes discarded & reclaimed! */
    V31_CHECK(rig.st.pool_used == 1u);
    V31_CHECK(rig.st.pool[0].dur_ticks == 95u); /* Clamped to 96u then auto-trimmed to 95u for clean wrap (#5) */

    /* Regression: v31_delete_loop() called mid-RECORDING compacts pool & shifts rec_start_idx cleanly */
    rig.init();
    rig.enter_recording_at_downbeat(0u);
    for (int i = 0; i < 4; ++i) {
        v31_on_key_event(&rig.st, (uint8_t)i, 1u, 100u);
        rig.tick(15);
        v31_on_key_event(&rig.st, (uint8_t)i, 0u, 0u);
    }
    v31_stop_recording(&rig.st);
    V31_CHECK(rig.st.loops[0].occupied == 1u && rig.st.loops[0].count == 4u && rig.st.pool_used == 4u);

    while (rig.st.bar_tick != 0u) rig.tick(1);
    rig.enter_recording_at_downbeat(1u);
    V31_CHECK(rig.st.rec_start_idx == 4u);
    v31_on_key_event(&rig.st, 12u, 1u, 111u); /* MIDI 60 */
    rig.tick(30);
    v31_on_key_event(&rig.st, 12u, 0u, 0u);
    /* Delete slot 0 mid-RECORDING -> must shift rec_start_idx from 4 to 0! */
    v31_delete_loop(&rig.st, 0u);
    V31_CHECK(rig.st.rec_start_idx == 0u && rig.st.pool_used == 1u);
    rig.tick(30);
    v31_on_key_event(&rig.st, 16u, 1u, 120u); /* MIDI 64 at tick 60 */
    rig.tick(10);
    v31_on_key_event(&rig.st, 16u, 0u, 0u);
    v31_stop_recording(&rig.st);
    V31_CHECK(rig.st.loops[1].occupied == 1u && rig.st.loops[1].start_idx == 0u && rig.st.loops[1].count == 2u);
    V31_CHECK(rig.st.pool[0].note == 60u && rig.st.pool[0].vel == 111u && rig.st.pool[0].dur_ticks == 30u);
    V31_CHECK(rig.st.pool[1].note == 64u && rig.st.pool[1].vel == 120u && rig.st.pool[1].start_tick == 60u);

    /* Regression: 0% memory-full hitting mid-Chord-Pad (only 1 or 2 slots remaining) */
    for (uint16_t rem : {uint16_t{1u}, uint16_t{2u}}) {
        rig.init();
        V31_CHECK(v31_set_focus_mode(&rig.st, V31_FOCUS_DRUMS) == 1u);
        rig.enter_recording_at_downbeat(0u);
        /* Pre-fill pool up to V31_MAX_NOTES - rem, keeping recording locked to MELODIC */
        v31_on_pad_event(&rig.st, 0u, 1u, 100u);
        v31_on_pad_event(&rig.st, 0u, 0u, 0u);
        rig.tick(50); /* >= 48 ticks */
        while (rig.st.pool_used < (uint16_t)(V31_MAX_NOTES - rem)) {
            rig.st.pool[rig.st.pool_used] = {10u, 5u, 60u, 80u};
            rig.st.pool_used++;
            rig.st.rec_count++;
        }
        /* Press Chord Pad (3 notes) with only 1 or 2 slots left -> auto-finalizes safely at exact 1400 */
        V31_CHECK(v31_on_pad_event(&rig.st, 1u, 1u, 105u) == V31_ACT_PLAYED);
        V31_CHECK(rig.st.rec_phase == V31_REC_IDLE);
        V31_CHECK(rig.st.pool_used == V31_MAX_NOTES);
        V31_CHECK(rig.st.loops[0].occupied == 1u && rig.st.loops[0].length_ticks == 96u);
        v31_on_pad_event(&rig.st, 1u, 0u, 0u);
    }
}

/* ============================================================================
 * Suite 4: v31_looper_quant_and_long_note_tests
 * ============================================================================ */
void v31_looper_quant_and_long_note_tests() {
    TestRig rig;
    rig.init();

    /* 1. Bar-1 < 0.5 bar (47 ticks) -> discard & leave slot empty */
    rig.enter_recording_at_downbeat(0u);
    v31_on_key_event(&rig.st, 0u, 1u, 100u);
    rig.tick(47);
    v31_on_key_event(&rig.st, 0u, 0u, 0u);
    v31_stop_recording(&rig.st);
    V31_CHECK(rig.st.loops[0].occupied == 0u && rig.st.pool_used == 0u);

    /* 2. Zero notes captured even after 2 full bars -> discard */
    while (rig.st.bar_tick != 0u) rig.tick(1);
    rig.enter_recording_at_downbeat(0u);
    rig.tick(192);
    v31_stop_recording(&rig.st);
    V31_CHECK(rig.st.loops[0].occupied == 0u);

    /* 3. Exact 0.5 bar boundary (48 ticks) -> pads to 96 ticks (1 full bar) */
    while (rig.st.bar_tick != 0u) rig.tick(1);
    rig.enter_recording_at_downbeat(0u);
    v31_on_key_event(&rig.st, 0u, 1u, 100u);
    rig.tick(10);
    v31_on_key_event(&rig.st, 0u, 0u, 0u);
    rig.tick(38); /* elapsed == 48 exact */
    v31_stop_recording(&rig.st);
    V31_CHECK(rig.st.loops[0].occupied == 1u && rig.st.loops[0].length_ticks == 96u);
    v31_delete_loop(&rig.st, 0u);

    /* 4. 3.4 bars (3*96 + 38 = 326 ticks) -> trim to 3 bars (288 ticks), clamp spanning note, drop trailing */
    while (rig.st.bar_tick != 0u) rig.tick(1);
    rig.enter_recording_at_downbeat(0u);
    v31_on_key_event(&rig.st, 0u, 1u, 100u); /* tick 0 -> held across 288 cut! */
    rig.tick(300);
    v31_on_key_event(&rig.st, 4u, 1u, 90u); /* tick 300 >= 288 -> must be dropped! */
    rig.tick(26); /* elapsed = 326 = 3*96 + 38 */
    v31_stop_recording(&rig.st);
    v31_on_key_event(&rig.st, 0u, 0u, 0u);
    v31_on_key_event(&rig.st, 4u, 0u, 0u);
    V31_CHECK(rig.st.loops[0].occupied == 1u);
    V31_CHECK(rig.st.loops[0].length_ticks == 288u);
    V31_CHECK(rig.st.loops[0].count == 1u);
    V31_CHECK(rig.st.pool[0].start_tick == 0u && rig.st.pool[0].dur_ticks == 287u); /* #5 clean 1t wrap gap */
    V31_CHECK((rig.st.loops[0].play_tick % 96u) == rig.st.bar_tick); /* Phase locked! */
    v31_delete_loop(&rig.st, 0u);

    /* 5. 3.8 bars (3*96 + 77 = 365 ticks) -> immediate stop + silence pad 366..383 to 384 ticks */
    while (rig.st.bar_tick != 0u) rig.tick(1);
    rig.enter_recording_at_downbeat(0u);
    v31_on_key_event(&rig.st, 0u, 1u, 100u); /* tick 0, dur 10 */
    rig.tick(10);
    v31_on_key_event(&rig.st, 0u, 0u, 0u);
    rig.tick(340); /* tick 350: press held note */
    v31_on_key_event(&rig.st, 7u, 1u, 95u);
    rig.tick(15); /* elapsed = 365 (3*96 + 77 >= 48) */
    v31_stop_recording(&rig.st);
    v31_on_key_event(&rig.st, 7u, 0u, 0u);
    V31_CHECK(rig.st.loops[0].occupied == 1u);
    V31_CHECK(rig.st.loops[0].length_ticks == 384u);
    V31_CHECK(rig.st.loops[0].play_tick == 366u);
    V31_CHECK(rig.st.pool[1].start_tick == 350u && rig.st.pool[1].dur_ticks == 15u);

    /* Verify silence during padded remainder (ticks 366..383 = 18 ticks) */
    rig.clear_logs();
    rig.tick(18);
    V31_CHECK(rig.count_status(0x91u) == 0);
    V31_CHECK(rig.st.loops[0].play_tick == 0u && rig.st.bar_tick == 0u);

    /* Next tick (Bar 5 downbeat) seamlessly plays tick 0 of Loop 1 on Ch 2! */
    rig.clear_logs();
    rig.tick(1);
    V31_CHECK(rig.has_midi3(0x91u, 48u, 100u, V31_DST_BOTH));

    /* 6. Sustained note wrapping across loop boundary & mute/delete clean Note Off flush */
    rig.init();
    /* Construct 96-tick loop with note starting at tick 80, dur 30 -> Note Off at tick 14 */
    rig.st.pool[0] = {80u, 30u, 60u, 110u};
    rig.st.pool_used = 1u;
    rig.st.loops[0].occupied = 1u;
    rig.st.loops[0].start_idx = 0u;
    rig.st.loops[0].count = 1u;
    rig.st.loops[0].length_ticks = 96u;
    rig.st.loops[0].play_tick = 0u;
    rig.st.loops[0].kind = V31_KIND_MELODIC;
    rig.st.loops[0].volume = 100u;

    rig.tick(80);
    rig.clear_logs();
    rig.tick(1); /* tick 80 -> Note On */
    V31_CHECK(rig.has_midi3(0x91u, 60u, 110u, V31_DST_BOTH));
    rig.clear_logs();
    rig.tick(29); /* ticks 81..95, 0..13 -> still sustaining across loop wrap! */
    V31_CHECK(rig.count_status(0x81u) == 0);
    rig.tick(1); /* tick 14 -> exact Note Off! */
    V31_CHECK(rig.has_midi3(0x81u, 60u, 0u, V31_DST_BOTH));

    /* Mute mid-sustain flushes Note Off immediately */
    while (rig.st.loops[0].play_tick != 80u) rig.tick(1);
    rig.tick(1); /* Note On at 80 */
    rig.tick(5); /* sustaining */
    rig.clear_logs();
    v31_loop_set_muted(&rig.st, 0u, 1u);
    V31_CHECK(rig.has_midi3(0x81u, 60u, 0u, V31_DST_BOTH));

    /* 7. Mixed arbitrary tick lengths (72 vs 96 vs 288) stay BPM-synced independently */
    rig.init();
    const uint16_t lens[3] = {72u, 96u, 288u};
    for (uint8_t s = 0; s < 3; ++s) {
        rig.st.pool[s] = {0u, 4u, (uint8_t)(60u + s), 100u};
        rig.st.loops[s].occupied = 1u;
        rig.st.loops[s].start_idx = s;
        rig.st.loops[s].count = 1u;
        rig.st.loops[s].length_ticks = lens[s];
        rig.st.loops[s].play_tick = 0u;
        rig.st.loops[s].kind = V31_KIND_MELODIC;
        rig.st.loops[s].volume = 100u;
    }
    rig.st.pool_used = 3u;
    int trig_cnt[3] = {0, 0, 0};
    /* Run LCM(72, 96, 288) = 288 ticks * 2 = 576 ticks, changing BPM mid-way */
    for (int t = 0; t < 576; ++t) {
        if (t == 150) v31_set_bpm(&rig.st, 180u);
        if (t == 350) v31_set_bpm(&rig.st, 75u);
        rig.clear_logs();
        rig.tick(1);
        for (uint8_t s = 0; s < 3; ++s) {
            const bool expect = (t % lens[s]) == 0;
            const bool got = rig.has_midi3((uint8_t)(0x90u | (V31_CH_LOOP_BASE + s)), (uint8_t)(60u + s), 100u);
            V31_CHECK(got == expect);
            if (got) ++trig_cnt[s];
        }
    }
    V31_CHECK(trig_cnt[0] == 8 && trig_cnt[1] == 6 && trig_cnt[2] == 2);

    /* 8. Opposite-surface lockout & KEYS/DRUMS switch block during RECORDING */
    rig.init();
    rig.enter_recording_at_downbeat(0u);
    /* Focus switch blocked during RECORDING */
    V31_CHECK(v31_set_focus_mode(&rig.st, V31_FOCUS_DRUMS) == 0u);
    V31_CHECK(rig.st.focus_mode == V31_FOCUS_KEYS);
    /* KEYS mode: first key locks MELODIC -> drum pads blocked */
    V31_CHECK(v31_on_key_event(&rig.st, 0u, 1u, 100u) == V31_ACT_PLAYED);
    V31_CHECK(rig.st.rec_kind == V31_KIND_MELODIC);
    rig.clear_logs();
    V31_CHECK(v31_on_pad_event(&rig.st, 0u, 1u, 100u) == V31_ACT_BLOCKED);
    V31_CHECK(rig.midi.empty()); /* Neither sounded live nor recorded! */
    V31_CHECK(rig.st.rec_count == 1u);
    v31_cancel_recording(&rig.st);
    v31_on_key_event(&rig.st, 0u, 0u, 0u);
    /* Re-enabled after cancel */
    V31_CHECK(v31_on_pad_event(&rig.st, 0u, 1u, 100u) == V31_ACT_PLAYED);
    v31_on_pad_event(&rig.st, 0u, 0u, 0u);

    /* DRUMS mode: first drum key locks DRUMS -> Chord Pads blocked, focus switch to KEYS blocked */
    V31_CHECK(v31_set_focus_mode(&rig.st, V31_FOCUS_DRUMS) == 1u);
    while (rig.st.bar_tick != 0u) rig.tick(1);
    rig.enter_recording_at_downbeat(0u);
    V31_CHECK(v31_set_focus_mode(&rig.st, V31_FOCUS_KEYS) == 0u);
    V31_CHECK(v31_on_key_event(&rig.st, 0u, 1u, 100u) == V31_ACT_PLAYED); /* MIDI 36 on Ch 10 */
    V31_CHECK(rig.st.rec_kind == V31_KIND_DRUMS);
    rig.clear_logs();
    V31_CHECK(v31_on_pad_event(&rig.st, 0u, 1u, 100u) == V31_ACT_BLOCKED); /* Chord Pad disabled! */
    V31_CHECK(rig.midi.empty());
    v31_cancel_recording(&rig.st);
    v31_on_key_event(&rig.st, 0u, 0u, 0u);

    /* DRUMS mode: first Chord Pad locks MELODIC -> drum keys blocked */
    while (rig.st.bar_tick != 0u) rig.tick(1);
    rig.enter_recording_at_downbeat(0u);
    V31_CHECK(v31_on_pad_event(&rig.st, 0u, 1u, 100u) == V31_ACT_PLAYED); /* 3 triad notes */
    V31_CHECK(rig.st.rec_kind == V31_KIND_MELODIC && rig.st.rec_count == 3u);
    rig.clear_logs();
    V31_CHECK(v31_on_key_event(&rig.st, 0u, 1u, 100u) == V31_ACT_BLOCKED); /* Drum keys disabled! */
    V31_CHECK(rig.midi.empty());
    v31_cancel_recording(&rig.st);
    v31_on_pad_event(&rig.st, 0u, 0u, 0u);

    /* 9. Arming chord edge guard: releasing NOTE REPEAT does NOT cancel newly armed loop */
    rig.init();
    rig.tick(10); /* mid-bar */
    v31_on_note_repeat_button(&rig.st, 1u);
    v31_on_pad_event(&rig.st, 0u, 1u, 100u);
    V31_CHECK(rig.st.rec_phase == V31_REC_ARMED_WAIT_BAR);
    v31_on_pad_event(&rig.st, 0u, 0u, 0u);
    v31_on_note_repeat_button(&rig.st, 0u); /* Release of arming chord -> MUST NOT cancel! */
    V31_CHECK(rig.st.rec_phase == V31_REC_ARMED_WAIT_BAR);
    /* Subsequent press cancels */
    v31_on_note_repeat_button(&rig.st, 1u);
    V31_CHECK(rig.st.rec_phase == V31_REC_IDLE);
    v31_on_note_repeat_button(&rig.st, 0u);

    /* 10. Regression: V31_MAX_LOOP_TICKS auto-finalize Beat-1 wrap & phase lock */
    rig.init();
    rig.enter_recording_at_downbeat(0u);
    v31_on_key_event(&rig.st, 0u, 1u, 100u); /* Beat 1 note (start_tick = 0, MIDI 48) */
    rig.tick(10);
    v31_on_key_event(&rig.st, 0u, 0u, 0u);
    /* Fast-forward to last tick before V31_MAX_LOOP_TICKS (bar_tick == 0 on wrap tick) */
    rig.st.rec_ticks = V31_MAX_LOOP_TICKS - 1u;
    rig.st.bar_tick = 0u;
    rig.clear_logs();
    rig.tick(1); /* rec_ticks hits V31_MAX_LOOP_TICKS -> auto-finalizes AND fires Beat 1 on t==0! */
    V31_CHECK(rig.st.rec_phase == V31_REC_IDLE);
    V31_CHECK(rig.st.loops[0].occupied == 1u && rig.st.loops[0].length_ticks == V31_MAX_LOOP_TICKS);
    V31_CHECK(rig.has_midi3(0x91u, 48u, 100u, V31_DST_BOTH)); /* Beat 1 fired immediately on wrap! */
    V31_CHECK(rig.st.loops[0].play_tick == 1u && rig.st.bar_tick == 1u); /* Exact phase lock! */

    /* 11. Regression: Bar-2+ trim where ALL notes are in discarded trailing partial bar -> discard */
    rig.init();
    rig.enter_recording_at_downbeat(0u);
    rig.tick(100); /* 1 full bar + 4 ticks */
    v31_on_key_event(&rig.st, 0u, 1u, 100u); /* start_tick = 100 >= 96 */
    rig.tick(10); /* elapsed = 110 (bar_rem = 14 < 48 -> trim to 96) */
    v31_on_key_event(&rig.st, 0u, 0u, 0u);
    v31_stop_recording(&rig.st);
    V31_CHECK(rig.st.loops[0].occupied == 0u && rig.st.pool_used == 0u);

    /* 12. Regression: v31_loop_tick_slot same-pitch early re-trigger, >12 polyphony steal, full-loop wrap */
    rig.init();
    /* Case A: Same-pitch early re-trigger (tick 0 dur 20, tick 10 dur 10) -> Note Off strictly before Note On */
    rig.st.pool[0] = {0u, 20u, 60u, 100u};
    rig.st.pool[1] = {10u, 10u, 60u, 110u};
    rig.st.pool_used = 2u;
    rig.st.loops[0].occupied = 1u;
    rig.st.loops[0].start_idx = 0u;
    rig.st.loops[0].count = 2u;
    rig.st.loops[0].length_ticks = 96u;
    rig.st.loops[0].play_tick = 0u;
    rig.st.loops[0].kind = V31_KIND_MELODIC;
    rig.tick(10);
    rig.clear_logs();
    rig.tick(1); /* tick 10: must emit 0x81 60 BEFORE 0x91 60 */
    int off_idx = -1, on_idx = -1;
    for (int i = 0; i < (int)rig.midi.size(); ++i) {
        if (rig.midi[i].status == 0x81u && rig.midi[i].d1 == 60u && off_idx < 0) off_idx = i;
        if (rig.midi[i].status == 0x91u && rig.midi[i].d1 == 60u && on_idx < 0) on_idx = i;
    }
    V31_CHECK(off_idx >= 0 && on_idx > off_idx);

    /* Case B: > 12-voice polyphony stealing (steals shortest remaining voice with Note Off first) */
    rig.init();
    for (uint8_t i = 0; i < 13u; ++i) {
        /* Note 48+i: voice 5 has shortest remaining dur (5 ticks), others have 40+i */
        uint16_t dur = (i == 5u) ? 5u : (uint16_t)(40u + i);
        rig.st.pool[i] = {0u, dur, (uint8_t)(48u + i), 100u};
    }
    rig.st.pool_used = 13u;
    rig.st.loops[0].occupied = 1u;
    rig.st.loops[0].count = 13u;
    rig.st.loops[0].length_ticks = 96u;
    rig.st.loops[0].kind = V31_KIND_MELODIC;
    rig.clear_logs();
    rig.tick(1); /* tick 0: triggers 13 notes on 12-voice table -> steals voice 5 (note 53)! */
    V31_CHECK(rig.count_status(0x91u) == 13);
    V31_CHECK(rig.has_midi3(0x81u, 53u, 0u, V31_DST_BOTH)); /* Shortest voice cleanly stolen! */

    /* Case C: dur == length_ticks full-loop wrap -> clean Note Off before fresh Note On */
    rig.init();
    rig.st.pool[0] = {0u, 96u, 64u, 99u};
    rig.st.pool_used = 1u;
    rig.st.loops[0].occupied = 1u;
    rig.st.loops[0].count = 1u;
    rig.st.loops[0].length_ticks = 96u;
    rig.st.loops[0].kind = V31_KIND_MELODIC;
    rig.tick(96); /* ticks 0..95 */
    rig.clear_logs();
    rig.tick(1); /* wrap tick 0 -> Note Off for prior pass, then Note On for new pass */
    off_idx = -1;
    on_idx = -1;
    for (int i = 0; i < (int)rig.midi.size(); ++i) {
        if (rig.midi[i].status == 0x81u && rig.midi[i].d1 == 64u && off_idx < 0) off_idx = i;
        if (rig.midi[i].status == 0x91u && rig.midi[i].d1 == 64u && on_idx < 0) on_idx = i;
    }
    V31_CHECK(off_idx >= 0 && on_idx > off_idx);

    /* 13. Regression: PADS A/B + Key audition blocked while locked to DRUMS recording */
    rig.init();
    V31_CHECK(v31_set_focus_mode(&rig.st, V31_FOCUS_DRUMS) == 1u);
    rig.enter_recording_at_downbeat(0u);
    V31_CHECK(v31_on_key_event(&rig.st, 0u, 1u, 100u) == V31_ACT_PLAYED); /* locks DRUMS */
    V31_CHECK(rig.st.rec_kind == V31_KIND_DRUMS);
    v31_on_pads_ab_button(&rig.st, 1u);
    rig.clear_logs();
    V31_CHECK(v31_on_key_event(&rig.st, 4u, 1u, 100u) == V31_ACT_BLOCKED);
    V31_CHECK(rig.midi.empty()); /* Zero Ch 1 audition leak during drum recording! */
    v31_on_pads_ab_button(&rig.st, 0u);
    v31_cancel_recording(&rig.st);
}

/* ============================================================================
 * Suite 5: v31_fx_snapshot_and_led_tests
 * ============================================================================ */
void v31_fx_snapshot_and_led_tests() {
    TestRig rig;
    rig.init();

    /* 1. 6-FX snapshot capture & per-channel Ch 2..9 isolation + GS SAM-only / MIDI SAM+USB */
    const uint8_t fx1[6] = {90u, 80u, 45u, 30u, 55u, 70u};
    const uint8_t fx2[6] = {20u, 15u, 110u, 95u, 12u, 120u};
    v31_set_live_melodic_program(&rig.st, 42u);
    for (int f = 0; f < 6; ++f) v31_set_live_fx(&rig.st, (V31FxIndex)f, fx1[f]);

    rig.enter_recording_at_downbeat(0u);
    v31_on_key_event(&rig.st, 0u, 1u, 100u);
    /* Move live knobs mid-recording -> MUST NOT overwrite Loop 1's start snapshot! */
    for (int f = 0; f < 6; ++f) v31_set_live_fx(&rig.st, (V31FxIndex)f, fx2[f]);
    v31_set_live_melodic_program(&rig.st, 99u);
    rig.tick(50);
    v31_on_key_event(&rig.st, 0u, 0u, 0u);
    rig.clear_logs();
    v31_stop_recording(&rig.st);

    /* Loop 1 (slot 0 -> Ch 2, ch=1): GS melodic (0) to SAM only; PC 42 + fx1 + CC7=100 to BOTH */
    V31_CHECK(V31_LOOP_DEFAULT_VOL == 100u);
    V31_CHECK(rig.gs_parts.size() == 1u && rig.gs_parts[0].midi_ch == 1u && rig.gs_parts[0].is_drum == 0u);
    V31_CHECK(rig.has_midi2(0xC1u, 42u, V31_DST_BOTH));
    for (int f = 0; f < 6; ++f) {
        V31_CHECK(rig.has_midi3(0xB1u, v31_fx_cc_number((V31FxIndex)f), fx1[f], V31_DST_BOTH));
    }
    V31_CHECK(rig.has_midi3(0xB1u, 7u, 100u, V31_DST_BOTH));

    /* Record Drum loop into slot 1 (Ch 3, ch=2) using kit 4 (GS PC 25):
     * First verify default drums_fx == GS Rhythm neutral {64,64,40,0,64,64}, then customize drums_fx
     * and verify drum loop snapshots drums_fx at rec start (ignoring mid-rec changes and live_fx)! */
    const uint8_t kDrumNeutral[6] = {64u, 64u, 40u, 0u, 64u, 64u};
    for (int f = 0; f < 6; ++f) {
        V31_CHECK(v31_drum_neutral_fx((V31FxIndex)f) == kDrumNeutral[f]);
        V31_CHECK(rig.st.drums_fx[f] == kDrumNeutral[f]);
    }
    const uint8_t drum_fx_custom[6] = {105u, 28u, 77u, 19u, 50u, 88u};
    for (int f = 0; f < 6; ++f) v31_set_drums_fx(&rig.st, (V31FxIndex)f, drum_fx_custom[f]);
    v31_set_live_drum_kit(&rig.st, 4u);
    while (rig.st.bar_tick != 0u) rig.tick(1);
    rig.enter_recording_at_downbeat(1u);
    v31_on_pad_event(&rig.st, 0u, 1u, 110u);
    /* Mutate drums_fx mid-recording -> MUST NOT overwrite Loop 2's start snapshot! */
    for (int f = 0; f < 6; ++f) v31_set_drums_fx(&rig.st, (V31FxIndex)f, (uint8_t)(10u + f));
    rig.tick(50);
    v31_on_pad_event(&rig.st, 0u, 0u, 0u);
    rig.clear_logs();
    v31_stop_recording(&rig.st);
    V31_CHECK(rig.gs_parts.size() == 1u && rig.gs_parts[0].midi_ch == 2u && rig.gs_parts[0].is_drum == 1u);
    V31_CHECK(rig.has_midi2(0xC2u, 25u, V31_DST_BOTH)); /* Kit 4 -> GS PC 25 */
    for (int f = 0; f < 6; ++f) {
        V31_CHECK(rig.st.loops[1].fx[f] == drum_fx_custom[f]);
        V31_CHECK(rig.has_midi3(0xB2u, v31_fx_cc_number((V31FxIndex)f), drum_fx_custom[f], V31_DST_BOTH));
    }
    V31_CHECK(rig.has_midi3(0xB2u, 7u, 100u, V31_DST_BOTH));

    /* Drum kit clamp >= 10 -> kit 9 (PC 127) */
    V31_CHECK(v31_drum_kit_pc(9u) == 127u && v31_drum_kit_pc(15u) == 127u);

    /* 2. Quick-record scans 0..7 in order in BOTH press & release orders */
    /* 2a. FL -> NR -> rel NR -> rel FL */
    v31_on_full_level_button(&rig.st, 1u);
    V31_CHECK(v31_on_note_repeat_button(&rig.st, 1u) == V31_ACT_LOOPER);
    V31_CHECK(rig.st.rec_phase != V31_REC_IDLE && rig.st.rec_slot == 2u); /* Slots 0,1 busy -> picks 2! */
    v31_on_note_repeat_button(&rig.st, 0u);
    V31_CHECK(v31_on_full_level_button(&rig.st, 0u) == 1u); /* FL toggle suppressed */
    V31_CHECK(rig.st.rec_phase != V31_REC_IDLE);
    v31_cancel_recording(&rig.st);

    /* 2b. NR -> FL -> rel FL -> rel NR */
    v31_on_note_repeat_button(&rig.st, 1u);
    V31_CHECK(v31_on_full_level_button(&rig.st, 1u) == 0u);
    V31_CHECK(rig.st.rec_phase != V31_REC_IDLE && rig.st.rec_slot == 2u);
    V31_CHECK(rig.st.nr_consumed == 1u && rig.st.fl_shift_suppress == 1u);
    V31_CHECK(v31_on_full_level_button(&rig.st, 0u) == 1u); /* FL toggle suppressed! */
    v31_on_note_repeat_button(&rig.st, 0u);
    V31_CHECK(rig.st.rec_phase != V31_REC_IDLE); /* Releasing NR did NOT cancel armed slot! */
    v31_cancel_recording(&rig.st);

    /* 2c. NR -> FL -> rel NR -> rel FL */
    v31_on_note_repeat_button(&rig.st, 1u);
    v31_on_full_level_button(&rig.st, 1u);
    V31_CHECK(rig.st.rec_phase != V31_REC_IDLE && rig.st.rec_slot == 2u);
    v31_on_note_repeat_button(&rig.st, 0u);
    V31_CHECK(rig.st.rec_phase != V31_REC_IDLE);
    V31_CHECK(v31_on_full_level_button(&rig.st, 0u) == 1u); /* FL toggle still suppressed! */
    v31_cancel_recording(&rig.st);

    /* Occupy all 8 slots -> BOTH FL + NR and NR + FL set LOOPS_FULL toast & suppress FL release toggle */
    for (uint8_t s = 2; s < 8; ++s) {
        rig.st.loops[s].occupied = 1u;
        rig.st.loops[s].length_ticks = 96u;
    }
    v31_on_full_level_button(&rig.st, 1u);
    v31_on_note_repeat_button(&rig.st, 1u);
    V31_CHECK(rig.st.rec_phase == V31_REC_IDLE);
    V31_CHECK(rig.st.toast_active == 1u && rig.st.toast_type == V31_TOAST_LOOPS_FULL);
    V31_CHECK(v31_get_oled_screen(&rig.st) == V31_OLED_TOAST);
    v31_on_note_repeat_button(&rig.st, 0u);
    V31_CHECK(v31_on_full_level_button(&rig.st, 0u) == 1u);
    V31_CHECK(rig.st.toast_active == 1u && rig.st.toast_type == V31_TOAST_LOOPS_FULL); /* Persists after release */
    v31_clear_toast(&rig.st);
    v31_on_note_repeat_button(&rig.st, 1u);
    v31_on_full_level_button(&rig.st, 1u);
    V31_CHECK(rig.st.rec_phase == V31_REC_IDLE);
    V31_CHECK(rig.st.toast_active == 1u && rig.st.toast_type == V31_TOAST_LOOPS_FULL);
    V31_CHECK(v31_get_oled_screen(&rig.st) == V31_OLED_TOAST);
    V31_CHECK(v31_on_full_level_button(&rig.st, 0u) == 1u);
    v31_on_note_repeat_button(&rig.st, 0u);
    V31_CHECK(rig.st.toast_active == 1u && rig.st.toast_type == V31_TOAST_LOOPS_FULL);
    v31_clear_toast(&rig.st);
    for (uint8_t s = 2; s < 8; ++s) rig.st.loops[s].occupied = 0u;

    /* 3. Pad LEDs, solid LED 13 hold, 3-tier pad hold, FAVORITES yield, FULL LEVEL yield */
    uint8_t leds[8]{};
    V31_CHECK(v31_get_pad_leds(&rig.st, 1u, leds) == V31_PAD_LED_STOCK);
    V31_CHECK(v31_get_note_repeat_led(&rig.st, 1u) == V31_LED_OFF);
    V31_CHECK(v31_get_oled_screen(&rig.st) == V31_OLED_STOCK || v31_get_oled_screen(&rig.st) == V31_OLED_TOAST);
    v31_clear_toast(&rig.st);
    V31_CHECK(v31_get_oled_screen(&rig.st) == V31_OLED_STOCK);

    /* Hold NOTE REPEAT idle -> Looper pad LEDs & overview OLED & SOLID BRIGHT LED 13 */
    v31_on_note_repeat_button(&rig.st, 1u);
    V31_CHECK(v31_get_oled_screen(&rig.st) == V31_OLED_LOOPER_OVERVIEW);
    V31_CHECK(v31_get_note_repeat_led(&rig.st, 1u) == V31_LED_BRIGHT);
    V31_CHECK(v31_get_note_repeat_led(&rig.st, 0u) == V31_LED_BRIGHT); /* Solid bright when idle! */
    V31_CHECK(v31_get_pad_leds(&rig.st, 1u, leds) == V31_PAD_LED_LOOPER);
    V31_CHECK(leds[0] == V31_LED_BRIGHT && leds[1] == V31_LED_BRIGHT && leds[2] == V31_LED_OFF);

    /* Short tap PAD 1 (< 650 ms) -> toggles mute AND selects slot 0 (muted: blink 5 <-> 0, OLED = SELECTED) */
    v31_on_pad_event(&rig.st, 0u, 1u, 100u);
    v31_on_pad_event(&rig.st, 0u, 0u, 0u);
    V31_CHECK(rig.st.selected_loop == 0 && rig.st.loops[0].muted == 1u);
    V31_CHECK(v31_get_oled_screen(&rig.st) == V31_OLED_LOOPER_SELECTED);
    V31_CHECK(v31_get_pad_leds(&rig.st, 1u, leds) == V31_PAD_LED_LOOPER && leds[0] == V31_LED_DIM);
    V31_CHECK(v31_get_pad_leds(&rig.st, 0u, leds) == V31_PAD_LED_LOOPER && leds[0] == V31_LED_OFF);

    /* Second short tap PAD 1 -> unmutes AND stays selected (unmuted: blink 32 <-> 0) */
    v31_on_pad_event(&rig.st, 0u, 1u, 100u);
    v31_on_pad_event(&rig.st, 0u, 0u, 0u);
    V31_CHECK(rig.st.selected_loop == 0 && rig.st.loops[0].muted == 0u);
    V31_CHECK(v31_get_pad_leds(&rig.st, 1u, leds) == V31_PAD_LED_LOOPER && leds[0] == V31_LED_BRIGHT);
    V31_CHECK(v31_get_pad_leds(&rig.st, 0u, leds) == V31_PAD_LED_LOOPER && leds[0] == V31_LED_OFF);

    /* Encoder while selected adjusts loop volume (CC 7 on Ch 2; starts at 100) */
    rig.clear_logs();
    V31_CHECK(v31_on_encoder(&rig.st, -15) == V31_ACT_LOOPER);
    V31_CHECK(rig.st.loops[0].volume == 85u);
    V31_CHECK(rig.has_midi3(0xB1u, 7u, 85u, V31_DST_BOTH));

    /* Adjusting volume on a muted selected loop auto-unmutes it (CW, CCW, rails; leaves other loops muted) */
    v31_loop_set_muted(&rig.st, 0u, 1u);
    v31_loop_set_muted(&rig.st, 1u, 1u);
    V31_CHECK(rig.st.loops[0].muted == 1u && rig.st.loops[1].muted == 1u);
    /* Zero delta must NOT spuriously unmute */
    v31_loop_adjust_volume(&rig.st, 0u, 0);
    V31_CHECK(rig.st.loops[0].muted == 1u);
    /* CCW turn on muted selected Loop 1 auto-unmutes Loop 1 while keeping Loop 2 muted */
    rig.clear_logs();
    V31_CHECK(v31_on_encoder(&rig.st, -5) == V31_ACT_LOOPER);
    V31_CHECK(rig.st.loops[0].muted == 0u && rig.st.loops[0].volume == 80u);
    V31_CHECK(rig.st.loops[1].muted == 1u);
    V31_CHECK(rig.has_midi3(0xB1u, 7u, 80u, V31_DST_BOTH));
    V31_CHECK(v31_get_pad_leds(&rig.st, 1u, leds) == V31_PAD_LED_LOOPER && leds[0] == V31_LED_BRIGHT);
    /* CW turn on muted selected Loop 1 auto-unmutes */
    v31_loop_set_muted(&rig.st, 0u, 1u);
    rig.clear_logs();
    V31_CHECK(v31_on_encoder(&rig.st, +5) == V31_ACT_LOOPER);
    V31_CHECK(rig.st.loops[0].muted == 0u && rig.st.loops[0].volume == 85u);
    V31_CHECK(rig.has_midi3(0xB1u, 7u, 85u, V31_DST_BOTH));
    /* Rail edge cases: muted at 127 + CW still unmutes; muted at 0 + CCW still unmutes */
    v31_loop_set_volume(&rig.st, 0u, 127u);
    v31_loop_set_muted(&rig.st, 0u, 1u);
    V31_CHECK(v31_on_encoder(&rig.st, +4) == V31_ACT_LOOPER);
    V31_CHECK(rig.st.loops[0].muted == 0u && rig.st.loops[0].volume == 127u);
    v31_loop_set_volume(&rig.st, 0u, 0u);
    v31_loop_set_muted(&rig.st, 0u, 1u);
    V31_CHECK(v31_on_encoder(&rig.st, -4) == V31_ACT_LOOPER);
    V31_CHECK(rig.st.loops[0].muted == 0u && rig.st.loops[0].volume == 0u);
    /* Restore Loop 1 vol=85, Loop 2 unmuted for subsequent assertions */
    v31_loop_set_volume(&rig.st, 0u, 85u);
    v31_loop_set_muted(&rig.st, 1u, 0u);

    /* Tier 1 (650 ms long press) on PAD 2 -> selects slot 1 WITHOUT muting/unmuting! */
    v31_on_pad_event(&rig.st, 1u, 1u, 100u);
    V31_CHECK(v31_on_pad_long_press(&rig.st, 1u) == V31_ACT_LOOPER);
    V31_CHECK(rig.st.selected_loop == 1 && rig.st.loops[1].muted == 0u);
    v31_on_pad_event(&rig.st, 1u, 0u, 0u);
    V31_CHECK(rig.st.selected_loop == 1 && rig.st.loops[1].muted == 0u);

    /* Tier 2 (2.0 s) on PAD 2 -> DELETE warning screen; releasing aborts without deleting or muting! */
    v31_on_pad_event(&rig.st, 1u, 1u, 100u);
    V31_CHECK(v31_on_pad_hold_stage(&rig.st, 1u, 1u) == V31_ACT_LOOPER);
    V31_CHECK(v31_on_pad_hold_stage(&rig.st, 1u, 2u) == V31_ACT_LOOPER);
    V31_CHECK(rig.st.delete_warn_loop == 1 && v31_get_oled_screen(&rig.st) == V31_OLED_LOOPER_DELETE_WARN);
    v31_on_pad_event(&rig.st, 1u, 0u, 0u); /* Abort delete! */
    V31_CHECK(rig.st.delete_warn_loop == -1 && rig.st.loops[1].occupied == 1u);
    V31_CHECK(rig.st.selected_loop == 1 && rig.st.loops[1].muted == 0u);
    V31_CHECK(v31_get_oled_screen(&rig.st) == V31_OLED_LOOPER_SELECTED);

    /* Mute slot 0 again for FAVORITES yield test below */
    v31_on_pad_event(&rig.st, 0u, 1u, 100u);
    v31_on_pad_event(&rig.st, 0u, 0u, 0u);
    V31_CHECK(rig.st.loops[0].muted == 1u);

    /* FAVORITES yield & immediate repaint on release (also clears any active delete_warn_loop) */
    v31_on_pad_event(&rig.st, 0u, 1u, 100u);
    v31_on_pad_hold_stage(&rig.st, 0u, 2u);
    V31_CHECK(rig.st.delete_warn_loop == 0);
    v31_on_favorites_button(&rig.st, 1u);
    V31_CHECK(rig.st.delete_warn_loop == -1);
    V31_CHECK(v31_get_pad_leds(&rig.st, 1u, leds) == V31_PAD_LED_STOCK);
    v31_on_favorites_button(&rig.st, 0u);
    v31_on_pad_event(&rig.st, 0u, 0u, 0u);
    V31_CHECK(v31_get_pad_leds(&rig.st, 1u, leds) == V31_PAD_LED_LOOPER && leds[0] == V31_LED_DIM);

    /* Release NOTE REPEAT -> clears selection, restores stock pad LEDs, exits Looper OLED */
    v31_on_note_repeat_button(&rig.st, 0u);
    V31_CHECK(rig.st.selected_loop == -1);
    V31_CHECK(v31_get_pad_leds(&rig.st, 1u, leds) == V31_PAD_LED_STOCK);
    V31_CHECK(v31_get_oled_screen(&rig.st) == V31_OLED_STOCK);

    /* FULL LEVEL held -> curves preview LEDs; FAVORITES overrides it too */
    v31_on_full_level_button(&rig.st, 1u);
    V31_CHECK(v31_get_pad_leds(&rig.st, 1u, leds) == V31_PAD_LED_CURVES);
    V31_CHECK(leds[0] == V31_LED_BRIGHT && leds[1] == V31_LED_CURVE_DIM);
    v31_on_favorites_button(&rig.st, 1u);
    V31_CHECK(v31_get_pad_leds(&rig.st, 1u, leds) == V31_PAD_LED_STOCK);
    v31_on_favorites_button(&rig.st, 0u);
    v31_on_full_level_button(&rig.st, 0u);

    /* While COUNT_IN / RECORDING without NOTE REPEAT held: pad LEDs are STOCK, OLED is FULLSCREEN_BAR, LED 13 blinks */
    while (rig.st.bar_tick != 0u) rig.tick(1);
    v31_arm_slot(&rig.st, 2u);
    V31_CHECK(v31_get_pad_leds(&rig.st, 1u, leds) == V31_PAD_LED_STOCK);
    V31_CHECK(v31_get_oled_screen(&rig.st) == V31_OLED_FULLSCREEN_BAR);
    V31_CHECK(v31_get_note_repeat_led(&rig.st, 1u) == V31_LED_BRIGHT);
    V31_CHECK(v31_get_note_repeat_led(&rig.st, 0u) == V31_LED_OFF);
    v31_cancel_recording(&rig.st);

    /* 4. Focus-aware ARP ON/OFF (LED 10) vs Looper LED 13 arbitration */
    rig.init();
    V31_CHECK(v31_get_arp_led(&rig.st) == V31_LED_OFF);
    v31_on_arp_button_toggle(&rig.st); /* KEYS focus -> arp_enabled = 1 */
    V31_CHECK(rig.st.arp_enabled == 1u && rig.st.drums_nr_enabled == 0u);
    V31_CHECK(v31_get_arp_led(&rig.st) == V31_LED_BRIGHT);
    V31_CHECK(v31_is_arp_effective(&rig.st) == 1u);

    /* Switch to DRUMS: LED 10 reflects drums_nr_enabled (0), Arp suspended but flag kept! */
    V31_CHECK(v31_set_focus_mode(&rig.st, V31_FOCUS_DRUMS) == 1u);
    V31_CHECK(v31_get_arp_led(&rig.st) == V31_LED_OFF);
    V31_CHECK(rig.st.arp_enabled == 1u && v31_is_arp_effective(&rig.st) == 0u);

    /* Toggle ARP ON/OFF in DRUMS -> drums_nr_enabled = 1, LED 10 ON, LED 13 stays OFF! */
    v31_on_arp_button_toggle(&rig.st);
    V31_CHECK(rig.st.drums_nr_enabled == 1u);
    V31_CHECK(v31_get_arp_led(&rig.st) == V31_LED_BRIGHT);
    V31_CHECK(v31_get_note_repeat_led(&rig.st, 1u) == V31_LED_OFF); /* LED 13 Looper-only! */
    V31_CHECK(v31_is_drums_nr_for_keys(&rig.st) == 1u);
    V31_CHECK(v31_are_chord_pads_affected_by_arp_or_nr(&rig.st) == 0u);

    /* Switch back to KEYS -> Arp resumes, drums_nr_enabled also preserved! */
    V31_CHECK(v31_set_focus_mode(&rig.st, V31_FOCUS_KEYS) == 1u);
    V31_CHECK(v31_is_arp_effective(&rig.st) == 1u);
    V31_CHECK(v31_is_drums_nr_for_pads(&rig.st) == 1u);

    /* 5. DRUMS routing swap, octave memory save/restore, held Note Off flush */
    rig.init();
    v31_shift_octave(&rig.st, +2); /* KEYS octave = +2 */
    V31_CHECK(rig.st.active_octave == 2 && rig.st.keys_octave == 2 && rig.last_oct == 2);
    rig.clear_logs();
    v31_on_key_event(&rig.st, 0u, 1u, 100u); /* C3 + 2 oct = MIDI 72 on Ch 1 */
    v31_on_pad_event(&rig.st, 0u, 1u, 90u);  /* Drum pad 0 = MIDI 36 on Ch 10 */
    V31_CHECK(rig.has_midi3(0x90u, 72u, 100u, V31_DST_BOTH));
    V31_CHECK(rig.has_midi3(0x99u, 36u, 90u, V31_DST_BOTH));

    /* Switch KEYS -> DRUMS mid-hold: flushes held notes & drops octave to 0 */
    rig.clear_logs();
    V31_CHECK(v31_set_focus_mode(&rig.st, V31_FOCUS_DRUMS) == 1u);
    V31_CHECK(rig.has_midi3(0x80u, 72u, 0u, V31_DST_BOTH));
    V31_CHECK(rig.has_midi3(0x89u, 36u, 0u, V31_DST_BOTH));
    V31_CHECK(rig.st.active_octave == 0 && rig.st.keys_octave == 2 && rig.last_oct == 0);

    /* DRUMS mode keys -> Ch 10 MIDI 36..60 at oct 0, shiftable with OCT +/- */
    rig.clear_logs();
    v31_on_key_event(&rig.st, 0u, 1u, 100u);  /* MIDI 36 */
    v31_on_key_event(&rig.st, 24u, 1u, 100u); /* MIDI 60 */
    V31_CHECK(rig.has_midi3(0x99u, 36u, 100u, V31_DST_BOTH));
    V31_CHECK(rig.has_midi3(0x99u, 60u, 100u, V31_DST_BOTH));
    v31_on_key_event(&rig.st, 0u, 0u, 0u);
    v31_on_key_event(&rig.st, 24u, 0u, 0u);

    v31_shift_octave(&rig.st, +1);
    rig.clear_logs();
    v31_on_key_event(&rig.st, 0u, 1u, 100u); /* MIDI 48 on Ch 10 */
    V31_CHECK(rig.has_midi3(0x99u, 48u, 100u, V31_DST_BOTH));

    /* Hold a Chord Pad (PAD 1 Major I: 48, 52, 55 on Ch 1), then switch DRUMS -> KEYS:
     * MUST flush both held Ch 10 drum key AND all 3 Ch 1 chord notes, AND restore KEYS octave +2! */
    v31_on_pad_event(&rig.st, 0u, 1u, 110u);
    rig.clear_logs();
    V31_CHECK(v31_set_focus_mode(&rig.st, V31_FOCUS_KEYS) == 1u);
    V31_CHECK(rig.has_midi3(0x89u, 48u, 0u, V31_DST_BOTH));
    V31_CHECK(rig.has_midi3(0x80u, 48u, 0u, V31_DST_BOTH));
    V31_CHECK(rig.has_midi3(0x80u, 52u, 0u, V31_DST_BOTH));
    V31_CHECK(rig.has_midi3(0x80u, 55u, 0u, V31_DST_BOTH));
    V31_CHECK(rig.st.active_octave == 2 && rig.last_oct == 2);

    /* 6. Chord Pads Bank A (Major) / Bank B (Smooth Voice-Led Major) & PADS A/B + Key root audition */
    rig.init();
    /* Flip KEYS drum pad bank to B first -> verify DRUMS chord bank stays independently A! */
    v31_on_pads_ab_button(&rig.st, 1u);
    v31_on_pads_ab_button(&rig.st, 0u);
    V31_CHECK(rig.st.keys_drum_pad_bank == 1u);
    V31_CHECK(v31_set_focus_mode(&rig.st, V31_FOCUS_DRUMS) == 1u);
    uint8_t led0 = 0, led1 = 0;
    v31_get_pads_ab_leds(&rig.st, &led0, &led1);
    V31_CHECK(rig.st.chord_bank == 0u && led0 == V31_LED_BRIGHT && led1 == V31_LED_OFF);

    const uint8_t exp_maj[8][3] = {
        {48, 52, 55}, {50, 53, 57}, {52, 55, 59}, {53, 57, 60},
        {55, 59, 62}, {57, 60, 64}, {59, 62, 65}, {60, 64, 67},
    };
    const uint8_t exp_smooth[8][3] = {
        {48, 52, 55}, {50, 53, 57}, {52, 55, 59}, {48, 53, 57},
        {50, 55, 59}, {48, 52, 57}, {50, 53, 59}, {60, 64, 67},
    };
    for (uint8_t p = 0; p < 8; ++p) {
        rig.clear_logs();
        V31_CHECK(v31_on_pad_event(&rig.st, p, 1u, 100u) == V31_ACT_PLAYED);
        for (int i = 0; i < 3; ++i) V31_CHECK(rig.has_midi3(0x90u, exp_maj[p][i], 100u, V31_DST_BOTH));
        rig.clear_logs();
        V31_CHECK(v31_on_pad_event(&rig.st, p, 0u, 0u) == V31_ACT_PLAYED);
        for (int i = 0; i < 3; ++i) V31_CHECK(rig.has_midi3(0x80u, exp_maj[p][i], 0u, V31_DST_BOTH));
    }

    /* Clean PADS A/B press-release toggles to Bank B (Smooth Voice-Led Major) without altering KEYS bank */
    v31_on_pads_ab_button(&rig.st, 1u);
    v31_on_pads_ab_button(&rig.st, 0u);
    v31_get_pads_ab_leds(&rig.st, &led0, &led1);
    V31_CHECK(rig.st.chord_bank == 1u && led0 == V31_LED_OFF && led1 == V31_LED_BRIGHT);
    V31_CHECK(rig.st.keys_drum_pad_bank == 1u);
    for (uint8_t p = 0; p < 8; ++p) {
        rig.clear_logs();
        v31_on_pad_event(&rig.st, p, 1u, 95u);
        for (int i = 0; i < 3; ++i) V31_CHECK(rig.has_midi3(0x90u, exp_smooth[p][i], 95u, V31_DST_BOTH));
        v31_on_pad_event(&rig.st, p, 0u, 0u);
    }

    /* Hold PADS A/B + press keys sequentially -> audition Major I on Ch 1, suppress Ch 10, no bank flip */
    v31_on_pads_ab_button(&rig.st, 1u);
    rig.clear_logs();
    V31_CHECK(v31_on_key_event(&rig.st, 2u, 1u, 100u) == V31_ACT_SECONDARY); /* D3 = MIDI 50 -> D Major [50,54,57] */
    V31_CHECK(rig.count_status(0x99u) == 0); /* Ch 10 suppressed! */
    V31_CHECK(rig.has_midi3(0x90u, 50u, 100u) && rig.has_midi3(0x90u, 54u, 100u) && rig.has_midi3(0x90u, 57u, 100u));
    v31_on_key_event(&rig.st, 2u, 0u, 0u);

    rig.clear_logs();
    V31_CHECK(v31_on_key_event(&rig.st, 9u, 1u, 105u) == V31_ACT_SECONDARY); /* A3 = MIDI 57 -> A Major [57,61,64] */
    V31_CHECK(rig.has_midi3(0x90u, 57u, 105u) && rig.has_midi3(0x90u, 61u, 105u) && rig.has_midi3(0x90u, 64u, 105u));
    /* Release PADS A/B while key 9 is still held -> MUST flush audition Note Offs & NOT flip bank! */
    rig.clear_logs();
    v31_on_pads_ab_button(&rig.st, 0u);
    V31_CHECK(rig.has_midi3(0x80u, 57u, 0u) && rig.has_midi3(0x80u, 61u, 0u) && rig.has_midi3(0x80u, 64u, 0u));
    V31_CHECK(rig.st.chord_bank == 1u); /* Did NOT flip! */
    V31_CHECK(rig.st.chord_base_note == 57u); /* Last pressed key stored in SRAM */
    v31_on_key_event(&rig.st, 9u, 0u, 0u);

    /* 7. Quantized DRUMS Note Repeat:
     * - Pressing drum keys (DRUMS) or drum pads (KEYS) under drums_nr_enabled == 1 latches held state
     *   WITHOUT emitting an immediate off-grid Note On or recording an immediate note.
     * - First v31_on_drums_nr_step fires clean Note On(s) without orphan pre-hit Note Offs; subsequent
     *   steps emit Note Off + Note On; releasing an unsounded deferred key/pad emits 0 orphan Note Offs.
     * - Chord Pads (Ch 1) are NEVER deferred or repeated. */
    v31_on_arp_button_toggle(&rig.st); /* DRUMS focus -> drums_nr_enabled = 1 */
    V31_CHECK(rig.st.drums_nr_enabled == 1u);
    rig.clear_logs();
    v31_on_key_event(&rig.st, 0u, 1u, 87u);  /* Hold drum key 0 (C, MIDI 36, vel 87 on Ch 10) -> deferred! */
    v31_on_key_event(&rig.st, 2u, 1u, 92u);  /* Hold drum key 2 (D, MIDI 38, vel 92 on Ch 10) -> deferred! */
    V31_CHECK(rig.count_status(0x99u) == 0 && rig.count_status(0x89u) == 0); /* 0 immediate off-grid hits! */
    V31_CHECK((rig.st.nr_deferred_mask & ((1ULL << 0u) | (1ULL << 2u))) == ((1ULL << 0u) | (1ULL << 2u)));
    v31_on_pad_event(&rig.st, 0u, 1u, 100u); /* Hold Chord Pad 0 (Ch 1) -> MUST fire immediately! */
    V31_CHECK(rig.count_status(0x90u) == 3);
    rig.clear_logs();
    v31_on_drums_nr_step(&rig.st, 0u); /* First grid hit: clean Note On for BOTH C & D, ZERO orphan Note Offs! */
    V31_CHECK(rig.count_status(0x89u) == 0);
    V31_CHECK(rig.has_midi3(0x99u, 36u, 87u, V31_DST_BOTH));
    V31_CHECK(rig.has_midi3(0x99u, 38u, 92u, V31_DST_BOTH));
    V31_CHECK(rig.count_status(0x90u) == 0 && rig.count_status(0x80u) == 0);
    V31_CHECK(rig.st.nr_deferred_mask == 0u);

    /* Second grid hit: emits Note Off + Note On for both C & D */
    rig.clear_logs();
    v31_on_drums_nr_step(&rig.st, 0u);
    V31_CHECK(rig.has_midi3(0x89u, 36u, 0u, V31_DST_BOTH));
    V31_CHECK(rig.has_midi3(0x99u, 36u, 87u, V31_DST_BOTH));
    V31_CHECK(rig.has_midi3(0x89u, 38u, 0u, V31_DST_BOTH));
    V31_CHECK(rig.has_midi3(0x99u, 38u, 92u, V31_DST_BOTH));

    /* Press & release a deferred drum key BEFORE next grid step -> 0 immediate hits & 0 orphan Note Offs! */
    rig.clear_logs();
    v31_on_key_event(&rig.st, 4u, 1u, 80u);  /* E (MIDI 40) deferred */
    V31_CHECK((rig.st.nr_deferred_mask & (1ULL << 4u)) != 0u);
    v31_on_key_event(&rig.st, 4u, 0u, 0u);   /* Release before sounding */
    V31_CHECK(rig.count_status(0x99u) == 0 && rig.count_status(0x89u) == 0);
    V31_CHECK((rig.st.nr_deferred_mask & (1ULL << 4u)) == 0u);

    /* Flush all held (including a freshly deferred key 5) -> flushes only sounded notes, clears mask */
    v31_on_key_event(&rig.st, 5u, 1u, 75u);  /* F (MIDI 41) deferred */
    rig.clear_logs();
    v31_flush_all_live_held(&rig.st);
    V31_CHECK(rig.has_midi3(0x89u, 36u, 0u, V31_DST_BOTH));
    V31_CHECK(rig.has_midi3(0x89u, 38u, 0u, V31_DST_BOTH));
    V31_CHECK(!rig.has_midi3(0x89u, 41u, 0u, V31_DST_BOTH)); /* Unsounded deferred key -> no orphan Note Off */
    V31_CHECK(rig.st.nr_deferred_mask == 0u);

    /* Quantized Drums Note Repeat feeds grid-aligned hits into an active drum loop recording */
    while (rig.st.bar_tick != 0u) rig.tick(1);
    rig.enter_recording_at_downbeat(0u);
    v31_on_key_event(&rig.st, 0u, 1u, 91u); /* tick 0: latches deferred (0 immediate recorded events) */
    V31_CHECK(rig.st.rec_count == 0u);
    v31_on_drums_nr_step(&rig.st, 0u);      /* tick 0: phase-aligned first grid hit locks DRUMS (vel 91) */
    rig.tick(24);
    v31_on_drums_nr_step(&rig.st, 0u);      /* tick 24: repeats MIDI 36 at vel 91 */
    rig.tick(24);
    v31_on_drums_nr_step(&rig.st, 115u);    /* tick 48: repeats MIDI 36 at vel 115 */
    rig.tick(12);
    v31_on_key_event(&rig.st, 0u, 0u, 0u);
    v31_stop_recording(&rig.st);
    V31_CHECK(rig.st.loops[0].occupied == 1u && rig.st.loops[0].kind == V31_KIND_DRUMS);
    V31_CHECK(rig.st.loops[0].count == 3u);
    V31_CHECK(rig.st.pool[0].start_tick == 0u && rig.st.pool[0].vel == 91u);
    V31_CHECK(rig.st.pool[1].start_tick == 24u && rig.st.pool[1].vel == 91u);
    V31_CHECK(rig.st.pool[2].start_tick == 48u && rig.st.pool[2].vel == 115u);

    /* KEYS mode: Quantized Drums Note Repeat defers & repeats held drum pads on Ch 10 */
    V31_CHECK(v31_set_focus_mode(&rig.st, V31_FOCUS_KEYS) == 1u);
    const uint8_t pad2_note = v31_drum_pad_note(rig.st.keys_drum_pad_bank, 2u);
    rig.clear_logs();
    v31_on_pad_event(&rig.st, 2u, 1u, 77u);
    V31_CHECK(rig.count_status(0x99u) == 0 && rig.count_status(0x89u) == 0); /* Deferred! */
    v31_on_pad_event(&rig.st, 2u, 0u, 0u);  /* Release unsounded deferred pad -> 0 orphan Note Offs */
    V31_CHECK(rig.count_status(0x89u) == 0);
    v31_on_pad_event(&rig.st, 2u, 1u, 77u);
    rig.clear_logs();
    v31_on_drums_nr_step(&rig.st, 0u);      /* First grid hit: Note On only, no pre-hit Note Off */
    V31_CHECK(rig.count_status(0x89u) == 0);
    V31_CHECK(rig.has_midi3(0x99u, pad2_note, 77u, V31_DST_BOTH));
    rig.clear_logs();
    v31_on_drums_nr_step(&rig.st, 0u);      /* Second grid hit: Note Off + Note On */
    V31_CHECK(rig.has_midi3(0x89u, pad2_note, 0u, V31_DST_BOTH));
    V31_CHECK(rig.has_midi3(0x99u, pad2_note, 77u, V31_DST_BOTH));

    /* Live Pad Pressure During Drums Note Repeat: v31_set_pad_live_vel() */
    v31_set_pad_live_vel(&rig.st, 8u, 100u);   /* Out-of-bounds pad_idx -> safe no-op */
    v31_set_pad_live_vel(&rig.st, 255u, 100u); /* Out-of-bounds pad_idx -> safe no-op */
    v31_set_pad_live_vel(&rig.st, 1u, 100u);   /* Unheld pad -> no-op */
    V31_CHECK(rig.st.held[V31_NUM_KEYS + 1u].ch == 0xFFu);

    /* Dynamic velocity updates across NR steps + 0->1 clamping + 7-bit mask + FULL LEVEL override */
    v31_set_pad_live_vel(&rig.st, 2u, 28u);
    rig.clear_logs();
    v31_on_drums_nr_step(&rig.st, 0u);
    V31_CHECK(rig.has_midi3(0x99u, pad2_note, 28u, V31_DST_BOTH));

    v31_set_pad_live_vel(&rig.st, 2u, 114u);
    rig.clear_logs();
    v31_on_drums_nr_step(&rig.st, 0u);
    V31_CHECK(rig.has_midi3(0x99u, pad2_note, 114u, V31_DST_BOTH));

    v31_set_pad_live_vel(&rig.st, 2u, 0u);     /* Clamps 0 -> 1 */
    V31_CHECK(rig.st.held[V31_NUM_KEYS + 2u].vel == 1u);
    rig.clear_logs();
    v31_on_drums_nr_step(&rig.st, 0u);
    V31_CHECK(rig.has_midi3(0x99u, pad2_note, 1u, V31_DST_BOTH));

    v31_set_pad_live_vel(&rig.st, 2u, 0x80u);  /* Masks 0x80 -> 0 -> clamps to 1 */
    V31_CHECK(rig.st.held[V31_NUM_KEYS + 2u].vel == 1u);

    v31_set_pad_live_vel(&rig.st, 2u, 0xFFu);  /* Masks & 0x7F -> 127 */
    V31_CHECK(rig.st.held[V31_NUM_KEYS + 2u].vel == 127u);
    rig.clear_logs();
    v31_on_drums_nr_step(&rig.st, 0u);
    V31_CHECK(rig.has_midi3(0x99u, pad2_note, 127u, V31_DST_BOTH));

    v31_set_pad_live_vel(&rig.st, 2u, 25u);
    rig.clear_logs();
    v31_on_drums_nr_step(&rig.st, 127u);       /* FULL LEVEL override -> 127 without clobbering live vel */
    V31_CHECK(rig.has_midi3(0x99u, pad2_note, 127u, V31_DST_BOTH));
    rig.clear_logs();
    v31_on_drums_nr_step(&rig.st, 0u);         /* Next non-FL step resumes live vel 25 */
    V31_CHECK(rig.has_midi3(0x99u, pad2_note, 25u, V31_DST_BOTH));
    v31_flush_all_live_held(&rig.st);

    /* Recording dynamic pad pressure velocities into a Drum loop */
    while (rig.st.bar_tick != 0u) rig.tick(1);
    rig.enter_recording_at_downbeat(1u);
    v31_on_pad_event(&rig.st, 0u, 1u, 30u);    /* Hold PAD 1 (deferred) */
    v31_set_pad_live_vel(&rig.st, 0u, 30u);
    v31_on_drums_nr_step(&rig.st, 0u);         /* tick 0: vel 30 */
    rig.tick(24);
    v31_set_pad_live_vel(&rig.st, 0u, 112u);
    v31_on_drums_nr_step(&rig.st, 0u);         /* tick 24: vel 112 */
    rig.tick(24);
    v31_set_pad_live_vel(&rig.st, 0u, 22u);
    v31_on_drums_nr_step(&rig.st, 0u);         /* tick 48: vel 22 */
    rig.tick(12);
    v31_on_pad_event(&rig.st, 0u, 0u, 0u);
    v31_stop_recording(&rig.st);
    V31_CHECK(rig.st.loops[1].occupied == 1u && rig.st.loops[1].kind == V31_KIND_DRUMS);
    V31_CHECK(rig.st.loops[1].count == 3u);
    {
        const uint16_t base = rig.st.loops[1].start_idx;
        V31_CHECK(rig.st.pool[base + 0u].start_tick == 0u && rig.st.pool[base + 0u].vel == 30u);
        V31_CHECK(rig.st.pool[base + 1u].start_tick == 24u && rig.st.pool[base + 1u].vel == 112u);
        V31_CHECK(rig.st.pool[base + 2u].start_tick == 48u && rig.st.pool[base + 2u].vel == 22u);
    }

    /* Chord Pad held on Ch 1 in DRUMS focus must NOT be mutated by v31_set_pad_live_vel() */
    V31_CHECK(v31_set_focus_mode(&rig.st, V31_FOCUS_DRUMS) == 1u);
    v31_on_pad_event(&rig.st, 0u, 1u, 88u);
    V31_CHECK(rig.st.held[V31_NUM_KEYS + 0u].ch == V31_CH_LIVE_KEYS && rig.st.held[V31_NUM_KEYS + 0u].vel == 88u);
    v31_set_pad_live_vel(&rig.st, 0u, 12u);
    V31_CHECK(rig.st.held[V31_NUM_KEYS + 0u].vel == 88u);
    v31_flush_all_live_held(&rig.st);

    /* 8. Regression: FAVORITES + PAD suppression & FAVORITES + INTERNAL SOUNDS (SAVE TO FAV) guard */
    rig.init();
    /* Hold pad 0 first, then press FAVORITES, press pad 1 (must be ignored), release pad 0 (must flush Note Off) */
    v31_on_pad_event(&rig.st, 0u, 1u, 100u);
    v31_on_favorites_button(&rig.st, 1u);
    rig.clear_logs();
    V31_CHECK(v31_on_pad_event(&rig.st, 1u, 1u, 100u) == V31_ACT_IGNORED);
    V31_CHECK(rig.midi.empty()); /* No drum audio leaked! */
    V31_CHECK(v31_on_pad_event(&rig.st, 0u, 0u, 0u) == V31_ACT_IGNORED);
    V31_CHECK(rig.has_midi3(0x89u, 36u, 0u, V31_DST_BOTH)); /* Previously held pad still flushed! */
    /* FAVORITES + INTERNAL SOUNDS (SAVE TO FAV): keys, NR, Encoder must NOT touch metronome;
     * pressing INTERNAL SOUNDS under FAVORITES latches int_sounds_used=1 so release order never toggles! */
    v31_on_internal_sounds_button(&rig.st, 1u);
    const uint8_t prev_subdiv = rig.st.metro_subdiv;
    const uint8_t prev_vol = rig.st.metro_vol;
    v31_on_key_event(&rig.st, 3u, 1u, 100u);
    v31_on_key_event(&rig.st, 3u, 0u, 0u);
    v31_on_note_repeat_button(&rig.st, 1u);
    v31_on_note_repeat_button(&rig.st, 0u);
    v31_on_encoder(&rig.st, -10);
    V31_CHECK(rig.st.metro_user_enabled == 0u);
    V31_CHECK(rig.st.metro_subdiv == prev_subdiv);
    V31_CHECK(rig.st.metro_vol == prev_vol);
    V31_CHECK(v31_on_internal_sounds_button(&rig.st, 0u) == 1u); /* SAVE TO FAV suppresses release toggle! */
    v31_on_favorites_button(&rig.st, 0u);

    /* 9. Regression: empty-pad release under NOTE REPEAT returns V31_ACT_LOOPER,
     * arm_slot clears selected_loop, and FULL LEVEL + NOTE REPEAT cancel/stop suppresses FL toggle */
    rig.init();
    rig.st.loops[0].occupied = 1u;
    rig.st.loops[0].length_ticks = 96u;
    rig.tick(10); /* mid-bar so arm enters ARMED_WAIT_BAR */
    v31_on_note_repeat_button(&rig.st, 1u);
    /* Select slot 0 first */
    v31_on_pad_event(&rig.st, 0u, 1u, 100u);
    v31_on_pad_event(&rig.st, 0u, 0u, 0u);
    V31_CHECK(rig.st.selected_loop == 0 && v31_get_oled_screen(&rig.st) == V31_OLED_LOOPER_SELECTED);
    /* Press empty PAD 2 -> arms slot 2 & clears selected_loop; release returns V31_ACT_LOOPER! */
    V31_CHECK(v31_on_pad_event(&rig.st, 2u, 1u, 100u) == V31_ACT_LOOPER);
    V31_CHECK(rig.st.rec_phase == V31_REC_ARMED_WAIT_BAR && rig.st.selected_loop == -1);
    V31_CHECK(v31_get_oled_screen(&rig.st) == V31_OLED_LOOPER_OVERVIEW);
    V31_CHECK(v31_on_pad_event(&rig.st, 2u, 0u, 0u) == V31_ACT_LOOPER);
    v31_on_note_repeat_button(&rig.st, 0u);

    /* FULL LEVEL + NOTE REPEAT while ARMED_WAIT_BAR cancels & suppresses FULL LEVEL release toggle */
    v31_on_full_level_button(&rig.st, 1u);
    V31_CHECK(v31_on_note_repeat_button(&rig.st, 1u) == V31_ACT_LOOPER);
    V31_CHECK(rig.st.rec_phase == V31_REC_IDLE);
    v31_on_note_repeat_button(&rig.st, 0u);
    V31_CHECK(v31_on_full_level_button(&rig.st, 0u) == 1u); /* FL toggle suppressed! */

    /* FULL LEVEL + NOTE REPEAT while RECORDING triggers Fast Retake (F8) & suppresses FULL LEVEL release toggle */
    while (rig.st.bar_tick != 0u) rig.tick(1);
    rig.enter_recording_at_downbeat(2u);
    v31_on_key_event(&rig.st, 0u, 1u, 100u);
    rig.tick(50);
    v31_on_key_event(&rig.st, 0u, 0u, 0u);
    v31_on_full_level_button(&rig.st, 1u);
    V31_CHECK(v31_on_note_repeat_button(&rig.st, 1u) == V31_ACT_LOOPER);
    V31_CHECK(rig.st.rec_phase == V31_REC_ARMED_WAIT_BAR && rig.st.rec_slot == 2u && rig.st.loops[2].occupied == 0u);
    V31_CHECK(rig.st.toast_active == 1u && rig.st.toast_type == V31_TOAST_RETAKE);
    v31_on_note_repeat_button(&rig.st, 0u);
    V31_CHECK(v31_on_full_level_button(&rig.st, 0u) == 1u); /* FL toggle suppressed! */
    v31_cancel_recording(&rig.st);

    /* 10. Kit-accurate KEYS-mode drum pad note LUT (10 kits x 16 pads + NULL fallback) */
    rig.init();
    V31_CHECK(v31_resolve_drum_pad_note(&rig.st, 0u) == 36u);
    V31_CHECK(v31_resolve_drum_pad_note(&rig.st, 1u) == 37u);
    uint8_t custom_drum_lut[160];
    for (uint32_t i = 0u; i < 160u; ++i) custom_drum_lut[i] = (uint8_t)(35u + (i % 48u));
    custom_drum_lut[0u * 16u + 1u] = 38u;  /* Kit 0 Bank A Pad 1 -> Snare 38 */
    custom_drum_lut[0u * 16u + 8u] = 60u;  /* Kit 0 Bank B Pad 0 -> Hi Bongo 60 */
    custom_drum_lut[9u * 16u + 15u] = 37u; /* Kit 9 Bank B Pad 7 -> Rimshot 37 */
    v31_set_drum_pad_note_lut(&rig.st, custom_drum_lut);

    /* Kit 0 Bank A Pad 1 */
    rig.clear_logs();
    v31_set_live_drum_kit(&rig.st, 0u);
    V31_CHECK(v31_on_pad_event(&rig.st, 1u, 1u, 96u) == V31_ACT_PLAYED);
    V31_CHECK(rig.midi.size() == 1u && rig.midi[0].status == 0x99u && rig.midi[0].d1 == 38u);
    v31_on_pad_event(&rig.st, 1u, 0u, 0u);

    /* Flip to Bank B -> Kit 0 Bank B Pad 0 */
    v31_on_pads_ab_button(&rig.st, 1u);
    v31_on_pads_ab_button(&rig.st, 0u);
    rig.clear_logs();
    V31_CHECK(v31_on_pad_event(&rig.st, 0u, 1u, 100u) == V31_ACT_PLAYED);
    V31_CHECK(rig.midi.size() == 1u && rig.midi[0].status == 0x99u && rig.midi[0].d1 == 60u);
    v31_on_pad_event(&rig.st, 0u, 0u, 0u);

    /* Out-of-range kit >= 10 clamps safely to Kit 9 Bank B Pad 7 */
    v31_set_live_drum_kit(&rig.st, 25u);
    V31_CHECK(rig.st.live_drum_kit == 9u);
    rig.clear_logs();
    V31_CHECK(v31_on_pad_event(&rig.st, 7u, 1u, 110u) == V31_ACT_PLAYED);
    V31_CHECK(rig.midi.size() == 1u && rig.midi[0].status == 0x99u && rig.midi[0].d1 == 37u);
    v31_on_pad_event(&rig.st, 7u, 0u, 0u);

    /* 11. 3-State INTERNAL SOUNDS (A/B/C), Long-Press, Short-Press, Combos & Hold Metro OLED */
    rig.init();
    V31_CHECK(v31_get_int_sounds_state(&rig.st) == V31_INT_STATE_A);
    V31_CHECK(v31_get_int_sounds_led(&rig.st, 0u) == V31_LED_OFF);
    V31_CHECK(v31_get_int_sounds_led(&rig.st, 1u) == V31_LED_OFF);

    /* Short press A -> C */
    v31_on_internal_sounds_button(&rig.st, 1u);
    V31_CHECK(v31_get_oled_screen(&rig.st) == V31_OLED_METRO_DETAIL);
    V31_CHECK(v31_on_internal_sounds_button(&rig.st, 0u) == 0u);
    V31_CHECK(v31_get_int_sounds_state(&rig.st) == V31_INT_STATE_C);
    V31_CHECK(rig.st.internal_sounds_on == 1u && rig.st.metro_user_enabled == 0u);
    V31_CHECK(rig.last_int_sounds_on == 1u && rig.int_sounds_cb_count == 1);
    V31_CHECK(v31_get_int_sounds_led(&rig.st, 0u) == V31_LED_BRIGHT);
    V31_CHECK(v31_get_int_sounds_led(&rig.st, 1u) == V31_LED_BRIGHT);
    V31_CHECK(v31_get_oled_screen(&rig.st) == V31_OLED_STOCK);

    /* Short press C -> A */
    v31_on_internal_sounds_button(&rig.st, 1u);
    V31_CHECK(v31_on_internal_sounds_button(&rig.st, 0u) == 0u);
    V31_CHECK(v31_get_int_sounds_state(&rig.st) == V31_INT_STATE_A);
    V31_CHECK(rig.st.internal_sounds_on == 0u && rig.st.metro_user_enabled == 0u);
    V31_CHECK(rig.last_int_sounds_on == 0u && rig.int_sounds_cb_count == 2);

    /* Long press A -> B (immediately enables internal sounds + metro; release does NOT short-press) */
    rig.clear_logs();
    v31_on_internal_sounds_button(&rig.st, 1u);
    v31_on_internal_sounds_long_press(&rig.st);
    V31_CHECK(v31_get_int_sounds_state(&rig.st) == V31_INT_STATE_B);
    V31_CHECK(rig.st.internal_sounds_on == 1u && rig.st.metro_user_enabled == 1u);
    V31_CHECK(rig.last_int_sounds_on == 1u && rig.int_sounds_cb_count == 3);
    V31_CHECK(rig.has_midi2(0xCFu, V31_METRO_PROGRAM, V31_DST_BOTH));
    V31_CHECK(v31_get_int_sounds_led(&rig.st, 1u) == V31_LED_BRIGHT);
    V31_CHECK(v31_get_int_sounds_led(&rig.st, 0u) == V31_LED_OFF);
    V31_CHECK(v31_on_internal_sounds_button(&rig.st, 0u) == 1u); /* Suppressed short press! */
    V31_CHECK(v31_get_int_sounds_state(&rig.st) == V31_INT_STATE_B);

    /* Long press B -> B (stays B on release) */
    v31_on_internal_sounds_button(&rig.st, 1u);
    v31_on_internal_sounds_long_press(&rig.st);
    V31_CHECK(v31_on_internal_sounds_button(&rig.st, 0u) == 1u);
    V31_CHECK(v31_get_int_sounds_state(&rig.st) == V31_INT_STATE_B);

    /* Short press B -> C (turns metro OFF, keeps internal sounds ON!) */
    v31_on_internal_sounds_button(&rig.st, 1u);
    V31_CHECK(v31_on_internal_sounds_button(&rig.st, 0u) == 0u);
    V31_CHECK(v31_get_int_sounds_state(&rig.st) == V31_INT_STATE_C);
    V31_CHECK(rig.st.internal_sounds_on == 1u && rig.st.metro_user_enabled == 0u);
    V31_CHECK(rig.int_sounds_cb_count == 3); /* Speaker NOT toggled! */

    /* Long press C -> B (with vol==0 -> restores metro_last_nonzero_vol!) */
    v31_metro_set_volume(&rig.st, 68u);
    v31_metro_set_volume(&rig.st, 0u);
    V31_CHECK(rig.st.metro_vol == 0u && rig.st.metro_last_nonzero_vol == 68u);
    v31_on_internal_sounds_button(&rig.st, 1u);
    v31_on_internal_sounds_long_press(&rig.st);
    V31_CHECK(v31_get_int_sounds_state(&rig.st) == V31_INT_STATE_B);
    V31_CHECK(rig.st.metro_vol == 68u);
    V31_CHECK(v31_on_internal_sounds_button(&rig.st, 0u) == 1u);
    V31_CHECK(v31_get_int_sounds_state(&rig.st) == V31_INT_STATE_B);

    /* Encoder >0 -> 0 exits B -> C; then C -> A; then Encoder 0 -> >0 in State A enters B! */
    v31_on_internal_sounds_button(&rig.st, 1u);
    V31_CHECK(v31_on_encoder(&rig.st, -100) == V31_ACT_METRONOME);
    V31_CHECK(v31_get_int_sounds_state(&rig.st) == V31_INT_STATE_C);
    V31_CHECK(v31_on_internal_sounds_button(&rig.st, 0u) == 1u);
    /* Step C -> A */
    v31_on_internal_sounds_button(&rig.st, 1u);
    v31_on_internal_sounds_button(&rig.st, 0u);
    V31_CHECK(v31_get_int_sounds_state(&rig.st) == V31_INT_STATE_A);
    /* In State A with metro_vol == 0, hold INTERNAL SOUNDS + Encoder CW -> enters State B! */
    v31_on_internal_sounds_button(&rig.st, 1u);
    V31_CHECK(v31_on_encoder(&rig.st, +20) == V31_ACT_METRONOME);
    V31_CHECK(v31_get_int_sounds_state(&rig.st) == V31_INT_STATE_B);
    V31_CHECK(rig.st.internal_sounds_on == 1u && rig.st.metro_vol == 20u);
    V31_CHECK(v31_on_internal_sounds_button(&rig.st, 0u) == 1u);
    V31_CHECK(v31_get_int_sounds_state(&rig.st) == V31_INT_STATE_B);

    /* FAVORITES held suppresses V31_OLED_METRO_DETAIL, long-press, AND short-press regardless of release order */
    v31_on_favorites_button(&rig.st, 1u);
    v31_on_internal_sounds_button(&rig.st, 1u);
    V31_CHECK(v31_get_oled_screen(&rig.st) == V31_OLED_STOCK);
    v31_on_internal_sounds_long_press(&rig.st);
    V31_CHECK(rig.st.int_sounds_long_fired == 0u);
    V31_CHECK(v31_on_internal_sounds_button(&rig.st, 0u) == 1u);
    v31_on_favorites_button(&rig.st, 0u);
    V31_CHECK(v31_get_int_sounds_state(&rig.st) == V31_INT_STATE_B);

    /* Regression: SAVE TO FAV release-order (FAV press -> INT press -> FAV release -> INT release)
     * in BOTH short (<650ms) and long (>=650ms) holds across States A, C, and B must never mutate state! */
    for (int test_case = 0; test_case < 3; ++test_case) {
        rig.init();
        if (test_case == 1) {
            /* State C: ON / OFF */
            v31_on_internal_sounds_button(&rig.st, 1u);
            v31_on_internal_sounds_button(&rig.st, 0u);
        } else if (test_case == 2) {
            /* State B: ON / ON */
            v31_on_internal_sounds_button(&rig.st, 1u);
            v31_on_internal_sounds_long_press(&rig.st);
            v31_on_internal_sounds_button(&rig.st, 0u);
        }
        const V31IntSoundsState st_before = v31_get_int_sounds_state(&rig.st);
        const uint8_t on_before = rig.st.internal_sounds_on;
        const int cb_before = rig.int_sounds_cb_count;

        /* Short (<650ms): FAV press -> INT press -> FAV release -> INT release */
        v31_on_favorites_button(&rig.st, 1u);
        v31_on_internal_sounds_button(&rig.st, 1u);
        v31_on_favorites_button(&rig.st, 0u);
        V31_CHECK(v31_on_internal_sounds_button(&rig.st, 0u) == 1u);
        V31_CHECK(v31_get_int_sounds_state(&rig.st) == st_before);
        V31_CHECK(rig.st.internal_sounds_on == on_before && rig.int_sounds_cb_count == cb_before);

        /* Long (>=650ms): FAV press -> INT press -> FAV release -> long-press tick -> INT release */
        v31_on_favorites_button(&rig.st, 1u);
        v31_on_internal_sounds_button(&rig.st, 1u);
        v31_on_favorites_button(&rig.st, 0u);
        v31_on_internal_sounds_long_press(&rig.st);
        V31_CHECK(rig.st.int_sounds_long_fired == 0u);
        V31_CHECK(v31_on_internal_sounds_button(&rig.st, 0u) == 1u);
        V31_CHECK(v31_get_int_sounds_state(&rig.st) == st_before);
        V31_CHECK(rig.st.internal_sounds_on == on_before && rig.int_sounds_cb_count == cb_before);
    }

    /* FULLSCREEN_BAR takes priority over V31_OLED_METRO_DETAIL */
    while (rig.st.bar_tick != 0u) rig.tick(1);
    v31_arm_slot(&rig.st, 3u);
    V31_CHECK(rig.st.rec_phase == V31_REC_COUNT_IN);
    v31_on_internal_sounds_button(&rig.st, 1u);
    V31_CHECK(v31_get_oled_screen(&rig.st) == V31_OLED_FULLSCREEN_BAR);
    v31_on_internal_sounds_button(&rig.st, 0u);
    v31_cancel_recording(&rig.st);
}

/* ========================================================================= */
/* 6. Pre-Start Held Keys / Pads Alignment at Recording Start        */
/* ========================================================================= */
void v31_prestart_held_capture_tests() {
    TestRig rig;

    /* 1. Melodic key held across COUNT_IN -> RECORDING, released mid-bar -> start_tick=0, dur_ticks=48, plays on Beat 1 */
    rig.init();
    V31_CHECK(v31_arm_slot(&rig.st, 0u) == 1u);
    V31_CHECK(rig.st.rec_phase == V31_REC_COUNT_IN);
    rig.tick(93); /* 3 ticks before Beat 1 */
    V31_CHECK(rig.st.rec_phase == V31_REC_COUNT_IN);
    V31_CHECK(v31_on_key_event(&rig.st, 0u, 1u, 104u) == V31_ACT_PLAYED); /* C3 (48), vel 104 */
    rig.tick(4); /* Finishes count-in (3 ticks) + 1 downbeat tick -> enters RECORDING at rec_ticks=0! */
    V31_CHECK(rig.st.rec_phase == V31_REC_RECORDING && rig.st.rec_ticks == 0u);
    V31_CHECK(rig.st.rec_kind == V31_KIND_MELODIC && rig.st.rec_count == 1u);
    V31_CHECK(rig.st.pool[0].start_tick == 0u && rig.st.pool[0].dur_ticks == V31_DUR_OPEN);
    V31_CHECK(rig.st.pool[0].note == 48u && rig.st.pool[0].vel == 104u);

    rig.tick(48); /* Beat 3: rec_ticks == 48 */
    V31_CHECK(rig.st.rec_ticks == 48u);
    v31_on_key_event(&rig.st, 0u, 0u, 0u); /* Releases & closes duration = 48 */
    V31_CHECK(rig.st.pool[0].dur_ticks == 48u);
    rig.tick(24); /* rec_ticks == 72 (>= 48 -> pads to 1 bar = 96 ticks) */
    v31_stop_recording(&rig.st);
    V31_CHECK(rig.st.loops[0].occupied == 1u && rig.st.loops[0].kind == V31_KIND_MELODIC);
    V31_CHECK(rig.st.loops[0].length_ticks == 96u && rig.st.loops[0].count == 1u);
    V31_CHECK(rig.st.pool[0].start_tick == 0u && rig.st.pool[0].dur_ticks == 48u && rig.st.pool[0].note == 48u && rig.st.pool[0].vel == 104u);

    /* Advance to next Beat 1 -> Loop 1 (Ch 2 = 0x91) MUST fire C3 right on bar_tick == 0, Note Off after 48 ticks */
    while (rig.st.bar_tick != 0u) rig.tick(1);
    rig.clear_logs();
    rig.tick(1); /* Plays play_tick == 0 */
    V31_CHECK(rig.has_midi3(0x91u, 48u, 104u, V31_DST_BOTH));
    rig.clear_logs();
    rig.tick(47);
    V31_CHECK(!rig.has_midi3(0x81u, 48u, 0u, V31_DST_BOTH));
    rig.tick(1);
    V31_CHECK(rig.has_midi3(0x81u, 48u, 0u, V31_DST_BOTH));

    /* 1b. Held melodic key still held at v31_stop_recording() -> closed cleanly at elapsed */
    rig.init();
    V31_CHECK(v31_arm_slot(&rig.st, 0u) == 1u);
    rig.tick(94);
    v31_on_key_event(&rig.st, 4u, 1u, 91u); /* E3 (52) */
    rig.tick(3); /* Enter RECORDING at rec_ticks=0 */
    V31_CHECK(rig.st.rec_phase == V31_REC_RECORDING && rig.st.rec_count == 1u);
    rig.tick(72); /* Still held! */
    v31_stop_recording(&rig.st);
    V31_CHECK(rig.st.loops[0].occupied == 1u && rig.st.loops[0].count == 1u);
    V31_CHECK(rig.st.pool[0].start_tick == 0u && rig.st.pool[0].dur_ticks == 72u && rig.st.pool[0].note == 52u);
    v31_on_key_event(&rig.st, 4u, 0u, 0u);

    /* 2. Chord Pad (DRUMS mode, 3-note triad) held across COUNT_IN -> RECORDING */
    rig.init();
    V31_CHECK(v31_set_focus_mode(&rig.st, V31_FOCUS_DRUMS) == 1u);
    V31_CHECK(v31_arm_slot(&rig.st, 0u) == 1u);
    rig.tick(94);
    V31_CHECK(v31_on_pad_event(&rig.st, 0u, 1u, 99u) == V31_ACT_PLAYED); /* PAD 1 Major I: [48, 52, 55] */
    rig.tick(3); /* Enter RECORDING at rec_ticks=0 */
    V31_CHECK(rig.st.rec_phase == V31_REC_RECORDING && rig.st.rec_kind == V31_KIND_MELODIC);
    V31_CHECK(rig.st.rec_count == 3u);
    for (uint16_t i = 0u; i < 3u; ++i) {
        V31_CHECK(rig.st.pool[i].start_tick == 0u && rig.st.pool[i].dur_ticks == V31_DUR_OPEN && rig.st.pool[i].vel == 99u);
    }
    V31_CHECK(rig.st.pool[0].note == 48u && rig.st.pool[1].note == 52u && rig.st.pool[2].note == 55u);
    rig.tick(48);
    v31_on_pad_event(&rig.st, 0u, 0u, 0u);
    for (uint16_t i = 0u; i < 3u; ++i) {
        V31_CHECK(rig.st.pool[i].dur_ticks == 48u);
    }
    rig.tick(24);
    v31_stop_recording(&rig.st);
    V31_CHECK(rig.st.loops[0].occupied == 1u && rig.st.loops[0].count == 3u);

    /* 2b. Two overlapping Chord Pads sharing pitches (PAD 1 [48,52,55] + PAD 3 [52,55,59]) -> ZERO duplicates at tick 0! */
    rig.init();
    V31_CHECK(v31_set_focus_mode(&rig.st, V31_FOCUS_DRUMS) == 1u);
    V31_CHECK(v31_arm_slot(&rig.st, 0u) == 1u);
    rig.tick(94);
    v31_on_pad_event(&rig.st, 0u, 1u, 90u); /* [48, 52, 55] */
    v31_on_pad_event(&rig.st, 2u, 1u, 95u); /* [52, 55, 59] */
    rig.tick(3); /* Enter RECORDING */
    V31_CHECK(rig.st.rec_phase == V31_REC_RECORDING && rig.st.rec_count == 4u); /* Strictly 4 unique notes, NOT 6! */
    V31_CHECK(rig.st.pool[0].note == 48u && rig.st.pool[1].note == 52u &&
              rig.st.pool[2].note == 55u && rig.st.pool[3].note == 59u);
    for (uint16_t i = 0u; i < 4u; ++i) {
        V31_CHECK(rig.st.pool[i].start_tick == 0u && rig.st.pool[i].dur_ticks == V31_DUR_OPEN);
    }
    rig.tick(24);
    v31_on_pad_event(&rig.st, 0u, 0u, 0u); /* Release PAD 1: closes 48 (dur=24); 52 & 55 still held by PAD 3! */
    V31_CHECK(rig.st.pool[0].dur_ticks == 24u);
    V31_CHECK(rig.st.pool[1].dur_ticks == V31_DUR_OPEN && rig.st.pool[2].dur_ticks == V31_DUR_OPEN &&
              rig.st.pool[3].dur_ticks == V31_DUR_OPEN);
    rig.tick(24);
    v31_on_pad_event(&rig.st, 2u, 0u, 0u); /* Release PAD 3: closes 52, 55, 59 (dur=48) */
    V31_CHECK(rig.st.pool[1].dur_ticks == 48u && rig.st.pool[2].dur_ticks == 48u && rig.st.pool[3].dur_ticks == 48u);
    rig.tick(12);
    v31_stop_recording(&rig.st);
    V31_CHECK(rig.st.loops[0].occupied == 1u && rig.st.loops[0].count == 4u);

    /* 3. Drum Pad (KEYS mode, NR OFF) held across COUNT_IN -> RECORDING -> V31_KIND_DRUMS at start_tick=0 */
    rig.init();
    V31_CHECK(v31_arm_slot(&rig.st, 0u) == 1u);
    rig.tick(94);
    V31_CHECK(v31_on_pad_event(&rig.st, 0u, 1u, 118u) == V31_ACT_PLAYED); /* Kick 36 */
    rig.tick(3); /* Enter RECORDING */
    V31_CHECK(rig.st.rec_phase == V31_REC_RECORDING && rig.st.rec_kind == V31_KIND_DRUMS && rig.st.rec_count == 1u);
    V31_CHECK(rig.st.pool[0].start_tick == 0u && rig.st.pool[0].note == 36u && rig.st.pool[0].vel == 118u);
    rig.tick(12);
    v31_on_pad_event(&rig.st, 0u, 0u, 0u);
    V31_CHECK(rig.st.pool[0].dur_ticks == 12u);
    rig.tick(48);
    v31_stop_recording(&rig.st);
    V31_CHECK(rig.st.loops[0].occupied == 1u && rig.st.loops[0].kind == V31_KIND_DRUMS && rig.st.loops[0].count == 1u);

    /* 4. Key pressed & released BEFORE recording starts -> NOT captured */
    rig.init();
    V31_CHECK(v31_arm_slot(&rig.st, 0u) == 1u);
    rig.tick(90);
    v31_on_key_event(&rig.st, 0u, 1u, 100u);
    rig.tick(2);
    v31_on_key_event(&rig.st, 0u, 0u, 0u); /* Released 4 ticks before Beat 1 */
    rig.tick(5); /* Enter RECORDING */
    V31_CHECK(rig.st.rec_phase == V31_REC_RECORDING && rig.st.rec_count == 0u && rig.st.rec_kind == V31_KIND_NONE);
    v31_cancel_recording(&rig.st);

    /* 5. DRUMS-mode PADS A/B audition key held across COUNT_IN -> RECORDING -> NOT captured */
    rig.init();
    V31_CHECK(v31_set_focus_mode(&rig.st, V31_FOCUS_DRUMS) == 1u);
    V31_CHECK(v31_arm_slot(&rig.st, 0u) == 1u);
    rig.tick(93);
    v31_on_pads_ab_button(&rig.st, 1u);
    V31_CHECK(v31_on_key_event(&rig.st, 2u, 1u, 100u) == V31_ACT_SECONDARY); /* Audition D major */
    rig.tick(4); /* Enter RECORDING while audition key is held */
    V31_CHECK(rig.st.rec_phase == V31_REC_RECORDING && rig.st.rec_count == 0u && rig.st.rec_kind == V31_KIND_NONE);
    v31_on_key_event(&rig.st, 2u, 0u, 0u);
    v31_on_pads_ab_button(&rig.st, 0u);
    v31_cancel_recording(&rig.st);

    /* 6. Held drum pad / key with Drums NR ON -> NOT double-captured in v31_enter_recording() */
    rig.init();
    V31_CHECK(v31_set_focus_mode(&rig.st, V31_FOCUS_DRUMS) == 1u);
    v31_on_arp_button_toggle(&rig.st); /* drums_nr_enabled = 1 */
    V31_CHECK(v31_set_focus_mode(&rig.st, V31_FOCUS_KEYS) == 1u);
    V31_CHECK(v31_arm_slot(&rig.st, 0u) == 1u);
    rig.tick(90);
    v31_on_pad_event(&rig.st, 0u, 1u, 100u); /* Deferred NR drum pad */
    /* Also test already-sounded NR drum pad (nr_deferred_mask bit cleared after an NR step during count-in) */
    v31_on_drums_nr_step(&rig.st, 0u);
    V31_CHECK((rig.st.nr_deferred_mask & (1ULL << V31_NUM_KEYS)) == 0u);
    rig.tick(7); /* Enter RECORDING */
    V31_CHECK(rig.st.rec_phase == V31_REC_RECORDING && rig.st.rec_count == 0u && rig.st.rec_kind == V31_KIND_NONE);
    /* Now synchronous Beat-1 NR step records single exact hit at start_tick=0 */
    v31_on_drums_nr_step(&rig.st, 0u);
    V31_CHECK(rig.st.rec_count == 1u && rig.st.pool[0].start_tick == 0u);
    v31_on_pad_event(&rig.st, 0u, 0u, 0u);
    v31_cancel_recording(&rig.st);

    /* 7. Held melodic key with Keys Arp ON -> NOT double-captured; Chord Pad in DRUMS with arp_enabled=1 IS captured */
    rig.init();
    v31_on_arp_button_toggle(&rig.st); /* arp_enabled = 1 in KEYS mode */
    V31_CHECK(v31_arm_slot(&rig.st, 0u) == 1u);
    rig.tick(94);
    v31_on_key_event(&rig.st, 0u, 1u, 100u);
    rig.tick(3); /* Enter RECORDING */
    V31_CHECK(rig.st.rec_phase == V31_REC_RECORDING && rig.st.rec_count == 0u && rig.st.rec_kind == V31_KIND_NONE);
    v31_on_key_event(&rig.st, 0u, 0u, 0u);
    v31_cancel_recording(&rig.st);

    /* Switch to DRUMS (arp_enabled stays 1, but suspended) -> held Chord Pad MUST still be captured! */
    V31_CHECK(v31_set_focus_mode(&rig.st, V31_FOCUS_DRUMS) == 1u);
    while (rig.st.bar_tick != 0u) rig.tick(1);
    V31_CHECK(v31_arm_slot(&rig.st, 0u) == 1u);
    rig.tick(94);
    v31_on_pad_event(&rig.st, 0u, 1u, 102u);
    rig.tick(3);
    V31_CHECK(rig.st.rec_phase == V31_REC_RECORDING && rig.st.rec_kind == V31_KIND_MELODIC && rig.st.rec_count == 3u);
    v31_on_pad_event(&rig.st, 0u, 0u, 0u);
    v31_cancel_recording(&rig.st);

    /* 8. Mixed held key + drum pad respects rec_kind lock; pool-full auto-finalize exits cleanly */
    rig.init();
    V31_CHECK(v31_arm_slot(&rig.st, 0u) == 1u);
    rig.tick(94);
    v31_on_key_event(&rig.st, 0u, 1u, 100u); /* Slot 0: Melodic */
    v31_on_pad_event(&rig.st, 0u, 1u, 110u); /* Slot 25: Drums */
    rig.tick(3);
    V31_CHECK(rig.st.rec_phase == V31_REC_RECORDING && rig.st.rec_kind == V31_KIND_MELODIC && rig.st.rec_count == 1u);
    V31_CHECK(rig.st.pool[0].note == 48u);
    v31_flush_all_live_held(&rig.st);
    v31_cancel_recording(&rig.st);

    /* Pool near-full (only 2 slots left) + 3-note Chord Pad held across COUNT_IN -> RECORDING */
    rig.init();
    V31_CHECK(v31_set_focus_mode(&rig.st, V31_FOCUS_DRUMS) == 1u);
    rig.st.pool_used = (uint16_t)(V31_MAX_NOTES - 2u);
    V31_CHECK(v31_arm_slot(&rig.st, 0u) == 1u);
    rig.tick(94);
    v31_on_pad_event(&rig.st, 0u, 1u, 100u);
    rig.tick(3); /* 2nd note hits V31_MAX_NOTES -> auto-finalize -> rec_ticks==0 < 48 -> cancels cleanly! */
    V31_CHECK(rig.st.rec_phase == V31_REC_IDLE);
    V31_CHECK(rig.st.pool_used == (uint16_t)(V31_MAX_NOTES - 2u));
    v31_on_pad_event(&rig.st, 0u, 0u, 0u);
}

/* ============================================================================
 * Suite 7: v31_f1_f4_f6_f7_f8_unit_tests (F1, F4, F6, F7, F8)
 * ============================================================================ */
void v31_f1_f4_f6_f7_f8_unit_tests() {
    TestRig rig;

    /* ---- F1: Smooth Voice-Led Chords in Bank B ---- */
    {
        uint8_t n[3];
        /* C3 (48): F -> {C3,F3,A3}, G -> {D3,G3,B3}, Am -> {C3,E3,A3}, B° -> {D3,F3,B3}, PAD 8 unwrapped */
        v31_get_chord_notes(1u, 3u, 48u, n);
        V31_CHECK(n[0] == 48u && n[1] == 53u && n[2] == 57u);
        v31_get_chord_notes(1u, 4u, 48u, n);
        V31_CHECK(n[0] == 50u && n[1] == 55u && n[2] == 59u);
        v31_get_chord_notes(1u, 5u, 48u, n);
        V31_CHECK(n[0] == 48u && n[1] == 52u && n[2] == 57u);
        v31_get_chord_notes(1u, 6u, 48u, n);
        V31_CHECK(n[0] == 50u && n[1] == 53u && n[2] == 59u);
        v31_get_chord_notes(1u, 7u, 48u, n);
        V31_CHECK(n[0] == 60u && n[1] == 64u && n[2] == 67u);

        /* Verify all PAD 1..7 in Bank B stay strictly within [base .. base+11] and ascending */
        for (uint8_t base : {uint8_t{48u}, uint8_t{55u}, uint8_t{60u}}) {
            for (uint8_t p = 0u; p < 7u; ++p) {
                v31_get_chord_notes(1u, p, base, n);
                V31_CHECK(n[0] >= base && n[2] <= (uint8_t)(base + 11u));
                V31_CHECK(n[0] < n[1] && n[1] < n[2]);
            }
        }
        /* Near-127 clamping stays <= 127 and monotonic */
        v31_get_chord_notes(1u, 5u, 122u, n);
        V31_CHECK(n[0] == 122u && n[1] == 126u && n[2] == 127u);
    }

    /* ---- F4 / #4: Soft & Full Quantization via NOTE REPEAT + [C3..F3] ---- */
    {
        rig.init();
        V31_CHECK(rig.st.quantize_mode == 0u && rig.st.quantize_strength == 0u);

        /* Exact sequence: OFF -> NR+C -> Q1/4 50% -> NR+C# -> Q1/4T 50% -> 75% -> 100% -> OFF */
        v31_on_note_repeat_button(&rig.st, 1u);
        rig.clear_logs();
        V31_CHECK(v31_on_key_event(&rig.st, 0u, 1u, 100u) == V31_ACT_LOOPER);
        V31_CHECK(v31_on_key_event(&rig.st, 0u, 0u, 0u) == V31_ACT_LOOPER);
        V31_CHECK(rig.st.quantize_mode == 1u && rig.st.quantize_strength == 1u); /* Q1/4 50% */
        V31_CHECK(rig.midi.empty());

        V31_CHECK(v31_on_key_event(&rig.st, 1u, 1u, 100u) == V31_ACT_LOOPER);
        V31_CHECK(v31_on_key_event(&rig.st, 1u, 0u, 0u) == V31_ACT_LOOPER);
        V31_CHECK(rig.st.quantize_mode == 2u && rig.st.quantize_strength == 1u); /* Q1/4T 50% */
        V31_CHECK(rig.midi.empty());

        V31_CHECK(v31_on_key_event(&rig.st, 1u, 1u, 100u) == V31_ACT_LOOPER);
        V31_CHECK(v31_on_key_event(&rig.st, 1u, 0u, 0u) == V31_ACT_LOOPER);
        V31_CHECK(rig.st.quantize_mode == 2u && rig.st.quantize_strength == 2u); /* Q1/4T 75% */

        V31_CHECK(v31_on_key_event(&rig.st, 1u, 1u, 100u) == V31_ACT_LOOPER);
        V31_CHECK(v31_on_key_event(&rig.st, 1u, 0u, 0u) == V31_ACT_LOOPER);
        V31_CHECK(rig.st.quantize_mode == 2u && rig.st.quantize_strength == 3u); /* Q1/4T 100% */

        V31_CHECK(v31_on_key_event(&rig.st, 1u, 1u, 100u) == V31_ACT_LOOPER);
        V31_CHECK(v31_on_key_event(&rig.st, 1u, 0u, 0u) == V31_ACT_LOOPER);
        V31_CHECK(rig.st.quantize_mode == 0u && rig.st.quantize_strength == 0u); /* OFF */
        V31_CHECK(rig.midi.empty());

        /* Works in DRUMS mode too; FAV held blocks quantize toggle */
        v31_on_note_repeat_button(&rig.st, 0u);
        V31_CHECK(v31_set_focus_mode(&rig.st, V31_FOCUS_DRUMS) == 1u);
        v31_on_note_repeat_button(&rig.st, 1u);
        v31_on_favorites_button(&rig.st, 1u);
        v31_on_key_event(&rig.st, 0u, 1u, 100u);
        v31_on_key_event(&rig.st, 0u, 0u, 0u);
        V31_CHECK(rig.st.quantize_mode == 0u && rig.st.quantize_strength == 0u); /* Blocked while FAV held */
        v31_on_favorites_button(&rig.st, 0u);

        /* Enable Q1/4 100% (step 24: 3 taps -> 50%, 75%, 100%) and verify snap, wrap-to-0, and dedup */
        for (int t = 0; t < 3; ++t) {
            V31_CHECK(v31_on_key_event(&rig.st, 0u, 1u, 100u) == V31_ACT_LOOPER);
            V31_CHECK(v31_on_key_event(&rig.st, 0u, 0u, 0u) == V31_ACT_LOOPER);
        }
        V31_CHECK(rig.st.quantize_mode == 1u && rig.st.quantize_strength == 3u);
        v31_on_note_repeat_button(&rig.st, 0u);
        V31_CHECK(v31_set_focus_mode(&rig.st, V31_FOCUS_KEYS) == 1u);

        while (rig.st.bar_tick != 0u) rig.tick(1);
        rig.enter_recording_at_downbeat(0u);
        /* Tick 5: C3 (48), vel 70, dur 3 -> snaps to 0 */
        rig.tick(5);
        v31_on_key_event(&rig.st, 0u, 1u, 70u);
        rig.tick(3);
        v31_on_key_event(&rig.st, 0u, 0u, 0u);
        /* Tick 19: E3 (52), vel 80, dur 10 -> snaps to 24 */
        rig.tick(11); /* rec_ticks == 19 */
        v31_on_key_event(&rig.st, 4u, 1u, 80u);
        rig.tick(10); /* rec_ticks == 29 */
        v31_on_key_event(&rig.st, 4u, 0u, 0u);
        /* Tick 30: E3 (52), vel 115, dur 6 -> snaps to 24 (COLLIDES with E3@24 -> keeps vel 115, dur 10!) */
        rig.tick(1); /* rec_ticks == 30 */
        v31_on_key_event(&rig.st, 4u, 1u, 115u);
        rig.tick(6); /* rec_ticks == 36 */
        v31_on_key_event(&rig.st, 4u, 0u, 0u);
        /* Tick 31-ish -> actually tick 36: G3 (55) at tick 36 -> (36+12)/24*24 = 48 (different pitch) */
        v31_on_key_event(&rig.st, 7u, 1u, 90u);
        rig.tick(4); /* rec_ticks == 40 */
        v31_on_key_event(&rig.st, 7u, 0u, 0u);
        /* Tick 90: C3 (48), vel 120, dur 5 -> (90+12)/24*24 = 96 >= 96 -> WRAPS TO 0 & COLLIDES with C3@0! */
        rig.tick(50); /* rec_ticks == 90 */
        v31_on_key_event(&rig.st, 0u, 1u, 120u);
        rig.tick(5); /* rec_ticks == 95 (1 bar = 96 ticks on stop) */
        v31_on_key_event(&rig.st, 0u, 0u, 0u);
        v31_stop_recording(&rig.st);

        V31_CHECK(rig.st.loops[0].occupied == 1u);
        V31_CHECK(rig.st.loops[0].length_ticks == 96u);
        /* 5 recorded notes collapsed to 3 unique (start_tick, note): (0,48), (24,52), (48,55) */
        V31_CHECK(rig.st.loops[0].count == 3u);
        V31_CHECK(rig.st.pool_used == 3u);
        const V31NoteEvent *ev = &rig.st.pool[rig.st.loops[0].start_idx];
        V31_CHECK(ev[0].start_tick == 0u  && ev[0].note == 48u && ev[0].vel == 120u && ev[0].dur_ticks == 5u);
        V31_CHECK(ev[1].start_tick == 24u && ev[1].note == 52u && ev[1].vel == 115u && ev[1].dur_ticks == 10u);
        V31_CHECK(ev[2].start_tick == 48u && ev[2].note == 55u && ev[2].vel == 90u  && ev[2].dur_ticks == 4u);
    }

    /* ---- F-CHORD (F6 removed): No Dim Golden Chord Guide LEDs; Chord Pads Bank A/B & Overlays Intact ---- */
    {
        rig.init();
        uint8_t lvls[V31_NUM_PADS];

        /* KEYS focus -> STOCK */
        V31_CHECK(v31_get_pad_leds(&rig.st, 1u, lvls) == V31_PAD_LED_STOCK);

        /* Switch to DRUMS focus -> NO dim guide LEDs (remains STOCK) */
        V31_CHECK(v31_set_focus_mode(&rig.st, V31_FOCUS_DRUMS) == 1u);
        V31_CHECK(v31_get_pad_leds(&rig.st, 1u, lvls) == V31_PAD_LED_STOCK);

        /* Press PAD 3 & PAD 4 in Bank A -> plays 3-note triads on Ch 1; pad LED mode stays STOCK */
        rig.clear_logs();
        V31_CHECK(v31_on_pad_event(&rig.st, 2u, 1u, 100u) == V31_ACT_PLAYED);
        V31_CHECK(v31_on_pad_event(&rig.st, 3u, 1u, 100u) == V31_ACT_PLAYED);
        V31_CHECK(rig.count_status(0x90u | V31_CH_LIVE_KEYS) == 6);
        V31_CHECK(v31_get_pad_leds(&rig.st, 1u, lvls) == V31_PAD_LED_STOCK);
        v31_on_pad_event(&rig.st, 2u, 0u, 0u);
        v31_on_pad_event(&rig.st, 3u, 0u, 0u);
        V31_CHECK(v31_get_pad_leds(&rig.st, 1u, lvls) == V31_PAD_LED_STOCK);

        /* Toggle Chord Pads Bank A -> Bank B via PADS A/B -> plays voice-led triad on Ch 1 */
        v31_on_pads_ab_button(&rig.st, 1u);
        v31_on_pads_ab_button(&rig.st, 0u);
        V31_CHECK(rig.st.chord_bank == 1u);
        rig.clear_logs();
        V31_CHECK(v31_on_pad_event(&rig.st, 3u, 1u, 100u) == V31_ACT_PLAYED);
        V31_CHECK(rig.count_status(0x90u | V31_CH_LIVE_KEYS) == 3);
        v31_on_pad_event(&rig.st, 3u, 0u, 0u);

        /* Overlays still preempt cleanly */
        v31_on_full_level_button(&rig.st, 1u);
        V31_CHECK(v31_get_pad_leds(&rig.st, 1u, lvls) == V31_PAD_LED_CURVES);
        v31_on_full_level_button(&rig.st, 0u);
        v31_on_note_repeat_button(&rig.st, 1u);
        V31_CHECK(v31_get_pad_leds(&rig.st, 1u, lvls) == V31_PAD_LED_LOOPER);
        v31_on_note_repeat_button(&rig.st, 0u);
        v31_on_favorites_button(&rig.st, 1u);
        V31_CHECK(v31_get_pad_leds(&rig.st, 1u, lvls) == V31_PAD_LED_STOCK);
        v31_on_favorites_button(&rig.st, 0u);
        V31_CHECK(v31_get_pad_leds(&rig.st, 1u, lvls) == V31_PAD_LED_STOCK);
    }

    /* ---- F7: Smart Phrase-Start Sync Only When All Un-Muted Loops Aligned & Divisible ---- */
    {
        auto make_loop = [&](uint8_t slot, uint16_t bars, uint16_t pt, uint8_t muted = 0u) {
            V31LoopSlot &lp = rig.st.loops[slot];
            lp.occupied = 1u;
            lp.muted = muted;
            lp.length_ticks = (uint16_t)(bars * V31_TICKS_PER_BAR);
            lp.play_tick = pt;
            lp.kind = V31_KIND_MELODIC;
            lp.volume = 100u;
        };

        /* Empty & 1-bar only -> NOT phrase-synced (immediate next-bar count-in) */
        rig.init();
        uint16_t ml = 0u, rt = 0u;
        V31_CHECK(v31_is_phrase_synced(&rig.st, &ml, &rt) == 0u);
        V31_CHECK(v31_can_enter_count_in_now(&rig.st) == 1u);
        make_loop(0u, 1u, 0u);
        V31_CHECK(v31_is_phrase_synced(&rig.st, &ml, &rt) == 0u);
        V31_CHECK(v31_can_enter_count_in_now(&rig.st) == 1u);

        /* Aligned {1, 2, 3, 6} bars -> synced, max_len = 576; enters count-in ONLY at ref_tick == 480 */
        rig.init();
        const uint16_t ref6 = 480u; /* Bar 6 downbeat (576 - 96) */
        make_loop(0u, 1u, (uint16_t)(ref6 % 96u));
        make_loop(1u, 2u, (uint16_t)(ref6 % 192u));
        make_loop(2u, 3u, (uint16_t)(ref6 % 288u));
        make_loop(3u, 6u, ref6);
        V31_CHECK(v31_is_phrase_synced(&rig.st, &ml, &rt) == 1u && ml == 576u && rt == 480u);
        V31_CHECK(v31_can_enter_count_in_now(&rig.st) == 1u);
        /* At Bar 5 downbeat (384) -> still synced, NOT ready to enter count-in yet! */
        rig.st.loops[0].play_tick = 384u % 96u;
        rig.st.loops[1].play_tick = 384u % 192u;
        rig.st.loops[2].play_tick = 384u % 288u;
        rig.st.loops[3].play_tick = 384u;
        V31_CHECK(v31_is_phrase_synced(&rig.st, &ml, &rt) == 1u && ml == 576u && rt == 384u);
        V31_CHECK(v31_can_enter_count_in_now(&rig.st) == 0u);

        /* Aligned {1, 3, 9} bars -> synced, max_len = 864 */
        rig.init();
        make_loop(0u, 1u, 0u);
        make_loop(1u, 3u, 192u);
        make_loop(2u, 9u, 768u); /* 768 % 288 == 192, 768 == 864 - 96 */
        V31_CHECK(v31_is_phrase_synced(&rig.st, &ml, &rt) == 1u && ml == 864u && rt == 768u);
        V31_CHECK(v31_can_enter_count_in_now(&rig.st) == 1u);

        /* Non-divisible {2, 3} bars -> NOT synced (falls back to immediate next-bar count-in) */
        rig.init();
        make_loop(0u, 2u, 0u);
        make_loop(1u, 3u, 0u);
        V31_CHECK(v31_is_phrase_synced(&rig.st, &ml, &rt) == 0u);
        V31_CHECK(v31_can_enter_count_in_now(&rig.st) == 1u);

        /* Divisible {2, 4} bars with phase offset -> NOT synced */
        rig.init();
        make_loop(0u, 2u, 96u);
        make_loop(1u, 4u, 0u);
        V31_CHECK(v31_is_phrase_synced(&rig.st, &ml, &rt) == 0u);
        V31_CHECK(v31_can_enter_count_in_now(&rig.st) == 1u);

        /* Muted non-divisible loop ignored! {3-bar MUTED, 4-bar unmuted} -> synced to 4-bar! */
        rig.init();
        make_loop(0u, 3u, 96u, 1u); /* muted */
        make_loop(1u, 4u, 288u, 0u);
        V31_CHECK(v31_is_phrase_synced(&rig.st, &ml, &rt) == 1u && ml == 384u && rt == 288u);
        V31_CHECK(v31_can_enter_count_in_now(&rig.st) == 1u);

        /* Exact tick-by-tick phrase-start sync with a 4-bar loop (384 ticks) */
        rig.init();
        rig.st.pool[0] = {0u, 10u, 60u, 110u};
        rig.st.pool_used = 1u;
        make_loop(0u, 4u, 0u, 0u);
        rig.st.loops[0].start_idx = 0u;
        rig.st.loops[0].count = 1u;

        /* Arm slot 1 at play_tick==0 (Bar 1 downbeat) -> MUST stay ARMED_WAIT_BAR, NOT jump to COUNT_IN! */
        V31_CHECK(rig.st.bar_tick == 0u);
        V31_CHECK(v31_arm_slot(&rig.st, 1u) == 1u);
        V31_CHECK(rig.st.rec_phase == V31_REC_ARMED_WAIT_BAR);

        /* Advance through Bar 1 (96), Bar 2 (96), Bar 3 (96) = 288 ticks -> still ARMED_WAIT_BAR! */
        rig.tick(288);
        V31_CHECK(rig.st.bar_tick == 0u && rig.st.loops[0].play_tick == 288u);
        V31_CHECK(rig.st.rec_phase == V31_REC_ARMED_WAIT_BAR);

        /* Tick 288 (Bar 4 downbeat) -> enters COUNT_IN! */
        rig.tick(1);
        V31_CHECK(rig.st.rec_phase == V31_REC_COUNT_IN);
        V31_CHECK(rig.st.rec_ticks == 1u && rig.st.loops[0].play_tick == 289u);

        /* Remaining 95 ticks of Bar 4 -> still COUNT_IN, loops[0].play_tick wraps to 0! */
        rig.tick(95);
        V31_CHECK(rig.st.rec_phase == V31_REC_COUNT_IN);
        V31_CHECK(rig.st.rec_ticks == 96u && rig.st.bar_tick == 0u && rig.st.loops[0].play_tick == 0u);

        /* Next tick -> enters RECORDING dead-on Loop 0 Bar 1 Beat 1 (play_tick 0 -> emits 0x91 60)! */
        rig.clear_logs();
        rig.tick(1);
        V31_CHECK(rig.st.rec_phase == V31_REC_RECORDING && rig.st.rec_ticks == 0u);
        V31_CHECK(rig.has_midi3(0x91u, 60u, 110u, V31_DST_BOTH)); /* Loop 0 Bar 1 Beat 1 simultaneous! */
        V31_CHECK(rig.st.loops[0].play_tick == 1u);
        v31_cancel_recording(&rig.st);
    }

    /* ---- F8: Mid-Recording Fast Retake (FULL LEVEL + NOTE REPEAT while recording) ---- */
    {
        rig.init();
        rig.enter_recording_at_downbeat(2u); /* Record into slot 2 (L3) */
        v31_on_key_event(&rig.st, 0u, 1u, 100u);
        rig.tick(10);
        v31_on_key_event(&rig.st, 0u, 0u, 0u);
        rig.tick(5); /* bar_tick == 16 != 0 -> re-arm enters ARMED_WAIT_BAR */
        V31_CHECK(rig.st.pool_used == 1u && rig.st.rec_count == 1u);

        /* Press FULL LEVEL then NOTE REPEAT mid-recording -> retake! */
        V31_CHECK(v31_on_full_level_button(&rig.st, 1u) == 0u);
        V31_CHECK(v31_on_note_repeat_button(&rig.st, 1u) == V31_ACT_LOOPER);
        V31_CHECK(rig.st.pool_used == 0u); /* Previous bad take discarded cleanly! */
        V31_CHECK(rig.st.loops[2].occupied == 0u);
        V31_CHECK(rig.st.rec_slot == 2u); /* Same slot re-armed! */
        V31_CHECK(rig.st.rec_phase == V31_REC_ARMED_WAIT_BAR);
        V31_CHECK(rig.st.toast_active == 1u && rig.st.toast_type == V31_TOAST_RETAKE);
        V31_CHECK(v31_get_oled_screen(&rig.st) == V31_OLED_TOAST); /* RETAKE toast prioritized over ARM! */
        V31_CHECK(v31_on_note_repeat_button(&rig.st, 0u) == V31_ACT_LOOPER);
        V31_CHECK(v31_on_full_level_button(&rig.st, 0u) == 1u); /* FULL LEVEL toggle suppressed! */

        /* Even if COUNT_IN starts before toast expires, toast stays prioritized until cleared */
        while (rig.st.rec_phase != V31_REC_COUNT_IN) rig.tick(1);
        V31_CHECK(v31_get_oled_screen(&rig.st) == V31_OLED_TOAST);
        v31_clear_toast(&rig.st);
        V31_CHECK(v31_get_oled_screen(&rig.st) == V31_OLED_FULLSCREEN_BAR);

        /* Cancel re-armed take clears cleanly */
        v31_cancel_recording(&rig.st);
        V31_CHECK(rig.st.rec_phase == V31_REC_IDLE);

        /* Idle FULL LEVEL + NOTE REPEAT remains unchanged (arms first empty slot, NO retake toast) */
        V31_CHECK(v31_on_full_level_button(&rig.st, 1u) == 0u);
        V31_CHECK(v31_on_note_repeat_button(&rig.st, 1u) == V31_ACT_LOOPER);
        V31_CHECK(rig.st.rec_slot == 0u && rig.st.rec_phase != V31_REC_IDLE);
        V31_CHECK(rig.st.toast_type != V31_TOAST_RETAKE);
        v31_on_note_repeat_button(&rig.st, 0u);
        V31_CHECK(v31_on_full_level_button(&rig.st, 0u) == 1u);
        v31_cancel_recording(&rig.st);
    }
}

/* ============================================================================
 * Suite 8: v31_quantize_upgrades_unit_tests (#1, #4, #5)
 * ============================================================================ */
void v31_quantize_upgrades_unit_tests() {
    TestRig rig;

    auto set_quant = [&](uint8_t key_idx, uint8_t strength) {
        rig.st.quantize_mode = 0u;
        rig.st.quantize_strength = 0u;
        if (strength == 0u) return;
        v31_on_note_repeat_button(&rig.st, 1u);
        for (uint8_t s = 0u; s < strength; ++s) {
            V31_CHECK(v31_on_key_event(&rig.st, key_idx, 1u, 100u) == V31_ACT_LOOPER);
            V31_CHECK(v31_on_key_event(&rig.st, key_idx, 0u, 0u) == V31_ACT_LOOPER);
        }
        v31_on_note_repeat_button(&rig.st, 0u);
        v31_clear_toast(&rig.st);
    };

    /* ---- #1: Wrap-Before-Clamp Duration Fix on is_trim ---- */
    {
        /* 1a. Note at 94t held 20t on trimmed 1.2-bar loop (elapsed=115t, is_trim=1, len=96t) -> wraps to 0t with full 20t! */
        rig.init();
        set_quant(0u, 3u); /* Q1/4 100% */
        rig.enter_recording_at_downbeat(0u);
        rig.tick(94); /* rec_ticks == 94 */
        v31_on_key_event(&rig.st, 0u, 1u, 105u); /* C3 at 94t */
        rig.tick(20); /* rec_ticks == 114 */
        v31_on_key_event(&rig.st, 0u, 0u, 0u);   /* dur == 20t */
        rig.tick(1);  /* elapsed == 115t (1 bar + 19t < 48t -> is_trim=1, length=96t) */
        v31_stop_recording(&rig.st);

        V31_CHECK(rig.st.loops[0].occupied == 1u);
        V31_CHECK(rig.st.loops[0].length_ticks == 96u);
        V31_CHECK(rig.st.loops[0].count == 1u);
        const V31NoteEvent &e0 = rig.st.pool[rig.st.loops[0].start_idx];
        V31_CHECK(e0.start_tick == 0u && e0.note == 48u && e0.dur_ticks == 20u); /* NOT chopped to 2t! */

        /* 1b. Open (V31_DUR_OPEN) note at 94t stopped at elapsed=110t (1.15 bars, is_trim=1) -> full 16t, trailing >=96t dropped */
        rig.init();
        set_quant(0u, 3u); /* Q1/4 100% */
        rig.enter_recording_at_downbeat(0u);
        rig.tick(94); /* rec_ticks == 94 */
        v31_on_key_event(&rig.st, 0u, 1u, 110u); /* C3 at 94t, held open past 96t! */
        rig.tick(6);  /* rec_ticks == 100 (>= 96t -> must be discarded on is_trim) */
        v31_on_key_event(&rig.st, 4u, 1u, 90u);
        rig.tick(10); /* elapsed == 110t (1 bar + 14t -> is_trim=1, length=96t) */
        v31_stop_recording(&rig.st);
        v31_on_key_event(&rig.st, 0u, 0u, 0u);
        v31_on_key_event(&rig.st, 4u, 0u, 0u);

        V31_CHECK(rig.st.loops[0].occupied == 1u);
        V31_CHECK(rig.st.loops[0].length_ticks == 96u);
        V31_CHECK(rig.st.loops[0].count == 1u);
        const V31NoteEvent &e1 = rig.st.pool[rig.st.loops[0].start_idx];
        V31_CHECK(e1.start_tick == 0u && e1.note == 48u && e1.dur_ticks == 16u); /* 110 - 94 = 16t, NOT 2t! */
    }

    /* ---- #4: Soft Quantize Cycle, Sticky Quantize Screen, Instant Pad Override & Proportional Pull Math ---- */
    {
        rig.init();
        V31_CHECK(rig.st.quantize_mode == 0u && rig.st.quantize_strength == 0u);
        V31_CHECK(rig.st.nr_quant_view == 0u && rig.st.swing_offset == 0u);
        V31_CHECK(v31_get_oled_screen(&rig.st) == V31_OLED_STOCK);

        /* Hold NR -> Overview; tap C3 -> 50% + sticky V31_OLED_LOOPER_QUANT (NO toast!) */
        v31_on_note_repeat_button(&rig.st, 1u);
        V31_CHECK(v31_get_oled_screen(&rig.st) == V31_OLED_LOOPER_OVERVIEW);
        V31_CHECK(v31_on_key_event(&rig.st, 0u, 1u, 100u) == V31_ACT_LOOPER);
        V31_CHECK(v31_on_key_event(&rig.st, 0u, 0u, 0u) == V31_ACT_LOOPER);
        V31_CHECK(rig.st.quantize_mode == 1u && rig.st.quantize_strength == 1u);
        V31_CHECK(rig.st.nr_quant_view == 1u && rig.st.toast_active == 0u);
        V31_CHECK(v31_get_oled_screen(&rig.st) == V31_OLED_LOOPER_QUANT);

        /* Cycle 50% -> 75% -> 100% -> OFF (stays on sticky V31_OLED_LOOPER_QUANT) */
        v31_on_key_event(&rig.st, 0u, 1u, 100u); v31_on_key_event(&rig.st, 0u, 0u, 0u);
        V31_CHECK(rig.st.quantize_mode == 1u && rig.st.quantize_strength == 2u && v31_get_oled_screen(&rig.st) == V31_OLED_LOOPER_QUANT);
        v31_on_key_event(&rig.st, 0u, 1u, 100u); v31_on_key_event(&rig.st, 0u, 0u, 0u);
        V31_CHECK(rig.st.quantize_mode == 1u && rig.st.quantize_strength == 3u && v31_get_oled_screen(&rig.st) == V31_OLED_LOOPER_QUANT);
        v31_on_key_event(&rig.st, 0u, 1u, 100u); v31_on_key_event(&rig.st, 0u, 0u, 0u);
        V31_CHECK(rig.st.quantize_mode == 0u && rig.st.quantize_strength == 0u && v31_get_oled_screen(&rig.st) == V31_OLED_LOOPER_QUANT);

        /* Cross-key reset: from Q1/4 100% -> tap D3 (key 2, 1/8) resets directly to 50%! */
        for (int i = 0; i < 3; ++i) {
            v31_on_key_event(&rig.st, 0u, 1u, 100u); v31_on_key_event(&rig.st, 0u, 0u, 0u);
        }
        V31_CHECK(rig.st.quantize_mode == 1u && rig.st.quantize_strength == 3u);
        v31_on_key_event(&rig.st, 2u, 1u, 100u); v31_on_key_event(&rig.st, 2u, 0u, 0u);
        V31_CHECK(rig.st.quantize_mode == 3u && rig.st.quantize_strength == 1u);
        V31_CHECK(v31_get_oled_screen(&rig.st) == V31_OLED_LOOPER_QUANT);

        /* Release NR immediately exits sticky Quantize screen back to Stock Idle! */
        v31_on_note_repeat_button(&rig.st, 0u);
        V31_CHECK(rig.st.nr_quant_view == 0u);
        V31_CHECK(v31_get_oled_screen(&rig.st) == V31_OLED_STOCK);

        /* Re-holding NR opens Looper Overview (not stuck in Quantize) */
        v31_on_note_repeat_button(&rig.st, 1u);
        V31_CHECK(v31_get_oled_screen(&rig.st) == V31_OLED_LOOPER_OVERVIEW);

        /* Instant Pad Override (0 ms arming delay from sticky Quantize screen) */
        v31_on_key_event(&rig.st, 0u, 1u, 100u); v31_on_key_event(&rig.st, 0u, 0u, 0u);
        V31_CHECK(rig.st.nr_quant_view == 1u && v31_get_oled_screen(&rig.st) == V31_OLED_LOOPER_QUANT);
        V31_CHECK(v31_on_pad_event(&rig.st, 0u, 1u, 100u) == V31_ACT_LOOPER);
        V31_CHECK(rig.st.nr_quant_view == 0u);
        V31_CHECK(rig.st.rec_phase != V31_REC_IDLE);
        V31_CHECK(v31_get_oled_screen(&rig.st) != V31_OLED_LOOPER_QUANT);
        v31_on_pad_event(&rig.st, 0u, 0u, 0u);
        v31_on_note_repeat_button(&rig.st, 0u);
        v31_cancel_recording(&rig.st);

        /* Proportional pull math on Q1/4 (step=24, length=96):
         *   50%: 16->20, 20->22, 10->5, 23->23, 94->95
         *   75%: 16->22, 20->23, 10->3, 23->23, 94->95
         *  100%: 16->24, 20->24, 10->0, 23->24, 94->0  */
        struct PullCase { uint8_t str; uint16_t raw; uint16_t exp; };
        const PullCase kPulls[] = {
            {1u, 16u, 20u}, {1u, 20u, 22u}, {1u, 10u,  5u}, {1u, 23u, 23u}, {1u, 94u, 95u},
            {2u, 16u, 22u}, {2u, 20u, 23u}, {2u, 10u,  3u}, {2u, 23u, 23u}, {2u, 94u, 95u},
            {3u, 16u, 24u}, {3u, 20u, 24u}, {3u, 10u,  0u}, {3u, 23u, 24u}, {3u, 94u,  0u},
        };
        for (const auto &pc : kPulls) {
            rig.init();
            set_quant(0u, pc.str);
            rig.enter_recording_at_downbeat(0u);
            if (pc.raw > 0u) rig.tick(pc.raw);
            v31_on_key_event(&rig.st, 0u, 1u, 100u);
            rig.tick(2);
            v31_on_key_event(&rig.st, 0u, 0u, 0u);
            if (rig.st.rec_ticks < 60u) rig.tick(60u - rig.st.rec_ticks);
            v31_stop_recording(&rig.st);
            V31_CHECK(rig.st.loops[0].occupied == 1u && rig.st.loops[0].length_ticks == 96u);
            V31_CHECK(rig.st.pool[rig.st.loops[0].start_idx].start_tick == pc.exp);
        }

        /* Soft quantize collision dedup: 22t & 23t at Q1/4 50% -> BOTH pull to 23t!
         * Wait: 22t: d=+2, 22+1=23; 23t: d=+1, 23+0=23 -> collide & merge max(vel), max(dur)! */
        rig.init();
        set_quant(0u, 1u); /* Q1/4 50% */
        rig.enter_recording_at_downbeat(0u);
        rig.tick(22);
        v31_on_key_event(&rig.st, 0u, 1u, 70u); /* 22t -> 23t, vel 70, dur 1 (closed by next hit) */
        rig.tick(1);
        v31_on_key_event(&rig.st, 0u, 1u, 118u); /* 23t -> 23t, vel 118, dur 8 */
        rig.tick(8);
        v31_on_key_event(&rig.st, 0u, 0u, 0u);
        rig.tick(30);
        v31_stop_recording(&rig.st);
        V31_CHECK(rig.st.loops[0].count == 1u);
        V31_CHECK(rig.st.pool[0].start_tick == 23u && rig.st.pool[0].vel == 118u && rig.st.pool[0].dur_ticks == 8u);
    }

    /* ---- #5: Same-Pitch Overlap Auto-Trim (ALWAYS ON, Quant OFF & ON, Polyphony Untouched) ---- */
    {
        /* Ex 1: Live legato (Quant OFF): 0..28t + 24..48t -> first note trimmed to 23t (clean 1t gap)! */
        rig.init();
        rig.enter_recording_at_downbeat(0u);
        /* Inject live legato overlap (0..28t + 24..48t on same pitch 48) before stop */
        v31_on_key_event(&rig.st, 0u, 1u, 100u);
        rig.tick(24);
        v31_on_key_event(&rig.st, 0u, 0u, 0u);
        rig.st.pool[0].dur_ticks = 28u; /* Simulate 4t overlap past 24t */
        v31_on_key_event(&rig.st, 0u, 1u, 95u); /* Same pitch at 24t */
        rig.tick(24);
        v31_on_key_event(&rig.st, 0u, 0u, 0u);
        rig.tick(12);
        v31_stop_recording(&rig.st);
        V31_CHECK(rig.st.loops[0].count == 2u);
        V31_CHECK(rig.st.pool[0].start_tick == 0u  && rig.st.pool[0].dur_ticks == 23u);
        V31_CHECK(rig.st.pool[1].start_tick == 24u && rig.st.pool[1].dur_ticks == 24u);

        /* Ex 2: Quantize-induced overlap (Q1/8 100%, step=12): 0..13t + 14..26t -> 14t snaps to 12t -> first trimmed to 11t! */
        rig.init();
        set_quant(2u, 3u); /* Q1/8 100% (step 12) */
        rig.enter_recording_at_downbeat(0u);
        v31_on_key_event(&rig.st, 0u, 1u, 100u); /* 0t */
        rig.tick(13);
        v31_on_key_event(&rig.st, 0u, 0u, 0u);   /* dur=13t */
        rig.tick(1); /* rec_ticks == 14 */
        v31_on_key_event(&rig.st, 0u, 1u, 105u); /* 14t -> snaps to 12t */
        rig.tick(12);
        v31_on_key_event(&rig.st, 0u, 0u, 0u);   /* dur=12t */
        rig.tick(40);
        v31_stop_recording(&rig.st);
        V31_CHECK(rig.st.loops[0].count == 2u);
        V31_CHECK(rig.st.pool[0].start_tick == 0u  && rig.st.pool[0].dur_ticks == 11u);
        V31_CHECK(rig.st.pool[1].start_tick == 12u && rig.st.pool[1].dur_ticks == 12u);

        /* Ex 3A: Wrap-around same-pitch overlap (Quant OFF): Beat 1 0t (dur 10t) + 72t held 28t -> 72t trimmed to 23t! */
        rig.init();
        rig.enter_recording_at_downbeat(0u);
        v31_on_key_event(&rig.st, 0u, 1u, 100u); /* 0t */
        rig.tick(10);
        v31_on_key_event(&rig.st, 0u, 0u, 0u);   /* dur=10t */
        rig.tick(62); /* rec_ticks == 72 */
        v31_on_key_event(&rig.st, 0u, 1u, 110u); /* 72t */
        rig.tick(28); /* elapsed == 100t (is_trim=1, length=96t; raw dur=28t spans across wrap into Beat 1!) */
        v31_stop_recording(&rig.st);
        v31_on_key_event(&rig.st, 0u, 0u, 0u);
        V31_CHECK(rig.st.loops[0].length_ticks == 96u && rig.st.loops[0].count == 2u);
        V31_CHECK(rig.st.pool[0].start_tick == 0u  && rig.st.pool[0].dur_ticks == 10u);
        V31_CHECK(rig.st.pool[1].start_tick == 72u && rig.st.pool[1].dur_ticks == 23u); /* 96 - 72 - 1 = 23t! */

        /* Single full-bar drone (Quant OFF): 0t held 96t -> trimmed to 95t! */
        rig.init();
        rig.enter_recording_at_downbeat(0u);
        v31_on_key_event(&rig.st, 0u, 1u, 100u);
        rig.tick(96); /* elapsed=96t -> length=96t, raw dur=96t */
        v31_stop_recording(&rig.st);
        v31_on_key_event(&rig.st, 0u, 0u, 0u);
        V31_CHECK(rig.st.loops[0].length_ticks == 96u && rig.st.loops[0].count == 1u);
        V31_CHECK(rig.st.pool[0].start_tick == 0u && rig.st.pool[0].dur_ticks == 95u);

        /* Ex 3B: Polyphonic chord (C3 + E3 + G3 overlapping): 100% untouched! */
        rig.init();
        rig.enter_recording_at_downbeat(0u);
        v31_on_key_event(&rig.st, 0u, 1u, 100u); /* C3 @ 0t */
        rig.tick(12);
        v31_on_key_event(&rig.st, 4u, 1u, 100u); /* E3 @ 12t */
        rig.tick(12);
        v31_on_key_event(&rig.st, 7u, 1u, 100u); /* G3 @ 24t */
        rig.tick(36);
        v31_on_key_event(&rig.st, 0u, 0u, 0u);   /* C3 dur = 60t */
        rig.tick(12);
        v31_on_key_event(&rig.st, 4u, 0u, 0u);   /* E3 dur = 60t */
        rig.tick(12);
        v31_on_key_event(&rig.st, 7u, 0u, 0u);   /* G3 dur = 60t */
        v31_stop_recording(&rig.st);
        V31_CHECK(rig.st.loops[0].length_ticks == 96u && rig.st.loops[0].count == 3u);
        V31_CHECK(rig.st.pool[0].note == 48u && rig.st.pool[0].dur_ticks == 60u);
        V31_CHECK(rig.st.pool[1].note == 52u && rig.st.pool[1].dur_ticks == 60u);
        V31_CHECK(rig.st.pool[2].note == 55u && rig.st.pool[2].dur_ticks == 60u);
    }
}

/* ============================================================================
 * Suite 9: v31_ux_upgrades_unit_tests (Shared Swing, Sticky Quantize, Full Alerts, Global Vol)
 * ============================================================================ */
void v31_ux_upgrades_unit_tests() {
    TestRig rig;

    /* 1. Shared SWING Quantization across ALL 6 divisions (1/4..1/16T) x ALL 5 swing presets (50..64%) */
    {
        static const uint8_t kSteps[6] = { 24u, 16u, 12u, 8u, 6u, 4u };
        static const uint8_t kSwings[5] = { 0u, 5u, 9u, 11u, 14u };

        /* Verify NR + [G4..B4] (keys 19..23) selects exact swing offsets, enters sticky QUANT, emits 0 MIDI */
        rig.init();
        v31_on_note_repeat_button(&rig.st, 1u);
        rig.clear_logs();
        for (uint8_t si = 0u; si < 5u; ++si) {
            V31_CHECK(v31_on_key_event(&rig.st, (uint8_t)(19u + si), 1u, 100u) == V31_ACT_LOOPER);
            V31_CHECK(v31_on_key_event(&rig.st, (uint8_t)(19u + si), 0u, 0u) == V31_ACT_LOOPER);
            V31_CHECK(rig.st.swing_offset == kSwings[si]);
            V31_CHECK(rig.st.nr_quant_view == 1u);
            V31_CHECK(v31_get_oled_screen(&rig.st) == V31_OLED_LOOPER_QUANT);
        }
        V31_CHECK(rig.midi.empty());
        /* FAV held blocks swing key under NR */
        v31_on_favorites_button(&rig.st, 1u);
        V31_CHECK(rig.st.nr_quant_view == 0u);
        v31_on_key_event(&rig.st, 19u, 1u, 100u);
        v31_on_key_event(&rig.st, 19u, 0u, 0u);
        V31_CHECK(rig.st.swing_offset == 14u); /* Unchanged while FAV held! */
        v31_on_favorites_button(&rig.st, 0u);
        v31_on_note_repeat_button(&rig.st, 0u);

        /* Verify exact odd-step grid & even-step grid for all 6 divisions x 5 swings at 100% strength */
        for (uint8_t div = 0u; div < 6u; ++div) {
            const uint32_t step = kSteps[div];
            const uint32_t pair = step << 1u;
            for (uint8_t si = 0u; si < 5u; ++si) {
                const uint32_t sw = kSwings[si];
                const uint32_t exp_odd = (pair * (50u + sw) + 50u) / 100u;

                rig.init();
                v31_on_note_repeat_button(&rig.st, 1u);
                for (int t = 0; t < 3; ++t) {
                    v31_on_key_event(&rig.st, div, 1u, 100u);
                    v31_on_key_event(&rig.st, div, 0u, 0u);
                }
                v31_on_key_event(&rig.st, (uint8_t)(19u + si), 1u, 100u);
                v31_on_key_event(&rig.st, (uint8_t)(19u + si), 0u, 0u);
                v31_on_note_repeat_button(&rig.st, 0u);
                V31_CHECK(rig.st.quantize_mode == (div + 1u) && rig.st.quantize_strength == 3u);
                V31_CHECK(rig.st.swing_offset == sw);

                rig.enter_recording_at_downbeat(0u);
                /* Record 2 notes: one right on even beat (tick 0 -> stays 0), one right on straight odd step (tick = step -> snaps to exp_odd!) */
                v31_on_key_event(&rig.st, 0u, 1u, 100u);
                rig.tick(1);
                v31_on_key_event(&rig.st, 0u, 0u, 0u);
                rig.tick((int)(step - 1u)); /* rec_ticks == step */
                v31_on_key_event(&rig.st, 4u, 1u, 100u);
                rig.tick(1);
                v31_on_key_event(&rig.st, 4u, 0u, 0u);
                if (rig.st.rec_ticks < 60u) rig.tick((int)(60u - rig.st.rec_ticks));
                v31_stop_recording(&rig.st);

                V31_CHECK(rig.st.loops[0].occupied == 1u && rig.st.loops[0].count == 2u);
                V31_CHECK(rig.st.pool[0].start_tick == 0u);
                V31_CHECK(rig.st.pool[1].start_tick == exp_odd);
            }
        }

        /* Verify soft quantize (50% & 75%) pulls proportionally toward swung odd_off & wrap-to-0 works!
         * Q1/4 (step=24, pair=48) @ SW 64% (sw=14): odd_off = (48*64+50)/100 = 31.
         *   raw = 23 -> nearest grid is 31 (d=+8): 50% -> 27, 75% -> 29, 100% -> 31.
         *   raw = 94 (base=48, rem=46 > 31, d1=15, d2=2 -> g=96): 100% -> wraps to 0! */
        for (const auto& tc : std::array<std::array<uint16_t, 3>, 4>{{
                {1u, 23u, 27u}, {2u, 23u, 29u}, {3u, 23u, 31u}, {3u, 94u, 0u}}}) {
            rig.init();
            v31_on_note_repeat_button(&rig.st, 1u);
            for (uint16_t s = 0u; s < tc[0]; ++s) {
                v31_on_key_event(&rig.st, 0u, 1u, 100u);
                v31_on_key_event(&rig.st, 0u, 0u, 0u);
            }
            v31_on_key_event(&rig.st, 23u, 1u, 100u); /* B4 = 64% (sw=14) */
            v31_on_key_event(&rig.st, 23u, 0u, 0u);
            v31_on_note_repeat_button(&rig.st, 0u);
            rig.enter_recording_at_downbeat(0u);
            rig.tick(tc[1]);
            v31_on_key_event(&rig.st, 0u, 1u, 100u);
            rig.tick(1);
            v31_on_key_event(&rig.st, 0u, 0u, 0u);
            if (rig.st.rec_ticks < 60u) rig.tick((int)(60u - rig.st.rec_ticks));
            v31_stop_recording(&rig.st);
            V31_CHECK(rig.st.pool[0].start_tick == tc[2]);
        }

        /* Out-of-range swing_offset (> 25) safely falls back to 0 (straight) */
        rig.init();
        rig.st.quantize_mode = 1u;
        rig.st.quantize_strength = 3u;
        rig.st.swing_offset = 99u;
        rig.enter_recording_at_downbeat(0u);
        rig.tick(24);
        v31_on_key_event(&rig.st, 0u, 1u, 100u);
        rig.tick(36);
        v31_on_key_event(&rig.st, 0u, 0u, 0u);
        v31_stop_recording(&rig.st);
        V31_CHECK(rig.st.pool[0].start_tick == 24u);
    }

    /* 2. Sticky Quantize Screen works when a loop IS selected, and exits on Pad / Encoder / NR release */
    {
        rig.init();
        rig.st.loops[0].occupied = 1u;
        rig.st.loops[0].length_ticks = 96u;
        rig.st.loops[0].volume = 100u;

        v31_on_note_repeat_button(&rig.st, 1u);
        /* Select loop 0 via short tap */
        v31_on_pad_event(&rig.st, 0u, 1u, 100u);
        v31_on_pad_event(&rig.st, 0u, 0u, 0u);
        V31_CHECK(rig.st.selected_loop == 0 && v31_get_oled_screen(&rig.st) == V31_OLED_LOOPER_SELECTED);

        /* Tap C3 (quantize) WHILE loop 0 is selected -> clears selected_loop & enters sticky QUANT! */
        V31_CHECK(v31_on_key_event(&rig.st, 0u, 1u, 100u) == V31_ACT_LOOPER);
        V31_CHECK(v31_on_key_event(&rig.st, 0u, 0u, 0u) == V31_ACT_LOOPER);
        V31_CHECK(rig.st.selected_loop == -1 && rig.st.nr_quant_view == 1u);
        V31_CHECK(v31_get_oled_screen(&rig.st) == V31_OLED_LOOPER_QUANT);

        /* Turn encoder while in sticky QUANT -> exits QUANT back to Overview & adjusts looper_master_vol! */
        V31_CHECK(v31_on_encoder(&rig.st, -10) == V31_ACT_LOOPER);
        V31_CHECK(rig.st.nr_quant_view == 0u && rig.st.looper_master_vol == 90u);
        V31_CHECK(v31_get_oled_screen(&rig.st) == V31_OLED_LOOPER_OVERVIEW);

        /* Re-select loop 0, then tap G#4 (key 20, swing 55%) -> clears selected_loop & enters sticky QUANT! */
        v31_on_pad_event(&rig.st, 0u, 1u, 100u);
        v31_on_pad_event(&rig.st, 0u, 0u, 0u);
        V31_CHECK(rig.st.selected_loop == 0);
        V31_CHECK(v31_on_key_event(&rig.st, 20u, 1u, 100u) == V31_ACT_LOOPER);
        V31_CHECK(v31_on_key_event(&rig.st, 20u, 0u, 0u) == V31_ACT_LOOPER);
        V31_CHECK(rig.st.selected_loop == -1 && rig.st.swing_offset == 5u && rig.st.nr_quant_view == 1u);
        V31_CHECK(v31_get_oled_screen(&rig.st) == V31_OLED_LOOPER_QUANT);

        /* Press occupied pad 0 -> immediately exits sticky QUANT! */
        v31_on_pad_event(&rig.st, 0u, 1u, 100u);
        V31_CHECK(rig.st.nr_quant_view == 0u && v31_get_oled_screen(&rig.st) == V31_OLED_LOOPER_OVERVIEW);
        v31_on_pad_event(&rig.st, 0u, 0u, 0u);
        V31_CHECK(rig.st.selected_loop == 0 && v31_get_oled_screen(&rig.st) == V31_OLED_LOOPER_SELECTED);
        v31_on_note_repeat_button(&rig.st, 0u);
    }

    /* 3. Full-Screen Alerts: V31_TOAST_LOOPS_FULL & V31_TOAST_MEM_FULL in BOTH press orders + empty pad */
    {
        /* 3a. 8/8 loops full, even while a loop is selected under NR: NR->FL and FL->NR both show LOOPS_FULL! */
        rig.init();
        for (uint8_t s = 0u; s < 8u; ++s) {
            rig.st.loops[s].occupied = 1u;
            rig.st.loops[s].length_ticks = 96u;
        }
        v31_on_note_repeat_button(&rig.st, 1u);
        v31_on_pad_event(&rig.st, 0u, 1u, 100u);
        v31_on_pad_event(&rig.st, 0u, 0u, 0u);
        V31_CHECK(rig.st.selected_loop == 0);
        v31_on_full_level_button(&rig.st, 1u); /* NR -> FL while loop selected! */
        V31_CHECK(rig.st.toast_active == 1u && rig.st.toast_type == V31_TOAST_LOOPS_FULL);
        V31_CHECK(v31_get_oled_screen(&rig.st) == V31_OLED_TOAST); /* Prioritized over SELECTED! */
        V31_CHECK(v31_on_full_level_button(&rig.st, 0u) == 1u);
        v31_on_note_repeat_button(&rig.st, 0u);
        V31_CHECK(rig.st.toast_active == 1u && rig.st.toast_type == V31_TOAST_LOOPS_FULL); /* Survives release */
        /* Pressing bare NOTE REPEAT dismisses LOOPS_FULL so user can immediately delete a loop */
        v31_on_note_repeat_button(&rig.st, 1u);
        V31_CHECK(rig.st.toast_active == 0u && v31_get_oled_screen(&rig.st) == V31_OLED_LOOPER_OVERVIEW);
        v31_on_note_repeat_button(&rig.st, 0u);

        /* 3b. Pool 0% free with <8 loops occupied -> FL->NR, NR->FL, and NR+empty pad all show MEM_FULL! */
        rig.init();
        rig.st.loops[0].occupied = 1u;
        rig.st.loops[0].length_ticks = 96u;
        rig.st.pool_used = V31_MAX_NOTES;

        v31_on_full_level_button(&rig.st, 1u);
        v31_on_note_repeat_button(&rig.st, 1u);
        V31_CHECK(rig.st.rec_phase == V31_REC_IDLE);
        V31_CHECK(rig.st.toast_active == 1u && rig.st.toast_type == V31_TOAST_MEM_FULL);
        V31_CHECK(v31_get_oled_screen(&rig.st) == V31_OLED_TOAST);
        v31_on_note_repeat_button(&rig.st, 0u);
        V31_CHECK(v31_on_full_level_button(&rig.st, 0u) == 1u);
        v31_clear_toast(&rig.st);

        v31_on_note_repeat_button(&rig.st, 1u);
        v31_on_full_level_button(&rig.st, 1u);
        V31_CHECK(rig.st.toast_active == 1u && rig.st.toast_type == V31_TOAST_MEM_FULL);
        V31_CHECK(v31_on_full_level_button(&rig.st, 0u) == 1u);
        /* Quantize key clears MEM_FULL alert */
        v31_on_key_event(&rig.st, 0u, 1u, 100u);
        v31_on_key_event(&rig.st, 0u, 0u, 0u);
        V31_CHECK(rig.st.toast_active == 0u && v31_get_oled_screen(&rig.st) == V31_OLED_LOOPER_QUANT);
        /* Empty pad 1 under NR when pool full -> clears quant view and sets MEM_FULL! */
        v31_on_pad_event(&rig.st, 1u, 1u, 100u);
        V31_CHECK(rig.st.nr_quant_view == 0u);
        V31_CHECK(rig.st.toast_active == 1u && rig.st.toast_type == V31_TOAST_MEM_FULL);
        V31_CHECK(v31_get_oled_screen(&rig.st) == V31_OLED_TOAST);
        v31_on_pad_event(&rig.st, 1u, 0u, 0u);
        /* Encoder under NR dismisses MEM_FULL alert */
        v31_on_encoder(&rig.st, -4);
        V31_CHECK(rig.st.toast_active == 0u && v31_get_oled_screen(&rig.st) == V31_OLED_LOOPER_OVERVIEW);
        v31_on_note_repeat_button(&rig.st, 0u);
    }

    /* 4. Global Looper Volume (NOTE REPEAT + Encoder when no loop selected, 0..127% multiplier) */
    {
        rig.init();
        V31_CHECK(rig.st.looper_master_vol == V31_LOOPER_MASTER_DEFAULT_VOL);

        /* Set up 3 occupied loops: slot 0 vol=100 playing, slot 1 vol=60 MUTED, slot 2 vol=120 playing */
        rig.st.loops[0].occupied = 1u; rig.st.loops[0].volume = 100u; rig.st.loops[0].muted = 0u; rig.st.loops[0].length_ticks = 96u;
        rig.st.loops[1].occupied = 1u; rig.st.loops[1].volume = 60u;  rig.st.loops[1].muted = 1u; rig.st.loops[1].length_ticks = 96u;
        rig.st.loops[2].occupied = 1u; rig.st.loops[2].volume = 120u; rig.st.loops[2].muted = 0u; rig.st.loops[2].length_ticks = 96u;

        /* At default 100%, effective volume == exact individual volume for all 0..127 */
        for (uint8_t v = 0u; v <= 127u; ++v) {
            rig.st.loops[0].volume = v;
            V31_CHECK(v31_loop_effective_volume(&rig.st, 0u) == v);
        }
        rig.st.loops[0].volume = 100u;

        /* Hold NR (no loop selected) + encoder -50 -> looper_master_vol = 50% */
        v31_on_note_repeat_button(&rig.st, 1u);
        rig.clear_logs();
        V31_CHECK(v31_on_encoder(&rig.st, -50) == V31_ACT_LOOPER);
        V31_CHECK(rig.st.looper_master_vol == 50u);
        /* Individual lp->volume & muted states MUST be untouched! */
        V31_CHECK(rig.st.loops[0].volume == 100u && rig.st.loops[0].muted == 0u);
        V31_CHECK(rig.st.loops[1].volume == 60u  && rig.st.loops[1].muted == 1u); /* Still MUTED! */
        V31_CHECK(rig.st.loops[2].volume == 120u && rig.st.loops[2].muted == 0u);
        /* Emitted CC 7 scaled proportionally: 50, 30, 60 on Ch 2, 3, 4; zero CC 7 on empty Ch 5..9 */
        V31_CHECK(rig.has_midi3(0xB1u, 7u, 50u, V31_DST_BOTH));
        V31_CHECK(rig.has_midi3(0xB2u, 7u, 30u, V31_DST_BOTH));
        V31_CHECK(rig.has_midi3(0xB3u, 7u, 60u, V31_DST_BOTH));
        V31_CHECK(rig.count_status(0xB4u) == 0);

        /* Boost to 127% -> clamps effective volume <= 127 (slot 0: 127, slot 1: 76, slot 2: min(152,127)=127) */
        rig.clear_logs();
        V31_CHECK(v31_on_encoder(&rig.st, +100) == V31_ACT_LOOPER);
        V31_CHECK(rig.st.looper_master_vol == 127u);
        V31_CHECK(rig.has_midi3(0xB1u, 7u, 127u, V31_DST_BOTH));
        V31_CHECK(rig.has_midi3(0xB2u, 7u, 76u, V31_DST_BOTH)); /* (60*127+50)/100 = 76 */
        V31_CHECK(rig.has_midi3(0xB3u, 7u, 127u, V31_DST_BOTH));
        V31_CHECK(rig.st.loops[1].muted == 1u); /* STILL muted! */

        /* Drop to 0% -> clamps to 0 and emits CC 7 = 0 on all occupied channels */
        rig.clear_logs();
        v31_looper_adjust_master_volume(&rig.st, -200);
        V31_CHECK(rig.st.looper_master_vol == 0u);
        V31_CHECK(rig.has_midi3(0xB1u, 7u, 0u, V31_DST_BOTH));
        V31_CHECK(rig.has_midi3(0xB2u, 7u, 0u, V31_DST_BOTH));
        V31_CHECK(rig.has_midi3(0xB3u, 7u, 0u, V31_DST_BOTH));

        /* Set master back to 50%, select slot 1 (muted, vol=60) -> encoder +20 adjusts ONLY slot 1 to 80,
         * auto-unmutes slot 1, and emits scaled CC 7 = 40 (80 * 50%)! */
        v31_looper_set_master_volume(&rig.st, 50u);
        v31_on_pad_event(&rig.st, 1u, 1u, 100u);
        v31_on_pad_long_press(&rig.st, 1u); /* Tier 1 select without muting/unmuting */
        v31_on_pad_event(&rig.st, 1u, 0u, 0u);
        V31_CHECK(rig.st.selected_loop == 1 && rig.st.loops[1].muted == 1u);
        rig.clear_logs();
        V31_CHECK(v31_on_encoder(&rig.st, +20) == V31_ACT_LOOPER);
        V31_CHECK(rig.st.looper_master_vol == 50u); /* Master unchanged! */
        V31_CHECK(rig.st.loops[1].volume == 80u && rig.st.loops[1].muted == 0u);
        V31_CHECK(rig.has_midi3(0xB2u, 7u, 40u, V31_DST_BOTH));
        V31_CHECK(rig.count_status(0xB1u) == 0); /* Slot 0 not touched! */
        v31_on_note_repeat_button(&rig.st, 0u);

        /* Newly recorded loop into slot 3 while looper_master_vol == 50% gets lp->volume=100, CC 7=50! */
        while (rig.st.bar_tick != 0u) rig.tick(1);
        rig.enter_recording_at_downbeat(3u);
        v31_on_key_event(&rig.st, 0u, 1u, 100u);
        rig.tick(60);
        v31_on_key_event(&rig.st, 0u, 0u, 0u);
        rig.clear_logs();
        v31_stop_recording(&rig.st);
        V31_CHECK(rig.st.loops[3].occupied == 1u && rig.st.loops[3].volume == 100u);
        V31_CHECK(rig.has_midi3(0xB4u, 7u, 50u, V31_DST_BOTH));
    }
}

} // namespace

int main() {
    v31_vel_curves_unit_tests();
    std::cout << "[PASS] v31_vel_curves_unit_tests\n";
    v31_metronome_unit_tests();
    std::cout << "[PASS] v31_metronome_unit_tests\n";
    v31_looper_pool_unit_tests();
    std::cout << "[PASS] v31_looper_pool_unit_tests\n";
    v31_looper_quant_and_long_note_tests();
    std::cout << "[PASS] v31_looper_quant_and_long_note_tests\n";
    v31_fx_snapshot_and_led_tests();
    std::cout << "[PASS] v31_fx_snapshot_and_led_tests\n";
    v31_prestart_held_capture_tests();
    std::cout << "[PASS] v31_prestart_held_capture_tests\n";
    v31_f1_f4_f6_f7_f8_unit_tests();
    std::cout << "[PASS] v31_f1_f4_f6_f7_f8_unit_tests\n";
    v31_quantize_upgrades_unit_tests();
    std::cout << "[PASS] v31_quantize_upgrades_unit_tests\n";
    v31_ux_upgrades_unit_tests();
    std::cout << "[PASS] v31_ux_upgrades_unit_tests\n";
    std::cout << "ALL 9 v00.31 UNIT TEST SUITES PASSED (" << g_checks << " assertions)\n";
    return 0;
}
