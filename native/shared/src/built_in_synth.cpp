#include "seq/built_in_synth.hpp"

#include <algorithm>
#include <cmath>
#include <tuple>

namespace seq {

namespace {

constexpr float kTwoPi = 6.28318530717958647692f;
constexpr float kPi = 3.14159265358979323846f;

constexpr const char* kPresetNames[BuiltInSynth::PRESET_COUNT] = {
    "Acid Bass",          // 0
    "Analog Lead",        // 1
    "FM Pluck",           // 2
    "Warm Pad",           // 3
    "Grand Piano",        // 4 (SampleBank 0)
    "El Piano",           // 5 (SampleBank 1)
    "Blown Bottle",       // 6 (SampleBank 2)
    "Synth Lead",         // 7 (SampleBank 3)
    "Celesta",            // 8 (SampleBank 4)
    "Xylophone",          // 9 (SampleBank 5)
    "Ac Guitar",          // 10 (SampleBank 6)
    "Tinkle Bells",       // 11 (SampleBank 7)
    "Glockenspiel",       // 12 (SampleBank 8)
    "FM Synth",           // 13 (4-op DX FM)
    "Supersaw",           // 14 (5-osc detuned saw)
    "Sub Bass",           // 15 (Triangle + saw + sub)
    "Pulse Arp",          // 16 (PWM pulse)
    "Organ",              // 17 (Drawbar additive)
    "Grand Piano Crisp",  // 18 (SampleBank 10)
    "Salamander Grand",   // 19 (SampleBank 11)
    "Disklavier Grand",   // 20 (SampleBank 12)
};

constexpr int32_t preset_to_sample_slot(uint32_t index) noexcept {
    if (index >= 4U && index <= 12U) {
        return static_cast<int32_t>(index - 4U);
    }
    if (index >= 18U && index <= 20U) {
        return static_cast<int32_t>(index - 8U);
    }
    return -1;
}

constexpr const char* kDrumKitNames[BuiltInSynth::DRUM_KIT_COUNT] = {
    "808 Analog",
    "909 Techno",
    "Acoustic Synth",
    "FM Electro",
    "Standard Drums",  // 4 (SampleBank 9)
    "707 Vintage",     // 5 (SampleBank 13)
};

constexpr int32_t drum_kit_to_sample_slot(uint32_t index) noexcept {
    if (index == 4U) {
        return 9;
    }
    if (index == 5U) {
        return 13;
    }
    return -1;
}

inline float clampf(float v, float lo, float hi) noexcept {
    return (v < lo) ? lo : ((v > hi) ? hi : v);
}

inline float clamp_unit(float v, float fallback) noexcept {
    return std::isfinite(v) ? clampf(v, 0.0f, 1.0f) : fallback;
}

inline float midi_note_to_hz(uint8_t note, float bend_semitones) noexcept {
    const float semi = static_cast<float>(note) - 69.0f + bend_semitones;
    return 440.0f * std::exp2(semi / 12.0f);
}

inline float poly_blep(float t, float dt) noexcept {
    if (dt <= 0.0f) {
        return 0.0f;
    }
    if (t < dt) {
        const float x = t / dt;
        return x + x - x * x - 1.0f;
    }
    if (t > 1.0f - dt) {
        const float x = (t - 1.0f) / dt;
        return x * x + x + x + 1.0f;
    }
    return 0.0f;
}

inline float sanitize_denormal(float v) noexcept {
    return (std::fabs(v) < 1.0e-15f || !std::isfinite(v)) ? 0.0f : v;
}

inline float fast_sin_turns(float turns) noexcept {
    float s = turns - std::floor(turns);
    if (s > 0.5f) s -= 1.0f;
    if (s > 0.25f) {
        s = 0.5f - s;
    } else if (s < -0.25f) {
        s = -0.5f - s;
    }
    const float theta = kTwoPi * s;
    const float t2 = theta * theta;
    return theta * (1.0f + t2 * (-0.1666665f + t2 * (0.0083330f - 0.00019807f * t2)));
}

inline float fast_tanh(float x) noexcept {
    if (x <= -3.0f) return -1.0f;
    if (x >= 3.0f) return 1.0f;
    const float x2 = x * x;
    return clampf(x * (27.0f + x2) / (27.0f + 9.0f * x2), -1.0f, 1.0f);
}

inline float catmull_rom(float ym1, float y0, float y1, float y2, float t) noexcept {
    const float a0 = -0.5f * ym1 + 1.5f * y0 - 1.5f * y1 + 0.5f * y2;
    const float a1 = ym1 - 2.5f * y0 + 2.0f * y1 - 0.5f * y2;
    const float a2 = -0.5f * ym1 + 0.5f * y1;
    return ((a0 * t + a1) * t + a2) * t + y0;
}

struct PresetSpec {
    float atk_s;
    float dec_s;
    float sus_lvl;
    float rel_s;
    float base_cutoff;
    float env_cutoff;
};

constexpr PresetSpec kPresetSpecs[BuiltInSynth::PRESET_COUNT] = {
    {0.0020f, 0.160f, 0.35f, 0.055f, 240.0f, 4200.0f},   // 0: Acid Bass
    {0.0040f, 0.220f, 0.65f, 0.090f, 620.0f, 4400.0f},   // 1: Analog Lead
    {0.0015f, 0.190f, 0.22f, 0.080f, 900.0f, 5200.0f},   // 2: FM Pluck
    {0.0850f, 0.320f, 0.78f, 0.260f, 420.0f, 2400.0f},   // 3: Warm Pad
    {0.0030f, 0.900f, 0.15f, 0.280f, 800.0f, 5200.0f},   // 4: Grand Piano
    {0.0020f, 0.850f, 0.25f, 0.220f, 700.0f, 4200.0f},   // 5: El Piano
    {0.0250f, 0.250f, 0.82f, 0.220f, 650.0f, 2600.0f},   // 6: Blown Bottle
    {0.0040f, 0.220f, 0.75f, 0.140f, 950.0f, 4800.0f},   // 7: Synth Lead
    {0.0020f, 0.650f, 0.08f, 0.300f, 1100.0f, 5200.0f},  // 8: Celesta
    {0.0015f, 0.260f, 0.02f, 0.160f, 1200.0f, 5600.0f},  // 9: Xylophone
    {0.0020f, 0.750f, 0.12f, 0.220f, 780.0f, 4600.0f},   // 10: Ac Guitar
    {0.0015f, 0.550f, 0.05f, 0.350f, 1400.0f, 5600.0f},  // 11: Tinkle Bells
    {0.0015f, 0.700f, 0.05f, 0.350f, 1500.0f, 5800.0f},  // 12: Glockenspiel
    {0.0030f, 0.380f, 0.58f, 0.200f, 850.0f, 4800.0f},   // 13: FM Synth
    {0.0120f, 0.280f, 0.78f, 0.240f, 680.0f, 4400.0f},   // 14: Supersaw
    {0.0020f, 0.210f, 0.52f, 0.080f, 220.0f, 3400.0f},   // 15: Sub Bass
    {0.0020f, 0.170f, 0.38f, 0.085f, 550.0f, 4600.0f},   // 16: Pulse Arp
    {0.0030f, 0.120f, 0.92f, 0.070f, 1200.0f, 4200.0f},  // 17: Organ
    {0.0020f, 0.900f, 0.15f, 0.450f, 900.0f, 5200.0f},   // 18: Grand Piano Crisp
    {0.0020f, 0.900f, 0.15f, 0.450f, 900.0f, 5200.0f},   // 19: Salamander Grand
    {0.0020f, 0.900f, 0.15f, 0.450f, 900.0f, 5200.0f},   // 20: Disklavier Grand
};

}  // namespace

BuiltInSynth::BuiltInSynth(uint32_t sample_rate) noexcept
    : pluck_bufs_(std::make_unique<std::array<std::array<float, kPluckBufLen>, MAX_MELODIC_VOICES>>()) {
    sample_rate_ = std::clamp(sample_rate, 8000U, 192000U);
    reset();
}

const char* BuiltInSynth::preset_name_by_index(uint32_t index) noexcept {
    return (index < PRESET_COUNT) ? kPresetNames[index] : "Unknown";
}

bool BuiltInSynth::preset_is_sampled(uint32_t index) noexcept {
    return preset_to_sample_slot(index) >= 0;
}

const char* BuiltInSynth::drum_kit_name_by_index(uint32_t index) noexcept {
    return (index < DRUM_KIT_COUNT) ? kDrumKitNames[index] : "Unknown";
}

bool BuiltInSynth::drum_kit_is_sampled(uint32_t index) noexcept {
    return drum_kit_to_sample_slot(index) >= 0;
}

void BuiltInSynth::recompute_coeffs() noexcept {
    const float sr = static_cast<float>(sample_rate_);
    const float inv_sr = 1.0f / sr;
    mute_ramp_step_ = 1.0f / std::max(1.0f, 0.005f * sr);
    choke_coeff_ = std::exp(-4.60517f / std::max(1.0f, 0.012f * sr));
    glide_coeff_ = 1.0f - std::exp(-1.0f / std::max(1.0f, 0.022f * sr));
    metro_decay_ = std::exp(-4.60517f / std::max(1.0f, 0.030f * sr));
    clap_f_ = clampf(2.0f * std::sin(kPi * 1250.0f * inv_sr), 0.01f, 0.6f);
    hh_f_ = clampf(2.0f * std::sin(kPi * 4800.0f * inv_sr), 0.05f, 0.68f);

    static constexpr uint32_t kCombBase44k[kNumCombs] = {1116U, 1188U, 1277U, 1356U};
    static constexpr uint32_t kApBase44k[kNumAllpasses] = {556U, 441U};
    const float scale = sr / 44100.0f;
    for (size_t i = 0U; i < kNumCombs; ++i) {
        const uint32_t l_len = static_cast<uint32_t>(std::lround(static_cast<float>(kCombBase44k[i]) * scale));
        const uint32_t r_len = static_cast<uint32_t>(std::lround(static_cast<float>(kCombBase44k[i] + 23U) * scale));
        fx_.comb_len_l[i] = std::clamp<uint32_t>(l_len, 64U, static_cast<uint32_t>(kMaxCombBuf - 1U));
        fx_.comb_len_r[i] = std::clamp<uint32_t>(r_len, 64U, static_cast<uint32_t>(kMaxCombBuf - 1U));
        fx_.comb_idx_l[i] %= fx_.comb_len_l[i];
        fx_.comb_idx_r[i] %= fx_.comb_len_r[i];
    }
    for (size_t i = 0U; i < kNumAllpasses; ++i) {
        const uint32_t l_len = static_cast<uint32_t>(std::lround(static_cast<float>(kApBase44k[i]) * scale));
        const uint32_t r_len = static_cast<uint32_t>(std::lround(static_cast<float>(kApBase44k[i] + 23U) * scale));
        fx_.ap_len_l[i] = std::clamp<uint32_t>(l_len, 32U, static_cast<uint32_t>(kMaxApBuf - 1U));
        fx_.ap_len_r[i] = std::clamp<uint32_t>(r_len, 32U, static_cast<uint32_t>(kMaxApBuf - 1U));
        fx_.ap_idx_l[i] %= fx_.ap_len_l[i];
        fx_.ap_idx_r[i] %= fx_.ap_len_r[i];
    }
}

void BuiltInSynth::clear_fx_buffers() noexcept {
    for (size_t i = 0U; i < kNumCombs; ++i) {
        fx_.comb_l[i].fill(0.0f);
        fx_.comb_r[i].fill(0.0f);
        fx_.comb_filt_l[i] = 0.0f;
        fx_.comb_filt_r[i] = 0.0f;
        fx_.comb_idx_l[i] = 0U;
        fx_.comb_idx_r[i] = 0U;
    }
    for (size_t i = 0U; i < kNumAllpasses; ++i) {
        fx_.ap_l[i].fill(0.0f);
        fx_.ap_r[i].fill(0.0f);
        fx_.ap_idx_l[i] = 0U;
        fx_.ap_idx_r[i] = 0U;
    }
    fx_.chorus_l.fill(0.0f);
    fx_.chorus_r.fill(0.0f);
    fx_.chorus_write = 0U;
    fx_.rev_active = false;
    fx_.cho_active = false;
}

void BuiltInSynth::set_sample_rate(uint32_t sample_rate) noexcept {
    sample_rate_ = std::clamp(sample_rate, 8000U, 192000U);
    recompute_coeffs();
    for (uint8_t ch = 0U; ch < 16U; ++ch) {
        refresh_channel_voice_adsr(ch);
    }
}

void BuiltInSynth::reset() noexcept {
    melodic_voices_.fill(MelodicVoice{});
    drum_voices_.fill(DrumVoice{});
    channels_.fill(ChannelState{});
    if (pluck_bufs_) {
        for (auto& pb : *pluck_bufs_) {
            pb.fill(0.0f);
        }
    }
    master_muted_ = false;
    master_mute_gain_ = 1.0f;
    channels_[0].preset_index = 0U;  // ACID_BASS
    channels_[0].cutoff_norm = 0.48f;
    channels_[0].resonance = 0.55f;
    channels_[1].preset_index = 1U;  // ANALOG_LEAD
    channels_[1].cutoff_norm = 0.68f;
    channels_[1].resonance = 0.35f;
    channels_[2].preset_index = 2U;  // FM_PLUCK
    channels_[3].preset_index = 3U;  // WARM_PAD
    channels_[3].cutoff_norm = 0.58f;
    channels_[3].resonance = 0.25f;
    channels_[9].is_drum = true;
    channels_[9].drum_kit_index = 0U;

    drum_kit_index_ = 0U;
    drum_polyphony_ = DrumPolyphonyMode::POLY_FULL;
    reverb_mix_ = 0.0f;
    reverb_size_ = 0.45f;
    chorus_mix_ = 0.0f;
    recompute_coeffs();
    clear_fx_buffers();
    fx_.chorus_lfo = 0.0f;
    metro_ = MetronomeVoice{};
    peak_l_ = 0.0f;
    peak_r_ = 0.0f;
    voice_age_counter_ = 0ULL;
    rng_state_ = 0x1234'5678U;
}

bool BuiltInSynth::load_sample_bank(const uint8_t* data, size_t size) noexcept {
    std::unique_ptr<SampleBank> parsed = SampleBank::parse(data, size);
    if (!parsed) {
        return false;
    }
    std::unique_ptr<SampleBank> old = std::move(bank_storage_);
    bank_storage_ = std::move(parsed);
    active_bank_.store(bank_storage_.get(), std::memory_order_release);
    (void)old;
    return true;
}

size_t BuiltInSynth::sample_bank_ram_bytes() const noexcept {
    const SampleBank* bank = active_bank_.load(std::memory_order_acquire);
    return (bank != nullptr) ? bank->total_ram_bytes() : 0U;
}

void BuiltInSynth::clear_sample_bank() noexcept {
    active_bank_.store(nullptr, std::memory_order_release);
    bank_storage_.reset();
}

void BuiltInSynth::set_master_volume(float gain) noexcept {
    master_volume_ = std::isfinite(gain) ? clampf(gain, 0.0f, 1.5f) : 0.85f;
}

void BuiltInSynth::set_master_muted(bool muted) noexcept {
    master_muted_ = muted;
}

void BuiltInSynth::set_channel_synth_engine(uint8_t channel, SynthEngineType engine) noexcept {
    if (static_cast<uint8_t>(engine) < static_cast<uint8_t>(SynthEngineType::COUNT)) {
        channels_[channel & 0x0FU].synth_engine = engine;
    }
}

SynthEngineType BuiltInSynth::channel_synth_engine(uint8_t channel) const noexcept {
    return channels_[channel & 0x0FU].synth_engine;
}

void BuiltInSynth::set_channel_engine_param(uint8_t channel, uint8_t param_index, float norm) noexcept {
    if (param_index >= 4U) {
        return;
    }
    const uint8_t ch = channel & 0x0FU;
    const float val = clamp_unit(norm, 0.5f);
    channels_[ch].engine_params[param_index] = val;
    if (param_index == 3U && channels_[ch].synth_engine == SynthEngineType::FM_DX) {
        const float mod_dec_ms = 35.0f + val * val * 4465.0f;
        const float dec_c = std::exp(-3.5f / std::max(1.0f, static_cast<float>(sample_rate_) * (mod_dec_ms * 0.001f)));
        for (auto& v : melodic_voices_) {
            if (v.active && v.channel == ch && v.synth_engine == SynthEngineType::FM_DX) {
                v.mod_dec_coeff = dec_c;
            }
        }
    }
}

float BuiltInSynth::channel_engine_param(uint8_t channel, uint8_t param_index) const noexcept {
    return (param_index < 4U) ? channels_[channel & 0x0FU].engine_params[param_index] : 0.5f;
}

void BuiltInSynth::set_channel_preset(uint8_t channel, SynthPreset preset) noexcept {
    const uint32_t idx = static_cast<uint32_t>(preset);
    if (idx < static_cast<uint32_t>(SynthPreset::COUNT)) {
        set_channel_preset_index(channel, idx);
    }
}

SynthPreset BuiltInSynth::channel_preset(uint8_t channel) const noexcept {
    const uint32_t idx = channels_[channel & 0x0FU].preset_index;
    return (idx < static_cast<uint32_t>(SynthPreset::COUNT))
               ? static_cast<SynthPreset>(idx)
               : SynthPreset::WARM_PAD;
}

void BuiltInSynth::set_channel_preset_index(uint8_t channel, uint32_t index) noexcept {
    if (index < PRESET_COUNT) {
        channels_[channel & 0x0FU].preset_index = index;
    }
}

uint32_t BuiltInSynth::channel_preset_index(uint8_t channel) const noexcept {
    return channels_[channel & 0x0FU].preset_index;
}

void BuiltInSynth::set_drum_kit(DrumKit kit) noexcept {
    const uint32_t idx = static_cast<uint32_t>(kit);
    if (idx < static_cast<uint32_t>(DrumKit::COUNT)) {
        set_drum_kit_index(idx);
    }
}

DrumKit BuiltInSynth::drum_kit() const noexcept {
    return (drum_kit_index_ < static_cast<uint32_t>(DrumKit::COUNT))
               ? static_cast<DrumKit>(drum_kit_index_)
               : DrumKit::ACOUSTIC_STUDIO;
}

void BuiltInSynth::set_drum_kit_index(uint32_t index) noexcept {
    if (index < DRUM_KIT_COUNT) {
        drum_kit_index_ = index;
        channels_[9].drum_kit_index = index;
    }
}

void BuiltInSynth::set_drum_polyphony(DrumPolyphonyMode mode) noexcept {
    if (static_cast<uint8_t>(mode) < static_cast<uint8_t>(DrumPolyphonyMode::COUNT)) {
        drum_polyphony_ = mode;
    }
}

void BuiltInSynth::set_channel_is_drum(uint8_t channel, bool is_drum) noexcept {
    channels_[channel & 0x0FU].is_drum = is_drum;
}

bool BuiltInSynth::channel_is_drum(uint8_t channel) const noexcept {
    return channels_[channel & 0x0FU].is_drum;
}

void BuiltInSynth::set_channel_drum_kit_index(uint8_t channel, uint32_t index) noexcept {
    if (index < DRUM_KIT_COUNT) {
        const uint8_t ch = channel & 0x0FU;
        channels_[ch].drum_kit_index = index;
        if (ch == 9U) {
            drum_kit_index_ = index;
        }
    }
}

uint32_t BuiltInSynth::channel_drum_kit_index(uint8_t channel) const noexcept {
    return channels_[channel & 0x0FU].drum_kit_index;
}

void BuiltInSynth::set_channel_volume(uint8_t channel, float gain) noexcept {
    channels_[channel & 0x0FU].ui_volume = std::isfinite(gain) ? clampf(gain, 0.0f, 1.5f) : 0.85f;
}

float BuiltInSynth::channel_volume(uint8_t channel) const noexcept {
    return channels_[channel & 0x0FU].ui_volume;
}

void BuiltInSynth::set_channel_muted(uint8_t channel, bool muted) noexcept {
    channels_[channel & 0x0FU].muted = muted;
}

bool BuiltInSynth::channel_muted(uint8_t channel) const noexcept {
    return channels_[channel & 0x0FU].muted;
}

void BuiltInSynth::set_channel_pan(uint8_t channel, float pan) noexcept {
    channels_[channel & 0x0FU].pan = std::isfinite(pan) ? clampf(pan, -1.0f, 1.0f) : 0.0f;
}

float BuiltInSynth::channel_pan(uint8_t channel) const noexcept {
    return channels_[channel & 0x0FU].pan;
}

void BuiltInSynth::set_channel_attack(uint8_t channel, float norm) noexcept {
    const uint8_t ch = channel & 0x0FU;
    channels_[ch].attack_norm = clamp_unit(norm, 0.5f);
    refresh_channel_voice_adsr(ch);
}

float BuiltInSynth::channel_attack(uint8_t channel) const noexcept {
    return channels_[channel & 0x0FU].attack_norm;
}

void BuiltInSynth::set_channel_decay(uint8_t channel, float norm) noexcept {
    const uint8_t ch = channel & 0x0FU;
    channels_[ch].decay_norm = clamp_unit(norm, 0.5f);
    refresh_channel_voice_adsr(ch);
}

float BuiltInSynth::channel_decay(uint8_t channel) const noexcept {
    return channels_[channel & 0x0FU].decay_norm;
}

void BuiltInSynth::set_channel_sustain(uint8_t channel, float norm) noexcept {
    const uint8_t ch = channel & 0x0FU;
    channels_[ch].sustain_norm = clamp_unit(norm, 0.5f);
    refresh_channel_voice_adsr(ch);
}

float BuiltInSynth::channel_sustain(uint8_t channel) const noexcept {
    return channels_[channel & 0x0FU].sustain_norm;
}

void BuiltInSynth::set_channel_release(uint8_t channel, float norm) noexcept {
    const uint8_t ch = channel & 0x0FU;
    channels_[ch].release_norm = clamp_unit(norm, 0.5f);
    refresh_channel_voice_adsr(ch);
}

float BuiltInSynth::channel_release(uint8_t channel) const noexcept {
    return channels_[channel & 0x0FU].release_norm;
}

void BuiltInSynth::set_channel_cutoff(uint8_t channel, float norm) noexcept {
    channels_[channel & 0x0FU].cutoff_norm = std::isfinite(norm) ? clampf(norm, 0.02f, 1.0f) : 0.65f;
}

float BuiltInSynth::channel_cutoff(uint8_t channel) const noexcept {
    return channels_[channel & 0x0FU].cutoff_norm;
}

void BuiltInSynth::set_channel_resonance(uint8_t channel, float norm) noexcept {
    channels_[channel & 0x0FU].resonance = clamp_unit(norm, 0.35f);
}

float BuiltInSynth::channel_resonance(uint8_t channel) const noexcept {
    return channels_[channel & 0x0FU].resonance;
}

void BuiltInSynth::set_channel_reverb_send(uint8_t channel, float norm) noexcept {
    channels_[channel & 0x0FU].reverb_send = clamp_unit(norm, 0.35f);
}

float BuiltInSynth::channel_reverb_send(uint8_t channel) const noexcept {
    return channels_[channel & 0x0FU].reverb_send;
}

void BuiltInSynth::set_channel_chorus_send(uint8_t channel, float norm) noexcept {
    channels_[channel & 0x0FU].chorus_send = clamp_unit(norm, 0.20f);
}

float BuiltInSynth::channel_chorus_send(uint8_t channel) const noexcept {
    return channels_[channel & 0x0FU].chorus_send;
}

void BuiltInSynth::set_reverb_mix(float mix) noexcept {
    reverb_mix_ = clamp_unit(mix, 0.0f);
    if (reverb_mix_ <= 1.0e-5f) {
        fx_.rev_active = false;
    }
}

void BuiltInSynth::set_reverb_size(float size) noexcept {
    reverb_size_ = clamp_unit(size, 0.45f);
}

void BuiltInSynth::set_chorus_mix(float mix) noexcept {
    chorus_mix_ = clamp_unit(mix, 0.0f);
    if (chorus_mix_ <= 1.0e-5f) {
        fx_.cho_active = false;
    }
}

void BuiltInSynth::compute_voice_adsr(
    const ChannelState& cs,
    float base_atk_s,
    float base_dec_s,
    float base_sus,
    float base_rel_s,
    float& out_atk_inc,
    float& out_dec_coeff,
    float& out_sus_lvl,
    float& out_rel_coeff,
    float& out_filt_dec) const noexcept {
    const float inv_sr = 1.0f / static_cast<float>(sample_rate_);
    const float atk_mul = std::exp2((cs.attack_norm - 0.5f) * 6.0f);
    const float atk_add = std::max(0.0f, cs.attack_norm - 0.5f) * 0.60f;
    const float atk_s = clampf(base_atk_s * atk_mul + atk_add, 0.001f, 6.0f);

    const float dec_mul = std::exp2((cs.decay_norm - 0.5f) * 5.0f);
    const float dec_s = clampf(base_dec_s * dec_mul, 0.010f, 24.0f);

    const float rel_mul = std::exp2((cs.release_norm - 0.5f) * 6.0f);
    const float rel_add = std::max(0.0f, cs.release_norm - 0.5f) * 1.10f;
    const float rel_s = clampf(base_rel_s * rel_mul + rel_add, 0.010f, 8.0f);

    const float sus = (cs.sustain_norm <= 0.5f)
                          ? (base_sus * (cs.sustain_norm * 2.0f))
                          : (base_sus + (1.0f - base_sus) * ((cs.sustain_norm - 0.5f) * 2.0f));

    out_atk_inc = inv_sr / std::max(0.001f, atk_s);
    out_dec_coeff = std::exp(-3.5f * inv_sr / std::max(0.01f, dec_s));
    out_sus_lvl = clampf(sus, 0.0f, 1.0f);
    out_rel_coeff = std::exp(-4.6f * inv_sr / std::max(0.01f, rel_s));
    out_filt_dec = std::exp(-3.8f * inv_sr / std::max(0.02f, dec_s));
}

void BuiltInSynth::refresh_channel_voice_adsr(uint8_t ch) noexcept {
    const ChannelState& cs = channels_[ch & 0x0FU];
    for (auto& v : melodic_voices_) {
        if (v.active && v.channel == ch) {
            compute_voice_adsr(
                cs,
                v.base_atk_s,
                v.base_dec_s,
                v.base_sus,
                v.base_rel_s,
                v.atk_inc,
                v.dec_coeff,
                v.sus_lvl,
                v.rel_coeff,
                v.filt_dec);
        }
    }
}

float BuiltInSynth::next_noise() noexcept {
    uint32_t x = rng_state_;
    x ^= x << 13U;
    x ^= x >> 17U;
    x ^= x << 5U;
    rng_state_ = (x != 0U) ? x : 0x1234'5678U;
    return static_cast<float>(static_cast<int32_t>(rng_state_)) * (1.0f / 2147483648.0f);
}

void BuiltInSynth::process_midi(const MidiEvent& event) noexcept {
    if (event.raw_bytes.empty()) {
        return;
    }
    process_midi_bytes(event.raw_bytes.data(), event.raw_bytes.size());
}

void BuiltInSynth::process_midi_bytes(const uint8_t* data, size_t len) noexcept {
    if (data == nullptr || len == 0U) {
        return;
    }
    const uint8_t status = data[0];
    if (status >= 0xF0U) {
        return;
    }

    const uint8_t msg_type = status & 0xF0U;
    const uint8_t ch = status & 0x0FU;

    switch (msg_type) {
        case 0x80U:
            if (len >= 3U) {
                handle_note_off(ch, data[1] & 0x7FU);
            }
            break;
        case 0x90U:
            if (len >= 3U) {
                const uint8_t note = data[1] & 0x7FU;
                const uint8_t vel = data[2] & 0x7FU;
                if (vel == 0U) {
                    handle_note_off(ch, note);
                } else {
                    handle_note_on(ch, note, vel);
                }
            }
            break;
        case 0xA0U:
            if (len >= 3U) {
                channels_[ch].aftertouch = static_cast<float>(data[2] & 0x7FU) / 127.0f;
            }
            break;
        case 0xB0U:
            if (len >= 3U) {
                handle_control_change(ch, data[1] & 0x7FU, data[2] & 0x7FU);
            }
            break;
        case 0xD0U:
            if (len >= 2U) {
                channels_[ch].aftertouch = static_cast<float>(data[1] & 0x7FU) / 127.0f;
            }
            break;
        case 0xE0U:
            if (len >= 3U) {
                const uint32_t lsb = data[1] & 0x7FU;
                const uint32_t msb = data[2] & 0x7FU;
                const int32_t bend14 = static_cast<int32_t>((msb << 7U) | lsb) - 8192;
                const float bend_semi = (static_cast<float>(bend14) / 8192.0f) * 2.0f;
                const double bend_ratio = std::exp2(static_cast<double>(bend_semi) / 12.0);
                channels_[ch].pitch_bend_semitones = bend_semi;
                for (auto& v : melodic_voices_) {
                    if (v.active && v.channel == ch) {
                        v.target_freq_hz = midi_note_to_hz(v.note, bend_semi);
                        v.freq_hz = v.target_freq_hz;
                        if (v.is_sampled) {
                            v.sample_inc = v.base_sample_inc * bend_ratio;
                        }
                    }
                }
            }
            break;
        default:
            break;
    }
}

void BuiltInSynth::release_sustained_voices(uint8_t ch) noexcept {
    for (auto& v : melodic_voices_) {
        if (v.active && v.channel == ch && v.sustained && !v.gate) {
            v.sustained = false;
            if (v.stage == EnvStage::ATTACK && v.env < 0.25f) {
                v.pending_release = true;
            } else {
                v.stage = EnvStage::RELEASE;
            }
        }
    }
}

void BuiltInSynth::handle_control_change(uint8_t ch, uint8_t cc, uint8_t val) noexcept {
    switch (cc) {
        case 1U:
            channels_[ch].mod_wheel = static_cast<float>(val) / 127.0f;
            break;
        case 7U:
            channels_[ch].cc7_volume = static_cast<float>(val) / 127.0f;
            break;
        case 10U:
            channels_[ch].pan = clampf((static_cast<float>(val) - 64.0f) / 63.0f, -1.0f, 1.0f);
            break;
        case 64U: {
            const bool down = (val >= 64U);
            channels_[ch].sustain_pedal = down;
            if (!down) {
                release_sustained_voices(ch);
            }
            break;
        }
        case 71U:
            channels_[ch].resonance = clampf(static_cast<float>(val) / 127.0f, 0.0f, 1.0f);
            break;
        case 72U:
            channels_[ch].release_norm = clampf(static_cast<float>(val) / 127.0f, 0.0f, 1.0f);
            refresh_channel_voice_adsr(ch);
            break;
        case 73U:
            channels_[ch].attack_norm = clampf(static_cast<float>(val) / 127.0f, 0.0f, 1.0f);
            refresh_channel_voice_adsr(ch);
            break;
        case 74U:
            channels_[ch].cutoff_norm = clampf(static_cast<float>(val) / 127.0f, 0.05f, 1.0f);
            break;
        case 75U:
            channels_[ch].decay_norm = clampf(static_cast<float>(val) / 127.0f, 0.0f, 1.0f);
            refresh_channel_voice_adsr(ch);
            break;
        case 91U:
            channels_[ch].reverb_send = clampf(static_cast<float>(val) / 127.0f, 0.0f, 1.0f);
            break;
        case 93U:
            channels_[ch].chorus_send = clampf(static_cast<float>(val) / 127.0f, 0.0f, 1.0f);
            break;
        case 120U:
            all_sound_off(ch);
            break;
        case 121U:
            channels_[ch].mod_wheel = 0.0f;
            channels_[ch].aftertouch = 0.0f;
            channels_[ch].pitch_bend_semitones = 0.0f;
            channels_[ch].pan = 0.0f;
            channels_[ch].cc7_volume = 1.0f;
            channels_[ch].sustain_pedal = false;
            release_sustained_voices(ch);
            for (auto& v : melodic_voices_) {
                if (v.active && v.channel == ch) {
                    v.target_freq_hz = midi_note_to_hz(v.note, 0.0f);
                    v.freq_hz = v.target_freq_hz;
                    if (v.is_sampled) {
                        v.sample_inc = v.base_sample_inc;
                    }
                }
            }
            break;
        case 123U:
            all_notes_off(ch);
            break;
        default:
            break;
    }
}

void BuiltInSynth::handle_note_on(uint8_t ch, uint8_t note, uint8_t vel) noexcept {
    const ChannelState& cs_check = channels_[ch];
    if (cs_check.muted) {
        return;
    }
    if (cs_check.is_drum) {
        trigger_drum(ch, note, vel);
        return;
    }

    const SynthEngineType eng = cs_check.synth_engine;
    const uint32_t preset_idx = cs_check.preset_index < PRESET_COUNT ? cs_check.preset_index : 2U;
    const bool is_mono_glide =
        (eng == SynthEngineType::PRESET_LEGACY && preset_idx == 0U) ||
        (eng == SynthEngineType::ANALOG_VA && cs_check.engine_params[0] >= 0.90f) ||
        (eng == SynthEngineType::SYNTH_LEAD && cs_check.engine_params[2] > 0.04f);
    MelodicVoice* chosen = nullptr;
    MelodicVoice* gated_on_ch = nullptr;
    MelodicVoice* any_on_ch = nullptr;
    bool prev_ch_active = false;
    for (auto& v : melodic_voices_) {
        if (v.active && v.channel == ch) {
            if (any_on_ch == nullptr) {
                any_on_ch = &v;
            }
            if (v.gate) {
                prev_ch_active = true;
                if (gated_on_ch == nullptr) {
                    gated_on_ch = &v;
                }
            }
            if (v.note == note) {
                chosen = &v;
            }
        }
    }
    if (is_mono_glide) {
        if (gated_on_ch != nullptr) {
            chosen = gated_on_ch;
        } else if (any_on_ch != nullptr) {
            chosen = any_on_ch;
        }
    }
    if (chosen == nullptr) {
        for (auto& v : melodic_voices_) {
            if (!v.active) {
                chosen = &v;
                break;
            }
        }
    }
    if (chosen == nullptr) {
        chosen = &melodic_voices_[0];
        auto voice_key = [](const MelodicVoice& v) noexcept {
            return std::tuple<bool, float, uint64_t>{v.stage != EnvStage::RELEASE, v.env, v.age};
        };
        for (size_t i = 1U; i < melodic_voices_.size(); ++i) {
            if (voice_key(melodic_voices_[i]) < voice_key(*chosen)) {
                chosen = &melodic_voices_[i];
            }
        }
    }

    const ChannelState& cs = channels_[ch];
    const float target_hz = midi_note_to_hz(note, cs.pitch_bend_semitones);
    const bool legato_glide = is_mono_glide && prev_ch_active && (chosen == gated_on_ch);
    const bool stealing_other = chosen->active && (chosen->channel != ch || chosen->note != note);
    const float start_hz = legato_glide
                               ? ((chosen->freq_hz > 10.0f) ? chosen->freq_hz : cs.last_freq_hz)
                               : target_hz;

    chosen->active = true;
    chosen->gate = true;
    chosen->sustained = false;
    chosen->pending_release = false;
    chosen->channel = ch;
    chosen->note = note;
    chosen->velocity = vel;
    chosen->preset_index = preset_idx;
    chosen->synth_engine = eng;
    chosen->target_freq_hz = target_hz;
    chosen->freq_hz = (start_hz > 10.0f) ? start_hz : target_hz;

    // Bind SampleBank zone if using legacy preset mode (4..12) and a valid SampleBank is loaded
    chosen->is_sampled = false;
    float base_atk_s = 0.004f;
    float base_dec_s = 0.300f;
    float base_sus = 0.65f;
    float base_rel_s = 0.160f;
    if (eng == SynthEngineType::PRESET_LEGACY) {
        const PresetSpec& spec = kPresetSpecs[preset_idx];
        base_atk_s = spec.atk_s;
        base_dec_s = spec.dec_s;
        base_sus = spec.sus_lvl;
        base_rel_s = spec.rel_s;
    } else if (eng == SynthEngineType::PHYSICAL_PLUCK) {
        base_atk_s = 0.0015f;
        base_dec_s = 0.300f;
        base_sus = 0.95f;
        base_rel_s = 0.140f;
    } else if (eng == SynthEngineType::SYNTH_LEAD) {
        base_atk_s = 0.003f;
        base_dec_s = 0.250f;
        base_sus = 0.78f;
        base_rel_s = 0.140f;
    }

    const int32_t bank_slot_signed = preset_to_sample_slot(preset_idx);
    if (eng == SynthEngineType::PRESET_LEGACY && bank_slot_signed >= 0) {
        const SampleBank* bank = active_bank_.load(std::memory_order_acquire);
        if (bank != nullptr) {
            const uint32_t bank_slot = static_cast<uint32_t>(bank_slot_signed);
            const SampleZone* zone = bank->find_zone(bank_slot, note, vel);
            const SampleMeta* meta = (zone != nullptr) ? bank->sample_meta(zone->sample_index) : nullptr;
            if (zone != nullptr && meta != nullptr && meta->length > 0U) {
                chosen->is_sampled = true;
                chosen->sample_index = zone->sample_index;
                chosen->sample_len = meta->length;
                chosen->loop_mode = zone->loop_mode;
                chosen->loop_start = meta->loop_start;
                chosen->loop_end = meta->loop_end;
                chosen->sample_pos = 0.0;

                const double semi_shift =
                    (static_cast<double>(note) - static_cast<double>(zone->root_key)) +
                    static_cast<double>(zone->tune_cents) / 100.0;
                const double base_inc =
                    (static_cast<double>(meta->sample_rate) / static_cast<double>(sample_rate_)) *
                    std::exp2(semi_shift / 12.0);
                chosen->base_sample_inc = base_inc;
                chosen->sample_inc = base_inc * std::exp2(static_cast<double>(cs.pitch_bend_semitones) / 12.0);
                chosen->zone_gain = zone->gain_linear;
                chosen->zone_pan = clampf(static_cast<float>(zone->pan_tenths) * 0.002f, -1.0f, 1.0f);
                chosen->zone_fc_hz = zone->filter_fc_hz;

                base_atk_s = zone->attack_s;
                base_dec_s = zone->decay_s;
                base_sus = zone->sustain_lvl;
                base_rel_s = zone->release_s;
            }
        }
    }

    chosen->base_atk_s = base_atk_s;
    chosen->base_dec_s = base_dec_s;
    chosen->base_sus = base_sus;
    chosen->base_rel_s = base_rel_s;

    compute_voice_adsr(
        cs,
        base_atk_s,
        base_dec_s,
        base_sus,
        base_rel_s,
        chosen->atk_inc,
        chosen->dec_coeff,
        chosen->sus_lvl,
        chosen->rel_coeff,
        chosen->filt_dec);

    const float mod_dec_p = cs.engine_params[3];
    const float mod_dec_ms = 35.0f + mod_dec_p * mod_dec_p * 4465.0f;
    chosen->mod_dec_coeff =
        std::exp(-3.5f / std::max(1.0f, static_cast<float>(sample_rate_) * (mod_dec_ms * 0.001f)));

    if (!legato_glide) {
        chosen->stage = EnvStage::ATTACK;
        chosen->phase = 0.0f;
        chosen->phase2 = 0.25f;
        chosen->phase3 = 0.43f;
        chosen->phase4 = 0.67f;
        chosen->sub_phase = 0.0f;
        chosen->lfo_phase = 0.0f;
        chosen->fm_fb_prev = 0.0f;
        chosen->mod_env = 1.0f;
        chosen->filter_env = 1.0f;
        if (stealing_other || chosen->is_sampled || eng == SynthEngineType::PHYSICAL_PLUCK) {
            chosen->env = 0.0f;
            chosen->svf_low = 0.0f;
            chosen->svf_band = 0.0f;
        }
        if (eng == SynthEngineType::PHYSICAL_PLUCK && pluck_bufs_) {
            const size_t voice_idx = static_cast<size_t>(chosen - melodic_voices_.data());
            auto& buf = (*pluck_bufs_)[voice_idx];
            const float sr = static_cast<float>(sample_rate_);
            // Compensate exact 1.0-sample group delay of the symmetric FIR damping loop filter
            const float delay_s = clampf(sr / std::max(10.0f, target_hz) - 1.0f, 3.0f, static_cast<float>(kPluckBufLen - 4U));
            const uint32_t init_len = std::clamp<uint32_t>(
                static_cast<uint32_t>(std::ceil(delay_s)) + 2U,
                4U,
                kPluckBufLen - 1U);
            const float p_excite = cs.engine_params[0];
            const float p_pick = cs.engine_params[2];
            const float excite_cut = 0.14f + p_excite * 0.82f;
            float excite_lp = 0.0f;
            for (uint32_t k = 0U; k < init_len; ++k) {
                const float nz = next_noise();
                excite_lp += excite_cut * (nz - excite_lp);
                buf[k] = excite_lp;
            }
            const uint32_t pick_delay = std::clamp<uint32_t>(
                static_cast<uint32_t>(std::lround((0.08f + 0.42f * p_pick) * delay_s)),
                1U,
                init_len - 1U);
            for (uint32_t k = init_len; k-- > pick_delay;) {
                buf[k] -= buf[k - pick_delay] * 0.65f;
            }
            double dc_sum = 0.0;
            for (uint32_t k = 0U; k < init_len; ++k) {
                dc_sum += static_cast<double>(buf[k]);
            }
            const float dc_mean = static_cast<float>(dc_sum / static_cast<double>(init_len));
            double sq_sum = 0.0;
            for (uint32_t k = 0U; k < init_len; ++k) {
                buf[k] -= dc_mean;
                sq_sum += static_cast<double>(buf[k]) * static_cast<double>(buf[k]);
            }
            const float rms = static_cast<float>(std::sqrt(sq_sum / static_cast<double>(init_len)));
            const float norm_gain = clampf(0.55f / std::max(0.02f, rms), 0.5f, 4.0f);
            for (uint32_t k = 0U; k < init_len; ++k) {
                buf[k] = clampf(buf[k] * norm_gain, -1.25f, 1.25f);
            }
            for (uint32_t k = init_len; k < kPluckBufLen; ++k) {
                buf[k] = 0.0f;
            }
            chosen->pluck_delay_samples = delay_s;
            chosen->pluck_write = init_len & (kPluckBufLen - 1U);
        }
    } else {
        if (chosen->stage == EnvStage::OFF || chosen->stage == EnvStage::RELEASE) {
            chosen->stage = EnvStage::ATTACK;
        }
        chosen->filter_env = std::max(chosen->filter_env, 0.65f);
    }
    chosen->age = ++voice_age_counter_;
    channels_[ch].last_freq_hz = target_hz;
}

void BuiltInSynth::handle_note_off(uint8_t ch, uint8_t note) noexcept {
    if (channels_[ch].is_drum) {
        return;
    }
    for (auto& v : melodic_voices_) {
        if (v.active && v.gate && v.channel == ch && v.note == note) {
            v.gate = false;
            if (channels_[ch].sustain_pedal) {
                v.sustained = true;
            } else {
                v.sustained = false;
                if (v.stage == EnvStage::ATTACK && v.env < 0.25f) {
                    v.pending_release = true;
                } else {
                    v.stage = EnvStage::RELEASE;
                }
            }
        }
    }
}

void BuiltInSynth::choke_open_hihat(uint8_t ch, uint8_t exclusive_class, uint8_t trigger_note) noexcept {
    for (auto& dv : drum_voices_) {
        if (!dv.active || dv.channel != ch) continue;
        if (dv.kind == DrumKind::OPEN_HH) {
            dv.choking = true;
        } else if (dv.kind == DrumKind::SAMPLED && exclusive_class != 0U &&
                   dv.exclusive_class == exclusive_class && dv.note != trigger_note) {
            dv.choking = true;
        }
    }
}

void BuiltInSynth::trigger_drum(uint8_t ch, uint8_t note, uint8_t vel) noexcept {
    const bool do_hh_choke = (drum_polyphony_ != DrumPolyphonyMode::POLY_FULL);
    if (drum_polyphony_ == DrumPolyphonyMode::MONO_PER_PAD) {
        for (auto& dv : drum_voices_) {
            if (dv.active && dv.channel == ch && dv.note == note) {
                dv.choking = true;
            }
        }
    }

    DrumVoice* chosen = nullptr;
    for (auto& dv : drum_voices_) {
        if (!dv.active) {
            chosen = &dv;
            break;
        }
    }
    if (chosen == nullptr) {
        auto energy_of = [](const DrumVoice& v) noexcept {
            return std::max(v.env_amp, v.env_noise) * v.gain;
        };
        DrumVoice* best_choking = nullptr;
        DrumVoice* quietest = &drum_voices_[0];
        for (auto& dv : drum_voices_) {
            if (dv.choking) {
                if (best_choking == nullptr ||
                    energy_of(dv) < energy_of(*best_choking) ||
                    (energy_of(dv) == energy_of(*best_choking) && dv.age < best_choking->age)) {
                    best_choking = &dv;
                }
            }
            if (energy_of(dv) < energy_of(*quietest) ||
                (energy_of(dv) == energy_of(*quietest) && dv.age < quietest->age)) {
                quietest = &dv;
            }
        }
        chosen = (best_choking != nullptr) ? best_choking : quietest;
    }

    const ChannelState& cs = channels_[ch];
    const uint32_t kit_sel = (cs.drum_kit_index < DRUM_KIT_COUNT) ? cs.drum_kit_index : drum_kit_index_;
    const float sr = static_cast<float>(sample_rate_);
    const float inv_sr = 1.0f / sr;
    const float vgain = clampf(static_cast<float>(vel) / 127.0f, 0.05f, 1.0f);

    auto decay_coeff = [&](float ms) noexcept -> float {
        const float samples = std::max(1.0f, (ms * 0.001f) * sr);
        return std::exp(-4.60517f / samples);
    };

    // Sampled Drum Kits (Kit 4 Standard Drums -> Slot 9, Kit 5 707 Vintage -> Slot 13)
    const int32_t drum_slot = drum_kit_to_sample_slot(kit_sel);
    if (drum_slot >= 0) {
        const SampleBank* bank = active_bank_.load(std::memory_order_acquire);
        if (bank != nullptr) {
            const SampleZone* z = bank->find_zone(static_cast<uint32_t>(drum_slot), note, vel);
            const SampleMeta* meta = (z != nullptr) ? bank->sample_meta(z->sample_index) : nullptr;
            if (z != nullptr && meta != nullptr && meta->length > 0U) {
                uint8_t excl = z->exclusive_class;
                if (excl == 0U && (note == 42U || note == 44U || note == 46U)) {
                    excl = 1U;
                }
                if (do_hh_choke && (note == 42U || note == 44U || excl != 0U)) {
                    choke_open_hihat(ch, excl, note);
                }
                DrumVoice dv{};
                dv.active = true;
                dv.choking = false;
                dv.kind = DrumKind::SAMPLED;
                dv.channel = ch;
                dv.note = note;
                dv.exclusive_class = excl;
                dv.sample_index = z->sample_index;
                dv.sample_len = meta->length;
                dv.sample_pos = 0.0;
                double inc = static_cast<double>(meta->sample_rate) / static_cast<double>(sample_rate_);
                if (z->tune_cents != 0) {
                    inc *= std::exp2(static_cast<double>(z->tune_cents) / 1200.0);
                }
                dv.sample_inc = inc;
                dv.gain = vgain * z->gain_linear * 0.85f;
                dv.pan = clampf(static_cast<float>(z->pan_tenths) * 0.002f + cs.pan, -1.0f, 1.0f);
                dv.env_amp = 1.0f;
                dv.env_noise = 1.0f;
                if (cs.decay_norm < 0.45f || cs.release_norm < 0.45f) {
                    const float sh = std::min(cs.decay_norm, cs.release_norm);
                    const float ms = 40.0f + sh * 1400.0f;
                    dv.decay_amp = decay_coeff(ms);
                } else {
                    dv.decay_amp = 1.0f;
                }
                dv.age = ++voice_age_counter_;
                *chosen = dv;
                return;
            }
        }
    }

    struct KitProfile {
        float kick_base;
        float kick_sweep;
        float kick_ms;
        float kick_pitch_ms;
        float kick_click_ms;
        float kick_tone;
        float kick_fm;
        float snare_hz;
        float snare_sweep;
        float snare_amp_ms;
        float snare_noise_ms;
        float snare_tone;
        float snare_fm;
        float clap_ms;
        float tom_base;
        float tom_ms;
        float tom_fm;
        float rim_hz;
        float rim_ms;
        float cowbell_hz;
        float cowbell_ms;
        float hh_base_hz;
        float hh_cut_hz;
        float chh_ms;
        float ohh_ms;
        float ride_ms;
        float crash_ms;
    };

    static constexpr KitProfile kProfiles[5] = {
        {46.0f, 155.0f, 620.0f, 44.0f, 12.0f, 0.28f, 0.0f,
         178.0f, 320.0f, 230.0f, 290.0f, 0.56f, 0.0f,
         310.0f, 84.0f, 460.0f, 0.0f,
         860.0f, 90.0f, 545.0f, 280.0f,
         3500.0f, 5200.0f, 95.0f, 720.0f, 1100.0f, 1800.0f},
        {52.0f, 225.0f, 420.0f, 34.0f, 18.0f, 0.62f, 0.0f,
         198.0f, 390.0f, 210.0f, 340.0f, 0.68f, 0.0f,
         340.0f, 96.0f, 390.0f, 0.0f,
         980.0f, 80.0f, 590.0f, 240.0f,
         3300.0f, 4600.0f, 85.0f, 680.0f, 1050.0f, 1700.0f},
        {56.0f, 135.0f, 380.0f, 28.0f, 22.0f, 0.72f, 0.0f,
         190.0f, 285.0f, 280.0f, 390.0f, 0.74f, 0.0f,
         290.0f, 80.0f, 540.0f, 0.0f,
         790.0f, 100.0f, 520.0f, 340.0f,
         2950.0f, 3800.0f, 105.0f, 820.0f, 1350.0f, 2100.0f},
        {50.0f, 190.0f, 480.0f, 40.0f, 14.0f, 0.45f, 2.4f,
         215.0f, 430.0f, 260.0f, 310.0f, 0.60f, 3.2f,
         300.0f, 102.0f, 480.0f, 1.8f,
         1040.0f, 120.0f, 640.0f, 320.0f,
         3900.0f, 5800.0f, 95.0f, 700.0f, 1150.0f, 1750.0f},
        {60.0f, 180.0f, 260.0f, 24.0f, 16.0f, 0.58f, 0.0f,
         210.0f, 340.0f, 180.0f, 210.0f, 0.65f, 0.0f,
         230.0f, 92.0f, 360.0f, 0.0f,
         880.0f, 75.0f, 580.0f, 210.0f,
         3800.0f, 5400.0f, 82.0f, 340.0f, 780.0f, 1300.0f},
    };
    const size_t synth_kit_idx = (kit_sel < 4U) ? static_cast<size_t>(kit_sel) : ((kit_sel == 5U) ? 4U : 2U);
    const KitProfile& kp = kProfiles[synth_kit_idx];

    const float dec_scale = std::exp2((cs.decay_norm - 0.5f) * 2.4f);

    DrumVoice dv{};
    dv.active = true;
    dv.choking = false;
    dv.channel = ch;
    dv.note = note;
    dv.gain = vgain;
    dv.env_amp = 1.0f;
    dv.env_noise = 1.0f;
    dv.env_pitch = 1.0f;
    dv.tone_mix = kp.snare_tone;
    dv.hp_cut = clampf(2.0f * std::sin(kPi * kp.hh_cut_hz * inv_sr), 0.05f, 0.68f);
    dv.age = ++voice_age_counter_;

    auto configure_kick = [&](float base_hz) noexcept {
        dv.kind = DrumKind::KICK;
        dv.base_hz = base_hz;
        dv.pitch_hz = kp.kick_sweep;
        dv.decay_amp = decay_coeff(kp.kick_ms * dec_scale);
        dv.decay_pitch = decay_coeff(kp.kick_pitch_ms);
        dv.decay_noise = decay_coeff(kp.kick_click_ms);
        dv.tone_mix = kp.kick_tone;
        dv.fm_index = kp.kick_fm;
        dv.pan = cs.pan;
    };
    auto configure_snare = [&](float base_hz) noexcept {
        dv.kind = DrumKind::SNARE;
        dv.base_hz = base_hz;
        dv.pitch_hz = kp.snare_sweep;
        dv.decay_amp = decay_coeff(kp.snare_amp_ms * dec_scale);
        dv.decay_pitch = decay_coeff(32.0f);
        dv.decay_noise = decay_coeff(kp.snare_noise_ms * dec_scale);
        dv.tone_mix = kp.snare_tone;
        dv.fm_index = kp.snare_fm;
        dv.pan = clampf(0.05f + cs.pan, -1.0f, 1.0f);
    };
    auto configure_closed_hh = [&](float base_hz) noexcept {
        if (do_hh_choke) {
            choke_open_hihat(ch, 1U, note);
        }
        dv.kind = DrumKind::CLOSED_HH;
        dv.base_hz = base_hz;
        dv.decay_amp = decay_coeff(kp.chh_ms * dec_scale);
        dv.decay_noise = dv.decay_amp;
        dv.pan = clampf(-0.25f + cs.pan, -1.0f, 1.0f);
    };
    auto configure_open_hh = [&]() noexcept {
        dv.kind = DrumKind::OPEN_HH;
        dv.base_hz = kp.hh_base_hz;
        dv.decay_amp = decay_coeff(kp.ohh_ms * dec_scale);
        dv.decay_noise = dv.decay_amp;
        dv.pan = clampf(-0.25f + cs.pan, -1.0f, 1.0f);
    };
    auto configure_cymbal = [&](bool is_ride, float hz_mul) noexcept {
        dv.kind = DrumKind::CYMBAL;
        dv.base_hz = kp.hh_base_hz * hz_mul;
        dv.decay_amp = decay_coeff((is_ride ? kp.ride_ms : kp.crash_ms) * dec_scale);
        dv.decay_noise = dv.decay_amp;
        dv.pan = clampf(0.28f + cs.pan, -1.0f, 1.0f);
    };
    auto configure_tom = [&](float base_hz, float pitch_mul, float pitch_ms, float noise_ms, float pan) noexcept {
        dv.kind = DrumKind::TOM;
        dv.base_hz = base_hz;
        dv.pitch_hz = base_hz * pitch_mul;
        dv.decay_amp = decay_coeff(kp.tom_ms * dec_scale);
        dv.decay_pitch = decay_coeff(pitch_ms);
        dv.decay_noise = decay_coeff(noise_ms);
        dv.fm_index = kp.tom_fm;
        dv.pan = clampf(pan + cs.pan, -1.0f, 1.0f);
    };

    switch (note) {
        case 35:
        case 36:
            configure_kick((note == 35) ? (kp.kick_base * 0.90f) : kp.kick_base);
            break;
        case 37:
        case 56:
            dv.kind = (note == 56) ? DrumKind::COWBELL : DrumKind::RIM;
            dv.base_hz = (note == 56) ? kp.cowbell_hz : kp.rim_hz;
            dv.pitch_hz = (note == 56) ? (kp.cowbell_hz * 1.486f) : (kp.rim_hz * 1.72f);
            dv.decay_amp = decay_coeff((note == 56 ? kp.cowbell_ms : kp.rim_ms) * dec_scale);
            dv.decay_noise = decay_coeff(note == 56 ? 38.0f : 32.0f);
            dv.pan = clampf(-0.15f + cs.pan, -1.0f, 1.0f);
            break;
        case 38:
        case 40:
            configure_snare((note == 38) ? kp.snare_hz : (kp.snare_hz * 1.135f));
            break;
        case 39:
            dv.kind = DrumKind::CLAP;
            dv.base_hz = 1100.0f;
            dv.decay_amp = decay_coeff(kp.clap_ms * dec_scale);
            dv.decay_noise = dv.decay_amp;
            dv.pan = clampf(0.12f + cs.pan, -1.0f, 1.0f);
            break;
        case 41:
        case 43:
        case 45:
        case 47:
        case 48:
        case 50:
            configure_tom(
                kp.tom_base + static_cast<float>(note - 41) * 14.0f,
                1.95f,
                58.0f,
                24.0f,
                clampf(static_cast<float>(note - 45) * 0.09f, -0.45f, 0.45f));
            break;
        case 42:
        case 44:
            configure_closed_hh((note == 42) ? kp.hh_base_hz : (kp.hh_base_hz * 0.85f));
            break;
        case 46:
            configure_open_hh();
            break;
        case 49:
        case 51:
        case 53:
        case 55:
        case 57:
        case 59: {
            const bool is_ride = (note == 51 || note == 53 || note == 59);
            configure_cymbal(is_ride, is_ride ? 1.32f : 0.90f);
            break;
        }
        default: {
            const uint8_t slot = (note >= 60U)
                                     ? static_cast<uint8_t>((note - 60U) & 0x0FU)
                                     : static_cast<uint8_t>(note & 0x0FU);
            if (slot == 0U || slot == 1U) {
                configure_kick(kp.kick_base);
            } else if (slot == 2U || slot == 4U) {
                configure_snare(kp.snare_hz);
            } else if (slot == 6U || slot == 8U) {
                configure_closed_hh(kp.hh_base_hz);
            } else if (slot == 10U) {
                configure_open_hh();
            } else if (slot == 13U || slot == 15U) {
                configure_cymbal(slot == 15U, 1.1f);
            } else {
                configure_tom(
                    kp.tom_base + static_cast<float>(slot) * 12.0f,
                    1.85f,
                    52.0f,
                    22.0f,
                    clampf((static_cast<float>(slot) - 7.0f) * 0.06f, -0.45f, 0.45f));
            }
            break;
        }
    }
    *chosen = dv;
}

void BuiltInSynth::trigger_metronome(bool accent) noexcept {
    metro_.active = true;
    metro_.phase = 0.0f;
    metro_.freq_hz = accent ? 1560.0f : 1040.0f;
    metro_.env = 1.0f;
    metro_.gain = accent ? 0.50f : 0.34f;
}

void BuiltInSynth::all_notes_off(int channel) noexcept {
    if (channel >= 16) {
        return;
    }
    const uint8_t ch = static_cast<uint8_t>(channel);
    if (channel < 0) {
        for (auto& cs : channels_) {
            cs.sustain_pedal = false;
        }
    } else {
        channels_[ch].sustain_pedal = false;
    }
    for (auto& v : melodic_voices_) {
        if (v.active && (channel < 0 || v.channel == ch)) {
            v.gate = false;
            v.sustained = false;
            v.pending_release = false;
            v.stage = EnvStage::RELEASE;
        }
    }
}

void BuiltInSynth::all_sound_off(int channel) noexcept {
    if (channel >= 16) {
        return;
    }
    const uint8_t ch = static_cast<uint8_t>(channel);
    if (channel < 0) {
        for (auto& cs : channels_) {
            cs.sustain_pedal = false;
        }
    } else {
        channels_[ch].sustain_pedal = false;
    }
    for (auto& v : melodic_voices_) {
        if (channel < 0 || v.channel == ch) {
            v.active = false;
            v.gate = false;
            v.sustained = false;
            v.stage = EnvStage::OFF;
            v.env = 0.0f;
        }
    }
    for (auto& dv : drum_voices_) {
        if (channel < 0 || dv.channel == ch) {
            dv.active = false;
            dv.env_amp = 0.0f;
        }
    }
    if (channel < 0) {
        metro_.active = false;
        metro_.env = 0.0f;
        clear_fx_buffers();
        peak_l_ = 0.0f;
        peak_r_ = 0.0f;
    }
}

size_t BuiltInSynth::active_voice_count() const noexcept {
    size_t cnt = metro_.active ? 1U : 0U;
    for (const auto& v : melodic_voices_) {
        if (v.active) ++cnt;
    }
    for (const auto& dv : drum_voices_) {
        if (dv.active) ++cnt;
    }
    return cnt;
}

uint16_t BuiltInSynth::active_channel_mask() const noexcept {
    uint16_t mask = 0U;
    for (const auto& v : melodic_voices_) {
        if (v.active && v.channel < 16U) {
            mask |= static_cast<uint16_t>(1U << v.channel);
        }
    }
    for (const auto& dv : drum_voices_) {
        if (dv.active && dv.channel < 16U) {
            mask |= static_cast<uint16_t>(1U << dv.channel);
        }
    }
    return mask;
}

void BuiltInSynth::render_stereo(float* interleaved_lr, uint32_t num_frames) noexcept {
    if (interleaved_lr == nullptr || num_frames == 0U) {
        return;
    }

    const SampleBank* bank = active_bank_.load(std::memory_order_acquire);
    const int16_t* bank_pcm = (bank != nullptr) ? bank->pcm_data() : nullptr;

    constexpr uint32_t kChunkFrames = 256U;
    constexpr float kInvTwoPi = 1.0f / kTwoPi;
    const float sr = static_cast<float>(sample_rate_);
    const float inv_sr = 1.0f / sr;
    const float max_cutoff = sr * 0.22f;
    const float choke_coeff = choke_coeff_;
    const float glide_coeff = glide_coeff_;
    const float metro_decay = metro_decay_;
    const float clap_f = clap_f_;
    const float hh_f = hh_f_;
    const float mv = master_volume_;
    const float rev_mix = reverb_mix_;
    const float cho_mix = chorus_mix_;
    const bool rev_enabled = (rev_mix > 1.0e-4f);
    const bool cho_enabled = (cho_mix > 1.0e-4f);
    float max_l = 0.0f;
    float max_r = 0.0f;

    alignas(16) float mix_l[kChunkFrames];
    alignas(16) float mix_r[kChunkFrames];
    alignas(16) float fx_rev_l[kChunkFrames];
    alignas(16) float fx_rev_r[kChunkFrames];
    alignas(16) float fx_cho_l[kChunkFrames];
    alignas(16) float fx_cho_r[kChunkFrames];

    uint32_t offset = 0U;
    while (offset < num_frames) {
        const uint32_t chunk = std::min<uint32_t>(kChunkFrames, num_frames - offset);
        for (uint32_t i = 0U; i < chunk; ++i) {
            mix_l[i] = 0.0f;
            mix_r[i] = 0.0f;
        }
        if (rev_enabled) {
            for (uint32_t i = 0U; i < chunk; ++i) {
                fx_rev_l[i] = 0.0f;
                fx_rev_r[i] = 0.0f;
            }
        }
        if (cho_enabled) {
            for (uint32_t i = 0U; i < chunk; ++i) {
                fx_cho_l[i] = 0.0f;
                fx_cho_r[i] = 0.0f;
            }
        }

        bool any_rev_fed = false;
        bool any_cho_fed = false;

        // 1. Melodic voices (voice-outer, sample-inner)
        for (auto& v : melodic_voices_) {
            if (!v.active) continue;

            const auto& cs = channels_[v.channel];
            if (cs.muted) {
                if (!v.gate) {
                    v.active = false;
                    v.stage = EnvStage::OFF;
                    v.env = 0.0f;
                }
                continue;
            }

            const uint32_t p_idx = v.preset_index < PRESET_COUNT ? v.preset_index : 3U;
            const auto& spec = kPresetSpecs[p_idx];
            const float atk_inc = v.atk_inc;
            const float dec_coeff = v.dec_coeff;
            const float sus_lvl = v.sus_lvl;
            const float rel_coeff = v.rel_coeff;
            const float filt_dec = v.filt_dec;

            const float vel_gain = clampf(static_cast<float>(v.velocity) / 127.0f, 0.05f, 1.0f);
            const float ch_vol = cs.ui_volume * cs.cc7_volume;
            const float ch_gain = vel_gain * ch_vol * (0.42f * 1.4f);
            const float eff_pan = clampf(cs.pan + (v.is_sampled ? v.zone_pan : 0.0f), -1.0f, 1.0f);
            const float gain_l = ch_gain * 0.5f * (1.0f - eff_pan);
            const float gain_r = ch_gain * 0.5f * (1.0f + eff_pan);
            const float rev_send = (rev_enabled && cs.reverb_send > 1.0e-4f) ? cs.reverb_send : 0.0f;
            const float cho_send = (cho_enabled && cs.chorus_send > 1.0e-4f) ? cs.chorus_send : 0.0f;

            const float bright = cs.cutoff_norm + 0.45f * cs.aftertouch + 0.35f * cs.mod_wheel;
            const float base_c_scaled = spec.base_cutoff * (0.4f + bright * 1.4f);
            const float env_c_scaled = spec.env_cutoff * bright;
            const float damp = clampf(1.0f - cs.resonance * 0.72f, 0.28f, 1.1f);
            const float detune = (p_idx == 3U) ? 1.0085f : 1.0055f;

            // Sampled instrument branch
            if (v.is_sampled && bank_pcm != nullptr) {
                const SampleMeta* meta = bank->sample_meta(v.sample_index);
                if (meta == nullptr || meta->length == 0U) {
                    v.active = false;
                    v.stage = EnvStage::OFF;
                    continue;
                }
                const int16_t* pcm = bank_pcm + meta->pcm_offset;
                const uint32_t s_len = meta->length;
                const uint32_t l_start = meta->loop_start;
                const uint32_t l_end = meta->loop_end;
                const bool looped = (v.loop_mode != 0U) && (l_end > l_start) && (l_end <= s_len);
                const double l_span = looped ? static_cast<double>(l_end - l_start) : 1.0;
                const double s_inc = v.sample_inc;
                const float z_gain = v.zone_gain;

                const bool filter_bypass =
                    (cs.cutoff_norm >= 0.88f && cs.resonance <= 0.22f &&
                     cs.mod_wheel <= 0.05f && cs.aftertouch <= 0.05f);
                const float sample_max_cut = std::min(15500.0f, sr * 0.33f);
                const float sample_cut_hz = clampf(
                    120.0f * std::exp2(clampf(cs.cutoff_norm + 0.35f * cs.aftertouch + 0.25f * cs.mod_wheel -
                                                  (1.0f - vel_gain) * 0.14f,
                                              0.02f, 1.15f) *
                                       7.6f),
                    90.0f,
                    sample_max_cut);
                const float sample_f_svf =
                    clampf(2.0f * fast_sin_turns(0.25f * sample_cut_hz * inv_sr), 0.002f, 0.92f);
                const uint32_t l_len = looped ? (l_end - l_start) : 1U;

                for (uint32_t i = 0U; i < chunk; ++i) {
                    switch (v.stage) {
                        case EnvStage::ATTACK:
                            v.env += atk_inc;
                            if (v.pending_release && v.env >= 0.40f) {
                                v.pending_release = false;
                                v.stage = EnvStage::RELEASE;
                            } else if (v.env >= 1.0f) {
                                v.env = 1.0f;
                                v.stage = v.pending_release ? EnvStage::RELEASE : EnvStage::DECAY;
                                v.pending_release = false;
                            }
                            break;
                        case EnvStage::DECAY:
                            v.env = sus_lvl + (v.env - sus_lvl) * dec_coeff;
                            if (v.env <= sus_lvl + 0.002f) {
                                v.env = sus_lvl;
                                v.stage = (sus_lvl < 0.001f) ? EnvStage::RELEASE : EnvStage::SUSTAIN;
                            }
                            break;
                        case EnvStage::SUSTAIN:
                            v.env = sus_lvl;
                            break;
                        case EnvStage::RELEASE:
                            v.env *= rel_coeff;
                            if (v.env < 1.0e-4f) {
                                v.active = false;
                                v.stage = EnvStage::OFF;
                                v.env = 0.0f;
                            }
                            break;
                        default:
                            v.active = false;
                            break;
                    }
                    if (!v.active) break;

                    if (looped) {
                        if (v.sample_pos >= static_cast<double>(l_end)) {
                            v.sample_pos = static_cast<double>(l_start) +
                                           std::fmod(v.sample_pos - static_cast<double>(l_start), l_span);
                        }
                    } else if (v.sample_pos >= static_cast<double>(s_len - 1U)) {
                        v.active = false;
                        v.stage = EnvStage::OFF;
                        v.env = 0.0f;
                        break;
                    }

                    const uint32_t idx0 = std::min<uint32_t>(static_cast<uint32_t>(v.sample_pos), s_len - 1U);
                    uint32_t idx_m1;
                    uint32_t idx1;
                    uint32_t idx2;
                    if (looped) {
                        idx_m1 = (idx0 == l_start && l_start == 0U)
                                     ? (l_end - 1U)
                                     : ((idx0 > 0U) ? (idx0 - 1U) : 0U);
                        idx1 = (idx0 + 1U >= l_end) ? (l_start + ((idx0 + 1U - l_start) % l_len)) : (idx0 + 1U);
                        idx2 = (idx0 + 2U >= l_end) ? (l_start + ((idx0 + 2U - l_start) % l_len)) : (idx0 + 2U);
                    } else {
                        idx_m1 = (idx0 > 0U) ? (idx0 - 1U) : 0U;
                        idx1 = std::min<uint32_t>(idx0 + 1U, s_len - 1U);
                        idx2 = std::min<uint32_t>(idx0 + 2U, s_len - 1U);
                    }
                    const float frac = static_cast<float>(v.sample_pos - static_cast<double>(idx0));
                    constexpr float kInv32768 = 1.0f / 32768.0f;
                    const float sm1 = static_cast<float>(pcm[idx_m1]) * kInv32768;
                    const float s0 = static_cast<float>(pcm[idx0]) * kInv32768;
                    const float s1 = static_cast<float>(pcm[idx1]) * kInv32768;
                    const float s2 = static_cast<float>(pcm[idx2]) * kInv32768;
                    float sig = catmull_rom(sm1, s0, s1, s2, frac) * z_gain;
                    v.sample_pos += s_inc;

                    if (!filter_bypass) {
                        float hp = sig - v.svf_low - damp * v.svf_band;
                        v.svf_band = sanitize_denormal(v.svf_band + sample_f_svf * hp);
                        v.svf_low = sanitize_denormal(v.svf_low + sample_f_svf * v.svf_band);
                        hp = sig - v.svf_low - damp * v.svf_band;
                        v.svf_band = sanitize_denormal(v.svf_band + sample_f_svf * hp);
                        v.svf_low = sanitize_denormal(v.svf_low + sample_f_svf * v.svf_band);
                        sig = v.svf_low;
                    } else {
                        v.svf_low = sig;
                        v.svf_band = 0.0f;
                    }

                    const float out = sig * v.env;
                    const float ol = out * gain_l;
                    const float or_ = out * gain_r;
                    mix_l[i] += ol;
                    mix_r[i] += or_;
                    if (rev_send > 0.0f) {
                        fx_rev_l[i] += ol * rev_send;
                        fx_rev_r[i] += or_ * rev_send;
                        any_rev_fed = true;
                    }
                    if (cho_send > 0.0f) {
                        fx_cho_l[i] += ol * cho_send;
                        fx_cho_r[i] += or_ * cho_send;
                        any_cho_fed = true;
                    }
                }
                continue;
            }

            // Configurable Synth Engines (ANALOG_VA, FM_DX, SUPERSAW, ADDITIVE, PHYSICAL_PLUCK)
            if (v.synth_engine != SynthEngineType::PRESET_LEGACY) {
                const float p0 = cs.engine_params[0];
                const float p1 = cs.engine_params[1];
                const float p2 = cs.engine_params[2];
                const float p3 = cs.engine_params[3];
                const float eng_cutoff_hz = clampf(
                    70.0f * std::exp2(clampf(bright - (1.0f - vel_gain) * 0.14f, 0.02f, 1.25f) * 7.2f),
                    70.0f,
                    max_cutoff);
                const float eng_damp = clampf(1.0f - cs.resonance * 0.78f, 0.22f, 1.1f);
                float f_svf = clampf(2.0f * fast_sin_turns(0.5f * eng_cutoff_hz * inv_sr), 0.004f, 0.68f);

                if (v.synth_engine == SynthEngineType::ANALOG_VA) {
                    const float detune_r = 1.0f + p1 * 0.018f;
                    const float sub_lvl = p2 * 0.65f;
                    const float filt_env_amt = p3 * 7200.0f * vel_gain;
                    const float va_base_cut = clampf(
                        70.0f * std::exp2(clampf(bright * 0.92f, 0.02f, 1.20f) * 6.9f),
                        70.0f,
                        max_cutoff);
                    for (uint32_t i = 0U; i < chunk; ++i) {
                        v.freq_hz += (v.target_freq_hz - v.freq_hz) * glide_coeff;
                        switch (v.stage) {
                            case EnvStage::ATTACK:
                                v.env += atk_inc;
                                if (v.pending_release && v.env >= 0.40f) {
                                    v.pending_release = false;
                                    v.stage = EnvStage::RELEASE;
                                } else if (v.env >= 1.0f) {
                                    v.env = 1.0f;
                                    v.stage = v.pending_release ? EnvStage::RELEASE : EnvStage::DECAY;
                                    v.pending_release = false;
                                }
                                break;
                            case EnvStage::DECAY:
                                v.env = sus_lvl + (v.env - sus_lvl) * dec_coeff;
                                if (v.env <= sus_lvl + 0.002f) {
                                    v.env = sus_lvl;
                                    v.stage = EnvStage::SUSTAIN;
                                }
                                break;
                            case EnvStage::SUSTAIN:
                                v.env = sus_lvl;
                                break;
                            case EnvStage::RELEASE:
                                v.env *= rel_coeff;
                                if (v.env < 1.0e-4f) {
                                    v.active = false;
                                    v.stage = EnvStage::OFF;
                                    v.env = 0.0f;
                                }
                                break;
                            default:
                                v.active = false;
                                break;
                        }
                        if (!v.active) break;

                        v.filter_env *= filt_dec;
                        const float dt = clampf(v.freq_hz * inv_sr, 1.0e-5f, 0.45f);
                        const float dt2 = clampf(dt * detune_r, 1.0e-5f, 0.45f);
                        v.phase += dt;
                        if (v.phase >= 1.0f) v.phase -= 1.0f;
                        v.phase2 += dt2;
                        if (v.phase2 >= 1.0f) v.phase2 -= 1.0f;
                        v.sub_phase += dt * 0.5f;
                        if (v.sub_phase >= 1.0f) v.sub_phase -= 1.0f;

                        const float saw1 = 2.0f * v.phase - 1.0f - poly_blep(v.phase, dt);
                        float osc2;
                        if (p0 < 0.25f || p0 >= 0.90f) {
                            osc2 = 2.0f * v.phase2 - 1.0f - poly_blep(v.phase2, dt2);
                        } else if (p0 < 0.50f) {
                            float ph_h = v.phase2 + 0.5f;
                            if (ph_h >= 1.0f) ph_h -= 1.0f;
                            osc2 = (2.0f * v.phase2 - 1.0f - poly_blep(v.phase2, dt2)) -
                                   (2.0f * ph_h - 1.0f - poly_blep(ph_h, dt2));
                        } else if (p0 < 0.75f) {
                            v.lfo_phase += 1.6f * inv_sr;
                            if (v.lfo_phase >= 1.0f) v.lfo_phase -= 1.0f;
                            const float pw = 0.50f + 0.24f * fast_sin_turns(v.lfo_phase);
                            float ph_w = v.phase2 + pw;
                            if (ph_w >= 1.0f) ph_w -= 1.0f;
                            osc2 = 0.75f * ((2.0f * v.phase2 - 1.0f - poly_blep(v.phase2, dt2)) -
                                            (2.0f * ph_w - 1.0f - poly_blep(ph_w, dt2)));
                        } else {
                            osc2 = 4.0f * std::fabs(v.phase2 - 0.5f) - 1.0f;
                        }
                        const float sub = fast_sin_turns(v.sub_phase) * sub_lvl;
                        const float osc = 0.45f * saw1 + 0.45f * osc2 + sub;

                        if ((i & 7U) == 0U) {
                            const float cut_hz = clampf(va_base_cut + filt_env_amt * v.filter_env, 70.0f, max_cutoff);
                            f_svf = clampf(2.0f * fast_sin_turns(0.5f * cut_hz * inv_sr), 0.004f, 0.68f);
                        }
                        const float hp = osc - v.svf_low - eng_damp * v.svf_band;
                        v.svf_band = sanitize_denormal(v.svf_band + f_svf * hp);
                        v.svf_low = sanitize_denormal(v.svf_low + f_svf * v.svf_band);
                        const float out = fast_tanh(v.svf_low * 1.12f) * v.env;
                        const float ol = out * gain_l;
                        const float or_ = out * gain_r;
                        mix_l[i] += ol;
                        mix_r[i] += or_;
                        if (rev_send > 0.0f) { fx_rev_l[i] += ol * rev_send; fx_rev_r[i] += or_ * rev_send; any_rev_fed = true; }
                        if (cho_send > 0.0f) { fx_cho_l[i] += ol * cho_send; fx_cho_r[i] += or_ * cho_send; any_cho_fed = true; }
                    }
                    continue;
                }

                if (v.synth_engine == SynthEngineType::FM_DX) {
                    static constexpr float kFmRatios[9] = {0.5f, 1.0f, 1.5f, 2.0f, 3.0f, 3.5f, 4.0f, 5.0f, 7.0f};
                    const size_t r_idx = static_cast<size_t>(std::clamp<int>(static_cast<int>(std::lround(p0 * 8.0f)), 0, 8));
                    const float ratio1 = kFmRatios[r_idx];
                    const float ratio2 = (ratio1 >= 2.0f) ? (ratio1 + 1.005f) : (ratio1 * 2.004f);
                    const float idx_base = 0.15f + p1 * 4.8f + cs.mod_wheel * 1.4f + cs.aftertouch * 1.0f;
                    const float fb_amt = p2 * 1.35f;
                    const float mod_floor = 0.10f + p3 * 0.55f;
                    const float mod_dec = v.mod_dec_coeff;
                    const bool filter_bypass = (cs.cutoff_norm >= 0.88f && cs.resonance <= 0.25f);
                    for (uint32_t i = 0U; i < chunk; ++i) {
                        v.freq_hz += (v.target_freq_hz - v.freq_hz) * glide_coeff;
                        switch (v.stage) {
                            case EnvStage::ATTACK:
                                v.env += atk_inc;
                                if (v.pending_release && v.env >= 0.40f) {
                                    v.pending_release = false;
                                    v.stage = EnvStage::RELEASE;
                                } else if (v.env >= 1.0f) {
                                    v.env = 1.0f;
                                    v.stage = v.pending_release ? EnvStage::RELEASE : EnvStage::DECAY;
                                    v.pending_release = false;
                                }
                                break;
                            case EnvStage::DECAY:
                                v.env = sus_lvl + (v.env - sus_lvl) * dec_coeff;
                                if (v.env <= sus_lvl + 0.002f) {
                                    v.env = sus_lvl;
                                    v.stage = EnvStage::SUSTAIN;
                                }
                                break;
                            case EnvStage::SUSTAIN:
                                v.env = sus_lvl;
                                break;
                            case EnvStage::RELEASE:
                                v.env *= rel_coeff;
                                if (v.env < 1.0e-4f) {
                                    v.active = false;
                                    v.stage = EnvStage::OFF;
                                    v.env = 0.0f;
                                }
                                break;
                            default:
                                v.active = false;
                                break;
                        }
                        if (!v.active) break;

                        v.mod_env = mod_floor + (v.mod_env - mod_floor) * mod_dec;
                        const float dt = clampf(v.freq_hz * inv_sr, 1.0e-5f, 0.45f);
                        v.phase += dt; if (v.phase >= 1.0f) v.phase -= 1.0f;
                        v.phase2 += clampf(dt * ratio1, 1.0e-5f, 0.45f); if (v.phase2 >= 1.0f) v.phase2 -= 1.0f;
                        v.phase3 += clampf(dt * ratio2, 1.0e-5f, 0.45f); if (v.phase3 >= 1.0f) v.phase3 -= 1.0f;
                        v.phase4 += clampf(dt * 1.003f, 1.0e-5f, 0.45f); if (v.phase4 >= 1.0f) v.phase4 -= 1.0f;

                        const float mod_a = fast_sin_turns(v.phase2 + v.fm_fb_prev * fb_amt * kInvTwoPi);
                        v.fm_fb_prev = 0.5f * (v.fm_fb_prev + mod_a);
                        const float idx1 = idx_base * (0.4f + 0.7f * vel_gain) * v.mod_env;
                        const float idx2 = idx1 * 0.55f;
                        const float op_a = fast_sin_turns(v.phase + mod_a * idx1 * kInvTwoPi);
                        const float op_b = fast_sin_turns(v.phase4 + fast_sin_turns(v.phase3) * idx2 * kInvTwoPi);
                        float sig = 0.64f * op_a + 0.36f * op_b;
                        if (!filter_bypass) {
                            const float hp = sig - v.svf_low - eng_damp * v.svf_band;
                            v.svf_band = sanitize_denormal(v.svf_band + f_svf * hp);
                            v.svf_low = sanitize_denormal(v.svf_low + f_svf * v.svf_band);
                            sig = v.svf_low;
                        }
                        const float out = sig * v.env;
                        const float ol = out * gain_l;
                        const float or_ = out * gain_r;
                        mix_l[i] += ol;
                        mix_r[i] += or_;
                        if (rev_send > 0.0f) { fx_rev_l[i] += ol * rev_send; fx_rev_r[i] += or_ * rev_send; any_rev_fed = true; }
                        if (cho_send > 0.0f) { fx_cho_l[i] += ol * cho_send; fx_cho_r[i] += or_ * cho_send; any_cho_fed = true; }
                    }
                    continue;
                }

                if (v.synth_engine == SynthEngineType::SUPERSAW) {
                    const float spread = 0.0015f + p0 * p0 * 0.032f;
                    const float c_w = 0.65f - 0.37f * p1;
                    const float s_w = 0.06f + 0.17f * p1;
                    const float sub_w = (p2 < 0.45f) ? ((0.45f - p2) / 0.45f * 0.45f) : 0.0f;
                    const float shim_w = (p2 > 0.55f) ? ((p2 - 0.55f) / 0.45f * 0.35f) : 0.0f;
                    const float drive_gain = 1.0f + p3 * 2.6f;
                    const float drive_norm = 1.0f / (1.0f + p3 * 0.42f);
                    for (uint32_t i = 0U; i < chunk; ++i) {
                        v.freq_hz += (v.target_freq_hz - v.freq_hz) * glide_coeff;
                        switch (v.stage) {
                            case EnvStage::ATTACK:
                                v.env += atk_inc;
                                if (v.pending_release && v.env >= 0.40f) {
                                    v.pending_release = false;
                                    v.stage = EnvStage::RELEASE;
                                } else if (v.env >= 1.0f) {
                                    v.env = 1.0f;
                                    v.stage = v.pending_release ? EnvStage::RELEASE : EnvStage::DECAY;
                                    v.pending_release = false;
                                }
                                break;
                            case EnvStage::DECAY:
                                v.env = sus_lvl + (v.env - sus_lvl) * dec_coeff;
                                if (v.env <= sus_lvl + 0.002f) {
                                    v.env = sus_lvl;
                                    v.stage = EnvStage::SUSTAIN;
                                }
                                break;
                            case EnvStage::SUSTAIN:
                                v.env = sus_lvl;
                                break;
                            case EnvStage::RELEASE:
                                v.env *= rel_coeff;
                                if (v.env < 1.0e-4f) {
                                    v.active = false;
                                    v.stage = EnvStage::OFF;
                                    v.env = 0.0f;
                                }
                                break;
                            default:
                                v.active = false;
                                break;
                        }
                        if (!v.active) break;

                        v.filter_env *= filt_dec;
                        const float dt = clampf(v.freq_hz * inv_sr, 1.0e-5f, 0.45f);
                        const float dt2 = clampf(dt * (1.0f - spread), 1.0e-5f, 0.45f);
                        const float dt3 = clampf(dt * (1.0f - 0.5f * spread), 1.0e-5f, 0.45f);
                        const float dt4 = clampf(dt * (1.0f + 0.5f * spread), 1.0e-5f, 0.45f);
                        const float dt5 = clampf(dt * (1.0f + spread), 1.0e-5f, 0.45f);
                        v.phase += dt; if (v.phase >= 1.0f) v.phase -= 1.0f;
                        v.phase2 += dt2; if (v.phase2 >= 1.0f) v.phase2 -= 1.0f;
                        v.phase3 += dt3; if (v.phase3 >= 1.0f) v.phase3 -= 1.0f;
                        v.phase4 += dt4; if (v.phase4 >= 1.0f) v.phase4 -= 1.0f;
                        v.sub_phase += dt5; if (v.sub_phase >= 1.0f) v.sub_phase -= 1.0f;

                        const float s1 = 2.0f * v.phase - 1.0f - poly_blep(v.phase, dt);
                        const float s2 = 2.0f * v.phase2 - 1.0f - poly_blep(v.phase2, dt2);
                        const float s3 = 2.0f * v.phase3 - 1.0f - poly_blep(v.phase3, dt3);
                        const float s4 = 2.0f * v.phase4 - 1.0f - poly_blep(v.phase4, dt4);
                        const float s5 = 2.0f * v.sub_phase - 1.0f - poly_blep(v.sub_phase, dt5);
                        float osc = c_w * s1 + s_w * (s2 + s3 + s4 + s5);
                        if (sub_w > 0.0f) {
                            v.lfo_phase += dt * 0.5f;
                            if (v.lfo_phase >= 1.0f) v.lfo_phase -= 1.0f;
                            osc += fast_sin_turns(v.lfo_phase) * sub_w;
                        } else if (shim_w > 0.0f) {
                            const float dt_hi = clampf(dt * 2.0f, 1.0e-5f, 0.45f);
                            v.lfo_phase += dt_hi;
                            if (v.lfo_phase >= 1.0f) v.lfo_phase -= 1.0f;
                            osc += (2.0f * v.lfo_phase - 1.0f - poly_blep(v.lfo_phase, dt_hi)) * shim_w;
                        }
                        if (p3 > 0.01f) {
                            osc = fast_tanh(osc * drive_gain) * drive_norm;
                        }
                        if ((i & 7U) == 0U) {
                            const float cut_hz = clampf(eng_cutoff_hz * 0.72f + 2800.0f * v.filter_env, 80.0f, max_cutoff);
                            f_svf = clampf(2.0f * fast_sin_turns(0.5f * cut_hz * inv_sr), 0.004f, 0.68f);
                        }
                        const float hp = osc - v.svf_low - eng_damp * v.svf_band;
                        v.svf_band = sanitize_denormal(v.svf_band + f_svf * hp);
                        v.svf_low = sanitize_denormal(v.svf_low + f_svf * v.svf_band);
                        const float out = v.svf_low * v.env;
                        const float ol = out * gain_l;
                        const float or_ = out * gain_r;
                        mix_l[i] += ol;
                        mix_r[i] += or_;
                        if (rev_send > 0.0f) { fx_rev_l[i] += ol * rev_send; fx_rev_r[i] += or_ * rev_send; any_rev_fed = true; }
                        if (cho_send > 0.0f) { fx_cho_l[i] += ol * cho_send; fx_cho_r[i] += or_ * cho_send; any_cho_fed = true; }
                    }
                    continue;
                }

                if (v.synth_engine == SynthEngineType::ADDITIVE) {
                    static constexpr float kDrawbars[6][6] = {
                        {0.85f, 0.90f, 0.70f, 0.15f, 0.05f, 0.00f}, // 0: Jazz
                        {0.90f, 0.85f, 0.75f, 0.70f, 0.50f, 0.45f}, // 1: Gospel
                        {0.90f, 0.90f, 0.85f, 0.85f, 0.75f, 0.75f}, // 2: Full B3
                        {0.80f, 0.15f, 0.80f, 0.10f, 0.60f, 0.25f}, // 3: Reed
                        {0.10f, 0.95f, 0.15f, 0.55f, 0.05f, 0.00f}, // 4: Flute
                        {0.00f, 0.40f, 0.55f, 0.85f, 0.80f, 0.75f}, // 5: Glass
                    };
                    const float d_pos = clampf(p0 * 5.0f, 0.0f, 5.0f);
                    const size_t d0 = std::min<size_t>(4U, static_cast<size_t>(d_pos));
                    const float df = d_pos - static_cast<float>(d0);
                    const float low_tilt = 1.25f - 0.55f * p1;
                    const float high_tilt = 0.35f + 1.15f * p1;
                    const float w0 = (kDrawbars[d0][0] + df * (kDrawbars[d0 + 1][0] - kDrawbars[d0][0])) * low_tilt * 0.28f;
                    const float w1 = (kDrawbars[d0][1] + df * (kDrawbars[d0 + 1][1] - kDrawbars[d0][1])) * 0.30f;
                    const float w2 = (kDrawbars[d0][2] + df * (kDrawbars[d0 + 1][2] - kDrawbars[d0][2])) * 0.22f;
                    const float w3 = (kDrawbars[d0][3] + df * (kDrawbars[d0 + 1][3] - kDrawbars[d0][3])) * (0.7f * low_tilt + 0.3f * high_tilt) * 0.20f;
                    const float w4 = (kDrawbars[d0][4] + df * (kDrawbars[d0 + 1][4] - kDrawbars[d0][4])) * high_tilt * 0.17f;
                    const float w5 = (kDrawbars[d0][5] + df * (kDrawbars[d0 + 1][5] - kDrawbars[d0][5])) * high_tilt * 0.14f;
                    const float click_lvl = p2 * 0.28f;
                    const float lfo_inc = (0.8f + p3 * 6.0f) * inv_sr;
                    const bool filter_bypass = (cs.cutoff_norm >= 0.88f && cs.resonance <= 0.25f);
                    for (uint32_t i = 0U; i < chunk; ++i) {
                        v.freq_hz += (v.target_freq_hz - v.freq_hz) * glide_coeff;
                        switch (v.stage) {
                            case EnvStage::ATTACK:
                                v.env += atk_inc;
                                if (v.pending_release && v.env >= 0.40f) {
                                    v.pending_release = false;
                                    v.stage = EnvStage::RELEASE;
                                } else if (v.env >= 1.0f) {
                                    v.env = 1.0f;
                                    v.stage = v.pending_release ? EnvStage::RELEASE : EnvStage::DECAY;
                                    v.pending_release = false;
                                }
                                break;
                            case EnvStage::DECAY:
                                v.env = sus_lvl + (v.env - sus_lvl) * dec_coeff;
                                if (v.env <= sus_lvl + 0.002f) {
                                    v.env = sus_lvl;
                                    v.stage = EnvStage::SUSTAIN;
                                }
                                break;
                            case EnvStage::SUSTAIN:
                                v.env = sus_lvl;
                                break;
                            case EnvStage::RELEASE:
                                v.env *= rel_coeff;
                                if (v.env < 1.0e-4f) {
                                    v.active = false;
                                    v.stage = EnvStage::OFF;
                                    v.env = 0.0f;
                                }
                                break;
                            default:
                                v.active = false;
                                break;
                        }
                        if (!v.active) break;

                        v.filter_env *= filt_dec;
                        v.lfo_phase += lfo_inc; if (v.lfo_phase >= 1.0f) v.lfo_phase -= 1.0f;
                        const float rot_sin = fast_sin_turns(v.lfo_phase);
                        const float pitch_vib = 1.0f + p3 * 0.0045f * rot_sin;
                        const float dt = clampf(v.freq_hz * pitch_vib * inv_sr, 1.0e-5f, 0.45f);
                        v.sub_phase += dt * 0.5f; if (v.sub_phase >= 1.0f) v.sub_phase -= 1.0f;
                        v.phase += dt; if (v.phase >= 1.0f) v.phase -= 1.0f;
                        v.phase2 += clampf(dt * 1.5f, 1.0e-5f, 0.45f); if (v.phase2 >= 1.0f) v.phase2 -= 1.0f;
                        v.phase3 += clampf(dt * 2.0f, 1.0e-5f, 0.45f); if (v.phase3 >= 1.0f) v.phase3 -= 1.0f;
                        v.phase4 += clampf(dt * 3.0f, 1.0e-5f, 0.45f); if (v.phase4 >= 1.0f) v.phase4 -= 1.0f;
                        float ph4x = v.phase3 * 2.0f;
                        if (ph4x >= 1.0f) ph4x -= 1.0f;

                        const float click = (v.filter_env > 0.82f) ? (next_noise() * click_lvl) : 0.0f;
                        const float rot_amp = 1.0f - (p3 * 0.28f) * (0.5f + 0.5f * rot_sin);
                        float sig = (w0 * fast_sin_turns(v.sub_phase) +
                                     w1 * fast_sin_turns(v.phase) +
                                     w2 * fast_sin_turns(v.phase2) +
                                     w3 * fast_sin_turns(v.phase3) +
                                     w4 * fast_sin_turns(v.phase4) +
                                     w5 * fast_sin_turns(ph4x) + click) *
                                    rot_amp;
                        if (!filter_bypass) {
                            const float hp = sig - v.svf_low - eng_damp * v.svf_band;
                            v.svf_band = sanitize_denormal(v.svf_band + f_svf * hp);
                            v.svf_low = sanitize_denormal(v.svf_low + f_svf * v.svf_band);
                            sig = v.svf_low;
                        }
                        const float out = sig * v.env;
                        const float ol = out * gain_l;
                        const float or_ = out * gain_r;
                        mix_l[i] += ol;
                        mix_r[i] += or_;
                        if (rev_send > 0.0f) { fx_rev_l[i] += ol * rev_send; fx_rev_r[i] += or_ * rev_send; any_rev_fed = true; }
                        if (cho_send > 0.0f) { fx_cho_l[i] += ol * cho_send; fx_cho_r[i] += or_ * cho_send; any_cho_fed = true; }
                    }
                    continue;
                }

                if (v.synth_engine == SynthEngineType::SYNTH_LEAD) {
                    const int wave_mode = std::clamp(static_cast<int>(p0 * 7.0f), 0, 6);
                    const bool lead_glide_on = (p2 > 0.04f);
                    const float lead_glide_s = 0.008f + p2 * p2 * 0.312f;
                    const float lead_glide_coeff =
                        lead_glide_on ? (1.0f - std::exp(-1.0f / std::max(1.0f, lead_glide_s * sr))) : 1.0f;
                    const float lead_cut_max = std::min(15500.0f, sr * 0.33f);
                    const float lead_base_cut = clampf(
                        120.0f * std::exp2(clampf(bright - (1.0f - vel_gain) * 0.12f, 0.02f, 1.25f) * 7.2f),
                        90.0f,
                        lead_cut_max);
                    const float lead_env_amt = (wave_mode == 6) ? 1400.0f : 2200.0f * vel_gain;
                    const float sat_drive = 1.05f + 0.35f * p1;
                    const bool lead_bypass = (cs.cutoff_norm >= 0.92f && cs.resonance <= 0.18f &&
                                              cs.mod_wheel <= 0.05f && cs.aftertouch <= 0.05f);

                    for (uint32_t i = 0U; i < chunk; ++i) {
                        if (lead_glide_on) {
                            v.freq_hz += (v.target_freq_hz - v.freq_hz) * lead_glide_coeff;
                        } else {
                            v.freq_hz = v.target_freq_hz;
                        }
                        switch (v.stage) {
                            case EnvStage::ATTACK:
                                v.env += atk_inc;
                                if (v.pending_release && v.env >= 0.40f) {
                                    v.pending_release = false;
                                    v.stage = EnvStage::RELEASE;
                                } else if (v.env >= 1.0f) {
                                    v.env = 1.0f;
                                    v.stage = v.pending_release ? EnvStage::RELEASE : EnvStage::DECAY;
                                    v.pending_release = false;
                                }
                                break;
                            case EnvStage::DECAY:
                                v.env = sus_lvl + (v.env - sus_lvl) * dec_coeff;
                                if (v.env <= sus_lvl + 0.002f) {
                                    v.env = sus_lvl;
                                    v.stage = EnvStage::SUSTAIN;
                                }
                                break;
                            case EnvStage::SUSTAIN:
                                v.env = sus_lvl;
                                break;
                            case EnvStage::RELEASE:
                                v.env *= rel_coeff;
                                if (v.env < 1.0e-4f) {
                                    v.active = false;
                                    v.stage = EnvStage::OFF;
                                    v.env = 0.0f;
                                }
                                break;
                            default:
                                v.active = false;
                                break;
                        }
                        if (!v.active) break;

                        v.filter_env *= filt_dec;
                        v.lfo_phase += 5.4f * inv_sr;
                        if (v.lfo_phase >= 1.0f) v.lfo_phase -= 1.0f;
                        const float lfo_s = fast_sin_turns(v.lfo_phase);
                        const float vib_semi = p3 * 0.45f + cs.mod_wheel * 0.55f + cs.aftertouch * 0.35f;
                        const float vib_mul = (vib_semi > 1.0e-4f) ? std::exp2(lfo_s * vib_semi / 12.0f) : 1.0f;
                        const float dt = clampf(v.freq_hz * vib_mul * inv_sr, 1.0e-5f, 0.45f);
                        const bool wrapped = (v.phase + dt >= 1.0f);
                        v.phase += dt;
                        if (v.phase >= 1.0f) v.phase -= 1.0f;

                        float sig = 0.0f;
                        if (wave_mode == 0) {
                            // SAW: dual PolyBLEP sawtooth with SHAPE detune
                            const float dt2 = clampf(dt * (1.0f + 0.012f * p1), 1.0e-5f, 0.45f);
                            v.phase2 += dt2;
                            if (v.phase2 >= 1.0f) v.phase2 -= 1.0f;
                            const float s1 = 2.0f * v.phase - 1.0f - poly_blep(v.phase, dt);
                            const float s2 = 2.0f * v.phase2 - 1.0f - poly_blep(v.phase2, dt2);
                            sig = 0.58f * s1 + 0.42f * s2;
                        } else if (wave_mode == 1) {
                            // SQUARE: hollow 50% PolyBLEP square + detuned square body
                            const float dt2 = clampf(dt * (1.0f + 0.009f * p1), 1.0e-5f, 0.45f);
                            v.phase2 += dt2;
                            if (v.phase2 >= 1.0f) v.phase2 -= 1.0f;
                            float p1h = v.phase + 0.5f;
                            if (p1h >= 1.0f) p1h -= 1.0f;
                            float p2h = v.phase2 + 0.5f;
                            if (p2h >= 1.0f) p2h -= 1.0f;
                            const float sq1 = 0.5f * ((2.0f * v.phase - 1.0f - poly_blep(v.phase, dt)) -
                                                      (2.0f * p1h - 1.0f - poly_blep(p1h, dt)));
                            const float sq2 = 0.5f * ((2.0f * v.phase2 - 1.0f - poly_blep(v.phase2, dt2)) -
                                                      (2.0f * p2h - 1.0f - poly_blep(p2h, dt2)));
                            sig = 0.55f * sq1 + 0.45f * sq2;
                        } else if (wave_mode == 2) {
                            // PULSE: variable PWM pulse wave
                            const float pw = clampf(0.50f - p1 * 0.38f + 0.05f * lfo_s, 0.08f, 0.50f);
                            float ph_w = v.phase + pw;
                            if (ph_w >= 1.0f) ph_w -= 1.0f;
                            const float saw_a = 2.0f * v.phase - 1.0f - poly_blep(v.phase, dt);
                            const float saw_b = 2.0f * ph_w - 1.0f - poly_blep(ph_w, dt);
                            sig = 0.62f * (saw_a - saw_b);
                        } else if (wave_mode == 3) {
                            // TRI: warm triangle + soft harmonic saturation
                            const float tri = 4.0f * std::fabs(v.phase - 0.5f) - 1.0f;
                            sig = fast_tanh(tri * (1.0f + 2.2f * p1));
                        } else if (wave_mode == 4) {
                            // SYNC: hard-synced slave oscillator reset by master phase
                            const float sync_ratio = 1.15f + p1 * 3.35f + 1.20f * p1 * v.filter_env;
                            const float dt_sync = clampf(dt * sync_ratio, 1.0e-5f, 0.48f);
                            if (wrapped) {
                                v.phase2 = v.phase * sync_ratio;
                                if (v.phase2 >= 1.0f) v.phase2 -= std::floor(v.phase2);
                            } else {
                                v.phase2 += dt_sync;
                                if (v.phase2 >= 1.0f) v.phase2 -= 1.0f;
                            }
                            const float slave_saw = 2.0f * v.phase2 - 1.0f - poly_blep(v.phase2, dt_sync);
                            const float master_saw = 2.0f * v.phase - 1.0f - poly_blep(v.phase, dt);
                            sig = 0.72f * slave_saw + 0.28f * master_saw;
                        } else if (wave_mode == 5) {
                            // SAW+5TH: power lead with +7 semitone fifth oscillator
                            const float dt_5th = clampf(dt * 1.498307f, 1.0e-5f, 0.45f);
                            v.phase2 += dt_5th;
                            if (v.phase2 >= 1.0f) v.phase2 -= 1.0f;
                            const float s1 = 2.0f * v.phase - 1.0f - poly_blep(v.phase, dt);
                            const float s5 = 2.0f * v.phase2 - 1.0f - poly_blep(v.phase2, dt_5th);
                            sig = (0.78f - 0.25f * p1) * s1 + (0.18f + 0.52f * p1) * s5;
                        } else {
                            // FM LEAD: bright 2-op phase-modulated lead with feedback
                            const float dt2 = clampf(dt * 2.0f, 1.0e-5f, 0.45f);
                            v.phase2 += dt2;
                            if (v.phase2 >= 1.0f) v.phase2 -= 1.0f;
                            const float mod_a = fast_sin_turns(v.phase2 + v.fm_fb_prev * (0.25f * p1) * kInvTwoPi);
                            v.fm_fb_prev = 0.5f * (v.fm_fb_prev + mod_a);
                            const float fm_idx = (0.4f + p1 * 3.6f) * (0.35f + 0.65f * v.filter_env);
                            sig = fast_sin_turns(v.phase + mod_a * fm_idx * kInvTwoPi);
                        }

                        if (!lead_bypass) {
                            if ((i & 7U) == 0U) {
                                const float cut_hz = clampf(lead_base_cut + lead_env_amt * v.filter_env, 90.0f, lead_cut_max);
                                f_svf = clampf(2.0f * fast_sin_turns(0.25f * cut_hz * inv_sr), 0.002f, 0.92f);
                            }
                            float hp = sig - v.svf_low - eng_damp * v.svf_band;
                            v.svf_band = sanitize_denormal(v.svf_band + f_svf * hp);
                            v.svf_low = sanitize_denormal(v.svf_low + f_svf * v.svf_band);
                            hp = sig - v.svf_low - eng_damp * v.svf_band;
                            v.svf_band = sanitize_denormal(v.svf_band + f_svf * hp);
                            v.svf_low = sanitize_denormal(v.svf_low + f_svf * v.svf_band);
                            sig = v.svf_low;
                        } else {
                            v.svf_low = sig;
                            v.svf_band = 0.0f;
                        }

                        const float out = fast_tanh(sig * sat_drive) * v.env;
                        const float ol = out * gain_l;
                        const float or_ = out * gain_r;
                        mix_l[i] += ol;
                        mix_r[i] += or_;
                        if (rev_send > 0.0f) { fx_rev_l[i] += ol * rev_send; fx_rev_r[i] += or_ * rev_send; any_rev_fed = true; }
                        if (cho_send > 0.0f) { fx_cho_l[i] += ol * cho_send; fx_cho_r[i] += or_ * cho_send; any_cho_fed = true; }
                    }
                    continue;
                }

                // PHYSICAL_PLUCK (Karplus-Strong waveguide with symmetric zero-phase-bias FIR damping)
                if (pluck_bufs_) {
                    const size_t voice_idx = static_cast<size_t>(&v - melodic_voices_.data());
                    auto& buf = (*pluck_bufs_)[voice_idx];
                    const float delay_s = v.pluck_delay_samples;
                    const float damp_a = p1 * 0.23f;  // [0..0.23] -> linear-phase 1.0-sample FIR damping
                    const float damp_c = 1.0f - 2.0f * damp_a;
                    const float fb = clampf(0.955f + p3 * 0.043f, 0.90f, 0.9986f);
                    const bool filter_bypass = (cs.cutoff_norm >= 0.85f && cs.resonance <= 0.25f);
                    uint32_t w_idx = v.pluck_write;
                    for (uint32_t i = 0U; i < chunk; ++i) {
                        switch (v.stage) {
                            case EnvStage::ATTACK:
                                v.env += atk_inc;
                                if (v.pending_release && v.env >= 0.40f) {
                                    v.pending_release = false;
                                    v.stage = EnvStage::RELEASE;
                                } else if (v.env >= 1.0f) {
                                    v.env = 1.0f;
                                    v.stage = v.pending_release ? EnvStage::RELEASE : EnvStage::DECAY;
                                    v.pending_release = false;
                                }
                                break;
                            case EnvStage::DECAY:
                                v.env = sus_lvl + (v.env - sus_lvl) * dec_coeff;
                                if (v.env <= sus_lvl + 0.002f) {
                                    v.env = sus_lvl;
                                    v.stage = EnvStage::SUSTAIN;
                                }
                                break;
                            case EnvStage::SUSTAIN:
                                v.env = sus_lvl;
                                break;
                            case EnvStage::RELEASE:
                                v.env *= rel_coeff;
                                if (v.env < 1.0e-4f) {
                                    v.active = false;
                                    v.stage = EnvStage::OFF;
                                    v.env = 0.0f;
                                }
                                break;
                            default:
                                v.active = false;
                                break;
                        }
                        if (!v.active) break;

                        auto read_delay = [&](float offset_samples) noexcept -> float {
                            float rp = static_cast<float>(w_idx) - offset_samples;
                            while (rp < 0.0f) rp += static_cast<float>(kPluckBufLen);
                            const uint32_t i0 = static_cast<uint32_t>(rp) & (kPluckBufLen - 1U);
                            const uint32_t i1 = (i0 + 1U) & (kPluckBufLen - 1U);
                            const float frac = rp - std::floor(rp);
                            return buf[i0] + frac * (buf[i1] - buf[i0]);
                        };

                        const float d0 = read_delay(delay_s);
                        const float d1 = read_delay(delay_s + 1.0f);
                        const float d2 = read_delay(delay_s + 2.0f);
                        const float filtered = damp_a * d0 + damp_c * d1 + damp_a * d2;
                        buf[w_idx] = sanitize_denormal(filtered * fb);
                        w_idx = (w_idx + 1U) & (kPluckBufLen - 1U);

                        float sig = d1;
                        if (!filter_bypass) {
                            const float hp = sig - v.svf_low - eng_damp * v.svf_band;
                            v.svf_band = sanitize_denormal(v.svf_band + f_svf * hp);
                            v.svf_low = sanitize_denormal(v.svf_low + f_svf * v.svf_band);
                            sig = v.svf_low;
                        }
                        const float out = sig * v.env;
                        const float ol = out * gain_l;
                        const float or_ = out * gain_r;
                        mix_l[i] += ol;
                        mix_r[i] += or_;
                        if (rev_send > 0.0f) { fx_rev_l[i] += ol * rev_send; fx_rev_r[i] += or_ * rev_send; any_rev_fed = true; }
                        if (cho_send > 0.0f) { fx_cho_l[i] += ol * cho_send; fx_cho_r[i] += or_ * cho_send; any_cho_fed = true; }
                    }
                    v.pluck_write = w_idx;
                    continue;
                }
            }

            // DSP Synthesis branch (v1 presets 0..3, sampled fallbacks 4..12, classic synth presets 13..17)
            float f_svf = 0.2f;
            const float fm_res_boost = cs.resonance * 2.2f + cs.mod_wheel * 1.4f + cs.aftertouch * 1.0f;
            for (uint32_t i = 0U; i < chunk; ++i) {
                v.freq_hz += (v.target_freq_hz - v.freq_hz) * glide_coeff;

                switch (v.stage) {
                    case EnvStage::ATTACK:
                        v.env += atk_inc;
                        if (v.pending_release && v.env >= 0.40f) {
                            v.pending_release = false;
                            v.stage = EnvStage::RELEASE;
                        } else if (v.env >= 1.0f) {
                            v.env = 1.0f;
                            v.stage = v.pending_release ? EnvStage::RELEASE : EnvStage::DECAY;
                            v.pending_release = false;
                        }
                        break;
                    case EnvStage::DECAY:
                        v.env = sus_lvl + (v.env - sus_lvl) * dec_coeff;
                        if (v.env <= sus_lvl + 0.002f) {
                            v.env = sus_lvl;
                            v.stage = EnvStage::SUSTAIN;
                        }
                        break;
                    case EnvStage::SUSTAIN:
                        v.env = sus_lvl;
                        break;
                    case EnvStage::RELEASE:
                        v.env *= rel_coeff;
                        if (v.env < 1.0e-4f) {
                            v.active = false;
                            v.stage = EnvStage::OFF;
                            v.env = 0.0f;
                        }
                        break;
                    default:
                        v.active = false;
                        break;
                }
                if (!v.active) break;

                v.filter_env *= filt_dec;
                const float dt = clampf(v.freq_hz * inv_sr, 1.0e-5f, 0.45f);
                v.phase += dt;
                if (v.phase >= 1.0f) v.phase -= 1.0f;

                float sig = 0.0f;
                if (p_idx == 2U) {
                    // 2: FM_PLUCK (exact v1 DSP)
                    v.phase2 += clampf(dt * 2.0f, 1.0e-5f, 0.45f);
                    if (v.phase2 >= 1.0f) v.phase2 -= 1.0f;
                    const float mod_rad = fast_sin_turns(v.phase2) * (1.8f * v.filter_env + 0.25f);
                    sig = fast_sin_turns(v.phase + mod_rad * kInvTwoPi);
                } else if (p_idx == 13U || p_idx == 5U || p_idx == 8U || p_idx == 11U || p_idx == 12U) {
                    // 13: FM Synth (4-op DX style) & sampled-fallback bell/EP engines
                    const float ratio1 = (p_idx == 8U || p_idx == 11U || p_idx == 12U) ? 3.5f : 2.0f;
                    const float ratio2 = (p_idx == 13U) ? 3.01f : 4.02f;
                    v.phase2 += clampf(dt * ratio1, 1.0e-5f, 0.45f);
                    if (v.phase2 >= 1.0f) v.phase2 -= 1.0f;
                    v.phase3 += clampf(dt * ratio2, 1.0e-5f, 0.45f);
                    if (v.phase3 >= 1.0f) v.phase3 -= 1.0f;
                    v.phase4 += clampf(dt * 1.003f, 1.0e-5f, 0.45f);
                    if (v.phase4 >= 1.0f) v.phase4 -= 1.0f;

                    const float idx1 = (1.1f + 1.8f * vel_gain + fm_res_boost) * (0.25f + 0.95f * v.filter_env);
                    const float idx2 = (0.7f + 1.2f * vel_gain) * (0.15f + 0.85f * v.filter_env);
                    const float op_a = fast_sin_turns(v.phase + fast_sin_turns(v.phase2) * idx1 * kInvTwoPi);
                    const float op_b = fast_sin_turns(v.phase4 + fast_sin_turns(v.phase3) * idx2 * kInvTwoPi);
                    const float raw_fm = 0.62f * op_a + 0.38f * op_b;
                    if ((i & 7U) == 0U) {
                        const float cutoff_hz = clampf(base_c_scaled + env_c_scaled * v.filter_env, 80.0f, max_cutoff);
                        f_svf = clampf(2.0f * fast_sin_turns(0.5f * cutoff_hz * inv_sr), 0.004f, 0.68f);
                    }
                    const float hp = raw_fm - v.svf_low - 0.85f * v.svf_band;
                    v.svf_band = sanitize_denormal(v.svf_band + f_svf * hp);
                    v.svf_low = sanitize_denormal(v.svf_low + f_svf * v.svf_band);
                    sig = v.svf_low;
                } else if (p_idx == 14U) {
                    // 14: Supersaw (5 detuned PolyBLEP saws + SVF)
                    const float dt2 = clampf(dt * 0.986f, 1.0e-5f, 0.45f);
                    const float dt3 = clampf(dt * 0.993f, 1.0e-5f, 0.45f);
                    const float dt4 = clampf(dt * 1.007f, 1.0e-5f, 0.45f);
                    const float dt5 = clampf(dt * 1.014f, 1.0e-5f, 0.45f);
                    v.phase2 += dt2; if (v.phase2 >= 1.0f) v.phase2 -= 1.0f;
                    v.phase3 += dt3; if (v.phase3 >= 1.0f) v.phase3 -= 1.0f;
                    v.phase4 += dt4; if (v.phase4 >= 1.0f) v.phase4 -= 1.0f;
                    v.sub_phase += dt5; if (v.sub_phase >= 1.0f) v.sub_phase -= 1.0f;
                    const float s1 = 2.0f * v.phase - 1.0f - poly_blep(v.phase, dt);
                    const float s2 = 2.0f * v.phase2 - 1.0f - poly_blep(v.phase2, dt2);
                    const float s3 = 2.0f * v.phase3 - 1.0f - poly_blep(v.phase3, dt3);
                    const float s4 = 2.0f * v.phase4 - 1.0f - poly_blep(v.phase4, dt4);
                    const float s5 = 2.0f * v.sub_phase - 1.0f - poly_blep(v.sub_phase, dt5);
                    const float osc = 0.28f * s1 + 0.19f * (s2 + s3 + s4 + s5);
                    if ((i & 7U) == 0U) {
                        const float cutoff_hz = clampf(base_c_scaled + env_c_scaled * v.filter_env, 80.0f, max_cutoff);
                        f_svf = clampf(2.0f * fast_sin_turns(0.5f * cutoff_hz * inv_sr), 0.004f, 0.68f);
                    }
                    const float hp = osc - v.svf_low - damp * v.svf_band;
                    v.svf_band = sanitize_denormal(v.svf_band + f_svf * hp);
                    v.svf_low = sanitize_denormal(v.svf_low + f_svf * v.svf_band);
                    sig = v.svf_low;
                } else if (p_idx == 15U) {
                    // 15: Sub Bass (triangle + PolyBLEP saw + sub-octave sine + warm SVF)
                    const float tri = 4.0f * std::fabs(v.phase - 0.5f) - 1.0f;
                    const float saw = 2.0f * v.phase - 1.0f - poly_blep(v.phase, dt);
                    v.sub_phase += dt * 0.5f;
                    if (v.sub_phase >= 1.0f) v.sub_phase -= 1.0f;
                    const float sub = fast_sin_turns(v.sub_phase);
                    const float osc = 0.42f * tri + 0.28f * saw + 0.48f * sub;
                    if ((i & 7U) == 0U) {
                        const float cutoff_hz = clampf(base_c_scaled + env_c_scaled * v.filter_env * vel_gain, 80.0f, max_cutoff);
                        f_svf = clampf(2.0f * fast_sin_turns(0.5f * cutoff_hz * inv_sr), 0.004f, 0.68f);
                    }
                    const float hp = osc - v.svf_low - damp * v.svf_band;
                    v.svf_band = sanitize_denormal(v.svf_band + f_svf * hp);
                    v.svf_low = sanitize_denormal(v.svf_low + f_svf * v.svf_band);
                    sig = fast_tanh(v.svf_low * 1.15f);
                } else if (p_idx == 16U) {
                    // 16: Pulse Arp (PWM square/pulse via PolyBLEP saw difference)
                    v.phase2 += 1.6f * inv_sr;
                    if (v.phase2 >= 1.0f) v.phase2 -= 1.0f;
                    const float pw = 0.50f + 0.24f * fast_sin_turns(v.phase2);
                    float p_shift = v.phase + pw;
                    if (p_shift >= 1.0f) p_shift -= 1.0f;
                    const float saw_a = 2.0f * v.phase - 1.0f - poly_blep(v.phase, dt);
                    const float saw_b = 2.0f * p_shift - 1.0f - poly_blep(p_shift, dt);
                    const float osc = 0.55f * (saw_a - saw_b);
                    if ((i & 7U) == 0U) {
                        const float cutoff_hz = clampf(base_c_scaled + env_c_scaled * v.filter_env, 80.0f, max_cutoff);
                        f_svf = clampf(2.0f * fast_sin_turns(0.5f * cutoff_hz * inv_sr), 0.004f, 0.68f);
                    }
                    const float hp = osc - v.svf_low - damp * v.svf_band;
                    v.svf_band = sanitize_denormal(v.svf_band + f_svf * hp);
                    v.svf_low = sanitize_denormal(v.svf_low + f_svf * v.svf_band);
                    sig = v.svf_low;
                } else if (p_idx == 17U) {
                    // 17: Organ (additive drawbars + key-click transient)
                    v.sub_phase += dt * 0.5f; if (v.sub_phase >= 1.0f) v.sub_phase -= 1.0f;
                    v.phase2 += clampf(dt * 2.0f, 1.0e-5f, 0.45f); if (v.phase2 >= 1.0f) v.phase2 -= 1.0f;
                    v.phase3 += clampf(dt * 3.0f, 1.0e-5f, 0.45f); if (v.phase3 >= 1.0f) v.phase3 -= 1.0f;
                    v.phase4 += clampf(dt * 4.0f, 1.0e-5f, 0.45f); if (v.phase4 >= 1.0f) v.phase4 -= 1.0f;
                    const float click = (v.filter_env > 0.80f) ? (next_noise() * 0.14f) : 0.0f;
                    const float draw = 0.34f * fast_sin_turns(v.sub_phase) +
                                       0.38f * fast_sin_turns(v.phase) +
                                       0.24f * fast_sin_turns(v.phase2) +
                                       0.16f * fast_sin_turns(v.phase3) +
                                       0.14f * fast_sin_turns(v.phase4) + click;
                    if ((i & 7U) == 0U) {
                        const float cutoff_hz = clampf(base_c_scaled + env_c_scaled * 0.6f, 150.0f, max_cutoff);
                        f_svf = clampf(2.0f * fast_sin_turns(0.5f * cutoff_hz * inv_sr), 0.004f, 0.68f);
                    }
                    const float hp = draw - v.svf_low - 0.90f * v.svf_band;
                    v.svf_band = sanitize_denormal(v.svf_band + f_svf * hp);
                    v.svf_low = sanitize_denormal(v.svf_low + f_svf * v.svf_band);
                    sig = v.svf_low;
                } else {
                    // 0 ACID_BASS, 1 ANALOG_LEAD, 3 WARM_PAD, and remaining fallbacks (4,6,7,9,10)
                    float osc;
                    if (p_idx == 0U) {
                        const float saw = 2.0f * v.phase - 1.0f - poly_blep(v.phase, dt);
                        v.sub_phase += dt * 0.5f;
                        if (v.sub_phase >= 1.0f) v.sub_phase -= 1.0f;
                        const float sub = fast_sin_turns(v.sub_phase);
                        osc = 0.72f * saw + 0.34f * sub;
                    } else if (p_idx == 6U) {
                        // Blown Bottle fallback: pure sine + breath attack chiff
                        const float chiff = next_noise() * 0.25f * v.filter_env * v.filter_env;
                        osc = 0.78f * fast_sin_turns(v.phase) + chiff;
                    } else {
                        const float dt2 = clampf(dt * detune, 1.0e-5f, 0.45f);
                        v.phase2 += dt2;
                        if (v.phase2 >= 1.0f) v.phase2 -= 1.0f;
                        const float saw1 = 2.0f * v.phase - 1.0f - poly_blep(v.phase, dt);
                        const float saw2 = 2.0f * v.phase2 - 1.0f - poly_blep(v.phase2, dt2);
                        osc = 0.5f * (saw1 + saw2);
                    }
                    if ((i & 7U) == 0U) {
                        const float cutoff_hz = clampf(base_c_scaled + env_c_scaled * v.filter_env, 80.0f, max_cutoff);
                        f_svf = clampf(2.0f * fast_sin_turns(0.5f * cutoff_hz * inv_sr), 0.004f, 0.68f);
                    }
                    const float hp = osc - v.svf_low - damp * v.svf_band;
                    v.svf_band = sanitize_denormal(v.svf_band + f_svf * hp);
                    v.svf_low = sanitize_denormal(v.svf_low + f_svf * v.svf_band);
                    sig = v.svf_low;
                }

                const float out = sig * v.env;
                const float ol = out * gain_l;
                const float or_ = out * gain_r;
                mix_l[i] += ol;
                mix_r[i] += or_;
                if (rev_send > 0.0f) {
                    fx_rev_l[i] += ol * rev_send;
                    fx_rev_r[i] += or_ * rev_send;
                    any_rev_fed = true;
                }
                if (cho_send > 0.0f) {
                    fx_cho_l[i] += ol * cho_send;
                    fx_cho_r[i] += or_ * cho_send;
                    any_cho_fed = true;
                }
            }
        }

        // 2. Drum voices (any channel with is_drum=true, default Ch 10)
        for (auto& dv : drum_voices_) {
            if (!dv.active) continue;

            const auto& cs = channels_[dv.channel & 0x0FU];
            if (cs.muted) {
                dv.active = false;
                continue;
            }
            const float ch_vol = cs.ui_volume * cs.cc7_volume;
            const float ch_gain = dv.gain * ch_vol * (0.54f * 1.4f);
            const float gain_l = ch_gain * 0.5f * (1.0f - dv.pan);
            const float gain_r = ch_gain * 0.5f * (1.0f + dv.pan);
            const float rev_send = (rev_enabled && cs.reverb_send > 1.0e-4f) ? cs.reverb_send * 0.65f : 0.0f;
            const float env_decay = dv.choking ? choke_coeff : dv.decay_amp;
            const float noise_decay = dv.choking ? choke_coeff : dv.decay_noise;
            const float hp_cut = (dv.hp_cut > 0.01f) ? dv.hp_cut : hh_f;

            if (dv.kind == DrumKind::SAMPLED && bank_pcm != nullptr) {
                const SampleMeta* meta = bank->sample_meta(dv.sample_index);
                if (meta == nullptr || meta->length == 0U) {
                    dv.active = false;
                    continue;
                }
                const int16_t* pcm = bank_pcm + meta->pcm_offset;
                const uint32_t s_len = meta->length;
                const double s_inc = dv.sample_inc;
                for (uint32_t i = 0U; i < chunk; ++i) {
                    dv.env_amp *= env_decay;
                    if (dv.env_amp < 1.0e-4f || dv.sample_pos >= static_cast<double>(s_len - 1U)) {
                        dv.active = false;
                        break;
                    }
                    const uint32_t idx0 = static_cast<uint32_t>(dv.sample_pos);
                    const uint32_t idx_m1 = (idx0 > 0U) ? (idx0 - 1U) : 0U;
                    const uint32_t idx1 = std::min<uint32_t>(idx0 + 1U, s_len - 1U);
                    const uint32_t idx2 = std::min<uint32_t>(idx0 + 2U, s_len - 1U);
                    const float frac = static_cast<float>(dv.sample_pos - static_cast<double>(idx0));
                    constexpr float kInv32768 = 1.0f / 32768.0f;
                    const float sm1 = static_cast<float>(pcm[idx_m1]) * kInv32768;
                    const float s0 = static_cast<float>(pcm[idx0]) * kInv32768;
                    const float s1 = static_cast<float>(pcm[idx1]) * kInv32768;
                    const float s2 = static_cast<float>(pcm[idx2]) * kInv32768;
                    const float s = catmull_rom(sm1, s0, s1, s2, frac) * dv.env_amp;
                    dv.sample_pos += s_inc;
                    const float ol = s * gain_l;
                    const float or_ = s * gain_r;
                    mix_l[i] += ol;
                    mix_r[i] += or_;
                    if (rev_send > 0.0f) {
                        fx_rev_l[i] += ol * rev_send;
                        fx_rev_r[i] += or_ * rev_send;
                        any_rev_fed = true;
                    }
                }
                continue;
            }

            switch (dv.kind) {
                case DrumKind::KICK: {
                    const float base = dv.base_hz;
                    const float span = dv.pitch_hz - base;
                    const float p_dec = dv.decay_pitch;
                    const float tone = dv.tone_mix;
                    const float fm_idx = dv.fm_index;
                    for (uint32_t i = 0U; i < chunk; ++i) {
                        dv.env_amp *= env_decay;
                        dv.env_noise *= noise_decay;
                        dv.env_pitch *= p_dec;
                        if (dv.env_amp < 1.0e-4f && dv.env_noise < 1.0e-4f) { dv.active = false; break; }
                        const float cur_hz = base + span * dv.env_pitch;
                        const float dt = clampf(cur_hz * inv_sr, 1.0e-5f, 0.45f);
                        dv.phase += dt;
                        if (dv.phase >= 1.0f) dv.phase -= 1.0f;
                        float osc = fast_sin_turns(dv.phase);
                        if (fm_idx > 0.0f) {
                            dv.phase2 += clampf(dt * 2.0f, 1.0e-5f, 0.45f);
                            if (dv.phase2 >= 1.0f) dv.phase2 -= 1.0f;
                            const float mod_rad = fast_sin_turns(dv.phase2) * fm_idx * dv.env_pitch;
                            osc = fast_sin_turns(dv.phase + mod_rad * kInvTwoPi);
                        } else if (tone > 0.35f) {
                            osc += fast_sin_turns(dv.phase * 2.0f) * ((tone - 0.35f) * 0.35f * dv.env_pitch);
                        }
                        const float nz = next_noise();
                        const float s = (osc * dv.env_amp + nz * dv.env_noise * (0.20f + 0.18f * tone)) * 0.85f;
                        const float ol = s * gain_l;
                        const float or_ = s * gain_r;
                        mix_l[i] += ol;
                        mix_r[i] += or_;
                        if (rev_send > 0.0f) {
                            fx_rev_l[i] += ol * (rev_send * 0.35f);
                            fx_rev_r[i] += or_ * (rev_send * 0.35f);
                            any_rev_fed = true;
                        }
                    }
                    break;
                }
                case DrumKind::TOM: {
                    const float base = dv.base_hz;
                    const float span = dv.pitch_hz - base;
                    const float p_dec = dv.decay_pitch;
                    const float fm_idx = dv.fm_index;
                    for (uint32_t i = 0U; i < chunk; ++i) {
                        dv.env_amp *= env_decay;
                        dv.env_noise *= noise_decay;
                        dv.env_pitch *= p_dec;
                        if (dv.env_amp < 1.0e-4f && dv.env_noise < 1.0e-4f) { dv.active = false; break; }
                        const float cur_hz = base + span * dv.env_pitch;
                        const float dt = clampf(cur_hz * inv_sr, 1.0e-5f, 0.45f);
                        dv.phase += dt;
                        if (dv.phase >= 1.0f) dv.phase -= 1.0f;
                        float osc = fast_sin_turns(dv.phase);
                        if (fm_idx > 0.0f) {
                            dv.phase2 += clampf(dt * 1.5f, 1.0e-5f, 0.45f);
                            if (dv.phase2 >= 1.0f) dv.phase2 -= 1.0f;
                            const float mod_rad = fast_sin_turns(dv.phase2) * fm_idx * dv.env_amp;
                            osc = fast_sin_turns(dv.phase + mod_rad * kInvTwoPi);
                        }
                        const float nz = next_noise();
                        const float s = osc * dv.env_amp * 0.78f + nz * dv.env_noise * 0.16f;
                        const float ol = s * gain_l;
                        const float or_ = s * gain_r;
                        mix_l[i] += ol;
                        mix_r[i] += or_;
                        if (rev_send > 0.0f) {
                            fx_rev_l[i] += ol * rev_send;
                            fx_rev_r[i] += or_ * rev_send;
                            any_rev_fed = true;
                        }
                    }
                    break;
                }
                case DrumKind::SNARE: {
                    const float base = dv.base_hz;
                    const float span = dv.pitch_hz - base;
                    const float p_dec = dv.decay_pitch;
                    const float tone = dv.tone_mix;
                    const float fm_idx = dv.fm_index;
                    const float body_w = 0.36f + 0.24f * (1.0f - tone);
                    const float noise_w = 0.45f + 0.32f * tone;
                    for (uint32_t i = 0U; i < chunk; ++i) {
                        dv.env_amp *= env_decay;
                        dv.env_noise *= noise_decay;
                        dv.env_pitch *= p_dec;
                        if (dv.env_amp < 1.0e-4f && dv.env_noise < 1.0e-4f) { dv.active = false; break; }
                        const float cur_hz = base + span * dv.env_pitch;
                        const float dt = clampf(cur_hz * inv_sr, 1.0e-5f, 0.45f);
                        dv.phase += dt;
                        if (dv.phase >= 1.0f) dv.phase -= 1.0f;
                        float osc = fast_sin_turns(dv.phase);
                        if (fm_idx > 0.0f) {
                            dv.phase2 += clampf(dt * 2.41f, 1.0e-5f, 0.45f);
                            if (dv.phase2 >= 1.0f) dv.phase2 -= 1.0f;
                            const float mod_rad = fast_sin_turns(dv.phase2) * fm_idx * dv.env_amp;
                            osc = fast_sin_turns(dv.phase + mod_rad * kInvTwoPi);
                        }
                        const float nz = next_noise();
                        const float s = osc * dv.env_amp * body_w + nz * dv.env_noise * noise_w;
                        const float ol = s * gain_l;
                        const float or_ = s * gain_r;
                        mix_l[i] += ol;
                        mix_r[i] += or_;
                        if (rev_send > 0.0f) {
                            fx_rev_l[i] += ol * rev_send;
                            fx_rev_r[i] += or_ * rev_send;
                            any_rev_fed = true;
                        }
                    }
                    break;
                }
                case DrumKind::CLAP: {
                    const float dt = 42.0f * inv_sr;
                    for (uint32_t i = 0U; i < chunk; ++i) {
                        dv.env_amp *= env_decay;
                        dv.env_noise *= noise_decay;
                        dv.env_pitch *= dv.decay_pitch;
                        if (dv.env_amp < 1.0e-4f && dv.env_noise < 1.0e-4f) { dv.active = false; break; }
                        dv.phase += dt;
                        if (dv.phase >= 1.0f) dv.phase -= 1.0f;
                        const float nz = next_noise();
                        const float burst = (dv.env_noise > 0.72f)
                                                ? (0.4f + 0.6f * std::fabs(fast_sin_turns(dv.phase)))
                                                : 1.0f;
                        const float hp = nz - dv.bp_low - 0.65f * dv.bp_band;
                        dv.bp_band = sanitize_denormal(dv.bp_band + clap_f * hp);
                        dv.bp_low = sanitize_denormal(dv.bp_low + clap_f * dv.bp_band);
                        const float s = dv.bp_band * dv.env_noise * burst * 0.85f;
                        const float ol = s * gain_l;
                        const float or_ = s * gain_r;
                        mix_l[i] += ol;
                        mix_r[i] += or_;
                        if (rev_send > 0.0f) {
                            fx_rev_l[i] += ol * rev_send;
                            fx_rev_r[i] += or_ * rev_send;
                            any_rev_fed = true;
                        }
                    }
                    break;
                }
                case DrumKind::RIM:
                case DrumKind::COWBELL: {
                    const float dt1 = clampf(dv.base_hz * inv_sr, 1.0e-5f, 0.45f);
                    const float dt2 = clampf(dv.pitch_hz * inv_sr, 1.0e-5f, 0.45f);
                    for (uint32_t i = 0U; i < chunk; ++i) {
                        dv.env_amp *= env_decay;
                        dv.env_noise *= noise_decay;
                        if (dv.env_amp < 1.0e-4f && dv.env_noise < 1.0e-4f) { dv.active = false; break; }
                        dv.phase += dt1;
                        if (dv.phase >= 1.0f) dv.phase -= 1.0f;
                        dv.phase2 += dt2;
                        if (dv.phase2 >= 1.0f) dv.phase2 -= 1.0f;
                        const float sq1 = (dv.phase < 0.5f) ? 1.0f : -1.0f;
                        const float sq2 = (dv.phase2 < 0.5f) ? 1.0f : -1.0f;
                        const float s = 0.5f * (sq1 + sq2) * dv.env_amp * 0.55f + next_noise() * dv.env_noise * 0.2f;
                        const float ol = s * gain_l;
                        const float or_ = s * gain_r;
                        mix_l[i] += ol;
                        mix_r[i] += or_;
                        if (rev_send > 0.0f) {
                            fx_rev_l[i] += ol * rev_send;
                            fx_rev_r[i] += or_ * rev_send;
                            any_rev_fed = true;
                        }
                    }
                    break;
                }
                case DrumKind::CLOSED_HH:
                case DrumKind::OPEN_HH:
                case DrumKind::CYMBAL:
                default: {
                    const float dt1 = clampf(dv.base_hz * 0.19f * inv_sr, 1.0e-5f, 0.45f);
                    const float dt2 = clampf(dv.base_hz * 0.31f * inv_sr, 1.0e-5f, 0.45f);
                    for (uint32_t i = 0U; i < chunk; ++i) {
                        dv.env_amp *= env_decay;
                        dv.env_noise *= noise_decay;
                        if (dv.env_amp < 1.0e-4f && dv.env_noise < 1.0e-4f) { dv.active = false; break; }
                        dv.phase += dt1;
                        if (dv.phase >= 1.0f) dv.phase -= 1.0f;
                        dv.phase2 += dt2;
                        if (dv.phase2 >= 1.0f) dv.phase2 -= 1.0f;
                        const float metal = ((dv.phase < 0.5f) ? 0.5f : -0.5f) * ((dv.phase2 < 0.5f) ? 1.0f : -1.0f);
                        const float src = 0.65f * next_noise() + 0.35f * metal;
                        dv.bp_low = sanitize_denormal(dv.bp_low + hp_cut * (src - dv.bp_low));
                        const float s = (src - dv.bp_low) * dv.env_noise * 0.65f;
                        const float ol = s * gain_l;
                        const float or_ = s * gain_r;
                        mix_l[i] += ol;
                        mix_r[i] += or_;
                        if (rev_send > 0.0f) {
                            fx_rev_l[i] += ol * rev_send;
                            fx_rev_r[i] += or_ * rev_send;
                            any_rev_fed = true;
                        }
                    }
                    break;
                }
            }
        }

        // 3. Metronome voice
        if (metro_.active) {
            const float mdt = clampf(metro_.freq_hz * inv_sr, 1.0e-5f, 0.45f);
            for (uint32_t i = 0U; i < chunk; ++i) {
                metro_.env *= metro_decay;
                if (metro_.env < 1.0e-4f) {
                    metro_.active = false;
                    break;
                }
                metro_.phase += mdt;
                if (metro_.phase >= 1.0f) metro_.phase -= 1.0f;
                const float ms = fast_sin_turns(metro_.phase) * metro_.env * metro_.gain;
                mix_l[i] += ms;
                mix_r[i] += ms;
            }
        }

        // 4. Stereo Chorus Send Bus
        if (cho_enabled && (any_cho_fed || fx_.cho_active)) {
            fx_.cho_active = true;
            const float lfo_inc = 0.48f * inv_sr;
            const float base_del = clampf(0.011f * sr, 32.0f, static_cast<float>(kChorusBuf - 256U));
            const float depth = clampf(0.0038f * sr, 8.0f, 180.0f);
            const float wet_scale = cho_mix * 0.48f;
            float max_cho_tap = 0.0f;

            for (uint32_t i = 0U; i < chunk; ++i) {
                fx_.chorus_lfo += lfo_inc;
                if (fx_.chorus_lfo >= 1.0f) fx_.chorus_lfo -= 1.0f;
                const float mod_l = fast_sin_turns(fx_.chorus_lfo);
                const float mod_r = -mod_l;

                const uint32_t w = fx_.chorus_write;
                const float in_l = fx_cho_l[i];
                const float in_r = fx_cho_r[i];

                auto read_chorus = [&](const std::array<float, kChorusBuf>& buf, float mod) noexcept -> float {
                    const float del = base_del + depth * mod;
                    const uint32_t d_int = static_cast<uint32_t>(del);
                    const float frac = del - static_cast<float>(d_int);
                    const uint32_t p0 = (w + kChorusBuf - d_int) & (kChorusBuf - 1U);
                    const uint32_t p1 = (p0 + kChorusBuf - 1U) & (kChorusBuf - 1U);
                    return buf[p0] + frac * (buf[p1] - buf[p0]);
                };

                const float tap_l = read_chorus(fx_.chorus_l, mod_l);
                const float tap_r = read_chorus(fx_.chorus_r, mod_r);
                fx_.chorus_l[w] = sanitize_denormal(in_l + tap_l * 0.18f);
                fx_.chorus_r[w] = sanitize_denormal(in_r + tap_r * 0.18f);
                fx_.chorus_write = (w + 1U) & (kChorusBuf - 1U);

                mix_l[i] += tap_l * wet_scale;
                mix_r[i] += tap_r * wet_scale;
                if (rev_enabled) {
                    fx_rev_l[i] += tap_l * wet_scale * 0.35f;
                    fx_rev_r[i] += tap_r * wet_scale * 0.35f;
                    any_rev_fed = true;
                }
                max_cho_tap = std::max(max_cho_tap, std::max(std::fabs(tap_l), std::fabs(tap_r)));
            }
            if (!any_cho_fed && max_cho_tap < 1.0e-6f) {
                fx_.chorus_l.fill(0.0f);
                fx_.chorus_r.fill(0.0f);
                fx_.cho_active = false;
            }
        }

        // 5. Stereo Reverb Send Bus (4 parallel combs + 2 series allpasses per channel)
        if (rev_enabled && (any_rev_fed || fx_.rev_active)) {
            fx_.rev_active = true;
            const float fb = 0.70f + 0.18f * reverb_size_;
            constexpr float kDamp = 0.25f;
            constexpr float kOneMinusDamp = 1.0f - kDamp;
            const float wet_gain = rev_mix * 0.22f;
            float max_rev_tail = 0.0f;

            for (uint32_t i = 0U; i < chunk; ++i) {
                const float in_l = (fx_rev_l[i] + fx_rev_r[i] * 0.25f) * 0.65f;
                const float in_r = (fx_rev_r[i] + fx_rev_l[i] * 0.25f) * 0.65f;
                float sum_l = 0.0f;
                float sum_r = 0.0f;

                for (size_t c = 0U; c < kNumCombs; ++c) {
                    const uint32_t il = fx_.comb_idx_l[c];
                    const float out_l = fx_.comb_l[c][il];
                    fx_.comb_filt_l[c] = sanitize_denormal(out_l * kOneMinusDamp + fx_.comb_filt_l[c] * kDamp);
                    fx_.comb_l[c][il] = sanitize_denormal(in_l + fx_.comb_filt_l[c] * fb);
                    fx_.comb_idx_l[c] = (il + 1U >= fx_.comb_len_l[c]) ? 0U : (il + 1U);
                    sum_l += out_l;

                    const uint32_t ir = fx_.comb_idx_r[c];
                    const float out_r = fx_.comb_r[c][ir];
                    fx_.comb_filt_r[c] = sanitize_denormal(out_r * kOneMinusDamp + fx_.comb_filt_r[c] * kDamp);
                    fx_.comb_r[c][ir] = sanitize_denormal(in_r + fx_.comb_filt_r[c] * fb);
                    fx_.comb_idx_r[c] = (ir + 1U >= fx_.comb_len_r[c]) ? 0U : (ir + 1U);
                    sum_r += out_r;
                }

                for (size_t a = 0U; a < kNumAllpasses; ++a) {
                    const uint32_t il = fx_.ap_idx_l[a];
                    const float buf_l = fx_.ap_l[a][il];
                    const float v_l = sum_l + buf_l * 0.5f;
                    const float out_l = buf_l - v_l * 0.5f;
                    fx_.ap_l[a][il] = sanitize_denormal(v_l);
                    fx_.ap_idx_l[a] = (il + 1U >= fx_.ap_len_l[a]) ? 0U : (il + 1U);
                    sum_l = out_l;

                    const uint32_t ir = fx_.ap_idx_r[a];
                    const float buf_r = fx_.ap_r[a][ir];
                    const float v_r = sum_r + buf_r * 0.5f;
                    const float out_r = buf_r - v_r * 0.5f;
                    fx_.ap_r[a][ir] = sanitize_denormal(v_r);
                    fx_.ap_idx_r[a] = (ir + 1U >= fx_.ap_len_r[a]) ? 0U : (ir + 1U);
                    sum_r = out_r;
                }

                mix_l[i] += sum_l * wet_gain;
                mix_r[i] += sum_r * wet_gain;
                max_rev_tail = std::max(max_rev_tail, std::max(std::fabs(sum_l), std::fabs(sum_r)));
            }
            if (!any_rev_fed && max_rev_tail < 1.0e-6f) {
                for (size_t c = 0U; c < kNumCombs; ++c) {
                    fx_.comb_l[c].fill(0.0f);
                    fx_.comb_r[c].fill(0.0f);
                    fx_.comb_filt_l[c] = 0.0f;
                    fx_.comb_filt_r[c] = 0.0f;
                }
                for (size_t a = 0U; a < kNumAllpasses; ++a) {
                    fx_.ap_l[a].fill(0.0f);
                    fx_.ap_r[a].fill(0.0f);
                }
                fx_.rev_active = false;
            }
        }

        // 6. Master gain, click-free master mute ramp & fast soft saturation limiter strictly inside [-1.0f, 1.0f]
        const float mute_target = master_muted_ ? 0.0f : 1.0f;
        float mute_g = master_mute_gain_;
        const float ramp_step = mute_ramp_step_;
        float* const out = interleaved_lr + offset * 2U;
        for (uint32_t i = 0U; i < chunk; ++i) {
            if (mute_g < mute_target) {
                mute_g = std::min(mute_target, mute_g + ramp_step);
            } else if (mute_g > mute_target) {
                mute_g = std::max(mute_target, mute_g - ramp_step);
            }
            const float eff_mv = mv * mute_g;
            const float out_l = fast_tanh(mix_l[i] * eff_mv);
            const float out_r = fast_tanh(mix_r[i] * eff_mv);
            const float safe_l = std::isfinite(out_l) ? out_l : 0.0f;
            const float safe_r = std::isfinite(out_r) ? out_r : 0.0f;
            out[i * 2U] = safe_l;
            out[i * 2U + 1U] = safe_r;
            max_l = std::max(max_l, std::fabs(safe_l));
            max_r = std::max(max_r, std::fabs(safe_r));
        }
        master_mute_gain_ = mute_g;

        offset += chunk;
    }

    peak_l_ = max_l;
    peak_r_ = max_r;
}

}  // namespace seq
