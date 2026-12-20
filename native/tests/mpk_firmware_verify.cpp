#include "mpk/mpk_engine.hpp"
#include "mpk_test_helpers.hpp"

#include <algorithm>
#include <array>
#include <cmath>
#include <cstdint>
#include <cstring>
#include <fstream>
#include <iomanip>
#include <iostream>
#include <stdexcept>
#include <string>
#include <vector>

namespace {

using namespace mpk;
namespace tu = mpk::testutil;
#define CHECK MPK_CHECK


struct AudioMetrics {
    double rms = 0.0;
    float peak = 0.0f;
    bool all_finite = true;
};

AudioMetrics render_ms(MpkPlayEngine& eng, double ms, uint32_t sample_rate = 48000U) {
    constexpr uint32_t kBlockFrames = 192U;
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

void cuj_static_and_bootloader_layout(const MpkFirmwareImage& cand, const MpkFirmwareImage& stock) {
    CHECK(cand.flash_bytes.size() == MPK_FLASH_SIZE);
    CHECK(stock.flash_bytes.size() == MPK_FLASH_SIZE);
    CHECK(cand.app_base == MPK_AT32_APP_BASE);
    CHECK(cand.vid == MPK_AKAI_VID);
    CHECK(cand.pid == MPK_AD21_PID);
    CHECK(std::memcmp(cand.flash_bytes.data(), stock.flash_bytes.data(), 0x0A000U) == 0);
    CHECK(cand.flash_bytes[0x04FFFU] == 0x06U);
    CHECK(cand.flash_bytes[0x09FFFU] == 0x06U);
    CHECK(cand.flash_bytes[0x1CBFEU] == 0x00U && cand.flash_bytes[0x1CBFFU] == 0x00U);
    CHECK(std::memcmp(cand.flash_bytes.data() + 0x1CBFEU, stock.flash_bytes.data() + 0x1CBFEU, 0x2U) == 0);
    CHECK(std::memcmp(cand.flash_bytes.data() + 0x1CC00U, stock.flash_bytes.data() + 0x1CC00U, 0x2C00U) == 0);
    CHECK(std::memcmp(cand.flash_bytes.data() + 0x1F800U, stock.flash_bytes.data() + 0x1F800U, 0x07F6U) == 0);
    CHECK(cand.flash_bytes[0x1FFF5U] == 0x10U);
    CHECK(std::memcmp(cand.flash_bytes.data() + 0x1FFF8U, stock.flash_bytes.data() + 0x1FFF8U, 0x6U) == 0);
}

void cuj_software_enter_bootloader_hid(const MpkFirmwareImage& cand, const MpkFirmwareImage& stock) {
    MpkPlayBoard b(cand, true);
    CHECK(!b.boot_from_bootloader());
    CHECK(b.booted() && !b.in_bootloader() && !b.has_fault());

    std::array<uint8_t, 32> sw_bl_pkt{};
    sw_bl_pkt[0] = 0x55U;
    sw_bl_pkt[1] = 0x4FU;
    sw_bl_pkt[2] = 0xB0U;
    std::memcpy(sw_bl_pkt.data() + 3U, "AD21BOOT", 8U);

    if ((b.fw_hook_flags() & MPK_HOOK_FLAG_SW_BOOTLOADER) == 0U) {
        const uint32_t resets_before = b.sysreset_count();
        b.send_raw_hid_report(sw_bl_pkt.data(), sw_bl_pkt.size(), 80.0);
        CHECK(b.sysreset_count() == resets_before);
        CHECK(!b.in_bootloader());
        tu::assert_app_runtime_flash_safety(b, cand);
        return;
    }

    // 1. Guard negative test: bad magic must fail closed with 55 49 E0 without erasing Flash or rebooting.
    std::array<uint8_t, 32> bad_magic = sw_bl_pkt;
    std::memcpy(bad_magic.data() + 3U, "BADMAGIC", 8U);
    (void)b.drain_hid_replies();
    b.send_raw_hid_report(bad_magic.data(), bad_magic.size(), 80.0);
    auto reps = b.drain_hid_replies();
    CHECK(reps.size() == 1U && reps[0][0] == 0x55U && reps[0][1] == 0x49U && reps[0][2] == 0xE0U);
    CHECK(!b.in_bootloader() && b.booted());
    tu::assert_app_runtime_flash_safety(b, cand);

    // 2. Positive SW Enter-Bootloader: ACKs 55 49 F0 AD21BOOT, erases ONLY 0x0801C800 sentinel page, resets to BL.
    const uint32_t resets_before = b.sysreset_count();
    b.send_raw_hid_report(sw_bl_pkt.data(), sw_bl_pkt.size(), 120.0);
    reps = b.drain_hid_replies();
    CHECK(reps.size() == 1U && reps[0][0] == 0x55U && reps[0][1] == 0x49U && reps[0][2] == 0xF0U);
    CHECK(std::memcmp(reps[0].data() + 3U, "AD21BOOT", 8U) == 0);
    CHECK(b.sysreset_count() == resets_before + 1U);
    CHECK(b.in_bootloader() && !b.booted() && !b.has_fault());
    CHECK(!b.bootloader_region_touched() && !b.usd_region_touched());
    CHECK(b.app_code_region_touched());
    CHECK(b.min_flash_erased_addr() == 0x0801'C800U);
    {
        const auto fl = b.snapshot_flash();
        CHECK(std::memcmp(fl.data(), stock.flash_bytes.data(), 0x0A000U) == 0);
        CHECK(fl[0x1CBFEU] == 0xFFU && fl[0x1CBFFU] == 0xFFU);
    }

    // 3. Bootloader C4 reports cand version; reflashing cand restores clean App boot without keys held.
    std::array<uint8_t, 32> c4{};
    c4[0] = 0x55U;
    c4[1] = 0x4FU;
    c4[2] = 0xC4U;
    reps = tu::send_bl_cmd(b, c4);
    CHECK(reps.size() == 1U && reps[0][2] == 0xF4U && reps[0][3] == cand.version_maj &&
          reps[0][4] == cand.version_min && reps[0][31] == 0x02U);

    tu::flash_image_via_hid_cuj(b, cand.flash_bytes, false, true);
    const uint16_t cand_bcd =
        (static_cast<uint16_t>(cand.version_maj) << 8U) | static_cast<uint16_t>(cand.version_min);
    CHECK(b.usb_bcd_device() == cand_bcd);
    tu::assert_device_inquiry_version(b, cand);
}

void cuj_remote_debug_hid_protocol(const MpkFirmwareImage& cand, const MpkFirmwareImage&) {
    MpkPlayBoard b(cand, true);
    CHECK(!b.boot_from_bootloader());
    CHECK(b.booted() && !b.in_bootloader() && !b.has_fault());

    auto xfer_dbg = [&](std::array<uint8_t, 32> req, double wait_ms = 6.0) -> std::array<uint8_t, 32> {
        req[0] = 0x55U;
        req[1] = 0x4FU;
        (void)b.drain_hid_replies();
        b.send_raw_hid_report(req.data(), req.size(), wait_ms);
        auto reps = b.drain_hid_replies();
        CHECK(reps.size() == 1U);
        CHECK(reps[0][0] == 0x55U && reps[0][1] == 0x49U && reps[0][2] == req[2]);
        return reps[0];
    };
    auto read_u16_le = [](const uint8_t* p) -> uint16_t {
        return static_cast<uint16_t>(p[0]) | (static_cast<uint16_t>(p[1]) << 8U);
    };
    auto read_u32_le = [](const uint8_t* p) -> uint32_t {
        return static_cast<uint32_t>(p[0]) | (static_cast<uint32_t>(p[1]) << 8U) |
               (static_cast<uint32_t>(p[2]) << 16U) | (static_cast<uint32_t>(p[3]) << 24U);
    };
    auto dump_vram_via_hid = [&]() -> std::array<uint8_t, Ssd1306Display::FB_SIZE> {
        std::array<uint8_t, Ssd1306Display::FB_SIZE> out{};
        for (uint16_t off = 0U; off < 512U; off += 24U) {
            const uint8_t len = static_cast<uint8_t>(std::min<uint16_t>(24U, 512U - off));
            std::array<uint8_t, 32> req{};
            req[2] = 0xD1U;
            req[3] = static_cast<uint8_t>(off & 0xFFU);
            req[4] = static_cast<uint8_t>(off >> 8U);
            req[5] = len;
            const auto rep = xfer_dbg(req);
            CHECK(rep[3] == 0U && rep[6] == len);
            std::memcpy(out.data() + off, rep.data() + 7U, len);
        }
        return out;
    };

    if ((b.fw_hook_flags() & MPK_HOOK_FLAG_REMOTE_DEBUG) == 0U) {
        std::array<uint8_t, 32> ping{};
        ping[0] = 0x55U;
        ping[1] = 0x4FU;
        ping[2] = 0xD0U;
        const uint32_t resets_before = b.sysreset_count();
        b.send_raw_hid_report(ping.data(), ping.size(), 10.0);
        CHECK(!b.has_fault() && !b.in_bootloader() && b.sysreset_count() == resets_before);
        tu::assert_app_runtime_flash_safety(b, cand);
        return;
    }

    // 1. 0xD0 Info & Bounds Check
    {
        std::array<uint8_t, 32> req{};
        req[2] = 0xD0U;
        const auto rep = xfer_dbg(req);
        CHECK(rep[3] == 0U);
        CHECK(rep[4] == cand.version_maj && rep[5] == cand.version_min);
        CHECK(read_u32_le(&rep[6]) == b.fw_hook_flags());
        const uint32_t flash_end = read_u32_le(&rep[10]);
        const uint32_t bss_end = read_u32_le(&rep[14]);
        const uint32_t max_flash_end =
            ((b.fw_hook_flags() & (MPK_HOOK_FLAG_SEQUENCER | MPK_HOOK_FLAG_V29_LOOPER |
                                   MPK_HOOK_FLAG_SAM_DIRECT_LAB | MPK_HOOK_FLAG_V31_LOOPER)) != 0U)
                ? 0x0801'C800U
                : 0x0801'ACB0U;
        CHECK(flash_end > 0x0800'A000U && flash_end < max_flash_end);
        CHECK(bss_end >= 0x2000'5020U && bss_end <= 0x2000'8000U);
        CHECK(read_u32_le(&rep[18]) == 0U);
        CHECK(rep[22] == 0U);
    }

    // 2. 0xD1 OLED VRAM Dump + Bounds Rejection
    const auto vram0 = dump_vram_via_hid();
    CHECK(vram0 == b.oled_ram_framebuffer());
    {
        std::array<uint8_t, 32> bad_vram{};
        bad_vram[2] = 0xD1U;
        bad_vram[3] = 500U & 0xFFU;
        bad_vram[4] = 500U >> 8U;
        bad_vram[5] = 20U;
        CHECK(xfer_dbg(bad_vram)[3] == 1U);
    }

    // 3. 0xD2 Physical LED PWM Readback
    {
        std::array<uint8_t, 32> req{};
        req[2] = 0xD2U;
        const auto rep = xfer_dbg(req);
        CHECK(rep[3] == 0U && rep[28] == 1U);
        for (uint8_t i = 0U; i < 24U; ++i) {
            CHECK(rep[4U + i] == b.led_level(i));
        }
    }

    // 4. 0xD3 State Page 0 & Page 1
    {
        std::array<uint8_t, 32> req0{};
        req0[2] = 0xD3U;
        req0[3] = 0U;
        const auto s0 = xfer_dbg(req0);
        CHECK(s0[3] == 0U && s0[4] == 0U);
        CHECK(s0[5] == 0U && s0[8] == 0U && s0[9] == 1U && s0[10] == 1U);
        CHECK(read_u16_le(&s0[11]) == 120U);

        std::array<uint8_t, 32> req1{};
        req1[2] = 0xD3U;
        req1[3] = 1U;
        const auto s1 = xfer_dbg(req1);
        CHECK(s1[3] == 0U && s1[4] == 1U);
        CHECK(std::memcmp(&s1[5], "FAV: MPC", 8U) == 0);

        std::array<uint8_t, 32> bad_s{};
        bad_s[2] = 0xD3U;
        bad_s[3] = ((b.fw_hook_flags() & MPK_HOOK_FLAG_SEQUENCER) != 0U) ? 4U : 2U;
        CHECK(xfer_dbg(bad_s)[3] == 1U);
    }

    // 5. 0xD4 SRAM Peek + Out-of-Bounds Rejection
    {
        std::array<uint8_t, 32> req{};
        req[2] = 0xD4U;
        req[3] = 0x40U;
        req[4] = 0x37U;
        req[5] = 8U;
        const auto rep = xfer_dbg(req);
        CHECK(rep[3] == 0U && rep[6] == 8U);
        CHECK(std::memcmp(&rep[7], "FAV: MPC", 8U) == 0);

        req[3] = 0xF0U;
        req[4] = 0x7FU;
        req[5] = 24U;
        CHECK(xfer_dbg(req)[3] == 1U);
    }

    // 6. 0xD5 Virtual Button (INTERNAL_SOUNDS = 2) -> unmutes speaker, updates LED & OLED
    {
        std::array<uint8_t, 32> press{};
        press[2] = 0xD5U;
        press[3] = 1U;
        press[4] = static_cast<uint8_t>(MpkButton::INTERNAL_SOUNDS);
        CHECK(xfer_dbg(press)[3] == 0U);
        b.step_ms(25.0);
        std::array<uint8_t, 32> rel{};
        rel[2] = 0xD5U;
        rel[3] = 2U;
        rel[4] = static_cast<uint8_t>(MpkButton::INTERNAL_SOUNDS);
        CHECK(xfer_dbg(rel)[3] == 0U);
        b.step_ms(20.0);

        std::array<uint8_t, 32> sreq{};
        sreq[2] = 0xD3U;
        const auto s0 = xfer_dbg(sreq);
        CHECK(s0[8] == 1U && s0[9] == 0U);
        std::array<uint8_t, 32> lreq{};
        lreq[2] = 0xD2U;
        const auto leds = xfer_dbg(lreq);
        CHECK(leds[4U + LED_INTERNAL_SOUNDS] == 32U);
    }

    // 7. 0xD7 Virtual Rotary Encoder (+2) -> changes Live Voice to 2 + updates OLED
    (void)b.drain_sam2635_midi();
    (void)b.drain_usb_midi();
    {
        std::array<uint8_t, 32> enc{};
        enc[2] = 0xD7U;
        enc[3] = 2U;
        CHECK(xfer_dbg(enc, 15.0)[3] == 0U);
        std::array<uint8_t, 32> sreq{};
        sreq[2] = 0xD3U;
        CHECK(xfer_dbg(sreq)[6] == 2U);
        CHECK(dump_vram_via_hid() != vram0);
        bool saw_c0_02 = false;
        for (const auto& m : b.drain_sam2635_midi()) {
            if (m.size() == 2U && m[0] == 0xC0U && m[1] == 2U) {
                saw_c0_02 = true;
            }
        }
        CHECK(saw_c0_02);
        enc[3] = 0U;
        CHECK(xfer_dbg(enc)[3] == 1U);
    }

    // 8. 0xD5 Virtual Piano Key (key 12 = Middle C, vel 100) -> USB + SAM2635 Note On & Off
    (void)b.drain_sam2635_midi();
    (void)b.drain_usb_midi();
    {
        std::array<uint8_t, 32> kpress{};
        kpress[2] = 0xD5U;
        kpress[3] = 3U;
        kpress[4] = 12U;
        kpress[5] = 100U;
        CHECK(xfer_dbg(kpress, 25.0)[3] == 0U);
        std::array<uint8_t, 32> krel{};
        krel[2] = 0xD5U;
        krel[3] = 4U;
        krel[4] = 12U;
        CHECK(xfer_dbg(krel, 20.0)[3] == 0U);

        auto check_note60 = [](const std::vector<std::vector<uint8_t>>& msgs) {
            bool on = false, off = false;
            for (const auto& m : msgs) {
                if (m.size() == 3U && (m[0] & 0xF0U) == 0x90U && m[1] == 60U && m[2] >= 90U) on = true;
                if (m.size() == 3U && ((m[0] & 0xF0U) == 0x80U || ((m[0] & 0xF0U) == 0x90U && m[2] == 0U)) &&
                    m[1] == 60U) {
                    off = true;
                }
            }
            CHECK(on && off);
        };
        check_note60(b.drain_usb_midi());
        check_note60(b.drain_sam2635_midi());
    }

    // 9. 0xD6 Virtual ADC Override (Pad 0 = ch 1; reject ch 16 Battery)
    {
        std::array<uint8_t, 32> bad_batt{};
        bad_batt[2] = 0xD6U;
        bad_batt[3] = 1U;
        bad_batt[4] = 16U;
        bad_batt[5] = 0x10U;
        CHECK(xfer_dbg(bad_batt)[3] == 1U);

        (void)b.drain_usb_midi();
        (void)b.drain_sam2635_midi();
        std::array<uint8_t, 32> pad_hit{};
        pad_hit[2] = 0xD6U;
        pad_hit[3] = 1U;
        pad_hit[4] = 1U;
        pad_hit[5] = 3500U & 0xFFU;
        pad_hit[6] = 3500U >> 8U;
        const auto hrep = xfer_dbg(pad_hit, 30.0);
        CHECK(hrep[3] == 0U && read_u16_le(&hrep[6]) == 3500U);

        std::array<uint8_t, 32> pad_rel{};
        pad_rel[2] = 0xD6U;
        pad_rel[3] = 0U;
        pad_rel[4] = 1U;
        CHECK(xfer_dbg(pad_rel, 30.0)[3] == 0U);

        bool usb_pad_on = false, sam_pad_on = false;
        for (const auto& m : b.drain_usb_midi()) {
            if (m.size() == 3U && m[0] == 0x99U && m[2] > 0U) usb_pad_on = true;
        }
        for (const auto& m : b.drain_sam2635_midi()) {
            if (m.size() == 3U && m[0] == 0x99U && m[2] > 0U) sam_pad_on = true;
        }
        CHECK(usb_pad_on && sam_pad_on);
    }

    // 10. 0xD8 Virtual Sustain + Global Clear
    (void)b.drain_usb_midi();
    (void)b.drain_sam2635_midi();
    {
        std::array<uint8_t, 32> sust{};
        sust[2] = 0xD8U;
        sust[3] = 1U;
        CHECK(xfer_dbg(sust, 10.0)[3] == 0U);
        sust[3] = 2U;
        CHECK(xfer_dbg(sust, 10.0)[3] == 0U);
        sust[3] = 0U;
        CHECK(xfer_dbg(sust, 6.0)[3] == 0U);

        auto check_cc64 = [](const std::vector<std::vector<uint8_t>>& msgs) {
            bool on = false, off = false;
            for (const auto& m : msgs) {
                if (m.size() == 3U && (m[0] & 0xF0U) == 0xB0U && m[1] == 64U && m[2] == 127U) on = true;
                if (m.size() == 3U && (m[0] & 0xF0U) == 0xB0U && m[1] == 64U && m[2] == 0U) off = true;
            }
            CHECK(on && off);
        };
        check_cc64(b.drain_usb_midi());
        check_cc64(b.drain_sam2635_midi());
    }

    {
        std::array<uint8_t, 32> clr_adc{};
        clr_adc[2] = 0xD6U;
        clr_adc[3] = 2U;
        CHECK(xfer_dbg(clr_adc)[3] == 0U);
        std::array<uint8_t, 32> rel_all{};
        rel_all[2] = 0xD5U;
        rel_all[3] = 5U;
        CHECK(xfer_dbg(rel_all)[3] == 0U);

        std::array<uint8_t, 32> ping{};
        ping[2] = 0xD0U;
        const auto info = xfer_dbg(ping);
        CHECK(info[3] == 0U && read_u32_le(&info[18]) == 0U && info[22] == 0U);
    }

    CHECK(!b.has_fault());
    tu::assert_app_runtime_flash_safety(b, cand);
}

void cuj_sequencer_mode(const MpkFirmwareImage& cand, const MpkFirmwareImage&) {
    MpkPlayBoard b(cand, true);
    CHECK(!b.boot_from_bootloader());
    CHECK(b.booted() && !b.in_bootloader() && !b.has_fault());

    auto xfer_dbg = [&](std::array<uint8_t, 32> req, double wait_ms = 6.0) -> std::array<uint8_t, 32> {
        req[0] = 0x55U;
        req[1] = 0x4FU;
        (void)b.drain_hid_replies();
        b.send_raw_hid_report(req.data(), req.size(), wait_ms);
        auto reps = b.drain_hid_replies();
        CHECK(reps.size() == 1U);
        CHECK(reps[0][0] == 0x55U && reps[0][1] == 0x49U && reps[0][2] == req[2]);
        return reps[0];
    };
    auto dbg_page0 = [&]() {
        std::array<uint8_t, 32> r{};
        r[2] = 0xD3U;
        r[3] = 0U;
        auto rep = xfer_dbg(r);
        CHECK(rep[3] == 0U);
        return rep;
    };
    auto dbg_seq = [&]() {
        std::array<uint8_t, 32> r{};
        r[2] = 0xD3U;
        r[3] = 2U;
        auto rep = xfer_dbg(r);
        CHECK(rep[3] == 0U);
        return rep;
    };
    auto dbg_step = [&](uint8_t trk, uint8_t step, uint8_t pat = 0U) {
        std::array<uint8_t, 32> r{};
        r[2] = 0xD3U;
        r[3] = 3U;
        r[4] = trk;
        r[5] = step;
        r[6] = pat;
        auto rep = xfer_dbg(r);
        CHECK(rep[3] == 0U);
        return rep;
    };
    auto read_u16_le = [](const uint8_t* p) -> uint16_t {
        return static_cast<uint16_t>(p[0]) | (static_cast<uint16_t>(p[1]) << 8U);
    };

    if ((b.fw_hook_flags() & MPK_HOOK_FLAG_SEQUENCER) == 0U) {
        b.button_press(MpkButton::KEYS, 12.0);
        b.button_tap(MpkButton::DRUMS, 15.0, 12.0);
        b.button_release(MpkButton::KEYS, 12.0);
        CHECK(!b.has_fault());
        tu::assert_app_runtime_flash_safety(b, cand);
        return;
    }

    // 1. Toggle Sequencer Mode ON via KEYS + DRUMS chord
    const auto vram_play = b.oled_ram_framebuffer();
    CHECK(dbg_page0()[26] == 0U);

    b.button_press(MpkButton::KEYS, 15.0);
    b.button_tap(MpkButton::DRUMS, 18.0, 15.0);
    b.button_release(MpkButton::KEYS, 15.0);

    CHECK(dbg_page0()[26] == 1U);
    {
        const auto s2 = dbg_seq();
        CHECK((s2[5] & 0x01U) == 0x01U);           // active = 1
        CHECK((s2[5] & 0x02U) == 0x00U);           // playing = 0
        CHECK((s2[7] & 0x07U) == 1U);              // sel_track = M1
        CHECK(read_u16_le(&s2[8]) == 120U);        // bpm = 120
        CHECK(s2[13] == 16U);                      // len = 16
        CHECK(b.oled_ram_framebuffer() != vram_play);
        CHECK(b.led_level(LED_KEYS) == 32);
        CHECK(b.led_level(LED_PAD_BANK_A) == 32);
        CHECK(b.led_level(LED_KNOB_BANK_A) == 32);
    }

    // 2. Step-Edit 3-note chord capture + auto-advance, plus SHIFT+TAP_TEMPO Rest
    b.button_tap(MpkButton::NOTE_REPEAT, 25.0, 25.0);
    {
        const auto s2 = dbg_seq();
        CHECK((s2[5] & 0x08U) != 0U);              // step_edit = 1
        CHECK((s2[6] & 0x0FU) == 1U);              // STEP EDIT view
        CHECK(b.led_level(LED_NOTE_REPEAT) == 32);
    }

    b.key_press(12U, 100U);  // C4 = 60
    b.key_press(16U, 105U);  // E4 = 64
    b.key_press(19U, 110U);  // G4 = 67
    b.step_ms(12.0);
    b.key_release(12U);
    b.key_release(16U);
    b.key_release(19U);
    b.step_ms(12.0);
    {
        const auto s2 = dbg_seq();
        CHECK(s2[15] == 1U);                       // edit_step auto-advanced 0 -> 1
        const auto st0 = dbg_step(1U, 0U, 0U);
        CHECK((st0[25] & 0x7FU) == 60U && (st0[26] & 0x7FU) == 64U && (st0[27] & 0x7FU) == 67U);
        CHECK((st0[29] & 0x0FU) > 0U && ((st0[29] >> 4U) & 0x0FU) > 0U && (st0[30] & 0x0FU) > 0U);
    }

    // Rest on step 1 -> clears step 1, advances to step 2
    b.button_press(MpkButton::FULL_LEVEL, 20.0);
    b.button_tap(MpkButton::TAP_TEMPO, 22.0, 18.0);
    b.button_release(MpkButton::FULL_LEVEL, 20.0);
    {
        const auto s2 = dbg_seq();
        CHECK(s2[15] == 2U);
        const auto st1 = dbg_step(1U, 1U, 0U);
        CHECK(st1[29] == 0U && st1[30] == 0U);
    }

    // 3. Cycle Views via FAVORITES -> Mix (encoder adjusts Vol) -> Grid
    b.button_tap(MpkButton::FAVORITES, 18.0, 12.0);
    {
        const auto s2 = dbg_seq();
        CHECK((s2[6] & 0x0FU) == 2U);              // MIX view
        CHECK((s2[5] & 0x08U) == 0U);              // step_edit auto-cleared when leaving STEP EDIT
        const uint8_t vol_before = s2[20];
        b.encoder_turn(2, 35.0);
        const auto s2b = dbg_seq();
        CHECK(s2b[20] > vol_before);
    }
    b.button_tap(MpkButton::FAVORITES, 18.0, 12.0);
    CHECK((dbg_seq()[6] & 0x0FU) == 0U);           // GRID view

    // 4. Bank A Pad-Hold Step-Lock & Second-Tap-Clear on M1
    b.set_pad_pressure(2U, 0.85f);
    b.step_ms(35.0);
    b.key_tap(14U, 100U, 20.0);  // D4 = 62 into M1 step 2
    b.set_pad_pressure(2U, 0.0f);
    b.step_ms(35.0);
    {
        const auto st2 = dbg_step(1U, 2U, 0U);
        CHECK((st2[25] & 0x7FU) == 62U && (st2[29] & 0x0FU) > 0U);
    }
    // Second tap on same edit_step == 2 clears step 2
    b.pad_strike(2U);
    {
        const auto st2 = dbg_step(1U, 2U, 0U);
        CHECK(st2[29] == 0U && st2[30] == 0U);
    }

    // 5. Drums track: Bank B selects brush, Bank A toggles drum steps 0, 2, 4
    b.button_tap(MpkButton::DRUMS, 18.0, 12.0);
    CHECK((dbg_seq()[7] & 0x07U) == 0U);           // DRUMS track
    b.button_tap(MpkButton::PAD_BANK, 18.0, 12.0);
    CHECK((dbg_seq()[7] & 0x10U) != 0U);           // Pad Bank B
    (void)b.drain_usb_midi();
    b.pad_strike(1U);
    {
        bool saw_ch10 = false;
        for (const auto& m : b.drain_usb_midi()) {
            if (m.size() == 3U && m[0] == 0x99U && m[2] > 0U) saw_ch10 = true;
        }
        CHECK(saw_ch10);
        CHECK((dbg_seq()[31] >> 4U) == 1U);        // drum_brush_idx = 1
    }
    b.button_tap(MpkButton::PAD_BANK, 18.0, 12.0);
    CHECK((dbg_seq()[7] & 0x10U) == 0U);           // Pad Bank A
    b.pad_strike(0U);
    b.pad_strike(2U);
    b.pad_strike(4U);
    CHECK((dbg_step(0U, 0U, 0U)[29] & 0x0FU) > 0U);
    CHECK((dbg_step(0U, 2U, 0U)[29] & 0x0FU) > 0U);
    CHECK((dbg_step(0U, 4U, 0U)[29] & 0x0FU) > 0U);

    // 6. Polymeter track lengths (Drums len=5, M1 len=7 via KEYS+Pad0), Internal Sounds ON, Transport Play
    b.button_press(MpkButton::FULL_LEVEL, 20.0);
    b.encoder_turn(-11);
    b.button_release(MpkButton::FULL_LEVEL, 20.0);
    CHECK(dbg_step(0U, 0U, 0U)[10] == 5U);         // Drums len = 5

    b.button_press(MpkButton::KEYS, 20.0);
    b.pad_strike(0U);                              // Select M1 via KEYS + Pad 0
    b.button_release(MpkButton::KEYS, 20.0);
    CHECK((dbg_seq()[7] & 0x07U) == 1U);

    b.button_press(MpkButton::FULL_LEVEL, 20.0);
    b.encoder_turn(-9);
    b.button_release(MpkButton::FULL_LEVEL, 20.0);
    CHECK(dbg_step(1U, 0U, 0U)[11] == 7U);         // M1 len = 7 (true 5:7 polymeter)

    b.button_tap(MpkButton::INTERNAL_SOUNDS, 22.0, 18.0);
    CHECK(!b.amp_muted() && dbg_page0()[8] == 1U);

    // Enable Metronome (SHIFT + NOTE_REPEAT) at 120 BPM
    b.button_press(MpkButton::FULL_LEVEL, 20.0);
    b.button_tap(MpkButton::NOTE_REPEAT, 22.0, 18.0);
    b.button_release(MpkButton::FULL_LEVEL, 20.0);
    CHECK((dbg_seq()[5] & 0x20U) != 0U);

    (void)b.drain_usb_midi();
    (void)b.drain_sam2635_midi();
    b.button_tap(MpkButton::ARP, 22.0, 12.0);      // PLAY
    CHECK((dbg_seq()[5] & 0x02U) != 0U);
    b.step_ms(320.0);                              // ~332 ms total: >2 16th steps (250 ms), <1 quarter note (500 ms)

    auto check_multi = [](const std::vector<std::vector<uint8_t>>& msgs) {
        bool ch0_on = false, ch9_on = false, any_off = false;
        for (const auto& m : msgs) {
            if (m.size() == 3U && m[0] == 0x90U && m[2] > 0U) ch0_on = true;
            if (m.size() == 3U && m[0] == 0x99U && m[2] > 0U) ch9_on = true;
            if (m.size() == 3U && ((m[0] & 0xF0U) == 0x80U || ((m[0] & 0xF0U) == 0x90U && m[2] == 0U))) {
                any_off = true;
            }
        }
        CHECK(ch0_on && ch9_on && any_off);
    };
    const auto usb_m1 = b.drain_usb_midi();
    const auto sam_m1 = b.drain_sam2635_midi();
    check_multi(usb_m1);
    check_multi(sam_m1);
    {
        int wb76 = 0, wb77 = 0;
        for (const auto& m : sam_m1) {
            if (m.size() == 3U && m[0] == 0x99U && m[2] > 0U) {
                if (m[1] == 76U) ++wb76;
                if (m[1] == 77U) ++wb77;
            }
        }
        // 96 PPQN quarter-note metronome: only beat 0 woodblock (76) should fire inside 332 ms at 120 BPM.
        CHECK(wb76 == 1 && wb77 == 0);
        CHECK((dbg_seq()[31] & 0x03U) == 0U);
    }
    b.step_ms(300.0);                              // ~632 ms total: crosses 500 ms beat 1, < 1000 ms beat 2
    {
        int wb76 = 0, wb77 = 0;
        for (const auto& m : b.drain_sam2635_midi()) {
            if (m.size() == 3U && m[0] == 0x99U && m[2] > 0U) {
                if (m[1] == 76U) ++wb76;
                if (m[1] == 77U) ++wb77;
            }
        }
        CHECK(wb76 == 0 && wb77 == 1);
        CHECK((dbg_seq()[31] & 0x03U) == 1U);
    }
    // Disable Metronome (SHIFT + NOTE_REPEAT)
    b.button_press(MpkButton::FULL_LEVEL, 20.0);
    b.button_tap(MpkButton::NOTE_REPEAT, 22.0, 18.0);
    b.button_release(MpkButton::FULL_LEVEL, 20.0);
    CHECK((dbg_seq()[5] & 0x20U) == 0U);

    // 7. Live Overdub while playing, Stop -> active_notes == 0, Mute/Solo, Pattern A/B + Copy/Paste/Double/Clear/Undo, Ext Clock
    b.button_tap(MpkButton::NOTE_REPEAT, 22.0, 12.0);
    CHECK((dbg_seq()[5] & 0x04U) != 0U);           // rec_live = 1
    b.key_tap(17U, 110U, 20.0);                    // F4 = 65 overdubbed live
    b.button_tap(MpkButton::ARP, 22.0, 18.0);      // STOP
    {
        const auto s2 = dbg_seq();
        CHECK((s2[5] & 0x06U) == 0U);              // stopped + rec off
        CHECK(s2[12] == 0U);                       // active_notes_cnt == 0
    }

    // Mute & Solo toggle + restore
    b.button_press(MpkButton::FULL_LEVEL, 20.0);
    b.button_tap(MpkButton::DRUMS, 22.0, 18.0);
    b.button_tap(MpkButton::KEYS, 22.0, 18.0);
    b.button_release(MpkButton::FULL_LEVEL, 20.0);
    {
        const auto s2 = dbg_seq();
        CHECK((s2[10] & (1U << 1U)) != 0U && (s2[11] & (1U << 1U)) != 0U);
    }
    b.button_press(MpkButton::FULL_LEVEL, 20.0);
    b.button_tap(MpkButton::DRUMS, 22.0, 18.0);
    b.button_tap(MpkButton::KEYS, 22.0, 18.0);
    b.button_release(MpkButton::FULL_LEVEL, 20.0);
    {
        const auto s2 = dbg_seq();
        CHECK(s2[10] == 0U && s2[11] == 0U);
    }

    // Joystick X/Y polarity check (ADC ch 14 = Pitch Bend, ADC ch 12 = Mod Wheel CC 1 on M1 Ch 0)
    (void)b.drain_usb_midi();
    b.set_joystick(0.0f, 0.9f, 35.0);
    {
        bool saw_pb_up = false, saw_cc1 = false;
        for (const auto& m : b.drain_usb_midi()) {
            if (m.size() == 3U && m[0] == 0xE0U) {
                const int pb = (m[1] & 0x7FU) | ((m[2] & 0x7FU) << 7U);
                if (pb > 0x3000) saw_pb_up = true;
            }
            if (m.size() == 3U && m[0] == 0xB0U && m[1] == 1U) saw_cc1 = true;
        }
        CHECK(saw_pb_up && !saw_cc1);
    }
    b.set_joystick(0.9f, 0.0f, 35.0);
    {
        bool saw_pb_center = false, saw_cc1_hi = false;
        for (const auto& m : b.drain_usb_midi()) {
            if (m.size() == 3U && m[0] == 0xE0U) {
                const int pb = (m[1] & 0x7FU) | ((m[2] & 0x7FU) << 7U);
                if (pb == 0x2000) saw_pb_center = true;
            }
            if (m.size() == 3U && m[0] == 0xB0U && m[1] == 1U && m[2] > 60U) saw_cc1_hi = true;
        }
        CHECK(saw_pb_center && saw_cc1_hi);
    }
    b.set_joystick(0.0f, 0.0f, 35.0);
    {
        bool saw_cc1_zero = false;
        for (const auto& m : b.drain_usb_midi()) {
            if (m.size() == 3U && m[0] == 0xB0U && m[1] == 1U && m[2] == 0U) saw_cc1_zero = true;
        }
        CHECK(saw_cc1_zero);
    }

    // Knobs K1..K4 Bank A (div via Knob 2) and Bank B (Cutoff CC 74 via Knob 0)
    b.step_ms(25.0);
    b.set_knob(2U, 0.15f, 35.0);
    b.set_knob(2U, 0.90f, 35.0);
    CHECK(dbg_seq()[17] == 7U);                    // 1/32T
    b.button_press(MpkButton::FULL_LEVEL, 20.0);
    b.key_tap(4U, 100U, 20.0);                     // restore div = 4 (1/16)
    b.button_release(MpkButton::FULL_LEVEL, 20.0);
    CHECK(dbg_seq()[17] == 4U);

    b.button_tap(MpkButton::KNOB_BANK, 22.0, 18.0);
    CHECK((dbg_seq()[7] & 0x20U) != 0U);           // Knob Bank B: FX
    b.step_ms(25.0);                               // capture Knob Bank B baselines
    (void)b.drain_usb_midi();
    b.set_knob(0U, 0.20f, 35.0);
    b.set_knob(0U, 0.85f, 35.0);
    {
        bool saw_cc74 = false;
        for (const auto& m : b.drain_usb_midi()) {
            if (m.size() == 3U && m[0] == 0xB0U && m[1] == 74U && m[2] > 90U) saw_cc74 = true;
        }
        CHECK(saw_cc74 && dbg_seq()[22] > 90U);
    }
    b.button_tap(MpkButton::KNOB_BANK, 22.0, 18.0);
    CHECK((dbg_seq()[7] & 0x20U) == 0U);           // restore Knob Bank A: SEQ

    // FAVORITES + Pads: Copy -> Pat B -> Paste -> Double x2 -> Undo -> Clear -> Undo -> Pat A
    b.button_press(MpkButton::FAVORITES, 20.0);
    b.pad_strike(2U);                              // COPY M1 Pat A
    b.pad_strike(1U);                              // PAT B
    CHECK((dbg_seq()[6] & 0x10U) != 0U);
    CHECK(dbg_step(1U, 0U, 1U)[29] == 0U);
    b.pad_strike(3U);                              // PASTE
    CHECK(dbg_seq()[13] == 7U);
    CHECK((dbg_step(1U, 0U, 1U)[25] & 0x7FU) == 60U);
    b.pad_strike(4U);                              // x2 -> 14
    CHECK(dbg_seq()[13] == 14U);
    b.pad_strike(7U);                              // UNDO -> 7
    CHECK(dbg_seq()[13] == 7U);
    b.pad_strike(6U);                              // CLEAR
    CHECK(dbg_step(1U, 0U, 1U)[29] == 0U);
    b.pad_strike(7U);                              // UNDO -> restored
    CHECK((dbg_step(1U, 0U, 1U)[25] & 0x7FU) == 60U);
    b.pad_strike(0U);                              // PAT A
    b.button_release(MpkButton::FAVORITES, 20.0);
    CHECK((dbg_seq()[6] & 0x10U) == 0U);

    // External MIDI Clock (SHIFT + INT_SOUNDS -> 0xFA + 6x 0xF8 -> 0xFC)
    b.button_press(MpkButton::FULL_LEVEL, 20.0);
    b.button_tap(MpkButton::INTERNAL_SOUNDS, 22.0, 18.0);
    b.button_release(MpkButton::FULL_LEVEL, 20.0);
    CHECK((dbg_seq()[5] & 0x40U) != 0U);           // ext_clk = 1
    {
        const uint8_t rt_start[] = {0xFAU, 0xF8U, 0xF8U, 0xF8U, 0xF8U, 0xF8U, 0xF8U};
        for (uint8_t msg : rt_start) {
            b.send_usb_midi(&msg, 1U, 2.0);
        }
        const auto s2 = dbg_seq();
        CHECK((s2[5] & 0x02U) != 0U);
        CHECK(s2[14] >= 1U);                       // advanced at least 1 16th step
        const uint8_t rt_stop = 0xFCU;
        b.send_usb_midi(&rt_stop, 1U, 4.0);
        CHECK((dbg_seq()[5] & 0x02U) == 0U);
    }
    b.button_press(MpkButton::FULL_LEVEL, 20.0);
    b.button_tap(MpkButton::INTERNAL_SOUNDS, 22.0, 18.0);
    b.button_release(MpkButton::FULL_LEVEL, 20.0);

    // 8. Clean Exit via KEYS+DRUMS -> Play Mode restored
    b.button_tap(MpkButton::INTERNAL_SOUNDS, 22.0, 18.0);
    const auto vram_seq = b.oled_ram_framebuffer();
    b.button_press(MpkButton::KEYS, 20.0);
    b.button_tap(MpkButton::DRUMS, 22.0, 18.0);
    b.button_release(MpkButton::KEYS, 20.0);
    b.step_ms(35.0);
    CHECK(dbg_page0()[26] == 0U);
    CHECK(b.oled_ram_framebuffer() != vram_seq);
    CHECK(b.oled().vram() == b.oled_ram_framebuffer());
    CHECK(b.oled().lit_count() > 40);
    (void)b.drain_usb_midi();
    b.key_tap(0U, 100U, 20.0);
    bool play_note_ok = false;
    for (const auto& m : b.drain_usb_midi()) {
        if (m.size() == 3U && m[0] == 0x90U && m[1] == 48U) play_note_ok = true;
    }
    CHECK(play_note_ok);

    // 9. Pre-held Pad + FAVORITES isolation across KEYS+DRUMS entry (no Play AT or fav_load_slot in Seq)
    b.set_pad_pressure(0U, 0.75f);
    b.step_ms(35.0);
    CHECK(b.read_sram_u8(0x20003C68U + 2U) == 1U);
    b.button_press(MpkButton::FAVORITES, 20.0);
    CHECK(b.read_sram_u8(0x20003FB0U) == 1U);

    b.button_press(MpkButton::KEYS, 20.0);
    b.button_tap(MpkButton::DRUMS, 22.0, 18.0);
    b.button_release(MpkButton::KEYS, 20.0);
    CHECK(dbg_page0()[26] == 1U);
    CHECK(b.read_sram_u8(0x20003C68U + 2U) == 0U);
    CHECK(b.read_sram_u8(0x20003FB0U) == 0U);

    (void)b.drain_usb_midi();
    (void)b.drain_sam2635_midi();
    b.step_ms(260.0);
    b.set_pad_pressure(0U, 0.98f);
    b.step_ms(40.0);
    b.set_pad_pressure(0U, 0.55f);
    b.step_ms(40.0);
    for (const auto& m : b.drain_usb_midi()) {
        const uint8_t st = m.empty() ? 0U : (m[0] & 0xF0U);
        CHECK(st != 0xA0U && st != 0xD0U);
    }
    for (const auto& m : b.drain_sam2635_midi()) {
        const uint8_t st = m.empty() ? 0U : (m[0] & 0xF0U);
        CHECK(st != 0xA0U && st != 0xD0U);
    }
    b.set_pad_pressure(0U, 0.0f);
    b.step_ms(35.0);
    b.button_release(MpkButton::FAVORITES, 20.0);

    b.button_press(MpkButton::KEYS, 20.0);
    b.button_tap(MpkButton::DRUMS, 22.0, 18.0);
    b.button_release(MpkButton::KEYS, 20.0);
    b.step_ms(35.0);
    CHECK(dbg_page0()[26] == 0U);
    CHECK(!b.has_fault());
    tu::assert_app_runtime_flash_safety(b, cand);
}

void cuj_cold_boot_usb_version_and_inquiry(const MpkFirmwareImage& cand, const MpkFirmwareImage&) {
    MpkPlayBoard b(cand, true);
    CHECK(!b.boot_from_bootloader());
    CHECK(b.booted() && !b.in_bootloader() && !b.has_fault());
    CHECK(!b.bootloader_region_touched() && !b.usd_region_touched());

    const uint16_t expected_bcd =
        (static_cast<uint16_t>(cand.version_maj) << 8U) | static_cast<uint16_t>(cand.version_min);
    CHECK(b.usb_bcd_device() == expected_bcd);
    tu::cuj_boot_usb_connected(b);

    const uint32_t resets_before = b.sysreset_count();
    b.send_hid_probe(0xC3U, 10.0);
    CHECK(b.sysreset_count() == resets_before);
    CHECK(!b.in_bootloader());

    tu::assert_device_inquiry_version(b, cand);
    tu::assert_app_runtime_flash_safety(b, cand);
}

void cuj_mpk_engine_audio_synthesis(const MpkFirmwareImage& cand, const MpkFirmwareImage&) {
    MpkPlayEngine eng(cand, 48000U, true);
    eng.boot(true);
    const auto snap = eng.read_fast_snapshot();
    CHECK(!snap.faulted && !snap.amp_muted && snap.sam2635_reset_n);

    eng.queue_key(0U, 110U, true);
    const auto key_audio = render_ms(eng, 100.0);
    CHECK(key_audio.all_finite && key_audio.rms > 0.01 && key_audio.peak > 0.05f);
    eng.queue_key(0U, 0U, false);
    render_ms(eng, 120.0);

    eng.queue_pad(0U, 0.85f, true);
    const auto pad_audio = render_ms(eng, 100.0);
    CHECK(pad_audio.all_finite && pad_audio.rms > 0.01);
    eng.queue_pad(0U, 0.0f, false);
    tu::assert_app_runtime_flash_safety(eng.board(), cand);
}

void cuj_low_level_firmware_update_and_rollback(const MpkFirmwareImage& cand, const MpkFirmwareImage& stock) {
    MpkPlayBoard b(stock, true);
    CHECK(!b.boot_from_bootloader());
    CHECK(b.booted() && !b.in_bootloader());

    const std::vector<uint8_t> read02 = {0xF0, 0x47, 0x7F, 0x50, 0x66, 0x00, 0x01, 0x02, 0xF7};
    b.send_sysex(read02.data(), read02.size());
    auto sys_reps = tu::drain_sysex_msgs(b);
    CHECK(sys_reps.size() == 1U && sys_reps[0].size() == 224U);
    std::vector<uint8_t> fav_payload(sys_reps[0].begin() + 8U, sys_reps[0].end() - 1U);
    std::memset(fav_payload.data(), 0, 16U);
    std::memcpy(fav_payload.data(), "FAV: GATEOK ", 12U);
    std::vector<uint8_t> write02 = {0xF0, 0x47, 0x7F, 0x50, 0x64, 0x01, 0x58, 0x02};
    write02.insert(write02.end(), fav_payload.begin(), fav_payload.end());
    write02.push_back(0xF7U);
    b.send_sysex(write02.data(), write02.size(), 25.0);

    b.set_button(MpkButton::KEYS, true);
    b.set_button(MpkButton::PAD_BANK, true);
    CHECK(b.boot_from_bootloader());
    b.set_button(MpkButton::KEYS, false);
    b.set_button(MpkButton::PAD_BANK, false);

    tu::flash_image_via_hid_cuj(b, cand.flash_bytes, true);
    CHECK(!b.bootloader_region_touched() && !b.usd_region_touched() && !b.app_code_region_touched());
    {
        const auto flash_after_cand = b.snapshot_flash();
        CHECK(std::memcmp(flash_after_cand.data(), stock.flash_bytes.data(), 0x0A000U) == 0);
        CHECK(std::memcmp(flash_after_cand.data() + 0x1CBFEU, stock.flash_bytes.data() + 0x1CBFEU, 0x2U) == 0);
        CHECK(std::memcmp(flash_after_cand.data() + 0x1FFF0U, stock.flash_bytes.data() + 0x1FFF0U, 0x6U) == 0);
        CHECK(std::memcmp(flash_after_cand.data() + 0x1FFF8U, stock.flash_bytes.data() + 0x1FFF8U, 0x6U) == 0);
    }

    const uint16_t cand_bcd =
        (static_cast<uint16_t>(cand.version_maj) << 8U) | static_cast<uint16_t>(cand.version_min);
    CHECK(b.usb_bcd_device() == cand_bcd);
    tu::assert_device_inquiry_version(b, cand);

    b.send_sysex(read02.data(), read02.size());
    sys_reps = tu::drain_sysex_msgs(b);
    CHECK(sys_reps.size() == 1U && sys_reps[0].size() == 224U);
    CHECK(std::memcmp(sys_reps[0].data() + 8U, "FAV: GATEOK ", 12U) == 0);

    // Extra normal cold boot on candidate firmware (catches delayed App self-update into < 0x08005000).
    CHECK(!b.boot_from_bootloader());
    CHECK(b.booted() && !b.in_bootloader() && !b.has_fault());
    CHECK(!b.bootloader_region_touched() && !b.usd_region_touched() && !b.app_code_region_touched());
    CHECK(b.usb_bcd_device() == cand_bcd);

    b.set_button(MpkButton::KEYS, true);
    b.set_button(MpkButton::PAD_BANK, true);
    CHECK(b.boot_from_bootloader());
    b.set_button(MpkButton::KEYS, false);
    b.set_button(MpkButton::PAD_BANK, false);

    tu::flash_image_via_hid_cuj(b, stock.flash_bytes, false);
    CHECK(!b.bootloader_region_touched() && !b.usd_region_touched() && !b.app_code_region_touched());
    {
        const auto flash_after_rb = b.snapshot_flash();
        CHECK(std::memcmp(flash_after_rb.data(), stock.flash_bytes.data(), 0x0A000U) == 0);
        CHECK(std::memcmp(flash_after_rb.data() + 0x1CBFEU, stock.flash_bytes.data() + 0x1CBFEU, 0x2U) == 0);
        CHECK(std::memcmp(flash_after_rb.data() + 0x1FFF0U, stock.flash_bytes.data() + 0x1FFF0U, 0x6U) == 0);
        CHECK(std::memcmp(flash_after_rb.data() + 0x1FFF8U, stock.flash_bytes.data() + 0x1FFF8U, 0x6U) == 0);
    }
    const uint16_t stock_bcd =
        (static_cast<uint16_t>(stock.version_maj) << 8U) | static_cast<uint16_t>(stock.version_min);
    CHECK(b.usb_bcd_device() == stock_bcd);
    tu::assert_device_inquiry_version(b, stock);
}

void print_usage(const char* argv0) {
    std::cerr << "Usage: " << argv0 << " <candidate.bin> [--stock <stock.bin>]\n";
}

}  // namespace

int main(int argc, char** argv) {
    std::string candidate_path;
    std::string stock_path = default_firmware_path();

    for (int i = 1; i < argc; ++i) {
        const std::string arg = argv[i];
        if (arg == "-h" || arg == "--help") {
            print_usage(argv[0]);
            return 0;
        }
        if (arg == "--stock") {
            if (i + 1 >= argc) {
                print_usage(argv[0]);
                return 2;
            }
            stock_path = argv[++i];
        } else if (candidate_path.empty() && arg.rfind("--", 0) != 0) {
            candidate_path = arg;
        } else {
            print_usage(argv[0]);
            return 2;
        }
    }

    if (candidate_path.empty() || stock_path.empty()) {
        print_usage(argv[0]);
        return 2;
    }

    try {
        const MpkFirmwareImage cand = load_mpk_firmware_file(candidate_path);
        const MpkFirmwareImage stock = load_mpk_firmware_file(stock_path);

        struct CujCase {
            const char* name;
            void (*fn)(const MpkFirmwareImage&, const MpkFirmwareImage&);
        };
        const CujCase cases[] = {
            {"static_and_bootloader_layout", cuj_static_and_bootloader_layout},
            {"cold_boot_usb_version_and_inquiry", cuj_cold_boot_usb_version_and_inquiry},
            {"standalone_and_low_battery", [](const MpkFirmwareImage& fw, const MpkFirmwareImage&) {
                 tu::cuj_standalone_auto_enables(fw);
                 tu::cuj_low_battery_shutdown(fw);
             }},
            {"keybed_velocity_octaves_and_sustain", [](const MpkFirmwareImage& fw, const MpkFirmwareImage&) {
                 tu::cuj_keybed_velocity_octaves_and_sustain(fw);
             }},
            {"pads_bank_ab_full_level_at_nr", [](const MpkFirmwareImage& fw, const MpkFirmwareImage&) {
                 tu::cuj_pads_bank_ab_full_level_aftertouch_and_nr(fw);
             }},
            {"internal_sounds_and_encoder", [](const MpkFirmwareImage& fw, const MpkFirmwareImage&) {
                 tu::cuj_internal_sounds_and_encoder(fw);
             }},
            {"arpeggiator_and_tap_tempo", [](const MpkFirmwareImage& fw, const MpkFirmwareImage&) {
                 tu::cuj_arpeggiator_and_tap_tempo(fw);
             }},
            {"knobs_volume_and_joystick", [](const MpkFirmwareImage& fw, const MpkFirmwareImage&) {
                 tu::cuj_knobs_volume_and_joystick(fw);
             }},
            {"sysex_and_nvram_cold_reboot", [](const MpkFirmwareImage& fw, const MpkFirmwareImage&) {
                 tu::cuj_sysex_and_nvram_cold_reboot(fw);
             }},
            {"snake_easter_egg", [](const MpkFirmwareImage& fw, const MpkFirmwareImage&) {
                 tu::cuj_snake_easter_egg(fw);
             }},
            {"oled_2s_flash_dma_resync", [](const MpkFirmwareImage& fw, const MpkFirmwareImage&) {
                 tu::cuj_oled_survives_2s_flash_dma_resync(fw);
             }},
            {"mpk_engine_audio_synthesis", cuj_mpk_engine_audio_synthesis},
            {"low_level_firmware_update_and_rollback", cuj_low_level_firmware_update_and_rollback},
            {"software_enter_bootloader_hid", cuj_software_enter_bootloader_hid},
            {"remote_debug_hid_protocol", cuj_remote_debug_hid_protocol},
            {"sequencer_mode", cuj_sequencer_mode},
        };

        tu::CujStackTracker::instance().reset();
        for (const auto& tc : cases) {
            tu::CujStackTracker::instance().begin_case(tc.name);
            std::cout << "[RUN ] " << tc.name << std::flush;
            tc.fn(cand, stock);
            const bool has_stack = tu::CujStackTracker::instance().active_has_sample();
            const StackUsage st = tu::CujStackTracker::instance().end_case();
            std::cout << "\r[PASS] " << tc.name;
            if (has_stack) {
                std::cout << "  [stack peak=" << st.peak_bytes << " B / " << st.stack_size
                          << " B, margin=" << st.free_margin_bytes << " B]";
            }
            std::cout << "\n";
        }
        tu::CujStackTracker::instance().print_summary(std::cout);
        std::cout << "VERIFIED: all " << (sizeof(cases) / sizeof(cases[0]))
                  << " firmware CUJs passed (version=v" << std::hex << std::setfill('0')
                  << std::setw(2) << static_cast<unsigned>(cand.version_maj) << "."
                  << std::setw(2) << static_cast<unsigned>(cand.version_min) << std::dec << ").\n";
        return 0;
    } catch (const std::exception& exc) {
        std::cerr << "\n[FAIL] " << exc.what() << "\n";
        return 1;
    }
}
