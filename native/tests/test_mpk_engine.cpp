#include "mpk/mpk_engine.hpp"

#include <algorithm>
#include <array>
#include <cmath>
#include <cstdint>
#include <cstring>
#include <fstream>
#include <iostream>
#include <sstream>
#include <stdexcept>
#include <string>
#include <vector>

namespace {

using namespace mpk;

struct AssertFailure : std::runtime_error {
    using std::runtime_error::runtime_error;
};

#define CHECK(cond)                                                                                \
    do {                                                                                           \
        if (!(cond)) {                                                                             \
            std::ostringstream _oss;                                                               \
            _oss << __FILE__ << ":" << __LINE__ << " CHECK FAILED: " #cond;                       \
            throw AssertFailure(_oss.str());                                                       \
        }                                                                                          \
    } while (0)

struct AudioMetrics {
    double rms = 0.0;
    float peak = 0.0f;
    bool all_finite = true;
};

AudioMetrics render_ms(MpkPlayEngine& eng, double ms, uint32_t sample_rate = 48000U) {
    constexpr uint32_t kBlockFrames = 192U;  // 4 ms @ 48 kHz
    const uint32_t total_frames = static_cast<uint32_t>(std::llround((ms * sample_rate) / 1000.0));
    std::array<float, kBlockFrames * 2U> buf{};
    double sum_sq = 0.0;
    size_t samples = 0U;
    float peak = 0.0f;
    bool finite = true;

    uint32_t done = 0U;
    while (done < total_frames) {
        const uint32_t n = std::min(kBlockFrames, total_frames - done);
        eng.process_audio(buf.data(), n);
        for (uint32_t i = 0U; i < n * 2U; ++i) {
            const float s = buf[i];
            if (!std::isfinite(s)) finite = false;
            const float a = std::fabs(s);
            if (a > peak) peak = a;
            sum_sq += static_cast<double>(s) * static_cast<double>(s);
        }
        samples += n * 2U;
        done += n;
    }

    const double rms = (samples > 0U) ? std::sqrt(sum_sq / static_cast<double>(samples)) : 0.0;
    return AudioMetrics{rms, peak, finite};
}

void sweep_knob_audio(MpkPlayEngine& eng, uint8_t idx, float target_norm) {
    eng.queue_knob(idx, 0.0f);
    render_ms(eng, 12.0);
    eng.queue_knob(idx, 1.0f);
    render_ms(eng, 12.0);
    for (int i = 1; i <= 4; ++i) {
        const float frac = 1.0f - (1.0f - target_norm) * (static_cast<float>(i) / 4.0f);
        eng.queue_knob(idx, frac);
        render_ms(eng, 8.0);
    }
}

}  // namespace

