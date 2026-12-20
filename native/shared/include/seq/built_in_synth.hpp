#pragma once

#include <array>
#include <atomic>
#include <cstddef>
#include <cstdint>
#include <memory>

#include "seq/midi_types.hpp"
#include "seq/sample_bank.hpp"

namespace seq {

enum class SynthPreset : uint8_t {
    ACID_BASS = 0,
    ANALOG_LEAD = 1,
    FM_PLUCK = 2,
    WARM_PAD = 3,
    COUNT = 4,
};

enum class DrumKit : uint8_t {
    ANALOG_808 = 0,
    PUNCH_909 = 1,
    ACOUSTIC_STUDIO = 2,
    ELECTRO_FM = 3,
    COUNT = 4,
};

enum class DrumPolyphonyMode : uint8_t {
    POLY_FULL = 0,
    POLY_CHOKE = 1,
    MONO_PER_PAD = 2,
    COUNT = 3,
};

enum class SynthEngineType : uint8_t {
    PRESET_LEGACY = 0,   // Legacy 0..20 presets (incl. SampleBank 4..12, 18..20)
    ANALOG_VA = 1,       // Subtractive Dual VA + Sub + Resonant SVF
    FM_DX = 2,           // 4-Op DX Phase Modulation
    SUPERSAW = 3,        // 5-Osc Detuned Unison + Drive
    ADDITIVE = 4,        // 6-Harmonic Drawbar Organ + Rotary
    PHYSICAL_PLUCK = 5,  // Karplus-Strong Waveguide Pluck
    SYNTH_LEAD = 6,      // Customizable Multi-Wave Mono/Poly Synth Lead + Glide + Vibrato
    COUNT = 7,
};

inline const char* synth_preset_name(SynthPreset preset) noexcept {
    switch (preset) {
        case SynthPreset::ACID_BASS:
            return "Acid Bass";
        case SynthPreset::ANALOG_LEAD:
            return "Analog Lead";
        case SynthPreset::FM_PLUCK:
            return "FM Pluck";
        case SynthPreset::WARM_PAD:
            return "Warm Pad";
        default:
            return "Unknown";
    }
}

inline const char* drum_kit_name(DrumKit kit) noexcept {
    switch (kit) {
        case DrumKit::ANALOG_808:
            return "808 Analog";
        case DrumKit::PUNCH_909:
            return "909 Techno";
        case DrumKit::ACOUSTIC_STUDIO:
            return "Acoustic";
        case DrumKit::ELECTRO_FM:
            return "FM Electro";
        default:
            return "Unknown";
    }
}

inline const char* drum_polyphony_mode_name(DrumPolyphonyMode mode) noexcept {
    switch (mode) {
        case DrumPolyphonyMode::POLY_FULL:
            return "Full Poly";
        case DrumPolyphonyMode::POLY_CHOKE:
            return "Poly + HH Choke";
        case DrumPolyphonyMode::MONO_PER_PAD:
            return "Mono / Pad";
        default:
            return "Unknown";
    }
}

inline const char* synth_engine_name(SynthEngineType engine) noexcept {
    switch (engine) {
        case SynthEngineType::PRESET_LEGACY:
            return "Legacy";
        case SynthEngineType::ANALOG_VA:
            return "Analog VA";
        case SynthEngineType::FM_DX:
            return "FM DX";
        case SynthEngineType::SUPERSAW:
            return "Supersaw";
        case SynthEngineType::ADDITIVE:
            return "Additive";
        case SynthEngineType::PHYSICAL_PLUCK:
            return "Physical Pluck";
        case SynthEngineType::SYNTH_LEAD:
            return "Synth Lead";
        default:
            return "Unknown";
    }
}

/// Real-time safe multi-timbral stereo synthesizer for standalone hosts and emulator tests. Supports 21 built-in presets (12 SampleBank instruments incl.
/// 4 acoustic pianos + 9 classic synth presets), 6 selectable multi-mode synth engines with
/// 4 parameters each, 6 drum kits, per-channel drum routing, per-channel ADSR/filter/pan/FX
/// sends, master mute, and Reverb/Chorus.
/// Zero heap allocations or locks occur in `process_midi`, `process_midi_bytes`, or `render_stereo`.
class BuiltInSynth {
public:
    static constexpr size_t MAX_MELODIC_VOICES = 48U;
    static constexpr size_t MAX_DRUM_VOICES = 32U;
    static constexpr uint32_t PRESET_COUNT = 21U;
    static constexpr uint32_t DRUM_KIT_COUNT = 6U;

