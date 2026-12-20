#pragma once

#include <array>
#include <cstddef>
#include <cstdint>
#include <type_traits>

#include "seq/built_in_synth.hpp"

namespace seq {

/// POD per-channel PolySynth configuration pushed atomically from the host UI
/// to the real-time audio thread cleanly in one command.
struct SynthChannelSlotConfig {
    bool enabled = true;
    bool is_drum = false;
    uint8_t synth_engine = static_cast<uint8_t>(SynthEngineType::PRESET_LEGACY);
    uint32_t preset_index = 0U;
    uint32_t drum_kit_index = 0U;
    float volume = 0.85f;
    float pan = 0.0f;
    float attack = 0.008f;
    float decay = 0.20f;
    float sustain = 0.72f;
    float release = 0.25f;
    float cutoff = 0.80f;
    float resonance = 0.22f;
    float reverb_send = 0.20f;
    float chorus_send = 0.0f;
    float eng_p0 = 0.5f;
    float eng_p1 = 0.5f;
    float eng_p2 = 0.5f;
    float eng_p3 = 0.5f;
};

static_assert(std::is_trivially_copyable_v<SynthChannelSlotConfig>, "SynthChannelSlotConfig must stay trivially copyable");

/// Apply all 19 slot configuration fields onto `synth` for MIDI channel `ch` (0..15).
inline void apply_channel_slot_config(
    BuiltInSynth& synth,
    uint8_t ch,
    const SynthChannelSlotConfig& cfg) noexcept {
    const uint8_t c = ch & 0x0FU;
    synth.set_channel_muted(c, !cfg.enabled);
    synth.set_channel_is_drum(c, cfg.is_drum);
    if (cfg.synth_engine < static_cast<uint8_t>(SynthEngineType::COUNT)) {
        synth.set_channel_synth_engine(c, static_cast<SynthEngineType>(cfg.synth_engine));
    }
    synth.set_channel_preset_index(c, cfg.preset_index);
    synth.set_channel_drum_kit_index(c, cfg.drum_kit_index);
    synth.set_channel_volume(c, cfg.volume);
    synth.set_channel_pan(c, cfg.pan);
    synth.set_channel_attack(c, cfg.attack);
    synth.set_channel_decay(c, cfg.decay);
    synth.set_channel_sustain(c, cfg.sustain);
    synth.set_channel_release(c, cfg.release);
    synth.set_channel_cutoff(c, cfg.cutoff);
    synth.set_channel_resonance(c, cfg.resonance);
    synth.set_channel_reverb_send(c, cfg.reverb_send);
    synth.set_channel_chorus_send(c, cfg.chorus_send);
    synth.set_channel_engine_param(c, 0U, cfg.eng_p0);
    synth.set_channel_engine_param(c, 1U, cfg.eng_p1);
    synth.set_channel_engine_param(c, 2U, cfg.eng_p2);
    synth.set_channel_engine_param(c, 3U, cfg.eng_p3);
}

/// Update per-channel `last_active_note` (0..127 or -1 if idle) from a raw MIDI byte packet.
inline void track_midi_active_notes(
    const uint8_t* data,
    size_t len,
    std::array<int8_t, 16>& last_active_note) noexcept {
    if (data == nullptr || len < 2U) {
        return;
    }
    const uint8_t status = data[0];
    if (status < 0x80U || status >= 0xF0U) {
        return;
    }
    const uint8_t hi = status & 0xF0U;
    const uint8_t ch = status & 0x0FU;
    if (hi == 0x90U && len >= 3U) {
        const uint8_t note = data[1] & 0x7FU;
        const uint8_t vel = data[2] & 0x7FU;
        if (vel > 0U) {
            last_active_note[ch] = static_cast<int8_t>(note);
        } else if (last_active_note[ch] == static_cast<int8_t>(note)) {
            last_active_note[ch] = -1;
        }
    } else if (hi == 0x80U && len >= 3U) {
        const uint8_t note = data[1] & 0x7FU;
        if (last_active_note[ch] == static_cast<int8_t>(note)) {
            last_active_note[ch] = -1;
        }
    } else if (hi == 0xB0U && len >= 3U) {
        const uint8_t cc = data[1] & 0x7FU;
        if (cc == 120U || cc == 123U) {
            last_active_note[ch] = -1;
        }
    }
}

}  // namespace seq
