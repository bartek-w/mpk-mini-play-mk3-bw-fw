#pragma once

#include <cstddef>
#include <cstdint>
#include <memory>
#include <vector>

namespace seq {

struct SampleMeta {
    uint32_t pcm_offset = 0U;
    uint32_t length = 0U;
    uint32_t loop_start = 0U;
    uint32_t loop_end = 0U;
    uint32_t sample_rate = 44100U;
};

struct SampleZone {
    uint16_t sample_index = 0U;
    uint8_t key_lo = 0U;
    uint8_t key_hi = 127U;
    uint8_t vel_lo = 0U;
    uint8_t vel_hi = 127U;
    uint8_t root_key = 60U;
    uint8_t loop_mode = 0U;
    uint8_t exclusive_class = 0U;
    int16_t tune_cents = 0;
    int16_t pan_tenths = 0;
    float gain_linear = 1.0f;
    float attack_s = 0.002f;
    float decay_s = 1.0f;
    float sustain_lvl = 1.0f;
    float release_s = 0.2f;
    float filter_fc_hz = 18000.0f;
};

struct SampleInstrument {
    uint32_t id = 0U;
    uint32_t zone_offset = 0U;
    uint32_t zone_count = 0U;
    bool is_drum = false;
    char name[24]{};
};

/// Immutable, RT-safe decoded container for an SBANK001 mono PCM instrument bank.
/// Parsed strictly off the audio thread via `parse()`; all query methods are `noexcept`,
/// allocation-free, and lock-free.
class SampleBank {
public:
    static std::unique_ptr<SampleBank> parse(const uint8_t* data, size_t size) noexcept;

    uint32_t instrument_count() const noexcept { return static_cast<uint32_t>(instruments_.size()); }
    uint32_t zone_count() const noexcept { return static_cast<uint32_t>(zones_.size()); }
    uint32_t sample_count() const noexcept { return static_cast<uint32_t>(samples_.size()); }
    size_t pcm_sample_count() const noexcept { return pcm_.size(); }
    size_t total_ram_bytes() const noexcept;

    const SampleInstrument* instrument(uint32_t inst_id) const noexcept;
    const SampleZone* find_zone(uint32_t inst_id, uint8_t note, uint8_t vel) const noexcept;

    const SampleMeta* sample_meta(uint16_t sample_index) const noexcept {
        return (sample_index < samples_.size()) ? &samples_[sample_index] : nullptr;
    }

    const int16_t* pcm_data() const noexcept {
        return pcm_.empty() ? nullptr : pcm_.data();
    }

private:
    SampleBank() noexcept = default;

    std::vector<SampleInstrument> instruments_;
    std::vector<SampleZone> zones_;
    std::vector<SampleMeta> samples_;
    std::vector<int16_t> pcm_;
};

}  // namespace seq
