#pragma once

#include "mpk/midi_codec.hpp"
#include "mpk/mpk_board.hpp"
#include "mpk/mpk_loader.hpp"

#include <algorithm>
#include <array>
#include <cstdint>
#include <cstring>
#include <iomanip>
#include <iostream>
#include <set>
#include <sstream>
#include <stdexcept>
#include <string>
#include <tuple>
#include <vector>

namespace mpk::testutil {

struct AssertFailure : std::runtime_error {
    using std::runtime_error::runtime_error;
};

#define MPK_CHECK(cond)                                                                            \
    do {                                                                                           \
        if (!(cond)) {                                                                             \
            std::ostringstream _oss;                                                               \
            _oss << __FILE__ << ":" << __LINE__ << " CHECK FAILED: " #cond;                       \
            throw ::mpk::testutil::AssertFailure(_oss.str());                                      \
        }                                                                                          \
    } while (0)

inline bool contains_exact(
    const std::vector<std::vector<uint8_t>>& msgs,
    const std::vector<uint8_t>& needle) {
    return std::find(msgs.begin(), msgs.end(), needle) != msgs.end();
}

inline uint16_t read_sram_u16(MpkPlayBoard& b, uint32_t addr) {
    return b.core().mem_read16(addr);
}

inline std::vector<std::tuple<uint8_t, uint8_t, uint8_t>> collect_nrpns_ch0(
    const std::vector<std::vector<uint8_t>>& msgs) {
    std::vector<std::tuple<uint8_t, uint8_t, uint8_t>> out;
    int msb = -1;
    int lsb = -1;
    for (const auto& m : msgs) {
        if (m.size() == 3U && m[0] == 0xB0U) {
            if (m[1] == 99U) msb = m[2];
            else if (m[1] == 98U) lsb = m[2];
            else if (m[1] == 6U && msb >= 0 && lsb >= 0) {
                out.emplace_back(static_cast<uint8_t>(msb), static_cast<uint8_t>(lsb), m[2]);
            }
        }
    }
    return out;
}

inline std::vector<std::vector<uint8_t>> drain_sysex_msgs(MpkPlayBoard& b) {
    std::vector<std::vector<uint8_t>> out;
    for (const auto& m : b.drain_usb_midi()) {
        if (m.size() >= 2U && m.front() == 0xF0U && m.back() == 0xF7U) {
            out.push_back(m);
        }
    }
    return out;
}

inline std::array<uint8_t, 32> make_c2_pkt(uint32_t off, const uint8_t* data16, uint8_t seq) {
    std::array<uint8_t, 32> pkt{};
    pkt[0] = 0x55U;
    pkt[1] = 0x4FU;
    pkt[2] = 0xC2U;
    pkt[3] = static_cast<uint8_t>((off >> 24U) & 0xFFU);
    pkt[4] = static_cast<uint8_t>((off >> 16U) & 0xFFU);
    pkt[5] = static_cast<uint8_t>((off >> 8U) & 0xFFU);
    pkt[6] = static_cast<uint8_t>(off & 0xFFU);
    pkt[7] = 0x00U;
    pkt[8] = static_cast<uint8_t>(seq & 0x3FU);
    uint16_t sum16 = 0U;
    for (size_t i = 0U; i < 16U; ++i) {
        pkt[9U + i] = data16[i];
        sum16 = static_cast<uint16_t>(sum16 + data16[i]);
    }
    pkt[30] = static_cast<uint8_t>((sum16 >> 8U) & 0xFFU);
    pkt[31] = static_cast<uint8_t>(sum16 & 0xFFU);
    return pkt;
}

inline std::vector<std::array<uint8_t, 32>> send_bl_cmd(
    MpkPlayBoard& b,
    const std::array<uint8_t, 32>& pkt,
    double wait_ms = 2.0) {
    (void)b.drain_hid_replies();
    b.send_raw_hid_report(pkt.data(), pkt.size(), wait_ms);
    return b.drain_hid_replies();
}

inline void assert_device_inquiry_version(MpkPlayBoard& b, const MpkFirmwareImage& fw) {
    b.drain_usb_midi();
    const std::vector<uint8_t> dev_inq = {0xF0, 0x7E, 0x7F, 0x06, 0x01, 0xF7};
    b.send_sysex(dev_inq.data(), dev_inq.size());
    const auto reps = drain_sysex_msgs(b);
    MPK_CHECK(reps.size() == 1U);
    MPK_CHECK(reps[0].size() == 35U);
    MPK_CHECK((std::vector<uint8_t>(reps[0].begin(), reps[0].begin() + 9) ==
               std::vector<uint8_t>{0xF0, 0x7E, 0x7F, 0x06, 0x02, 0x47, 0x50, 0x00, 0x19}));
    MPK_CHECK(reps[0][9] == ((fw.version_maj >> 4U) & 0x0FU));
    MPK_CHECK(reps[0][10] == (fw.version_maj & 0x0FU));
    MPK_CHECK(reps[0][11] == ((fw.version_min >> 4U) & 0x0FU));
    MPK_CHECK(reps[0][12] == (fw.version_min & 0x0FU));
    MPK_CHECK(std::memcmp(reps[0].data() + 18U, "A00000000000001", 15U) == 0);
    MPK_CHECK(reps[0][34] == 0xF7U);
}

inline void flash_image_via_hid_cuj(
    MpkPlayBoard& b,
    const std::vector<uint8_t>& img,
    bool test_negative_and_mid_reset,
    bool allow_prior_sentinel_erase = false) {
    MPK_CHECK(img.size() == MPK_FLASH_SIZE);
    MPK_CHECK(b.in_bootloader());

    const auto nvm_before_c1 = b.snapshot_nvram();
    const uint32_t erases_before = b.flash_erases();
    std::array<uint8_t, 32> c1{};
    c1[0] = 0x55U;
    c1[1] = 0x4FU;
    c1[2] = 0xC1U;
    auto reps = send_bl_cmd(b, c1, 10.0);
    MPK_CHECK(reps.size() == 1U && reps[0][0] == 0x55U && reps[0][1] == 0x49U && reps[0][2] == 0xF1U);
    MPK_CHECK(b.flash_erases() - erases_before == 95U);
    MPK_CHECK(b.min_flash_erased_addr() >= MPK_BL_PROTECTED_END);
    MPK_CHECK(!b.bootloader_region_touched());
    const auto nvm_after_c1 = b.snapshot_nvram();
    MPK_CHECK(std::memcmp(
                  nvm_before_c1.data(),
                  nvm_after_c1.data(),
                  MPK_NVM_ERASED_END - MPK_NVM_START) == 0);

    if (test_negative_and_mid_reset) {
        auto bad_crc = make_c2_pkt(0x0A000U, img.data() + 0x0A000U, 0U);
        bad_crc[31] ^= 0x01U;
        reps = send_bl_cmd(b, bad_crc);
        MPK_CHECK(reps.size() == 1U && reps[0][2] == 0xE2U);

        auto oob_pkt = make_c2_pkt(0x20000U, img.data() + 0x1FFF0U, 1U);
        reps = send_bl_cmd(b, oob_pkt);
        MPK_CHECK(reps.size() == 1U && reps[0][2] == 0xE2U);

        const auto flash_before_bl_pkt = b.snapshot_flash();
        auto bl_pkt = make_c2_pkt(0x00000U, img.data(), 2U);
        reps = send_bl_cmd(b, bl_pkt);
        MPK_CHECK(reps.size() == 1U && reps[0][2] == 0xF2U);
        MPK_CHECK(!b.bootloader_region_touched());
        MPK_CHECK(std::memcmp(flash_before_bl_pkt.data(), b.snapshot_flash().data(), 0x5000U) == 0);
    }

    uint8_t seq = 0U;
    for (uint32_t off = 0x05000U; off < 0x1CBF0U; off += 16U) {
        reps = send_bl_cmd(b, make_c2_pkt(off, img.data() + off, seq++));
        MPK_CHECK(reps.size() == 1U && reps[0][2] == 0xF2U);
    }
    for (uint32_t off = 0x1F800U; off < 0x20000U; off += 16U) {
        reps = send_bl_cmd(b, make_c2_pkt(off, img.data() + off, seq++));
        MPK_CHECK(reps.size() == 1U && reps[0][2] == 0xF2U);
    }

    if (test_negative_and_mid_reset) {
        MPK_CHECK(b.boot_from_bootloader());
        MPK_CHECK(b.in_bootloader());
        MPK_CHECK(!b.booted());
    }

    reps = send_bl_cmd(b, make_c2_pkt(0x1CBF0U, img.data() + 0x1CBF0U, seq++));
    MPK_CHECK(reps.size() == 1U && reps[0][2] == 0xF2U);

    std::array<uint8_t, 32> c4{};
    c4[0] = 0x55U;
    c4[1] = 0x4FU;
    c4[2] = 0xC4U;
    reps = send_bl_cmd(b, c4);
    MPK_CHECK(reps.size() == 1U && reps[0][2] == 0xF4U);
    MPK_CHECK(reps[0][3] == img[0x1FFF6U]);
    MPK_CHECK(reps[0][4] == img[0x1FFF7U]);
    MPK_CHECK(reps[0][31] == 0x02U);

    const uint32_t resets_before = b.sysreset_count();
    std::array<uint8_t, 32> c3{};
    c3[0] = 0x55U;
    c3[1] = 0x4FU;
    c3[2] = 0xC3U;
    reps = send_bl_cmd(b, c3, 1200.0);
    MPK_CHECK(reps.size() == 1U && reps[0][2] == 0xF3U);
    MPK_CHECK(b.sysreset_count() == resets_before + 1U);
    MPK_CHECK(!b.in_bootloader());
    MPK_CHECK(b.booted());
    MPK_CHECK(!b.has_fault());
    MPK_CHECK(!b.bootloader_region_touched());
    MPK_CHECK(!b.usd_region_touched());
    MPK_CHECK(allow_prior_sentinel_erase || !b.app_code_region_touched());
    MPK_CHECK(b.min_flash_written_addr() >= MPK_BL_PROTECTED_END);
}

inline constexpr uint32_t kMinStackMarginBytes = 1024U;

struct CujStackSample {
    std::string label;
    StackUsage usage{};
};

class CujStackTracker {
public:
    static CujStackTracker& instance() {
        static CujStackTracker inst;
        return inst;
    }