    explicit BuiltInSynth(uint32_t sample_rate = 48000U) noexcept;

    BuiltInSynth(const BuiltInSynth&) = delete;
    BuiltInSynth& operator=(const BuiltInSynth&) = delete;

    void set_sample_rate(uint32_t sample_rate) noexcept;
    uint32_t sample_rate() const noexcept { return sample_rate_; }
    void reset() noexcept;

    void process_midi(const MidiEvent& event) noexcept;
    void process_midi_bytes(const uint8_t* data, size_t len) noexcept;
    void render_stereo(float* interleaved_lr, uint32_t num_frames) noexcept;

    void set_master_volume(float gain) noexcept;
    float master_volume() const noexcept { return master_volume_; }
    void set_master_muted(bool muted) noexcept;
    bool master_muted() const noexcept { return master_muted_; }

    // --- v1 Enum API (100% source & ordinal compatible with beatstep-pro & keystep-pro) ---
    void set_channel_preset(uint8_t channel, SynthPreset preset) noexcept;
    SynthPreset channel_preset(uint8_t channel) const noexcept;
    void set_drum_kit(DrumKit kit) noexcept;
    DrumKit drum_kit() const noexcept;
    void set_drum_polyphony(DrumPolyphonyMode mode) noexcept;
    DrumPolyphonyMode drum_polyphony() const noexcept { return drum_polyphony_; }
    void set_channel_volume(uint8_t channel, float gain) noexcept;
    float channel_volume(uint8_t channel) const noexcept;

    // --- Additive Preset / Kit Discovery & Channel Routing API ---
    static constexpr uint32_t preset_count() noexcept { return PRESET_COUNT; }
    static const char* preset_name_by_index(uint32_t index) noexcept;
    static bool preset_is_sampled(uint32_t index) noexcept;
    void set_channel_preset_index(uint8_t channel, uint32_t index) noexcept;
    uint32_t channel_preset_index(uint8_t channel) const noexcept;

    static constexpr uint32_t drum_kit_count() noexcept { return DRUM_KIT_COUNT; }
    static const char* drum_kit_name_by_index(uint32_t index) noexcept;
    static bool drum_kit_is_sampled(uint32_t index) noexcept;
    void set_drum_kit_index(uint32_t index) noexcept;
    uint32_t drum_kit_index() const noexcept { return drum_kit_index_; }

    void set_channel_is_drum(uint8_t channel, bool is_drum) noexcept;
    bool channel_is_drum(uint8_t channel) const noexcept;
    void set_channel_drum_kit_index(uint8_t channel, uint32_t index) noexcept;
    uint32_t channel_drum_kit_index(uint8_t channel) const noexcept;

    // --- Off-RT SampleBank Loading (thread-safe publish to RT audio thread) ---
    bool load_sample_bank(const uint8_t* data, size_t size) noexcept;
    bool has_sample_bank() const noexcept {
        return active_bank_.load(std::memory_order_acquire) != nullptr;
    }
    size_t sample_bank_ram_bytes() const noexcept;
    void clear_sample_bank() noexcept;

