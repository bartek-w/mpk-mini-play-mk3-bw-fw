#include "seq/sample_bank.hpp"

#include <algorithm>
#include <cmath>
#include <cstring>
#include <new>

namespace seq {

namespace {

constexpr uint32_t kHeaderBytes = 32U;
constexpr uint32_t kInstrumentBytes = 40U;
constexpr uint32_t kZoneBytes = 40U;
constexpr uint32_t kSampleMetaBytes = 24U;

inline uint16_t read_u16_le(const uint8_t* p) noexcept {
    return static_cast<uint16_t>(p[0]) | (static_cast<uint16_t>(p[1]) << 8U);
}

inline int16_t read_i16_le(const uint8_t* p) noexcept {
    return static_cast<int16_t>(read_u16_le(p));
}

inline uint32_t read_u32_le(const uint8_t* p) noexcept {
    return static_cast<uint32_t>(p[0]) |
           (static_cast<uint32_t>(p[1]) << 8U) |
           (static_cast<uint32_t>(p[2]) << 16U) |
           (static_cast<uint32_t>(p[3]) << 24U);
}

inline float read_f32_le(const uint8_t* p) noexcept {
    const uint32_t bits = read_u32_le(p);
    float val = 0.0f;
    std::memcpy(&val, &bits, sizeof(float));
    return val;
}

inline float clamp_finite(float v, float lo, float hi, float fallback) noexcept {
    if (!std::isfinite(v)) return fallback;
    return std::max(lo, std::min(hi, v));
}

}  // namespace

std::unique_ptr<SampleBank> SampleBank::parse(const uint8_t* data, size_t size) noexcept {
    if (data == nullptr || size < kHeaderBytes) {
        return nullptr;
    }
    if (std::memcmp(data, "SBANK001", 8U) != 0) {
        return nullptr;
    }

    const uint32_t version = read_u32_le(data + 8U);
    const uint32_t num_instruments = read_u32_le(data + 12U);
    const uint32_t num_zones = read_u32_le(data + 16U);
    const uint32_t num_samples = read_u32_le(data + 20U);
    const uint32_t pcm_sample_count = read_u32_le(data + 24U);
    // bytes 28..31 are flags (reserved)

    if (version != 1U || num_instruments == 0U || num_instruments > 256U ||
        num_zones == 0U || num_zones > 65536U ||
        num_samples == 0U || num_samples > 65536U ||
        pcm_sample_count == 0U || pcm_sample_count > (64U * 1024U * 1024U)) {
        return nullptr;
    }

    const uint64_t inst_table_bytes = static_cast<uint64_t>(num_instruments) * kInstrumentBytes;
    const uint64_t zone_table_bytes = static_cast<uint64_t>(num_zones) * kZoneBytes;
    const uint64_t samp_table_bytes = static_cast<uint64_t>(num_samples) * kSampleMetaBytes;
    const uint64_t pcm_bytes = static_cast<uint64_t>(pcm_sample_count) * sizeof(int16_t);
    const uint64_t required_size = static_cast<uint64_t>(kHeaderBytes) +
                                   inst_table_bytes + zone_table_bytes + samp_table_bytes + pcm_bytes;
    if (required_size > static_cast<uint64_t>(size)) {
        return nullptr;
    }

    try {
        std::unique_ptr<SampleBank> bank(new (std::nothrow) SampleBank());
        if (!bank) {
            return nullptr;
        }
        bank->instruments_.resize(num_instruments);
        bank->zones_.resize(num_zones);
        bank->samples_.resize(num_samples);
        bank->pcm_.resize(pcm_sample_count);

        size_t off = kHeaderBytes;

        for (uint32_t i = 0U; i < num_instruments; ++i) {
            const uint8_t* p = data + off;
            SampleInstrument& inst = bank->instruments_[i];
            inst.id = read_u32_le(p + 0U);
            inst.zone_offset = read_u32_le(p + 4U);
            inst.zone_count = read_u32_le(p + 8U);
            inst.is_drum = (p[12] != 0U);
            std::memcpy(inst.name, p + 16U, sizeof(inst.name));
            inst.name[sizeof(inst.name) - 1U] = '\0';

            if (static_cast<uint64_t>(inst.zone_offset) + static_cast<uint64_t>(inst.zone_count) > num_zones) {
                return nullptr;
            }
            off += kInstrumentBytes;
        }

        for (uint32_t i = 0U; i < num_zones; ++i) {
            const uint8_t* p = data + off;
            SampleZone& z = bank->zones_[i];
            z.sample_index = read_u16_le(p + 0U);
            if (z.sample_index >= num_samples) {
                return nullptr;
            }
            z.key_lo = p[2];
            z.key_hi = p[3];
            if (z.key_lo > z.key_hi) {
                std::swap(z.key_lo, z.key_hi);
            }
            z.vel_lo = p[4];
            z.vel_hi = p[5];
            if (z.vel_lo > z.vel_hi) {
                std::swap(z.vel_lo, z.vel_hi);
            }
            z.root_key = std::min<uint8_t>(p[6], 127U);
            z.loop_mode = p[7];
            z.tune_cents = read_i16_le(p + 8U);
            z.pan_tenths = static_cast<int16_t>(std::clamp<int>(read_i16_le(p + 10U), -500, 500));
            z.gain_linear = clamp_finite(read_f32_le(p + 12U), 0.05f, 4.0f, 1.0f);
            z.attack_s = clamp_finite(read_f32_le(p + 16U), 0.001f, 10.0f, 0.002f);
            z.decay_s = clamp_finite(read_f32_le(p + 20U), 0.01f, 30.0f, 1.0f);
            z.sustain_lvl = clamp_finite(read_f32_le(p + 24U), 0.0f, 1.0f, 1.0f);
            z.release_s = clamp_finite(read_f32_le(p + 28U), 0.01f, 10.0f, 0.25f);
            z.filter_fc_hz = clamp_finite(read_f32_le(p + 32U), 80.0f, 20000.0f, 18000.0f);
            z.exclusive_class = p[36];
            off += kZoneBytes;
        }

        for (uint32_t i = 0U; i < num_samples; ++i) {
            const uint8_t* p = data + off;
            SampleMeta& sm = bank->samples_[i];
            sm.pcm_offset = read_u32_le(p + 0U);
            sm.length = read_u32_le(p + 4U);
            sm.loop_start = read_u32_le(p + 8U);
            sm.loop_end = read_u32_le(p + 12U);
            sm.sample_rate = std::clamp<uint32_t>(read_u32_le(p + 16U), 8000U, 192000U);

            if (sm.length == 0U ||
                static_cast<uint64_t>(sm.pcm_offset) + static_cast<uint64_t>(sm.length) > pcm_sample_count) {
                return nullptr;
            }
            if (sm.loop_end > 0U) {
                if (sm.loop_start >= sm.loop_end || sm.loop_end > sm.length) {
                    return nullptr;
                }
            }
            off += kSampleMetaBytes;
        }

        // Convert little-endian PCM int16 samples portably
        const uint8_t* pcm_src = data + off;
        for (uint32_t i = 0U; i < pcm_sample_count; ++i) {
            bank->pcm_[i] = read_i16_le(pcm_src + static_cast<size_t>(i) * 2U);
        }

        return bank;
    } catch (...) {
        return nullptr;
    }
}

size_t SampleBank::total_ram_bytes() const noexcept {
    return sizeof(*this) +
           instruments_.capacity() * sizeof(SampleInstrument) +
           zones_.capacity() * sizeof(SampleZone) +
           samples_.capacity() * sizeof(SampleMeta) +
           pcm_.capacity() * sizeof(int16_t);
}

const SampleInstrument* SampleBank::instrument(uint32_t inst_id) const noexcept {
    if (inst_id < instruments_.size() && instruments_[inst_id].id == inst_id) {
        return &instruments_[inst_id];
    }
    for (const auto& inst : instruments_) {
        if (inst.id == inst_id) {
            return &inst;
        }
    }
    return nullptr;
}

const SampleZone* SampleBank::find_zone(uint32_t inst_id, uint8_t note, uint8_t vel) const noexcept {
    const SampleInstrument* inst = instrument(inst_id);
    if (inst == nullptr || inst->zone_count == 0U) {
        return nullptr;
    }

    const uint32_t begin = inst->zone_offset;
    const uint32_t end = begin + inst->zone_count;

    uint8_t query_note = note;
    if (inst->is_drum && (note < 35U || note > 81U)) {
        // Wrap Arturia Spark / custom drum triggers into core GM drum notes 36..51
        const uint8_t slot = (note >= 60U) ? static_cast<uint8_t>((note - 60U) & 0x0FU)
                                           : static_cast<uint8_t>(note & 0x0FU);
        static constexpr uint8_t kSparkToGm[16] = {
            36U, 37U, 38U, 39U, 40U, 41U, 42U, 43U,
            44U, 45U, 46U, 47U, 48U, 49U, 50U, 51U,
        };
        query_note = kSparkToGm[slot];
    }

    // 1. Exact key + velocity match
    for (uint32_t i = begin; i < end; ++i) {
        const SampleZone& z = zones_[i];
        if (query_note >= z.key_lo && query_note <= z.key_hi &&
            vel >= z.vel_lo && vel <= z.vel_hi) {
            return &z;
        }
    }

    // 2. Key match with closest velocity distance
    const SampleZone* best_vel_zone = nullptr;
    int best_vel_dist = 1000;
    for (uint32_t i = begin; i < end; ++i) {
        const SampleZone& z = zones_[i];
        if (query_note >= z.key_lo && query_note <= z.key_hi) {
            const int d = (vel < z.vel_lo) ? (z.vel_lo - vel) : ((vel > z.vel_hi) ? (vel - z.vel_hi) : 0);
            if (d < best_vel_dist) {
                best_vel_dist = d;
                best_vel_zone = &z;
            }
        }
    }
    if (best_vel_zone != nullptr) {
        return best_vel_zone;
    }

    // 3. Nearest key fallback (ensures high keys 109..127 on piano/celesta remain playable)
    const SampleZone* nearest = &zones_[begin];
    int best_key_dist = 1000;
    for (uint32_t i = begin; i < end; ++i) {
        const SampleZone& z = zones_[i];
        const int d = (query_note < z.key_lo) ? (z.key_lo - query_note)
                                              : ((query_note > z.key_hi) ? (query_note - z.key_hi) : 0);
        if (d < best_key_dist) {
            best_key_dist = d;
            nearest = &z;
        }
    }
    return nearest;
}

}  // namespace seq