int main() {
    const std::string fw_path = default_firmware_path();
    const MpkFirmwareImage fw = load_mpk_firmware_file(fw_path);

    MpkPlayEngine eng(fw, 48000U, true);
    eng.boot(true);

    const auto boot_snap = eng.read_fast_snapshot();
    CHECK(!boot_snap.faulted);
    CHECK(!boot_snap.amp_muted);
    CHECK(boot_snap.sam2635_reset_n);
    CHECK(std::strncmp(boot_snap.active_preset_name.data(), "FAV: MPC", 8U) == 0);
    CHECK(boot_snap.transport_kind == seq::TransportKind::BUILT_IN_SYNTH);
    CHECK(boot_snap.transport_status == seq::TransportStatus::CONNECTED);

    // 1. Keybed -> SAM2635 -> BuiltInSynth audio rendering & active voice telemetry
    eng.queue_key(0U, 110U, true);
    const auto key_audio = render_ms(eng, 100.0);
    CHECK(key_audio.all_finite);
    CHECK(key_audio.rms > 0.01);
    const auto key_snap = eng.read_fast_snapshot();
    CHECK(key_snap.active_voices > 0U);
    CHECK(key_snap.last_active_note[0] == 48);
    CHECK(key_snap.sam2635_midi_events > 0ULL);
    eng.queue_key(0U, 0U, false);
    render_ms(eng, 200.0);

    // 2. Drum Pad -> Ch 9 drum synthesis
    eng.queue_pad(0U, 0.85f, true);
    const auto pad_audio = render_ms(eng, 100.0);
    CHECK(pad_audio.all_finite);
    CHECK(pad_audio.rms > 0.01);
    const auto pad_snap = eng.read_fast_snapshot();
    CHECK(pad_snap.last_active_note[9] >= 0);
    eng.queue_pad(0U, 0.0f, false);
    render_ms(eng, 200.0);

    // 3. Encoder voice browse increments live_voice + active_gm_prog + OLED generation
    const uint64_t oled_gen_before = eng.read_fast_snapshot().oled_generation;
    eng.queue_encoder_turn(2);
    render_ms(eng, 160.0);
    const auto enc_snap = eng.read_fast_snapshot();
    CHECK(enc_snap.live_voice == 2U);
    CHECK(enc_snap.active_gm_prog == 2U);
    CHECK(enc_snap.oled_generation > oled_gen_before);

    // 4. Knob Bank B K3/K4 -> SAM2635 NRPN 2-band EQ
    eng.queue_tap_button(MpkButton::KNOB_BANK, 18.0);
    render_ms(eng, 24.0);
    sweep_knob_audio(eng, 2U, 0.90f);
    sweep_knob_audio(eng, 3U, 0.10f);
    const auto eq_snap = eng.read_fast_snapshot();
    CHECK(std::fabs(eq_snap.eq_low_norm - 0.5f) > 0.1f);
    CHECK(std::fabs(eq_snap.eq_high_norm - 0.5f) > 0.1f);
    eng.queue_key(4U, 100U, true);
    const auto eq_audio = render_ms(eng, 60.0);
    CHECK(eq_audio.all_finite && eq_audio.peak < 2.0f && eq_audio.rms > 0.005);
    eng.queue_key(4U, 0U, false);
    render_ms(eng, 120.0);

    // 5. Internal Sounds OFF -> amp_muted == true and audio ramps cleanly to silence
    eng.queue_tap_button(MpkButton::INTERNAL_SOUNDS, 18.0);
    render_ms(eng, 40.0);
    CHECK(eng.read_fast_snapshot().amp_muted);
    eng.queue_key(0U, 110U, true);
    render_ms(eng, 24.0);
    const auto muted_audio = render_ms(eng, 32.0);
    CHECK(muted_audio.all_finite);
    CHECK(muted_audio.peak < 1.0e-4f);
    eng.queue_key(0U, 0U, false);
    render_ms(eng, 40.0);

    // 6. Switch to USB MIDI peripheral stub transport -> PREVIEW_STUB & dropped_count++
    eng.queue_set_transport(seq::TransportKind::USB_MIDI_STUB);
    render_ms(eng, 12.0);
    const auto stub_snap = eng.read_fast_snapshot();
    CHECK(stub_snap.transport_kind == seq::TransportKind::USB_MIDI_STUB);
    CHECK(stub_snap.transport_status == seq::TransportStatus::PREVIEW_STUB);
    const uint64_t dropped_before = eng.usb_stub_transport().dropped_count();
    eng.queue_key(7U, 100U, true);
    const auto stub_audio = render_ms(eng, 40.0);
    CHECK(stub_audio.peak < 1.0e-4f);
    CHECK(eng.usb_stub_transport().dropped_count() > dropped_before);
    eng.queue_key(7U, 0U, false);
    render_ms(eng, 40.0);

    // 7. Restore BUILT_IN_SYNTH + INTERNAL_SOUNDS + test channel slot config override & audition
    eng.queue_set_transport(seq::TransportKind::BUILT_IN_SYNTH);
    eng.queue_tap_button(MpkButton::INTERNAL_SOUNDS, 18.0);
    render_ms(eng, 40.0);
    CHECK(!eng.read_fast_snapshot().amp_muted);

    seq::SynthChannelSlotConfig slot{};
    slot.synth_engine = static_cast<uint8_t>(seq::SynthEngineType::SUPERSAW);
    slot.preset_index = 14U;
    slot.volume = 0.90f;
    slot.pan = -0.60f;
    eng.queue_set_channel_slot_config(0U, slot);
    const uint8_t aud_on[3] = {0x90U, 60U, 105U};
    eng.queue_synth_audition_midi(aud_on, sizeof(aud_on));
    const auto slot_audio = render_ms(eng, 60.0);
    CHECK(slot_audio.all_finite && slot_audio.rms > 0.01);
    eng.queue_set_channel_muted(0U, true);
    render_ms(eng, 6.0);
    CHECK(eng.synth().channel_synth_engine(0U) == seq::SynthEngineType::SUPERSAW);
    CHECK(eng.synth().channel_muted(0U));
    eng.queue_clear_bridge_overrides();
    render_ms(eng, 12.0);
    CHECK(eng.read_fast_snapshot().active_gm_prog == 2U);
    CHECK(eng.synth().channel_synth_engine(0U) == seq::SynthEngineType::PRESET_LEGACY);
    CHECK(!eng.synth().channel_muted(0U));
    CHECK(std::abs(eng.synth().channel_volume(0U) - 0.85f) < 1.0e-4f);
    CHECK(std::abs(eng.synth().channel_pan(0U)) < 1.0e-4f);
    eng.queue_synth_all_sound_off();
    render_ms(eng, 40.0);

    // 8. SysEx 0x64 write + export_nvram() cold-reboot persistence inside MpkPlayEngine
    const std::vector<uint8_t> read00 = {0xF0, 0x47, 0x7F, 0x50, 0x66, 0x00, 0x01, 0x00, 0xF7};
    (void)eng.drain_monitor_events();
    CHECK(eng.queue_usb_sysex_in(read00.data(), read00.size()));
    render_ms(eng, 20.0);

    // Construct a fresh 215-byte payload starting from board active preset bytes and write Slot 1 (0x02)
    std::array<uint8_t, MPK_PRESET_BYTES> p{};
    {
        // Safe host check via USB read payload bytes from monitor ring or direct preset
        std::memcpy(p.data(), eng.read_fast_snapshot().active_preset_name.data(), 8U);
    }
    // Use board active preset baseline cleanly on another fresh board instance to form valid SysEx frame
    std::vector<uint8_t> valid_payload(215U, 0U);
    std::memcpy(valid_payload.data(), "FAV: ENGMOD", 11U);
    valid_payload[17] = 1U;
    valid_payload[205] = 42U;
    valid_payload[206] = 5U;
    std::vector<uint8_t> sysex_w = {0xF0, 0x47, 0x7F, 0x50, 0x64, 0x01, 0x58, 0x02};
    sysex_w.insert(sysex_w.end(), valid_payload.begin(), valid_payload.end());
    sysex_w.push_back(0xF7U);
    CHECK(eng.queue_usb_sysex_in(sysex_w.data(), sysex_w.size()));
    render_ms(eng, 40.0);
    const std::vector<uint8_t> nvram = eng.export_nvram();
    CHECK(eng.read_fast_snapshot().flash_erases > 0U || !nvram.empty());

    MpkPlayEngine eng2(fw, 48000U, true, &nvram);
    eng2.boot(true);
    eng2.queue_button(MpkButton::FAVORITES, true);
    render_ms(eng2, 20.0);
    eng2.queue_pad(1U, 0.8f, true);
    render_ms(eng2, 40.0);
    eng2.queue_pad(1U, 0.0f, false);
    eng2.queue_button(MpkButton::FAVORITES, false);
    render_ms(eng2, 40.0);

    const auto snap2 = eng2.read_fast_snapshot();
    CHECK(!snap2.faulted);
    CHECK(std::strncmp(snap2.active_preset_name.data(), "FAV: ENGMOD", 11U) == 0);
    CHECK(snap2.live_voice == 42U);
    CHECK(snap2.live_drum_kit == 5U);
    CHECK(snap2.active_gm_prog == 42U);

    const auto mon = eng2.drain_monitor_events();
    CHECK(!mon.empty());

    std::cout << "[PASS] mpk_engine_tests passed (peak_key_rms=" << key_audio.rms
              << ", sbank_bytes=" << boot_snap.sample_bank_bytes
              << ", mon_events=" << mon.size() << ").\n";
    return 0;
}