    // --- Per-Channel Synth Engine Selection & Parameters ---
    void set_channel_synth_engine(uint8_t channel, SynthEngineType engine) noexcept;
    SynthEngineType channel_synth_engine(uint8_t channel) const noexcept;
    void set_channel_engine_param(uint8_t channel, uint8_t param_index, float norm) noexcept;
    float channel_engine_param(uint8_t channel, uint8_t param_index) const noexcept;

    // --- Per-Channel Sound Shaping & Mix Controls ---
    void set_channel_muted(uint8_t channel, bool muted) noexcept;
    bool channel_muted(uint8_t channel) const noexcept;
    void set_channel_pan(uint8_t channel, float pan) noexcept;
    float channel_pan(uint8_t channel) const noexcept;
    void set_channel_attack(uint8_t channel, float norm) noexcept;
    float channel_attack(uint8_t channel) const noexcept;
    void set_channel_decay(uint8_t channel, float norm) noexcept;
    float channel_decay(uint8_t channel) const noexcept;
    void set_channel_sustain(uint8_t channel, float norm) noexcept;
    float channel_sustain(uint8_t channel) const noexcept;
    void set_channel_release(uint8_t channel, float norm) noexcept;
    float channel_release(uint8_t channel) const noexcept;
    void set_channel_cutoff(uint8_t channel, float norm) noexcept;
    float channel_cutoff(uint8_t channel) const noexcept;
    void set_channel_resonance(uint8_t channel, float norm) noexcept;
    float channel_resonance(uint8_t channel) const noexcept;
    void set_channel_reverb_send(uint8_t channel, float norm) noexcept;
    float channel_reverb_send(uint8_t channel) const noexcept;
    void set_channel_chorus_send(uint8_t channel, float norm) noexcept;
    float channel_chorus_send(uint8_t channel) const noexcept;

    // --- Master Stereo FX Controls (default dry 0.0 on reset()) ---
    void set_reverb_mix(float mix) noexcept;
    float reverb_mix() const noexcept { return reverb_mix_; }
    void set_reverb_size(float size) noexcept;
    float reverb_size() const noexcept { return reverb_size_; }
    void set_chorus_mix(float mix) noexcept;
    float chorus_mix() const noexcept { return chorus_mix_; }

    void trigger_metronome(bool accent) noexcept;
    void all_notes_off(int channel = -1) noexcept;
    void all_sound_off(int channel = -1) noexcept;

    size_t active_voice_count() const noexcept;
    uint16_t active_channel_mask() const noexcept;
    float peak_level_l() const noexcept { return peak_l_; }
    float peak_level_r() const noexcept { return peak_r_; }

private:
    enum class EnvStage : uint8_t {
        OFF = 0,
        ATTACK = 1,
        DECAY = 2,
        SUSTAIN = 3,
        RELEASE = 4,
    };

    enum class DrumKind : uint8_t {
        KICK = 0,
        RIM = 1,
        SNARE = 2,
        CLAP = 3,
        TOM = 4,
        CLOSED_HH = 5,
        OPEN_HH = 6,
        CYMBAL = 7,
        COWBELL = 8,
        SAMPLED = 9,
    };

