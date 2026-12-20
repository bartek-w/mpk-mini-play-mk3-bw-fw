#include "mpk/sam2635_bridge.hpp"

#include <algorithm>
#include <cmath>
#include <cstring>

namespace mpk {

namespace {

inline constexpr float kTwoPi = 6.28318530717958647692f;

struct GmSynthPatch {
    uint8_t engine;  // seq::SynthEngineType
    uint8_t preset;  // Legacy preset index (when PRESET_LEGACY)
    float p0;
    float p1;
    float p2;
    float p3;
    float cutoff;
    float res;
    float atk;
    float dec;
    float sus;
    float rel;
};

constexpr GmSynthPatch make_legacy(uint8_t preset, float cutoff = 0.85f) noexcept {
    return GmSynthPatch{
        static_cast<uint8_t>(seq::SynthEngineType::PRESET_LEGACY),
        preset,
        0.5f, 0.5f, 0.5f, 0.5f,
        cutoff, 0.18f, 0.01f, 0.35f, 0.72f, 0.25f,
    };
}

constexpr GmSynthPatch gm_patch_for_program(uint8_t prog) noexcept {
    const uint8_t family = (prog & 0x7FU) >> 3U;
    const uint8_t sub = prog & 0x07U;
    switch (family) {
        case 0U:  // Acoustic / Electric Pianos (0..7)
            if (sub <= 1U) return make_legacy(4U, 0.90f);   // Grand Piano
            if (sub == 2U) return make_legacy(18U, 0.95f);  // Grand Piano Crisp
            if (sub == 3U) return make_legacy(19U, 0.82f);  // Salamander Grand
            if (sub <= 5U) return make_legacy(5U, 0.85f);   // El Piano
            return make_legacy(2U, 0.90f);                  // Harpsichord / Clav -> FM Pluck
        case 1U:  // Chromatic Percussion (8..15)
            if (sub == 0U) return make_legacy(8U, 0.90f);   // Celesta
            if (sub == 1U) return make_legacy(12U, 0.95f);  // Glockenspiel
            if (sub == 2U || sub == 6U) return make_legacy(11U, 0.92f);  // Music Box / Tubular Bells
            return make_legacy(9U, 0.92f);                  // Xylophone / Marimba / Vibes
        case 2U:  // Organs (16..23)
            if (sub <= 3U) return make_legacy(17U, 0.88f);  // Drawbar / Jazz / Rock Organ
            return GmSynthPatch{
                static_cast<uint8_t>(seq::SynthEngineType::ADDITIVE),
                17U, 0.55f + 0.05f * static_cast<float>(sub), 0.45f, 0.35f, 0.25f,
                0.82f, 0.12f, 0.02f, 0.20f, 0.90f, 0.15f,
            };
        case 3U:  // Guitars (24..31)
            if (sub <= 3U) return make_legacy(10U, 0.88f);  // Nylon / Steel / Jazz / Clean
            return GmSynthPatch{
                static_cast<uint8_t>(seq::SynthEngineType::PHYSICAL_PLUCK),
                10U, 0.72f, 0.30f + 0.06f * static_cast<float>(sub), 0.50f, 0.25f,
                0.78f, 0.28f, 0.005f, 0.45f, 0.15f, 0.22f,
            };
        case 4U:  // Bass (32..39)
            if (sub == 0U || sub == 1U || sub == 6U || sub == 7U) return make_legacy(15U, 0.72f);  // Sub Bass
            if (sub >= 4U) return make_legacy(0U, 0.68f);   // Synth Bass -> Acid Bass
            return GmSynthPatch{
                static_cast<uint8_t>(seq::SynthEngineType::ANALOG_VA),
                15U, 0.65f, 0.55f, 0.20f, 0.70f,
                0.55f, 0.35f, 0.005f, 0.28f, 0.45f, 0.12f,
            };
        case 5U:  // Strings (40..47)
            return GmSynthPatch{
                static_cast<uint8_t>(seq::SynthEngineType::SUPERSAW),
                3U, 0.38f, 0.30f, 0.45f, 0.15f,
                0.68f, 0.16f, 0.14f, 0.35f, 0.85f, 0.38f,
            };
        case 6U:  // Ensemble / Choir (48..55)
            return make_legacy(3U, 0.76f);                  // Warm Pad
        case 7U:  // Brass (56..63)
            return GmSynthPatch{
                static_cast<uint8_t>(seq::SynthEngineType::ANALOG_VA),
                1U, 0.35f, 0.25f, 0.20f, 0.40f,
                0.76f, 0.24f, 0.045f, 0.28f, 0.78f, 0.20f,
            };
        case 8U:  // Reed (64..71)
            return GmSynthPatch{
                static_cast<uint8_t>(seq::SynthEngineType::SYNTH_LEAD),
                7U, 0.42f, 0.30f, 0.0f, 0.35f,
                0.72f, 0.26f, 0.03f, 0.25f, 0.80f, 0.18f,
            };
        case 9U:  // Pipe / Flute (72..79)
            return make_legacy(6U, 0.80f);                  // Blown Bottle
        case 10U:  // Synth Lead (80..87)
            if (sub == 0U) return make_legacy(7U, 0.88f);   // Square / Synth Lead
            if (sub == 1U) return make_legacy(14U, 0.90f);  // Sawtooth / Supersaw
            if (sub == 5U) return make_legacy(16U, 0.84f);  // Pulse Arp
            return make_legacy(1U, 0.86f);                  // Analog Lead
        case 11U:  // Synth Pad (88..95)
            if (sub == 0U || sub == 1U) return make_legacy(3U, 0.72f);  // Warm Pad
            return GmSynthPatch{
                static_cast<uint8_t>(seq::SynthEngineType::FM_DX),
                13U, 0.35f, 0.50f, 0.40f, 0.30f,
                0.68f, 0.18f, 0.18f, 0.45f, 0.82f, 0.45f,
            };
        case 12U:  // Synth Effects (96..103)
            return make_legacy(13U, 0.85f);                 // 4-op FM Synth
        case 13U:  // Ethnic (104..111)
            return GmSynthPatch{
                static_cast<uint8_t>(seq::SynthEngineType::PHYSICAL_PLUCK),
                10U, 0.82f, 0.55f, 0.65f, 0.35f,
                0.85f, 0.30f, 0.004f, 0.38f, 0.12f, 0.20f,
            };
        case 14U:  // Percussive (112..119)
            if (sub <= 2U) return make_legacy(11U, 0.90f);  // Tinkle Bells / Agogo
            return make_legacy(9U, 0.90f);
        case 15U:  // Sound Effects (120..127)
        default:
            return GmSynthPatch{
                static_cast<uint8_t>(seq::SynthEngineType::FM_DX),
                13U, 0.85f, 0.72f, 0.65f, 0.55f,
                0.80f, 0.38f, 0.008f, 0.40f, 0.45f, 0.35f,
            };
    }
}

uint32_t drum_kit_index_for_pc(uint8_t kit_pc) noexcept {
    switch (kit_pc & 0x7FU) {
        case 0U:   return 4U;  // GM Standard -> Standard Drums (SampleBank 9)
        case 1U:   return 2U;  // Room / Brush -> Acoustic Synth
        case 16U:  return 4U;  // Power Kit (default at boot C9 10) -> Standard Drums
        case 24U:  return 3U;  // Electronic Kit (C9 18) -> FM Electro
        case 25U:  return 0U;  // TR-808 Kit -> 808 Analog
        case 32U:  return 5U;  // Jazz / 707 -> 707 Vintage
        case 40U:  return 2U;  // Brush Kit -> Acoustic Synth
        case 48U:  return 4U;  // Orchestra -> Standard Drums
        case 56U:  return 3U;  // SFX -> FM Electro
        case 127U: return 1U;  // 909 -> 909 Techno
        default:   return 4U;
    }
}

}  // namespace

StereoTwoBandEq::StereoTwoBandEq(uint32_t sample_rate) noexcept
    : sample_rate_(std::clamp(sample_rate, 8000U, 192000U)) {
    recompute_coeffs();
}

void StereoTwoBandEq::set_sample_rate(uint32_t sample_rate) noexcept {
    sample_rate_ = std::clamp(sample_rate, 8000U, 192000U);
    recompute_coeffs();
}

void StereoTwoBandEq::set_norms(float low_norm, float high_norm) noexcept {
    low_norm_ = std::clamp(low_norm, 0.0f, 1.0f);
    high_norm_ = std::clamp(high_norm, 0.0f, 1.0f);
    recompute_coeffs();
}

void StereoTwoBandEq::reset_state() noexcept {
    low_st_.fill(BiquadState{});
    high_st_.fill(BiquadState{});
}

StereoTwoBandEq::BiquadCoeffs StereoTwoBandEq::design_shelf(
    bool is_high,
    float freq_hz,
    float db_gain,
    float sr_hz) noexcept {
    BiquadCoeffs out;
    const float w0 = kTwoPi * std::min(freq_hz, sr_hz * 0.42f) / sr_hz;
    const float cosw = std::cos(w0);
    const float sinw = std::sin(w0);
    const float A = std::pow(10.0f, db_gain / 40.0f);
    const float S = 0.707f;
    const float slope_term = (A + 1.0f / A) * (1.0f / S - 1.0f) + 2.0f;
    const float alpha = sinw * 0.5f * std::sqrt(std::max(0.01f, slope_term));
    const float two_sqrtA_alpha = 2.0f * std::sqrt(A) * alpha;

    float b0, b1, b2, a0, a1, a2;
    if (!is_high) {
        b0 = A * ((A + 1.0f) - (A - 1.0f) * cosw + two_sqrtA_alpha);
        b1 = 2.0f * A * ((A - 1.0f) - (A + 1.0f) * cosw);
        b2 = A * ((A + 1.0f) - (A - 1.0f) * cosw - two_sqrtA_alpha);
        a0 = (A + 1.0f) + (A - 1.0f) * cosw + two_sqrtA_alpha;
        a1 = -2.0f * ((A - 1.0f) + (A + 1.0f) * cosw);
        a2 = (A + 1.0f) + (A - 1.0f) * cosw - two_sqrtA_alpha;
    } else {
        b0 = A * ((A + 1.0f) + (A - 1.0f) * cosw + two_sqrtA_alpha);
        b1 = -2.0f * A * ((A - 1.0f) + (A + 1.0f) * cosw);
        b2 = A * ((A + 1.0f) + (A - 1.0f) * cosw - two_sqrtA_alpha);
        a0 = (A + 1.0f) - (A - 1.0f) * cosw + two_sqrtA_alpha;
        a1 = 2.0f * ((A - 1.0f) - (A + 1.0f) * cosw);
        a2 = (A + 1.0f) - (A - 1.0f) * cosw - two_sqrtA_alpha;
    }
    const float inv_a0 = 1.0f / std::max(1.0e-6f, a0);
    out.b0 = b0 * inv_a0;
    out.b1 = b1 * inv_a0;
    out.b2 = b2 * inv_a0;
    out.a1 = a1 * inv_a0;
    out.a2 = a2 * inv_a0;
    return out;
}

void StereoTwoBandEq::recompute_coeffs() noexcept {
    const float low_db = (low_norm_ - 0.5f) * 18.0f;   // +-9 dB
    const float high_db = (high_norm_ - 0.5f) * 18.0f;
    bypass_ = (std::fabs(low_db) < 0.05f) && (std::fabs(high_db) < 0.05f);
    if (bypass_) {
        low_c_ = BiquadCoeffs{};
        high_c_ = BiquadCoeffs{};
        return;
    }
    const float sr = static_cast<float>(sample_rate_);
    low_c_ = design_shelf(false, 220.0f, low_db, sr);
    high_c_ = design_shelf(true, 3500.0f, high_db, sr);
}

float StereoTwoBandEq::run_biquad(const BiquadCoeffs& c, BiquadState& st, float x) noexcept {
    const float y = c.b0 * x + st.z1;
    st.z1 = c.b1 * x - c.a1 * y + st.z2;
    st.z2 = c.b2 * x - c.a2 * y;
    if (std::fabs(st.z1) < 1.0e-15f) st.z1 = 0.0f;
    if (std::fabs(st.z2) < 1.0e-15f) st.z2 = 0.0f;
    return y;
}

void StereoTwoBandEq::process(float* interleaved_lr, uint32_t num_frames) noexcept {
    if (bypass_ || interleaved_lr == nullptr || num_frames == 0U) {
        return;
    }
    for (uint32_t i = 0U; i < num_frames; ++i) {
        float l = interleaved_lr[i * 2U + 0U];
        float r = interleaved_lr[i * 2U + 1U];
        l = run_biquad(low_c_, low_st_[0], l);
        l = run_biquad(high_c_, high_st_[0], l);
        r = run_biquad(low_c_, low_st_[1], r);
        r = run_biquad(high_c_, high_st_[1], r);
        interleaved_lr[i * 2U + 0U] = std::clamp(l, -1.5f, 1.5f);
        interleaved_lr[i * 2U + 1U] = std::clamp(r, -1.5f, 1.5f);
    }
}

Sam2635SynthBridge::Sam2635SynthBridge(uint32_t sample_rate) noexcept : eq_(sample_rate) {
    reset();
}

void Sam2635SynthBridge::reset() noexcept {
    cc7_.fill(127U);
    cc11_.fill(127U);
    nrpn_msb_.fill(0x7FU);
    nrpn_lsb_.fill(0x7FU);
    user_slot_override_.fill(false);
    active_gm_prog_ = 0U;
    active_drum_kit_pc_ = 16U;
    eq_.set_norms(0.5f, 0.5f);
    eq_.reset_state();
}

void Sam2635SynthBridge::set_sample_rate(uint32_t sample_rate) noexcept {
    eq_.set_sample_rate(sample_rate);
}

void Sam2635SynthBridge::apply_gm_program(uint8_t ch, uint8_t prog, seq::BuiltInSynth& synth) noexcept {
    if (ch == 0U) {
        active_gm_prog_ = prog & 0x7FU;
    }
    if (ch == 9U || user_slot_override_[ch & 0x0FU]) {
        return;
    }
    const GmSynthPatch patch = gm_patch_for_program(prog & 0x7FU);
    synth.set_channel_is_drum(ch, false);
    synth.set_channel_synth_engine(ch, static_cast<seq::SynthEngineType>(patch.engine));
    synth.set_channel_preset_index(ch, patch.preset);
    synth.set_channel_engine_param(ch, 0U, patch.p0);
    synth.set_channel_engine_param(ch, 1U, patch.p1);
    synth.set_channel_engine_param(ch, 2U, patch.p2);
    synth.set_channel_engine_param(ch, 3U, patch.p3);
    synth.set_channel_cutoff(ch, patch.cutoff);
    synth.set_channel_resonance(ch, patch.res);
    synth.set_channel_attack(ch, patch.atk);
    synth.set_channel_decay(ch, patch.dec);
    synth.set_channel_sustain(ch, patch.sus);
    synth.set_channel_release(ch, patch.rel);
}

void Sam2635SynthBridge::apply_drum_kit_pc(uint8_t ch, uint8_t kit_pc, seq::BuiltInSynth& synth) noexcept {
    active_drum_kit_pc_ = kit_pc & 0x7FU;
    synth.set_channel_is_drum(ch, true);
    if (user_slot_override_[ch & 0x0FU]) {
        return;
    }
    const uint32_t kit_idx = drum_kit_index_for_pc(active_drum_kit_pc_);
    synth.set_channel_drum_kit_index(ch, kit_idx);
    synth.set_drum_kit_index(kit_idx);
}

void Sam2635SynthBridge::forward_combined_cc7(uint8_t ch, seq::BuiltInSynth& synth) noexcept {
    const uint32_t v7 = cc7_[ch];
    const uint32_t v11 = cc11_[ch];
    const uint8_t combined = static_cast<uint8_t>((v7 * v11 + 63U) / 127U);
    const uint8_t msg[3] = {static_cast<uint8_t>(0xB0U | ch), 7U, combined};
    synth.process_midi_bytes(msg, sizeof(msg));
}

void Sam2635SynthBridge::process_midi(const uint8_t* msg, size_t len, seq::BuiltInSynth& synth) noexcept {
    if (msg == nullptr || len == 0U) {
        return;
    }
    const uint8_t status = msg[0];
    if (status == 0xF0U) {
        // GM System On resets expression & 2-band EQ
        if (len >= 6U && msg[1] == 0x7EU && msg[3] == 0x09U && msg[4] == 0x01U) {
            cc11_.fill(127U);
            eq_.set_norms(0.5f, 0.5f);
        }
        return;
    }
    if (status < 0x80U || status >= 0xF0U) {
        return;
    }

    const uint8_t hi = status & 0xF0U;
    const uint8_t ch = status & 0x0FU;

    if (hi == 0xC0U && len >= 2U) {
        if (ch == 9U) {
            apply_drum_kit_pc(ch, msg[1], synth);
        } else {
            apply_gm_program(ch, msg[1], synth);
        }
        return;
    }

    if (hi == 0xB0U && len >= 3U) {
        const uint8_t cc = msg[1] & 0x7FU;
        const uint8_t val = msg[2] & 0x7FU;
        if (cc == 7U) {
            cc7_[ch] = val;
            forward_combined_cc7(ch, synth);
            return;
        }
        if (cc == 11U) {
            cc11_[ch] = val;
            forward_combined_cc7(ch, synth);
            return;
        }
        if (cc == 99U) {
            nrpn_msb_[ch] = val;
            return;
        }
        if (cc == 98U) {
            nrpn_lsb_[ch] = val;
            return;
        }
        if (cc == 6U) {
            if (nrpn_msb_[ch] == 0x37U) {
                const float norm = static_cast<float>(val) / 127.0f;
                if (nrpn_lsb_[ch] == 0x00U) {
                    eq_.set_norms(norm, eq_.high_norm());
                } else if (nrpn_lsb_[ch] == 0x03U) {
                    eq_.set_norms(eq_.low_norm(), norm);
                }
            }
            return;
        }
        if (cc == 121U) {
            cc7_[ch] = 127U;
            cc11_[ch] = 127U;
            nrpn_msb_[ch] = 0x7FU;
            nrpn_lsb_[ch] = 0x7FU;
            eq_.set_norms(0.5f, 0.5f);
        }
    }

    synth.process_midi_bytes(msg, len);
}

void Sam2635SynthBridge::process_audio_eq(float* interleaved_lr, uint32_t num_frames) noexcept {
    eq_.process(interleaved_lr, num_frames);
}

}  // namespace mpk
