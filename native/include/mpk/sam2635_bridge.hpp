#pragma once

#include <array>
#include <cstddef>
#include <cstdint>

#include "seq/built_in_synth.hpp"

namespace mpk {

/// Zero-allocation stereo 2-band biquad shelving EQ (220 Hz low shelf, 3500 Hz high shelf, +-9 dB)
/// modeling the SAM2635 NRPN 0x37 0x00 (EQ Low) and NRPN 0x37 0x03 (EQ High) stage.
class StereoTwoBandEq {
public:
    explicit StereoTwoBandEq(uint32_t sample_rate = 48000U) noexcept;

    void set_sample_rate(uint32_t sample_rate) noexcept;
    void set_norms(float low_norm, float high_norm) noexcept;
    void reset_state() noexcept;
    void process(float* interleaved_lr, uint32_t num_frames) noexcept;

    float low_norm() const noexcept { return low_norm_; }
    float high_norm() const noexcept { return high_norm_; }

private:
    struct BiquadCoeffs {
        float b0 = 1.0f;
        float b1 = 0.0f;
        float b2 = 0.0f;
        float a1 = 0.0f;
        float a2 = 0.0f;
    };

    struct BiquadState {
        float z1 = 0.0f;
        float z2 = 0.0f;
    };

    uint32_t sample_rate_ = 48000U;
    float low_norm_ = 0.5f;
    float high_norm_ = 0.5f;
    bool bypass_ = true;

    BiquadCoeffs low_c_{};
    BiquadCoeffs high_c_{};
    std::array<BiquadState, 2> low_st_{};
    std::array<BiquadState, 2> high_st_{};

    void recompute_coeffs() noexcept;
    static BiquadCoeffs design_shelf(bool is_high, float freq_hz, float db_gain, float sr_hz) noexcept;
    static float run_biquad(const BiquadCoeffs& c, BiquadState& st, float x) noexcept;
};

/// Translates Dream SAM2635 UART MIDI messages (GM Program Changes, Ch10 Drum Kit LUT,
/// CC 7 + CC 11 gain merge, and NRPN 0x37 0x00/0x03 EQ) onto `seq::BuiltInSynth`.
class Sam2635SynthBridge {
public:
    explicit Sam2635SynthBridge(uint32_t sample_rate = 48000U) noexcept;

    void reset() noexcept;
    void set_sample_rate(uint32_t sample_rate) noexcept;
    void process_midi(const uint8_t* msg, size_t len, seq::BuiltInSynth& synth) noexcept;
    void process_audio_eq(float* interleaved_lr, uint32_t num_frames) noexcept;

    void set_user_override(uint8_t ch, bool overridden) noexcept {
        if (ch < 16U) {
            user_slot_override_[ch] = overridden;
        }
    }
    bool user_override(uint8_t ch) const noexcept {
        return (ch < 16U) && user_slot_override_[ch];
    }

    uint8_t active_gm_program() const noexcept { return active_gm_prog_; }
    uint8_t active_drum_kit_pc() const noexcept { return active_drum_kit_pc_; }
    float eq_low_norm() const noexcept { return eq_.low_norm(); }
    float eq_high_norm() const noexcept { return eq_.high_norm(); }

private:
    StereoTwoBandEq eq_;
    std::array<uint8_t, 16> cc7_{};
    std::array<uint8_t, 16> cc11_{};
    std::array<uint8_t, 16> nrpn_msb_{};
    std::array<uint8_t, 16> nrpn_lsb_{};
    std::array<bool, 16> user_slot_override_{};
    uint8_t active_gm_prog_ = 0U;
    uint8_t active_drum_kit_pc_ = 16U;

    void apply_gm_program(uint8_t ch, uint8_t prog, seq::BuiltInSynth& synth) noexcept;
    void apply_drum_kit_pc(uint8_t ch, uint8_t kit_pc, seq::BuiltInSynth& synth) noexcept;
    void forward_combined_cc7(uint8_t ch, seq::BuiltInSynth& synth) noexcept;
};

}  // namespace mpk