    void reset() {
        samples_.clear();
        active_label_.clear();
        active_peak_ = StackUsage{};
        active_has_sample_ = false;
        overall_peak_ = CujStackSample{};
        has_overall_ = false;
        boards_measured_ = 0U;
    }

    void begin_case(const std::string& label) {
        active_label_ = label;
        active_peak_ = StackUsage{};
        active_has_sample_ = false;
    }

    void record(const StackUsage& u) {
        ++boards_measured_;
        if (!active_has_sample_ || u.peak_bytes > active_peak_.peak_bytes) {
            active_peak_ = u;
            active_has_sample_ = true;
        }
        if (!has_overall_ || u.peak_bytes > overall_peak_.usage.peak_bytes) {
            overall_peak_ = CujStackSample{active_label_.empty() ? "<unnamed>" : active_label_, u};
            has_overall_ = true;
        }
    }

    bool active_has_sample() const noexcept { return active_has_sample_; }

    StackUsage end_case() {
        if (active_has_sample_) {
            samples_.push_back(CujStackSample{active_label_, active_peak_});
        }
        const StackUsage out = active_peak_;
        active_label_.clear();
        active_has_sample_ = false;
        return out;
    }

    bool has_overall() const noexcept { return has_overall_; }
    const CujStackSample& overall_peak() const noexcept { return overall_peak_; }
    uint32_t boards_measured() const noexcept { return boards_measured_; }