    struct MelodicVoice {
        bool active = false;
        bool gate = false;
        bool sustained = false;
        bool pending_release = false;
        bool is_sampled = false;
        SynthEngineType synth_engine = SynthEngineType::PRESET_LEGACY;
        EnvStage stage = EnvStage::OFF;
        uint8_t channel = 0U;
        uint8_t note = 0U;
        uint8_t velocity = 0U;
        uint8_t loop_mode = 0U;
        uint32_t preset_index = 2U;
        uint16_t sample_index = 0U;
        uint32_t sample_len = 0U;
        uint32_t loop_start = 0U;
        uint32_t loop_end = 0U;
        double sample_pos = 0.0;
        double sample_inc = 0.0;
        double base_sample_inc = 0.0;
        float zone_gain = 1.0f;
        float zone_pan = 0.0f;
        float zone_fc_hz = 18000.0f;
        float atk_inc = 0.01f;
        float dec_coeff = 0.999f;
        float sus_lvl = 0.6f;
        float rel_coeff = 0.999f;
        float filt_dec = 0.999f;
        float mod_env = 1.0f;
        float mod_dec_coeff = 0.999f;
        float base_atk_s = 0.004f;
        float base_dec_s = 0.220f;
        float base_sus = 0.65f;
        float base_rel_s = 0.090f;
        float freq_hz = 440.0f;
        float target_freq_hz = 440.0f;
        float phase = 0.0f;
        float phase2 = 0.0f;
        float phase3 = 0.0f;
        float phase4 = 0.0f;
        float sub_phase = 0.0f;
        float lfo_phase = 0.0f;
        float fm_fb_prev = 0.0f;
        float env = 0.0f;
        float filter_env = 0.0f;
        float svf_low = 0.0f;
        float svf_band = 0.0f;
        uint32_t pluck_write = 0U;
        float pluck_delay_samples = 100.0f;
        uint64_t age = 0ULL;
    };

    struct DrumVoice {
        bool active = false;
        bool choking = false;
        DrumKind kind = DrumKind::KICK;
        uint8_t channel = 9U;
        uint8_t note = 0U;
        uint8_t exclusive_class = 0U;
        uint16_t sample_index = 0U;
        uint32_t sample_len = 0U;
        double sample_pos = 0.0;
        double sample_inc = 1.0;
        float gain = 0.0f;
        float pitch_hz = 100.0f;
        float base_hz = 60.0f;
        float phase = 0.0f;
        float phase2 = 0.0f;
        float env_amp = 0.0f;
        float env_noise = 0.0f;
        float env_pitch = 0.0f;
        float decay_amp = 0.999f;
        float decay_noise = 0.998f;
        float decay_pitch = 0.995f;
        float bp_low = 0.0f;
        float bp_band = 0.0f;
        float pan = 0.0f;
        float tone_mix = 0.5f;
        float fm_index = 0.0f;
        float hp_cut = 0.59f;
        uint64_t age = 0ULL;
    };

    struct ChannelState {
        SynthEngineType synth_engine = SynthEngineType::PRESET_LEGACY;
        std::array<float, 4> engine_params = {0.5f, 0.5f, 0.5f, 0.5f};
        uint32_t preset_index = 2U;
        uint32_t drum_kit_index = 0U;
        bool is_drum = false;
        bool muted = false;
        float ui_volume = 0.85f;
        float cc7_volume = 1.0f;
        float pan = 0.0f;
        float cutoff_norm = 0.65f;
        float resonance = 0.35f;
        float attack_norm = 0.5f;
        float decay_norm = 0.5f;
        float sustain_norm = 0.5f;
        float release_norm = 0.5f;
        float reverb_send = 0.35f;
        float chorus_send = 0.20f;
        float mod_wheel = 0.0f;
        float aftertouch = 0.0f;
        float pitch_bend_semitones = 0.0f;
        float last_freq_hz = 0.0f;
        bool sustain_pedal = false;
    };

    struct PresetParams {
        float atk_s = 0.004f;
        float dec_s = 0.220f;
        float sus_lvl = 0.65f;
        float rel_s = 0.090f;
        float base_cutoff = 620.0f;
        float env_cutoff = 4400.0f;
    };

    struct MetronomeVoice {
        bool active = false;
        float phase = 0.0f;
        float freq_hz = 1000.0f;
        float env = 0.0f;
        float gain = 0.0f;
    };

    static constexpr uint32_t kPluckBufLen = 2048U;
    static constexpr size_t kNumCombs = 4U;
    static constexpr size_t kNumAllpasses = 2U;
    static constexpr size_t kMaxCombBuf = 1600U;
    static constexpr size_t kMaxApBuf = 640U;
    static constexpr size_t kChorusBuf = 1024U;

