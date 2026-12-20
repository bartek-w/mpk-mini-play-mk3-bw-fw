#include "mpk_test_helpers.hpp"

#include <cstring>
#include <iostream>
#include <stdexcept>
#include <string>
#include <vector>

namespace {

using namespace mpk;
namespace tu = mpk::testutil;
#define CHECK MPK_CHECK

void test_loader_and_rejection(const MpkFirmwareImage& fw) {
    CHECK(fw.flash_bytes.size() == MPK_FLASH_SIZE);
    CHECK(fw.app_base == MPK_AT32_APP_BASE);
    CHECK(fw.vid == MPK_AKAI_VID);
    CHECK(fw.pid == MPK_AD21_PID);
    CHECK(fw.version_maj == 0U && fw.version_min == 0x23U);

    const MpkFirmwareImage raw_img = load_mpk_firmware_bytes(fw.flash_bytes.data(), fw.flash_bytes.size());
    CHECK(raw_img.flash_bytes == fw.flash_bytes);

    std::vector<uint8_t> bad = fw.flash_bytes;
    bad[0x1234U] ^= 0x01U;
    bool threw_crc = false;
    try {
        (void)load_mpk_firmware_bytes(bad.data(), bad.size());
    } catch (const std::runtime_error&) {
        threw_crc = true;
    }
    CHECK(threw_crc);

    const uint8_t junk[64] = {'M', 'Z', 0};
    bool threw_pe = false;
    try {
        (void)load_mpk_firmware_bytes(junk, sizeof(junk));
    } catch (const std::runtime_error&) {
        threw_pe = true;
    }
    CHECK(threw_pe);
}

void test_boot_usb_connected_oled_sam2635_and_hid(const MpkFirmwareImage& fw) {
    MpkPlayBoard b(fw, true);
    b.boot();
    tu::cuj_boot_usb_connected(b);
}

void test_stock_v023_ch10_pc10_fault_parity(const MpkFirmwareImage& fw) {
    MpkPlayBoard b(fw, true);
    b.boot();
    const uint8_t bad_pc[2] = {0xC9U, 0x0AU};
    b.send_usb_midi(bad_pc, sizeof(bad_pc), 10.0);
    CHECK(b.has_fault());
    const std::string& msg = b.core().stats().faults.front();
    CHECK(msg.find("2dc6c00") != std::string::npos);
    CHECK(msg.find("8016324") != std::string::npos);
}

void test_systick_hle_parity(const MpkFirmwareImage& fw) {
    MpkPlayBoard b_interp(fw, true);
    b_interp.set_systick_hle(false);
    b_interp.boot();

    MpkPlayBoard b_hle(fw, true);
    b_hle.set_systick_hle(true);
    b_hle.boot();

    auto exercise = [](MpkPlayBoard& b) {
        b.button_tap(MpkButton::INTERNAL_SOUNDS);
        b.key_tap(0U, 100U, 20.0);
        b.key_tap(1U, 64U, 20.0);
        b.encoder_turn(1);
        b.step_ms(20.0);
    };
    exercise(b_interp);
    exercise(b_hle);

    CHECK(b_interp.led_levels() == b_hle.led_levels());
    CHECK(b_interp.oled().vram() == b_hle.oled().vram());
    CHECK(b_interp.live_voice() == b_hle.live_voice());
    CHECK(b_interp.drain_usb_midi() == b_hle.drain_usb_midi());
    CHECK(b_interp.drain_sam2635_midi() == b_hle.drain_sam2635_midi());
    CHECK(b_interp.read_sram_u8(0x2000'3FCDU) == b_hle.read_sram_u8(0x2000'3FCDU));
}

void test_bootloader_flash_v0031_and_rollback_cuj(const MpkFirmwareImage& stock_fw) {
    const std::string fw31_path =
        std::string(MPK_REPO_ROOT) + "/firmware/v00.31/mpk_mini_play_mk3_v00.31_at32.bin";
    const MpkFirmwareImage fw31 = load_mpk_firmware_file(fw31_path);
    CHECK(fw31.version_maj == 0x00U && fw31.version_min == 0x31U);

    // Stage (a): Stock v00.23 cold boot from 0x08000000.
    MpkPlayBoard b(stock_fw, true);
    CHECK(!b.boot_from_bootloader());
    CHECK(b.booted() && !b.in_bootloader());
    CHECK(b.usb_bcd_device() == 0x0023U);

    (void)b.drain_hid_replies();
    b.send_hid_probe(0xC4U, 5.0);
    auto hid_reps = b.drain_hid_replies();
    CHECK(hid_reps.size() == 1U && hid_reps[0][0] == 0x55U && hid_reps[0][1] == 0x49U && hid_reps[0][2] == 0xE4U);

    // App C3 must be ignored (no software App -> Bootloader reboot on stock AD21).
    const uint32_t resets_app = b.sysreset_count();
    b.send_hid_probe(0xC3U, 10.0);
    CHECK(b.sysreset_count() == resets_app);
    CHECK(!b.in_bootloader());

    tu::assert_device_inquiry_version(b, stock_fw);

    // Write custom Favorite Slot 1 via SysEx 0x64 (must survive firmware flash).
    const std::vector<uint8_t> read02 = {0xF0, 0x47, 0x7F, 0x50, 0x66, 0x00, 0x01, 0x02, 0xF7};
    b.send_sysex(read02.data(), read02.size());
    auto sys_reps = tu::drain_sysex_msgs(b);
    CHECK(sys_reps.size() == 1U && sys_reps[0].size() == 224U);
    std::vector<uint8_t> fav_payload(sys_reps[0].begin() + 8U, sys_reps[0].end() - 1U);
    CHECK(fav_payload.size() == MPK_PRESET_BYTES);
    std::memset(fav_payload.data(), 0, 16U);
    std::memcpy(fav_payload.data(), "FAV: FLASHOK", 12U);
    fav_payload[205] = 42U;
    fav_payload[206] = 5U;
    std::vector<uint8_t> write02 = {0xF0, 0x47, 0x7F, 0x50, 0x64, 0x01, 0x58, 0x02};
    write02.insert(write02.end(), fav_payload.begin(), fav_payload.end());
    write02.push_back(0xF7U);
    b.send_sysex(write02.data(), write02.size(), 25.0);

    // Enter Bootloader by holding KEYS + PAD_BANK across reset.
    b.set_button(MpkButton::KEYS, true);
    b.set_button(MpkButton::PAD_BANK, true);
    CHECK(b.boot_from_bootloader());
    b.set_button(MpkButton::KEYS, false);
    b.set_button(MpkButton::PAD_BANK, false);
    CHECK(b.in_bootloader());

    std::array<uint8_t, 32> c4{};
    c4[0] = 0x55U;
    c4[1] = 0x4FU;
    c4[2] = 0xC4U;
    hid_reps = tu::send_bl_cmd(b, c4);
    CHECK(hid_reps.size() == 1U && hid_reps[0][2] == 0xF4U && hid_reps[0][3] == 0x00U &&
          hid_reps[0][4] == 0x23U && hid_reps[0][31] == 0x02U);

    // Stage (b): Flash v00.31 via HID with negative + mid-flash-reset checks -> auto-reboots into v00.31 App.
    tu::flash_image_via_hid_cuj(b, fw31.flash_bytes, true);

    // Stage (c): Verify running v00.31 App behavior + preserved Favorites + OLED resync.
    CHECK(b.usb_bcd_device() == 0x0031U);
    (void)b.drain_hid_replies();
    b.send_hid_probe(0xC4U, 5.0);
    hid_reps = b.drain_hid_replies();
    CHECK(hid_reps.size() == 1U && hid_reps[0][2] == 0xE4U);

    tu::assert_device_inquiry_version(b, fw31);

    b.send_sysex(read02.data(), read02.size());
    sys_reps = tu::drain_sysex_msgs(b);
    CHECK(sys_reps.size() == 1U && sys_reps[0].size() == 224U);
    CHECK(std::memcmp(sys_reps[0].data() + 8U, "FAV: FLASHOK", 12U) == 0);
    CHECK(sys_reps[0][8U + 205U] == 42U);
    CHECK(sys_reps[0][8U + 206U] == 5U);

    b.button_tap(MpkButton::INTERNAL_SOUNDS);
    b.step_ms(2400.0);
    const auto vram_before_enc = b.oled().vram();
    b.encoder_turn(3);
    b.step_ms(40.0);
    CHECK(b.oled().vram() != vram_before_enc);

    // Re-enter Bootloader, verify C4 reports 00 31, and roll back cleanly to stock v00.23.
    b.set_button(MpkButton::KEYS, true);
    b.set_button(MpkButton::PAD_BANK, true);
    CHECK(b.boot_from_bootloader());
    b.set_button(MpkButton::KEYS, false);
    b.set_button(MpkButton::PAD_BANK, false);

    hid_reps = tu::send_bl_cmd(b, c4);
    CHECK(hid_reps.size() == 1U && hid_reps[0][2] == 0xF4U && hid_reps[0][3] == 0x00U &&
          hid_reps[0][4] == 0x31U && hid_reps[0][31] == 0x02U);

    tu::flash_image_via_hid_cuj(b, stock_fw.flash_bytes, false);
    CHECK(b.usb_bcd_device() == 0x0023U);
    tu::assert_device_inquiry_version(b, stock_fw);
}

void test_board_flash_and_usd_safety_guards(const MpkFirmwareImage& fw) {
    // 1. Reset state: OPLK (0x80) set and all protection flags clean.
    MpkPlayBoard b1(fw, true);
    CHECK((b1.core().mem_read32(0x4002'2010U) & 0x80U) != 0U);
    CHECK(!b1.bootloader_region_touched());
    CHECK(!b1.usd_region_touched());
    CHECK(!b1.app_code_region_touched());

    // 2. Unlocked BANKERS | ERSTR mass erase wipes Flash and trips BL + app-code flags.
    b1.core().mem_write32(0x4002'2004U, 0x4567'0123U);
    b1.core().mem_write32(0x4002'2004U, 0xCDEF'89ABU);
    CHECK((b1.core().mem_read32(0x4002'2010U) & 0x80U) == 0U);
    b1.core().mem_write32(0x4002'2010U, 0x44U);
    CHECK(b1.bootloader_region_touched());
    CHECK(b1.app_code_region_touched());
    CHECK(b1.min_flash_erased_addr() == MPK_FLASH_BASE);
    CHECK(b1.core().mem_read8(MPK_FLASH_BASE) == 0xFFU);

    // 3. FLASH_USD_UNLOCK + FAP_HL_DIS mark usd_region_touched() and set USDULKS.
    MpkPlayBoard b2(fw, true);
    b2.core().mem_write32(0x4002'2008U, 0x4567'0123U);
    b2.core().mem_write32(0x4002'2008U, 0xCDEF'89ABU);
    CHECK(b2.usd_region_touched());
    CHECK((b2.core().mem_read32(0x4002'2010U) & 0x200U) != 0U);

    MpkPlayBoard b3(fw, true);
    b3.core().mem_write32(0x4002'2010U, 0x0001'0080U);  // FAP_HL_DIS (bit 16)
    CHECK(b3.usd_region_touched());
    CHECK(!b3.bootloader_region_touched());

    // 4. SLIB unlock sets slib_ulkf + usd_region_touched; BTM set trips both USD + BL flags.
    MpkPlayBoard b4(fw, true);
    b4.core().mem_write32(0x4002'2170U, 0xA35F'6D24U);  // FLASH->slib_unlock = SLIB_UNLOCK_KEY
    CHECK(b4.usd_region_touched());
    CHECK(!b4.bootloader_region_touched());
    CHECK((b4.core().mem_read32(0x4002'2080U) & 0x04U) != 0U);
    b4.core().mem_write32(0x4002'216CU, 0x01U);  // FLASH->btm_mode_set
    CHECK(b4.bootloader_region_touched());

    // 5. Booted App erasing Staged BL (0x08005000) or programming App code (0x08010000) trips app_code_region_touched.
    MpkPlayBoard b_erase(fw, true);
    b_erase.boot();
    b_erase.core().mem_write32(0x4002'2004U, 0x4567'0123U);
    b_erase.core().mem_write32(0x4002'2004U, 0xCDEF'89ABU);
    b_erase.core().mem_write32(0x4002'2014U, 0x0800'5000U);
    b_erase.core().mem_write32(0x4002'2010U, 0x42U);
    CHECK(b_erase.app_code_region_touched());
    CHECK(!b_erase.bootloader_region_touched());
    CHECK(b_erase.min_flash_erased_addr() == 0x0800'5000U);

    MpkPlayBoard b_prog(fw, true);
    b_prog.boot();
    b_prog.core().mem_write32(0x4002'2004U, 0x4567'0123U);
    b_prog.core().mem_write32(0x4002'2004U, 0xCDEF'89ABU);
    b_prog.core().mem_write32(0x4002'2010U, 0x01U);  // FPRGM
    b_prog.core().mem_write32(0x0801'0000U, 0x0000'0000U);
    CHECK(b_prog.app_code_region_touched());
    CHECK(!b_prog.bootloader_region_touched());
    CHECK(b_prog.min_flash_written_addr() == 0x0801'0000U);
}

void test_stack_watermark_and_overflow_guard(const MpkFirmwareImage& fw) {
    MpkPlayBoard b(fw, true);
    b.boot();
    const StackUsage ok = tu::assert_app_stack_safety(b);
    CHECK(ok.canary_armed);
    CHECK(!ok.overflowed);
    CHECK(ok.stack_top == MPK_APP_STACK_TOP);
    CHECK(ok.stack_base == MPK_APP_STACK_BASE);
    CHECK(ok.sp_peak_bytes > 0U && ok.canary_touched_bytes > 0U);
    CHECK(ok.free_margin_bytes >= tu::kMinStackMarginBytes);

    // 1. Margin violation: clobber canary 16 bytes above stack base -> margin=16 < 1024 -> must throw!
    b.core().mem_write8(MPK_APP_STACK_BASE + 16U, 0x00U);
    const StackUsage low_margin = b.app_stack_usage();
    CHECK(!low_margin.overflowed);
    CHECK(low_margin.canary_touched_bytes == MPK_APP_STACK_SIZE - 16U);
    CHECK(low_margin.free_margin_bytes == 16U);
    bool threw_margin = false;
    try {
        (void)tu::assert_app_stack_safety(b);
    } catch (const tu::AssertFailure&) {
        threw_margin = true;
    }
    CHECK(threw_margin);

    // 2. Hard overflow: clobber stack base canary byte itself -> overflowed=true, margin=0 -> must throw!
    b.core().mem_write8(MPK_APP_STACK_BASE, 0x00U);
    const StackUsage ovf = b.app_stack_usage();
    CHECK(ovf.overflowed);
    CHECK(ovf.free_margin_bytes == 0U);
    bool threw_ovf = false;
    try {
        (void)tu::assert_app_stack_safety(b, 0U);
    } catch (const tu::AssertFailure&) {
        threw_ovf = true;
    }
    CHECK(threw_ovf);
}

}  // namespace

int main() {
    const std::string fw_path = default_firmware_path();
    if (fw_path.empty()) {
        std::cerr << "MPK_REPO_ROOT not compiled\n";
        return 1;
    }
    const MpkFirmwareImage fw = load_mpk_firmware_file(fw_path);

    struct TestCase {
        const char* name;
        void (*fn)(const MpkFirmwareImage&);
    };
    const TestCase cases[] = {
        {"loader_and_rejection", test_loader_and_rejection},
        {"boot_usb_connected_oled_sam2635_and_hid", test_boot_usb_connected_oled_sam2635_and_hid},
        {"boot_standalone_auto_enables", tu::cuj_standalone_auto_enables},
        {"low_battery_shutdown", tu::cuj_low_battery_shutdown},
        {"keybed_velocity_octaves_and_sustain", tu::cuj_keybed_velocity_octaves_and_sustain},
        {"pads_bank_ab_full_level_aftertouch_and_nr", tu::cuj_pads_bank_ab_full_level_aftertouch_and_nr},
        {"internal_sounds_and_encoder", tu::cuj_internal_sounds_and_encoder},
        {"arpeggiator_and_tap_tempo", tu::cuj_arpeggiator_and_tap_tempo},
        {"knobs_volume_and_joystick", tu::cuj_knobs_volume_and_joystick},
        {"sysex_and_nvram_cold_reboot", tu::cuj_sysex_and_nvram_cold_reboot},
        {"snake_easter_egg", tu::cuj_snake_easter_egg},
        {"stock_v023_ch10_pc10_fault_parity", test_stock_v023_ch10_pc10_fault_parity},
        {"systick_hle_parity", test_systick_hle_parity},
        {"oled_survives_2s_flash_dma_resync", tu::cuj_oled_survives_2s_flash_dma_resync},
        {"bootloader_flash_v0031_and_rollback_cuj", test_bootloader_flash_v0031_and_rollback_cuj},
        {"board_flash_and_usd_safety_guards", test_board_flash_and_usd_safety_guards},
        {"stack_watermark_and_overflow_guard", test_stack_watermark_and_overflow_guard},
    };

    tu::CujStackTracker::instance().reset();
    for (const auto& tc : cases) {
        tu::CujStackTracker::instance().begin_case(tc.name);
        std::cout << "[RUN ] " << tc.name << std::flush;
        tc.fn(fw);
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
    std::cout << "All " << (sizeof(cases) / sizeof(cases[0])) << " mpk_core_tests passed.\n";
    return 0;
}