    void print_summary(std::ostream& os, uint32_t min_margin_bytes = kMinStackMarginBytes) const {
        if (!has_overall_) {
            return;
        }
        const auto& top = overall_peak_.usage;
        const double pct = (top.stack_size > 0U)
                               ? (100.0 * static_cast<double>(top.peak_bytes) / static_cast<double>(top.stack_size))
                               : 0.0;
        os << "=== STACK USAGE SUMMARY (" << boards_measured_ << " board runs across " << samples_.size()
           << " CUJs) ===\n";
        os << "  Top Peak:     " << top.peak_bytes << " B / " << top.stack_size << " B (" << std::fixed
           << std::setprecision(1) << pct << "%)"
           << "  [SP peak=" << top.sp_peak_bytes << " B, canary=" << top.canary_touched_bytes << " B]\n";
        os << "  Deepest CUJ:  " << overall_peak_.label << "\n";
        os << "  Lowest SP:    0x" << std::hex << std::uppercase << std::setfill('0') << std::setw(8) << top.sp_min
           << " @ PC=0x" << std::setw(8) << top.sp_min_pc << " (stack range 0x" << std::setw(8) << top.stack_base
           << "..0x" << std::setw(8) << top.stack_top << ")" << std::dec << std::setfill(' ') << "\n";
        os << "  Free Margin:  " << top.free_margin_bytes << " B (min required >= " << min_margin_bytes << " B) -> "
           << ((!top.overflowed && top.free_margin_bytes >= min_margin_bytes) ? "PASS" : "FAIL") << "\n";

        if (samples_.size() > 1U) {
            std::vector<CujStackSample> sorted = samples_;
            std::stable_sort(
                sorted.begin(),
                sorted.end(),
                [](const CujStackSample& a, const CujStackSample& b) {
                    return a.usage.peak_bytes > b.usage.peak_bytes;
                });
            const size_t n = std::min<size_t>(5U, sorted.size());
            os << "  Top " << n << " CUJs:\n";
            for (size_t i = 0U; i < n; ++i) {
                const auto& s = sorted[i];
                os << "    " << (i + 1U) << ". " << s.label << ": peak=" << s.usage.peak_bytes << " B"
                   << " (SP=" << s.usage.sp_peak_bytes << " B, canary=" << s.usage.canary_touched_bytes
                   << " B, margin=" << s.usage.free_margin_bytes << " B, PC=0x" << std::hex << std::uppercase
                   << std::setfill('0') << std::setw(8) << s.usage.sp_min_pc << std::dec << std::setfill(' ')
                   << ")\n";
            }
        }
    }

private:
    std::vector<CujStackSample> samples_;
    std::string active_label_;
    StackUsage active_peak_{};
    bool active_has_sample_ = false;
    CujStackSample overall_peak_{};
    bool has_overall_ = false;
    uint32_t boards_measured_ = 0U;
};

inline StackUsage assert_app_stack_safety(
    const MpkPlayBoard& b,
    uint32_t min_margin_bytes = kMinStackMarginBytes) {
    const StackUsage u = b.app_stack_usage();
    MPK_CHECK(u.canary_armed);
    MPK_CHECK(u.stack_top == MPK_APP_STACK_TOP);
    MPK_CHECK(u.stack_size == MPK_APP_STACK_SIZE);
    MPK_CHECK(u.peak_bytes > 0U);
    if (u.overflowed || u.free_margin_bytes < min_margin_bytes) {
        std::ostringstream oss;
        oss << "STACK SAFETY FAILURE: peak=" << u.peak_bytes << " B / " << u.stack_size
            << " B (SP_peak=" << u.sp_peak_bytes << " B, canary=" << u.canary_touched_bytes
            << " B, sp_min=0x" << std::hex << std::uppercase << u.sp_min
            << ", pc=0x" << u.sp_min_pc << std::dec
            << ", margin=" << u.free_margin_bytes << " B < required " << min_margin_bytes
            << " B, overflowed=" << (u.overflowed ? "true" : "false") << ")";
        throw AssertFailure(oss.str());
    }
    CujStackTracker::instance().record(u);
    return u;
}

inline void assert_app_runtime_flash_safety(const MpkPlayBoard& b, const MpkFirmwareImage& fw) {
    MPK_CHECK(!b.has_fault());
    MPK_CHECK(!b.bootloader_region_touched());
    MPK_CHECK(!b.usd_region_touched());
    MPK_CHECK(!b.app_code_region_touched());
    MPK_CHECK(b.min_flash_erased_addr() >= MPK_NVM_START);
    MPK_CHECK(b.min_flash_written_addr() >= MPK_NVM_START);
    const auto flash = b.snapshot_flash();
    MPK_CHECK(flash.size() == MPK_FLASH_SIZE && fw.flash_bytes.size() == MPK_FLASH_SIZE);
    MPK_CHECK(std::memcmp(flash.data(), fw.flash_bytes.data(), 0x0A000U) == 0);
    MPK_CHECK(std::memcmp(flash.data() + 0x1CBFEU, fw.flash_bytes.data() + 0x1CBFEU, 0x2U) == 0);
    MPK_CHECK(std::memcmp(flash.data() + 0x1FFF0U, fw.flash_bytes.data() + 0x1FFF0U, 0x6U) == 0);
    MPK_CHECK(std::memcmp(flash.data() + 0x1FFF8U, fw.flash_bytes.data() + 0x1FFF8U, 0x6U) == 0);
    assert_app_stack_safety(b);
}

inline void cuj_boot_usb_connected(MpkPlayBoard& b) {
    MPK_CHECK(b.sam2635_reset_n());
    MPK_CHECK(b.amp_muted());
    MPK_CHECK(b.read_sram_u8(0x2000'0546U) == 3U);
    MPK_CHECK(b.oled().vram() == b.oled_ram_framebuffer());
    MPK_CHECK(b.oled().display_on());
    MPK_CHECK(b.oled().lit_count() > 80);

    const auto preset = b.active_preset_bytes();
    MPK_CHECK(std::memcmp(preset.data(), "FAV: MPC", 8U) == 0);
    MPK_CHECK(preset[205] == 0U);
    MPK_CHECK(preset[206] == 2U);
    MPK_CHECK(read_sram_u16(b, 0x2000'3DE8U) == 120U);

    MPK_CHECK(b.led_level(LED_PAD_BANK_A) == 32);
    MPK_CHECK(b.led_level(LED_PAD_BANK_B) == 0);
    MPK_CHECK(b.led_level(LED_KNOB_BANK_A) == 32);
    MPK_CHECK(b.led_level(LED_KNOB_BANK_B) == 0);
    MPK_CHECK(b.led_level(LED_KEYS) == 32);
    MPK_CHECK(b.led_level(LED_INTERNAL_SOUNDS) == 4);

    const auto sam = b.drain_sam2635_midi();
    MPK_CHECK(contains_exact(sam, {0xF0, 0x00, 0x20, 0x00, 0x00, 0x00, 0x12, 0x33, 0x77, 0x12, 0x00, 0x00, 0x07, 0x09, 0x00, 0xF7}));
    MPK_CHECK(contains_exact(sam, {0xF0, 0x7F, 0x7F, 0x04, 0x01, 0x00, 0x7F, 0xF7}));
    const uint8_t boot_cc7 = ((b.fw_hook_flags() & MPK_HOOK_FLAG_V31_LOOPER) != 0U) ? 100U : 0x7FU;
    MPK_CHECK(contains_exact(sam, {0xB0, 0x07, boot_cc7}));
    MPK_CHECK(contains_exact(sam, {0xB9, 0x07, boot_cc7}));
    MPK_CHECK(contains_exact(sam, {0xC9, 0x10}));

    (void)b.drain_hid_replies();
    b.send_hid_probe(0xC4U);
    const auto hid = b.drain_hid_replies();
    MPK_CHECK(hid.size() == 1U);
    MPK_CHECK(hid[0][0] == 0x55U && hid[0][1] == 0x49U && hid[0][2] == 0xE4U);
}

inline void cuj_standalone_auto_enables(const MpkFirmwareImage& fw) {
    MpkPlayBoard b(fw, false);
    b.boot();
    b.drain_sam2635_midi();

    MPK_CHECK(b.amp_muted());
    MPK_CHECK(b.led_level(LED_INTERNAL_SOUNDS) == 4);

    b.step_ms(1100.0);
    MPK_CHECK(!b.amp_muted());
    MPK_CHECK(b.led_level(LED_INTERNAL_SOUNDS) == 32);
    const auto sam = b.drain_sam2635_midi();
    MPK_CHECK(contains_exact(sam, {0xC0, 0x00}));
    MPK_CHECK(contains_exact(sam, {0xC9, 0x00}));
    assert_app_runtime_flash_safety(b, fw);
}

inline void cuj_low_battery_shutdown(const MpkFirmwareImage& fw) {
    MpkPlayBoard b(fw, true);
    b.boot();
    b.button_tap(MpkButton::INTERNAL_SOUNDS);
    MPK_CHECK(!b.amp_muted());
    MPK_CHECK(b.sam2635_reset_n());

    b.set_battery_adc(0x0800U, 130.0);
    MPK_CHECK(b.amp_muted());
    MPK_CHECK(b.led_level(LED_INTERNAL_SOUNDS) == 0);
    b.step_ms(230.0);
    MPK_CHECK(!b.sam2635_reset_n());
    assert_app_runtime_flash_safety(b, fw);
}

inline void cuj_keybed_velocity_octaves_and_sustain(const MpkFirmwareImage& fw) {
    MpkPlayBoard b(fw, true);
    b.boot();
    b.drain_usb_midi();

    b.key_tap(0U, 28U);
    b.key_tap(0U, 120U);
    b.key_tap(24U, 95U);

    std::vector<std::vector<uint8_t>> note_ons;
    for (const auto& m : b.drain_usb_midi()) {
        if (m.size() == 3U && (m[0] & 0xF0U) == 0x90U && m[2] > 0U) {
            note_ons.push_back(m);
        }
    }
    MPK_CHECK(note_ons.size() == 3U);
    MPK_CHECK(note_ons[0][1] == 48U && note_ons[1][1] == 48U && note_ons[2][1] == 72U);
    MPK_CHECK(note_ons[1][2] > note_ons[0][2] + 40U);

    b.button_tap(MpkButton::OCT_PLUS);
    b.step_ms(280.0);
    MPK_CHECK(b.led_level(LED_OCT_PLUS) > 8);
    b.key_tap(0U, 90U);
    uint8_t last_note = 0U;
    for (const auto& m : b.drain_usb_midi()) {
        if (m.size() == 3U && (m[0] & 0xF0U) == 0x90U && m[2] > 0U) last_note = m[1];
    }
    MPK_CHECK(last_note == 60U);

    b.button_tap(MpkButton::OCT_MINUS);
    b.button_tap(MpkButton::OCT_MINUS);
    b.step_ms(550.0);
    MPK_CHECK(b.led_level(LED_OCT_MINUS) > 8);
    MPK_CHECK(b.led_level(LED_OCT_PLUS) == 4);
    b.key_tap(0U, 90U);
    for (const auto& m : b.drain_usb_midi()) {
        if (m.size() == 3U && (m[0] & 0xF0U) == 0x90U && m[2] > 0U) last_note = m[1];
    }
    MPK_CHECK(last_note == 36U);

    b.drain_usb_midi();
    b.set_sustain(true, 20.0);
    b.set_sustain(false, 20.0);
    bool seen_127 = false;
    bool seen_0 = false;
    for (const auto& m : b.drain_usb_midi()) {
        if (m.size() == 3U && (m[0] & 0xF0U) == 0xB0U && m[1] == 64U) {
            if (m[2] == 127U) seen_127 = true;
            if (m[2] == 0U) seen_0 = true;
        }
    }
    MPK_CHECK(seen_127 && seen_0);
    assert_app_runtime_flash_safety(b, fw);
}

inline void cuj_pads_bank_ab_full_level_aftertouch_and_nr(const MpkFirmwareImage& fw) {
    MpkPlayBoard b(fw, true);
    b.boot();
    b.drain_usb_midi();

    b.set_pad_pressure(0U, 0.75f);
    b.step_ms(35.0);
    MPK_CHECK(b.led_level(pad_led_index(0U)) == 32);

    b.step_ms(250.0);
    b.set_pad_pressure(0U, 0.98f);
    b.step_ms(30.0);
    b.set_pad_adc(0U, 0U);
    b.step_ms(30.0);

    size_t on_cnt = 0U, at_cnt = 0U, off_cnt = 0U;
    uint8_t pad0_a_note = 0U;
    for (const auto& m : b.drain_usb_midi()) {
        if (m.empty() || (m[0] & 0x0FU) != 9U) continue;
        const uint8_t hi = m[0] & 0xF0U;
        if (hi == 0x90U) { ++on_cnt; pad0_a_note = m[1]; }
        else if (hi == 0xA0U || hi == 0xD0U) { ++at_cnt; }
        else if (hi == 0x80U) { ++off_cnt; }
    }
    MPK_CHECK(on_cnt == 1U);
    MPK_CHECK(at_cnt >= 1U);
    MPK_CHECK(off_cnt == 1U);

    b.button_tap(MpkButton::PAD_BANK);
    MPK_CHECK(b.led_level(LED_PAD_BANK_A) == 0);
    MPK_CHECK(b.led_level(LED_PAD_BANK_B) == 32);
    b.pad_strike(0U, 0.5f);
    std::vector<uint8_t> bank_b_notes;
    for (const auto& m : b.drain_usb_midi()) {
        if (m.size() == 3U && m[0] == 0x99U && m[2] > 0U) bank_b_notes.push_back(m[1]);
    }
    MPK_CHECK(bank_b_notes.size() == 1U);
    MPK_CHECK(bank_b_notes[0] != pad0_a_note);

    b.button_tap(MpkButton::FULL_LEVEL);
    MPK_CHECK(b.led_level(LED_FULL_LEVEL) == 32);
    b.pad_strike(1U, 0.2f);
    std::vector<uint8_t> fl_vels;
    for (const auto& m : b.drain_usb_midi()) {
        if (m.size() == 3U && m[0] == 0x99U && m[2] > 0U) fl_vels.push_back(m[2]);
    }
    MPK_CHECK(fl_vels.size() == 1U && fl_vels[0] == 127U);
    b.button_tap(MpkButton::FULL_LEVEL);

    if ((b.fw_hook_flags() & MPK_HOOK_FLAG_V31_LOOPER) != 0U) {
        // v00.31: NOTE REPEAT is dedicated exclusively to Looper; Drums Note Repeat lives on
        // DRUMS focus + ARP ON/OFF (LED 10) while LED 13 stays dedicated to Looper.
        b.button_tap(MpkButton::DRUMS);
        b.button_press(MpkButton::ARP);
        b.key_tap(4U, 80U);
        b.button_release(MpkButton::ARP);
        b.button_tap(MpkButton::ARP);
        MPK_CHECK(b.led_level(LED_ARP) == 32);
        MPK_CHECK(b.led_level(LED_NOTE_REPEAT) < 8);
        b.button_tap(MpkButton::KEYS);
    } else {
        b.button_press(MpkButton::NOTE_REPEAT);
        b.key_tap(4U, 80U);
        b.button_release(MpkButton::NOTE_REPEAT);
        b.button_tap(MpkButton::NOTE_REPEAT);
        MPK_CHECK(b.led_level(LED_NOTE_REPEAT) == 32);
    }

    b.drain_usb_midi();
    b.set_pad_pressure(0U, 0.8f);
    b.step_ms(320.0);
    b.set_pad_adc(0U, 0U);
    b.step_ms(30.0);
    size_t nr_ons = 0U;
    for (const auto& m : b.drain_usb_midi()) {
        if (m.size() == 3U && m[0] == 0x99U && m[2] > 0U) ++nr_ons;
    }
    MPK_CHECK(nr_ons >= 2U);
    assert_app_runtime_flash_safety(b, fw);
}

inline void cuj_internal_sounds_and_encoder(const MpkFirmwareImage& fw) {
    MpkPlayBoard b(fw, true);
    b.boot();
    b.drain_usb_midi();
    b.drain_sam2635_midi();

    b.button_tap(MpkButton::INTERNAL_SOUNDS);
    MPK_CHECK(!b.amp_muted());
    MPK_CHECK(b.led_level(LED_INTERNAL_SOUNDS) == 32);
    b.drain_sam2635_midi();

    b.key_tap(12U, 100U);
    uint8_t usb_note = 0U, sam_note = 0U;
    for (const auto& m : b.drain_usb_midi()) {
        if (m.size() == 3U && (m[0] & 0xF0U) == 0x90U && m[2] > 0U) usb_note = m[1];
    }
    for (const auto& m : b.drain_sam2635_midi()) {
        if (m.size() == 3U && (m[0] & 0xF0U) == 0x90U && m[2] > 0U) sam_note = m[1];
    }
    MPK_CHECK(usb_note == 60U && sam_note == 60U);

    b.button_tap(MpkButton::KEYS);
    MPK_CHECK(b.led_level(LED_KEYS) == 32);
    const auto fb_before = b.oled().vram();
    b.encoder_turn(2);
    b.step_ms(20.0);
    MPK_CHECK(b.oled().vram() != fb_before);
    uint8_t last_pc = 255U;
    for (const auto& m : b.drain_sam2635_midi()) {
        if (m.size() == 2U && m[0] == 0xC0U) last_pc = m[1];
    }
    MPK_CHECK(last_pc == 2U);
    MPK_CHECK(b.live_voice() == 2U);

    b.button_tap(MpkButton::DRUMS);
    MPK_CHECK(b.led_level(LED_DRUMS) == 32);
    MPK_CHECK(b.led_level(LED_KEYS) == 4);
    const auto fb_drums = b.oled().vram();
    b.encoder_turn(1);
    b.step_ms(20.0);
    MPK_CHECK(b.oled().vram() != fb_drums);
    uint8_t last_kit_pc = 255U;
    for (const auto& m : b.drain_sam2635_midi()) {
        if (m.size() == 2U && m[0] == 0xC9U) last_kit_pc = m[1];
    }
    MPK_CHECK(last_kit_pc == 24U);
    MPK_CHECK(b.live_drum_kit() == 3U);

    b.button_tap(MpkButton::INTERNAL_SOUNDS);
    MPK_CHECK(b.amp_muted());
    MPK_CHECK(b.led_level(LED_INTERNAL_SOUNDS) == 4);
    assert_app_runtime_flash_safety(b, fw);
}

inline void cuj_arpeggiator_and_tap_tempo(const MpkFirmwareImage& fw) {
    MpkPlayBoard b(fw, true);
    b.boot();

    b.button_press(MpkButton::ARP);
    b.key_tap(4U, 80U);
    b.key_tap(9U, 80U);
    b.button_release(MpkButton::ARP);
    MPK_CHECK(b.read_sram_u8(0x2000'3DDAU) == 4U);
    MPK_CHECK(b.read_sram_u8(0x2000'3DDBU) == 1U);

    b.button_tap(MpkButton::ARP);
    MPK_CHECK(b.led_level(LED_ARP) == 32);

    b.button_tap(MpkButton::TAP_TEMPO);
    b.step_ms(372.0);
    b.button_tap(MpkButton::TAP_TEMPO);
    const uint16_t bpm = read_sram_u16(b, 0x2000'3DE8U);
    MPK_CHECK(bpm >= 145U && bpm <= 155U);

    b.drain_usb_midi();
    b.key_press(0U, 90U);
    b.key_press(4U, 90U);
    b.key_press(7U, 90U);
    b.step_ms(650.0);
    b.key_release(0U);
    b.key_release(4U);
    b.key_release(7U);

    std::vector<uint8_t> arp_notes;
    std::set<uint8_t> unique_notes;
    for (const auto& m : b.drain_usb_midi()) {
        if (m.size() == 3U && (m[0] & 0xF0U) == 0x90U && m[2] > 0U) {
            arp_notes.push_back(m[1]);
            unique_notes.insert(m[1]);
        }
    }
    MPK_CHECK(arp_notes.size() >= 5U);
    MPK_CHECK((unique_notes == std::set<uint8_t>{48U, 52U, 55U}));
    for (size_t i = 1U; i < arp_notes.size(); ++i) {
        const auto pair = std::make_pair(arp_notes[i - 1U], arp_notes[i]);
        MPK_CHECK((pair == std::make_pair(uint8_t{55}, uint8_t{52}) ||
                   pair == std::make_pair(uint8_t{52}, uint8_t{48}) ||
                   pair == std::make_pair(uint8_t{48}, uint8_t{55})));
    }
    assert_app_runtime_flash_safety(b, fw);
}

inline void cuj_knobs_volume_and_joystick(const MpkFirmwareImage& fw) {
    MpkPlayBoard b(fw, true);
    b.boot();
    b.button_tap(MpkButton::INTERNAL_SOUNDS);
    b.drain_usb_midi();
    b.drain_sam2635_midi();

    MPK_CHECK(b.led_level(LED_KNOB_BANK_A) == 32);
    for (uint8_t idx = 0U; idx < 4U; ++idx) {
        b.sweep_knob(idx, 0.75f);
    }
    std::set<uint8_t> usb_ccs, sam_ccs;
    for (const auto& m : b.drain_usb_midi()) {
        if (m.size() == 3U && (m[0] & 0xF0U) == 0xB0U) usb_ccs.insert(m[1]);
    }
    for (const auto& m : b.drain_sam2635_midi()) {
        if (m.size() == 3U && (m[0] & 0xF0U) == 0xB0U) sam_ccs.insert(m[1]);
    }
    for (uint8_t cc : {uint8_t{74}, uint8_t{71}, uint8_t{91}, uint8_t{93}}) {
        MPK_CHECK(usb_ccs.count(cc) == 1U);
        MPK_CHECK(sam_ccs.count(cc) == 1U);
    }

    b.button_tap(MpkButton::KNOB_BANK);
    MPK_CHECK(b.led_level(LED_KNOB_BANK_B) == 32);
    for (uint8_t idx = 0U; idx < 4U; ++idx) {
        b.sweep_knob(idx, 0.65f);
    }
    const auto usb_b = b.drain_usb_midi();
    const auto sam_b = b.drain_sam2635_midi();
    usb_ccs.clear();
    sam_ccs.clear();
    for (const auto& m : usb_b) {
        if (m.size() == 3U && (m[0] & 0xF0U) == 0xB0U) usb_ccs.insert(m[1]);
    }
    for (const auto& m : sam_b) {
        if (m.size() == 3U && (m[0] & 0xF0U) == 0xB0U) sam_ccs.insert(m[1]);
    }
    MPK_CHECK(usb_ccs.count(73U) == 1U && usb_ccs.count(72U) == 1U);
    MPK_CHECK(sam_ccs.count(73U) == 1U && sam_ccs.count(72U) == 1U);

    auto has_nrpn = [](const auto& vec, uint8_t msb, uint8_t lsb) {
        for (const auto& t : vec) {
            if (std::get<0>(t) == msb && std::get<1>(t) == lsb) return true;
        }
        return false;
    };
    const auto usb_nrpns = collect_nrpns_ch0(usb_b);
    const auto sam_nrpns = collect_nrpns_ch0(sam_b);
    MPK_CHECK(has_nrpn(usb_nrpns, 0x37U, 0x00U) && has_nrpn(usb_nrpns, 0x37U, 0x03U));
    MPK_CHECK(has_nrpn(sam_nrpns, 0x37U, 0x00U) && has_nrpn(sam_nrpns, 0x37U, 0x03U));

    b.drain_usb_midi();
    b.drain_sam2635_midi();
    b.set_volume(0.25f, 10.0);
    b.set_volume(0.85f, 10.0);
    MPK_CHECK(b.drain_usb_midi().empty());
    if ((b.fw_hook_flags() & MPK_HOOK_FLAG_V31_LOOPER) != 0U) {
        // v00.31: Master VOLUME knob emits Universal Master Volume SysEx only
        // (F0 7F 7F 04 01 00 <vol> F7) and never overwrites per-channel CC 7 mix ratios.
        bool master_vol_sysex = false;
        bool any_cc7 = false;
        for (const auto& m : b.drain_sam2635_midi()) {
            if (m.size() == 8U && m[0] == 0xF0U && m[1] == 0x7FU && m[2] == 0x7FU &&
                m[3] == 0x04U && m[4] == 0x01U && m[5] == 0x00U && m[7] == 0xF7U && m[6] > 80U) {
                master_vol_sysex = true;
            }
            if (m.size() == 3U && (m[0] & 0xF0U) == 0xB0U && m[1] == 7U) {
                any_cc7 = true;
            }
        }
        MPK_CHECK(master_vol_sysex && !any_cc7);
    } else {
        bool ch0_vol = false, ch9_vol = false;
        for (const auto& m : b.drain_sam2635_midi()) {
            if (m.size() == 3U && (m[0] & 0xF0U) == 0xB0U && m[1] == 7U && m[2] > 80U) {
                if ((m[0] & 0x0FU) == 0U) ch0_vol = true;
                if ((m[0] & 0x0FU) == 9U) ch9_vol = true;
            }
        }
        MPK_CHECK(ch0_vol && ch9_vol);
    }

    b.drain_usb_midi();
    b.drain_sam2635_midi();
    b.set_joystick(0.0f, 0.9f, 10.0);
    b.set_joystick(0.9f, 0.0f, 10.0);
    b.set_joystick(-0.9f, 0.0f, 10.0);
    b.set_joystick(0.0f, 0.0f, 10.0);

    bool pb_usb = false, pb_sam = false, cc1_sam = false, cc11_sam = false;
    auto pb14 = [](const std::vector<uint8_t>& m) -> int {
        if (m.size() == 3U && (m[0] & 0xF0U) == 0xE0U) {
            return (m[1] & 0x7FU) | ((m[2] & 0x7FU) << 7U);
        }
        return -1;
    };
    for (const auto& m : b.drain_usb_midi()) {
        if (pb14(m) > 0x3000) pb_usb = true;
    }
    for (const auto& m : b.drain_sam2635_midi()) {
        if (pb14(m) > 0x3000) pb_sam = true;
        if (m.size() == 3U && (m[0] & 0xF0U) == 0xB0U && m[1] == 1U && m[2] > 60U) cc1_sam = true;
        if (m.size() == 3U && (m[0] & 0xF0U) == 0xB0U && m[1] == 11U) cc11_sam = true;
    }
    MPK_CHECK(pb_usb && pb_sam && cc1_sam && cc11_sam);
    assert_app_runtime_flash_safety(b, fw);
}

inline void cuj_sysex_and_nvram_cold_reboot(const MpkFirmwareImage& fw) {
    MpkPlayBoard b(fw, true);
    b.boot();
    assert_device_inquiry_version(b, fw);

    const std::vector<uint8_t> read00 = {0xF0, 0x47, 0x7F, 0x50, 0x66, 0x00, 0x01, 0x00, 0xF7};
    b.send_sysex(read00.data(), read00.size());
    auto reps = drain_sysex_msgs(b);
    MPK_CHECK(reps.size() == 1U);
    MPK_CHECK(reps[0].size() == 224U);
    MPK_CHECK((std::vector<uint8_t>(reps[0].begin(), reps[0].begin() + 8) ==
               std::vector<uint8_t>{0xF0, 0x47, 0x00, 0x50, 0x67, 0x01, 0x58, 0x00}));
    std::vector<uint8_t> payload(reps[0].begin() + 8U, reps[0].end() - 1U);
    MPK_CHECK(payload.size() == MPK_PRESET_BYTES);
    MPK_CHECK(std::memcmp(payload.data(), "FAV: MPC", 8U) == 0);

    const std::vector<uint8_t> read08 = {0xF0, 0x47, 0x7F, 0x50, 0x66, 0x00, 0x01, 0x08, 0xF7};
    b.send_sysex(read08.data(), read08.size());
    reps = drain_sysex_msgs(b);
    MPK_CHECK(reps.size() == 1U);
    MPK_CHECK(std::memcmp(reps[0].data() + 8U, "FAV: MinorPad", 13U) == 0);

    std::memset(payload.data(), 0, 16U);
    std::memcpy(payload.data(), "FAV: MODTEST", 12U);
    payload[205] = 42U;
    payload[206] = 5U;
    std::vector<uint8_t> write02 = {0xF0, 0x47, 0x7F, 0x50, 0x64, 0x01, 0x58, 0x02};
    write02.insert(write02.end(), payload.begin(), payload.end());
    write02.push_back(0xF7U);
    MPK_CHECK(write02.size() == 224U);
    b.send_sysex(write02.data(), write02.size(), 25.0);
    assert_app_runtime_flash_safety(b, fw);
    const std::vector<uint8_t> saved_nvram = b.snapshot_nvram();

    MpkPlayBoard b2(fw, true, &saved_nvram);
    b2.boot();
    b2.button_tap(MpkButton::INTERNAL_SOUNDS);
    b2.drain_sam2635_midi();

    b2.button_press(MpkButton::FAVORITES);
    b2.pad_strike(1U, 0.8f);
    b2.button_release(MpkButton::FAVORITES);

    const auto active2 = b2.active_preset_bytes();
    MPK_CHECK(std::memcmp(active2.data(), "FAV: MODTEST", 12U) == 0);
    MPK_CHECK(b2.live_voice() == 42U);
    MPK_CHECK(b2.live_drum_kit() == 5U);
    const auto sam2 = b2.drain_sam2635_midi();
    MPK_CHECK(contains_exact(sam2, {0xC0, 42U}));
    MPK_CHECK(contains_exact(sam2, {0xC9, 32U}));
    assert_app_runtime_flash_safety(b2, fw);
}

inline void cuj_snake_easter_egg(const MpkFirmwareImage& fw) {
    MpkPlayBoard b(fw, true);
    b.boot();
    MPK_CHECK(!b.snake_active());

    b.set_joystick_raw(0x0800U, 0U);
    b.button_press(MpkButton::FULL_LEVEL, 2060.0);
    b.button_release(MpkButton::FULL_LEVEL);
    b.step_ms(20.0);

    MPK_CHECK(!b.has_fault());
    if ((b.fw_hook_flags() & MPK_HOOK_FLAG_NO_SNAKE) != 0U) {
        MPK_CHECK(!b.snake_active());
    } else {
        MPK_CHECK(b.snake_active());
        MPK_CHECK(b.oled().lit_count() > 20);
    }
    assert_app_runtime_flash_safety(b, fw);
}

inline void cuj_oled_survives_2s_flash_dma_resync(const MpkFirmwareImage& fw) {
    MpkPlayBoard b(fw, true);
    b.boot();
    b.button_tap(MpkButton::INTERNAL_SOUNDS);

    b.step_ms(2400.0);
    const uint64_t frames_after_2s = b.oled().frame_count();
    MPK_CHECK(frames_after_2s > 210ULL);

    const auto vram_before_voice = b.oled().vram();
    b.encoder_turn(3);
    b.step_ms(40.0);
    MPK_CHECK(b.oled().frame_count() > frames_after_2s);
    MPK_CHECK(b.oled().vram() != vram_before_voice);

    const auto vram_voice = b.oled().vram();
    const uint64_t frames_before_knob = b.oled().frame_count();
    b.button_tap(MpkButton::KNOB_BANK, 25.0, 25.0);
    b.sweep_knob(1U, 0.75f);
    b.step_ms(40.0);
    MPK_CHECK(b.oled().frame_count() > frames_before_knob);
    MPK_CHECK(b.oled().vram() != vram_voice);
    assert_app_runtime_flash_safety(b, fw);
}

}  // namespace mpk::testutil