    struct StereoFxState {
        std::array<std::array<float, kMaxCombBuf>, kNumCombs> comb_l{};
        std::array<std::array<float, kMaxCombBuf>, kNumCombs> comb_r{};
        std::array<float, kNumCombs> comb_filt_l{};
        std::array<float, kNumCombs> comb_filt_r{};
        std::array<uint32_t, kNumCombs> comb_idx_l{};
        std::array<uint32_t, kNumCombs> comb_idx_r{};
        std::array<uint32_t, kNumCombs> comb_len_l{};
        std::array<uint32_t, kNumCombs> comb_len_r{};

        std::array<std::array<float, kMaxApBuf>, kNumAllpasses> ap_l{};
        std::array<std::array<float, kMaxApBuf>, kNumAllpasses> ap_r{};
        std::array<uint32_t, kNumAllpasses> ap_idx_l{};
        std::array<uint32_t, kNumAllpasses> ap_idx_r{};
        std::array<uint32_t, kNumAllpasses> ap_len_l{};
        std::array<uint32_t, kNumAllpasses> ap_len_r{};

        std::array<float, kChorusBuf> chorus_l{};
        std::array<float, kChorusBuf> chorus_r{};
        uint32_t chorus_write = 0U;
        float chorus_lfo = 0.0f;
        bool rev_active = false;
        bool cho_active = false;
    };

    uint32_t sample_rate_ = 48000U;
    float choke_coeff_ = 0.976f;
    float glide_coeff_ = 0.00095f;
    float metro_decay_ = 0.9968f;
    float clap_f_ = 0.16f;
    float hh_f_ = 0.59f;
    float master_volume_ = 0.85f;
    bool master_muted_ = false;
    float master_mute_gain_ = 1.0f;
    float mute_ramp_step_ = 0.0041667f;
    uint32_t drum_kit_index_ = 0U;
    DrumPolyphonyMode drum_polyphony_ = DrumPolyphonyMode::POLY_FULL;
    float reverb_mix_ = 0.0f;
    float reverb_size_ = 0.45f;
    float chorus_mix_ = 0.0f;
    float peak_l_ = 0.0f;
    float peak_r_ = 0.0f;
    uint64_t voice_age_counter_ = 0ULL;
    uint32_t rng_state_ = 0x1234'5678U;

    std::unique_ptr<SampleBank> bank_storage_;
    std::atomic<const SampleBank*> active_bank_{nullptr};
    std::unique_ptr<std::array<std::array<float, kPluckBufLen>, MAX_MELODIC_VOICES>> pluck_bufs_;

    std::array<MelodicVoice, MAX_MELODIC_VOICES> melodic_voices_{};
    std::array<DrumVoice, MAX_DRUM_VOICES> drum_voices_{};
    std::array<ChannelState, 16> channels_{};
    MetronomeVoice metro_{};
    StereoFxState fx_{};

    void recompute_coeffs() noexcept;
    void clear_fx_buffers() noexcept;
    void compute_voice_adsr(
        const ChannelState& cs,
        float base_atk_s,
        float base_dec_s,
        float base_sus,
        float base_rel_s,
        float& out_atk_inc,
        float& out_dec_coeff,
        float& out_sus_lvl,
        float& out_rel_coeff,
        float& out_filt_dec) const noexcept;
    void refresh_channel_voice_adsr(uint8_t ch) noexcept;
    void handle_note_on(uint8_t ch, uint8_t note, uint8_t vel) noexcept;
    void handle_note_off(uint8_t ch, uint8_t note) noexcept;
    void release_sustained_voices(uint8_t ch) noexcept;
    void handle_control_change(uint8_t ch, uint8_t cc, uint8_t val) noexcept;
    void trigger_drum(uint8_t ch, uint8_t note, uint8_t vel) noexcept;
    void choke_open_hihat(uint8_t ch, uint8_t exclusive_class, uint8_t trigger_note) noexcept;
    float next_noise() noexcept;
};

}  // namespace seq
