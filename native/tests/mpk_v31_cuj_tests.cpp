#include "mpk/mpk_board.hpp"
#include "mpk/mpk_loader.hpp"
#include "mpk_test_helpers.hpp"

#include <algorithm>
#include <array>
#include <cmath>
#include <cstdint>
#include <cstring>
#include <iomanip>
#include <iostream>
#include <set>
#include <sstream>
#include <string>
#include <vector>

namespace {

using namespace mpk;
namespace tu = mpk::testutil;
#define CHECK MPK_CHECK

std::string v31_fw_path() {
    return std::string(MPK_REPO_ROOT) + "/firmware/v00.31/mpk_mini_play_mk3_v00.31_at32.bin";
}

std::string stock_fw_path() {
    return std::string(MPK_REPO_ROOT) + "/firmware/v00.23/mpk_mini_play_mk3_v00.23_at32.bin";
}

struct TimedMsg {
    uint64_t tick = 0ULL;  // 50 kHz (20 us per tick)
    std::vector<uint8_t> bytes;
};

struct TimedCapture {
    MpkPlayBoard* board = nullptr;
    std::vector<TimedMsg> sam;
    std::vector<TimedMsg> usb;
    bool saw_f5_on_sam = false;
    bool saw_bad_drum_pc = false;

    static bool is_valid_gs_drum_pc(uint8_t pc) noexcept {
        static constexpr std::array<uint8_t, 10> kValid = {0U, 8U, 16U, 24U, 25U, 32U, 40U, 48U, 56U, 127U};
        return std::find(kValid.begin(), kValid.end(), pc) != kValid.end();
    }

    static void on_sam(const uint8_t* msg, size_t len, void* ctx) {
        auto* self = static_cast<TimedCapture*>(ctx);
        if (len == 0U) return;
        for (size_t i = 0U; i < len; ++i) {
            if (msg[i] == 0xF5U) {
                self->saw_f5_on_sam = true;
            }
        }
        if (len == 2U && msg[0] == 0xC9U && !is_valid_gs_drum_pc(msg[1])) {
            self->saw_bad_drum_pc = true;
        }
        self->sam.push_back(TimedMsg{self->board->tick_count(), std::vector<uint8_t>(msg, msg + len)});
    }

    static void on_usb(const uint8_t* msg, size_t len, void* ctx) {
        auto* self = static_cast<TimedCapture*>(ctx);
        if (len == 0U) return;
        self->usb.push_back(TimedMsg{self->board->tick_count(), std::vector<uint8_t>(msg, msg + len)});
    }

    void attach(MpkPlayBoard& b) {
        board = &b;
        b.set_capture_streams(true);
        b.set_sam2635_midi_callback(&TimedCapture::on_sam, this);
        b.set_usb_midi_callback(&TimedCapture::on_usb, this);
    }

    void clear() {
        sam.clear();
        usb.clear();
        if (board != nullptr) {
            (void)board->drain_sam2635_midi();
            (void)board->drain_usb_midi();
        }
    }

    void assert_protocol_invariants(const MpkPlayBoard& b) const {
        CHECK(!saw_f5_on_sam);
        CHECK(!saw_bad_drum_pc);
        CHECK(!b.has_fault());
    }
};

struct NoteEv {
    uint64_t tick = 0ULL;
    uint8_t note = 0U;
    uint8_t vel = 0U;
};

struct CcEv {
    uint64_t tick = 0ULL;
    uint8_t val = 0U;
};

std::vector<NoteEv> filter_note_ons(const std::vector<TimedMsg>& stream, uint8_t ch) {
    std::vector<NoteEv> out;
    const uint8_t st = static_cast<uint8_t>(0x90U | (ch & 0x0FU));
    for (const auto& m : stream) {
        if (m.bytes.size() == 3U && m.bytes[0] == st && m.bytes[2] > 0U) {
            out.push_back(NoteEv{m.tick, m.bytes[1], m.bytes[2]});
        }
    }
    return out;
}

std::vector<NoteEv> filter_note_offs(const std::vector<TimedMsg>& stream, uint8_t ch) {
    std::vector<NoteEv> out;
    const uint8_t st8 = static_cast<uint8_t>(0x80U | (ch & 0x0FU));
    const uint8_t st9 = static_cast<uint8_t>(0x90U | (ch & 0x0FU));
    for (const auto& m : stream) {
        if (m.bytes.size() == 3U &&
            (m.bytes[0] == st8 || (m.bytes[0] == st9 && m.bytes[2] == 0U))) {
            out.push_back(NoteEv{m.tick, m.bytes[1], 0U});
        }
    }
    return out;
}

std::vector<CcEv> filter_ccs(const std::vector<TimedMsg>& stream, uint8_t ch, uint8_t cc) {
    std::vector<CcEv> out;
    const uint8_t st = static_cast<uint8_t>(0xB0U | (ch & 0x0FU));
    for (const auto& m : stream) {
        if (m.bytes.size() == 3U && m.bytes[0] == st && m.bytes[1] == cc) {
            out.push_back(CcEv{m.tick, m.bytes[2]});
        }
    }
    return out;
}

std::vector<uint8_t> filter_pcs(const std::vector<TimedMsg>& stream, uint8_t ch) {
    std::vector<uint8_t> out;
    const uint8_t st = static_cast<uint8_t>(0xC0U | (ch & 0x0FU));
    for (const auto& m : stream) {
        if (m.bytes.size() == 2U && m.bytes[0] == st) {
            out.push_back(m.bytes[1]);
        }
    }
    return out;
}

std::vector<CcEv> filter_ch_at(const std::vector<TimedMsg>& stream, uint8_t ch) {
    std::vector<CcEv> out;
    const uint8_t st = static_cast<uint8_t>(0xD0U | (ch & 0x0FU));
    for (const auto& m : stream) {
        if (m.bytes.size() == 2U && m.bytes[0] == st) {
            out.push_back(CcEv{m.tick, m.bytes[1]});
        }
    }
    return out;
}

bool has_exact_msg(const std::vector<TimedMsg>& stream, const std::vector<uint8_t>& needle) {
    for (const auto& m : stream) {
        if (m.bytes == needle) return true;
    }
    return false;
}

std::vector<uint8_t> make_gs_part_mode_sysex(uint8_t ch, bool is_drum) {
    const uint8_t c = ch & 0x0FU;
    const uint8_t p = (c == 9U) ? 0U : ((c < 9U) ? static_cast<uint8_t>(c + 1U) : c);
    const uint8_t p_byte = static_cast<uint8_t>(0x10U | p);
    const uint8_t val = is_drum ? 0x01U : 0x00U;
    const uint8_t sum = static_cast<uint8_t>((0x40U + p_byte + 0x15U + val) & 0x7FU);
    const uint8_t ck = static_cast<uint8_t>((128U - sum) & 0x7FU);
    return {0xF0U, 0x41U, 0x10U, 0x42U, 0x12U, 0x40U, p_byte, 0x15U, val, ck, 0xF7U};
}

bool has_gs_voice_reserve_sysex(const std::vector<TimedMsg>& stream) {
    static const std::vector<uint8_t> kVoiceReserve = {
        0xF0U, 0x41U, 0x10U, 0x42U, 0x12U, 0x40U, 0x01U, 0x10U,
        0U, 0U, 0U, 0U, 0U, 0U, 0U, 0U, 0U, 0U, 0U, 0U, 0U, 0U, 0U, 2U,
        0x2DU, 0xF7U,
    };
    return has_exact_msg(stream, kVoiceReserve);
}

bool has_any_sysex(const std::vector<TimedMsg>& stream) {
    for (const auto& m : stream) {
        if (!m.bytes.empty() && m.bytes.front() == 0xF0U) return true;
    }
    return false;
}

bool has_any_note_or_at(const std::vector<TimedMsg>& stream) {
    for (const auto& m : stream) {
        if (m.bytes.size() < 2U) continue;
        const uint8_t hi = m.bytes[0] & 0xF0U;
        if (hi == 0x80U || hi == 0x90U || hi == 0xA0U || hi == 0xD0U) {
            return true;
        }
    }
    return false;
}

double ticks_to_ms(uint64_t ticks) noexcept {
    return static_cast<double>(ticks) * 0.02;  // 20 us per tick
}

// OLED structural detectors (purely inspecting 128x32 OLED VRAM at 0x20002DC0)
// Matches sleek non-XOR progress bar on Pages 2 & 3:
// - Fixed beat tick marks at x = 0, 32, 64, 96, 127: p2 |= 0x0E (y=17..19), p3 |= 0x70 (y=28..30)
// - Overview/Selected (style 0): Page 1 all 0x00, p2 in {0x00,0x80}, p3 in {0x01,0x03}
// - Count-In          (style 1): Page 1 dotted 0x04, p2 in {0x00,0xC0}, p3 in {0x01,0x03}
// - Recording         (style 2): Page 1 solid  0x04, p2 in {0x00,0xE0}, p3 in {0x01,0x07}
bool is_sleek_bar_vram(
    const std::array<uint8_t, Ssd1306Display::FB_SIZE>& fb,
    uint8_t p2_fill,
    uint8_t p3_fill,
    uint8_t segs = 4U) {
    std::array<bool, 128> is_tick{};
    is_tick[0U] = true;
    is_tick[127U] = true;
    for (uint8_t i = 1U; i < segs; ++i) {
        is_tick[(static_cast<uint32_t>(i) * 128U) / segs] = true;
    }
    int header_lit = 0;
    for (uint8_t x = 0U; x < 128U; ++x) {
        if (fb[x] != 0U) ++header_lit;
        uint8_t b2 = fb[256U + x];
        uint8_t b3 = fb[384U + x];
        if (is_tick[x]) {
            if ((b2 & 0x0EU) != 0x0EU || (b3 & 0x70U) != 0x70U) return false;
            b2 = static_cast<uint8_t>(b2 & ~0x0EU);
            b3 = static_cast<uint8_t>(b3 & ~0x70U);
        }
        const bool b2_ok = (b2 == 0x00U || b2 == p2_fill);
        const bool b3_ok = (b3 == 0x01U || b3 == p3_fill);
        if (!b2_ok || !b3_ok) return false;
    }
    return header_lit >= 15;
}

bool is_page3_metro_bars_vram(
    const std::array<uint8_t, Ssd1306Display::FB_SIZE>& fb,
    uint8_t expect_num_bars = 0U,
    int8_t* out_active_step = nullptr) {
    auto match_mode = [&](uint8_t num_bars) -> bool {
        const uint8_t start_x = (num_bars == 6U) ? 8U : 16U;
        const uint8_t pitch_x = (num_bars == 6U) ? 20U : 28U;
        int active_count = 0;
        int8_t active_idx = -1;
        for (uint8_t x = 0U; x < 128U; ++x) {
            const uint8_t b = fb[384U + x];
            bool in_bar = false;
            uint8_t idx = 0U;
            if (x >= start_x) {
                const uint8_t rel = static_cast<uint8_t>(x - start_x);
                idx = static_cast<uint8_t>(rel / pitch_x);
                const uint8_t off = static_cast<uint8_t>(rel % pitch_x);
                if (idx < num_bars && off < 12U) {
                    in_bar = true;
                }
            }
            if (!in_bar) {
                if (b != 0x00U) return false;
            } else {
                const uint8_t hi = (idx == 0U) ? 0xF0U : 0xE0U;
                if (b != 0x80U && b != hi) return false;
                if (((x - start_x) % pitch_x) == 0U && b == hi) {
                    ++active_count;
                    active_idx = static_cast<int8_t>(idx);
                }
            }
        }
        if (active_count != 1) return false;
        if (out_active_step != nullptr) *out_active_step = active_idx;
        return true;
    };
    if (expect_num_bars == 4U) return match_mode(4U);
    if (expect_num_bars == 6U) return match_mode(6U);
    return match_mode(4U) || match_mode(6U);
}

bool has_status_circle_vram(const std::array<uint8_t, Ssd1306Display::FB_SIZE>& fb, bool solid) {
    const uint8_t mid = solid ? 0x7EU : 0x42U;
    return fb[0U] == 0x3CU && fb[1U] == mid && fb[2U] == mid &&
           fb[3U] == mid && fb[4U] == mid && fb[5U] == 0x3CU;
}

bool has_2x_digit_box_lit(const std::array<uint8_t, Ssd1306Display::FB_SIZE>& fb) {
    int lit = 0;
    for (uint8_t x = 100U; x < 124U; ++x) {
        if ((fb[128U + x] & 0xFEU) != 0U || (fb[256U + x] & 0x7FU) != 0U) {
            ++lit;
        }
    }
    return lit >= 4;
}

bool is_fullscreen_count_in_vram(const std::array<uint8_t, Ssd1306Display::FB_SIZE>& fb) {
    if (!has_status_circle_vram(fb, false)) return false;
    if (!is_page3_metro_bars_vram(fb)) return false;
    if (!has_2x_digit_box_lit(fb)) return false;
    // "GET READY" on Page 2 (x=9..62)
    int get_ready_lit = 0;
    for (uint8_t x = 9U; x < 62U; ++x) {
        if (fb[256U + x] != 0U) ++get_ready_lit;
    }
    return get_ready_lit >= 20;
}

bool is_fullscreen_recording_vram(const std::array<uint8_t, Ssd1306Display::FB_SIZE>& fb) {
    if (!has_status_circle_vram(fb, true)) return false;
    if (!is_page3_metro_bars_vram(fb)) return false;
    if (!has_2x_digit_box_lit(fb)) return false;
    // Middle-left (Pages 1 & 2, x=0..87) must be completely clean (no 'BAR', no KEYS/DRUMS/WAIT, no smooth bar)
    for (uint8_t x = 0U; x < 88U; ++x) {
        if (fb[128U + x] != 0U || fb[256U + x] != 0U) return false;
    }
    return true;
}

bool is_fullscreen_bar_vram(const std::array<uint8_t, Ssd1306Display::FB_SIZE>& fb) {
    return is_fullscreen_count_in_vram(fb) || is_fullscreen_recording_vram(fb);
}

bool is_looper_arm_vram(const std::array<uint8_t, Ssd1306Display::FB_SIZE>& fb) {
    // Blank 6x6 icon slot at x=0..5, Page 3 metro bars, "WAIT NEXT BAR" on Page 2, clean Page 1
    for (uint8_t x = 0U; x < 6U; ++x) {
        if (fb[x] != 0U) return false;
    }
    if (!is_page3_metro_bars_vram(fb)) return false;
    for (uint8_t x = 0U; x < 128U; ++x) {
        if (fb[128U + x] != 0U) return false;
    }
    int wait_lit = 0;
    for (uint8_t x = 9U; x < 87U; ++x) {
        if (fb[256U + x] != 0U) ++wait_lit;
    }
    return wait_lit >= 25;
}

char overview_pad_cell_state(const std::array<uint8_t, Ssd1306Display::FB_SIZE>& fb, uint8_t pad_idx) {
    // Right-side 2x4 pad map (x=73..125, Pages 0..2, 11x9 cells, 3 px gaps):
    // Top = PAD 5..8 (y=1..9: P0=0xFE, P1=0x03), Bottom = PAD 1..4 (y=13..21: P1=0xE0, P2=0x3F)
    const bool top = (pad_idx >= 4U);
    const uint8_t x0 = static_cast<uint8_t>(73U + (pad_idx & 3U) * 14U);
    const uint8_t full_a = top ? 0xFEU : 0xE0U;
    const uint8_t full_b = top ? 0x03U : 0x3FU;
    const uint8_t edge_a = top ? 0x02U : 0x20U;
    const uint8_t edge_b = top ? 0x02U : 0x20U;
    const uint8_t dash_a = top ? 0x20U : 0x00U;
    const uint8_t dash_b = top ? 0x00U : 0x02U;
    bool all_full = true, is_muted = true, is_empty = true;
    for (uint8_t dx = 0U; dx < 11U; ++dx) {
        if ((fb[128U + x0 + dx] & 0x1CU) != 0U) return '?';  // Vertical 3-px gap y=10..12 must be blank
        const uint8_t va = top ? fb[x0 + dx] : static_cast<uint8_t>(fb[128U + x0 + dx] & 0xE0U);
        const uint8_t vb = top ? static_cast<uint8_t>(fb[128U + x0 + dx] & 0x03U) : fb[256U + x0 + dx];
        if (va != full_a || vb != full_b) all_full = false;
        const bool side = (dx == 0U || dx == 10U);
        const uint8_t exp_ma = side ? full_a : edge_a;
        const uint8_t exp_mb = side ? full_b : edge_b;
        if (va != exp_ma || vb != exp_mb) is_muted = false;
        const uint8_t exp_ea = (dx >= 3U && dx <= 7U) ? dash_a : 0x00U;
        const uint8_t exp_eb = (dx >= 3U && dx <= 7U) ? dash_b : 0x00U;
        if (va != exp_ea || vb != exp_eb) is_empty = false;
    }
    if (all_full) return 'P';
    if (is_muted) return 'M';
    if (is_empty) return '.';
    return '?';
}

bool is_looper_metro_overview_vram(const std::array<uint8_t, Ssd1306Display::FB_SIZE>& fb) {
    // Either Idle LOOPER Overview (Left MEM/VOL/Q + Right 2x4 pad grid + Page 3 metro)
    // or ARM screen (WAIT NEXT BAR + Page 3 metro)
    if (is_looper_arm_vram(fb)) return true;
    if (!is_page3_metro_bars_vram(fb)) return false;
    // Left stats (x=0..65): Row 0 MEM, Row 1 VOL, Row 2 Q
    int p0_lit = 0, p1_lit = 0, p2_lit = 0;
    for (uint8_t x = 0U; x <= 65U; ++x) {
        if (fb[x] != 0U) ++p0_lit;
        if (fb[128U + x] != 0U) ++p1_lit;
        if (fb[256U + x] != 0U) ++p2_lit;
    }
    if (p0_lit < 12 || p1_lit < 12 || p2_lit < 12) return false;
    // Clean separator gap x=66..72 and right margin x=126..127 must be blank on Pages 0..2
    for (uint8_t x = 66U; x <= 72U; ++x) {
        if (fb[x] != 0U || fb[128U + x] != 0U || fb[256U + x] != 0U) return false;
    }
    for (uint8_t x = 126U; x < 128U; ++x) {
        if (fb[x] != 0U || fb[128U + x] != 0U || fb[256U + x] != 0U) return false;
    }
    // Horizontal 3-px gaps between pad columns (84..86, 98..100, 112..114) must be blank on Pages 0..2
    for (uint8_t col = 0U; col < 3U; ++col) {
        const uint8_t gx0 = static_cast<uint8_t>(84U + col * 14U);
        for (uint8_t dx = 0U; dx < 3U; ++dx) {
            if (fb[gx0 + dx] != 0U || fb[128U + gx0 + dx] != 0U || fb[256U + gx0 + dx] != 0U) return false;
        }
    }
    // All 8 pad cells must be valid '.', 'M', or 'P'
    for (uint8_t p = 0U; p < 8U; ++p) {
        if (overview_pad_cell_state(fb, p) == '?') return false;
    }
    return true;
}

bool is_looper_bottom_bar_vram(
    const std::array<uint8_t, Ssd1306Display::FB_SIZE>& fb,
    uint8_t segs = 4U) {
    if (!is_sleek_bar_vram(fb, 0x80U, 0x03U, segs)) return false;
    for (uint8_t x = 0U; x < 128U; ++x) {
        if (fb[128U + x] != 0x00U) return false;
    }
    return true;
}

bool is_looper_delete_warn_vram(const std::array<uint8_t, Ssd1306Display::FB_SIZE>& fb) {
    if (!is_sleek_bar_vram(fb, 0xE0U, 0x07U, 2U)) return false;
    for (uint8_t x = 0U; x < 128U; ++x) {
        if (fb[128U + x] != 0x00U) return false;
    }
    return true;
}

void set_bpm_via_tap_encoder(MpkPlayBoard& b, uint16_t target_bpm) {
    // Fast, deterministic BPM adjustment using real hardware TAP_TEMPO + Encoder.
    uint16_t cur = tu::read_sram_u16(b, 0x2000'3DE8U);
    if (cur == target_bpm) return;
    b.button_press(MpkButton::TAP_TEMPO, 15.0);
    while (cur != target_bpm) {
        const int diff = static_cast<int>(target_bpm) - static_cast<int>(cur);
        const int step = (diff > 0) ? 1 : -1;
        b.encoder_turn(step, 14.0);
        cur = tu::read_sram_u16(b, 0x2000'3DE8U);
        if ((step > 0 && cur >= 240U) || (step < 0 && cur <= 40U)) break;
    }
    b.button_release(MpkButton::TAP_TEMPO, 15.0);
}

// Wait until COUNT_IN begins (detected via full-screen bar OLED + Ch 16 Beat 1 downbeat)
// and then wait until RECORDING begins (detected via the 'start' Beat 1 downbeat click at end of COUNT_IN).
struct RecStartResult {
    uint64_t count_in_start_tick = 0ULL;
    uint64_t rec_start_tick = 0ULL;
    size_t count_in_clicks = 0U;
    bool saw_fullscreen_count_in = false;
    bool saw_fullscreen_recording = false;
};

RecStartResult wait_arm_through_count_in_to_rec(
    MpkPlayBoard& b,
    TimedCapture& cap,
    double max_wait_ms = 6500.0) {
    RecStartResult r{};
    // Phase 1: Wait until full-screen bar appears (COUNT_IN starts).
    double elapsed = 0.0;
    while (elapsed < max_wait_ms) {
        if (is_fullscreen_count_in_vram(b.oled_ram_framebuffer())) {
            r.saw_fullscreen_count_in = true;
            r.count_in_start_tick = b.tick_count();
            break;
        }
        b.step_ms(5.0);
        elapsed += 5.0;
    }
    CHECK(r.saw_fullscreen_count_in);

    // Find the Beat 1 downbeat click (note 76, vel 120 on Ch 16) that started COUNT_IN.
    // It may have fired up to ~120 ms earlier during pad/button release, or up to ~30 ms later if armed on bar_tick==0.
    uint64_t first_db_tick = 0ULL;
    for (int wait_i = 0; wait_i < 10 && first_db_tick == 0ULL; ++wait_i) {
        const auto m_ons = filter_note_ons(cap.sam, 15U);
        for (auto it = m_ons.rbegin(); it != m_ons.rend(); ++it) {
            if (it->note == 76U && it->vel == 120U &&
                it->tick + 6000ULL >= r.count_in_start_tick) {
                first_db_tick = it->tick;
                break;
            }
        }
        if (first_db_tick == 0ULL) {
            b.step_ms(5.0);
        }
    }
    CHECK(first_db_tick != 0ULL);

    // Phase 2: Step until the NEXT Beat 1 downbeat click (note 76, vel 120 on Ch 16), which is 'start' of RECORDING.
    elapsed = 0.0;
    while (elapsed < max_wait_ms) {
        b.step_ms(5.0);
        elapsed += 5.0;
        const auto m_ons = filter_note_ons(cap.sam, 15U);
        for (const auto& ev : m_ons) {
            if (ev.note == 76U && ev.vel == 120U && ev.tick > first_db_tick + 2500ULL) {
                r.rec_start_tick = ev.tick;
                break;
            }
        }
        if (r.rec_start_tick != 0ULL) break;
    }
    CHECK(r.rec_start_tick != 0ULL);

    // Count clicks strictly during the 1-bar COUNT_IN (including Beat 1 of count-in, excluding 'start' click).
    for (const auto& ev : filter_note_ons(cap.sam, 15U)) {
        if (ev.tick >= first_db_tick && ev.tick < r.rec_start_tick) {
            ++r.count_in_clicks;
        }
    }

    // Advance past x=0..1 beat marker (bar_tick >= 3 -> fill_w >= 4 px) and verify recording OLED pattern.
    const uint16_t cur_bpm = tu::read_sram_u16(b, 0x2000'3DE8U);
    const double step_past_marker_ms = std::max(35.0, (240000.0 / static_cast<double>(cur_bpm)) * 0.045);
    b.step_ms(step_past_marker_ms);
    r.saw_fullscreen_recording = is_fullscreen_recording_vram(b.oled_ram_framebuffer());
    CHECK(r.saw_fullscreen_recording);
    return r;
}

// Arm empty slot via NOTE REPEAT + PAD N, release both, and wait until RECORDING begins.
RecStartResult arm_slot_and_enter_recording(
    MpkPlayBoard& b,
    TimedCapture& cap,
    uint8_t slot,
    double max_wait_ms = 6500.0) {
    b.button_press(MpkButton::NOTE_REPEAT, 15.0);
    b.pad_strike(slot, 0.75f, 30.0, 25.0);
    b.button_release(MpkButton::NOTE_REPEAT, 15.0);
    return wait_arm_through_count_in_to_rec(b, cap, max_wait_ms);
}

// Helper to record a simple 1-bar melodic or drum loop cleanly at current BPM (e.g. 240 BPM = 1000 ms/bar).
void record_simple_1bar_melodic(MpkPlayBoard& b, TimedCapture& cap, uint8_t slot, uint8_t key_idx, uint8_t vel = 100U) {
    const uint16_t bpm = tu::read_sram_u16(b, 0x2000'3DE8U);
    const double bar_ms = 240000.0 / static_cast<double>(bpm);
    const auto rs = arm_slot_and_enter_recording(b, cap, slot);
    const double elapsed_already = ticks_to_ms(b.tick_count() - rs.rec_start_tick);
    if (elapsed_already < bar_ms * 0.12) {
        b.step_ms(bar_ms * 0.12 - elapsed_already);
    }
    b.key_tap(key_idx, vel, 40.0);
    const double now_in_bar = ticks_to_ms(b.tick_count() - rs.rec_start_tick);
    if (now_in_bar < bar_ms * 0.72) {
        b.step_ms(bar_ms * 0.72 - now_in_bar);
    }
    b.button_tap(MpkButton::NOTE_REPEAT, 18.0, 15.0);
}

std::array<uint8_t, 32> hid_dbg_xfer(MpkPlayBoard& b, std::array<uint8_t, 32> req, double wait_ms = 6.0) {
    req[0] = 0x55U;
    req[1] = 0x4FU;
    (void)b.drain_hid_replies();
    b.send_raw_hid_report(req.data(), req.size(), wait_ms);
    const auto reps = b.drain_hid_replies();
    CHECK(reps.size() == 1U);
    CHECK(reps[0][0] == 0x55U && reps[0][1] == 0x49U && reps[0][2] == req[2]);
    return reps[0];
}

uint32_t read_u32_le(const uint8_t* p) noexcept {
    return static_cast<uint32_t>(p[0]) | (static_cast<uint32_t>(p[1]) << 8U) |
           (static_cast<uint32_t>(p[2]) << 16U) | (static_cast<uint32_t>(p[3]) << 24U);
}

// ============================================================================
// CUJ-01: Stock Baseline & Bootloader Safety
// ============================================================================
void test_cuj01_baseline_and_bootloader_safety(const MpkFirmwareImage& fw, const MpkFirmwareImage& stock) {
    CHECK(fw.flash_bytes.size() == MPK_FLASH_SIZE);
    CHECK(fw.version_maj == 0x00U && fw.version_min == 0x31U);
    CHECK(fw.vid == MPK_AKAI_VID && fw.pid == MPK_AD21_PID);

    // Immutable flash regions byte-identical to stock v00.23
    CHECK(std::memcmp(fw.flash_bytes.data(), stock.flash_bytes.data(), 0x0A000U) == 0);
    CHECK(std::memcmp(fw.flash_bytes.data() + 0x1CBFEU, stock.flash_bytes.data() + 0x1CBFEU, 0x2U) == 0);
    CHECK(std::memcmp(fw.flash_bytes.data() + 0x1CC00U, stock.flash_bytes.data() + 0x1CC00U, 0x2C00U) == 0);
    CHECK(std::memcmp(fw.flash_bytes.data() + 0x1F800U, stock.flash_bytes.data() + 0x1F800U, 0x07F6U) == 0);
    CHECK(std::memcmp(fw.flash_bytes.data() + 0x1FFF8U, stock.flash_bytes.data() + 0x1FFF8U, 0x6U) == 0);

    // Normal cold boot from bootloader -> App v00.31
    {
        MpkPlayBoard b(fw, true);
        TimedCapture cap;
        cap.attach(b);
        CHECK(!b.boot_from_bootloader());
        CHECK(b.booted() && !b.in_bootloader() && !b.has_fault());
        CHECK(b.usb_bcd_device() == 0x0031U);
        const uint32_t expected_flags =
            MPK_HOOK_FLAG_SW_BOOTLOADER | MPK_HOOK_FLAG_NO_SNAKE |
            MPK_HOOK_FLAG_NO_FACTORY_TEST | MPK_HOOK_FLAG_REMOTE_DEBUG |
            MPK_HOOK_FLAG_V31_LOOPER;
        CHECK(b.fw_hook_flags() == expected_flags);
        CHECK(b.oled().vram() == b.oled_ram_framebuffer());

        // Turn Internal Sounds ON -> GS Voice Reserve SysEx emitted on SAM2635, no 0xF5
        cap.clear();
        b.button_tap(MpkButton::INTERNAL_SOUNDS);
        CHECK(!b.amp_muted());
        CHECK(has_gs_voice_reserve_sysex(cap.sam));
        cap.assert_protocol_invariants(b);

        // HID 0xD0 info reports v00.31 and valid Flash/BSS bounds
        std::array<uint8_t, 32> d0{};
        d0[2] = 0xD0U;
        const auto rep = hid_dbg_xfer(b, d0);
        CHECK(rep[3] == 0U && rep[4] == 0x00U && rep[5] == 0x31U);
        CHECK(read_u32_le(&rep[6]) == expected_flags);
        const uint32_t flash_end = read_u32_le(&rep[10]);
        const uint32_t bss_end = read_u32_le(&rep[14]);
        CHECK(flash_end > 0x0800'A000U && flash_end < 0x0801'C800U);
        CHECK(bss_end >= 0x2000'5020U && bss_end <= 0x2000'8000U);
        tu::assert_app_runtime_flash_safety(b, fw);
    }

    // Cold-boot KEYS + PADS A/B enters HID Bootloader directly
    {
        MpkPlayBoard b(fw, true);
        b.set_button(MpkButton::KEYS, true);
        b.set_button(MpkButton::PAD_BANK, true);
        CHECK(b.boot_from_bootloader());
        CHECK(b.in_bootloader() && !b.booted() && !b.has_fault());
        CHECK(!b.bootloader_region_touched() && !b.usd_region_touched());
    }

    // 0xB0 SW bootloader: bad magic rejected, valid magic erases ONLY 0x0801C800 sentinel & resets into BL
    {
        MpkPlayBoard b(fw, true);
        CHECK(!b.boot_from_bootloader());

        std::array<uint8_t, 32> bad{};
        bad[0] = 0x55U; bad[1] = 0x4FU; bad[2] = 0xB0U;
        std::memcpy(bad.data() + 3U, "WRONGKEY", 8U);
        (void)b.drain_hid_replies();
        b.send_raw_hid_report(bad.data(), bad.size(), 50.0);
        auto reps = b.drain_hid_replies();
        CHECK(reps.size() == 1U && reps[0][2] == 0xE0U);
        CHECK(!b.in_bootloader());
        tu::assert_app_runtime_flash_safety(b, fw);

        std::array<uint8_t, 32> ok{};
        ok[0] = 0x55U; ok[1] = 0x4FU; ok[2] = 0xB0U;
        std::memcpy(ok.data() + 3U, "AD21BOOT", 8U);
        const uint32_t resets0 = b.sysreset_count();
        b.send_raw_hid_report(ok.data(), ok.size(), 120.0);
        reps = b.drain_hid_replies();
        CHECK(reps.size() == 1U && reps[0][2] == 0xF0U);
        CHECK(std::memcmp(reps[0].data() + 3U, "AD21BOOT", 8U) == 0);
        CHECK(b.sysreset_count() == resets0 + 1U);
        CHECK(b.in_bootloader() && !b.booted() && !b.has_fault());
        CHECK(b.min_flash_erased_addr() == 0x0801'C800U);
        CHECK(!b.bootloader_region_touched() && !b.usd_region_touched());
    }
}

// ============================================================================
// CUJ-02: Key Velocity Curves (FULL LEVEL + PAD 1..4)
// ============================================================================
void test_cuj02_key_velocity_curves(const MpkFirmwareImage& fw) {
    static constexpr std::array<std::array<uint16_t, 4>, 4> kExp = {{
        {4800U, 1000U, 400U, 140U},    // 0: NORM
        {7200U, 2200U, 950U, 350U},    // 1: SOFT
        {3000U, 620U, 240U, 80U},      // 2: HARD
        {12000U, 9000U, 5000U, 1800U}, // 3: FLAT
    }};
    static constexpr std::array<uint8_t, 4> kOrder = {2U, 0U, 1U, 3U};

    MpkPlayBoard b(fw, true);
    TimedCapture cap;
    cap.attach(b);
    b.boot();
    b.button_tap(MpkButton::INTERNAL_SOUNDS);
    b.step_ms(20.0);
    const auto stock_vram = b.oled_ram_framebuffer();

    std::array<uint8_t, 4> usb_vels{};
    std::array<uint8_t, 4> sam_vels{};

    for (uint8_t c : kOrder) {
        cap.clear();
        b.button_press(MpkButton::FULL_LEVEL);
        b.pad_strike(c, 0.65f, 30.0, 35.0);
        b.button_release(MpkButton::FULL_LEVEL);
        b.step_ms(25.0);

        // Must suppress Ch 10 drum note/AT and NOT toggle FULL LEVEL latch
        CHECK(!has_any_note_or_at(cap.usb));
        CHECK(!has_any_note_or_at(cap.sam));
        CHECK(b.read_sram_u8(0x2000'3FF9U) == 0U);
        CHECK(b.led_level(LED_FULL_LEVEL) == 4);
        CHECK(b.oled_ram_framebuffer() != stock_vram);  // Toast displayed
        for (uint8_t i = 0U; i < 4U; ++i) {
            CHECK(tu::read_sram_u16(b, 0x2000'0058U + i * 2U) == kExp[c][i]);
        }

        // Play identical medium key touch
        b.step_ms(20.0);
        cap.clear();
        b.key_tap(12U, 45U, 35.0);
        const auto u_ons = filter_note_ons(cap.usb, 0U);
        const auto s_ons = filter_note_ons(cap.sam, 0U);
        CHECK(u_ons.size() == 1U && u_ons[0].note == 60U);
        CHECK(s_ons.size() == 1U && s_ons[0].note == 60U);
        CHECK(u_ons[0].vel >= 1U && u_ons[0].vel <= 127U);
        CHECK(s_ons[0].vel >= 1U && s_ons[0].vel <= 127U);
        usb_vels[c] = u_ons[0].vel;
        sam_vels[c] = s_ons[0].vel;
    }

    // Strict ordering: FLAT > SOFT > NORM > HARD
    CHECK(usb_vels[3] > usb_vels[1]);
    CHECK(usb_vels[1] > usb_vels[0]);
    CHECK(usb_vels[0] > usb_vels[2]);
    CHECK(sam_vels[3] > sam_vels[1]);
    CHECK(sam_vels[1] > sam_vels[0]);
    CHECK(sam_vels[0] > sam_vels[2]);

    // Toast expires cleanly back to stock OLED
    b.step_ms(1350.0);
    CHECK(b.oled_ram_framebuffer() == stock_vram);
    cap.assert_protocol_invariants(b);
    tu::assert_app_runtime_flash_safety(b, fw);

    // Cold reboot resets key curve to NORM
    MpkPlayBoard b2(fw, true);
    TimedCapture cap2;
    cap2.attach(b2);
    b2.boot();
    b2.button_tap(MpkButton::INTERNAL_SOUNDS);
    for (uint8_t i = 0U; i < 4U; ++i) {
        CHECK(tu::read_sram_u16(b2, 0x2000'0058U + i * 2U) == kExp[0][i]);
    }
    cap2.clear();
    b2.key_tap(12U, 45U, 35.0);
    const auto u2 = filter_note_ons(cap2.usb, 0U);
    CHECK(u2.size() == 1U);
    CHECK(std::abs(static_cast<int>(u2[0].vel) - static_cast<int>(usb_vels[0])) <= 2);
    CHECK(u2[0].vel < usb_vels[1] && u2[0].vel > usb_vels[2]);
    cap2.assert_protocol_invariants(b2);
    tu::assert_app_runtime_flash_safety(b2, fw);
}

// ============================================================================
// CUJ-03: Pad Velocity Curves (FULL LEVEL + PAD 5..8)
// ============================================================================
void test_cuj03_pad_velocity_curves(const MpkFirmwareImage& fw) {
    static constexpr std::array<uint8_t, 4> kOrder = {2U, 0U, 1U, 3U};  // HARD, NORM, SOFT, FLAT

    MpkPlayBoard b(fw, true);
    TimedCapture cap;
    cap.attach(b);
    b.boot();
    b.button_tap(MpkButton::INTERNAL_SOUNDS);
    b.step_ms(20.0);
    const auto stock_vram = b.oled_ram_framebuffer();

    std::array<uint8_t, 4> usb_vels{};
    std::array<uint8_t, 4> sam_vels{};

    for (uint8_t c : kOrder) {
        cap.clear();
        b.button_press(MpkButton::FULL_LEVEL);
        b.pad_strike(static_cast<uint8_t>(4U + c), 0.65f, 30.0, 35.0);
        CHECK(b.led_level(pad_led_index(static_cast<uint8_t>(4U + c))) == 32);
        b.button_release(MpkButton::FULL_LEVEL);
        b.step_ms(25.0);

        // No Ch 10 drum trigger and FULL LEVEL not toggled
        CHECK(!has_any_note_or_at(cap.usb));
        CHECK(!has_any_note_or_at(cap.sam));
        CHECK(b.read_sram_u8(0x2000'3FF9U) == 0U);
        CHECK(b.oled_ram_framebuffer() != stock_vram);

        // Strike PAD 1 at identical moderate FSR pressure
        b.step_ms(25.0);
        cap.clear();
        b.pad_strike(0U, 0.45f, 30.0, 35.0);
        const auto u_ons = filter_note_ons(cap.usb, 9U);
        const auto s_ons = filter_note_ons(cap.sam, 9U);
        CHECK(u_ons.size() == 1U && s_ons.size() == 1U);
        CHECK(u_ons[0].vel >= 1U && u_ons[0].vel <= 127U);
        CHECK(s_ons[0].vel >= 1U && s_ons[0].vel <= 127U);
        usb_vels[c] = u_ons[0].vel;
        sam_vels[c] = s_ons[0].vel;
    }

    // Strict ordering: FLAT > SOFT > NORM > HARD
    CHECK(usb_vels[3] > usb_vels[1]);
    CHECK(usb_vels[1] > usb_vels[0]);
    CHECK(usb_vels[0] > usb_vels[2]);
    CHECK(usb_vels[3] >= 117U);
    CHECK(sam_vels[3] > sam_vels[1]);
    CHECK(sam_vels[1] > sam_vels[0]);
    CHECK(sam_vels[0] > sam_vels[2]);

    cap.assert_protocol_invariants(b);
    tu::assert_app_runtime_flash_safety(b, fw);

    // Cold reboot resets pad curve to NORM
    MpkPlayBoard b2(fw, true);
    TimedCapture cap2;
    cap2.attach(b2);
    b2.boot();
    b2.button_tap(MpkButton::INTERNAL_SOUNDS);
    cap2.clear();
    b2.pad_strike(0U, 0.45f, 30.0, 35.0);
    const auto u2 = filter_note_ons(cap2.usb, 9U);
    CHECK(u2.size() == 1U && u2[0].vel == usb_vels[0]);
    cap2.assert_protocol_invariants(b2);
    tu::assert_app_runtime_flash_safety(b2, fw);
}

// ============================================================================
// CUJ-04: Metronome Toggle & Volume-0 Restore (INTERNAL SOUNDS + NOTE REPEAT)
// ============================================================================
void test_cuj04_metronome_toggle_and_vol0_restore(const MpkFirmwareImage& fw) {
    MpkPlayBoard b(fw, true);
    TimedCapture cap;
    cap.attach(b);
    b.boot();
    b.button_tap(MpkButton::INTERNAL_SOUNDS);
    CHECK(!b.amp_muted());
    CHECK(b.led_level(LED_INTERNAL_SOUNDS) == 32);

    // Toggle Metronome ON via INTERNAL SOUNDS + NOTE REPEAT
    cap.clear();
    b.button_press(MpkButton::INTERNAL_SOUNDS, 15.0);
    b.button_tap(MpkButton::NOTE_REPEAT, 18.0, 15.0);
    b.button_release(MpkButton::INTERNAL_SOUNDS, 15.0);

    // Speaker must NOT be muted on release, NOTE REPEAT LED must stay idle (not rapid-blinking),
    // and State B LED 5 blinks on quarter-note beats (32 <-> 4)
    CHECK(!b.amp_muted());
    CHECK(b.led_level(LED_NOTE_REPEAT) == 4);
    {
        bool saw_hi = false, saw_lo = false;
        for (int i = 0; i < 30; ++i) {
            const int lvl = b.led_level(LED_INTERNAL_SOUNDS);
            if (lvl == 32) saw_hi = true;
            if (lvl == 4) saw_lo = true;
            b.step_ms(20.0);
        }
        CHECK(saw_hi && saw_lo);
    }

    // GM 116 Woodblock (0-based PC 115 = 0x73) + default CC 7 = 100 on Ch 16 (SAM + USB)
    CHECK(has_exact_msg(cap.sam, {0xCFU, 115U}));
    CHECK(has_exact_msg(cap.usb, {0xCFU, 115U}));
    CHECK(has_exact_msg(cap.sam, {0xBFU, 7U, 100U}));
    CHECK(has_exact_msg(cap.usb, {0xBFU, 7U, 100U}));

    // Step 1.15 bars (2300 ms at 120 BPM) -> observe Beat 1 accent (76,120) and Beats 2-4 (71,96) + Note Offs
    b.step_ms(2300.0);
    const auto sam_ons = filter_note_ons(cap.sam, 15U);
    const auto usb_ons = filter_note_ons(cap.usb, 15U);
    const auto sam_offs = filter_note_offs(cap.sam, 15U);
    CHECK(sam_ons.size() >= 4U);
    CHECK(usb_ons.size() == sam_ons.size());
    CHECK(sam_offs.size() >= sam_ons.size() - 1U);
    bool saw_downbeat = false;
    bool saw_beat = false;
    for (const auto& ev : sam_ons) {
        if (ev.note == 76U && ev.vel == 120U) saw_downbeat = true;
        if (ev.note == 71U && ev.vel == 96U) saw_beat = true;
    }
    CHECK(saw_downbeat && saw_beat);

    // Set a distinct non-zero volume (72 = 100 - 7*4) & release to commit it, then turn down to 0 -> auto-disables
    b.button_press(MpkButton::INTERNAL_SOUNDS, 15.0);
    b.encoder_turn(-7, 15.0);
    b.button_release(MpkButton::INTERNAL_SOUNDS, 15.0);
    CHECK(!b.amp_muted());
    const auto ccs_mid = filter_ccs(cap.sam, 15U, 7U);
    CHECK(!ccs_mid.empty() && ccs_mid.back().val == 72U);

    b.button_press(MpkButton::INTERNAL_SOUNDS, 15.0);
    b.encoder_turn(-20, 15.0);
    b.button_release(MpkButton::INTERNAL_SOUNDS, 15.0);
    CHECK(!b.amp_muted());
    const auto ccs_zero = filter_ccs(cap.sam, 15U, 7U);
    CHECK(!ccs_zero.empty() && ccs_zero.back().val == 0U);

    // Confirm silent while volume == 0
    cap.clear();
    b.step_ms(700.0);
    CHECK(filter_note_ons(cap.sam, 15U).empty());

    // Toggle ON via INTERNAL SOUNDS + NOTE REPEAT -> restores last non-zero volume (72) & resumes clicking
    cap.clear();
    b.button_press(MpkButton::INTERNAL_SOUNDS, 15.0);
    b.button_tap(MpkButton::NOTE_REPEAT, 18.0, 15.0);
    b.button_release(MpkButton::INTERNAL_SOUNDS, 15.0);
    CHECK(!b.amp_muted());
    CHECK(has_exact_msg(cap.sam, {0xBFU, 7U, 72U}));
    CHECK(has_exact_msg(cap.usb, {0xBFU, 7U, 72U}));
    b.step_ms(650.0);
    CHECK(!filter_note_ons(cap.sam, 15U).empty());

    // Toggle OFF via INTERNAL SOUNDS + NOTE REPEAT -> clicks stop cleanly
    b.button_press(MpkButton::INTERNAL_SOUNDS, 15.0);
    b.button_tap(MpkButton::NOTE_REPEAT, 18.0, 15.0);
    b.button_release(MpkButton::INTERNAL_SOUNDS, 15.0);
    CHECK(!b.amp_muted());
    cap.clear();
    b.step_ms(700.0);
    CHECK(filter_note_ons(cap.sam, 15U).empty());

    // Verify bare INTERNAL SOUNDS tap still toggles speaker OFF then ON cleanly
    b.button_tap(MpkButton::INTERNAL_SOUNDS);
    CHECK(b.amp_muted());
    b.button_tap(MpkButton::INTERNAL_SOUNDS);
    CHECK(!b.amp_muted());

    // Verify SAVE TO FAV (FAVORITES + INTERNAL SOUNDS) still works cleanly
    b.button_press(MpkButton::FAVORITES, 15.0);
    const auto vram_fav = b.oled_ram_framebuffer();
    b.button_press(MpkButton::INTERNAL_SOUNDS, 15.0);
    b.step_ms(20.0);
    CHECK(b.read_sram_u8(0x2000'3FB6U) == 1U);  // Save-To-Fav chord sets INT_SOUNDS_SUPPRESS & draws SAVE TO FAV
    CHECK(b.oled_ram_framebuffer() != vram_fav);
    b.button_release(MpkButton::INTERNAL_SOUNDS, 15.0);
    b.button_release(MpkButton::FAVORITES, 15.0);
    CHECK(!b.amp_muted());

    cap.assert_protocol_invariants(b);
    tu::assert_app_runtime_flash_safety(b, fw);
}

// ============================================================================
// CUJ-05: Metronome Subdivisions & Tempo Range (40-240 BPM)
// ============================================================================
void test_cuj05_metronome_subdivs_and_tempo_range(const MpkFirmwareImage& fw) {
    MpkPlayBoard b(fw, true);
    TimedCapture cap;
    cap.attach(b);
    b.boot();
    b.button_tap(MpkButton::INTERNAL_SOUNDS);

    // Enable Metronome
    b.button_press(MpkButton::INTERNAL_SOUNDS, 15.0);
    b.button_tap(MpkButton::NOTE_REPEAT, 18.0, 15.0);
    b.button_release(MpkButton::INTERNAL_SOUNDS, 15.0);
    CHECK(!b.amp_muted());

    // All 6 subdivisions on 96-tick 4/4 grid at 120 BPM (1 bar = 2000 ms)
    struct SubdivExpect {
        uint8_t key_idx;
        double expected_ms;
        bool has_subdiv_tier;
    };
    static constexpr std::array<SubdivExpect, 6> kSubs = {{
        {0U, 500.0, false},       // 1/4   (24 ticks)
        {1U, 333.333, true},      // 1/4T  (16 ticks)
        {2U, 250.0, true},        // 1/8   (12 ticks)
        {3U, 166.667, true},      // 1/8T  (8 ticks)
        {4U, 125.0, true},        // 1/16  (6 ticks)
        {5U, 83.333, true},       // 1/16T (4 ticks)
    }};

    for (const auto& s : kSubs) {
        cap.clear();
        b.button_press(MpkButton::INTERNAL_SOUNDS, 15.0);
        b.key_tap(s.key_idx, 90U, 25.0);
        b.button_release(MpkButton::INTERNAL_SOUNDS, 15.0);
        CHECK(!b.amp_muted());
        // No live Ch 1 or Ch 10 notes emitted when selecting subdivision
        CHECK(filter_note_ons(cap.sam, 0U).empty());
        CHECK(filter_note_ons(cap.usb, 0U).empty());
        CHECK(filter_note_ons(cap.sam, 9U).empty());

        cap.clear();
        b.step_ms(2150.0);  // > 1 full bar at 120 BPM
        const auto ons = filter_note_ons(cap.sam, 15U);
        CHECK(ons.size() >= 4U);
        bool saw_hi = false, saw_mid = false, saw_lo = false;
        for (const auto& ev : ons) {
            if (ev.note == 76U && ev.vel == 120U) saw_hi = true;
            else if (ev.note == 71U && ev.vel == 96U) saw_mid = true;
            else if (ev.note == 67U && ev.vel == 64U) saw_lo = true;
        }
        CHECK(saw_hi && saw_mid);
        CHECK(saw_lo == s.has_subdiv_tier);
        // Check every inter-click delta matches exact subdivision spacing (+/- 12 ms)
        for (size_t i = 1U; i < ons.size(); ++i) {
            const double dt_ms = ticks_to_ms(ons[i].tick - ons[i - 1U].tick);
            CHECK(std::fabs(dt_ms - s.expected_ms) < 12.0);
        }
    }

    // Back to 1/4 for BPM timing checks
    b.button_press(MpkButton::INTERNAL_SOUNDS, 15.0);
    b.key_tap(0U, 90U, 25.0);
    b.button_release(MpkButton::INTERNAL_SOUNDS, 15.0);
    b.step_ms(1400.0);  // Let toast expire to stock OLED
    const auto stock_vram = b.oled_ram_framebuffer();

    // 1) ARP TAP TEMPO 3-tap below stock 60 BPM floor (~1333 ms per beat -> ~45 BPM)
    //    (Hold >= 18 ms to cover stock 10.02 ms debounce + ~6.7 ms 16-button round-robin sweep)
    b.button_tap(MpkButton::TAP_TEMPO, 18.0, 10.0);
    b.step_ms(1305.0);
    b.button_tap(MpkButton::TAP_TEMPO, 18.0, 10.0);
    b.step_ms(1305.0);
    b.button_tap(MpkButton::TAP_TEMPO, 18.0, 15.0);
    const uint16_t tapped_bpm = tu::read_sram_u16(b, 0x2000'3DE8U);
    CHECK(tapped_bpm >= 43U && tapped_bpm <= 48U);
    CHECK(b.oled_ram_framebuffer() != stock_vram);  // Brief BPM readout shown on OLED

    // 2) ARP TAP TEMPO + Encoder CCW clamps at 40 BPM (never < 40) & metronome period = 1500 ms
    b.button_press(MpkButton::TAP_TEMPO, 15.0);
    for (int i = 0; i < 12; ++i) {
        b.encoder_turn(-1, 14.0);
    }
    b.button_release(MpkButton::TAP_TEMPO, 15.0);
    CHECK(tu::read_sram_u16(b, 0x2000'3DE8U) == 40U);
    cap.clear();
    b.step_ms(3200.0);
    {
        const auto ons40 = filter_note_ons(cap.sam, 15U);
        CHECK(ons40.size() >= 2U);
        const double dt_ms = ticks_to_ms(ons40[1].tick - ons40[0].tick);
        CHECK(std::fabs(dt_ms - 1500.0) < 25.0);
    }

    // 3) ARP ON/OFF + Encoder CW up to 240 BPM (clamped at 240, does NOT toggle ARP on release!)
    b.button_press(MpkButton::ARP, 15.0);
    for (int i = 0; i < 205; ++i) {
        b.encoder_turn(1, 12.0);
    }
    b.button_release(MpkButton::ARP, 15.0);
    CHECK(tu::read_sram_u16(b, 0x2000'3DE8U) == 240U);
    CHECK(b.read_sram_u8(0x2000'3DD8U) == 0U);  // ARP NOT toggled ON
    CHECK(b.led_level(LED_ARP) == 4);

    cap.clear();
    b.step_ms(1100.0);
    {
        const auto ons240 = filter_note_ons(cap.sam, 15U);
        CHECK(ons240.size() >= 4U);
        for (size_t i = 1U; i < ons240.size(); ++i) {
            const double dt_ms = ticks_to_ms(ons240[i].tick - ons240[i - 1U].tick);
            CHECK(std::fabs(dt_ms - 250.0) < 12.0);
        }
    }

    cap.assert_protocol_invariants(b);
    tu::assert_app_runtime_flash_safety(b, fw);
}

// ============================================================================
// CUJ-06: Metronome Volume (INTERNAL SOUNDS + Encoder)
// ============================================================================
void test_cuj06_metronome_volume(const MpkFirmwareImage& fw) {
    MpkPlayBoard b(fw, true);
    TimedCapture cap;
    cap.attach(b);
    b.boot();
    b.button_tap(MpkButton::INTERNAL_SOUNDS);
    CHECK(!b.amp_muted());

    // Turn down from boot default (100) to 0 -> auto-disables, emits CC 7 = 0 on Ch 16 (SAM + USB)
    cap.clear();
    b.button_press(MpkButton::INTERNAL_SOUNDS, 15.0);
    b.encoder_turn(-26, 15.0);
    b.button_release(MpkButton::INTERNAL_SOUNDS, 15.0);
    CHECK(!b.amp_muted());
    const auto z_sam = filter_ccs(cap.sam, 15U, 7U);
    const auto z_usb = filter_ccs(cap.usb, 15U, 7U);
    CHECK(!z_sam.empty() && z_sam.back().val == 0U);
    CHECK(!z_usb.empty() && z_usb.back().val == 0U);

    // Silent while 0
    cap.clear();
    b.step_ms(650.0);
    CHECK(filter_note_ons(cap.sam, 15U).empty());

    // Turn UP from 0 -> auto-enables metronome immediately!
    cap.clear();
    b.button_press(MpkButton::INTERNAL_SOUNDS, 15.0);
    b.encoder_turn(15, 15.0);  // 15 * 4 = 60
    b.button_release(MpkButton::INTERNAL_SOUNDS, 15.0);
    CHECK(!b.amp_muted());
    const auto u_sam = filter_ccs(cap.sam, 15U, 7U);
    CHECK(!u_sam.empty() && u_sam.back().val == 60U);
    b.step_ms(650.0);
    CHECK(!filter_note_ons(cap.sam, 15U).empty());

    // Turn back down click-by-click from 60 to 0 -> auto-disables while preserving 60 as last non-zero level!
    b.button_press(MpkButton::INTERNAL_SOUNDS, 15.0);
    b.encoder_turn(-16, 15.0);
    b.button_release(MpkButton::INTERNAL_SOUNDS, 15.0);
    CHECK(!b.amp_muted());
    cap.clear();
    b.step_ms(650.0);
    CHECK(filter_note_ons(cap.sam, 15U).empty());

    // Arm empty loop -> COUNT_IN temporarily unmutes AND restores exact last non-zero CC 7 == 60!
    cap.clear();
    b.button_press(MpkButton::NOTE_REPEAT, 15.0);
    b.pad_strike(0U, 0.75f, 30.0, 25.0);
    b.button_release(MpkButton::NOTE_REPEAT, 15.0);
    double waited = 0.0;
    while (waited < 2500.0 && !is_fullscreen_bar_vram(b.oled_ram_framebuffer())) {
        b.step_ms(10.0);
        waited += 10.0;
    }
    CHECK(is_fullscreen_bar_vram(b.oled_ram_framebuffer()));
    b.step_ms(600.0);
    const auto ci_ccs = filter_ccs(cap.sam, 15U, 7U);
    CHECK(!ci_ccs.empty() && ci_ccs.back().val == 60U);
    CHECK(!filter_note_ons(cap.sam, 15U).empty());

    // Cancel count-in cleanly
    b.button_tap(MpkButton::NOTE_REPEAT, 18.0, 15.0);
    CHECK(!b.amp_muted());
    cap.assert_protocol_invariants(b);
    tu::assert_app_runtime_flash_safety(b, fw);
}

// ============================================================================
// CUJ-07: Arm & Record Empty Loop (NOTE REPEAT + PAD N)
// ============================================================================
void test_cuj07_arm_and_record_empty_loop(const MpkFirmwareImage& fw) {
    MpkPlayBoard b(fw, true);
    TimedCapture cap;
    cap.attach(b);
    b.boot();
    b.button_tap(MpkButton::INTERNAL_SOUNDS);
    b.step_ms(350.0);  // Advance mid-bar so arming enters ARMED_WAIT_BAR first
    const auto stock_vram = b.oled_ram_framebuffer();

    // Hold NOTE REPEAT idle -> Looper Overview OLED + pad LEDs empty (0) + SOLID bright LED 13
    cap.clear();
    b.button_press(MpkButton::NOTE_REPEAT, 35.0);
    CHECK(is_looper_metro_overview_vram(b.oled_ram_framebuffer()));
    CHECK(is_looper_metro_overview_vram(b.oled().vram()));
    for (uint8_t p = 0U; p < 8U; ++p) {
        CHECK(b.led_level(pad_led_index(p)) == 0);
    }
    for (int i = 0; i < 8; ++i) {
        CHECK(b.led_level(LED_NOTE_REPEAT) == 32);  // Solid bright while held idle!
        b.step_ms(35.0);
    }

    // Strike empty PAD 1 while holding NOTE REPEAT -> arms slot 0, NO Ch 10 drum hit!
    b.pad_strike(0U, 0.75f, 30.0, 25.0);
    CHECK(filter_note_ons(cap.sam, 9U).empty());
    CHECK(filter_note_ons(cap.usb, 9U).empty());

    // Release NOTE REPEAT -> does NOT cancel armed loop; LED 13 NOW rapid-blinks (32 <-> 4)
    b.button_release(MpkButton::NOTE_REPEAT, 15.0);
    bool saw_nr_hi = false, saw_nr_lo = false;
    for (int i = 0; i < 8; ++i) {
        const int lvl = b.led_level(LED_NOTE_REPEAT);
        if (lvl == 32) saw_nr_hi = true;
        if (lvl == 4) saw_nr_lo = true;  // Panel LEDs floor at 4/32
        b.step_ms(35.0);
    }
    CHECK(saw_nr_hi && saw_nr_lo);
    CHECK(is_looper_metro_overview_vram(b.oled_ram_framebuffer()) ||
          is_fullscreen_bar_vram(b.oled_ram_framebuffer()));

    // Wait through COUNT_IN (1 full bar, 4 metronome clicks, full-screen OLED) -> RECORDING
    const auto rs = wait_arm_through_count_in_to_rec(b, cap);
    CHECK(rs.count_in_clicks == 4U);  // 4 quarter-note clicks during 1-bar count-in
    CHECK(rs.saw_fullscreen_count_in && rs.saw_fullscreen_recording);

    // Play a melodic note during Recording Bar 1, let Beats 2-4 pass -> verify metronome AUTO-MUTED
    // immediately after the 'start' downbeat click (ZERO Ch 16 Note Ons after rs.rec_start_tick!)
    b.key_tap(12U, 105U, 45.0);
    b.step_ms(1400.0);  // Advance past Beats 2, 3, and past half-bar (total ~1500 ms of 2000 ms bar)
    CHECK(is_fullscreen_recording_vram(b.oled_ram_framebuffer()));
    for (const auto& ev : filter_note_ons(cap.sam, 15U)) {
        CHECK(ev.tick <= rs.rec_start_tick);  // No Beats 2-4 clicks after 'start' downbeat!
    }

    // Press NOTE REPEAT to stop recording -> commits Loop 1 on Ch 2, OLED returns to stock, LED 13 stops blinking
    cap.clear();
    b.button_tap(MpkButton::NOTE_REPEAT, 18.0, 25.0);
    CHECK(b.oled_ram_framebuffer() == stock_vram);
    CHECK(b.led_level(LED_NOTE_REPEAT) == 4);
    CHECK(has_exact_msg(cap.sam, make_gs_part_mode_sysex(1U, false)));
    CHECK(has_exact_msg(cap.sam, {0xC1U, 0U}));
    CHECK(has_exact_msg(cap.usb, {0xC1U, 0U}));

    // Verify Loop 1 plays back on Ch 2 (SAM + USB)
    b.step_ms(2200.0);
    const auto l1_sam = filter_note_ons(cap.sam, 1U);
    const auto l1_usb = filter_note_ons(cap.usb, 1U);
    CHECK(!l1_sam.empty() && l1_sam[0].note == 60U);
    CHECK(!l1_usb.empty() && l1_usb[0].note == 60U);

    cap.assert_protocol_invariants(b);
    tu::assert_app_runtime_flash_safety(b, fw);
}

// ============================================================================
// CUJ-08: Cancel Armed Recording ((Armed / Count-in) + NOTE REPEAT)
// ============================================================================
void test_cuj08_cancel_armed_recording(const MpkFirmwareImage& fw) {
    MpkPlayBoard b(fw, true);
    TimedCapture cap;
    cap.attach(b);
    b.boot();
    b.button_tap(MpkButton::INTERNAL_SOUNDS);
    b.step_ms(250.0);  // Mid-bar
    const auto stock_vram = b.oled_ram_framebuffer();

    // Case A: Cancel during ARMED_WAIT_BAR
    b.button_press(MpkButton::NOTE_REPEAT, 15.0);
    b.pad_strike(1U, 0.75f, 30.0, 25.0);
    b.button_release(MpkButton::NOTE_REPEAT, 15.0);
    CHECK(is_looper_arm_vram(b.oled_ram_framebuffer()));  // ARM L2 screen

    b.button_tap(MpkButton::NOTE_REPEAT, 18.0, 25.0);
    CHECK(b.oled_ram_framebuffer() == stock_vram);
    CHECK(b.led_level(LED_NOTE_REPEAT) == 4);
    // Verify slot 2 is empty
    b.button_press(MpkButton::NOTE_REPEAT, 15.0);
    CHECK(b.led_level(pad_led_index(1U)) == 0);
    const auto overview_empty_vram = b.oled_ram_framebuffer();
    b.button_release(MpkButton::NOTE_REPEAT, 15.0);

    // Case B: Cancel during COUNT_IN -> temp-unmuted metronome immediately reverts to muted!
    b.button_press(MpkButton::NOTE_REPEAT, 15.0);
    b.pad_strike(1U, 0.75f, 30.0, 25.0);
    b.button_release(MpkButton::NOTE_REPEAT, 15.0);
    double waited = 0.0;
    while (waited < 2500.0 && !is_fullscreen_bar_vram(b.oled_ram_framebuffer())) {
        b.step_ms(10.0);
        waited += 10.0;
    }
    CHECK(is_fullscreen_bar_vram(b.oled_ram_framebuffer()));
    b.step_ms(550.0);  // Mid count-in, metronome clicks audible
    CHECK(!filter_note_ons(cap.sam, 15U).empty());

    // Press NOTE REPEAT to cancel mid-COUNT_IN
    cap.clear();
    b.button_tap(MpkButton::NOTE_REPEAT, 18.0, 25.0);
    CHECK(b.oled_ram_framebuffer() == stock_vram);
    CHECK(b.led_level(LED_NOTE_REPEAT) == 4);

    // Zero further metronome clicks over next 1.5s
    cap.clear();
    b.step_ms(1500.0);
    CHECK(filter_note_ons(cap.sam, 15U).empty());
    CHECK(filter_note_ons(cap.usb, 15U).empty());

    // Slot 2 still empty & memory % unchanged
    b.button_press(MpkButton::NOTE_REPEAT, 15.0);
    CHECK(b.led_level(pad_led_index(1U)) == 0);
    b.button_release(MpkButton::NOTE_REPEAT, 15.0);
    (void)overview_empty_vram;

    cap.assert_protocol_invariants(b);
    tu::assert_app_runtime_flash_safety(b, fw);
}

// ============================================================================
// CUJ-09: Stop Recording Short Partial Bar (< 1/2 bar) & Bar-1 Discard
// ============================================================================
void test_cuj09_stop_short_bar_and_bar1_discard(const MpkFirmwareImage& fw) {
    MpkPlayBoard b(fw, true);
    TimedCapture cap;
    cap.attach(b);
    b.boot();
    b.button_tap(MpkButton::INTERNAL_SOUNDS);
    set_bpm_via_tap_encoder(b, 240U);  // 1 bar = 1000 ms

    // Part A: Bar-1 < 0.5 bar (< 500 ms) discards recording & leaves slot empty
    {
        const auto rs = arm_slot_and_enter_recording(b, cap, 0U);
        b.step_ms(60.0);
        b.key_tap(12U, 100U, 40.0);
        const double el = ticks_to_ms(b.tick_count() - rs.rec_start_tick);
        CHECK(el < 450.0);
        b.button_tap(MpkButton::NOTE_REPEAT, 18.0, 20.0);

        b.button_press(MpkButton::NOTE_REPEAT, 15.0);
        CHECK(b.led_level(pad_led_index(0U)) == 0);  // Discarded -> empty!
        b.button_release(MpkButton::NOTE_REPEAT, 15.0);

        cap.clear();
        b.step_ms(1300.0);
        CHECK(filter_note_ons(cap.sam, 1U).empty());
    }

    // Part B: Bar 2+ < 1/2 bar (3.35 bars -> trims to 3 full bars = 288 ticks = 3000 ms)
    {
        const auto rs = arm_slot_and_enter_recording(b, cap, 0U);
        auto wait_to_ms = [&](double target_ms) {
            const double cur_ms = ticks_to_ms(b.tick_count() - rs.rec_start_tick);
            if (target_ms > cur_ms) b.step_ms(target_ms - cur_ms);
        };
        wait_to_ms(120.0);  b.key_tap(12U, 100U, 40.0);  // Bar 1: C4 (60)
        wait_to_ms(1120.0); b.key_tap(16U, 100U, 40.0);  // Bar 2: E4 (64)
        wait_to_ms(2120.0); b.key_tap(19U, 100U, 40.0);  // Bar 3: G4 (67)
        wait_to_ms(3120.0); b.key_tap(23U, 100U, 40.0);  // Bar 4 (3.12 bars): B4 (71) -> MUST BE TRIMMED!
        wait_to_ms(3350.0);                              // 3.35 bars (< 3.5)
        b.button_tap(MpkButton::NOTE_REPEAT, 18.0, 15.0);

        cap.clear();
        b.step_ms(6600.0);  // > 2 full 3-bar cycles (6000 ms)
        const auto ons = filter_note_ons(cap.sam, 1U);
        const auto offs = filter_note_offs(cap.sam, 1U);
        std::vector<uint64_t> c4_ticks;
        bool saw_e4 = false, saw_g4 = false, saw_b4 = false;
        for (const auto& ev : ons) {
            if (ev.note == 60U) c4_ticks.push_back(ev.tick);
            if (ev.note == 64U) saw_e4 = true;
            if (ev.note == 67U) saw_g4 = true;
            if (ev.note == 71U) saw_b4 = true;
        }
        CHECK(c4_ticks.size() >= 2U);
        CHECK(saw_e4 && saw_g4);
        CHECK(!saw_b4);  // Trailing partial-bar note discarded!
        const double period_ms = ticks_to_ms(c4_ticks[1] - c4_ticks[0]);
        CHECK(std::fabs(period_ms - 3000.0) < 60.0);  // Exact 3 full bars = 288 ticks
        CHECK(offs.size() >= ons.size() - 1U);
    }

    cap.assert_protocol_invariants(b);
    tu::assert_app_runtime_flash_safety(b, fw);
}

// ============================================================================
// CUJ-10: Stop Recording Long Partial Bar (>= 1/2 bar) Silence Pad
// ============================================================================
void test_cuj10_stop_long_bar_silence_pad(const MpkFirmwareImage& fw) {
    MpkPlayBoard b(fw, true);
    TimedCapture cap;
    cap.attach(b);
    b.boot();
    b.button_tap(MpkButton::INTERNAL_SOUNDS);
    set_bpm_via_tap_encoder(b, 240U);  // 1 bar = 1000 ms

    const auto rs = arm_slot_and_enter_recording(b, cap, 0U);
    auto wait_to_ms = [&](double target_ms) {
        const double cur_ms = ticks_to_ms(b.tick_count() - rs.rec_start_tick);
        if (target_ms > cur_ms) b.step_ms(target_ms - cur_ms);
    };
    wait_to_ms(120.0);  b.key_tap(12U, 100U, 40.0);  // Bar 1: C4 (60)
    wait_to_ms(1120.0); b.key_tap(16U, 100U, 40.0);  // Bar 2: E4 (64)
    wait_to_ms(2120.0); b.key_tap(19U, 100U, 40.0);  // Bar 3: G4 (67)
    wait_to_ms(3550.0); b.key_tap(24U, 100U, 40.0);  // Bar 4 (3.55 bars): C5 (72) -> MUST BE KEPT!
    wait_to_ms(3760.0);                              // 3.76 bars (>= 3.5)
    b.button_tap(MpkButton::NOTE_REPEAT, 18.0, 15.0);

    // Live note played right after stop must NOT be recorded into the padded silence
    b.key_tap(22U, 100U, 30.0);  // A#4 (70)

    cap.clear();
    b.step_ms(8800.0);  // > 2 full 4-bar cycles (8000 ms)
    const auto ons = filter_note_ons(cap.sam, 1U);
    const auto offs = filter_note_offs(cap.sam, 1U);
    std::vector<uint64_t> c4_ticks;
    bool saw_e4 = false, saw_g4 = false, saw_c5 = false, saw_live_after = false;
    for (const auto& ev : ons) {
        if (ev.note == 60U) c4_ticks.push_back(ev.tick);
        if (ev.note == 64U) saw_e4 = true;
        if (ev.note == 67U) saw_g4 = true;
        if (ev.note == 72U) saw_c5 = true;
        if (ev.note == 70U) saw_live_after = true;
    }
    CHECK(c4_ticks.size() >= 2U);
    CHECK(saw_e4 && saw_g4 && saw_c5);
    CHECK(!saw_live_after);
    const double period_ms = ticks_to_ms(c4_ticks[1] - c4_ticks[0]);
    CHECK(std::fabs(period_ms - 4000.0) < 60.0);  // Exact 4 full bars = 384 ticks (silence padded!)
    CHECK(offs.size() >= ons.size() - 1U);

    cap.assert_protocol_invariants(b);
    tu::assert_app_runtime_flash_safety(b, fw);
}

// ============================================================================
// CUJ-11: Quick Record (FULL LEVEL + NOTE REPEAT)
// ============================================================================
void test_cuj11_quick_record_first_empty(const MpkFirmwareImage& fw) {
    MpkPlayBoard b(fw, true);
    TimedCapture cap;
    cap.attach(b);
    b.boot();
    b.button_tap(MpkButton::INTERNAL_SOUNDS);
    set_bpm_via_tap_encoder(b, 240U);

    auto quick_record_1bar = [&](uint8_t key_idx) {
        b.button_press(MpkButton::FULL_LEVEL, 15.0);
        b.button_tap(MpkButton::NOTE_REPEAT, 18.0, 15.0);
        b.button_release(MpkButton::FULL_LEVEL, 15.0);
        // Must NEVER toggle FULL LEVEL latch on release!
        CHECK(b.read_sram_u8(0x2000'3FF9U) == 0U);
        CHECK(b.led_level(LED_FULL_LEVEL) == 4);
        const auto rs = wait_arm_through_count_in_to_rec(b, cap);
        b.step_ms(80.0);
        b.key_tap(key_idx, 100U, 35.0);
        const double el = ticks_to_ms(b.tick_count() - rs.rec_start_tick);
        if (el < 680.0) b.step_ms(680.0 - el);
        b.button_tap(MpkButton::NOTE_REPEAT, 18.0, 15.0);
    };

    // 1) All empty -> arms PAD 1 (Ch 2)
    quick_record_1bar(0U);
    b.button_press(MpkButton::NOTE_REPEAT, 25.0);
    CHECK(b.led_level(pad_led_index(0U)) == 32);
    CHECK(b.led_level(pad_led_index(1U)) == 0);
    b.button_release(MpkButton::NOTE_REPEAT, 15.0);

    // 2) Record PAD 2 explicitly -> slots 1 & 2 occupied, slot 3 empty
    record_simple_1bar_melodic(b, cap, 1U, 2U);

    // 3) FULL LEVEL + NOTE REPEAT scans 1->8 and arms PAD 3 (Ch 4)!
    quick_record_1bar(4U);
    b.button_press(MpkButton::NOTE_REPEAT, 25.0);
    CHECK(b.led_level(pad_led_index(0U)) == 32);
    CHECK(b.led_level(pad_led_index(1U)) == 32);
    CHECK(b.led_level(pad_led_index(2U)) == 32);
    CHECK(b.led_level(pad_led_index(3U)) == 0);
    b.button_release(MpkButton::NOTE_REPEAT, 15.0);

    // 4) Fill remaining slots 4..8 via quick record
    for (uint8_t s = 3U; s < 8U; ++s) {
        quick_record_1bar(static_cast<uint8_t>(5U + s));
    }
    b.button_press(MpkButton::NOTE_REPEAT, 25.0);
    for (uint8_t p = 0U; p < 8U; ++p) {
        CHECK(b.led_level(pad_led_index(p)) == 32);
    }
    b.button_release(MpkButton::NOTE_REPEAT, 15.0);

    // 5) All 8 slots occupied -> FULL LEVEL + NOTE REPEAT is a clean NO-OP!
    b.button_press(MpkButton::FULL_LEVEL, 15.0);
    b.button_tap(MpkButton::NOTE_REPEAT, 18.0, 15.0);
    b.button_release(MpkButton::FULL_LEVEL, 15.0);
    b.step_ms(120.0);
    CHECK(b.read_sram_u8(0x2000'3FF9U) == 0U);
    CHECK(b.led_level(LED_NOTE_REPEAT) == 4);  // Not armed/blinking!
    CHECK(!is_fullscreen_bar_vram(b.oled_ram_framebuffer()));

    // All 8 loops Ch 2..Ch 9 still play intact
    cap.clear();
    b.step_ms(1150.0);
    for (uint8_t s = 0U; s < 8U; ++s) {
        CHECK(!filter_note_ons(cap.sam, static_cast<uint8_t>(1U + s)).empty());
    }

    cap.assert_protocol_invariants(b);
    tu::assert_app_runtime_flash_safety(b, fw);
}

// ============================================================================
// CUJ-12: Loop Selection, Mute/Unmute & Release Clear (NOTE REPEAT + short tap)
// ============================================================================
void test_cuj12_select_mute_unmute_and_release_clear(const MpkFirmwareImage& fw) {
    MpkPlayBoard b(fw, true);
    TimedCapture cap;
    cap.attach(b);
    b.boot();
    b.button_tap(MpkButton::INTERNAL_SOUNDS);
    b.step_ms(20.0);
    const auto stock_vram = b.oled_ram_framebuffer();
    set_bpm_via_tap_encoder(b, 240U);  // 1 bar = 1000 ms

    // Record Loop 1 with a long sustained note (~700 ms) so muting mid-note proves immediate Note Off flush
    {
        const auto rs = arm_slot_and_enter_recording(b, cap, 0U);
        b.step_ms(60.0);
        b.key_press(12U, 100U);
        b.step_ms(700.0);
        b.key_release(12U);
        const double el = ticks_to_ms(b.tick_count() - rs.rec_start_tick);
        if (el < 820.0) b.step_ms(820.0 - el);
        b.button_tap(MpkButton::NOTE_REPEAT, 18.0, 15.0);
    }
    record_simple_1bar_melodic(b, cap, 1U, 19U);

    // Hold NOTE REPEAT -> PAD 1 & 2 bright (32), PAD 3..8 off (0), Overview OLED
    b.button_press(MpkButton::NOTE_REPEAT, 25.0);
    CHECK(b.led_level(pad_led_index(0U)) == 32);
    CHECK(b.led_level(pad_led_index(1U)) == 32);
    CHECK(b.led_level(pad_led_index(2U)) == 0);
    const auto overview_vram = b.oled_ram_framebuffer();
    CHECK(is_looper_metro_overview_vram(overview_vram));

    // Tier 1 long press (700 ms, 650 ms..2.0 s) on PAD 1 -> selects Loop 1 WITHOUT muting (blinks 32 <-> 0,
    // Selected Loop OLED with 1-bar segment count, no Ch 10 drum)
    cap.clear();
    b.set_pad_pressure(0U, 0.75f);
    b.step_ms(700.0);
    b.set_pad_adc(0U, 0U);
    b.step_ms(25.0);
    CHECK(filter_note_ons(cap.sam, 9U).empty());
    const auto selected_vram = b.oled_ram_framebuffer();
    CHECK(is_looper_bottom_bar_vram(selected_vram, 1U));  // 1-bar loop -> 1 segment (0, 127)
    CHECK(selected_vram != overview_vram);

    bool saw_32 = false, saw_0 = false;
    for (int i = 0; i < 8; ++i) {
        const int lvl = b.led_level(pad_led_index(0U));
        if (lvl == 32) saw_32 = true;
        if (lvl == 0) saw_0 = true;
        b.step_ms(60.0);
    }
    CHECK(saw_32 && saw_0);

    // Wait until Ch 2 Note On is active, then short tap (< 650 ms) on PAD 1 -> MUTE + immediate Note Off!
    cap.clear();
    double w = 0.0;
    while (w < 1200.0 && filter_note_ons(cap.sam, 1U).empty()) {
        b.step_ms(10.0);
        w += 10.0;
    }
    CHECK(!filter_note_ons(cap.sam, 1U).empty());
    cap.clear();
    b.pad_strike(0U, 0.75f, 30.0, 25.0);
    CHECK(!filter_note_offs(cap.sam, 1U).empty());  // Immediate Note Off flush on mute!
    CHECK(!filter_note_offs(cap.usb, 1U).empty());

    // While selected & muted: blinks dim (5 <-> 0) and Ch 2 stays silent while Ch 3 plays!
    bool saw_dim = false, saw_off = false, saw_bright_muted = false;
    cap.clear();
    for (int i = 0; i < 12; ++i) {
        const int lvl = b.led_level(pad_led_index(0U));
        if (lvl == 5) saw_dim = true;
        if (lvl == 0) saw_off = true;
        if (lvl == 32) saw_bright_muted = true;
        b.step_ms(95.0);
    }
    CHECK(saw_dim && saw_off && !saw_bright_muted);
    CHECK(filter_note_ons(cap.sam, 1U).empty());
    CHECK(!filter_note_ons(cap.sam, 2U).empty());  // Loop 2 unaffected!

    // Long press PAD 2 (700 ms) -> selects PAD 2 WITHOUT muting it; PAD 1 (unselected & muted) sits steady dim (5)!
    b.set_pad_pressure(1U, 0.75f);
    b.step_ms(700.0);
    b.set_pad_adc(1U, 0U);
    b.step_ms(25.0);
    CHECK(b.led_level(pad_led_index(0U)) == 5);

    // Short tap PAD 1 -> unmutes AND selects PAD 1 -> resumes Ch 2 playback!
    b.pad_strike(0U, 0.75f, 30.0, 25.0);
    cap.clear();
    b.step_ms(1150.0);
    CHECK(!filter_note_ons(cap.sam, 1U).empty());

    // Release NOTE REPEAT -> clears selection, exits Looper OLED to stock, pads return to stock drum pads
    b.button_release(MpkButton::NOTE_REPEAT, 25.0);
    CHECK(b.oled_ram_framebuffer() == stock_vram);
    CHECK(b.led_level(pad_led_index(0U)) == 0);
    CHECK(b.led_level(pad_led_index(1U)) == 0);

    cap.clear();
    b.set_pad_pressure(0U, 0.75f);
    b.step_ms(30.0);
    CHECK(b.led_level(pad_led_index(0U)) == 32);
    CHECK(!filter_note_ons(cap.sam, 9U).empty());
    b.set_pad_adc(0U, 0U);
    b.step_ms(30.0);
    CHECK(b.led_level(pad_led_index(0U)) == 0);

    cap.assert_protocol_invariants(b);
    tu::assert_app_runtime_flash_safety(b, fw);
}

// ============================================================================
// CUJ-13: Loop Volume Control (NOTE REPEAT + Selected + Encoder)
// ============================================================================
void test_cuj13_loop_volume_control(const MpkFirmwareImage& fw) {
    MpkPlayBoard b(fw, true);
    TimedCapture cap;
    cap.attach(b);
    b.boot();
    b.button_tap(MpkButton::INTERNAL_SOUNDS);
    set_bpm_via_tap_encoder(b, 240U);

    record_simple_1bar_melodic(b, cap, 0U, 12U);
    record_simple_1bar_melodic(b, cap, 1U, 19U);

    const uint16_t bpm_before = tu::read_sram_u16(b, 0x2000'3DE8U);
    b.button_press(MpkButton::NOTE_REPEAT, 15.0);
    // Select Loop 1 without muting via 700 ms long press
    b.set_pad_pressure(0U, 0.75f);
    b.step_ms(700.0);
    b.set_pad_adc(0U, 0U);
    b.step_ms(25.0);
    const auto vram_before = b.oled_ram_framebuffer();

    cap.clear();
    b.encoder_turn(-6, 15.0);  // 100 (unified GM/GS default) -> 76
    const auto vram_down = b.oled_ram_framebuffer();
    CHECK(vram_down != vram_before);
    const auto ccs_down_sam = filter_ccs(cap.sam, 1U, 7U);
    const auto ccs_down_usb = filter_ccs(cap.usb, 1U, 7U);
    CHECK(!ccs_down_sam.empty() && ccs_down_sam.back().val == 76U);
    CHECK(!ccs_down_usb.empty() && ccs_down_usb.back().val == 76U);
    CHECK(filter_ccs(cap.sam, 2U, 7U).empty());  // Loop 2 untouched

    cap.clear();
    b.encoder_turn(4, 15.0);  // 76 -> 92
    const auto ccs_up_sam = filter_ccs(cap.sam, 1U, 7U);
    const auto ccs_up_usb = filter_ccs(cap.usb, 1U, 7U);
    CHECK(!ccs_up_sam.empty() && ccs_up_sam.back().val == 92U);
    CHECK(!ccs_up_usb.empty() && ccs_up_usb.back().val == 92U);
    CHECK(tu::read_sram_u16(b, 0x2000'3DE8U) == bpm_before);  // BPM untouched

    b.button_release(MpkButton::NOTE_REPEAT, 20.0);

    // After release, Encoder returns to live voice browsing (Ch 1 PC)
    cap.clear();
    b.encoder_turn(2);
    CHECK(b.live_voice() == 2U);
    CHECK(has_exact_msg(cap.sam, {0xC0U, 2U}));
    CHECK(filter_ccs(cap.sam, 1U, 7U).empty());

    cap.assert_protocol_invariants(b);
    tu::assert_app_runtime_flash_safety(b, fw);
}

// ============================================================================
// CUJ-14: Loop Deletion & Memory Recovery (NOTE REPEAT + long press PAD N)
// ============================================================================
void test_cuj14_loop_deletion_and_memory_recovery(const MpkFirmwareImage& fw) {
    MpkPlayBoard b(fw, true);
    TimedCapture cap;
    cap.attach(b);
    b.boot();
    b.button_tap(MpkButton::INTERNAL_SOUNDS);
    set_bpm_via_tap_encoder(b, 240U);

    // Capture empty 100% MEM overview top header (page 0)
    b.button_press(MpkButton::NOTE_REPEAT, 15.0);
    std::array<uint8_t, 128> hdr_100{};
    std::memcpy(hdr_100.data(), b.oled_ram_framebuffer().data(), 128U);
    b.button_release(MpkButton::NOTE_REPEAT, 15.0);

    // Record Loop 1 with ~22 notes so free memory % drops visibly below 100% (~98%)
    {
        const auto rs = arm_slot_and_enter_recording(b, cap, 0U);
        for (int i = 0; i < 22; ++i) {
            b.key_tap(static_cast<uint8_t>(i % 12), 95U, 20.0);
            b.step_ms(12.0);
        }
        const double el = ticks_to_ms(b.tick_count() - rs.rec_start_tick);
        if (el < 820.0) b.step_ms(820.0 - el);
        b.button_tap(MpkButton::NOTE_REPEAT, 18.0, 15.0);
    }
    record_simple_1bar_melodic(b, cap, 1U, 19U);

    // Hold NOTE REPEAT -> header shows < 100% memory
    b.button_press(MpkButton::NOTE_REPEAT, 25.0);
    std::array<uint8_t, 128> hdr_used{};
    std::memcpy(hdr_used.data(), b.oled_ram_framebuffer().data(), 128U);
    CHECK(hdr_used != hdr_100);
    CHECK(b.led_level(pad_led_index(0U)) == 32);
    CHECK(b.led_level(pad_led_index(1U)) == 32);

    // Tier 2 (2.0 s) on PAD 1 -> shows DELETE warning OLED; releasing at 2.3 s ABORTS deletion
    b.set_pad_pressure(0U, 0.75f);
    b.step_ms(2150.0);
    CHECK(is_looper_delete_warn_vram(b.oled_ram_framebuffer()));
    b.step_ms(150.0);
    b.set_pad_adc(0U, 0U);
    b.step_ms(35.0);
    CHECK(is_looper_bottom_bar_vram(b.oled_ram_framebuffer(), 1U));  // Returned to Selected Loop view!
    // Loop 1 NOT deleted & still plays cleanly!
    cap.clear();
    b.step_ms(1100.0);
    CHECK(!filter_note_ons(cap.sam, 1U).empty());

    // Tier 3 (4.0 s total hold, i.e. 2.0 s after DELETE appears) on PAD 1 -> deletes Loop 1!
    cap.clear();
    b.set_pad_pressure(0U, 0.75f);
    b.step_ms(2100.0);
    CHECK(is_looper_delete_warn_vram(b.oled_ram_framebuffer()));
    b.step_ms(2050.0);
    b.set_pad_adc(0U, 0U);
    b.step_ms(35.0);
    CHECK(b.led_level(pad_led_index(0U)) == 0);
    CHECK(b.led_level(pad_led_index(1U)) == 32);

    // Verify Loop 1 silent and Loop 2 still plays cleanly (pool compacted!)
    cap.clear();
    b.step_ms(1150.0);
    CHECK(filter_note_ons(cap.sam, 1U).empty());
    const auto l2_ons = filter_note_ons(cap.sam, 2U);
    CHECK(!l2_ons.empty() && l2_ons[0].note == 67U);

    // 4.0 s hold on PAD 2 -> deletes Loop 2, memory returns to 100% (header matches hdr_100!)
    b.set_pad_pressure(1U, 0.75f);
    b.step_ms(4150.0);
    b.set_pad_adc(1U, 0U);
    b.step_ms(35.0);
    CHECK(b.led_level(pad_led_index(1U)) == 0);
    std::array<uint8_t, 128> hdr_after{};
    std::memcpy(hdr_after.data(), b.oled_ram_framebuffer().data(), 128U);
    CHECK(hdr_after == hdr_100);

    b.button_release(MpkButton::NOTE_REPEAT, 15.0);
    cap.assert_protocol_invariants(b);
    tu::assert_app_runtime_flash_safety(b, fw);
}

// ============================================================================
// CUJ-15: Multi-Bar Loop & Sustained Long Notes
// ============================================================================
void test_cuj15_multibar_sustained_notes(const MpkFirmwareImage& fw) {
    MpkPlayBoard b(fw, true);
    TimedCapture cap;
    cap.attach(b);
    b.boot();
    b.button_tap(MpkButton::INTERNAL_SOUNDS);
    set_bpm_via_tap_encoder(b, 240U);  // 1 bar = 1000 ms, 2 bars = 2000 ms

    const auto rs = arm_slot_and_enter_recording(b, cap, 0U);
    auto wait_to_ms = [&](double target_ms) {
        const double cur_ms = ticks_to_ms(b.tick_count() - rs.rec_start_tick);
        if (target_ms > cur_ms) b.step_ms(target_ms - cur_ms);
    };

    // Hold C4 (60) across Bar 1 -> Bar 2 barline for ~1450 ms!
    wait_to_ms(150.0);
    b.key_press(12U, 100U);
    wait_to_ms(1600.0);
    b.key_release(12U);

    // Hold G4 (67) across stop boundary (1680 ms .. stop at 1880 ms -> padded to 2000 ms)
    wait_to_ms(1680.0);
    b.key_press(19U, 100U);
    wait_to_ms(1880.0);
    b.button_tap(MpkButton::NOTE_REPEAT, 18.0, 15.0);
    b.key_release(19U);

    // Observe 2+ full cycles (4600 ms) on Ch 2
    cap.clear();
    b.step_ms(4600.0);
    const auto ons = filter_note_ons(cap.sam, 1U);
    const auto offs = filter_note_offs(cap.sam, 1U);

    std::vector<uint64_t> c4_ons, c4_offs, g4_ons, g4_offs;
    for (const auto& ev : ons) {
        if (ev.note == 60U) c4_ons.push_back(ev.tick);
        if (ev.note == 67U) g4_ons.push_back(ev.tick);
    }
    for (const auto& ev : offs) {
        if (ev.note == 60U) c4_offs.push_back(ev.tick);
        if (ev.note == 67U) g4_offs.push_back(ev.tick);
    }
    CHECK(c4_ons.size() >= 2U && c4_offs.size() >= 2U);
    CHECK(g4_ons.size() >= 2U && g4_offs.size() >= 2U);

    // Verify 2-bar loop period (~2000 ms)
    const double loop_period_ms = ticks_to_ms(c4_ons[1] - c4_ons[0]);
    CHECK(std::fabs(loop_period_ms - 2000.0) < 60.0);

    // Find first C4 off strictly after first C4 on -> duration must be ~1450 ms (NOT cut at 1 bar!)
    uint64_t paired_off = 0ULL;
    for (uint64_t t : c4_offs) {
        if (t > c4_ons[0]) {
            paired_off = t;
            break;
        }
    }
    CHECK(paired_off > c4_ons[0]);
    const double c4_dur_ms = ticks_to_ms(paired_off - c4_ons[0]);
    CHECK(c4_dur_ms >= 1300.0 && c4_dur_ms <= 1600.0);

    // Verify G4 is also cleanly closed on each cycle (zero stuck notes)
    uint64_t g4_off = 0ULL;
    for (uint64_t t : g4_offs) {
        if (t > g4_ons[0]) {
            g4_off = t;
            break;
        }
    }
    CHECK(g4_off > g4_ons[0] && ticks_to_ms(g4_off - g4_ons[0]) < 400.0);

    cap.assert_protocol_invariants(b);
    tu::assert_app_runtime_flash_safety(b, fw);
}

// ============================================================================
// CUJ-16: Mixed Multi-Bar Loop Lengths + Live BPM Sync
// ============================================================================
void test_cuj16_mixed_bar_lengths_and_bpm_sync(const MpkFirmwareImage& fw) {
    MpkPlayBoard b(fw, true);
    TimedCapture cap;
    cap.attach(b);
    b.boot();
    b.button_tap(MpkButton::INTERNAL_SOUNDS);
    set_bpm_via_tap_encoder(b, 240U);  // 1 bar = 1000 ms

    // Loop 1 (PAD 1, Ch 2) = 1 bar (96 ticks)
    record_simple_1bar_melodic(b, cap, 0U, 12U);

    // Loop 2 (PAD 2, Ch 3) = 3 bars (288 ticks)
    {
        const auto rs = arm_slot_and_enter_recording(b, cap, 1U);
        b.step_ms(80.0);
        b.key_tap(19U, 100U, 40.0);
        const double el = ticks_to_ms(b.tick_count() - rs.rec_start_tick);
        if (el < 2750.0) b.step_ms(2750.0 - el);  // 2.75 bars -> pads to 3 full bars
        b.button_tap(MpkButton::NOTE_REPEAT, 18.0, 15.0);
    }

    // Measure at 240 BPM: Loop 1 = ~1000 ms, Loop 2 = ~3000 ms
    cap.clear();
    b.step_ms(6500.0);
    {
        const auto l1 = filter_note_ons(cap.sam, 1U);
        const auto l2 = filter_note_ons(cap.sam, 2U);
        CHECK(l1.size() >= 5U && l2.size() >= 2U);
        const double p1 = ticks_to_ms(l1[1].tick - l1[0].tick);
        const double p2 = ticks_to_ms(l2[1].tick - l2[0].tick);
        CHECK(std::fabs(p1 - 1000.0) < 55.0);
        CHECK(std::fabs(p2 - 3000.0) < 75.0);
        CHECK(std::fabs((p2 / p1) - 3.0) < 0.12);
    }

    // Live BPM change 240 -> 120 BPM (period doubles cleanly while 3:1 ratio stays exact!)
    set_bpm_via_tap_encoder(b, 120U);
    CHECK(tu::read_sram_u16(b, 0x2000'3DE8U) == 120U);

    cap.clear();
    b.step_ms(12800.0);
    {
        const auto l1 = filter_note_ons(cap.sam, 1U);
        const auto l2 = filter_note_ons(cap.sam, 2U);
        CHECK(l1.size() >= 5U && l2.size() >= 2U);
        const double p1 = ticks_to_ms(l1[1].tick - l1[0].tick);
        const double p2 = ticks_to_ms(l2[1].tick - l2[0].tick);
        CHECK(std::fabs(p1 - 2000.0) < 80.0);
        CHECK(std::fabs(p2 - 6000.0) < 120.0);
        CHECK(std::fabs((p2 / p1) - 3.0) < 0.12);
    }

    cap.assert_protocol_invariants(b);
    tu::assert_app_runtime_flash_safety(b, fw);
}

// ============================================================================
// CUJ-17: Per-Loop Lock, Opposite-Surface Disable & Channel Map
// ============================================================================
void test_cuj17_per_loop_lock_and_channel_map(const MpkFirmwareImage& fw) {
    MpkPlayBoard b(fw, true);
    TimedCapture cap;
    cap.attach(b);
    b.boot();
    b.button_tap(MpkButton::INTERNAL_SOUNDS);
    set_bpm_via_tap_encoder(b, 240U);

    // Case A: KEYS mode, Melodic first note -> blocks DRUMS button & disables Drum Pads
    {
        const auto rs = arm_slot_and_enter_recording(b, cap, 0U);
        b.step_ms(60.0);
        // Pressing DRUMS mid-recording is disallowed/ignored!
        b.button_tap(MpkButton::DRUMS, 18.0, 15.0);
        CHECK(b.live_mode() == 0U);
        CHECK(b.led_level(LED_KEYS) == 32);

        // Lock Loop 1 to Melodic
        b.key_tap(12U, 100U, 35.0);

        // Striking Drum PAD 5 must be completely disabled (zero Ch 10 audio/MIDI)
        cap.clear();
        b.pad_strike(4U, 0.80f, 30.0, 25.0);
        CHECK(filter_note_ons(cap.sam, 9U).empty());
        CHECK(filter_note_ons(cap.usb, 9U).empty());

        const double el = ticks_to_ms(b.tick_count() - rs.rec_start_tick);
        if (el < 680.0) b.step_ms(680.0 - el);
        cap.clear();
        b.button_tap(MpkButton::NOTE_REPEAT, 18.0, 15.0);

        // Verify Loop 1 on Ch 2 uses GS Melodic (40 12 15 00) and Drum Pad immediately re-enables!
        CHECK(has_exact_msg(cap.sam, make_gs_part_mode_sysex(1U, false)));
        cap.clear();
        b.pad_strike(4U, 0.80f, 30.0, 25.0);
        CHECK(!filter_note_ons(cap.sam, 9U).empty());
    }

    // Case B: KEYS mode, Drum first hit -> disables Piano Keys until stop, Loop 2 on Ch 3 is GS Drums
    {
        const auto rs = arm_slot_and_enter_recording(b, cap, 1U);
        b.step_ms(60.0);
        b.pad_strike(0U, 0.80f, 30.0, 25.0);  // Locks Loop 2 to Drums

        cap.clear();
        b.key_tap(16U, 100U, 35.0);  // Piano key must be completely disabled!
        CHECK(filter_note_ons(cap.sam, 0U).empty());
        CHECK(filter_note_ons(cap.usb, 0U).empty());

        const double el = ticks_to_ms(b.tick_count() - rs.rec_start_tick);
        if (el < 680.0) b.step_ms(680.0 - el);
        cap.clear();
        b.button_tap(MpkButton::NOTE_REPEAT, 18.0, 15.0);

        CHECK(has_exact_msg(cap.sam, make_gs_part_mode_sysex(2U, true)));
        const auto l2_pcs = filter_pcs(cap.sam, 2U);
        CHECK(!l2_pcs.empty() && TimedCapture::is_valid_gs_drum_pc(l2_pcs.back()));

        // Piano key immediately re-enables on Ch 1!
        cap.clear();
        b.key_tap(16U, 100U, 35.0);
        CHECK(!filter_note_ons(cap.sam, 0U).empty());
    }

    // Case C: DRUMS mode -> KEYS button blocked during RECORDING; Chord Pad lock disables drum keys;
    //         Drum-key lock disables Chord Pads
    b.button_tap(MpkButton::DRUMS, 18.0, 15.0);
    CHECK(b.live_mode() == 1U);
    {
        const auto rs = arm_slot_and_enter_recording(b, cap, 2U);
        b.step_ms(60.0);
        // Pressing KEYS mid-recording must be blocked!
        b.button_tap(MpkButton::KEYS, 18.0, 15.0);
        CHECK(b.live_mode() == 1U);

        // Strike Chord Pad PAD 1 -> locks Loop 3 to Melodic (Ch 1 triad)
        b.pad_strike(0U, 0.75f, 30.0, 25.0);
        // Press drum key 0 -> MUST BE DISABLED!
        cap.clear();
        b.key_tap(0U, 100U, 35.0);
        CHECK(filter_note_ons(cap.sam, 9U).empty());
        CHECK(filter_note_ons(cap.usb, 9U).empty());

        const double el = ticks_to_ms(b.tick_count() - rs.rec_start_tick);
        if (el < 680.0) b.step_ms(680.0 - el);
        cap.clear();
        b.button_tap(MpkButton::NOTE_REPEAT, 18.0, 15.0);
        CHECK(has_exact_msg(cap.sam, make_gs_part_mode_sysex(3U, false)));

        // Drum key immediately re-enables on Ch 10!
        cap.clear();
        b.key_tap(0U, 100U, 35.0);
        CHECK(!filter_note_ons(cap.sam, 9U).empty());
    }
    {
        const auto rs = arm_slot_and_enter_recording(b, cap, 3U);
        b.step_ms(60.0);
        // Press drum key 0 -> locks Loop 4 to Drums
        b.key_tap(0U, 100U, 35.0);
        // Strike Chord Pad PAD 1 -> MUST BE DISABLED!
        cap.clear();
        b.pad_strike(0U, 0.75f, 30.0, 25.0);
        CHECK(filter_note_ons(cap.sam, 0U).empty());
        CHECK(filter_note_ons(cap.usb, 0U).empty());

        const double el = ticks_to_ms(b.tick_count() - rs.rec_start_tick);
        if (el < 680.0) b.step_ms(680.0 - el);
        cap.clear();
        b.button_tap(MpkButton::NOTE_REPEAT, 18.0, 15.0);
        CHECK(has_exact_msg(cap.sam, make_gs_part_mode_sysex(4U, true)));
    }

    // Verify slot 8 maps strictly to Ch 9 (0-based ch 8)
    b.button_tap(MpkButton::KEYS, 18.0, 15.0);
    cap.clear();
    record_simple_1bar_melodic(b, cap, 7U, 12U);
    CHECK(has_exact_msg(cap.sam, make_gs_part_mode_sysex(8U, false)));
    cap.clear();
    b.step_ms(1150.0);
    CHECK(!filter_note_ons(cap.sam, 8U).empty());

    cap.assert_protocol_invariants(b);
    tu::assert_app_runtime_flash_safety(b, fw);
}

// ============================================================================
// CUJ-18: 6-Knob Snapshot Isolation & Non-Recorded Motion
// ============================================================================
void test_cuj18_fx_snapshot_and_non_recorded_motion(const MpkFirmwareImage& fw) {
    MpkPlayBoard b(fw, true);
    TimedCapture cap;
    cap.attach(b);
    b.boot();
    b.button_tap(MpkButton::INTERNAL_SOUNDS);
    set_bpm_via_tap_encoder(b, 240U);

    // Set 6 knobs before Loop 1:
    // Bank A: K1 FILTER (CC 74), K2 RESO (CC 71), K3 REVERB (CC 91), K4 CHORUS (CC 93)
    CHECK(b.led_level(LED_KNOB_BANK_A) == 32);
    b.sweep_knob(0U, 0.85f);
    b.sweep_knob(1U, 0.25f);
    b.sweep_knob(2U, 0.75f);
    b.sweep_knob(3U, 0.35f);
    // Bank B: K1 ATTACK (CC 73), K2 RELEASE (CC 72), plus K3/K4 global EQ
    b.button_tap(MpkButton::KNOB_BANK);
    CHECK(b.led_level(LED_KNOB_BANK_B) == 32);
    b.sweep_knob(0U, 0.80f);
    b.sweep_knob(1U, 0.20f);
    b.sweep_knob(2U, 0.70f);  // Global EQ LOW NRPN 3700H
    b.sweep_knob(3U, 0.65f);  // Global EQ HIGH NRPN 3703H

    // Capture exact live 6-knob values stored in firmware SRAM (0x20003C4A, stride 2 u16)
    std::array<uint8_t, 6> snap1{};
    for (uint8_t i = 0U; i < 6U; ++i) {
        snap1[i] = static_cast<uint8_t>(tu::read_sram_u16(b, 0x2000'3C4AU + i * 4U) & 0x7FU);
    }
    CHECK(snap1[0] > 90U && snap1[1] < 45U && snap1[2] > 80U &&
          snap1[3] > 25U && snap1[3] < 60U && snap1[4] > 85U && snap1[5] < 40U);

    // Record Loop 1 (PAD 1, Ch 2); move Knobs + Joystick wildly MID-RECORDING!
    b.button_tap(MpkButton::KNOB_BANK);  // Back to Bank A
    const auto rs1 = arm_slot_and_enter_recording(b, cap, 0U);
    b.step_ms(80.0);
    b.key_tap(12U, 100U, 45.0);
    b.sweep_knob(0U, 0.15f);
    b.sweep_knob(1U, 0.90f);
    b.set_joystick(0.9f, 0.85f, 10.0);
    b.set_joystick(-0.8f, -0.8f, 10.0);
    b.set_joystick(0.0f, 0.0f, 10.0);
    const double el1 = ticks_to_ms(b.tick_count() - rs1.rec_start_tick);
    if (el1 < 720.0) b.step_ms(720.0 - el1);

    cap.clear();
    b.button_tap(MpkButton::NOTE_REPEAT, 18.0, 15.0);

    // Loop 1 setup on Ch 2 MUST emit exact START snapshot snap1 (NOT mid-recording swept values!)
    static constexpr std::array<uint8_t, 6> kFxCCs = {74U, 71U, 91U, 93U, 73U, 72U};
    for (uint8_t i = 0U; i < 6U; ++i) {
        CHECK(has_exact_msg(cap.sam, {0xB1U, kFxCCs[i], snap1[i]}));
        CHECK(has_exact_msg(cap.usb, {0xB1U, kFxCCs[i], snap1[i]}));
    }

    // Play 2 cycles of Loop 1 -> ZERO Pitch Bend (0xE1), ZERO CC 1/11, ZERO CC automation, ZERO NRPN on Ch 2!
    cap.clear();
    b.step_ms(2200.0);
    CHECK(!filter_note_ons(cap.sam, 1U).empty());
    for (const auto& m : cap.sam) {
        if (m.bytes.empty()) continue;
        if ((m.bytes[0] & 0x0FU) == 1U) {
            const uint8_t hi = m.bytes[0] & 0xF0U;
            CHECK(hi != 0xE0U);  // No Pitch Bend recorded
            CHECK(hi != 0xB0U);  // No dynamic CC or NRPN recorded on Ch 2!
        }
    }

    // Change all 6 knobs to opposite values before recording Loop 2 (PAD 2, Ch 3)
    b.sweep_knob(0U, 0.15f);
    b.sweep_knob(1U, 0.90f);
    b.sweep_knob(2U, 0.12f);
    b.sweep_knob(3U, 0.88f);
    b.button_tap(MpkButton::KNOB_BANK);
    b.sweep_knob(0U, 0.18f);
    b.sweep_knob(1U, 0.88f);
    std::array<uint8_t, 6> snap2{};
    for (uint8_t i = 0U; i < 6U; ++i) {
        snap2[i] = static_cast<uint8_t>(tu::read_sram_u16(b, 0x2000'3C4AU + i * 4U) & 0x7FU);
        CHECK(std::abs(static_cast<int>(snap2[i]) - static_cast<int>(snap1[i])) >= 40);
    }

    const auto rs2 = arm_slot_and_enter_recording(b, cap, 1U);
    b.step_ms(80.0);
    b.key_tap(19U, 100U, 40.0);
    const double el2 = ticks_to_ms(b.tick_count() - rs2.rec_start_tick);
    if (el2 < 720.0) b.step_ms(720.0 - el2);
    cap.clear();
    b.button_tap(MpkButton::NOTE_REPEAT, 18.0, 15.0);

    for (uint8_t i = 0U; i < 6U; ++i) {
        CHECK(has_exact_msg(cap.sam, {0xB2U, kFxCCs[i], snap2[i]}));
        CHECK(has_exact_msg(cap.usb, {0xB2U, kFxCCs[i], snap2[i]}));
    }

    cap.assert_protocol_invariants(b);
    tu::assert_app_runtime_flash_safety(b, fw);
}

// ============================================================================
// CUJ-19: Master VOLUME Knob Preserves Loop Mix Balance
// ============================================================================
void test_cuj19_master_volume_preserves_loop_mix(const MpkFirmwareImage& fw) {
    MpkPlayBoard b(fw, true);
    TimedCapture cap;
    cap.attach(b);
    b.boot();
    b.button_tap(MpkButton::INTERNAL_SOUNDS);
    set_bpm_via_tap_encoder(b, 240U);

    record_simple_1bar_melodic(b, cap, 0U, 12U);
    record_simple_1bar_melodic(b, cap, 1U, 19U);

    // Set distinct loop mix levels: Loop 1 = 60, Loop 2 = 116 (from unified default 100)
    b.button_press(MpkButton::NOTE_REPEAT, 15.0);
    b.set_pad_pressure(0U, 0.75f);
    b.step_ms(700.0);
    b.set_pad_adc(0U, 0U);
    b.step_ms(25.0);
    b.encoder_turn(-10, 15.0);  // 100 -> 60
    b.set_pad_pressure(1U, 0.75f);
    b.step_ms(700.0);
    b.set_pad_adc(1U, 0U);
    b.step_ms(25.0);
    b.encoder_turn(4, 15.0);    // 100 -> 116
    b.button_release(MpkButton::NOTE_REPEAT, 15.0);

    // Sweep Master VOLUME pot across low / high / mid
    cap.clear();
    b.set_volume(0.25f, 15.0);
    b.set_volume(0.85f, 15.0);
    b.set_volume(0.50f, 15.0);

    bool saw_low = false, saw_high = false;
    bool any_cc7 = false;
    for (const auto& m : cap.sam) {
        if (m.bytes.size() == 8U && m.bytes[0] == 0xF0U && m.bytes[1] == 0x7FU &&
            m.bytes[2] == 0x7FU && m.bytes[3] == 0x04U && m.bytes[4] == 0x01U &&
            m.bytes[5] == 0x00U && m.bytes[7] == 0xF7U) {
            if (m.bytes[6] < 50U) saw_low = true;
            if (m.bytes[6] > 90U) saw_high = true;
        }
        if (m.bytes.size() == 3U && (m.bytes[0] & 0xF0U) == 0xB0U && m.bytes[1] == 7U) {
            any_cc7 = true;
        }
    }
    CHECK(saw_low && saw_high);
    CHECK(!any_cc7);  // NEVER overwrites per-channel CC 7!
    // Master Volume SysEx must NOT leak to USB MIDI
    CHECK(!has_any_sysex(cap.usb));

    // Confirm Loop 1 & Loop 2 individual CC 7 mix levels were completely untouched (+1 step -> 64 and 120)
    b.button_press(MpkButton::NOTE_REPEAT, 15.0);
    cap.clear();
    b.set_pad_pressure(0U, 0.75f);
    b.step_ms(700.0);
    b.set_pad_adc(0U, 0U);
    b.step_ms(25.0);
    b.encoder_turn(1, 15.0);
    const auto c1 = filter_ccs(cap.sam, 1U, 7U);
    CHECK(!c1.empty() && c1.back().val == 64U);

    cap.clear();
    b.set_pad_pressure(1U, 0.75f);
    b.step_ms(700.0);
    b.set_pad_adc(1U, 0U);
    b.step_ms(25.0);
    b.encoder_turn(1, 15.0);
    const auto c2 = filter_ccs(cap.sam, 2U, 7U);
    CHECK(!c2.empty() && c2.back().val == 120U);
    b.button_release(MpkButton::NOTE_REPEAT, 15.0);

    cap.assert_protocol_invariants(b);
    tu::assert_app_runtime_flash_safety(b, fw);
}

// ============================================================================
// CUJ-20: FAVORITES LED Yield & Re-Paint Integrity
// ============================================================================
void test_cuj20_favorites_led_yield_and_repaint(const MpkFirmwareImage& fw) {
    MpkPlayBoard b(fw, true);
    TimedCapture cap;
    cap.attach(b);
    b.boot();
    b.button_tap(MpkButton::INTERNAL_SOUNDS);
    set_bpm_via_tap_encoder(b, 240U);

    // Loop 1 unmuted (bright 32), Loop 2 muted (dim 5)
    record_simple_1bar_melodic(b, cap, 0U, 12U);
    record_simple_1bar_melodic(b, cap, 1U, 19U);
    b.button_press(MpkButton::NOTE_REPEAT, 15.0);
    b.pad_strike(1U, 0.75f, 30.0, 25.0);  // Short tap (< 650 ms) mutes & selects Loop 2
    b.button_release(MpkButton::NOTE_REPEAT, 15.0);

    // Case A: Hold NOTE REPEAT -> press & hold FAVORITES -> release FAVORITES
    b.button_press(MpkButton::NOTE_REPEAT, 25.0);
    CHECK(b.led_level(pad_led_index(0U)) == 32);
    CHECK(b.led_level(pad_led_index(1U)) == 5);
    CHECK(b.led_level(pad_led_index(2U)) == 0);

    b.button_press(MpkButton::FAVORITES, 25.0);
    // FAVORITES takes over pad LEDs (slot 0 active fav = 32, slot 1 != 5 -> 0)
    CHECK(b.led_level(pad_led_index(1U)) == 0);

    b.button_release(MpkButton::FAVORITES, 25.0);
    // Immediately repaints Looper pad LEDs while NOTE REPEAT is still held!
    CHECK(b.led_level(pad_led_index(0U)) == 32);
    CHECK(b.led_level(pad_led_index(1U)) == 5);
    CHECK(b.led_level(pad_led_index(2U)) == 0);

    // Case B: Release NOTE REPEAT, then press & release FAVORITES -> pad LEDs stay stock (0 at rest)
    b.button_release(MpkButton::NOTE_REPEAT, 20.0);
    b.button_press(MpkButton::FAVORITES, 20.0);
    b.button_release(MpkButton::FAVORITES, 20.0);
    for (uint8_t p = 0U; p < 8U; ++p) {
        CHECK(b.led_level(pad_led_index(p)) == 0);
    }

    cap.assert_protocol_invariants(b);
    tu::assert_app_runtime_flash_safety(b, fw);
}

// ============================================================================
// CUJ-21: Stock Minimal UI & Normal Drums Outside NOTE REPEAT
// ============================================================================
void test_cuj21_stock_minimal_ui_and_normal_drums(const MpkFirmwareImage& fw) {
    MpkPlayBoard b(fw, true);
    TimedCapture cap;
    cap.attach(b);
    b.boot();
    b.button_tap(MpkButton::INTERNAL_SOUNDS);
    set_bpm_via_tap_encoder(b, 240U);
    b.step_ms(1350.0);  // Wait for BPM toast to expire
    const auto stock_vram = b.oled_ram_framebuffer();

    // Record Loop 1 -> after stop & NOTE REPEAT released, OLED returns to stock while Loop 1 runs
    record_simple_1bar_melodic(b, cap, 0U, 12U);
    CHECK(b.oled_ram_framebuffer() == stock_vram);
    CHECK(b.oled().vram() == stock_vram);

    cap.clear();
    b.step_ms(1150.0);
    CHECK(!filter_note_ons(cap.sam, 1U).empty());

    // Normal drum pads work with stock pad LED reactivity outside NOTE REPEAT
    cap.clear();
    b.set_pad_pressure(0U, 0.75f);
    b.step_ms(30.0);
    CHECK(b.led_level(pad_led_index(0U)) == 32);
    CHECK(!filter_note_ons(cap.sam, 9U).empty());
    b.set_pad_adc(0U, 0U);
    b.step_ms(30.0);
    CHECK(b.led_level(pad_led_index(0U)) == 0);

    // Arm PAD 2 and release NOTE REPEAT -> pad LEDs IMMEDIATELY act as normal drum pads even while armed/recording!
    const auto rs = arm_slot_and_enter_recording(b, cap, 1U);
    CHECK(is_fullscreen_recording_vram(b.oled_ram_framebuffer()));
    // Sweep a knob mid-recording -> must NOT leak stock knob text onto full-screen OLED!
    b.sweep_knob(0U, 0.80f);
    CHECK(is_fullscreen_recording_vram(b.oled_ram_framebuffer()));

    // Strike PAD 3 during active recording (with NOTE REPEAT released) -> lights up as normal drum pad & emits Ch 10!
    cap.clear();
    b.set_pad_pressure(2U, 0.80f);
    b.step_ms(30.0);
    CHECK(b.led_level(pad_led_index(2U)) == 32);
    CHECK(!filter_note_ons(cap.sam, 9U).empty());
    b.set_pad_adc(2U, 0U);
    b.step_ms(30.0);
    CHECK(b.led_level(pad_led_index(2U)) == 0);

    const double el = ticks_to_ms(b.tick_count() - rs.rec_start_tick);
    if (el < 700.0) b.step_ms(700.0 - el);
    b.button_tap(MpkButton::NOTE_REPEAT, 18.0, 25.0);
    CHECK(b.oled_ram_framebuffer() == stock_vram);

    cap.assert_protocol_invariants(b);
    tu::assert_app_runtime_flash_safety(b, fw);
}

// ============================================================================
// CUJ-22: Remote HID Control (0xD0..0xD8) Verification
// ============================================================================
void test_cuj22_remote_hid_control(const MpkFirmwareImage& fw) {
    MpkPlayBoard b(fw, true);
    TimedCapture cap;
    cap.attach(b);
    b.boot();

    auto dump_vram_hid = [&]() {
        std::array<uint8_t, Ssd1306Display::FB_SIZE> out{};
        for (uint16_t off = 0U; off < 512U; off += 24U) {
            const uint8_t len = static_cast<uint8_t>(std::min<uint16_t>(24U, 512U - off));
            std::array<uint8_t, 32> req{};
            req[2] = 0xD1U;
            req[3] = static_cast<uint8_t>(off & 0xFFU);
            req[4] = static_cast<uint8_t>(off >> 8U);
            req[5] = len;
            const auto rep = hid_dbg_xfer(b, req);
            CHECK(rep[3] == 0U && rep[6] == len);
            std::memcpy(out.data() + off, rep.data() + 7U, len);
        }
        return out;
    };

    // 0xD0 Info
    {
        std::array<uint8_t, 32> req{};
        req[2] = 0xD0U;
        const auto rep = hid_dbg_xfer(b, req);
        CHECK(rep[3] == 0U && rep[4] == 0x00U && rep[5] == 0x31U);
    }
    // 0xD1 VRAM exact match + 0xD2 LEDs exact match + 0xD3 State + 0xD4 SRAM peek
    CHECK(dump_vram_hid() == b.oled_ram_framebuffer());
    {
        std::array<uint8_t, 32> req{};
        req[2] = 0xD2U;
        const auto rep = hid_dbg_xfer(b, req);
        CHECK(rep[3] == 0U && rep[28] == 1U);
        for (uint8_t i = 0U; i < 24U; ++i) CHECK(rep[4U + i] == b.led_level(i));
    }
    {
        std::array<uint8_t, 32> req{};
        req[2] = 0xD3U; req[3] = 0U;
        const auto s0 = hid_dbg_xfer(b, req);
        CHECK(s0[3] == 0U && s0[8] == 0U && s0[9] == 1U);
        // HIL-03 regression: verify true live SRAM addresses for oct/banks/arp/fav
        CHECK(s0[13] == 4U);  // KEYBED_OCTAVE (0x20003FD1, default 4 = 0)
        CHECK(s0[14] == 0U);  // PAD_BANK_CUR  (0x20003FF6, 0=A)
        CHECK(s0[15] == 0U);  // KNOB_BANK_CUR (0x20003FE4, 0=A)
        CHECK(s0[17] == 0U);  // ARP_ACTIVE    (0x20003DD8, 0=OFF)
        CHECK(s0[19] == 0U);  // FAV_ACTIVE_SLOT (0x20003FFD, 0..7)
        req[3] = 1U;
        const auto s1 = hid_dbg_xfer(b, req);
        CHECK(s1[3] == 0U && std::memcmp(&s1[5], "FAV: MPC", 8U) == 0);
    }
    {
        std::array<uint8_t, 32> req{};
        req[2] = 0xD4U; req[3] = 0x40U; req[4] = 0x37U; req[5] = 8U;
        const auto p = hid_dbg_xfer(b, req);
        CHECK(p[3] == 0U && std::memcmp(&p[7], "FAV: MPC", 8U) == 0);
        // B1 shared peek bounds rejection: 0xD1 (>512) & 0xD4 (>0x8000)
        std::array<uint8_t, 32> bad_d1{};
        bad_d1[2] = 0xD1U; bad_d1[3] = 500U & 0xFFU; bad_d1[4] = 500U >> 8U; bad_d1[5] = 20U;
        CHECK(hid_dbg_xfer(b, bad_d1)[3] == 1U);
        std::array<uint8_t, 32> bad_d4{};
        bad_d4[2] = 0xD4U; bad_d4[3] = 0xF0U; bad_d4[4] = 0x7FU; bad_d4[5] = 24U;
        CHECK(hid_dbg_xfer(b, bad_d4)[3] == 1U);
    }

    // Drive v00.31 features purely via HID 0xD5 / 0xD6 / 0xD7 / 0xD8:
    // 1) Enable Internal Sounds via 0xD5 virtual button press+release
    auto hid_btn = [&](MpkButton btn, bool down) {
        std::array<uint8_t, 32> req{};
        req[2] = 0xD5U; req[3] = down ? 1U : 2U; req[4] = static_cast<uint8_t>(btn);
        CHECK(hid_dbg_xfer(b, req, 15.0)[3] == 0U);
    };
    hid_btn(MpkButton::INTERNAL_SOUNDS, true);
    hid_btn(MpkButton::INTERNAL_SOUNDS, false);
    CHECK(!b.amp_muted());

    // 1b) HIL-03 live 0xD3 telemetry check: toggle OCT_PLUS, PAD_BANK, KNOB_BANK, ARP via 0xD5
    {
        auto tap_btn = [&](MpkButton btn) {
            std::array<uint8_t, 32> req{};
            req[2] = 0xD5U; req[3] = 1U; req[4] = static_cast<uint8_t>(btn);
            CHECK(hid_dbg_xfer(b, req, 25.0)[3] == 0U);
            req[3] = 2U;
            CHECK(hid_dbg_xfer(b, req, 20.0)[3] == 0U);
        };
        tap_btn(MpkButton::OCT_PLUS);
        tap_btn(MpkButton::PAD_BANK);
        tap_btn(MpkButton::KNOB_BANK);
        tap_btn(MpkButton::ARP);
        std::array<uint8_t, 32> req{};
        req[2] = 0xD3U; req[3] = 0U;
        const auto s0 = hid_dbg_xfer(b, req);
        CHECK(s0[3] == 0U);
        CHECK(s0[13] == 5U);  // OCT +1
        CHECK(s0[14] == 1U);  // Pad Bank B
        CHECK(s0[15] == 1U);  // Knob Bank B
        CHECK(s0[17] == 1U);  // Arp ON
        // Restore cleanly to defaults
        tap_btn(MpkButton::OCT_MINUS);
        tap_btn(MpkButton::PAD_BANK);
        tap_btn(MpkButton::KNOB_BANK);
        tap_btn(MpkButton::ARP);
        const auto s0_restored = hid_dbg_xfer(b, req);
        CHECK(s0_restored[13] == 4U);
        CHECK(s0_restored[14] == 0U);
        CHECK(s0_restored[15] == 0U);
        CHECK(s0_restored[17] == 0U);
    }

    // 2) Toggle Metronome ON via 0xD5 INTERNAL_SOUNDS + NOTE_REPEAT, adjust vol via 0xD7 encoder
    cap.clear();
    hid_btn(MpkButton::INTERNAL_SOUNDS, true);
    hid_btn(MpkButton::NOTE_REPEAT, true);
    hid_btn(MpkButton::NOTE_REPEAT, false);
    {
        std::array<uint8_t, 32> enc{};
        enc[2] = 0xD7U; enc[3] = static_cast<uint8_t>(int8_t{-3});
        CHECK(hid_dbg_xfer(b, enc, 15.0)[3] == 0U);
    }
    hid_btn(MpkButton::INTERNAL_SOUNDS, false);
    CHECK(!b.amp_muted());
    CHECK(has_exact_msg(cap.sam, {0xCFU, 115U}));
    CHECK(has_exact_msg(cap.sam, {0xBFU, 7U, 88U}));

    // 3) Hold NOTE_REPEAT via 0xD5 -> verify 0xD1 VRAM shows Looper Overview & 0xD2 shows LED 13 active
    hid_btn(MpkButton::NOTE_REPEAT, true);
    const auto looper_hid_vram = dump_vram_hid();
    CHECK(is_looper_metro_overview_vram(looper_hid_vram));
    {
        std::array<uint8_t, 32> req{};
        req[2] = 0xD2U;
        const auto leds = hid_dbg_xfer(b, req);
        CHECK(leds[4U + LED_NOTE_REPEAT] == 32U || leds[4U + LED_NOTE_REPEAT] == 4U);
    }
    // Release all via 0xD5 action=5
    {
        std::array<uint8_t, 32> rel_all{};
        rel_all[2] = 0xD5U; rel_all[3] = 5U;
        CHECK(hid_dbg_xfer(b, rel_all, 20.0)[3] == 0U);
    }

    // 4) Virtual key (0xD5 action 3/4), virtual pad ADC (0xD6 + ch16 reject), virtual sustain (0xD8)
    cap.clear();
    {
        std::array<uint8_t, 32> kp{};
        kp[2] = 0xD5U; kp[3] = 3U; kp[4] = 12U; kp[5] = 100U;
        CHECK(hid_dbg_xfer(b, kp, 20.0)[3] == 0U);
        kp[3] = 4U;
        CHECK(hid_dbg_xfer(b, kp, 15.0)[3] == 0U);
        CHECK(!filter_note_ons(cap.sam, 0U).empty());
    }
    {
        std::array<uint8_t, 32> bad_bat{};
        bad_bat[2] = 0xD6U; bad_bat[3] = 1U; bad_bat[4] = 16U; bad_bat[5] = 0x10U;
        CHECK(hid_dbg_xfer(b, bad_bat)[3] == 1U);

        cap.clear();
        std::array<uint8_t, 32> pad{};
        pad[2] = 0xD6U; pad[3] = 1U; pad[4] = 1U; pad[5] = 3500U & 0xFFU; pad[6] = 3500U >> 8U;
        CHECK(hid_dbg_xfer(b, pad, 30.0)[3] == 0U);
        pad[3] = 0U;
        CHECK(hid_dbg_xfer(b, pad, 30.0)[3] == 0U);
        CHECK(!filter_note_ons(cap.sam, 9U).empty());
    }
    {
        cap.clear();
        std::array<uint8_t, 32> sus{};
        sus[2] = 0xD8U; sus[3] = 1U;
        CHECK(hid_dbg_xfer(b, sus, 20.0)[3] == 0U);
        sus[3] = 0U;
        CHECK(hid_dbg_xfer(b, sus, 20.0)[3] == 0U);
        CHECK(has_exact_msg(cap.usb, {0xB0U, 64U, 127U}));
        CHECK(has_exact_msg(cap.usb, {0xB0U, 64U, 0U}));
    }
    // B1 pruned dead sub-opcodes: 0xD5 action=6 (raw_matrix) & 0xD6 mode=3 must cleanly return ERR_ARG (1)
    {
        std::array<uint8_t, 32> dead_d5{};
        dead_d5[2] = 0xD5U; dead_d5[3] = 6U; dead_d5[4] = 8U; dead_d5[5] = 0U; dead_d5[6] = 1U;
        CHECK(hid_dbg_xfer(b, dead_d5)[3] == 1U);
        std::array<uint8_t, 32> dead_d6{};
        dead_d6[2] = 0xD6U; dead_d6[3] = 3U; dead_d6[4] = 1U;
        CHECK(hid_dbg_xfer(b, dead_d6)[3] == 1U);
    }

    cap.assert_protocol_invariants(b);
    tu::assert_app_runtime_flash_safety(b, fw);
}

// ============================================================================
// CUJ-23: Focus-Aware ARP ON/OFF (KEYS Arp vs DRUMS Note Repeat)
// ============================================================================
void test_cuj23_focus_aware_arp_and_nr(const MpkFirmwareImage& fw) {
    MpkPlayBoard b(fw, true);
    TimedCapture cap;
    cap.attach(b);
    b.boot();
    b.button_tap(MpkButton::INTERNAL_SOUNDS);

    CHECK(b.live_mode() == 0U);  // KEYS focus
    CHECK(b.led_level(LED_ARP) == 4);
    CHECK(b.led_level(LED_NOTE_REPEAT) == 4);

    // KEYS focus: ARP + [E3 :: 1/16] edits Arp div WITHOUT toggling Arp ON
    b.button_press(MpkButton::ARP, 15.0);
    b.key_tap(4U, 80U, 25.0);
    b.button_release(MpkButton::ARP, 15.0);
    CHECK(b.read_sram_u8(0x2000'3DDAU) == 4U);
    CHECK(b.read_sram_u8(0x2000'3DD8U) == 0U);  // Arp still OFF
    CHECK(b.led_level(LED_ARP) == 4);

    // Clean ARP tap in KEYS focus -> Keyboard Arp ON (LED 10 == 32), LED 13 untouched!
    b.button_tap(MpkButton::ARP);
    CHECK(b.read_sram_u8(0x2000'3DD8U) == 1U);
    CHECK(b.read_sram_u8(0x2000'3FFAU) == 0U);  // Drums NR still OFF
    CHECK(b.led_level(LED_ARP) == 32);
    CHECK(b.led_level(LED_NOTE_REPEAT) == 4);

    // Verify Keyboard Arp fires arpeggiated notes on Ch 1
    cap.clear();
    b.key_press(0U, 90U);
    b.key_press(4U, 90U);
    b.key_press(7U, 90U);
    b.step_ms(550.0);
    b.key_release(0U);
    b.key_release(4U);
    b.key_release(7U);
    CHECK(filter_note_ons(cap.sam, 0U).size() >= 4U);

    // Switch to DRUMS focus -> LED 10 immediately drops to OFF (4) reflecting RAM_NR_ACTIVE == 0,
    // while RAM_ARP_ACTIVE remains preserved and Arp is SUSPENDED!
    b.button_tap(MpkButton::DRUMS);
    CHECK(b.live_mode() == 1U);
    CHECK(b.led_level(LED_ARP) == 4);
    CHECK(b.read_sram_u8(0x2000'3DD8U) == 1U);  // Preserved!
    CHECK(b.read_sram_u8(0x2000'3FFAU) == 0U);

    // Hold keys in DRUMS mode -> Arp suspended (Ch 10 drums only, zero Ch 1 arpeggio)
    cap.clear();
    b.key_press(0U, 90U);
    b.key_press(4U, 90U);
    b.step_ms(350.0);
    b.key_release(0U);
    b.key_release(4U);
    CHECK(filter_note_ons(cap.sam, 0U).empty());
    CHECK(filter_note_ons(cap.sam, 9U).size() == 2U);

    // DRUMS focus: ARP + [E3 :: 1/16] + [G4 :: SWING 50%] + Encoder BPM -> edits without toggling NR!
    const uint16_t bpm0 = tu::read_sram_u16(b, 0x2000'3DE8U);
    b.button_press(MpkButton::ARP, 15.0);
    b.key_tap(4U, 80U, 25.0);
    b.key_tap(19U, 80U, 25.0);
    b.encoder_turn(2, 15.0);
    b.button_release(MpkButton::ARP, 15.0);
    CHECK(tu::read_sram_u16(b, 0x2000'3DE8U) == bpm0 + 2U);
    CHECK(b.read_sram_u8(0x2000'3FFAU) == 0U);
    CHECK(b.led_level(LED_ARP) == 4);

    // Clean ARP tap in DRUMS focus -> Drums Note Repeat ON (LED 10 == 32), LED 13 stays Looper-only!
    b.button_tap(MpkButton::ARP);
    CHECK(b.read_sram_u8(0x2000'3FFAU) == 1U);
    CHECK(b.led_level(LED_ARP) == 32);
    CHECK(b.led_level(LED_NOTE_REPEAT) == 4);

    // Hold drum key 0 in DRUMS mode -> Drums Note Repeat fires repeated Ch 10 hits!
    cap.clear();
    b.key_press(0U, 90U);
    b.step_ms(400.0);
    b.key_release(0U);
    CHECK(filter_note_ons(cap.sam, 9U).size() >= 3U);

    // Switch back to KEYS focus -> BOTH Arp & Drums NR remain independently active!
    b.button_tap(MpkButton::KEYS);
    CHECK(b.led_level(LED_ARP) == 32);
    CHECK(b.read_sram_u8(0x2000'3DD8U) == 1U);
    CHECK(b.read_sram_u8(0x2000'3FFAU) == 1U);

    // Keyboard Arp immediately resumes on keys (Ch 1) AND Drums NR works on drum pads (Ch 10)
    cap.clear();
    b.key_press(0U, 90U);
    b.key_press(4U, 90U);
    b.step_ms(400.0);
    b.key_release(0U);
    b.key_release(4U);
    CHECK(filter_note_ons(cap.sam, 0U).size() >= 3U);

    cap.clear();
    b.set_pad_pressure(0U, 0.80f);
    b.step_ms(350.0);
    b.set_pad_adc(0U, 0U);
    b.step_ms(30.0);
    CHECK(filter_note_ons(cap.sam, 9U).size() >= 2U);

    // Disable ONLY Keyboard Arp in KEYS focus -> Drums NR stays ON when returning to DRUMS!
    b.button_tap(MpkButton::ARP);
    CHECK(b.led_level(LED_ARP) == 4);
    CHECK(b.read_sram_u8(0x2000'3DD8U) == 0U);
    CHECK(b.read_sram_u8(0x2000'3FFAU) == 1U);
    b.button_tap(MpkButton::DRUMS);
    CHECK(b.led_level(LED_ARP) == 32);

    cap.assert_protocol_invariants(b);
    tu::assert_app_runtime_flash_safety(b, fw);
}

// ============================================================================
// CUJ-24: USB MIDI Channel Mirroring (Ch 2..9, Ch 16) & 0% Pool Auto-Finalize
// ============================================================================
void test_cuj24_usb_mirroring_and_pool_full_autofinalize(const MpkFirmwareImage& fw) {
    // Part A: Dual output mirroring (SAM + USB) & USB-only continuation with INTERNAL SOUNDS OFF
    {
        MpkPlayBoard b(fw, true);
        TimedCapture cap;
        cap.attach(b);
        b.boot();
        b.button_tap(MpkButton::INTERNAL_SOUNDS);
        set_bpm_via_tap_encoder(b, 240U);

        // Enable Metronome (Ch 16)
        b.button_press(MpkButton::INTERNAL_SOUNDS, 15.0);
        b.button_tap(MpkButton::NOTE_REPEAT, 18.0, 15.0);
        b.button_release(MpkButton::INTERNAL_SOUNDS, 15.0);

        // Record melodic Loop 1 (Ch 2) & drum Loop 2 (Ch 3)
        record_simple_1bar_melodic(b, cap, 0U, 12U);
        {
            const auto rs = arm_slot_and_enter_recording(b, cap, 1U);
            b.step_ms(80.0);
            b.pad_strike(0U, 0.80f, 30.0, 25.0);
            const double el = ticks_to_ms(b.tick_count() - rs.rec_start_tick);
            if (el < 700.0) b.step_ms(700.0 - el);
            cap.clear();
            b.button_tap(MpkButton::NOTE_REPEAT, 18.0, 15.0);
            // GS SysEx goes to SAM ONLY, never USB; PC/CCs mirror to BOTH!
            CHECK(has_exact_msg(cap.sam, make_gs_part_mode_sysex(2U, true)));
            CHECK(!has_any_sysex(cap.usb));
            CHECK(!filter_pcs(cap.sam, 2U).empty());
            CHECK(filter_pcs(cap.usb, 2U) == filter_pcs(cap.sam, 2U));
            CHECK(!filter_ccs(cap.usb, 2U, 7U).empty());
        }

        // Verify Ch 2, Ch 3, Ch 16 mirror identically to SAM & USB while INTERNAL SOUNDS ON
        cap.clear();
        b.step_ms(1150.0);
        CHECK(!filter_note_ons(cap.sam, 1U).empty() && filter_note_ons(cap.usb, 1U).size() == filter_note_ons(cap.sam, 1U).size());
        CHECK(!filter_note_ons(cap.sam, 2U).empty() && filter_note_ons(cap.usb, 2U).size() == filter_note_ons(cap.sam, 2U).size());
        CHECK(!filter_note_ons(cap.sam, 15U).empty() && filter_note_ons(cap.usb, 15U).size() == filter_note_ons(cap.sam, 15U).size());

        // 3-state INTERNAL SOUNDS: State B -> first tap steps B->C (metro OFF, IntSounds ON),
        // second tap steps C->A (IntSounds OFF -> SAM stops receiving loops, USB MIDI CONTINUES!)
        b.button_tap(MpkButton::INTERNAL_SOUNDS);
        CHECK(!b.amp_muted());  // State C: IntSounds ON, metro OFF
        b.button_tap(MpkButton::INTERNAL_SOUNDS);
        CHECK(b.amp_muted());   // State A: IntSounds OFF, metro OFF
        cap.clear();
        b.step_ms(1150.0);
        CHECK(filter_note_ons(cap.sam, 1U).empty());
        CHECK(filter_note_ons(cap.sam, 2U).empty());
        CHECK(filter_note_ons(cap.sam, 15U).empty());
        CHECK(!filter_note_ons(cap.usb, 1U).empty());
        CHECK(!filter_note_ons(cap.usb, 2U).empty());
        // Verify COUNT_IN temporary metronome in State A still streams Ch 16 over USB MIDI while SAM stays silent!
        cap.clear();
        b.button_press(MpkButton::NOTE_REPEAT, 15.0);
        b.pad_strike(2U, 0.75f, 30.0, 25.0);
        b.button_release(MpkButton::NOTE_REPEAT, 15.0);
        b.step_ms(1500.0);
        CHECK(filter_note_ons(cap.sam, 15U).empty());
        CHECK(!filter_note_ons(cap.usb, 15U).empty());
        b.button_tap(MpkButton::NOTE_REPEAT, 18.0, 15.0);
        cap.assert_protocol_invariants(b);
        tu::assert_app_runtime_flash_safety(b, fw);
    }

    // Part B: Standalone (USB unplugged) stays completely non-blocking & streams to SAM2635 cleanly
    {
        MpkPlayBoard b_sa(fw, false);
        TimedCapture cap_sa;
        cap_sa.attach(b_sa);
        b_sa.boot();
        b_sa.step_ms(1100.0);  // Standalone auto-enables Internal Sounds
        CHECK(!b_sa.amp_muted());
        set_bpm_via_tap_encoder(b_sa, 240U);
        b_sa.button_press(MpkButton::INTERNAL_SOUNDS, 15.0);
        b_sa.button_tap(MpkButton::NOTE_REPEAT, 18.0, 15.0);
        b_sa.button_release(MpkButton::INTERNAL_SOUNDS, 15.0);
        cap_sa.clear();
        b_sa.step_ms(650.0);
        CHECK(!filter_note_ons(cap_sa.sam, 15U).empty());
        CHECK(cap_sa.usb.empty());
        cap_sa.assert_protocol_invariants(b_sa);
        tu::assert_app_runtime_flash_safety(b_sa, fw);
    }

    // Part C: 0% Pool Auto-Finalize — fill all 1,400 pool slots mid-recording with a note held!
    {
        MpkPlayBoard b(fw, true);
        TimedCapture cap;
        cap.attach(b);
        b.boot();
        b.button_tap(MpkButton::INTERNAL_SOUNDS);
        b.step_ms(20.0);
        const auto stock_vram = b.oled_ram_framebuffer();
        set_bpm_via_tap_encoder(b, 240U);  // 1 bar = 1000 ms

        const auto rs = arm_slot_and_enter_recording(b, cap, 0U);
        // Keep key 0 held throughout so it is STILL open when pool hits 1,400!
        b.key_press(0U, 100U);

        // Rapidly pump 10-key chords in parallel (each cycle injects 10 notes cleanly via raw contacts)
        // 140 batches x 10 notes = 1,400 notes (~3.5s emulated time, ~0.3s real time!)
        bool auto_finalized = false;
        for (int batch = 0; batch < 170; ++batch) {
            if (!is_fullscreen_bar_vram(b.oled_ram_framebuffer())) {
                auto_finalized = true;
                break;
            }
            // Press 10 keys (indices 2..11) simultaneously
            for (uint8_t k = 2U; k < 12U; ++k) b.set_key_break(k, true);
            b.step_ms(4.0);
            for (uint8_t k = 2U; k < 12U; ++k) b.set_key_make(k, true);
            b.step_ms(10.0);
            // Release all 10 keys
            for (uint8_t k = 2U; k < 12U; ++k) b.set_key_make(k, false);
            b.step_ms(2.0);
            for (uint8_t k = 2U; k < 12U; ++k) b.set_key_break(k, false);
            b.step_ms(8.0);
        }
        b.key_release(0U);
        b.step_ms(25.0);

        CHECK(auto_finalized);
        CHECK(b.oled_ram_framebuffer() == stock_vram);  // Exited full-screen recording automatically!
        CHECK(b.led_level(LED_NOTE_REPEAT) == 4);       // No longer recording!

        // Verify Loop 1 committed on Ch 2 and replays with zero hung notes (including held key 0 = C3/48)
        b.button_press(MpkButton::NOTE_REPEAT, 25.0);
        CHECK(b.led_level(pad_led_index(0U)) == 32);
        b.button_release(MpkButton::NOTE_REPEAT, 15.0);

        cap.clear();
        b.step_ms(7500.0);
        const auto l1_ons = filter_note_ons(cap.sam, 1U);
        const auto l1_offs = filter_note_offs(cap.sam, 1U);
        const auto l1_usb_offs = filter_note_offs(cap.usb, 1U);
        CHECK(l1_ons.size() >= 100U);
        CHECK(l1_offs.size() >= 100U);
        // Verify held note 48 received a clean Note Off in playback (both SAM & USB)!
        bool saw_48_off_sam = false;
        bool saw_48_off_usb = false;
        for (const auto& ev : l1_offs) {
            if (ev.note == 48U) saw_48_off_sam = true;
        }
        for (const auto& ev : l1_usb_offs) {
            if (ev.note == 48U) saw_48_off_usb = true;
        }
        CHECK(saw_48_off_sam && saw_48_off_usb);
        (void)rs;

        cap.assert_protocol_invariants(b);
        tu::assert_app_runtime_flash_safety(b, fw);
    }
}

// ============================================================================
// CUJ-25: DRUMS Focus Swapped Routing (Keys -> Ch 10, Chord Pads -> Ch 1)
// ============================================================================
void test_cuj25_drums_swapped_routing(const MpkFirmwareImage& fw) {
    MpkPlayBoard b(fw, true);
    TimedCapture cap;
    cap.attach(b);
    b.boot();
    b.button_tap(MpkButton::INTERNAL_SOUNDS);

    // 1) KEYS mode standard routing + shift KEYS octave UP twice (+2 -> C3 plays 72)
    cap.clear();
    b.key_tap(0U, 95U, 30.0);
    CHECK(filter_note_ons(cap.sam, 0U).size() == 1U && filter_note_ons(cap.sam, 0U)[0].note == 48U);
    b.button_tap(MpkButton::OCT_PLUS);
    b.button_tap(MpkButton::OCT_PLUS);
    b.step_ms(260.0);
    CHECK(b.led_level(LED_OCT_PLUS) > 4);
    cap.clear();
    b.key_tap(0U, 95U, 30.0);
    CHECK(filter_note_ons(cap.sam, 0U).size() == 1U && filter_note_ons(cap.sam, 0U)[0].note == 72U);

    // 2) Switch to DRUMS mode -> octave drops to 0 (MIDI 36..60 on Ch 10), KEYS octave saved in SRAM!
    b.button_tap(MpkButton::DRUMS);
    b.step_ms(20.0);
    CHECK(b.live_mode() == 1U);
    CHECK(b.led_level(LED_OCT_PLUS) == 4 && b.led_level(LED_OCT_MINUS) == 4);

    cap.clear();
    b.key_tap(0U, 95U, 30.0);
    b.key_tap(24U, 95U, 30.0);
    const auto d_sam = filter_note_ons(cap.sam, 9U);
    const auto d_usb = filter_note_ons(cap.usb, 9U);
    CHECK(d_sam.size() == 2U && d_sam[0].note == 36U && d_sam[1].note == 60U);
    CHECK(d_usb.size() == 2U && d_usb[0].note == 36U && d_usb[1].note == 60U);
    CHECK(filter_note_ons(cap.sam, 0U).empty());

    // OCT + in DRUMS mode shifts across GM/GS drum map (36 -> 48)
    b.button_tap(MpkButton::OCT_PLUS);
    cap.clear();
    b.key_tap(0U, 95U, 30.0);
    CHECK(filter_note_ons(cap.sam, 9U).size() == 1U && filter_note_ons(cap.sam, 9U)[0].note == 48U);

    // 3) PAD 1 in DRUMS mode -> Chord Pad emitting C3 Major triad {48, 52, 55} on Ch 1 (SAM + USB)
    cap.clear();
    b.pad_strike(0U, 0.75f, 35.0, 30.0);
    {
        std::set<uint8_t> sam_on, usb_on, sam_off, usb_off;
        for (const auto& e : filter_note_ons(cap.sam, 0U)) sam_on.insert(e.note);
        for (const auto& e : filter_note_ons(cap.usb, 0U)) usb_on.insert(e.note);
        for (const auto& e : filter_note_offs(cap.sam, 0U)) sam_off.insert(e.note);
        for (const auto& e : filter_note_offs(cap.usb, 0U)) usb_off.insert(e.note);
        const std::set<uint8_t> exp = {48U, 52U, 55U};
        CHECK(sam_on == exp && usb_on == exp && sam_off == exp && usb_off == exp);
        CHECK(filter_note_ons(cap.sam, 9U).empty());
    }

    // 4) Modifier secondary key functions unaffected in DRUMS mode
    cap.clear();
    b.button_press(MpkButton::INTERNAL_SOUNDS, 15.0);
    b.key_tap(2U, 90U, 25.0);  // [D3 :: 1/8]
    b.button_release(MpkButton::INTERNAL_SOUNDS, 15.0);
    CHECK(!b.amp_muted());
    CHECK(filter_note_ons(cap.sam, 9U).empty());
    CHECK(filter_note_ons(cap.sam, 0U).empty());

    // 5) Enable Drums NR in DRUMS mode -> repeats held drum keys on Ch 10, Chord Pads UNAFFECTED!
    b.button_press(MpkButton::ARP, 15.0);
    b.key_tap(4U, 80U, 25.0);  // 1/16 NR div
    b.button_release(MpkButton::ARP, 15.0);
    b.button_tap(MpkButton::ARP);  // Drums NR ON
    CHECK(b.led_level(LED_ARP) == 32);

    cap.clear();
    b.set_pad_pressure(0U, 0.75f);
    b.step_ms(380.0);
    b.set_pad_adc(0U, 0U);
    b.step_ms(30.0);
    CHECK(filter_note_ons(cap.sam, 0U).size() == 3U);  // Exactly ONE clean triad, zero repeats!
    CHECK(filter_note_ons(cap.sam, 9U).empty());

    // Disable Drums NR so mid-hold flush check is crisp
    b.button_tap(MpkButton::ARP);

    // 6) Mid-hold KEYS switch flushes BOTH held drum key (Ch 10) AND held Chord Pad triad (Ch 1),
    //    AND automatically restores saved KEYS octave (+2 -> note 72)!
    b.key_press(0U, 95U);         // Held drum note 48 on Ch 10 (DRUMS oct is +1)
    b.set_pad_pressure(0U, 0.75f);
    b.step_ms(30.0);              // Held Chord Pad {48, 52, 55} on Ch 1

    cap.clear();
    b.button_tap(MpkButton::KEYS, 18.0, 20.0);
    {
        std::set<uint8_t> ch0_offs, ch9_offs;
        for (const auto& e : filter_note_offs(cap.sam, 0U)) ch0_offs.insert(e.note);
        for (const auto& e : filter_note_offs(cap.sam, 9U)) ch9_offs.insert(e.note);
        CHECK((ch0_offs == std::set<uint8_t>{48U, 52U, 55U}));
        CHECK(ch9_offs.count(48U) == 1U);
    }
    b.key_release(0U);
    b.set_pad_adc(0U, 0U);
    b.step_ms(30.0);

    // Saved KEYS octave (+2) automatically restored! (2 blinks x 500 ms -> steady 32 after ~800 ms)
    b.step_ms(800.0);
    CHECK(b.led_level(LED_OCT_PLUS) == 32);
    cap.clear();
    b.key_tap(0U, 95U, 30.0);
    CHECK(filter_note_ons(cap.sam, 0U).size() == 1U && filter_note_ons(cap.sam, 0U)[0].note == 72U);

    cap.assert_protocol_invariants(b);
    tu::assert_app_runtime_flash_safety(b, fw);
}

// ============================================================================
// CUJ-26: Chord Pads Major / Smooth Voice-Led Banks & PADS A/B + Key Root Audition
// ============================================================================
void test_cuj26_chord_pads_banks_and_root_audition(const MpkFirmwareImage& fw) {
    static constexpr std::array<std::array<uint8_t, 3>, 8> kMajOff = {{
        {0U, 4U, 7U}, {2U, 5U, 9U}, {4U, 7U, 11U}, {5U, 9U, 12U},
        {7U, 11U, 14U}, {9U, 12U, 16U}, {11U, 14U, 17U}, {12U, 16U, 19U},
    }};
    static constexpr std::array<std::array<uint8_t, 3>, 8> kSmoothOff = {{
        {0U, 4U, 7U}, {2U, 5U, 9U}, {4U, 7U, 11U}, {0U, 5U, 9U},
        {2U, 7U, 11U}, {0U, 4U, 9U}, {2U, 5U, 11U}, {12U, 16U, 19U},
    }};

    MpkPlayBoard b(fw, true);
    TimedCapture cap;
    cap.attach(b);
    b.boot();
    b.button_tap(MpkButton::INTERNAL_SOUNDS);

    // Flip KEYS drum pad bank to Bank B first to prove Chord Pads bank is completely independent!
    b.button_tap(MpkButton::PAD_BANK);
    CHECK(b.led_level(LED_PAD_BANK_A) == 0 && b.led_level(LED_PAD_BANK_B) == 32);

    // Enter DRUMS mode -> Chord Pads default to Bank A (Major), LED 0 == 32!
    b.button_tap(MpkButton::DRUMS);
    CHECK(b.led_level(LED_PAD_BANK_A) == 32 && b.led_level(LED_PAD_BANK_B) == 0);

    auto check_pad_triad = [&](uint8_t pad, uint8_t base, const std::array<uint8_t, 3>& offs) {
        cap.clear();
        b.pad_strike(pad, 0.75f, 30.0, 25.0);
        const std::set<uint8_t> exp = {
            static_cast<uint8_t>(base + offs[0]),
            static_cast<uint8_t>(base + offs[1]),
            static_cast<uint8_t>(base + offs[2]),
        };
        std::set<uint8_t> sam_on, usb_on, sam_off;
        for (const auto& e : filter_note_ons(cap.sam, 0U)) sam_on.insert(e.note);
        for (const auto& e : filter_note_ons(cap.usb, 0U)) usb_on.insert(e.note);
        for (const auto& e : filter_note_offs(cap.sam, 0U)) sam_off.insert(e.note);
        CHECK(sam_on == exp && usb_on == exp && sam_off == exp);
        CHECK(filter_note_ons(cap.sam, 9U).empty());
    };

    // Verify all 8 pads in Bank A (Major) at default C3 (48)
    for (uint8_t p = 0U; p < 8U; ++p) {
        check_pad_triad(p, 48U, kMajOff[p]);
    }

    // Clean PADS A/B press-release -> toggles to Bank B (Smooth Voice-Led Major), LED 1 == 32
    b.button_tap(MpkButton::PAD_BANK);
    CHECK(b.led_level(LED_PAD_BANK_A) == 0 && b.led_level(LED_PAD_BANK_B) == 32);

    // Verify all 8 pads in Bank B (Smooth Voice-Led Major) at C3 (48)
    for (uint8_t p = 0U; p < 8U; ++p) {
        check_pad_triad(p, 48U, kSmoothOff[p]);
    }

    // Confirm KEYS drum bank remained independent (still Bank B; flip KEYS to A, return to DRUMS -> still B!)
    b.button_tap(MpkButton::KEYS);
    CHECK(b.led_level(LED_PAD_BANK_B) == 32);
    b.button_tap(MpkButton::PAD_BANK);
    CHECK(b.led_level(LED_PAD_BANK_A) == 32);
    b.button_tap(MpkButton::DRUMS);
    CHECK(b.led_level(LED_PAD_BANK_B) == 32);

    // Hold PADS A/B + press piano keys sequentially -> auditions Major I rooted at each key,
    // ZERO Ch 10 drums, NO bank flip on release, stores last pressed key (key 9 = A3 = 57) in SRAM!
    cap.clear();
    b.button_press(MpkButton::PAD_BANK, 15.0);
    // Key 2 = D3 (50) -> D Major {50, 54, 57}
    b.key_tap(2U, 95U, 30.0);
    {
        std::set<uint8_t> on_set, off_set;
        for (const auto& e : filter_note_ons(cap.sam, 0U)) on_set.insert(e.note);
        for (const auto& e : filter_note_offs(cap.sam, 0U)) off_set.insert(e.note);
        CHECK((on_set == std::set<uint8_t>{50U, 54U, 57U}));
        CHECK((off_set == std::set<uint8_t>{50U, 54U, 57U}));
        CHECK(filter_note_ons(cap.sam, 9U).empty());
    }

    // Press Key 9 = A3 (57) and release PADS A/B while Key 9 is STILL HELD -> clean audition Note Off flush!
    cap.clear();
    b.key_press(9U, 95U);
    {
        std::set<uint8_t> on_set;
        for (const auto& e : filter_note_ons(cap.sam, 0U)) on_set.insert(e.note);
        CHECK((on_set == std::set<uint8_t>{57U, 61U, 64U}));
        CHECK(filter_note_ons(cap.sam, 9U).empty());
    }
    b.button_release(MpkButton::PAD_BANK, 15.0);
    {
        std::set<uint8_t> off_set;
        for (const auto& e : filter_note_offs(cap.sam, 0U)) off_set.insert(e.note);
        CHECK((off_set == std::set<uint8_t>{57U, 61U, 64U}));
    }
    b.key_release(9U);

    // Bank B must NOT have flipped on PADS A/B release!
    CHECK(b.led_level(LED_PAD_BANK_A) == 0 && b.led_level(LED_PAD_BANK_B) == 32);

    // PAD 1 and PAD 4 now use stored chord_base_note = 57 (A3 Smooth Voice-Led)!
    check_pad_triad(0U, 57U, kSmoothOff[0]);
    check_pad_triad(3U, 57U, kSmoothOff[3]);

    // Flip to Bank A (Major) and verify PADS A/B + Key 5 (F3 = 53) auditions Major I {53, 57, 60}
    b.button_tap(MpkButton::PAD_BANK);
    CHECK(b.led_level(LED_PAD_BANK_A) == 32);
    cap.clear();
    b.button_press(MpkButton::PAD_BANK, 15.0);
    b.key_tap(5U, 95U, 30.0);
    b.button_release(MpkButton::PAD_BANK, 15.0);
    {
        std::set<uint8_t> on_set;
        for (const auto& e : filter_note_ons(cap.sam, 0U)) on_set.insert(e.note);
        CHECK((on_set == std::set<uint8_t>{53U, 57U, 60U}));
        CHECK(b.led_level(LED_PAD_BANK_A) == 32);  // Bank A did not flip
    }
    check_pad_triad(0U, 53U, kMajOff[0]);

    cap.assert_protocol_invariants(b);
    tu::assert_app_runtime_flash_safety(b, fw);

    // Cold reboot resets chord_base_note to C3 (48) & chord_bank to Bank A Major!
    MpkPlayBoard b2(fw, true);
    TimedCapture cap2;
    cap2.attach(b2);
    b2.boot();
    b2.button_tap(MpkButton::INTERNAL_SOUNDS);
    b2.button_tap(MpkButton::DRUMS);
    CHECK(b2.led_level(LED_PAD_BANK_A) == 32);
    cap2.clear();
    b2.pad_strike(0U, 0.75f, 30.0, 25.0);
    std::set<uint8_t> reboot_on;
    for (const auto& e : filter_note_ons(cap2.sam, 0U)) reboot_on.insert(e.note);
    CHECK((reboot_on == std::set<uint8_t>{48U, 52U, 55U}));
    cap2.assert_protocol_invariants(b2);
    tu::assert_app_runtime_flash_safety(b2, fw);
}

// ============================================================================
// Helpers for B1 / B2 / B3 Bug Reproductions (CUJ-27..CUJ-29)
// ============================================================================
int popcount_bytes(const uint8_t* data, size_t len) noexcept {
    int cnt = 0;
    for (size_t i = 0U; i < len; ++i) {
        uint8_t v = data[i];
        while (v != 0U) {
            v &= static_cast<uint8_t>(v - 1U);
            ++cnt;
        }
    }
    return cnt;
}

uint32_t find_oled_clear_vram_addr(const MpkFirmwareImage& fw) {
    // Stock oled_clear_vram Thumb-2 body (only the 4-byte PC-relative literal load at +6..+9 can vary)
    static constexpr uint8_t kHead[6] = {0x00U, 0x20U, 0x06U, 0xE0U, 0x00U, 0x21U};
    static constexpr uint8_t kTail[20] = {
        0x03U, 0x00U, 0x9BU, 0xB2U, 0xD1U, 0x54U, 0x40U, 0x1CU, 0x01U, 0x00U,
        0x89U, 0xB2U, 0xB1U, 0xF5U, 0x00U, 0x7FU, 0xF3U, 0xDBU, 0x70U, 0x47U,
    };
    const auto& fl = fw.flash_bytes;
    for (size_t off = 0x0A000U; off + 30U <= 0x1C800U; off += 2U) {
        if (std::memcmp(fl.data() + off, kHead, sizeof(kHead)) == 0 &&
            fl[off + 6U] == 0xDFU && fl[off + 7U] == 0xF8U &&
            std::memcmp(fl.data() + off + 10U, kTail, sizeof(kTail)) == 0) {
            return MPK_FLASH_BASE + static_cast<uint32_t>(off);
        }
    }
    return 0U;
}

// Wait for COUNT_IN downbeat and RECORDING downbeat purely via Ch 16 metronome clicks
// (independent of OLED progress bar layout so tests remain valid before & after B3 fix).
struct ClickRecTicks {
    uint64_t count_in_tick = 0ULL;
    uint64_t rec_start_tick = 0ULL;
};

ClickRecTicks wait_count_in_and_rec_via_clicks(
    MpkPlayBoard& b,
    TimedCapture& cap,
    uint64_t after_tick,
    double max_wait_ms = 6500.0) {
    ClickRecTicks out{};
    double elapsed = 0.0;
    while (elapsed < max_wait_ms && out.count_in_tick == 0ULL) {
        for (const auto& ev : filter_note_ons(cap.sam, 15U)) {
            if (ev.note == 76U && ev.vel == 120U && ev.tick >= after_tick) {
                out.count_in_tick = ev.tick;
                break;
            }
        }
        if (out.count_in_tick == 0ULL) {
            b.step_ms(5.0);
            elapsed += 5.0;
        }
    }
    CHECK(out.count_in_tick != 0ULL);

    elapsed = 0.0;
    while (elapsed < max_wait_ms && out.rec_start_tick == 0ULL) {
        b.step_ms(5.0);
        elapsed += 5.0;
        for (const auto& ev : filter_note_ons(cap.sam, 15U)) {
            if (ev.note == 76U && ev.vel == 120U && ev.tick > out.count_in_tick + 2500ULL) {
                out.rec_start_tick = ev.tick;
                break;
            }
        }
    }
    CHECK(out.rec_start_tick != 0ULL);
    return out;
}

// ============================================================================
// CUJ-27: Reproduces B1 — Idle Voice/Kit/Preset Name Scrolls Left Off Screen
// ============================================================================
void test_cuj27_b1_idle_text_no_horizontal_scroll(const MpkFirmwareImage& fw) {
    std::vector<std::string> failures;

    // Part 1: INTERNAL SOUNDS ON -> Voice idle screen (stock_fn_08010c04, Page 2: "(Grand) Piano 1")
    {
        MpkPlayBoard b(fw, true);
        TimedCapture cap;
        cap.attach(b);
        b.boot();
        b.button_tap(MpkButton::INTERNAL_SOUNDS);
        b.step_ms(100.0);

        const auto fb_init = b.oled_ram_framebuffer();
        const int init_p2_lit = popcount_bytes(fb_init.data() + 256U, 128U);
        const uint8_t init_scroll = b.read_sram_u8(0x2000'3FBEU);
        CHECK(init_p2_lit > 20);
        CHECK(init_scroll == 0U);

        // Advance 2,500 ms idle (past 500 ms initial delay + multiple 100 ms scroll ticks)
        b.step_ms(2500.0);

        const auto fb_after = b.oled_ram_framebuffer();
        const uint8_t after_scroll = b.read_sram_u8(0x2000'3FBEU);
        int p2_diff_bytes = 0;
        for (size_t i = 0U; i < 128U; ++i) {
            if (fb_init[256U + i] != fb_after[256U + i]) ++p2_diff_bytes;
        }
        if (after_scroll != 0U || p2_diff_bytes != 0) {
            std::ostringstream oss;
            oss << "B1-IntSounds-ON: idle voice name scrolled after 2500 ms "
                << "(scroll_x@0x20003FBE=" << static_cast<int>(after_scroll)
                << " [expected 0], Page2 diff_bytes=" << p2_diff_bytes << "/128 [expected 0])";
            failures.push_back(oss.str());
        }
        cap.assert_protocol_invariants(b);
        tu::assert_app_runtime_flash_safety(b, fw);
    }

    // Part 2: INTERNAL SOUNDS OFF -> Preset idle screen (stock_fn_0800fbe0, Page 0, MODE 1 -> MODE 2 over 3.5 s)
    // Load built-in Favorite 2 ("FAV: AbletonLive", 16 chars >= 15-char scroll threshold) via FAVORITES + PAD 2
    {
        MpkPlayBoard b(fw, true);
        TimedCapture cap;
        cap.attach(b);
        b.boot();
        b.button_press(MpkButton::FAVORITES);
        b.pad_strike(1U, 0.8f);
        b.button_release(MpkButton::FAVORITES);
        // Wait for Favorites confirmation banner to clear back to stock_fn_0800fbe0 idle screen
        b.step_ms(1200.0);

        const auto fb_init = b.oled_ram_framebuffer();
        const int init_p0_lit = popcount_bytes(fb_init.data(), 128U);
        const uint8_t init_scroll = b.read_sram_u8(0x2000'3FBEU);
        CHECK(init_p0_lit > 20);
        CHECK(init_scroll == 0U);

        uint8_t max_scroll = 0U;
        int max_p0_diff = 0;
        for (int step = 0; step < 35; ++step) {
            b.step_ms(100.0);
            const uint8_t sx = b.read_sram_u8(0x2000'3FBEU);
            if (sx > max_scroll) max_scroll = sx;
            const auto fb_cur = b.oled_ram_framebuffer();
            int diff = 0;
            for (size_t i = 0U; i < 128U; ++i) {
                if (fb_init[i] != fb_cur[i]) ++diff;
            }
            if (diff > max_p0_diff) max_p0_diff = diff;
        }
        const uint8_t final_scroll = b.read_sram_u8(0x2000'3FBEU);
        const auto fb_final = b.oled_ram_framebuffer();
        int final_p0_diff = 0;
        for (size_t i = 0U; i < 128U; ++i) {
            if (fb_init[i] != fb_final[i]) ++final_p0_diff;
        }
        if (max_scroll != 0U || max_p0_diff != 0) {
            std::ostringstream oss;
            oss << "B1-IntSounds-OFF: preset idle screen scrolled over 3500 ms "
                << "(max_scroll_x=" << static_cast<int>(max_scroll)
                << ", final_scroll_x=" << static_cast<int>(final_scroll)
                << " [expected 0], max_Page0_diff=" << max_p0_diff
                << ", final_Page0_diff=" << final_p0_diff << "/128 [expected 0])";
            failures.push_back(oss.str());
        }
        cap.assert_protocol_invariants(b);
        tu::assert_app_runtime_flash_safety(b, fw);
    }

    if (!failures.empty()) {
        std::ostringstream oss;
        oss << "CUJ-27 (B1) FAILED (" << failures.size() << " issue(s)):";
        for (const auto& f : failures) oss << "\n  - " << f;
        throw tu::AssertFailure(oss.str());
    }
}

// ============================================================================
// CUJ-28: Reproduces B2 — Pad & Key SOFT Curve Recording vs Playback Mismatch
// ============================================================================
void test_cuj28_b2_soft_curve_rec_vs_playback_parity(const MpkFirmwareImage& fw) {
    std::vector<std::string> failures;

    MpkPlayBoard b(fw, true);
    TimedCapture cap;
    cap.attach(b);
    b.boot();

    // Capture boot/init CC 7 on Live Ch 1 (0) and Live Ch 10 (9)
    const auto init_ch1_cc7 = filter_ccs(cap.sam, 0U, 7U);
    const auto init_ch10_cc7 = filter_ccs(cap.sam, 9U, 7U);
    const uint8_t live_ch1_vol = init_ch1_cc7.empty() ? 0U : init_ch1_cc7.back().val;
    const uint8_t live_ch10_vol = init_ch10_cc7.empty() ? 0U : init_ch10_cc7.back().val;
    CHECK(live_ch1_vol == 100U);
    CHECK(live_ch10_vol == 100U);

    b.button_tap(MpkButton::INTERNAL_SOUNDS);
    set_bpm_via_tap_encoder(b, 240U);  // 1 bar = 1000 ms

    // Baseline: strike PAD 1 at medium-soft pressure 0.35 under NORM pad curve
    cap.clear();
    b.pad_strike(0U, 0.35f, 35.0, 30.0);
    const auto norm_pad_ons = filter_note_ons(cap.sam, 9U);
    CHECK(norm_pad_ons.size() == 1U);
    const uint8_t norm_pad_vel = norm_pad_ons[0].vel;

    // Select SOFT curve for Keys (FULL LEVEL + PAD 2) and SOFT curve for Pads (FULL LEVEL + PAD 6)
    b.button_press(MpkButton::FULL_LEVEL);
    b.pad_strike(1U, 0.65f, 30.0, 35.0);  // PAD 2 -> Key SOFT
    b.pad_strike(5U, 0.65f, 30.0, 35.0);  // PAD 6 -> Pad SOFT
    b.button_release(MpkButton::FULL_LEVEL);
    b.step_ms(30.0);

    // Read live melodic FX SRAM (RAM_KNOB_SAM_FX_U16 @ 0x20003C4A, stride 2 u16 = 4 bytes)
    std::array<uint8_t, 6> keys_fx_sram{};
    for (uint8_t f = 0U; f < 6U; ++f) {
        keys_fx_sram[f] = static_cast<uint8_t>(tu::read_sram_u16(b, 0x2000'3C4AU + f * 4U) & 0x7FU);
    }

    // ---- Sub-case A: Pads KEYS-mode Drum Loop (PAD 1 via FULL LEVEL + NOTE REPEAT) ----
    {
        cap.clear();
        const uint64_t t_arm = b.tick_count();
        b.button_press(MpkButton::FULL_LEVEL, 15.0);
        b.button_tap(MpkButton::NOTE_REPEAT, 18.0, 15.0);
        b.button_release(MpkButton::FULL_LEVEL, 15.0);
        const auto rc = wait_count_in_and_rec_via_clicks(b, cap, t_arm);

        b.step_ms(120.0);
        cap.clear();
        b.pad_strike(0U, 0.35f, 35.0, 30.0);
        const auto live_ons = filter_note_ons(cap.sam, 9U);
        CHECK(live_ons.size() == 1U);
        const uint8_t live_sam_vel = live_ons[0].vel;

        // Finish 1-bar recording -> commits Loop 1 on Ch 2 (ch = 1U)
        const double el = ticks_to_ms(b.tick_count() - rc.rec_start_tick);
        if (el < 720.0) b.step_ms(720.0 - el);
        cap.clear();
        b.button_tap(MpkButton::NOTE_REPEAT, 18.0, 15.0);

        // Capture loop setup CCs + 1 full playback cycle on Ch 2 (ch = 1U)
        b.step_ms(1200.0);
        const auto pb_ons = filter_note_ons(cap.sam, 1U);
        const auto ch2_cc7 = filter_ccs(cap.sam, 1U, 7U);
        CHECK(!pb_ons.empty());
        CHECK(!ch2_cc7.empty());
        const uint8_t pb_sam_vel = pb_ons[0].vel;
        const uint8_t ch2_vol = ch2_cc7.back().val;

        static constexpr std::array<uint8_t, 6> kFxCCs = {74U, 71U, 91U, 93U, 73U, 72U};
        static constexpr std::array<uint8_t, 6> kGsDrumNeutral = {64U, 64U, 40U, 0U, 64U, 64U};
        std::array<int, 6> ch2_fx{};
        ch2_fx.fill(-1);
        for (size_t f = 0U; f < 6U; ++f) {
            const auto evs = filter_ccs(cap.sam, 1U, kFxCCs[f]);
            if (!evs.empty()) ch2_fx[f] = evs.back().val;
        }

        if (!(live_sam_vel > norm_pad_vel + 10U)) {
            std::ostringstream oss;
            oss << "B2-SubA-SoftCurve: live_sam_vel=" << static_cast<int>(live_sam_vel)
                << " not significantly > norm_pad_vel=" << static_cast<int>(norm_pad_vel);
            failures.push_back(oss.str());
        }
        if (pb_sam_vel != live_sam_vel) {
            std::ostringstream oss;
            oss << "B2-SubA-VelParity: Ch2 playback_sam_vel=" << static_cast<int>(pb_sam_vel)
                << " != live_sam_vel=" << static_cast<int>(live_sam_vel);
            failures.push_back(oss.str());
        }
        if (ch2_vol != live_ch10_vol) {
            std::ostringstream oss;
            oss << "B2-SubA-CC7: Ch2 drum loop CC7=" << static_cast<int>(ch2_vol)
                << " != live Ch10 CC7=" << static_cast<int>(live_ch10_vol);
            failures.push_back(oss.str());
        }
        // Drum loop Ch 2 must NOT inherit Keys melodic voice FX (e.g. Res=0, Atk=0, Rel=56)
        bool bad_drum_fx = false;
        for (size_t f = 0U; f < 6U; ++f) {
            if (ch2_fx[f] >= 0 && ch2_fx[f] != static_cast<int>(kGsDrumNeutral[f])) {
                bad_drum_fx = true;
            }
        }
        if (bad_drum_fx) {
            std::ostringstream oss;
            oss << "B2-SubA-DrumFX: Ch2 drum loop received Keys melodic FX CCs {74,71,91,93,73,72}="
                << "{" << ch2_fx[0] << "," << ch2_fx[1] << "," << ch2_fx[2] << ","
                << ch2_fx[3] << "," << ch2_fx[4] << "," << ch2_fx[5] << "}"
                << " (keys_sram={" << static_cast<int>(keys_fx_sram[0]) << ","
                << static_cast<int>(keys_fx_sram[1]) << "," << static_cast<int>(keys_fx_sram[2]) << ","
                << static_cast<int>(keys_fx_sram[3]) << "," << static_cast<int>(keys_fx_sram[4]) << ","
                << static_cast<int>(keys_fx_sram[5]) << "}; expected neutral GS rhythm {64,64,40,0,64,64} or omitted)";
            failures.push_back(oss.str());
        }
    }

    // ---- Sub-case B: Keys KEYS-mode Melodic Loop with EP 1 (Voice 4, vel floor = 64) ----
    {
        // Select Voice 4 (EP 1, ro_sam_voice_vel_floor_lut[4] = 64) via encoder
        b.button_tap(MpkButton::KEYS);
        b.encoder_turn(4);
        b.step_ms(20.0);
        CHECK(b.live_voice() == 4U);

        cap.clear();
        const uint64_t t_arm = b.tick_count();
        b.button_press(MpkButton::NOTE_REPEAT, 15.0);
        b.pad_strike(1U, 0.75f, 30.0, 25.0);  // Arm PAD 2 -> Ch 3 (ch = 2U)
        b.button_release(MpkButton::NOTE_REPEAT, 15.0);
        const auto rc = wait_count_in_and_rec_via_clicks(b, cap, t_arm);

        b.step_ms(120.0);
        cap.clear();
        // Play a soft key hit (raw vel ~ 20..40 under SOFT curve -> moderate USB vel, floored on SAM Ch 1!)
        b.key_tap(12U, 20U, 40.0);
        const auto live_sam = filter_note_ons(cap.sam, 0U);
        const auto live_usb = filter_note_ons(cap.usb, 0U);
        CHECK(live_sam.size() == 1U && live_usb.size() == 1U);
        const uint8_t live_sam_vel = live_sam[0].vel;
        const uint8_t live_usb_vel = live_usb[0].vel;

        const double el = ticks_to_ms(b.tick_count() - rc.rec_start_tick);
        if (el < 720.0) b.step_ms(720.0 - el);
        cap.clear();
        b.button_tap(MpkButton::NOTE_REPEAT, 18.0, 15.0);

        b.step_ms(1200.0);
        const auto pb_sam = filter_note_ons(cap.sam, 2U);
        const auto ch3_cc7 = filter_ccs(cap.sam, 2U, 7U);
        CHECK(!pb_sam.empty());
        CHECK(!ch3_cc7.empty());
        const uint8_t pb_sam_vel = pb_sam[0].vel;
        const uint8_t ch3_vol = ch3_cc7.back().val;

        if (pb_sam_vel != live_sam_vel) {
            std::ostringstream oss;
            oss << "B2-SubB-KeysVelFloor: Voice4(EP1) Ch3 playback_sam_vel=" << static_cast<int>(pb_sam_vel)
                << " != live Ch1 live_sam_vel=" << static_cast<int>(live_sam_vel)
                << " (live_usb_vel=" << static_cast<int>(live_usb_vel) << ")";
            failures.push_back(oss.str());
        }
        if (ch3_vol != live_ch1_vol) {
            std::ostringstream oss;
            oss << "B2-SubB-CC7: Ch3 melodic loop CC7=" << static_cast<int>(ch3_vol)
                << " != live Ch1 CC7=" << static_cast<int>(live_ch1_vol);
            failures.push_back(oss.str());
        }
    }

    // ---- Sub-case C: Chord Pads DRUMS-mode Melodic Loop with SOFT Pad Curve ----
    {
        b.button_tap(MpkButton::DRUMS);
        b.step_ms(20.0);
        CHECK(b.live_mode() == 1U);

        cap.clear();
        const uint64_t t_arm = b.tick_count();
        b.button_press(MpkButton::NOTE_REPEAT, 15.0);
        b.pad_strike(2U, 0.75f, 30.0, 25.0);  // Arm PAD 3 -> Ch 4 (ch = 3U)
        b.button_release(MpkButton::NOTE_REPEAT, 15.0);
        const auto rc = wait_count_in_and_rec_via_clicks(b, cap, t_arm);

        b.step_ms(120.0);
        cap.clear();
        b.pad_strike(0U, 0.35f, 35.0, 30.0);  // Chord Pad 1 triad on Live Ch 1
        const auto live_sam = filter_note_ons(cap.sam, 0U);
        const auto live_usb = filter_note_ons(cap.usb, 0U);
        CHECK(live_sam.size() == 3U && live_usb.size() == 3U);
        const uint8_t live_chord_sam_vel = live_sam[0].vel;
        const uint8_t live_chord_usb_vel = live_usb[0].vel;

        const double el = ticks_to_ms(b.tick_count() - rc.rec_start_tick);
        if (el < 720.0) b.step_ms(720.0 - el);
        cap.clear();
        b.button_tap(MpkButton::NOTE_REPEAT, 18.0, 15.0);

        b.step_ms(1200.0);
        const auto pb_sam = filter_note_ons(cap.sam, 3U);
        const auto ch4_cc7 = filter_ccs(cap.sam, 3U, 7U);
        CHECK(pb_sam.size() >= 3U);
        CHECK(!ch4_cc7.empty());
        const uint8_t pb_chord_sam_vel = pb_sam[0].vel;
        const uint8_t ch4_vol = ch4_cc7.back().val;

        if (pb_chord_sam_vel != live_chord_sam_vel) {
            std::ostringstream oss;
            oss << "B2-SubC-ChordVelParity: Ch4 playback_sam_vel=" << static_cast<int>(pb_chord_sam_vel)
                << " != live Ch1 chord live_sam_vel=" << static_cast<int>(live_chord_sam_vel)
                << " (live_usb_vel=" << static_cast<int>(live_chord_usb_vel) << ")";
            failures.push_back(oss.str());
        }
        if (ch4_vol != live_ch1_vol) {
            std::ostringstream oss;
            oss << "B2-SubC-CC7: Ch4 chord loop CC7=" << static_cast<int>(ch4_vol)
                << " != live Ch1 CC7=" << static_cast<int>(live_ch1_vol);
            failures.push_back(oss.str());
        }
    }

    cap.assert_protocol_invariants(b);
    tu::assert_app_runtime_flash_safety(b, fw);

    if (!failures.empty()) {
        std::ostringstream oss;
        oss << "CUJ-28 (B2) FAILED (" << failures.size() << " issue(s)):";
        for (const auto& f : failures) oss << "\n  - " << f;
        throw tu::AssertFailure(oss.str());
    }
}

// ============================================================================
// CUJ-29: Reproduces B3 — Looper Progress Display Blinking / Full-White Block
// ============================================================================
void test_cuj29_b3_looper_oled_no_blink_and_sleek_bar(const MpkFirmwareImage& fw) {
    std::vector<std::string> failures;

    const uint32_t oled_clear_addr = find_oled_clear_vram_addr(fw);
    CHECK(oled_clear_addr != 0U);

    MpkPlayBoard b(fw, true);
    TimedCapture cap;
    cap.attach(b);
    b.boot();
    b.button_tap(MpkButton::INTERNAL_SOUNDS);
    // Keep default 120 BPM (2000 ms/bar)

    // Record 1 short 1-bar loop on PAD 1 so both Overview and Selected Loop are testable
    {
        cap.clear();
        const uint64_t t_arm = b.tick_count();
        b.button_press(MpkButton::NOTE_REPEAT, 15.0);
        b.pad_strike(0U, 0.75f, 30.0, 25.0);
        b.button_release(MpkButton::NOTE_REPEAT, 15.0);
        const auto rc = wait_count_in_and_rec_via_clicks(b, cap, t_arm);
        b.step_ms(200.0);
        b.key_tap(12U, 100U, 40.0);
        const double el = ticks_to_ms(b.tick_count() - rc.rec_start_tick);
        if (el < 1400.0) b.step_ms(1400.0 - el);
        b.button_tap(MpkButton::NOTE_REPEAT, 18.0, 25.0);
    }

    uint32_t oled_clear_calls = 0U;
    bool track_clear_calls = false;
    b.core().add_code_hook(oled_clear_addr, [&](uint32_t) {
        if (track_clear_calls) {
            ++oled_clear_calls;
        }
    });

    // ---- Sub-case A: Looper Overview & Selected Loop (zero mid-frame clear / Page 0 flicker) ----
    {
        // 1) Overview (hold NOTE REPEAT)
        b.button_press(MpkButton::NOTE_REPEAT, 35.0);
        const auto ov_ram_init = b.oled_ram_framebuffer();
        const auto ov_dev_init = b.oled().vram();
        const int ov_p0_lit_init = popcount_bytes(ov_ram_init.data(), 128U);
        CHECK(ov_p0_lit_init > 20);
        CHECK(popcount_bytes(ov_dev_init.data(), 128U) > 20);

        oled_clear_calls = 0U;
        track_clear_calls = true;
        int ov_p0_ram_blank = 0;
        int ov_p0_dev_blank = 0;
        int ov_p0_ram_changed = 0;
        int ov_p0_dev_changed = 0;
        for (int ms = 0; ms < 2000; ++ms) {
            b.step_ms(1.0);
            const auto ram_fb = b.oled_ram_framebuffer();
            const auto& dev_fb = b.oled().vram();
            if (popcount_bytes(ram_fb.data(), 128U) == 0) ++ov_p0_ram_blank;
            if (popcount_bytes(dev_fb.data(), 128U) == 0) ++ov_p0_dev_blank;
            if (std::memcmp(ram_fb.data(), ov_ram_init.data(), 128U) != 0) ++ov_p0_ram_changed;
            if (std::memcmp(dev_fb.data(), ov_dev_init.data(), 128U) != 0) ++ov_p0_dev_changed;
        }
        track_clear_calls = false;
        if (oled_clear_calls > 0U || ov_p0_ram_blank > 0 || ov_p0_dev_blank > 0 ||
            ov_p0_ram_changed > 0 || ov_p0_dev_changed > 0) {
            std::ostringstream oss;
            oss << "B3-SubA-Overview: steady-state 1-bar flicker detected "
                << "(oled_clear_vram_calls=" << oled_clear_calls
                << " [expected 0], ram_p0_blank=" << ov_p0_ram_blank
                << ", dev_p0_blank=" << ov_p0_dev_blank
                << ", ram_p0_changed=" << ov_p0_ram_changed
                << ", dev_p0_changed=" << ov_p0_dev_changed << ")";
            failures.push_back(oss.str());
        }

        // 2) Selected Loop (while holding NOTE REPEAT, tap PAD 1)
        b.pad_strike(0U, 0.75f, 30.0, 35.0);
        const auto sel_ram_init = b.oled_ram_framebuffer();
        const auto sel_dev_init = b.oled().vram();
        CHECK(popcount_bytes(sel_ram_init.data(), 128U) > 20);
        CHECK(popcount_bytes(sel_dev_init.data(), 128U) > 20);

        oled_clear_calls = 0U;
        track_clear_calls = true;
        int sel_p0_ram_blank = 0;
        int sel_p0_dev_blank = 0;
        int sel_p0_ram_changed = 0;
        int sel_p0_dev_changed = 0;
        for (int ms = 0; ms < 2000; ++ms) {
            b.step_ms(1.0);
            const auto ram_fb = b.oled_ram_framebuffer();
            const auto& dev_fb = b.oled().vram();
            if (popcount_bytes(ram_fb.data(), 128U) == 0) ++sel_p0_ram_blank;
            if (popcount_bytes(dev_fb.data(), 128U) == 0) ++sel_p0_dev_blank;
            if (std::memcmp(ram_fb.data(), sel_ram_init.data(), 128U) != 0) ++sel_p0_ram_changed;
            if (std::memcmp(dev_fb.data(), sel_dev_init.data(), 128U) != 0) ++sel_p0_dev_changed;
        }
        track_clear_calls = false;
        if (oled_clear_calls > 0U || sel_p0_ram_blank > 0 || sel_p0_dev_blank > 0 ||
            sel_p0_ram_changed > 0 || sel_p0_dev_changed > 0) {
            std::ostringstream oss;
            oss << "B3-SubA-Selected: steady-state 1-bar flicker detected "
                << "(oled_clear_vram_calls=" << oled_clear_calls
                << " [expected 0], ram_p0_blank=" << sel_p0_ram_blank
                << ", dev_p0_blank=" << sel_p0_dev_blank
                << ", ram_p0_changed=" << sel_p0_ram_changed
                << ", dev_p0_changed=" << sel_p0_dev_changed << ")";
            failures.push_back(oss.str());
        }

        b.button_release(MpkButton::NOTE_REPEAT, 25.0);
    }

    // ---- Sub-case B: V31_OLED_FULLSCREEN_BAR (Count-in & Recording) ----
    {
        cap.clear();
        const uint64_t t_arm = b.tick_count();
        b.button_press(MpkButton::NOTE_REPEAT, 15.0);
        b.pad_strike(1U, 0.75f, 30.0, 25.0);  // Arm PAD 2
        b.button_release(MpkButton::NOTE_REPEAT, 15.0);

        // Wait for Count-in Beat 1 downbeat click
        uint64_t ci_tick = 0ULL;
        for (int i = 0; i < 600 && ci_tick == 0ULL; ++i) {
            for (const auto& ev : filter_note_ons(cap.sam, 15U)) {
                if (ev.note == 76U && ev.vel == 120U && ev.tick >= t_arm) {
                    ci_tick = ev.tick;
                    break;
                }
            }
            if (ci_tick == 0ULL) b.step_ms(5.0);
        }
        CHECK(ci_tick != 0ULL);

        auto measure_bar_phase = [&](const char* label, uint64_t bar_start_tick) {
            // Wait ~40 ms past downbeat so initial phase frame is drawn
            const double cur_ms = ticks_to_ms(b.tick_count() - bar_start_tick);
            if (cur_ms < 40.0) b.step_ms(40.0 - cur_ms);

            const auto p0_init = b.oled_ram_framebuffer();
            CHECK(popcount_bytes(p0_init.data(), 128U) > 20);

            oled_clear_calls = 0U;
            track_clear_calls = true;
            int max_lit = 0;
            int p0_blank = 0;
            int p0_changed = 0;
            while (ticks_to_ms(b.tick_count() - bar_start_tick) < 1920.0) {
                const auto ram_fb = b.oled_ram_framebuffer();
                const int lit = popcount_bytes(ram_fb.data(), ram_fb.size());
                if (lit > max_lit) max_lit = lit;
                if (popcount_bytes(ram_fb.data(), 128U) == 0) ++p0_blank;
                if (std::memcmp(ram_fb.data(), p0_init.data(), 128U) != 0) ++p0_changed;
                b.step_ms(10.0);
            }
            track_clear_calls = false;

            const double max_pct = (static_cast<double>(max_lit) * 100.0) / 4096.0;
            if (max_lit >= 1843) {  // >= 45% of 4096 pixels
                std::ostringstream oss;
                oss << "B3-SubB-" << label << "-WhiteSaturation: max_lit=" << max_lit
                    << "/4096 (" << std::fixed << std::setprecision(1) << max_pct
                    << "% >= 45.0% limit — full-screen white block!)";
                failures.push_back(oss.str());
            }
            if (p0_blank > 0 || p0_changed > 0) {
                std::ostringstream oss;
                oss << "B3-SubB-" << label << "-HeaderFlicker: p0_blank=" << p0_blank
                    << ", p0_changed=" << p0_changed;
                failures.push_back(oss.str());
            }
            if (oled_clear_calls > 0U) {
                std::ostringstream oss;
                oss << "B3-SubB-" << label << "-ClearCalls: oled_clear_vram called "
                    << oled_clear_calls << " time(s) during steady bar animation";
                failures.push_back(oss.str());
            }
        };

        measure_bar_phase("CountIn", ci_tick);

        // Wait for Recording Beat 1 downbeat click
        uint64_t rec_tick = 0ULL;
        for (int i = 0; i < 400 && rec_tick == 0ULL; ++i) {
            for (const auto& ev : filter_note_ons(cap.sam, 15U)) {
                if (ev.note == 76U && ev.vel == 120U && ev.tick > ci_tick + 2500ULL) {
                    rec_tick = ev.tick;
                    break;
                }
            }
            if (rec_tick == 0ULL) b.step_ms(5.0);
        }
        CHECK(rec_tick != 0ULL);

        measure_bar_phase("Recording", rec_tick);

        // Cancel recording cleanly
        b.button_tap(MpkButton::NOTE_REPEAT, 18.0, 25.0);
    }

    b.core().clear_code_hooks();
    cap.assert_protocol_invariants(b);
    tu::assert_app_runtime_flash_safety(b, fw);

    if (!failures.empty()) {
        std::ostringstream oss;
        oss << "CUJ-29 (B3) FAILED (" << failures.size() << " issue(s)):";
        for (const auto& f : failures) oss << "\n  - " << f;
        throw tu::AssertFailure(oss.str());
    }
}

// ============================================================================
// CUJ-30: 3-State INTERNAL SOUNDS (A/B/C), Long-Press & Tempo-Synced LED 5 Blink
// ============================================================================
void test_cuj30_int_sounds_3state_and_led5_sync(const MpkFirmwareImage& fw) {
    MpkPlayBoard b(fw, true);
    TimedCapture cap;
    cap.attach(b);
    b.boot();

    // 1) Boot state is State A (Internal Sounds OFF, Metronome OFF, LED 5 dim 4/32)
    CHECK(b.amp_muted());
    CHECK(b.led_level(LED_INTERNAL_SOUNDS) == 4);
    cap.clear();
    b.step_ms(600.0);
    CHECK(filter_note_ons(cap.sam, 15U).empty());
    CHECK(filter_note_ons(cap.usb, 15U).empty());

    // 2) Short press A -> C (Internal Sounds ON, Metronome OFF, LED 5 solid 32/32)
    b.button_tap(MpkButton::INTERNAL_SOUNDS, 40.0, 20.0);
    CHECK(!b.amp_muted());
    for (int i = 0; i < 15; ++i) {
        CHECK(b.led_level(LED_INTERNAL_SOUNDS) == 32);
        b.step_ms(40.0);
    }
    cap.clear();
    b.step_ms(600.0);
    CHECK(filter_note_ons(cap.sam, 15U).empty());

    // 3) Short press C -> A (Internal Sounds OFF, Metronome OFF, LED 5 dim 4/32)
    b.button_tap(MpkButton::INTERNAL_SOUNDS, 40.0, 20.0);
    CHECK(b.amp_muted());
    CHECK(b.led_level(LED_INTERNAL_SOUNDS) == 4);

    // 4) Long press (>= 650 ms) from State A -> immediately enters State B while held; release stays B!
    cap.clear();
    b.button_press(MpkButton::INTERNAL_SOUNDS, 720.0);
    CHECK(!b.amp_muted());
    CHECK(has_exact_msg(cap.sam, {0xCFU, 115U}));
    CHECK(has_exact_msg(cap.usb, {0xCFU, 115U}));
    b.button_release(MpkButton::INTERNAL_SOUNDS, 25.0);
    CHECK(!b.amp_muted());  // Must NOT short-press on release!

    // 5) Enable ARP ON/OFF (KEYS focus) -> verify LED 5 (State B) & LED 11 (TAP TEMPO) blink in 100% phase lock
    //    with ~100 ms beat pulse on every quarter-note beat (500 ms at 120 BPM)!
    b.button_tap(MpkButton::ARP, 20.0, 20.0);
    CHECK(b.read_sram_u8(0x2000'3DD8U) == 1U);  // ARP active
    cap.clear();
    int led5_hi_ms = 0;
    int led5_lo_ms = 0;
    int phase_mismatches = 0;
    for (int ms = 0; ms < 1100; ms += 5) {
        b.step_ms(5.0);
        const int l5 = b.led_level(LED_INTERNAL_SOUNDS);
        const int l11 = b.led_level(LED_TAP_TEMPO);
        if (l5 == 32) led5_hi_ms += 5;
        else if (l5 == 4) led5_lo_ms += 5;
        if (l5 != l11) ++phase_mismatches;
    }
    CHECK(led5_hi_ms >= 140 && led5_hi_ms <= 320);  // ~2 beats * 100 ms = ~200 ms ON over 1100 ms
    CHECK(led5_lo_ms >= 700);
    CHECK(phase_mismatches == 0);  // Exact 100% phase lock between LED 5 & LED 11!
    CHECK(filter_note_ons(cap.sam, 15U).size() >= 2U);
    b.button_tap(MpkButton::ARP, 20.0, 20.0);  // Turn ARP back OFF

    // 6) Long press while already in State B -> stays State B on release!
    b.button_press(MpkButton::INTERNAL_SOUNDS, 720.0);
    b.button_release(MpkButton::INTERNAL_SOUNDS, 25.0);
    CHECK(!b.amp_muted());
    cap.clear();
    b.step_ms(650.0);
    CHECK(!filter_note_ons(cap.sam, 15U).empty());

    // 7) Short press in State B -> State C (turns metro OFF while keeping Internal Sounds ON!)
    b.button_tap(MpkButton::INTERNAL_SOUNDS, 40.0, 20.0);
    CHECK(!b.amp_muted());
    for (int i = 0; i < 15; ++i) {
        CHECK(b.led_level(LED_INTERNAL_SOUNDS) == 32);
        b.step_ms(40.0);
    }
    cap.clear();
    b.step_ms(650.0);
    CHECK(filter_note_ons(cap.sam, 15U).empty());

    // 8) Long press from State C -> State B
    b.button_press(MpkButton::INTERNAL_SOUNDS, 720.0);
    b.button_release(MpkButton::INTERNAL_SOUNDS, 25.0);
    CHECK(!b.amp_muted());
    cap.clear();
    b.step_ms(650.0);
    CHECK(!filter_note_ons(cap.sam, 15U).empty());

    // 9) Encoder >0 -> 0 exits B -> C; then C -> A; then Encoder 0 -> >0 from State A enters State B!
    b.button_press(MpkButton::INTERNAL_SOUNDS, 15.0);
    b.encoder_turn(-28, 15.0);
    b.button_release(MpkButton::INTERNAL_SOUNDS, 20.0);
    CHECK(!b.amp_muted());
    CHECK(b.led_level(LED_INTERNAL_SOUNDS) == 32);  // State C
    cap.clear();
    b.step_ms(600.0);
    CHECK(filter_note_ons(cap.sam, 15U).empty());

    // Step C -> A, then turn Encoder UP from 0 -> enters State B (Internal Sounds ON + Metro ON)!
    b.button_tap(MpkButton::INTERNAL_SOUNDS, 40.0, 20.0);
    CHECK(b.amp_muted());  // State A
    cap.clear();
    b.button_press(MpkButton::INTERNAL_SOUNDS, 15.0);
    b.encoder_turn(12, 15.0);  // 0 -> 48
    b.button_release(MpkButton::INTERNAL_SOUNDS, 20.0);
    CHECK(!b.amp_muted());  // Now State B!
    cap.clear();
    b.step_ms(650.0);
    CHECK(!filter_note_ons(cap.sam, 15U).empty());

    // 10) FAVORITES press & release in State B repaints LED 5 blink (does NOT stick solid 32)
    //     and SAVE TO FAV (FAVORITES + INTERNAL SOUNDS held 750 ms) stays completely intact!
    b.button_press(MpkButton::FAVORITES, 25.0);
    const auto vram_fav = b.oled_ram_framebuffer();
    b.button_press(MpkButton::INTERNAL_SOUNDS, 750.0);  // > 650 ms under FAVORITES -> SAVE TO FAV, no long-press!
    CHECK(b.read_sram_u8(0x2000'3FB6U) == 1U);
    CHECK(b.oled_ram_framebuffer() != vram_fav);
    b.button_release(MpkButton::INTERNAL_SOUNDS, 20.0);
    b.button_release(MpkButton::FAVORITES, 20.0);
    // Confirm LED 5 immediately resumes State B beat-blink (32 <-> 4) after FAVORITES release!
    bool post_fav_hi = false, post_fav_lo = false;
    for (int i = 0; i < 30; ++i) {
        const int lvl = b.led_level(LED_INTERNAL_SOUNDS);
        if (lvl == 32) post_fav_hi = true;
        if (lvl == 4) post_fav_lo = true;
        b.step_ms(20.0);
    }
    CHECK(post_fav_hi && post_fav_lo);
    CHECK(!b.amp_muted());

    // 11) SAVE TO FAV release-order guard: FAV press -> INT press -> 700 ms -> FAV release -> INT release
    //     in State A (must stay State A / muted, NOT fire long-press -> State B or short-press -> State C!)
    b.button_tap(MpkButton::INTERNAL_SOUNDS, 40.0, 20.0);  // B -> C
    b.button_tap(MpkButton::INTERNAL_SOUNDS, 40.0, 20.0);  // C -> A
    CHECK(b.amp_muted());
    CHECK(b.led_level(LED_INTERNAL_SOUNDS) == 4);
    cap.clear();
    b.button_press(MpkButton::FAVORITES, 25.0);
    b.button_press(MpkButton::INTERNAL_SOUNDS, 700.0);
    b.button_release(MpkButton::FAVORITES, 40.0);          // Release FAV FIRST while INT still held > 650 ms!
    b.button_release(MpkButton::INTERNAL_SOUNDS, 25.0);    // Release INT SECOND
    CHECK(b.amp_muted());                                  // Must remain State A!
    CHECK(b.led_level(LED_INTERNAL_SOUNDS) == 4);
    b.step_ms(600.0);
    CHECK(filter_note_ons(cap.sam, 15U).empty());
    CHECK(filter_note_ons(cap.usb, 15U).empty());

    cap.assert_protocol_invariants(b);
    tu::assert_app_runtime_flash_safety(b, fw);
}

// ============================================================================
// CUJ-31: Hold INTERNAL SOUNDS Metronome OLED & Idle Visual Metronome Animation
// ============================================================================
void test_cuj31_metro_hold_oled_and_idle_anim(const MpkFirmwareImage& fw) {
    const uint32_t oled_clear_addr = find_oled_clear_vram_addr(fw);
    CHECK(oled_clear_addr != 0U);

    MpkPlayBoard b(fw, true);
    TimedCapture cap;
    cap.attach(b);
    b.boot();

    uint32_t oled_clear_calls = 0U;
    bool track_clear_calls = false;
    b.core().add_code_hook(oled_clear_addr, [&](uint32_t) {
        if (track_clear_calls) {
            ++oled_clear_calls;
        }
    });

    auto check_metro_page3 = [](const std::array<uint8_t, Ssd1306Display::FB_SIZE>& fb,
                                int num_bars,
                                bool expect_active) -> int {
        const int start_x = (num_bars == 6) ? 8 : 16;
        const int pitch_x = (num_bars == 6) ? 20 : 28;
        int active_seg = -1;
        for (int k = 0; k < num_bars; ++k) {
            const int x0 = start_x + k * pitch_x;
            const uint8_t v = fb[384U + static_cast<size_t>(x0)];
            for (int dx = 0; dx < 12; ++dx) {
                CHECK(fb[384U + static_cast<size_t>(x0 + dx)] == v);
            }
            if (!expect_active) {
                CHECK(v == 0x80U);
            } else if (k == 0 && v == 0xF0U) {
                CHECK(active_seg == -1);
                active_seg = 0;
            } else if (k > 0 && v == 0xE0U) {
                CHECK(active_seg == -1);
                active_seg = k;
            } else {
                CHECK(v == 0x80U);
            }
        }
        for (int x = 0; x < 128; ++x) {
            bool in_bar = false;
            if (x >= start_x) {
                const int rel = x - start_x;
                const int idx = rel / pitch_x;
                const int off = rel % pitch_x;
                if (idx < num_bars && off < 12) in_bar = true;
            }
            if (!in_bar) {
                CHECK(fb[384U + static_cast<size_t>(x)] == 0x00U);
            }
        }
        if (expect_active) {
            CHECK(active_seg >= 0);
        }
        return active_seg;
    };

    auto verify_live_anim_bar = [&](const std::array<uint8_t, Ssd1306Display::FB_SIZE>& ref_fb,
                                    int num_bars) {
        const uint8_t expected_mask = static_cast<uint8_t>((1U << num_bars) - 1U);
        oled_clear_calls = 0U;
        track_clear_calls = true;
        uint8_t seen_mask = 0U;
        for (int ms = 0; ms < 2100; ms += 10) {
            b.step_ms(10.0);
            const auto fb = b.oled_ram_framebuffer();
            // Pages 0 & 2 must remain 100% stationary during steady-state Page 3 animation!
            CHECK(std::memcmp(fb.data(), ref_fb.data(), 128U) == 0);
            CHECK(std::memcmp(fb.data() + 256U, ref_fb.data() + 256U, 128U) == 0);
            const int seg = check_metro_page3(fb, num_bars, true);
            seen_mask |= static_cast<uint8_t>(1U << seg);
        }
        track_clear_calls = false;
        CHECK(oled_clear_calls == 0U);
        CHECK(seen_mask == expected_mask);
    };

    // 1) State A: hold INTERNAL SOUNDS -> immediately displays V31_OLED_METRO_DETAIL
    //    (Line 1 y=0 Page 0 + Line 2 y=16 Page 2 + static dim 4-bar visual metronome on Page 3),
    //    zero flicker on steady hold, live update on long-press A -> B!
    const auto stock_state_a = b.oled_ram_framebuffer();
    b.button_press(MpkButton::INTERNAL_SOUNDS, 35.0);
    const auto metro_a_vram = b.oled_ram_framebuffer();
    CHECK(metro_a_vram != stock_state_a);
    CHECK(popcount_bytes(metro_a_vram.data(), 128U) > 30);        // Page 0: "METRO OFF 1/4"
    CHECK(popcount_bytes(metro_a_vram.data() + 256U, 128U) > 30); // Page 2: "VOL 100   BPM 120"
    check_metro_page3(metro_a_vram, 4, false);                    // Page 3: static dim 4 bars

    // Steady hold for 400 ms (< 650 ms): 0 oled_clear_vram calls & byte-for-byte stationary!
    oled_clear_calls = 0U;
    track_clear_calls = true;
    for (int i = 0; i < 40; ++i) {
        b.step_ms(10.0);
        CHECK(b.oled_ram_framebuffer() == metro_a_vram);
    }
    track_clear_calls = false;
    CHECK(oled_clear_calls == 0U);

    // Continue holding past 650 ms -> long-press fires A -> B -> Page 0 updates live ("METRO OFF" -> "METRO ON")
    // and Page 3 animates all 4 steps live on V31_OLED_METRO_DETAIL with 0 oled_clear_vram calls!
    b.step_ms(320.0);
    const auto metro_b_vram = b.oled_ram_framebuffer();
    CHECK(std::memcmp(metro_b_vram.data(), metro_a_vram.data(), 128U) != 0);
    CHECK(popcount_bytes(metro_b_vram.data(), 128U) > 30);
    CHECK(!b.amp_muted());
    check_metro_page3(metro_b_vram, 4, true);
    verify_live_anim_bar(metro_b_vram, 4);

    // Live updates while STILL held:
    // - Encoder adjusts VOL (Page 2 changes)
    b.encoder_turn(-5, 25.0);
    const auto metro_vol_vram = b.oled_ram_framebuffer();
    CHECK(std::memcmp(metro_vol_vram.data() + 256U, metro_b_vram.data() + 256U, 128U) != 0);

    // - Selecting 1/4T ([C#3 :: 1/4T]) immediately updates Page 3 to 6 bars (x=8,28,48,68,88,108)
    //   and animates all 6 distinct steps (0..5) live with 0 oled_clear_vram calls!
    cap.clear();
    b.key_tap(1U, 95U, 25.0);  // [C#3 :: 1/4T]
    const auto metro_14t_vram = b.oled_ram_framebuffer();
    CHECK(std::memcmp(metro_14t_vram.data(), metro_vol_vram.data(), 128U) != 0);
    CHECK(filter_note_ons(cap.sam, 0U).empty());  // Zero leaked live key note!
    CHECK(filter_note_ons(cap.sam, 9U).empty());
    check_metro_page3(metro_14t_vram, 6, true);
    verify_live_anim_bar(metro_14t_vram, 6);

    // - Selecting 1/8T ([D#3 :: 1/8T]) and 1/16T ([F3 :: 1/16T]) returns Page 3 to 4 bars!
    b.key_tap(3U, 95U, 25.0);  // [D#3 :: 1/8T]
    const auto metro_18t_vram = b.oled_ram_framebuffer();
    CHECK(std::memcmp(metro_18t_vram.data(), metro_14t_vram.data(), 128U) != 0);
    check_metro_page3(metro_18t_vram, 4, true);

    b.key_tap(5U, 95U, 25.0);  // [F3 :: 1/16T]
    const auto metro_116t_vram = b.oled_ram_framebuffer();
    CHECK(std::memcmp(metro_116t_vram.data(), metro_18t_vram.data(), 128U) != 0);
    check_metro_page3(metro_116t_vram, 4, true);

    // - Switch back to 1/4T before release to test 6-bar idle animation first!
    b.key_tap(1U, 95U, 25.0);  // [C#3 :: 1/4T]
    const auto metro_sub_vram = b.oled_ram_framebuffer();
    check_metro_page3(metro_sub_vram, 6, true);

    // Release INTERNAL SOUNDS -> immediately restores stock Voice Play UI with Page 3 6-bar idle animation!
    b.button_release(MpkButton::INTERNAL_SOUNDS, 35.0);
    const auto idle_b_init = b.oled_ram_framebuffer();
    CHECK(idle_b_init != metro_sub_vram);
    CHECK(popcount_bytes(idle_b_init.data(), 128U) > 15);        // Page 0: "KEYS" + voice number
    CHECK(popcount_bytes(idle_b_init.data() + 256U, 128U) > 20); // Page 2: "(Grand) Piano 1"

    // 2) Verify minimalistic flicker-free Page 3 idle visual metronome animation in State B:
    //    - 1/4T animates all 6 steps (0..5) on Page 3 with 0 oled_clear_vram calls
    verify_live_anim_bar(idle_b_init, 6);

    //    - 1/8T animates all 4 steps (0..3) on Page 3 with 0 oled_clear_vram calls
    b.button_press(MpkButton::INTERNAL_SOUNDS, 20.0);
    b.key_tap(3U, 95U, 25.0);  // [D#3 :: 1/8T]
    b.button_release(MpkButton::INTERNAL_SOUNDS, 35.0);
    verify_live_anim_bar(idle_b_init, 4);

    //    - 1/16T animates all 4 steps (0..3) on Page 3 with 0 oled_clear_vram calls
    b.button_press(MpkButton::INTERNAL_SOUNDS, 20.0);
    b.key_tap(5U, 95U, 25.0);  // [F3 :: 1/16T]
    b.button_release(MpkButton::INTERNAL_SOUNDS, 35.0);
    verify_live_anim_bar(idle_b_init, 4);

    // 3) Short press B -> C: turns metro OFF, keeps IntSounds ON, and cleanly clears Page 3 to all 0x00!
    b.button_tap(MpkButton::INTERNAL_SOUNDS, 40.0, 35.0);
    CHECK(!b.amp_muted());
    CHECK(b.led_level(LED_INTERNAL_SOUNDS) == 32);
    const auto idle_c_vram = b.oled_ram_framebuffer();
    CHECK(popcount_bytes(idle_c_vram.data() + 384U, 128U) == 0);
    CHECK(std::memcmp(idle_c_vram.data(), idle_b_init.data(), 128U) == 0);
    CHECK(std::memcmp(idle_c_vram.data() + 256U, idle_b_init.data() + 256U, 128U) == 0);

    // 4) Hold INTERNAL SOUNDS in State C -> shows V31_OLED_METRO_DETAIL with static dim bar slots
    //    (4 bars for 1/16T, switches immediately to 6 dim bars for 1/4T, back to 4 dim bars for 1/4),
    //    and restores State C idle cleanly on release!
    b.button_press(MpkButton::INTERNAL_SOUNDS, 35.0);
    const auto metro_c_vram = b.oled_ram_framebuffer();
    CHECK(metro_c_vram != idle_c_vram);
    CHECK(popcount_bytes(metro_c_vram.data(), 128U) > 30);
    CHECK(popcount_bytes(metro_c_vram.data() + 256U, 128U) > 30);
    check_metro_page3(metro_c_vram, 4, false);
    b.key_tap(1U, 95U, 25.0);  // [C#3 :: 1/4T] -> 6 dim bars
    check_metro_page3(b.oled_ram_framebuffer(), 6, false);
    // Cancel short press via subdiv tap back to 1/4 so releasing stays in State C
    b.key_tap(0U, 95U, 25.0);  // [C3 :: 1/4] -> 4 dim bars
    check_metro_page3(b.oled_ram_framebuffer(), 4, false);
    b.button_release(MpkButton::INTERNAL_SOUNDS, 35.0);
    CHECK(!b.amp_muted());
    CHECK(b.oled_ram_framebuffer() == idle_c_vram);

    b.core().clear_code_hooks();
    cap.assert_protocol_invariants(b);
    tu::assert_app_runtime_flash_safety(b, fw);
}

// ============================================================================
// CUJ-32: DRUMS Mode + DRUM ARP (Note Repeat) Second-Key Flam / Multi-Trigger
// ============================================================================
void test_cuj32_drums_nr_second_key_no_flam_or_double_trigger(const MpkFirmwareImage& fw) {
    std::vector<std::string> failures;

    MpkPlayBoard b(fw, true);
    TimedCapture cap;
    cap.attach(b);
    b.boot();

    // 1) Enable INTERNAL SOUNDS (State C), verify 120 BPM, switch to DRUMS mode
    b.button_tap(MpkButton::INTERNAL_SOUNDS);
    CHECK(!b.amp_muted());
    CHECK(b.led_level(LED_INTERNAL_SOUNDS) == 32);
    CHECK(tu::read_sram_u16(b, 0x2000'3DE8U) == 120U);

    b.button_tap(MpkButton::DRUMS);
    b.step_ms(20.0);
    CHECK(b.live_mode() == 1U);

    // Explicitly set NR division to 1/16 (125 ms at 120 BPM) & Swing 50% (straight)
    b.button_press(MpkButton::ARP, 15.0);
    b.key_tap(4U, 80U, 25.0);   // [E3 :: 1/16]
    b.key_tap(19U, 80U, 25.0);  // [G4 :: SWING 50%]
    b.button_release(MpkButton::ARP, 15.0);
    CHECK(b.read_sram_u8(0x2000'3FFAU) == 0U);
    CHECK(b.led_level(LED_ARP) == 4);

    // Enable DRUM ARP (Note Repeat) via clean press-release of ARP ON/OFF
    b.button_tap(MpkButton::ARP);
    CHECK(b.read_sram_u8(0x2000'3FFAU) == 1U);
    CHECK(b.led_level(LED_ARP) == 32);

    auto filter_note = [](const std::vector<TimedMsg>& stream, uint8_t ch, uint8_t note, uint64_t min_tick, uint64_t max_tick = UINT64_MAX) {
        std::vector<NoteEv> out;
        for (const auto& ev : filter_note_ons(stream, ch)) {
            if (ev.note == note && ev.tick >= min_tick && ev.tick <= max_tick) {
                out.push_back(ev);
            }
        }
        return out;
    };

    auto format_ticks_ms = [](const std::vector<NoteEv>& evs, uint64_t origin_tick) {
        std::ostringstream oss;
        oss << std::fixed << std::setprecision(1) << "[";
        for (size_t i = 0U; i < evs.size(); ++i) {
            if (i > 0U) oss << ", ";
            const double rel_ms = ticks_to_ms(evs[i].tick - origin_tick);
            oss << rel_ms << "ms";
            if (i > 0U) {
                oss << " (dt=" << ticks_to_ms(evs[i].tick - evs[i - 1U].tick) << "ms)";
            }
        }
        oss << "]";
        return oss.str();
    };

    auto wait_next_note_on = [&](uint8_t note, uint64_t after_tick, double max_wait_ms) -> uint64_t {
        double waited = 0.0;
        while (waited < max_wait_ms) {
            const auto evs = filter_note(cap.sam, 9U, note, after_tick + 1ULL);
            if (!evs.empty()) return evs.back().tick;
            b.step_ms(1.0);
            waited += 1.0;
        }
        CHECK(false);
        return 0ULL;
    };

    // ------------------------------------------------------------------------
    // Sub-case A: Holding C (MIDI 36), short press of D (MIDI 38) for 60 ms
    // (< 1 NR step at 1/16 = 125 ms) across 4 different phase offsets.
    // ------------------------------------------------------------------------
    cap.clear();
    const uint64_t t_16th_start = b.tick_count();
    b.key_press(0U, 95U);  // Hold Key 0 (C, MIDI 36)

    // Wait until C has fired at least 2 NR steps so the 1/16 NR grid is actively running
    const uint64_t c_step1 = wait_next_note_on(36U, t_16th_start, 300.0);
    const uint64_t c_step2 = wait_next_note_on(36U, c_step1, 300.0);
    uint64_t last_c_tick = c_step2;

    static constexpr std::array<double, 4> kPhaseOffsetsMs = {15.0, 45.0, 75.0, 105.0};
    for (double offset_ms : kPhaseOffsetsMs) {
        // Sync to the next fresh C step before applying the phase offset
        last_c_tick = wait_next_note_on(36U, last_c_tick, 300.0);
        const double since_c_ms = ticks_to_ms(b.tick_count() - last_c_tick);
        if (offset_ms > since_c_ms) {
            b.step_ms(offset_ms - since_c_ms);
        }

        const uint64_t t_press_start = b.tick_count();
        b.key_press(2U, 95U);  // Press Key 2 (D, MIDI 38)
        const double press_elapsed = ticks_to_ms(b.tick_count() - t_press_start);
        if (press_elapsed < 60.0) {
            b.step_ms(60.0 - press_elapsed);
        }
        b.key_release(2U);
        b.step_ms(10.0);
        const uint64_t t_press_end = b.tick_count();

        const auto d_sam = filter_note(cap.sam, 9U, 38U, t_press_start, t_press_end);
        const auto d_usb = filter_note(cap.usb, 9U, 38U, t_press_start, t_press_end);

        if (d_sam.size() > 1U) {
            std::ostringstream oss;
            oss << "Sub-case A (phase=" << static_cast<int>(offset_ms)
                << "ms, 60ms hold @ 1/16=125ms): SAM Ch10 Note 38 triggered "
                << d_sam.size() << " times (expected <= 1) at "
                << format_ticks_ms(d_sam, t_press_start);
            failures.push_back(oss.str());
        }
        if (d_usb.size() > 1U) {
            std::ostringstream oss;
            oss << "Sub-case A (phase=" << static_cast<int>(offset_ms)
                << "ms, 60ms hold @ 1/16=125ms): USB Ch10 Note 38 triggered "
                << d_usb.size() << " times (expected <= 1) at "
                << format_ticks_ms(d_usb, t_press_start);
            failures.push_back(oss.str());
        }

        // Advance past any remaining portion of the step so next iteration catches a fresh C tick
        last_c_tick = b.tick_count();
    }

    // ------------------------------------------------------------------------
    // Sub-case B: Still holding C, sustained hold of D for 550 ms (4+ steps at 125 ms)
    // Strict inter-onset spacing >= 100 ms (zero flams / double-triggers)
    // ------------------------------------------------------------------------
    last_c_tick = wait_next_note_on(36U, last_c_tick, 300.0);
    b.step_ms(40.0);  // Enter off-grid between C steps
    const uint64_t t_sub_b_start = b.tick_count();
    b.key_press(2U, 95U);  // Hold Key 2 (D, MIDI 38)
    b.step_ms(550.0);
    b.key_release(2U);
    b.key_release(0U);
    b.step_ms(20.0);
    const uint64_t t_sub_b_end = b.tick_count();

    auto check_spacing = [&](const char* label, const std::vector<NoteEv>& evs, size_t min_count, double min_dt_ms, uint64_t origin) {
        if (evs.size() < min_count) {
            std::ostringstream oss;
            oss << label << ": only " << evs.size() << " Note On(s) (expected >= " << min_count
                << ") at " << format_ticks_ms(evs, origin);
            failures.push_back(oss.str());
            return;
        }
        for (size_t i = 1U; i < evs.size(); ++i) {
            const double dt_ms = ticks_to_ms(evs[i].tick - evs[i - 1U].tick);
            if (dt_ms < min_dt_ms) {
                std::ostringstream oss;
                oss << label << ": flam/double-trigger dt=" << std::fixed << std::setprecision(2)
                    << dt_ms << "ms (< " << min_dt_ms << "ms) between hit #" << i
                    << " and #" << (i + 1U) << "; all hits=" << format_ticks_ms(evs, origin);
                failures.push_back(oss.str());
                break;
            }
        }
    };

    const auto sub_b_d_sam = filter_note(cap.sam, 9U, 38U, t_sub_b_start, t_sub_b_end);
    const auto sub_b_d_usb = filter_note(cap.usb, 9U, 38U, t_sub_b_start, t_sub_b_end);
    check_spacing("Sub-case B SAM Ch10 D(38)", sub_b_d_sam, 3U, 100.0, t_sub_b_start);
    check_spacing("Sub-case B USB Ch10 D(38)", sub_b_d_usb, 3U, 100.0, t_sub_b_start);

    // Also verify C (36) itself had zero < 100 ms flams across all of Sub-case A + B
    const auto all_c_sam = filter_note(cap.sam, 9U, 36U, t_16th_start, t_sub_b_end);
    const auto all_c_usb = filter_note(cap.usb, 9U, 36U, t_16th_start, t_sub_b_end);
    check_spacing("Sub-case A+B SAM Ch10 C(36)", all_c_sam, 6U, 100.0, t_16th_start);
    check_spacing("Sub-case A+B USB Ch10 C(36)", all_c_usb, 6U, 100.0, t_16th_start);

    // ------------------------------------------------------------------------
    // Sub-case C: Slow 1/4 NR division (500 ms step at 120 BPM)
    // Holding C, wait 420 ms after a C step (80 ms before next grid tick),
    // press D for 150 ms -> D must trigger STRICTLY ONCE (== 1), NOT twice!
    // ------------------------------------------------------------------------
    b.button_press(MpkButton::ARP, 15.0);
    b.key_tap(0U, 80U, 25.0);  // [C3 :: 1/4]
    b.button_release(MpkButton::ARP, 15.0);
    CHECK(b.read_sram_u8(0x2000'3FFAU) == 1U);
    b.step_ms(650.0);  // Let 3-blink parameter-edit confirmation settle back to solid ON
    CHECK(b.led_level(LED_ARP) == 32);

    cap.clear();
    const uint64_t t_q_start = b.tick_count();
    b.key_press(0U, 95U);  // Hold Key 0 (C, MIDI 36)
    const uint64_t qc_step1 = wait_next_note_on(36U, t_q_start, 700.0);
    const uint64_t qc_step2 = wait_next_note_on(36U, qc_step1, 700.0);
    const uint64_t qc_step3 = wait_next_note_on(36U, qc_step2, 700.0);
    const double q_step_ms = ticks_to_ms(qc_step3 - qc_step2);
    CHECK(q_step_ms >= 450.0 && q_step_ms <= 550.0);

    // Wait 420 ms after C step (just 80 ms before the next 500 ms grid tick)
    const double since_qc_ms = ticks_to_ms(b.tick_count() - qc_step3);
    if (420.0 > since_qc_ms) {
        b.step_ms(420.0 - since_qc_ms);
    }

    const uint64_t t_sub_c_start = b.tick_count();
    b.key_press(2U, 95U);  // Press Key 2 (D, MIDI 38)
    const double c_press_el = ticks_to_ms(b.tick_count() - t_sub_c_start);
    if (c_press_el < 150.0) {
        b.step_ms(150.0 - c_press_el);
    }
    b.key_release(2U);
    b.key_release(0U);
    b.step_ms(20.0);
    const uint64_t t_sub_c_end = b.tick_count();

    const auto sub_c_d_sam = filter_note(cap.sam, 9U, 38U, t_sub_c_start, t_sub_c_end);
    const auto sub_c_d_usb = filter_note(cap.usb, 9U, 38U, t_sub_c_start, t_sub_c_end);
    if (sub_c_d_sam.size() != 1U) {
        std::ostringstream oss;
        oss << "Sub-case C (1/4=500ms, +420ms offset, 150ms hold): SAM Ch10 Note 38 triggered "
            << sub_c_d_sam.size() << " times (expected == 1) at "
            << format_ticks_ms(sub_c_d_sam, t_sub_c_start);
        failures.push_back(oss.str());
    }
    if (sub_c_d_usb.size() != 1U) {
        std::ostringstream oss;
        oss << "Sub-case C (1/4=500ms, +420ms offset, 150ms hold): USB Ch10 Note 38 triggered "
            << sub_c_d_usb.size() << " times (expected == 1) at "
            << format_ticks_ms(sub_c_d_usb, t_sub_c_start);
        failures.push_back(oss.str());
    }

    // Verify C (36) also had zero flams (< 400 ms) during Sub-case C
    const auto sub_c_c_sam = filter_note(cap.sam, 9U, 36U, t_q_start, t_sub_c_end);
    const auto sub_c_c_usb = filter_note(cap.usb, 9U, 36U, t_q_start, t_sub_c_end);
    check_spacing("Sub-case C SAM Ch10 C(36)", sub_c_c_sam, 3U, 400.0, t_q_start);
    check_spacing("Sub-case C USB Ch10 C(36)", sub_c_c_usb, 3U, 400.0, t_q_start);

    cap.assert_protocol_invariants(b);
    tu::assert_app_runtime_flash_safety(b, fw);

    if (!failures.empty()) {
        std::ostringstream oss;
        oss << "CUJ-32 (DRUMS NR second-key flam/multi-trigger) FAILED (" << failures.size() << " issue(s)):";
        for (const auto& f : failures) oss << "\n  - " << f;
        throw tu::AssertFailure(oss.str());
    }
}

// ============================================================================
// CUJ-33: Metronome / Drums NR / Keys Arp / Looper Sync, Phase Lock & Zero Drift
// ============================================================================
void test_cuj33_metronome_drums_nr_keys_arp_looper_sync(const MpkFirmwareImage& fw) {
    std::vector<std::string> failures;

    MpkPlayBoard b(fw, true);
    TimedCapture cap;
    cap.attach(b);
    b.boot();

    CHECK(tu::read_sram_u16(b, 0x2000'3DE8U) == 120U);

    // 1) Enter State B via long-press INTERNAL SOUNDS (700 ms): INTERNAL SOUNDS ON + Metronome ON (1/4)
    b.button_press(MpkButton::INTERNAL_SOUNDS, 700.0);
    b.button_release(MpkButton::INTERNAL_SOUNDS, 25.0);
    CHECK(!b.amp_muted());

    // Confirm Metronome is actively ticking on Ch 16 (index 15)
    cap.clear();
    b.step_ms(600.0);
    CHECK(!filter_note_ons(cap.sam, 15U).empty());

    // 2) Set Keys Arp = 1/4 (KEYS mode) and Drums NR = 1/4 (DRUMS mode)
    CHECK(b.live_mode() == 0U);
    b.button_press(MpkButton::ARP, 15.0);
    b.key_tap(0U, 80U, 25.0);  // [C3 :: 1/4]
    b.button_release(MpkButton::ARP, 15.0);
    CHECK(b.read_sram_u8(0x2000'3DD8U) == 0U);

    b.button_tap(MpkButton::DRUMS);
    b.step_ms(20.0);
    CHECK(b.live_mode() == 1U);
    b.button_press(MpkButton::ARP, 15.0);
    b.key_tap(0U, 80U, 25.0);  // [C3 :: 1/4]
    b.button_release(MpkButton::ARP, 15.0);
    CHECK(b.read_sram_u8(0x2000'3FFAU) == 0U);

    auto filter_range = [](const std::vector<TimedMsg>& stream, uint8_t ch, int note_filter,
                           uint64_t min_tick, uint64_t max_tick = UINT64_MAX) {
        std::vector<NoteEv> out;
        for (const auto& ev : filter_note_ons(stream, ch)) {
            if (ev.tick >= min_tick && ev.tick <= max_tick &&
                (note_filter < 0 || ev.note == static_cast<uint8_t>(note_filter))) {
                out.push_back(ev);
            }
        }
        return out;
    };

    auto format_rel_ms = [](const std::vector<NoteEv>& evs, uint64_t origin_tick) {
        std::ostringstream oss;
        oss << std::fixed << std::setprecision(1) << "[";
        for (size_t i = 0U; i < evs.size(); ++i) {
            if (i > 0U) oss << ", ";
            const double rel_ms = static_cast<double>(static_cast<int64_t>(evs[i].tick) -
                                                      static_cast<int64_t>(origin_tick)) * 0.02;
            oss << rel_ms << "ms";
            if (i > 0U) {
                oss << " (dt=" << ticks_to_ms(evs[i].tick - evs[i - 1U].tick) << ")";
            }
        }
        oss << "]";
        return oss.str();
    };

    // Helper: quick-arm next empty slot via FULL LEVEL + NOTE REPEAT, press & hold key_idx mid-COUNT_IN,
    // keep holding across 2 full recording bars (4000 ms at 120 BPM) + ~250 ms into Bar 3, stop via NOTE REPEAT.
    auto record_2bar_held_key = [&](uint8_t key_idx, uint8_t live_ch, uint8_t live_note,
                                    const char* rec_label) {
        cap.clear();
        b.button_press(MpkButton::FULL_LEVEL, 15.0);
        b.button_tap(MpkButton::NOTE_REPEAT, 18.0, 15.0);
        b.button_release(MpkButton::FULL_LEVEL, 15.0);

        // Wait for COUNT_IN OLED bar
        bool saw_ci = false;
        uint64_t ci_oled_tick = 0ULL;
        for (double el = 0.0; el < 6500.0; el += 5.0) {
            if (is_fullscreen_count_in_vram(b.oled_ram_framebuffer())) {
                saw_ci = true;
                ci_oled_tick = b.tick_count();
                break;
            }
            b.step_ms(5.0);
        }
        CHECK(saw_ci);

        // Locate COUNT_IN Beat 1 downbeat (Ch 16 note 76)
        uint64_t ci_db_tick = 0ULL;
        for (int wait_i = 0; wait_i < 10 && ci_db_tick == 0ULL; ++wait_i) {
            const auto m_ons = filter_note_ons(cap.sam, 15U);
            for (auto it = m_ons.rbegin(); it != m_ons.rend(); ++it) {
                if (it->note == 76U && it->tick + 6000ULL >= ci_oled_tick) {
                    ci_db_tick = it->tick;
                    break;
                }
            }
            if (ci_db_tick == 0ULL) b.step_ms(5.0);
        }
        CHECK(ci_db_tick != 0ULL);

        // Wait into mid-COUNT_IN (~900 ms after COUNT_IN Beat 1) and press & hold key_idx
        const double since_ci_ms = ticks_to_ms(b.tick_count() - ci_db_tick);
        if (since_ci_ms < 900.0) {
            b.step_ms(900.0 - since_ci_ms);
        }
        b.key_press(key_idx, 95U);

        // Wait for COUNT_IN -> RECORDING Beat 1 downbeat (Ch 16 note 76)
        uint64_t rec_start_tick = 0ULL;
        for (double el = 0.0; el < 3500.0; el += 5.0) {
            b.step_ms(5.0);
            for (const auto& ev : filter_note_ons(cap.sam, 15U)) {
                if (ev.note == 76U && ev.tick > ci_db_tick + 2500ULL) {
                    rec_start_tick = ev.tick;
                    break;
                }
            }
            if (rec_start_tick != 0ULL) break;
        }
        CHECK(rec_start_tick != 0ULL);

        // Advance ~100 ms past marker and verify RECORDING OLED bar
        const double post_start = ticks_to_ms(b.tick_count() - rec_start_tick);
        if (post_start < 100.0) b.step_ms(100.0 - post_start);
        CHECK(is_fullscreen_recording_vram(b.oled_ram_framebuffer()));

        // Hold across 2 full bars (4000 ms) + ~250 ms into Bar 3 (~2.12 bars)
        const double rec_el = ticks_to_ms(b.tick_count() - rec_start_tick);
        if (rec_el < 4250.0) {
            b.step_ms(4250.0 - rec_el);
        }

        // Stop recording -> trims to exact 2 full bars (192 ticks = 4000 ms)
        b.button_tap(MpkButton::NOTE_REPEAT, 18.0, 15.0);
        const uint64_t rec_end_tick = b.tick_count();
        b.key_release(key_idx);
        b.step_ms(20.0);

        // Capture diagnostic summary of live hits vs metronome during the recording window
        const auto m_rec = filter_range(cap.sam, 15U, -1, rec_start_tick - 2000ULL, rec_end_tick);
        const auto l_rec = filter_range(cap.sam, live_ch, live_note, rec_start_tick - 2000ULL, rec_end_tick);
        std::ostringstream diag;
        diag << rec_label << " live during 2-bar rec: metro(" << m_rec.size() << ")="
             << format_rel_ms(m_rec, rec_start_tick)
             << " | live(" << l_rec.size() << ")=" << format_rel_ms(l_rec, rec_start_tick);
        return diag.str();
    };

    // 3) Recording 1 — Drums (DRUMS mode + 1/4 NR, 2 full bars = 8 beats) -> Loop 1 / Ch 2
    b.button_tap(MpkButton::ARP);
    CHECK(b.read_sram_u8(0x2000'3FFAU) == 1U);
    const std::string rec1_diag = record_2bar_held_key(0U, 9U, 36U, "Rec1 Drums(Ch10/36)");
    b.button_tap(MpkButton::ARP);
    CHECK(b.read_sram_u8(0x2000'3FFAU) == 0U);

    // 4) Recording 2 — Keys (KEYS mode + 1/4 Arp, 2 full bars = 8 beats) -> Loop 2 / Ch 3
    b.button_tap(MpkButton::KEYS);
    b.step_ms(20.0);
    CHECK(b.live_mode() == 0U);
    b.button_tap(MpkButton::ARP);
    CHECK(b.read_sram_u8(0x2000'3DD8U) == 1U);
    const std::string rec2_diag = record_2bar_held_key(0U, 0U, 48U, "Rec2 Keys(Ch1/48)");
    b.button_tap(MpkButton::ARP);
    CHECK(b.read_sram_u8(0x2000'3DD8U) == 0U);

    // 5) Playback Sync Audit (2 full bars = 4000 ms + wrap-back Beat 1, aligned to Metronome Beat 1)
    // Wait for a Beat 1 downbeat, advance ~1750 ms so we sit ~250 ms BEFORE the next Beat 1 downbeat,
    // clear capture, then run 4500 ms to cleanly capture all 9 beats [0, 500, ..., 4000 ms] with ±240 ms margin.
    cap.clear();
    uint64_t sync_db_tick = 0ULL;
    for (double el = 0.0; el < 2500.0; el += 5.0) {
        b.step_ms(5.0);
        for (const auto& ev : filter_note_ons(cap.sam, 15U)) {
            if (ev.note == 76U) {
                sync_db_tick = ev.tick;
                break;
            }
        }
        if (sync_db_tick != 0ULL) break;
    }
    CHECK(sync_db_tick != 0ULL);

    const double since_sync_db = ticks_to_ms(b.tick_count() - sync_db_tick);
    if (since_sync_db < 1750.0) {
        b.step_ms(1750.0 - since_sync_db);
    }
    cap.clear();
    b.step_ms(4500.0);

    auto audit_playback_stream = [&](const char* bus_name, const std::vector<TimedMsg>& stream) {
        const auto all_m = filter_note_ons(stream, 15U);
        uint64_t win_db_tick = 0ULL;
        for (const auto& ev : all_m) {
            if (ev.note == 76U) {
                win_db_tick = ev.tick;
                break;
            }
        }
        if (win_db_tick == 0ULL) {
            failures.push_back(std::string("Playback ") + bus_name + ": missing Metronome Beat 1 downbeat (Ch 16 note 76)");
            return;
        }
        const uint64_t win_lo = (win_db_tick > 12000ULL) ? (win_db_tick - 12000ULL) : 0ULL;  // -240 ms
        const uint64_t win_hi = win_db_tick + 212000ULL;                                      // +4240 ms

        const auto m_ts = filter_range(stream, 15U, -1, win_lo, win_hi);
        const auto d_ts = filter_range(stream, 1U, 36U, win_lo, win_hi);
        const auto k_ts = filter_range(stream, 2U, 48U, win_lo, win_hi);

        const std::string dump =
            std::string(" | m(") + std::to_string(m_ts.size()) + ")=" + format_rel_ms(m_ts, win_db_tick) +
            " | d(" + std::to_string(d_ts.size()) + ")=" + format_rel_ms(d_ts, win_db_tick) +
            " | k(" + std::to_string(k_ts.size()) + ")=" + format_rel_ms(k_ts, win_db_tick);

        // 1) Count parity
        if (m_ts.size() < 8U) {
            failures.push_back(std::string("Playback ") + bus_name + ": Metronome Ch16 count=" +
                               std::to_string(m_ts.size()) + " (< 8)" + dump);
        }
        if (d_ts.size() != m_ts.size()) {
            failures.push_back(std::string("Playback ") + bus_name + ": Drums Loop1 Ch2 count=" +
                               std::to_string(d_ts.size()) + " != Metronome count=" +
                               std::to_string(m_ts.size()) + dump);
        }
        if (k_ts.size() != m_ts.size()) {
            failures.push_back(std::string("Playback ") + bus_name + ": Keys Loop2 Ch3 count=" +
                               std::to_string(k_ts.size()) + " != Metronome count=" +
                               std::to_string(m_ts.size()) + dump);
        }

        // 2) Consecutive beat spacing (500.0 ms ± 15 ms, including across 2-bar loop wrap)
        auto check_dt = [&](const char* track_name, const std::vector<NoteEv>& ts) {
            for (size_t i = 1U; i < ts.size(); ++i) {
                const double dt_ms = ticks_to_ms(ts[i].tick - ts[i - 1U].tick);
                if (std::abs(dt_ms - 500.0) > 15.0) {
                    std::ostringstream oss;
                    oss << "Playback " << bus_name << " " << track_name << " beat spacing out of spec at interval #"
                        << i << ": dt=" << std::fixed << std::setprecision(2) << dt_ms
                        << "ms (expected 500.0 ± 15.0ms)" << dump;
                    failures.push_back(oss.str());
                    break;
                }
            }
        };
        check_dt("Metronome(Ch16)", m_ts);
        check_dt("DrumsLoop1(Ch2/36)", d_ts);
        check_dt("KeysLoop2(Ch3/48)", k_ts);

        // 3) Phase lock & zero drift against Metronome and between Loops
        auto check_phase_pair = [&](const char* pair_name, const std::vector<NoteEv>& a,
                                    const std::vector<NoteEv>& ref) {
            const size_t n = std::min(a.size(), ref.size());
            double max_abs_err = 0.0;
            double first_err = 0.0;
            double last_err = 0.0;
            size_t worst_idx = 0U;
            std::ostringstream per_beat;
            per_beat << std::fixed << std::setprecision(1) << "[";
            for (size_t i = 0U; i < n; ++i) {
                const double err = static_cast<double>(static_cast<int64_t>(a[i].tick) -
                                                       static_cast<int64_t>(ref[i].tick)) * 0.02;
                if (i == 0U) first_err = err;
                last_err = err;
                if (std::abs(err) > max_abs_err) {
                    max_abs_err = std::abs(err);
                    worst_idx = i;
                }
                if (i > 0U) per_beat << ", ";
                per_beat << (err >= 0.0 ? "+" : "") << err << "ms";
            }
            per_beat << "]";
            if (n > 0U && max_abs_err > 15.0) {
                std::ostringstream oss;
                oss << "Playback " << bus_name << " " << pair_name << " phase error > 15ms (max="
                    << std::fixed << std::setprecision(2) << max_abs_err << "ms at beat #"
                    << (worst_idx + 1U) << ", drift=" << (last_err - first_err) << "ms): "
                    << per_beat.str() << dump;
                failures.push_back(oss.str());
            }
        };
        check_phase_pair("DrumsLoop1 vs Metronome", d_ts, m_ts);
        check_phase_pair("KeysLoop2 vs Metronome", k_ts, m_ts);
        check_phase_pair("KeysLoop2 vs DrumsLoop1", k_ts, d_ts);
    };

    audit_playback_stream("SAM", cap.sam);
    audit_playback_stream("USB", cap.usb);

    // 6) Sub-case B — Live 1/4 Drums NR vs Metronome at 140 BPM (428.57 ms/beat)
    set_bpm_via_tap_encoder(b, 140U);
    CHECK(tu::read_sram_u16(b, 0x2000'3DE8U) == 140U);

    b.button_tap(MpkButton::DRUMS);
    b.step_ms(20.0);
    CHECK(b.live_mode() == 1U);
    b.button_tap(MpkButton::ARP);
    CHECK(b.read_sram_u8(0x2000'3FFAU) == 1U);

    // Wait for a Metronome beat, enter intentionally mid-beat (+180 ms), hold Key 0 (C, MIDI 36)
    // across 8 consecutive Metronome beats (~3.5 s).
    cap.clear();
    uint64_t live_ref_tick = 0ULL;
    for (double el = 0.0; el < 700.0; el += 2.0) {
        b.step_ms(2.0);
        const auto m_ons = filter_note_ons(cap.sam, 15U);
        if (!m_ons.empty()) {
            live_ref_tick = m_ons.back().tick;
            break;
        }
    }
    CHECK(live_ref_tick != 0ULL);

    const double since_live_ref = ticks_to_ms(b.tick_count() - live_ref_tick);
    if (since_live_ref < 180.0) {
        b.step_ms(180.0 - since_live_ref);
    }
    b.key_press(0U, 95U);  // Hold Key 0 (C, MIDI 36) starting mid-beat (+180 ms)
    b.step_ms(80.0);       // Now ~168 ms before the next Metronome beat
    cap.clear();
    b.step_ms(3550.0);     // Covers 8 consecutive Metronome beats at 428.57 ms/beat
    b.key_release(0U);
    b.step_ms(20.0);

    const double kBeat140Ms = 60000.0 / 140.0;  // 428.5714 ms
    auto audit_live_140 = [&](const char* bus_name, const std::vector<TimedMsg>& stream) {
        const auto all_m = filter_note_ons(stream, 15U);
        if (all_m.size() < 8U) {
            failures.push_back(std::string("Sub-case B (140 BPM) ") + bus_name +
                               ": only " + std::to_string(all_m.size()) + " Metronome beats captured (< 8)");
            return;
        }
        const uint64_t b0_tick = all_m[0U].tick;
        const uint64_t win_lo = (b0_tick > 7500ULL) ? (b0_tick - 7500ULL) : 0ULL;   // -150 ms
        const uint64_t win_hi = b0_tick + static_cast<uint64_t>(std::llround((7.0 * kBeat140Ms + 150.0) * 50.0));

        const auto m_live = filter_range(stream, 15U, -1, win_lo, win_hi);
        const auto nr_live = filter_range(stream, 9U, 36U, win_lo, win_hi);

        const std::string dump =
            std::string(" | metro(") + std::to_string(m_live.size()) + ")=" + format_rel_ms(m_live, b0_tick) +
            " | nr(" + std::to_string(nr_live.size()) + ")=" + format_rel_ms(nr_live, b0_tick);

        if (m_live.size() != 8U) {
            failures.push_back(std::string("Sub-case B (140 BPM) ") + bus_name + ": Metronome count=" +
                               std::to_string(m_live.size()) + " (expected 8)" + dump);
        }
        if (nr_live.size() != m_live.size()) {
            failures.push_back(std::string("Sub-case B (140 BPM) ") + bus_name + ": Live NR Ch10(36) count=" +
                               std::to_string(nr_live.size()) + " != Metronome count=" +
                               std::to_string(m_live.size()) + dump);
        }

        auto check_dt_140 = [&](const char* name, const std::vector<NoteEv>& ts) {
            for (size_t i = 1U; i < ts.size(); ++i) {
                const double dt_ms = ticks_to_ms(ts[i].tick - ts[i - 1U].tick);
                if (std::abs(dt_ms - kBeat140Ms) > 15.0) {
                    std::ostringstream oss;
                    oss << "Sub-case B (140 BPM) " << bus_name << " " << name
                        << " spacing out of spec at interval #" << i << ": dt="
                        << std::fixed << std::setprecision(2) << dt_ms
                        << "ms (expected " << kBeat140Ms << " ± 15.0ms)" << dump;
                    failures.push_back(oss.str());
                    break;
                }
            }
        };
        check_dt_140("Metronome(Ch16)", m_live);
        check_dt_140("LiveNR(Ch10/36)", nr_live);

        const size_t n = std::min(m_live.size(), nr_live.size());
        double max_abs_err = 0.0;
        double first_err = 0.0;
        double last_err = 0.0;
        size_t worst_idx = 0U;
        std::ostringstream per_beat;
        per_beat << std::fixed << std::setprecision(1) << "[";
        for (size_t i = 0U; i < n; ++i) {
            const double err = static_cast<double>(static_cast<int64_t>(nr_live[i].tick) -
                                                   static_cast<int64_t>(m_live[i].tick)) * 0.02;
            if (i == 0U) first_err = err;
            last_err = err;
            if (std::abs(err) > max_abs_err) {
                max_abs_err = std::abs(err);
                worst_idx = i;
            }
            if (i > 0U) per_beat << ", ";
            per_beat << (err >= 0.0 ? "+" : "") << err << "ms";
        }
        per_beat << "]";
        if (n > 0U && max_abs_err > 15.0) {
            std::ostringstream oss;
            oss << "Sub-case B (140 BPM) " << bus_name << " Live NR vs Metronome phase error > 15ms (max="
                << std::fixed << std::setprecision(2) << max_abs_err << "ms at beat #"
                << (worst_idx + 1U) << ", drift=" << (last_err - first_err) << "ms): "
                << per_beat.str() << dump;
            failures.push_back(oss.str());
        }
    };

    audit_live_140("SAM", cap.sam);
    audit_live_140("USB", cap.usb);

    cap.assert_protocol_invariants(b);
    tu::assert_app_runtime_flash_safety(b, fw);

    if (!failures.empty()) {
        std::ostringstream oss;
        oss << "CUJ-33 (Metronome / Drums NR / Keys Arp / Looper Sync) FAILED ("
            << failures.size() << " issue(s)):"
            << "\n  [context] " << rec1_diag
            << "\n  [context] " << rec2_diag;
        for (const auto& f : failures) oss << "\n  - " << f;
        throw tu::AssertFailure(oss.str());
    }
}

// ============================================================================
// CUJ-34: NOTE REPEAT + FULL LEVEL Press-Order Independence (Quick Record)
// ============================================================================
void test_cuj34_note_repeat_plus_full_level_press_order(const MpkFirmwareImage& fw) {
    MpkPlayBoard b(fw, true);
    TimedCapture cap;
    cap.attach(b);
    b.boot();

    // 1) Enable INTERNAL SOUNDS (State C: Internal Sounds ON, Metronome OFF, LED 5 solid 32/32)
    b.button_tap(MpkButton::INTERNAL_SOUNDS, 40.0, 20.0);
    CHECK(!b.amp_muted());
    CHECK(b.led_level(LED_INTERNAL_SOUNDS) == 32);
    CHECK(b.read_sram_u8(0x2000'3FF9U) == 0U);  // RAM_FULL_LEVEL_ACTIVE == 0
    CHECK(b.led_level(LED_FULL_LEVEL) == 4);
    b.step_ms(20.0);
    const auto stock_vram = b.oled_ram_framebuffer();
    const uint16_t bpm = tu::read_sram_u16(b, 0x2000'3DE8U);
    const double bar_ms = 240000.0 / static_cast<double>(bpm);

    struct QuickRecDiag {
        bool saw_count_in = false;
        bool saw_recording = false;
        bool saw_nr_hi = false;
        bool saw_nr_lo = false;
        size_t count_in_clicks = 0U;
        uint64_t rec_start_tick = 0ULL;
        std::array<uint8_t, 128> ci_header{};
        std::array<uint8_t, 128> rec_header{};
    };

    // Wait through ARMED_WAIT_BAR -> COUNT_IN -> RECORDING after a Quick Record chord,
    // verifying LED 13 (LED_NOTE_REPEAT) rapid blinking and Ch 16 temporary count-in clicks.
    auto wait_quick_rec_to_recording = [&]() -> QuickRecDiag {
        QuickRecDiag d{};
        auto sample_nr_led = [&]() {
            const int lvl = b.led_level(LED_NOTE_REPEAT);
            if (lvl == 32) d.saw_nr_hi = true;
            if (lvl == 4) d.saw_nr_lo = true;
        };

        // Phase 1: Wait for COUNT_IN fullscreen bar (up to 1.5 bars)
        const double max_ci_wait_ms = bar_ms * 1.5;
        for (double el = 0.0; el < max_ci_wait_ms; el += 5.0) {
            sample_nr_led();
            const auto fb = b.oled_ram_framebuffer();
            if (is_fullscreen_count_in_vram(fb)) {
                d.saw_count_in = true;
                std::memcpy(d.ci_header.data(), fb.data(), 128U);
                break;
            }
            b.step_ms(5.0);
        }
        if (!d.saw_count_in) {
            // Also record any Ch 16 clicks emitted during the wait for diagnostics
            d.count_in_clicks = filter_note_ons(cap.sam, 15U).size();
            return d;
        }

        // Locate the first Ch 16 Beat 1 downbeat click (note 76, vel 120) since cap.clear()
        uint64_t first_db_tick = 0ULL;
        for (int i = 0; i < 20 && first_db_tick == 0ULL; ++i) {
            for (const auto& ev : filter_note_ons(cap.sam, 15U)) {
                if (ev.note == 76U && ev.vel == 120U) {
                    first_db_tick = ev.tick;
                    break;
                }
            }
            if (first_db_tick == 0ULL) {
                sample_nr_led();
                b.step_ms(5.0);
            }
        }
        if (first_db_tick == 0ULL) {
            d.count_in_clicks = filter_note_ons(cap.sam, 15U).size();
            return d;
        }

        // Phase 2: Wait for the next Beat 1 downbeat click ('start' of RECORDING)
        const double max_rec_wait_ms = bar_ms * 1.5;
        for (double el = 0.0; el < max_rec_wait_ms; el += 5.0) {
            sample_nr_led();
            b.step_ms(5.0);
            for (const auto& ev : filter_note_ons(cap.sam, 15U)) {
                if (ev.note == 76U && ev.vel == 120U && ev.tick > first_db_tick + 2500ULL) {
                    d.rec_start_tick = ev.tick;
                    break;
                }
            }
            if (d.rec_start_tick != 0ULL) break;
        }
        if (d.rec_start_tick == 0ULL) {
            d.count_in_clicks = filter_note_ons(cap.sam, 15U).size();
            return d;
        }

        for (const auto& ev : filter_note_ons(cap.sam, 15U)) {
            if (ev.tick >= first_db_tick && ev.tick < d.rec_start_tick) {
                ++d.count_in_clicks;
            }
        }

        // Advance past x=0..1 beat marker and verify RECORDING OLED pattern
        const double step_past_marker_ms = std::max(35.0, bar_ms * 0.045);
        for (double el = 0.0; el < step_past_marker_ms; el += 5.0) {
            sample_nr_led();
            b.step_ms(5.0);
        }
        const auto rec_fb = b.oled_ram_framebuffer();
        d.saw_recording = is_fullscreen_recording_vram(rec_fb);
        if (d.saw_recording) {
            std::memcpy(d.rec_header.data(), rec_fb.data(), 128U);
        }
        return d;
    };

    std::vector<std::string> failures;

    // ------------------------------------------------------------------------
    // 2) Test Order 1: NR first -> FL second -> release FL first -> release NR second
    // ------------------------------------------------------------------------
    cap.clear();
    b.button_press(MpkButton::NOTE_REPEAT, 100.0);
    b.button_press(MpkButton::FULL_LEVEL, 100.0);
    b.button_release(MpkButton::FULL_LEVEL, 60.0);
    b.button_release(MpkButton::NOTE_REPEAT, 15.0);

    const uint8_t fl_after_ord1 = b.read_sram_u8(0x2000'3FF9U);
    const int fl_led_after_ord1 = b.led_level(LED_FULL_LEVEL);
    if (fl_after_ord1 != 0U) {
        failures.push_back("Order 1 (NR->FL, rel FL->NR): RAM_FULL_LEVEL_ACTIVE (0x20003FF9)=" +
                           std::to_string(fl_after_ord1) + " (expected 0; FULL LEVEL accidentally toggled ON!)");
    }
    if (fl_led_after_ord1 != 4) {
        failures.push_back("Order 1 (NR->FL, rel FL->NR): LED_FULL_LEVEL=" +
                           std::to_string(fl_led_after_ord1) + " (expected 4)");
    }

    const QuickRecDiag ord1 = wait_quick_rec_to_recording();
    if (!ord1.saw_count_in) {
        failures.push_back("Order 1 (NR->FL, rel FL->NR): PAD 1 did NOT arm / enter COUNT_IN");
    }
    if (!ord1.saw_recording) {
        failures.push_back("Order 1 (NR->FL, rel FL->NR): PAD 1 did NOT enter RECORDING");
    }
    if (ord1.count_in_clicks != 4U) {
        failures.push_back("Order 1 (NR->FL, rel FL->NR): Ch 16 temporary count-in clicks=" +
                           std::to_string(ord1.count_in_clicks) + " (expected 4)");
    }
    if (!(ord1.saw_nr_hi && ord1.saw_nr_lo)) {
        failures.push_back(std::string("Order 1 (NR->FL, rel FL->NR): LED 13 (NOTE REPEAT) did not rapid-blink (saw_hi=") +
                           (ord1.saw_nr_hi ? "true" : "false") + ", saw_lo=" +
                           (ord1.saw_nr_lo ? "true" : "false") + ")");
    }

    if (!failures.empty()) {
        std::ostringstream oss;
        oss << "CUJ-34 (NOTE REPEAT + FULL LEVEL Press-Order) FAILED in Order 1 ("
            << failures.size() << " issue(s)):";
        for (const auto& f : failures) oss << "\n  - " << f;
        throw tu::AssertFailure(oss.str());
    }

    // Record 1 note (C4 = MIDI 60) during Recording Bar 1, stop via NOTE REPEAT after 1 bar
    b.step_ms(80.0);
    b.key_tap(12U, 105U, 45.0);
    const double el_rec1 = ticks_to_ms(b.tick_count() - ord1.rec_start_tick);
    if (el_rec1 < bar_ms * 1.12) {
        b.step_ms(bar_ms * 1.12 - el_rec1);
    }
    cap.clear();
    b.button_tap(MpkButton::NOTE_REPEAT, 18.0, 25.0);
    CHECK(b.oled_ram_framebuffer() == stock_vram);
    CHECK(b.led_level(LED_NOTE_REPEAT) == 4);
    CHECK(b.read_sram_u8(0x2000'3FF9U) == 0U);

    // Verify Loop 1 (PAD 1 / Ch 2) plays back on SAM & USB
    b.step_ms(bar_ms + 250.0);
    const auto l1_sam = filter_note_ons(cap.sam, 1U);
    const auto l1_usb = filter_note_ons(cap.usb, 1U);
    CHECK(!l1_sam.empty() && l1_sam[0].note == 60U);
    CHECK(!l1_usb.empty() && l1_usb[0].note == 60U);

    // ------------------------------------------------------------------------
    // 3) Test Order 2: NR first -> FL second -> release NR first -> release FL second
    // ------------------------------------------------------------------------
    cap.clear();
    b.button_press(MpkButton::NOTE_REPEAT, 100.0);
    // While NR is held, verify slot 1 (PAD 1) is occupied and slot 2 (PAD 2) is the first empty slot
    CHECK(b.led_level(pad_led_index(0U)) == 32);
    CHECK(b.led_level(pad_led_index(1U)) == 0);
    b.button_press(MpkButton::FULL_LEVEL, 100.0);
    b.button_release(MpkButton::NOTE_REPEAT, 60.0);
    b.button_release(MpkButton::FULL_LEVEL, 15.0);

    const uint8_t fl_after_ord2 = b.read_sram_u8(0x2000'3FF9U);
    const int fl_led_after_ord2 = b.led_level(LED_FULL_LEVEL);
    if (fl_after_ord2 != 0U) {
        failures.push_back("Order 2 (NR->FL, rel NR->FL): RAM_FULL_LEVEL_ACTIVE (0x20003FF9)=" +
                           std::to_string(fl_after_ord2) + " (expected 0; FULL LEVEL accidentally toggled ON!)");
    }
    if (fl_led_after_ord2 != 4) {
        failures.push_back("Order 2 (NR->FL, rel NR->FL): LED_FULL_LEVEL=" +
                           std::to_string(fl_led_after_ord2) + " (expected 4)");
    }

    const QuickRecDiag ord2 = wait_quick_rec_to_recording();
    if (!ord2.saw_count_in) {
        failures.push_back("Order 2 (NR->FL, rel NR->FL): PAD 2 did NOT arm / enter COUNT_IN");
    }
    if (!ord2.saw_recording) {
        failures.push_back("Order 2 (NR->FL, rel NR->FL): PAD 2 did NOT enter RECORDING");
    }
    if (ord2.count_in_clicks != 4U) {
        failures.push_back("Order 2 (NR->FL, rel NR->FL): Ch 16 temporary count-in clicks=" +
                           std::to_string(ord2.count_in_clicks) + " (expected 4)");
    }
    if (!(ord2.saw_nr_hi && ord2.saw_nr_lo)) {
        failures.push_back(std::string("Order 2 (NR->FL, rel NR->FL): LED 13 (NOTE REPEAT) did not rapid-blink (saw_hi=") +
                           (ord2.saw_nr_hi ? "true" : "false") + ", saw_lo=" +
                           (ord2.saw_nr_lo ? "true" : "false") + ")");
    }
    if (ord2.saw_count_in && ord2.ci_header == ord1.ci_header) {
        failures.push_back("Order 2 (NR->FL, rel NR->FL): COUNT_IN OLED header identical to L1 (expected L2!)");
    }
    if (ord2.saw_recording && ord2.rec_header == ord1.rec_header) {
        failures.push_back("Order 2 (NR->FL, rel NR->FL): RECORDING OLED header identical to L1 (expected L2!)");
    }

    if (!failures.empty()) {
        std::ostringstream oss;
        oss << "CUJ-34 (NOTE REPEAT + FULL LEVEL Press-Order) FAILED in Order 2 ("
            << failures.size() << " issue(s)):";
        for (const auto& f : failures) oss << "\n  - " << f;
        throw tu::AssertFailure(oss.str());
    }

    // Cancel cleanly via NOTE REPEAT press (Bar 1 < 0.5 bar discards slot 2 cleanly)
    cap.clear();
    b.button_tap(MpkButton::NOTE_REPEAT, 18.0, 25.0);
    CHECK(b.oled_ram_framebuffer() == stock_vram);
    CHECK(b.led_level(LED_NOTE_REPEAT) == 4);
    CHECK(b.read_sram_u8(0x2000'3FF9U) == 0U);
    CHECK(b.led_level(LED_FULL_LEVEL) == 4);

    // Verify slot 1 remains occupied & slot 2 remains empty, with no lingering Ch 16 clicks
    // AND verify LED 13 stays SOLID bright (32) while holding NOTE REPEAT idle!
    b.button_press(MpkButton::NOTE_REPEAT, 25.0);
    CHECK(b.led_level(pad_led_index(0U)) == 32);
    CHECK(b.led_level(pad_led_index(1U)) == 0);
    for (int i = 0; i < 8; ++i) {
        CHECK(b.led_level(LED_NOTE_REPEAT) == 32);  // Solid bright, NEVER blinks while idle!
        b.step_ms(35.0);
    }
    b.button_release(MpkButton::NOTE_REPEAT, 15.0);

    cap.clear();
    b.step_ms(600.0);
    CHECK(filter_note_ons(cap.sam, 15U).empty());
    CHECK(filter_note_ons(cap.sam, 2U).empty());  // Ch 3 empty

    // ------------------------------------------------------------------------
    // 4) Dynamic Loop-Length Bar Segments (1, 2, 3 bars) & 3-Tier Pad Hold
    // ------------------------------------------------------------------------
    set_bpm_via_tap_encoder(b, 240U);  // 1 bar = 1000 ms for fast multi-bar recording

    // Capture empty 100% overview header after deleting L1 at the end (save L1's bar count = 1)
    // Record 2-bar loop on PAD 2 (Ch 3)
    {
        const auto rs = arm_slot_and_enter_recording(b, cap, 1U);
        b.step_ms(80.0);
        b.key_tap(16U, 100U, 40.0);  // E4
        const double el = ticks_to_ms(b.tick_count() - rs.rec_start_tick);
        if (el < 1720.0) b.step_ms(1720.0 - el);  // ~1.72 bars -> pads to 2 bars (192 ticks)
        b.button_tap(MpkButton::NOTE_REPEAT, 18.0, 20.0);
    }
    // Record 3-bar loop on PAD 3 (Ch 4)
    {
        const auto rs = arm_slot_and_enter_recording(b, cap, 2U);
        b.step_ms(80.0);
        b.key_tap(19U, 100U, 40.0);  // G4
        const double el = ticks_to_ms(b.tick_count() - rs.rec_start_tick);
        if (el < 2720.0) b.step_ms(2720.0 - el);  // ~2.72 bars -> pads to 3 bars (288 ticks)
        b.button_tap(MpkButton::NOTE_REPEAT, 18.0, 20.0);
    }

    const uint32_t oled_clear_addr = find_oled_clear_vram_addr(fw);
    CHECK(oled_clear_addr != 0U);
    uint32_t warn_clear_calls = 0U;
    bool track_warn_clears = false;
    b.core().add_code_hook(oled_clear_addr, [&](uint32_t) {
        if (track_warn_clears) ++warn_clear_calls;
    });

    b.button_press(MpkButton::NOTE_REPEAT, 25.0);

    // Select PAD 1 (1-bar) via 700 ms Tier 1 long press -> segs=1 {0, 127}, unmuted!
    b.set_pad_pressure(0U, 0.75f);
    b.step_ms(700.0);
    b.set_pad_adc(0U, 0U);
    b.step_ms(25.0);
    CHECK(is_looper_bottom_bar_vram(b.oled_ram_framebuffer(), 1U));

    // Short tap (< 650 ms) on PAD 1 -> mutes AND selects (Ch 2 silent); short tap again -> unmutes!
    b.pad_strike(0U, 0.75f, 35.0, 25.0);
    cap.clear();
    b.step_ms(1100.0);
    CHECK(filter_note_ons(cap.sam, 1U).empty());
    b.pad_strike(0U, 0.75f, 35.0, 25.0);
    cap.clear();
    b.step_ms(1100.0);
    CHECK(!filter_note_ons(cap.sam, 1U).empty());

    // Select PAD 2 (2-bar) via 700 ms Tier 1 long press -> segs=2 {0, 64, 127}, unmuted!
    b.set_pad_pressure(1U, 0.75f);
    b.step_ms(700.0);
    b.set_pad_adc(1U, 0U);
    b.step_ms(25.0);
    CHECK(is_looper_bottom_bar_vram(b.oled_ram_framebuffer(), 2U));

    // Select PAD 3 (3-bar) via 700 ms Tier 1 long press -> segs=3 {0, 42, 85, 127}, unmuted!
    b.set_pad_pressure(2U, 0.75f);
    b.step_ms(700.0);
    b.set_pad_adc(2U, 0U);
    b.step_ms(25.0);
    CHECK(is_looper_bottom_bar_vram(b.oled_ram_framebuffer(), 3U));

    // Tier 2 (2.0 s) on PAD 2 -> DELETE warning OLED, zero clear calls during smooth bar growth, abort on release!
    b.set_pad_pressure(1U, 0.75f);
    b.step_ms(2120.0);
    const auto warn_fb_0 = b.oled_ram_framebuffer();
    CHECK(is_looper_delete_warn_vram(warn_fb_0));
    const int warn_lit_0 = popcount_bytes(warn_fb_0.data(), warn_fb_0.size());
    warn_clear_calls = 0U;
    track_warn_clears = true;
    b.step_ms(600.0);  // ~2.72 s total -> bar grows strictly without clearing VRAM
    track_warn_clears = false;
    const auto warn_fb_1 = b.oled_ram_framebuffer();
    CHECK(is_looper_delete_warn_vram(warn_fb_1));
    CHECK(warn_clear_calls == 0U);
    CHECK(popcount_bytes(warn_fb_1.data(), warn_fb_1.size()) > warn_lit_0);
    // Release at ~2.72 s -> ABORTS delete, returns to 2-bar Selected view, PAD 2 still plays!
    b.set_pad_adc(1U, 0U);
    b.step_ms(30.0);
    CHECK(is_looper_bottom_bar_vram(b.oled_ram_framebuffer(), 2U));
    cap.clear();
    b.step_ms(2100.0);
    CHECK(!filter_note_ons(cap.sam, 2U).empty());

    // Tier 3 (4.0 s total hold) on PAD 2 -> deletes Loop 2, PAD 2 LED -> 0, Ch 3 silent!
    b.set_pad_pressure(1U, 0.75f);
    b.step_ms(4150.0);
    b.set_pad_adc(1U, 0U);
    b.step_ms(30.0);
    CHECK(b.led_level(pad_led_index(1U)) == 0);
    cap.clear();
    b.step_ms(2100.0);
    CHECK(filter_note_ons(cap.sam, 2U).empty());

    // Delete PAD 1 & PAD 3 via 4.0 s hold -> all slots empty & 100% memory reclaimed
    b.set_pad_pressure(0U, 0.75f);
    b.step_ms(4150.0);
    b.set_pad_adc(0U, 0U);
    b.step_ms(30.0);
    b.set_pad_pressure(2U, 0.75f);
    b.step_ms(4150.0);
    b.set_pad_adc(2U, 0U);
    b.step_ms(30.0);
    for (uint8_t p = 0U; p < 3U; ++p) {
        CHECK(b.led_level(pad_led_index(p)) == 0);
    }
    CHECK(is_looper_metro_overview_vram(b.oled_ram_framebuffer()));  // Back to Overview!
    b.button_release(MpkButton::NOTE_REPEAT, 15.0);

    b.core().clear_code_hooks();
    cap.assert_protocol_invariants(b);
    tu::assert_app_runtime_flash_safety(b, fw);
}

// ============================================================================
// CUJ-35: Unified CC 7 = 100 Headroom & DRUMS Focus Per-Channel 6-FX + Loop Capture
// ============================================================================
void test_cuj35_unified_cc7_100_and_drums_per_channel_fx(const MpkFirmwareImage& fw) {
    MpkPlayBoard b(fw, true);
    TimedCapture cap;
    cap.attach(b);
    b.boot();

    // 1) Boot Live Ch 1 & Ch 10 CC 7 == 100 (0x64)
    const auto boot_ch1_cc7 = filter_ccs(cap.sam, 0U, 7U);
    const auto boot_ch10_cc7 = filter_ccs(cap.sam, 9U, 7U);
    CHECK(!boot_ch1_cc7.empty() && boot_ch1_cc7.back().val == 100U);
    CHECK(!boot_ch10_cc7.empty() && boot_ch10_cc7.back().val == 100U);

    b.button_tap(MpkButton::INTERNAL_SOUNDS);
    set_bpm_via_tap_encoder(b, 240U);  // 1 bar = 1000 ms

    // Record Loop 1 (Melodic, PAD 1 -> Ch 2) -> verify CC 7 == 100 on SAM & USB, adjustable 0..127
    {
        const auto rs = arm_slot_and_enter_recording(b, cap, 0U);
        b.step_ms(80.0);
        b.key_tap(12U, 100U, 40.0);
        const double el = ticks_to_ms(b.tick_count() - rs.rec_start_tick);
        if (el < 720.0) b.step_ms(720.0 - el);
        cap.clear();
        b.button_tap(MpkButton::NOTE_REPEAT, 18.0, 20.0);
        const auto l1_cc7_sam = filter_ccs(cap.sam, 1U, 7U);
        const auto l1_cc7_usb = filter_ccs(cap.usb, 1U, 7U);
        CHECK(!l1_cc7_sam.empty() && l1_cc7_sam.back().val == 100U);
        CHECK(!l1_cc7_usb.empty() && l1_cc7_usb.back().val == 100U);
    }

    // Adjust Loop 1 volume up to 127 and down to 0 via Encoder
    b.button_press(MpkButton::NOTE_REPEAT, 15.0);
    b.set_pad_pressure(0U, 0.75f);
    b.step_ms(700.0);
    b.set_pad_adc(0U, 0U);
    b.step_ms(25.0);
    cap.clear();
    b.encoder_turn(8, 15.0);  // 100 + 32 -> clamped 127
    CHECK(!filter_ccs(cap.sam, 1U, 7U).empty() && filter_ccs(cap.sam, 1U, 7U).back().val == 127U);
    CHECK(!filter_ccs(cap.usb, 1U, 7U).empty() && filter_ccs(cap.usb, 1U, 7U).back().val == 127U);
    cap.clear();
    b.encoder_turn(-35, 15.0);  // 127 - 140 -> clamped 0
    CHECK(!filter_ccs(cap.sam, 1U, 7U).empty() && filter_ccs(cap.sam, 1U, 7U).back().val == 0U);
    CHECK(!filter_ccs(cap.usb, 1U, 7U).empty() && filter_ccs(cap.usb, 1U, 7U).back().val == 0U);
    b.button_release(MpkButton::NOTE_REPEAT, 15.0);

    // 2) Edit all 6 Keys FX in KEYS focus -> emits Ch 1 (0xB0) only, ZERO Ch 10 (0xB9)
    static constexpr std::array<uint8_t, 6> kFxCCs = {74U, 71U, 91U, 93U, 73U, 72U};
    CHECK(b.live_mode() == 0U);
    CHECK(b.led_level(LED_KNOB_BANK_A) == 32);
    cap.clear();
    b.sweep_knob(0U, 0.86f);
    b.sweep_knob(1U, 0.22f);
    b.sweep_knob(2U, 0.78f);
    b.sweep_knob(3U, 0.30f);
    b.button_tap(MpkButton::KNOB_BANK);
    CHECK(b.led_level(LED_KNOB_BANK_B) == 32);
    b.sweep_knob(0U, 0.82f);
    b.sweep_knob(1U, 0.24f);
    for (uint8_t i = 0U; i < 6U; ++i) {
        CHECK(!filter_ccs(cap.sam, 0U, kFxCCs[i]).empty());
        CHECK(!filter_ccs(cap.usb, 0U, kFxCCs[i]).empty());
        CHECK(filter_ccs(cap.sam, 9U, kFxCCs[i]).empty());
        CHECK(filter_ccs(cap.usb, 9U, kFxCCs[i]).empty());
    }

    std::array<uint8_t, 6> keys_fx{};
    for (uint8_t i = 0U; i < 6U; ++i) {
        keys_fx[i] = static_cast<uint8_t>(tu::read_sram_u16(b, 0x2000'3C4AU + i * 4U) & 0x7FU);
    }
    CHECK(keys_fx[0] > 95U && keys_fx[1] < 40U && keys_fx[2] > 85U &&
          keys_fx[3] > 20U && keys_fx[3] < 55U && keys_fx[4] > 90U && keys_fx[5] < 45U);

    // 3) Switch to DRUMS focus -> independent soft-takeover & Ch 10 (0xB9) 6-FX editing!
    b.button_tap(MpkButton::KNOB_BANK);  // Back to Bank A
    CHECK(b.led_level(LED_KNOB_BANK_A) == 32);
    b.button_tap(MpkButton::DRUMS);
    b.step_ms(20.0);
    CHECK(b.live_mode() == 1U);

    // Soft-takeover check: K1 pot is at ~0.82 (> Drum Filter default 64 -> locked "<-").
    // Nudging K1 UP to 0.92 (away from 64) must NOT unlock or emit Ch 10 CC 74!
    cap.clear();
    b.set_knob(0U, 0.92f, 20.0);
    CHECK(filter_ccs(cap.sam, 9U, 74U).empty());
    CHECK(filter_ccs(cap.usb, 9U, 74U).empty());
    CHECK(filter_ccs(cap.sam, 0U, 74U).empty());

    // Now sweep all 6 Drum FX knobs across their targets to distinct custom values!
    cap.clear();
    b.sweep_knob(0U, 0.16f);  // Drum Filter ~20
    b.sweep_knob(1U, 0.88f);  // Drum Reso   ~111
    b.sweep_knob(2U, 0.14f);  // Drum Reverb ~17
    b.sweep_knob(3U, 0.84f);  // Drum Chorus ~106
    b.button_tap(MpkButton::KNOB_BANK);  // Bank B
    CHECK(b.led_level(LED_KNOB_BANK_B) == 32);
    b.sweep_knob(0U, 0.18f);  // Drum Attack  ~22
    b.sweep_knob(1U, 0.86f);  // Drum Release ~109

    std::array<uint8_t, 6> drum_fx{};
    for (uint8_t i = 0U; i < 6U; ++i) {
        const auto s_cc = filter_ccs(cap.sam, 9U, kFxCCs[i]);
        const auto u_cc = filter_ccs(cap.usb, 9U, kFxCCs[i]);
        CHECK(!s_cc.empty());
        CHECK(!u_cc.empty());
        CHECK(s_cc.back().val == u_cc.back().val);
        drum_fx[i] = s_cc.back().val;
        // Must NEVER clobber Ch 1 (Keys) FX!
        CHECK(filter_ccs(cap.sam, 0U, kFxCCs[i]).empty());
        CHECK(filter_ccs(cap.usb, 0U, kFxCCs[i]).empty());
        CHECK(std::abs(static_cast<int>(drum_fx[i]) - static_cast<int>(keys_fx[i])) >= 40);
    }
    // Verify Keys FX SRAM untouched!
    for (uint8_t i = 0U; i < 6U; ++i) {
        const uint8_t cur_k = static_cast<uint8_t>(tu::read_sram_u16(b, 0x2000'3C4AU + i * 4U) & 0x7FU);
        CHECK(cur_k == keys_fx[i]);
    }

    // Bank B K3/K4 (EQ LOW / EQ HIGH) remain global master EQ (NRPN 3700H / 3703H) even in DRUMS focus!
    cap.clear();
    b.sweep_knob(2U, 0.72f);  // EQ LOW  -> CC 99=0x37, CC 98=0x00, CC 6
    b.sweep_knob(3U, 0.68f);  // EQ HIGH -> CC 99=0x37, CC 98=0x03, CC 6
    CHECK(has_exact_msg(cap.sam, {0xB0U, 99U, 0x37U}));
    CHECK(has_exact_msg(cap.sam, {0xB0U, 98U, 0x00U}));
    CHECK(has_exact_msg(cap.sam, {0xB0U, 98U, 0x03U}));

    // 4) Record Drum Loop 2 (PAD 2 -> Ch 3) in DRUMS focus -> snapshots custom drum_fx[0..5] & CC 7 = 100!
    {
        const auto rs = arm_slot_and_enter_recording(b, cap, 1U);
        b.step_ms(80.0);
        b.key_tap(0U, 105U, 40.0);  // Drum key 0 = Kick 36 on Ch 10
        const double el = ticks_to_ms(b.tick_count() - rs.rec_start_tick);
        if (el < 720.0) b.step_ms(720.0 - el);
        cap.clear();
        b.button_tap(MpkButton::NOTE_REPEAT, 18.0, 20.0);

        CHECK(has_exact_msg(cap.sam, make_gs_part_mode_sysex(2U, true)));
        CHECK(has_exact_msg(cap.sam, {0xB2U, 7U, 100U}));
        CHECK(has_exact_msg(cap.usb, {0xB2U, 7U, 100U}));
        for (uint8_t i = 0U; i < 6U; ++i) {
            CHECK(has_exact_msg(cap.sam, {0xB2U, kFxCCs[i], drum_fx[i]}));
            CHECK(has_exact_msg(cap.usb, {0xB2U, kFxCCs[i], drum_fx[i]}));
        }
    }

    // 5) Switch back to KEYS focus -> Keys soft-takeover protects Keys FX, Melodic Loop 3 captures keys_fx[0..5]!
    b.button_tap(MpkButton::KNOB_BANK);  // Bank A
    b.button_tap(MpkButton::KEYS);
    b.step_ms(20.0);
    CHECK(b.live_mode() == 0U);

    // K1 pot is at ~0.18 (< Keys Filter ~108 -> locked "->"). Nudging K1 DOWN to 0.10 must NOT emit Ch 1 CC 74!
    cap.clear();
    b.set_knob(0U, 0.10f, 20.0);
    CHECK(filter_ccs(cap.sam, 0U, 74U).empty());
    CHECK(static_cast<uint8_t>(tu::read_sram_u16(b, 0x2000'3C4AU) & 0x7FU) == keys_fx[0]);

    // Record Melodic Loop 3 (PAD 3 -> Ch 4) -> captures untouched keys_fx[0..5] & CC 7 = 100!
    {
        const auto rs = arm_slot_and_enter_recording(b, cap, 2U);
        b.step_ms(80.0);
        b.key_tap(16U, 100U, 40.0);
        const double el = ticks_to_ms(b.tick_count() - rs.rec_start_tick);
        if (el < 720.0) b.step_ms(720.0 - el);
        cap.clear();
        b.button_tap(MpkButton::NOTE_REPEAT, 18.0, 20.0);

        CHECK(has_exact_msg(cap.sam, make_gs_part_mode_sysex(3U, false)));
        CHECK(has_exact_msg(cap.sam, {0xB3U, 7U, 100U}));
        CHECK(has_exact_msg(cap.usb, {0xB3U, 7U, 100U}));
        for (uint8_t i = 0U; i < 6U; ++i) {
            CHECK(has_exact_msg(cap.sam, {0xB3U, kFxCCs[i], keys_fx[i]}));
            CHECK(has_exact_msg(cap.usb, {0xB3U, kFxCCs[i], keys_fx[i]}));
        }
    }

    // 6) INTERNAL SOUNDS OFF -> ON resyncs BOTH live Ch 10 custom drum_fx AND Drum Loop 2 Ch 3 custom FX!
    b.button_tap(MpkButton::INTERNAL_SOUNDS, 40.0, 25.0);  // C -> A (OFF)
    CHECK(b.amp_muted());
    cap.clear();
    b.button_tap(MpkButton::INTERNAL_SOUNDS, 40.0, 25.0);  // A -> C (ON)
    CHECK(!b.amp_muted());
    b.step_ms(200.0);  // Allow staggered SAM loop resync to finish
    for (uint8_t i = 0U; i < 6U; ++i) {
        CHECK(has_exact_msg(cap.sam, {0xB9U, kFxCCs[i], drum_fx[i]}));  // Live Ch 10 resynced!
        CHECK(has_exact_msg(cap.sam, {0xB2U, kFxCCs[i], drum_fx[i]}));  // Drum Loop 2 Ch 3 resynced!
        CHECK(has_exact_msg(cap.sam, {0xB3U, kFxCCs[i], keys_fx[i]}));  // Melodic Loop 3 Ch 4 resynced!
    }

    cap.assert_protocol_invariants(b);
    tu::assert_app_runtime_flash_safety(b, fw);
}

// ============================================================================
// CUJ-36: Drums Note Repeat Live Pad Pressure Velocity (Dynamic Pressure Sweep)
// ============================================================================
void test_cuj36_drums_nr_live_pad_pressure_velocity(const MpkFirmwareImage& fw) {
    std::vector<std::string> failures;

    MpkPlayBoard b(fw, true);
    TimedCapture cap;
    cap.attach(b);
    b.boot();

    // 1) Enable INTERNAL SOUNDS (State C), ensure RAM_FULL_LEVEL_ACTIVE == 0 & NORM pad curve (boot default)
    b.button_tap(MpkButton::INTERNAL_SOUNDS, 40.0, 20.0);
    CHECK(!b.amp_muted());
    CHECK(b.led_level(LED_INTERNAL_SOUNDS) == 32);
    CHECK(tu::read_sram_u16(b, 0x2000'3DE8U) == 120U);
    CHECK(b.read_sram_u8(0x2000'3FF9U) == 0U);  // RAM_FULL_LEVEL_ACTIVE == 0
    CHECK(b.led_level(LED_FULL_LEVEL) == 4);

    // 2) Enable Drums Note Repeat (1/16 = 125 ms, straight 50% swing), then switch back to KEYS mode
    //    so physical PAD 1..8 play Ch 10 Drums with Note Repeat ON.
    b.button_tap(MpkButton::DRUMS);
    b.step_ms(20.0);
    CHECK(b.live_mode() == 1U);

    b.button_press(MpkButton::ARP, 15.0);
    b.key_tap(4U, 80U, 25.0);   // [E3 :: 1/16] = 125 ms at 120 BPM
    b.key_tap(19U, 80U, 25.0);  // [G4 :: SWING 50%]
    b.button_release(MpkButton::ARP, 15.0);
    CHECK(b.read_sram_u8(0x2000'3FFAU) == 0U);

    b.button_tap(MpkButton::ARP);
    CHECK(b.read_sram_u8(0x2000'3FFAU) == 1U);  // RAM_NR_ACTIVE == 1
    CHECK(b.led_level(LED_ARP) == 32);

    b.button_tap(MpkButton::KEYS);
    b.step_ms(20.0);
    CHECK(b.live_mode() == 0U);
    CHECK(b.read_sram_u8(0x2000'3FFAU) == 1U);

    auto filter_kick = [](const std::vector<TimedMsg>& stream, uint64_t min_tick, uint64_t max_tick) {
        std::vector<NoteEv> out;
        for (const auto& ev : filter_note_ons(stream, 9U)) {
            if (ev.note == 36U && ev.tick >= min_tick && ev.tick <= max_tick) {
                out.push_back(ev);
            }
        }
        return out;
    };

    auto format_vels = [](const std::vector<NoteEv>& evs) {
        std::ostringstream oss;
        oss << "[";
        for (size_t i = 0U; i < evs.size(); ++i) {
            if (i > 0U) oss << ", ";
            oss << static_cast<int>(evs[i].vel);
        }
        oss << "]";
        return oss.str();
    };

    // 3) Dynamic Pressure Sweep while continuously holding PAD 1 (Ch 10, Kick MIDI 36)
    cap.clear();

    // Phase 1: Press & hold PAD 1 at low pressure (0.22) for 320 ms (2+ NR hits)
    const uint64_t t_low_start = b.tick_count();
    b.set_pad_pressure(0U, 0.22f);
    b.step_ms(320.0);
    const uint64_t t_low_end = b.tick_count();

    // Phase 2: Without releasing, increase to high pressure (0.92) for 320 ms (15 ms ADC settle + 305 ms window)
    b.set_pad_pressure(0U, 0.92f);
    b.step_ms(15.0);
    const uint64_t t_high_start = b.tick_count();
    b.step_ms(305.0);
    const uint64_t t_high_end = b.tick_count();

    // Phase 3: Without releasing, lower back to light pressure (0.25) for 320 ms (15 ms ADC settle + 305 ms window)
    b.set_pad_pressure(0U, 0.25f);
    b.step_ms(15.0);
    const uint64_t t_low2_start = b.tick_count();
    b.step_ms(305.0);
    const uint64_t t_low2_end = b.tick_count();

    // Phase 4: Very light hold just above release (adc = 350 > 200) for 200 ms after 15 ms settle
    //          Verify velocity stays in [1, 40] (zero unsigned wraparound spike to 127, zero vel == 0)
    const uint64_t t_vlight_raw_start = b.tick_count();
    b.set_pad_adc(0U, 350U);
    b.step_ms(15.0);
    const uint64_t t_vlight_start = b.tick_count();
    b.step_ms(200.0);
    const uint64_t t_vlight_end = b.tick_count();

    // Release PAD 1
    b.set_pad_adc(0U, 0U);
    b.step_ms(40.0);

    // 4) Assertions on BOTH SAM2635 and USB MIDI (collect all failures cleanly)
    auto verify_sweep = [&](const char* bus_name, const std::vector<TimedMsg>& stream) {
        const auto ev_low = filter_kick(stream, t_low_start, t_low_end);
        const auto ev_high = filter_kick(stream, t_high_start, t_high_end);
        const auto ev_low2 = filter_kick(stream, t_low2_start, t_low2_end);
        const auto ev_vlight_raw = filter_kick(stream, t_vlight_raw_start, t_vlight_end);
        const auto ev_vlight = filter_kick(stream, t_vlight_start, t_vlight_end);

        if (ev_low.size() < 2U) {
            std::ostringstream oss;
            oss << bus_name << " low(0.22): expected >= 2 Ch10 Note 36 hits, got "
                << ev_low.size() << " vels=" << format_vels(ev_low);
            failures.push_back(oss.str());
        }
        if (ev_high.size() < 2U) {
            std::ostringstream oss;
            oss << bus_name << " high(0.92): expected >= 2 Ch10 Note 36 hits, got "
                << ev_high.size() << " vels=" << format_vels(ev_high);
            failures.push_back(oss.str());
        }
        if (ev_low2.size() < 2U) {
            std::ostringstream oss;
            oss << bus_name << " low2(0.25): expected >= 2 Ch10 Note 36 hits, got "
                << ev_low2.size() << " vels=" << format_vels(ev_low2);
            failures.push_back(oss.str());
        }
        if (ev_vlight.empty()) {
            std::ostringstream oss;
            oss << bus_name << " vlight(adc=350): expected >= 1 Ch10 Note 36 hit while held above release threshold, got 0";
            failures.push_back(oss.str());
        }

        uint8_t v_low_max = 0U;
        for (const auto& ev : ev_low) {
            v_low_max = std::max(v_low_max, ev.vel);
        }
        uint8_t v_high_min = 127U;
        uint8_t v_high_max = 0U;
        for (const auto& ev : ev_high) {
            v_high_min = std::min(v_high_min, ev.vel);
            v_high_max = std::max(v_high_max, ev.vel);
        }
        uint8_t v_low2_max = 0U;
        for (const auto& ev : ev_low2) {
            v_low2_max = std::max(v_low2_max, ev.vel);
        }

        if (!ev_low.empty() && v_low_max > 45U) {
            std::ostringstream oss;
            oss << bus_name << " low(0.22): expected v_low <= 45, got vels=" << format_vels(ev_low);
            failures.push_back(oss.str());
        }
        if (!ev_high.empty() && v_high_min < 95U) {
            std::ostringstream oss;
            oss << bus_name << " high(0.92): expected v_high >= 95, got vels=" << format_vels(ev_high)
                << " (low=" << format_vels(ev_low) << ")";
            failures.push_back(oss.str());
        }
        if (!ev_low.empty() && !ev_high.empty() &&
            static_cast<int>(v_high_min) < static_cast<int>(v_low_max) + 40) {
            std::ostringstream oss;
            oss << bus_name << " low->high delta: expected v_high >= v_low + 40, got v_low="
                << format_vels(ev_low) << ", v_high=" << format_vels(ev_high);
            failures.push_back(oss.str());
        }
        if (!ev_low2.empty() && v_low2_max > 50U) {
            std::ostringstream oss;
            oss << bus_name << " low2(0.25): expected v_low2 <= 50, got vels=" << format_vels(ev_low2)
                << " (high=" << format_vels(ev_high) << ")";
            failures.push_back(oss.str());
        }
        if (!ev_high.empty() && !ev_low2.empty() &&
            static_cast<int>(v_low2_max) > static_cast<int>(v_high_min) - 40) {
            std::ostringstream oss;
            oss << bus_name << " high->low2 delta: expected v_low2 <= v_high - 40, got v_high="
                << format_vels(ev_high) << ", v_low2=" << format_vels(ev_low2);
            failures.push_back(oss.str());
        }

        for (const auto& ev : ev_vlight_raw) {
            if (ev.vel >= 120U) {
                std::ostringstream oss;
                oss << bus_name << " vlight(adc=350): detected wraparound spike vel="
                    << static_cast<int>(ev.vel) << " in " << format_vels(ev_vlight_raw);
                failures.push_back(oss.str());
                break;
            }
        }
        for (const auto& ev : ev_vlight) {
            if (ev.vel < 1U || ev.vel > 40U) {
                std::ostringstream oss;
                oss << bus_name << " vlight(adc=350): expected 1 <= vel <= 40, got vels="
                    << format_vels(ev_vlight);
                failures.push_back(oss.str());
                break;
            }
        }
        (void)v_high_max;
    };

    verify_sweep("SAM2635", cap.sam);
    verify_sweep("USB MIDI", cap.usb);

    // 5) With FULL LEVEL ON: holding PAD 1 at 0.22 -> 0.92 keeps every NR hit locked at 127!
    b.button_tap(MpkButton::FULL_LEVEL);
    b.step_ms(20.0);
    CHECK(b.read_sram_u8(0x2000'3FF9U) == 1U);  // RAM_FULL_LEVEL_ACTIVE == 1
    CHECK(b.led_level(LED_FULL_LEVEL) == 32);

    cap.clear();
    const uint64_t t_fl_start = b.tick_count();
    b.set_pad_pressure(0U, 0.22f);
    b.step_ms(320.0);
    b.set_pad_pressure(0U, 0.92f);
    b.step_ms(320.0);
    const uint64_t t_fl_end = b.tick_count();
    b.set_pad_adc(0U, 0U);
    b.step_ms(40.0);

    auto verify_full_level = [&](const char* bus_name, const std::vector<TimedMsg>& stream) {
        const auto evs = filter_kick(stream, t_fl_start, t_fl_end);
        if (evs.size() < 4U) {
            std::ostringstream oss;
            oss << bus_name << " FULL LEVEL sweep(0.22->0.92): expected >= 4 hits, got "
                << evs.size() << " vels=" << format_vels(evs);
            failures.push_back(oss.str());
            return;
        }
        for (const auto& ev : evs) {
            if (ev.vel != 127U) {
                std::ostringstream oss;
                oss << bus_name << " FULL LEVEL sweep(0.22->0.92): expected all hits == 127, got vels="
                    << format_vels(evs);
                failures.push_back(oss.str());
                break;
            }
        }
    };

    verify_full_level("SAM2635", cap.sam);
    verify_full_level("USB MIDI", cap.usb);

    // 6) Recording sub-case: turn FULL LEVEL OFF, record a 1-bar Drum loop on PAD 2 (Ch 3)
    //    while holding PAD 1 under Drums NR and sweeping pressure 0.22 -> 0.92; confirm Loop 2
    //    captures & replays BOTH low (<= 45) and high (>= 95) velocities on SAM2635 & USB MIDI!
    b.button_tap(MpkButton::FULL_LEVEL);
    b.step_ms(20.0);
    CHECK(b.read_sram_u8(0x2000'3FF9U) == 0U);
    CHECK(b.led_level(LED_FULL_LEVEL) == 4);

    {
        cap.clear();
        const auto rs = arm_slot_and_enter_recording(b, cap, 1U);  // PAD 2 -> Loop 2 (Ch 3, ch=2)
        b.step_ms(60.0);
        b.set_pad_pressure(0U, 0.22f);
        b.step_ms(450.0);
        b.set_pad_pressure(0U, 0.92f);
        b.step_ms(450.0);
        b.set_pad_adc(0U, 0U);
        b.step_ms(40.0);

        const double el = ticks_to_ms(b.tick_count() - rs.rec_start_tick);
        if (el < 1250.0) b.step_ms(1250.0 - el);  // >= 0.5 bar (1000 ms @ 120 BPM) -> pads to 1 full bar
        cap.clear();
        b.button_tap(MpkButton::NOTE_REPEAT, 18.0, 20.0);
        CHECK(has_exact_msg(cap.sam, make_gs_part_mode_sysex(2U, true)));

        // Capture full 1-bar playback cycle (2000 ms @ 120 BPM) on Loop 2 (Ch 3, ch=2)
        cap.clear();
        b.step_ms(2200.0);

        auto verify_loop_playback = [&](const char* bus_name, const std::vector<TimedMsg>& stream) {
            std::vector<NoteEv> kicks;
            for (const auto& ev : filter_note_ons(stream, 2U)) {
                if (ev.note == 36U) kicks.push_back(ev);
            }
            if (kicks.size() < 4U) {
                std::ostringstream oss;
                oss << bus_name << " Loop2(Ch3) NR dynamic rec playback: expected >= 4 Kick hits, got "
                    << kicks.size() << " vels=" << format_vels(kicks);
                failures.push_back(oss.str());
                return;
            }
            uint8_t vmin = 127U;
            uint8_t vmax = 0U;
            for (const auto& ev : kicks) {
                vmin = std::min(vmin, ev.vel);
                vmax = std::max(vmax, ev.vel);
            }
            if (vmin > 45U || vmax < 95U) {
                std::ostringstream oss;
                oss << bus_name << " Loop2(Ch3) NR dynamic rec playback: expected min<=45 & max>=95, got min="
                    << static_cast<int>(vmin) << ", max=" << static_cast<int>(vmax)
                    << " vels=" << format_vels(kicks);
                failures.push_back(oss.str());
            }
        };
        verify_loop_playback("SAM2635", cap.sam);
        verify_loop_playback("USB MIDI", cap.usb);
    }

    cap.assert_protocol_invariants(b);
    tu::assert_app_runtime_flash_safety(b, fw);

    if (!failures.empty()) {
        std::ostringstream oss;
        oss << "CUJ-36 (Drums NR live pad pressure velocity) FAILED (" << failures.size() << " issue(s)):";
        for (const auto& f : failures) oss << "\n  - " << f;
        throw tu::AssertFailure(oss.str());
    }
}

// ============================================================================
// CUJ-37: Chord Pad Clean Triad — Zero Aftertouch / CC 1 & Normal Joystick Y
// ============================================================================
void test_cuj37_chord_pad_no_aftertouch_and_normal_joystick(const MpkFirmwareImage& fw) {
    MpkPlayBoard b(fw, true);
    TimedCapture cap;
    cap.attach(b);
    b.boot();

    // 1) Enable INTERNAL SOUNDS (State C) and switch to DRUMS mode (Chord Pads -> Ch 1)
    b.button_tap(MpkButton::INTERNAL_SOUNDS, 40.0, 20.0);
    CHECK(!b.amp_muted());
    b.button_tap(MpkButton::DRUMS);
    b.step_ms(20.0);
    CHECK(b.live_mode() == 1U);

    // 2) Crisp chord stab (120 ms) + sustained pressure squeeze (0.22 -> 0.92 -> 0.20 -> 0.95 -> release):
    //    MUST emit clean 3-note triad [48, 52, 55] on Ch 1 (SAM2635 + USB MIDI) with ZERO 0xD0 and ZERO CC 1!
    for (int pass = 0; pass < 2; ++pass) {
        cap.clear();
        if (pass == 0) {
            b.set_pad_pressure(0U, 0.85f);
            b.step_ms(120.0);
        } else {
            b.set_pad_pressure(0U, 0.22f);
            b.step_ms(320.0);
            b.set_pad_pressure(0U, 0.92f);
            b.step_ms(180.0);
            b.set_pad_adc(0U, 400U);
            b.step_ms(120.0);
            b.set_pad_pressure(0U, 0.95f);
            b.step_ms(140.0);
        }
        b.set_pad_adc(0U, 0U);
        b.step_ms(40.0);

        const std::set<uint8_t> exp = {48U, 52U, 55U};
        for (const auto* stream : {&cap.sam, &cap.usb}) {
            std::set<uint8_t> ons, offs;
            for (const auto& e : filter_note_ons(*stream, 0U)) ons.insert(e.note);
            for (const auto& e : filter_note_offs(*stream, 0U)) offs.insert(e.note);
            CHECK(ons == exp && offs == exp);
            for (uint8_t ch = 0U; ch < 16U; ++ch) {
                CHECK(filter_ch_at(*stream, ch).empty());
                CHECK(filter_ccs(*stream, ch, 1U).empty());
            }
        }
    }

    // 3) FULL LEVEL ON + sustained Chord Pad squeeze: notes velocity == 127, still ZERO 0xD0 / ZERO CC 1!
    b.button_tap(MpkButton::FULL_LEVEL);
    b.step_ms(20.0);
    CHECK(b.read_sram_u8(0x2000'3FF9U) == 1U);
    cap.clear();
    b.set_pad_pressure(0U, 0.25f);
    b.step_ms(340.0);
    b.set_pad_pressure(0U, 0.95f);
    b.step_ms(120.0);
    b.set_pad_adc(0U, 0U);
    b.step_ms(30.0);
    {
        for (const auto* stream : {&cap.sam, &cap.usb}) {
            const auto ons = filter_note_ons(*stream, 0U);
            CHECK(ons.size() == 3U);
            for (const auto& ev : ons) CHECK(ev.vel == 127U);
            CHECK(filter_ch_at(*stream, 0U).empty());
            CHECK(filter_ccs(*stream, 0U, 1U).empty());
        }
    }
    b.button_tap(MpkButton::FULL_LEVEL);
    b.step_ms(20.0);
    CHECK(b.read_sram_u8(0x2000'3FF9U) == 0U);

    // 4) Joystick Y works completely normally (stock Mod Wheel CC 1 UP & center-return reset to 0 on BOTH SAM & USB,
    //    even while holding a squeezed Chord Pad)!
    b.set_pad_pressure(0U, 0.92f);
    b.step_ms(320.0);
    cap.clear();
    b.set_joystick(0.90f, 0.0f, 40.0);  // Joy Y UP -> Mod Wheel CC 1 > 90 on SAM + USB
    {
        const auto sam_cc1 = filter_ccs(cap.sam, 0U, 1U);
        const auto usb_cc1 = filter_ccs(cap.usb, 0U, 1U);
        CHECK(!sam_cc1.empty() && sam_cc1.back().val >= 90U);
        CHECK(!usb_cc1.empty() && usb_cc1.back().val >= 90U);
        CHECK(filter_ch_at(cap.sam, 0U).empty());
        CHECK(filter_ch_at(cap.usb, 0U).empty());
    }
    cap.clear();
    b.set_joystick(0.0f, 0.0f, 40.0);   // Joy Y center return -> CC 1 == 0 & CC 11 == 127 on BOTH SAM + USB!
    {
        const auto sam_cc1 = filter_ccs(cap.sam, 0U, 1U);
        const auto usb_cc1 = filter_ccs(cap.usb, 0U, 1U);
        const auto sam_cc11 = filter_ccs(cap.sam, 0U, 11U);
        const auto usb_cc11 = filter_ccs(cap.usb, 0U, 11U);
        CHECK(!sam_cc1.empty() && sam_cc1.back().val == 0U);
        CHECK(!usb_cc1.empty() && usb_cc1.back().val == 0U);
        CHECK(!sam_cc11.empty() && sam_cc11.back().val == 127U);
        CHECK(!usb_cc11.empty() && usb_cc11.back().val == 127U);
        CHECK(filter_ch_at(cap.sam, 0U).empty());
        CHECK(filter_ch_at(cap.usb, 0U).empty());
    }
    b.set_pad_adc(0U, 0U);
    b.step_ms(30.0);

    cap.assert_protocol_invariants(b);
    tu::assert_app_runtime_flash_safety(b, fw);
}

// ============================================================================
// CUJ-38: Pre-Start Held Key, Chord Pad & Drum Pad Alignment at Recording Start
// ============================================================================
void test_cuj38_prestart_held_key_chord_drum_alignment(const MpkFirmwareImage& fw) {
    MpkPlayBoard b(fw, true);
    TimedCapture cap;
    cap.attach(b);
    b.boot();

    // Enable INTERNAL SOUNDS + Metronome ON (State B, 120 BPM = 500 ms/beat, 2000 ms/bar)
    // so Ch 16 Beat 1 downbeats (note 76, vel 120) give exact ground-truth Beat-1 timestamps on playback!
    b.button_tap(MpkButton::INTERNAL_SOUNDS, 750.0, 25.0);
    CHECK(!b.amp_muted());
    CHECK(tu::read_sram_u16(b, 0x2000'3DE8U) == 120U);

    // Helper: arm `slot`, wait for COUNT_IN Beat 1 downbeat, then advance to `pre_ms` BEFORE RECORDING Beat 1.
    auto arm_and_wait_pre_rec_beat1 = [&](uint8_t slot, double pre_ms) -> uint64_t {
        cap.clear();
        b.button_press(MpkButton::NOTE_REPEAT, 15.0);
        b.pad_strike(slot, 0.80f, 30.0, 20.0);
        b.button_release(MpkButton::NOTE_REPEAT, 15.0);

        // Wait for COUNT_IN VRAM
        double waited = 0.0;
        while (waited < 4000.0 && !is_fullscreen_count_in_vram(b.oled_ram_framebuffer())) {
            b.step_ms(5.0);
            waited += 5.0;
        }
        CHECK(is_fullscreen_count_in_vram(b.oled_ram_framebuffer()));

        // Locate COUNT_IN Beat 1 downbeat click (Ch 16, note 76, vel 120)
        uint64_t ci_db = 0ULL;
        const uint64_t now = b.tick_count();
        for (int tries = 0; tries < 10 && ci_db == 0ULL; ++tries) {
            const auto ons = filter_note_ons(cap.sam, 15U);
            for (auto it = ons.rbegin(); it != ons.rend(); ++it) {
                if (it->note == 76U && it->vel == 120U && it->tick + 6000ULL >= now) {
                    ci_db = it->tick;
                    break;
                }
            }
            if (ci_db == 0ULL) b.step_ms(5.0);
        }
        CHECK(ci_db != 0ULL);

        // Advance to (2000 - pre_ms) after count-in downbeat
        const double target_el = 2000.0 - pre_ms;
        const double cur_el = ticks_to_ms(b.tick_count() - ci_db);
        if (cur_el < target_el) {
            b.step_ms(target_el - cur_el);
        }
        CHECK(is_fullscreen_count_in_vram(b.oled_ram_framebuffer()));
        return ci_db;
    };

    auto wait_for_rec_start_downbeat = [&](uint64_t ci_db) -> uint64_t {
        uint64_t rec_db = 0ULL;
        double waited = 0.0;
        while (waited < 500.0 && rec_db == 0ULL) {
            b.step_ms(5.0);
            waited += 5.0;
            for (const auto& ev : filter_note_ons(cap.sam, 15U)) {
                if (ev.note == 76U && ev.vel == 120U && ev.tick > ci_db + 50000ULL) {
                    rec_db = ev.tick;
                    break;
                }
            }
        }
        CHECK(rec_db != 0ULL);
        b.step_ms(35.0);
        CHECK(is_fullscreen_recording_vram(b.oled_ram_framebuffer()));
        return rec_db;
    };

    // ---- (a) Piano key C3 pressed ~50 ms BEFORE Beat 1, held until Beat 3 -> Loop 1 (Ch 2) ----
    {
        const uint64_t ci_db = arm_and_wait_pre_rec_beat1(0U, 50.0);
        b.key_press(0U, 102U);  // C3 (MIDI 48) ~50 ms before COUNT_IN -> RECORDING
        const uint64_t rec_db = wait_for_rec_start_downbeat(ci_db);

        // Hold until Beat 3 (~1000 ms after Beat 1), then release
        const double el1 = ticks_to_ms(b.tick_count() - rec_db);
        if (el1 < 1000.0) b.step_ms(1000.0 - el1);
        b.key_release(0U);

        // Stop recording at ~1400 ms (>= 0.5 bar -> 1-bar loop = 2000 ms)
        const double el2 = ticks_to_ms(b.tick_count() - rec_db);
        if (el2 < 1400.0) b.step_ms(1400.0 - el2);
        b.button_tap(MpkButton::NOTE_REPEAT, 18.0, 20.0);

        // Audit next 2 bars on BOTH SAM2635 & USB MIDI: Ch 2 plays C3 right on Beat 1 & holds ~1000 ms!
        cap.clear();
        b.step_ms(4200.0);
        for (const auto* stream : {&cap.sam, &cap.usb}) {
            std::vector<uint64_t> metro_b1;
            for (const auto& ev : filter_note_ons(*stream, 15U)) {
                if (ev.note == 76U && ev.vel == 120U) metro_b1.push_back(ev.tick);
            }
            const auto ch2_on = filter_note_ons(*stream, 1U);
            const auto ch2_off = filter_note_offs(*stream, 1U);
            CHECK(metro_b1.size() >= 2U);
            CHECK(ch2_on.size() >= 2U);
            CHECK(ch2_off.size() >= 1U);

            // Find first Ch 2 C3 Note On aligned to a Metronome Beat 1 downbeat
            bool found_aligned = false;
            for (const auto& on : ch2_on) {
                CHECK(on.note == 48U);
                for (uint64_t mb1 : metro_b1) {
                    const double dt_ms = std::abs(ticks_to_ms(on.tick > mb1 ? on.tick - mb1 : mb1 - on.tick));
                    if (dt_ms <= 5.0) {
                        found_aligned = true;
                        // Verify matching Note Off duration is ~1000 ms (2 beats: 900..1100 ms)
                        bool found_dur = false;
                        for (const auto& off : ch2_off) {
                            if (off.note == 48U && off.tick > on.tick) {
                                const double dur_ms = ticks_to_ms(off.tick - on.tick);
                                CHECK(dur_ms >= 900.0 && dur_ms <= 1100.0);
                                found_dur = true;
                                break;
                            }
                        }
                        CHECK(found_dur);
                        break;
                    }
                }
                if (found_aligned) break;
            }
            CHECK(found_aligned);
        }
    }

    // ---- (b) Chord Pad PAD 1 (DRUMS mode, [48,52,55]) pressed ~55 ms BEFORE Beat 1, held to Beat 3 -> Loop 2 (Ch 3) ----
    {
        b.button_tap(MpkButton::DRUMS);
        b.step_ms(20.0);
        CHECK(b.live_mode() == 1U);

        const uint64_t ci_db = arm_and_wait_pre_rec_beat1(1U, 55.0);
        b.set_pad_pressure(0U, 0.80f);  // PAD 1 Major I [48, 52, 55] (past 20 ms FSR peak window before Beat 1!)
        const uint64_t rec_db = wait_for_rec_start_downbeat(ci_db);

        const double el1 = ticks_to_ms(b.tick_count() - rec_db);
        if (el1 < 1000.0) b.step_ms(1000.0 - el1);
        b.set_pad_adc(0U, 0U);

        const double el2 = ticks_to_ms(b.tick_count() - rec_db);
        if (el2 < 1400.0) b.step_ms(1400.0 - el2);
        b.button_tap(MpkButton::NOTE_REPEAT, 18.0, 20.0);

        cap.clear();
        b.step_ms(4200.0);
        const std::set<uint8_t> exp_triad = {48U, 52U, 55U};
        for (const auto* stream : {&cap.sam, &cap.usb}) {
            std::vector<uint64_t> metro_b1;
            for (const auto& ev : filter_note_ons(*stream, 15U)) {
                if (ev.note == 76U && ev.vel == 120U) metro_b1.push_back(ev.tick);
            }
            const auto ch3_on = filter_note_ons(*stream, 2U);
            const auto ch3_off = filter_note_offs(*stream, 2U);
            CHECK(!metro_b1.empty());

            bool matched_triad_at_b1 = false;
            for (uint64_t mb1 : metro_b1) {
                std::set<uint8_t> notes_at_b1;
                for (const auto& on : ch3_on) {
                    const double dt_ms = std::abs(ticks_to_ms(on.tick > mb1 ? on.tick - mb1 : mb1 - on.tick));
                    if (dt_ms <= 5.0) notes_at_b1.insert(on.note);
                }
                if (notes_at_b1 == exp_triad) {
                    matched_triad_at_b1 = true;
                    // Verify all 3 triad notes sustain ~2 beats (900..1100 ms)
                    for (uint8_t n : exp_triad) {
                        bool ok_off = false;
                        for (const auto& off : ch3_off) {
                            if (off.note == n && off.tick > mb1 + 10000ULL) {
                                const double dur_ms = ticks_to_ms(off.tick - mb1);
                                CHECK(dur_ms >= 900.0 && dur_ms <= 1120.0);
                                ok_off = true;
                                break;
                            }
                        }
                        CHECK(ok_off);
                    }
                    break;
                }
            }
            CHECK(matched_triad_at_b1);
        }
    }

    // ---- (c) Drum Pad PAD 1 (Kick 36 in KEYS mode, NR OFF) pressed ~55 ms BEFORE Beat 1 -> Loop 3 (Ch 4) ----
    {
        b.button_tap(MpkButton::KEYS);
        b.step_ms(20.0);
        CHECK(b.live_mode() == 0U);

        const uint64_t ci_db = arm_and_wait_pre_rec_beat1(2U, 55.0);
        b.set_pad_pressure(0U, 0.85f);  // PAD 1 Kick 36 held across Beat 1
        const uint64_t rec_db = wait_for_rec_start_downbeat(ci_db);

        b.step_ms(120.0);
        b.set_pad_adc(0U, 0U);

        const double el2 = ticks_to_ms(b.tick_count() - rec_db);
        if (el2 < 1400.0) b.step_ms(1400.0 - el2);
        b.button_tap(MpkButton::NOTE_REPEAT, 18.0, 20.0);

        cap.clear();
        b.step_ms(4200.0);
        for (const auto* stream : {&cap.sam, &cap.usb}) {
            std::vector<uint64_t> metro_b1;
            for (const auto& ev : filter_note_ons(*stream, 15U)) {
                if (ev.note == 76U && ev.vel == 120U) metro_b1.push_back(ev.tick);
            }
            const auto ch4_on = filter_note_ons(*stream, 3U);
            CHECK(!metro_b1.empty() && !ch4_on.empty());
            bool found_kick_b1 = false;
            for (const auto& on : ch4_on) {
                if (on.note != 36U) continue;
                for (uint64_t mb1 : metro_b1) {
                    const double dt_ms = std::abs(ticks_to_ms(on.tick > mb1 ? on.tick - mb1 : mb1 - on.tick));
                    if (dt_ms <= 5.0) {
                        found_kick_b1 = true;
                        break;
                    }
                }
                if (found_kick_b1) break;
            }
            CHECK(found_kick_b1);
        }
    }

    // ---- (d) Key pressed & released BEFORE Beat 1 -> NOT captured (Loop 4 stays empty!) ----
    {
        const uint64_t ci_db = arm_and_wait_pre_rec_beat1(3U, 260.0);
        b.key_tap(7U, 100U, 70.0);  // Pressed & released ~190 ms BEFORE Beat 1!
        const uint64_t rec_db = wait_for_rec_start_downbeat(ci_db);

        const double el2 = ticks_to_ms(b.tick_count() - rec_db);
        if (el2 < 1400.0) b.step_ms(1400.0 - el2);
        b.button_tap(MpkButton::NOTE_REPEAT, 18.0, 20.0);

        cap.clear();
        b.step_ms(2200.0);
        CHECK(filter_note_ons(cap.sam, 4U).empty());
        CHECK(filter_note_ons(cap.usb, 4U).empty());
        // Confirm PAD 4 LED stays OFF under NOTE REPEAT overlay (slot 3 empty)
        b.button_press(MpkButton::NOTE_REPEAT, 25.0);
        CHECK(b.led_level(pad_led_index(3U)) == 0);
        b.button_release(MpkButton::NOTE_REPEAT, 20.0);
    }

    cap.assert_protocol_invariants(b);
    tu::assert_app_runtime_flash_safety(b, fw);
}

// CUJ-39: Idle OLED Screensaver Removed — No AKAI|s Overwrite After >5 min Idle
void test_cuj39_idle_oled_screensaver_removed(const MpkFirmwareImage& fw) {
    MpkPlayBoard b(fw, true);
    b.boot();
    b.button_tap(MpkButton::INTERNAL_SOUNDS, 60.0, 40.0); // Enter State C: "Keys   001 / (Grand) Piano 1"
    b.step_ms(3200.0); // Settle past 3.0 s popup timeout (0x249F1 ticks @ 50 kHz) into idle mode 2

    const uint8_t mode_before = b.read_sram_u8(0x2000'3FB9U);
    CHECK(mode_before == 2U);
    const std::array<uint8_t, 512> vram_before = b.oled_ram_framebuffer();

    // Fast-forward RAM_TICK_20US (0x20003F20, 64-bit) by 6 minutes (18,000,000 ticks @ 50 kHz > 300 s stock timeout)
    // and step firmware so oled_ui_service runs repeatedly past the old screensaver threshold.
    const uint32_t lo = b.core().mem_read32(0x2000'3F20U);
    const uint32_t hi = b.core().mem_read32(0x2000'3F24U);
    const uint64_t now64 = (static_cast<uint64_t>(hi) << 32) | static_cast<uint64_t>(lo);
    const uint64_t later64 = now64 + 18'000'000ULL;
    b.core().mem_write32(0x2000'3F20U, static_cast<uint32_t>(later64 & 0xFFFFFFFFULL));
    b.core().mem_write32(0x2000'3F24U, static_cast<uint32_t>(later64 >> 32));
    b.step_ms(200.0);

    // Must remain in idle mode 2 (never mode 3 AKAI flash or mode 4 blank) with byte-identical OLED VRAM
    CHECK(b.read_sram_u8(0x2000'3FB9U) == 2U);
    const std::array<uint8_t, 512> vram_after = b.oled_ram_framebuffer();
    CHECK(vram_after == vram_before);

    // Verify 3-second temporary popup (mode 1 -> mode 2 restore) still works cleanly (Knob 1 Filter)
    b.sweep_knob(0U, 0.25f);
    b.step_ms(30.0);
    CHECK(b.read_sram_u8(0x2000'3FB9U) == 1U);
    CHECK(b.oled_ram_framebuffer() != vram_before);
    b.step_ms(3200.0);
    CHECK(b.read_sram_u8(0x2000'3FB9U) == 2U);
    CHECK(b.oled_ram_framebuffer() == vram_before);

    tu::assert_app_runtime_flash_safety(b, fw);
}

// CUJ-40: Adjusting Selected Loop Volume Auto-Unmutes
void test_cuj40_loop_volume_adjust_auto_unmutes(const MpkFirmwareImage& fw) {
    MpkPlayBoard b(fw, true);
    TimedCapture cap;
    cap.attach(b);
    b.boot();
    b.button_tap(MpkButton::INTERNAL_SOUNDS);
    set_bpm_via_tap_encoder(b, 240U);  // 1 bar = 1000 ms

    record_simple_1bar_melodic(b, cap, 0U, 12U);  // Loop 1 on Ch 2 (idx 1)
    record_simple_1bar_melodic(b, cap, 1U, 19U);  // Loop 2 on Ch 3 (idx 2)

    auto sample_pad_led_peak = [&](uint8_t pad_idx) -> int {
        int peak = 0;
        for (int i = 0; i < 12; ++i) {
            peak = std::max(peak, b.led_level(pad_led_index(pad_idx)));
            b.step_ms(40.0);
        }
        return peak;
    };

    // Part A: Hold NOTE REPEAT -> short-tap PAD 2 (mute Loop 2), short-tap PAD 1 (mute & select Loop 1).
    // Turning Encoder CCW (-3 detents, 100 -> 88) must auto-unmute Loop 1 ONLY.
    b.button_press(MpkButton::NOTE_REPEAT, 15.0);
    b.pad_strike(1U, 0.75f, 35.0, 25.0);  // Mute + select Loop 2
    b.pad_strike(0U, 0.75f, 35.0, 25.0);  // Mute + select Loop 1

    // Confirm both loops are muted (no Ch 2 or Ch 3 Note Ons over >1 full bar) and PAD 1 LED blinks DIM
    cap.clear();
    const int peak_dim = sample_pad_led_peak(0U);
    CHECK(peak_dim > 0 && peak_dim <= 8);  // DIM blink (4 <-> 0)
    b.step_ms(650.0);  // Total > 1100 ms (> 1 bar @ 240 BPM)
    CHECK(filter_note_ons(cap.sam, 1U).empty());
    CHECK(filter_note_ons(cap.usb, 1U).empty());
    CHECK(filter_note_ons(cap.sam, 2U).empty());
    CHECK(filter_note_ons(cap.usb, 2U).empty());
    const auto vram_muted_a = b.oled_ram_framebuffer();

    // Adjust volume DOWN on muted selected Loop 1 -> auto-unmutes + emits CC 7 = 88 + OLED & LED update
    cap.clear();
    b.encoder_turn(-3, 15.0);  // 100 -> 88
    const auto vram_unmuted_a = b.oled_ram_framebuffer();
    CHECK(vram_unmuted_a != vram_muted_a);
    const auto ccs_a_sam = filter_ccs(cap.sam, 1U, 7U);
    const auto ccs_a_usb = filter_ccs(cap.usb, 1U, 7U);
    CHECK(!ccs_a_sam.empty() && ccs_a_sam.back().val == 88U);
    CHECK(!ccs_a_usb.empty() && ccs_a_usb.back().val == 88U);
    CHECK(filter_ccs(cap.sam, 2U, 7U).empty());
    const int peak_bright_a = sample_pad_led_peak(0U);
    CHECK(peak_bright_a >= 24);  // BRIGHT blink (32 <-> 0)
    b.step_ms(700.0);            // Complete >1 bar while still holding NOTE REPEAT
    CHECK(!filter_note_ons(cap.sam, 1U).empty());
    CHECK(!filter_note_ons(cap.usb, 1U).empty());
    CHECK(filter_note_ons(cap.sam, 2U).empty());  // Loop 2 MUST remain muted!
    CHECK(filter_note_ons(cap.usb, 2U).empty());
    b.button_release(MpkButton::NOTE_REPEAT, 20.0);

    // Part B: Re-mute Loop 1, release NOTE REPEAT, then re-hold NOTE REPEAT + Tier-1 long-press PAD 1
    // (select WITHOUT unmuting) and turn Encoder CW (+2 detents, 88 -> 96) -> must auto-unmute!
    b.button_press(MpkButton::NOTE_REPEAT, 15.0);
    b.pad_strike(0U, 0.75f, 35.0, 25.0);  // Mute Loop 1
    b.button_release(MpkButton::NOTE_REPEAT, 20.0);

    b.button_press(MpkButton::NOTE_REPEAT, 15.0);
    b.set_pad_pressure(0U, 0.75f);
    b.step_ms(700.0);  // Tier-1 long press: select Loop 1 WITHOUT toggling mute
    b.set_pad_adc(0U, 0U);
    b.step_ms(25.0);

    cap.clear();
    const int peak_dim_b = sample_pad_led_peak(0U);
    CHECK(peak_dim_b > 0 && peak_dim_b <= 8);
    b.step_ms(650.0);
    CHECK(filter_note_ons(cap.sam, 1U).empty());
    CHECK(filter_note_ons(cap.usb, 1U).empty());
    const auto vram_muted_b = b.oled_ram_framebuffer();

    cap.clear();
    b.encoder_turn(2, 15.0);  // 88 -> 96
    CHECK(b.oled_ram_framebuffer() != vram_muted_b);
    const auto ccs_b_sam = filter_ccs(cap.sam, 1U, 7U);
    const auto ccs_b_usb = filter_ccs(cap.usb, 1U, 7U);
    CHECK(!ccs_b_sam.empty() && ccs_b_sam.back().val == 96U);
    CHECK(!ccs_b_usb.empty() && ccs_b_usb.back().val == 96U);
    const int peak_bright_b = sample_pad_led_peak(0U);
    CHECK(peak_bright_b >= 24);
    b.step_ms(700.0);
    CHECK(!filter_note_ons(cap.sam, 1U).empty());
    CHECK(!filter_note_ons(cap.usb, 1U).empty());
    CHECK(filter_note_ons(cap.sam, 2U).empty());  // Loop 2 STILL muted
    CHECK(filter_note_ons(cap.usb, 2U).empty());
    b.button_release(MpkButton::NOTE_REPEAT, 20.0);

    cap.assert_protocol_invariants(b);
    tu::assert_app_runtime_flash_safety(b, fw);
}

// CUJ-41: Unified Fixed-Anchor Looper OLED (Option O1 Overview, ARM, COUNT IN 4/4 & 1/4T, REC Bar #)
void test_cuj41_unified_looper_oled_screens(const MpkFirmwareImage& fw) {
    MpkPlayBoard b(fw, true);
    TimedCapture cap;
    cap.attach(b);
    b.boot();
    b.button_tap(MpkButton::INTERNAL_SOUNDS);  // State C: metronome audio OFF
    set_bpm_via_tap_encoder(b, 240U);          // 1 bar = 1000 ms (250 ms/beat)

    auto pad_cell_state = [](const std::array<uint8_t, Ssd1306Display::FB_SIZE>& fb, uint8_t pad_idx) -> char {
        return overview_pad_cell_state(fb, pad_idx);
    };

    auto capture_2x_box = [](const std::array<uint8_t, Ssd1306Display::FB_SIZE>& fb) -> std::array<uint8_t, 48> {
        std::array<uint8_t, 48> out{};
        for (uint8_t i = 0U; i < 24U; ++i) {
            out[i] = static_cast<uint8_t>(fb[128U + 100U + i] & 0xFEU);
            out[24U + i] = static_cast<uint8_t>(fb[256U + 100U + i] & 0x7FU);
        }
        return out;
    };

    // 1. NOTE REPEAT Overview (empty, metronome audio OFF): Left MEM/VOL/Q + Right 2x4 all empty + Page 3 4-bar metronome;
    //    NOTE REPEAT + Encoder (no loop selected) adjusts global looper volume (+3/-3 back to 100%) without changing BPM or live voice.
    const uint16_t bpm_before = tu::read_sram_u16(b, 0x2000'3DE8U);
    const uint8_t voice_before = b.live_voice();
    b.button_press(MpkButton::NOTE_REPEAT, 30.0);
    std::set<int8_t> ov_steps;
    for (int i = 0; i < 16; ++i) {
        const auto fb = b.oled_ram_framebuffer();
        CHECK(is_looper_metro_overview_vram(fb));
        int8_t stp = -1;
        CHECK(is_page3_metro_bars_vram(fb, 4U, &stp));
        ov_steps.insert(stp);
        for (uint8_t p = 0U; p < 8U; ++p) {
            CHECK(pad_cell_state(fb, p) == '.');
        }
        b.step_ms(70.0);
    }
    CHECK(ov_steps.size() == 4U);  // All 4 beats animated live even with metronome audio OFF!
    b.encoder_turn(3, 15.0);
    b.encoder_turn(-3, 15.0);
    CHECK(tu::read_sram_u16(b, 0x2000'3DE8U) == bpm_before);
    CHECK(b.live_voice() == voice_before);
    b.button_release(MpkButton::NOTE_REPEAT, 20.0);

    // 2. Fixed-anchor transition: ARM -> COUNT IN (4..1) -> RECORDING (Bar 1 -> Bar 2) in 4/4!
    b.step_ms(220.0);  // Mid-bar so ARM enters ARMED_WAIT_BAR
    b.button_press(MpkButton::NOTE_REPEAT, 15.0);
    b.pad_strike(0U, 0.75f, 30.0, 25.0);  // Arm PAD 1 (L1)
    b.button_release(MpkButton::NOTE_REPEAT, 15.0);

    const auto arm_fb = b.oled_ram_framebuffer();
    CHECK(is_looper_arm_vram(arm_fb));
    // Capture L1 pixels at fixed column x=61..72 on Page 0
    std::array<uint8_t, 12> slot_arm{};
    std::memcpy(slot_arm.data(), arm_fb.data() + 61U, 12U);
    CHECK(popcount_bytes(slot_arm.data(), 12U) >= 10);

    // Wait for COUNT IN and sample all 4 distinct 2x countdown digits (4, 3, 2, 1)
    bool saw_ci = false;
    for (int i = 0; i < 300; ++i) {
        if (is_fullscreen_count_in_vram(b.oled_ram_framebuffer())) {
            saw_ci = true;
            break;
        }
        b.step_ms(5.0);
    }
    CHECK(saw_ci);
    const auto ci_fb0 = b.oled_ram_framebuffer();
    CHECK(std::memcmp(ci_fb0.data() + 61U, slot_arm.data(), 12U) == 0);  // L1 pixel-locked!
    CHECK(std::memcmp(ci_fb0.data() + 80U, arm_fb.data() + 80U, 48U) == 0);  // MEM 100% pixel-locked!

    std::vector<std::array<uint8_t, 48>> ci_digits;
    std::set<int8_t> ci_steps;
    while (is_fullscreen_count_in_vram(b.oled_ram_framebuffer())) {
        const auto fb = b.oled_ram_framebuffer();
        int8_t stp = -1;
        CHECK(is_page3_metro_bars_vram(fb, 4U, &stp));
        ci_steps.insert(stp);
        const auto d = capture_2x_box(fb);
        if (ci_digits.empty() || ci_digits.back() != d) {
            ci_digits.push_back(d);
        }
        b.step_ms(15.0);
    }
    CHECK(ci_steps.size() == 4U);
    CHECK(ci_digits.size() == 4U);  // 4 -> 3 -> 2 -> 1!

    // Now in RECORDING Bar 1: solid dot, same L1 at x=61..72, NO 'BAR'/KEYS/DRUMS/WAIT, NO smooth bar, 2x '1'
    b.step_ms(20.0);
    const auto rec_b1_fb = b.oled_ram_framebuffer();
    CHECK(is_fullscreen_recording_vram(rec_b1_fb));
    CHECK(std::memcmp(rec_b1_fb.data() + 61U, slot_arm.data(), 12U) == 0);  // L1 STILL pixel-locked!
    const auto rec_d1 = capture_2x_box(rec_b1_fb);
    CHECK(rec_d1 == ci_digits.back());  // Recording Bar 1 digit == Count-in final '1' digit!

    // Record several notes and let Bar 1 advance into Bar 2 -> verify 2x digit changes to '2'!
    b.key_tap(12U, 100U, 40.0);
    b.step_ms(980.0);  // Now in Bar 2!
    const auto rec_b2_fb = b.oled_ram_framebuffer();
    CHECK(is_fullscreen_recording_vram(rec_b2_fb));
    const auto rec_d2 = capture_2x_box(rec_b2_fb);
    CHECK(rec_d2 == ci_digits[2U]);  // Recording Bar 2 digit == Count-in '2' digit!
    b.button_tap(MpkButton::NOTE_REPEAT, 18.0, 25.0);  // Stop & commit 1-bar/2-bar Loop 1

    // 3. Record Loop 2 on PAD 6 (top row of 2x4 grid!) and mute Loop 1 -> verify O1 2x4 grid shows
    //    PAD 1 = 'M' (hollow), PAD 6 = 'P' (solid), others = '.' (dash)!
    record_simple_1bar_melodic(b, cap, 5U, 19U);  // PAD 6 (idx 5)
    b.button_press(MpkButton::NOTE_REPEAT, 20.0);
    b.pad_strike(0U, 0.75f, 30.0, 25.0);  // Mute + select PAD 1
    b.button_release(MpkButton::NOTE_REPEAT, 20.0);

    // Switch metronome subdivision to 1/4T (INTERNAL SOUNDS + C#3 = key 1) and verify 6-bar Overview & 6-step Count-In!
    b.button_press(MpkButton::INTERNAL_SOUNDS, 20.0);
    b.key_tap(1U, 100U, 30.0);  // 1/4T
    b.button_release(MpkButton::INTERNAL_SOUNDS, 20.0);

    b.button_press(MpkButton::NOTE_REPEAT, 25.0);
    const auto ov_14t = b.oled_ram_framebuffer();
    CHECK(is_looper_metro_overview_vram(ov_14t));
    CHECK(is_page3_metro_bars_vram(ov_14t, 6U));  // 6-bar 1/4T metronome!
    CHECK(pad_cell_state(ov_14t, 0U) == 'M');     // PAD 1 muted (hollow)
    CHECK(pad_cell_state(ov_14t, 5U) == 'P');     // PAD 6 playing (solid)
    CHECK(pad_cell_state(ov_14t, 1U) == '.');     // PAD 2 empty (dash)
    CHECK(pad_cell_state(ov_14t, 7U) == '.');     // PAD 8 empty (dash)

    // Arm PAD 2 in 1/4T and verify 6-step COUNT IN (6 -> 5 -> 4 -> 3 -> 2 -> 1) + 6-bar REC!
    b.pad_strike(1U, 0.75f, 30.0, 25.0);
    b.button_release(MpkButton::NOTE_REPEAT, 15.0);
    bool saw_ci_6 = false;
    for (int i = 0; i < 300; ++i) {
        if (is_fullscreen_count_in_vram(b.oled_ram_framebuffer())) {
            saw_ci_6 = true;
            break;
        }
        b.step_ms(5.0);
    }
    CHECK(saw_ci_6);
    std::set<int8_t> ci6_steps;
    std::vector<std::array<uint8_t, 48>> ci6_digits;
    while (is_fullscreen_count_in_vram(b.oled_ram_framebuffer())) {
        const auto fb = b.oled_ram_framebuffer();
        int8_t stp = -1;
        CHECK(is_page3_metro_bars_vram(fb, 6U, &stp));
        ci6_steps.insert(stp);
        const auto d = capture_2x_box(fb);
        if (ci6_digits.empty() || ci6_digits.back() != d) {
            ci6_digits.push_back(d);
        }
        b.step_ms(12.0);
    }
    CHECK(ci6_steps.size() == 6U);
    CHECK(ci6_digits.size() == 6U);  // 6 -> 5 -> 4 -> 3 -> 2 -> 1!
    b.step_ms(20.0);
    CHECK(is_fullscreen_recording_vram(b.oled_ram_framebuffer()));
    CHECK(is_page3_metro_bars_vram(b.oled_ram_framebuffer(), 6U));
    b.button_tap(MpkButton::NOTE_REPEAT, 18.0, 25.0);  // Discard <0.5 bar cleanly

    cap.assert_protocol_invariants(b);
    tu::assert_app_runtime_flash_safety(b, fw);
}

// ============================================================================
// CUJ-42: F1 — Smooth Voice-Led Chords in Bank B (I-V-vi-IV & Octave Lift)
// ============================================================================
void test_cuj42_f1_smooth_voice_led_chords_bank_b(const MpkFirmwareImage& fw) {
    MpkPlayBoard b(fw, true);
    TimedCapture cap;
    cap.attach(b);
    b.boot();
    b.button_tap(MpkButton::INTERNAL_SOUNDS);
    b.button_tap(MpkButton::DRUMS);
    b.button_tap(MpkButton::PAD_BANK);  // Bank B: Smooth Voice-Led Major
    CHECK(b.led_level(LED_PAD_BANK_A) == 0 && b.led_level(LED_PAD_BANK_B) == 32);

    auto play_and_verify = [&](uint8_t pad, const std::vector<uint8_t>& exp_sorted) {
        cap.clear();
        b.pad_strike(pad, 0.75f, 30.0, 25.0);
        std::vector<uint8_t> sam_notes, usb_notes;
        for (const auto& e : filter_note_ons(cap.sam, 0U)) sam_notes.push_back(e.note);
        for (const auto& e : filter_note_ons(cap.usb, 0U)) usb_notes.push_back(e.note);
        CHECK(sam_notes == exp_sorted);
        CHECK(usb_notes == exp_sorted);
        std::set<uint8_t> offs;
        for (const auto& e : filter_note_offs(cap.sam, 0U)) offs.insert(e.note);
        CHECK(offs == std::set<uint8_t>(exp_sorted.begin(), exp_sorted.end()));
        CHECK(filter_note_ons(cap.sam, 9U).empty());
    };

    // Classic I - V - vi - IV progression at C3 (48): ALL notes smoothly inside [48..59] in ascending order!
    play_and_verify(0U, {48U, 52U, 55U});  // C  = {C3, E3, G3}
    play_and_verify(4U, {50U, 55U, 59U});  // G  = {D3, G3, B3}
    play_and_verify(5U, {48U, 52U, 57U});  // Am = {C3, E3, A3}
    play_and_verify(3U, {48U, 53U, 57U});  // F  = {C3, F3, A3}
    play_and_verify(6U, {50U, 53U, 59U});  // B° = {D3, F3, B3}
    // PAD 8 stays unwrapped octave-up lift {C4, E4, G4}
    play_and_verify(7U, {60U, 64U, 67U});

    cap.assert_protocol_invariants(b);
    tu::assert_app_runtime_flash_safety(b, fw);
}

// ============================================================================
// CUJ-43: F4 — Full (100%) Quantization (NR + [C3..F3]), Arp Bypass & OLED Badge
// ============================================================================
void test_cuj43_f4_full_quantization_and_oled_badge(const MpkFirmwareImage& fw) {
    MpkPlayBoard b(fw, true);
    TimedCapture cap;
    cap.attach(b);
    b.boot();
    b.button_tap(MpkButton::INTERNAL_SOUNDS);
    set_bpm_via_tap_encoder(b, 240U);  // 1 bar = 1000 ms (250 ms/beat)
    b.step_ms(1300.0);  // Let BPM toast expire back to stock idle screen

    auto page0_lit_range = [](const std::array<uint8_t, Ssd1306Display::FB_SIZE>& fb, uint8_t x0, uint8_t x1) {
        int lit = 0;
        for (uint8_t x = x0; x <= x1; ++x) {
            if (fb[x] != 0U) ++lit;
        }
        return lit;
    };

    // Baseline idle screen: Page 0 x=0..61 completely blank when quantize OFF (001 flush right at x=110..126)
    CHECK(page0_lit_range(b.oled_ram_framebuffer(), 0U, 61U) == 0);

    // Enable Keys Arp ON to prove NOTE REPEAT + [C3..F3] intercepts BEFORE stock Arp!
    b.button_tap(MpkButton::ARP);
    CHECK(b.led_level(LED_ARP) == 32);

    // Cycle OFF -> Q1/4 50% (NR + C3) -> sticky Quantize screen -> release & re-hold NR -> Overview shows Q1/4 50% on Page 2
    cap.clear();
    b.button_press(MpkButton::NOTE_REPEAT, 20.0);
    b.key_tap(0U, 100U, 25.0);  // Q1/4 50% (sticky Quantize screen)
    b.button_release(MpkButton::NOTE_REPEAT, 25.0);
    b.button_press(MpkButton::NOTE_REPEAT, 25.0);
    const auto ov_q14 = b.oled_ram_framebuffer();
    CHECK(is_looper_metro_overview_vram(ov_q14));
    CHECK(page0_lit_range(ov_q14, 0U, 47U) >= 15);  // "MEM 100%" at (0,0)

    b.key_tap(1U, 100U, 25.0);  // Switch to Q1/4T 50%
    b.button_release(MpkButton::NOTE_REPEAT, 25.0);
    b.button_press(MpkButton::NOTE_REPEAT, 25.0);
    const auto ov_q14t = b.oled_ram_framebuffer();
    CHECK(is_looper_metro_overview_vram(ov_q14t));
    CHECK(std::memcmp(ov_q14.data() + 256U, ov_q14t.data() + 256U, 60U) != 0);  // Page 2 "Q1/4 50%" vs "Q1/4T 50%"
    b.button_release(MpkButton::NOTE_REPEAT, 25.0);
    CHECK(filter_note_ons(cap.sam, 0U).empty() && filter_note_ons(cap.usb, 0U).empty());

    // Stock idle screen IMMEDIATELY displays "Q1/4T 50%" badge at Page 0 x=0..59 (no 700 ms wait!)
    b.step_ms(30.0);
    CHECK(page0_lit_range(b.oled_ram_framebuffer(), 0U, 59U) >= 15);

    // Cycle Q1/4T 50% -> 75% -> 100% -> OFF via 3 more NR + C#3 taps -> idle screen badge MUST clear immediately on release!
    b.button_press(MpkButton::NOTE_REPEAT, 20.0);
    b.key_tap(1U, 100U, 25.0);  // 75%
    b.key_tap(1U, 100U, 25.0);  // 100%
    b.key_tap(1U, 100U, 25.0);  // OFF
    b.button_release(MpkButton::NOTE_REPEAT, 25.0);
    b.step_ms(30.0);
    CHECK(page0_lit_range(b.oled_ram_framebuffer(), 0U, 61U) == 0);

    // Turn Keys Arp OFF, enable Q1/4 100% (3 taps on C3), verify idle badge, and record sloppy off-grid notes!
    b.button_tap(MpkButton::ARP);
    CHECK(b.led_level(LED_ARP) == 4);
    b.button_press(MpkButton::NOTE_REPEAT, 20.0);
    b.key_tap(0U, 100U, 25.0);  // Q1/4 50%
    b.key_tap(0U, 100U, 25.0);  // Q1/4 75%
    b.key_tap(0U, 100U, 25.0);  // Q1/4 100% (step = 24 ticks = 250 ms @ 240 BPM)
    b.button_release(MpkButton::NOTE_REPEAT, 25.0);
    b.step_ms(30.0);
    CHECK(page0_lit_range(b.oled_ram_framebuffer(), 0U, 29U) >= 10);  // Bare "Q1/4" at x=0..23
    CHECK(page0_lit_range(b.oled_ram_framebuffer(), 24U, 61U) == 0);

    const auto rs = arm_slot_and_enter_recording(b, cap, 0U);
    auto step_to_ms = [&](double target_ms) {
        const double cur = ticks_to_ms(b.tick_count() - rs.rec_start_tick);
        if (target_ms > cur) b.step_ms(target_ms - cur);
    };
    // Sloppy Beat 1 late (~70 ms -> snaps to 0 ms): C3 (48)
    step_to_ms(70.0);
    b.key_tap(0U, 95U, 30.0);
    // Two sloppy hits of E3 (52) around Beat 2 (~205 ms & ~295 ms -> BOTH snap to 250 ms & DEDUP to 1!)
    step_to_ms(205.0);
    b.key_tap(4U, 85U, 25.0);
    step_to_ms(295.0);
    b.key_tap(4U, 115U, 25.0);
    // Sloppy Beat 3 late (~555 ms -> snaps to 500 ms): G3 (55)
    step_to_ms(555.0);
    b.key_tap(7U, 100U, 30.0);
    step_to_ms(740.0);
    b.button_tap(MpkButton::NOTE_REPEAT, 18.0, 20.0);  // Commit 1-bar loop (1000 ms)

    // Capture 1 full loop cycle on Ch 2 (Loop 1): MUST have 3 deduped notes spaced at exact 250 ms!
    b.step_ms(320.0);  // Wait past remainder of bar 1
    cap.clear();
    b.step_ms(1000.0);
    const auto l1_ons = filter_note_ons(cap.usb, 1U);
    CHECK(l1_ons.size() == 3U);
    // Find C3, E3, G3 order (wrapping safe)
    auto delta_ms = [](uint64_t a, uint64_t b_t) {
        return ticks_to_ms((b_t >= a) ? (b_t - a) : (a - b_t));
    };
    const double d01 = delta_ms(l1_ons[0].tick, l1_ons[1].tick);
    const double d12 = delta_ms(l1_ons[1].tick, l1_ons[2].tick);
    // Adjacent quantized quarter-notes are either 250 ms or 500 ms apart depending on capture wrap!
    CHECK((std::abs(d01 - 250.0) < 15.0) || (std::abs(d01 - 500.0) < 15.0));
    CHECK((std::abs(d12 - 250.0) < 15.0) || (std::abs(d12 - 500.0) < 15.0));

    cap.assert_protocol_invariants(b);
    tu::assert_app_runtime_flash_safety(b, fw);
}

// ============================================================================
// CUJ-44: F-CHORD — No Dim Guide LEDs on DRUMS Hold; Tactile Chord Pads Bank A/B Intact
// ============================================================================
void test_cuj44_f6_golden_chord_guide_leds(const MpkFirmwareImage& fw) {
    MpkPlayBoard b(fw, true);
    TimedCapture cap;
    cap.attach(b);
    b.boot();
    b.button_tap(MpkButton::INTERNAL_SOUNDS);

    auto check_pad_leds = [&](int pressed_pad = -1) {
        for (uint8_t p = 0U; p < 8U; ++p) {
            const int exp = (static_cast<int>(p) == pressed_pad) ? 32 : 0;
            CHECK(b.led_level(pad_led_index(p)) == exp);
        }
    };

    // Press & hold DRUMS -> switches to DRUMS focus; NO dim guide LEDs (all unpressed pads stay OFF 0/32)
    b.button_press(MpkButton::DRUMS, 40.0);
    check_pad_leds();

    // Press & hold PAD 4 -> BRIGHT 32/32 + plays Bank A F Major triad (F3/A3/C4); release -> OFF 0/32!
    cap.clear();
    b.set_pad_pressure(3U, 0.75f);
    b.step_ms(40.0);
    check_pad_leds(3);
    auto bank_a_notes = filter_note_ons(cap.sam, 0U);
    CHECK(bank_a_notes.size() == 3U);
    b.set_pad_pressure(3U, 0.0f);
    b.step_ms(40.0);
    check_pad_leds();

    // Press & hold PAD 3 -> BRIGHT 32/32; release -> OFF 0/32!
    b.set_pad_pressure(2U, 0.75f);
    b.step_ms(40.0);
    check_pad_leds(2);
    b.set_pad_pressure(2U, 0.0f);
    b.step_ms(40.0);
    check_pad_leds();

    // Release DRUMS & hold DRUMS again while ALREADY in DRUMS focus -> all unpressed pads stay OFF 0/32!
    b.button_release(MpkButton::DRUMS, 40.0);
    check_pad_leds();
    b.button_press(MpkButton::DRUMS, 40.0);
    check_pad_leds();
    b.button_release(MpkButton::DRUMS, 40.0);
    check_pad_leds();

    // Toggle Chord Pads Bank A -> Bank B via PADS A/B -> PAD 4 plays smooth voice-led triad (C3/F3/A3)
    b.button_tap(MpkButton::PAD_BANK);
    cap.clear();
    b.set_pad_pressure(3U, 0.75f);
    b.step_ms(40.0);
    check_pad_leds(3);
    auto bank_b_notes = filter_note_ons(cap.sam, 0U);
    CHECK(bank_b_notes.size() == 3U);
    CHECK(bank_b_notes[0].note == 48U);  // C3 (voice-led inversion vs Bank A F3=53)
    b.set_pad_pressure(3U, 0.0f);
    b.step_ms(40.0);
    check_pad_leds();

    cap.assert_protocol_invariants(b);
    tu::assert_app_runtime_flash_safety(b, fw);
}

// ============================================================================
// CUJ-45: F7 — Smart Phrase-Start Sync (Aligned vs Misaligned & Muted Loops)
// ============================================================================
void test_cuj45_f7_smart_phrase_start_sync(const MpkFirmwareImage& fw) {
    MpkPlayBoard b(fw, true);
    TimedCapture cap;
    cap.attach(b);
    b.boot();
    b.button_tap(MpkButton::INTERNAL_SOUNDS);
    set_bpm_via_tap_encoder(b, 240U);  // 1 bar = 1000 ms (4 bars = 4000 ms)

    auto page2_lit = [](const std::array<uint8_t, Ssd1306Display::FB_SIZE>& fb, uint8_t x0, uint8_t x1) {
        int lit = 0;
        for (uint8_t x = x0; x <= x1; ++x) {
            if (fb[256U + x] != 0U) ++lit;
        }
        return lit;
    };

    // 1. Record a 4-bar Loop 1 (Ch 2) with marker note C4 (60) right at Bar 1 (~60 ms in)
    double c4_offset_ms = 0.0;
    {
        const auto rs = arm_slot_and_enter_recording(b, cap, 0U);
        cap.clear();
        b.key_tap(12U, 110U, 40.0);  // C4 near start of Bar 1
        const auto rec_ons = filter_note_ons(cap.usb, 0U);
        CHECK(rec_ons.size() == 1U && rec_ons[0].note == 60U);
        c4_offset_ms = ticks_to_ms(rec_ons[0].tick - rs.rec_start_tick);
        const double el = ticks_to_ms(b.tick_count() - rs.rec_start_tick);
        b.step_ms(3650.0 - el);  // 3.65 bars -> rounds to exact 4 bars (4000 ms)
        b.button_tap(MpkButton::NOTE_REPEAT, 18.0, 20.0);
    }

    // Wait for Loop 1's Bar 1 marker note (C4 on Ch 2) to fire, then advance 150 ms into Bar 1
    uint64_t l1_bar1_tick = 0ULL;
    cap.clear();
    for (int i = 0; i < 450 && l1_bar1_tick == 0ULL; ++i) {
        b.step_ms(10.0);
        for (const auto& ev : filter_note_ons(cap.usb, 1U)) {
            if (ev.note == 60U) {
                l1_bar1_tick = ev.tick;
                break;
            }
        }
    }
    CHECK(l1_bar1_tick != 0ULL);
    b.step_ms(150.0);

    // 2. Arm PAD 2 during Bar 1 of 4-bar Loop 1 -> MUST show "WAIT BAR 1" (x=70..86 blank on Page 2)
    //    and MUST wait until Bar 4 for COUNT_IN so RECORDING starts DEAD-ON Loop 1's next Bar 1!
    cap.clear();
    const uint64_t arm_tick = b.tick_count();
    b.button_press(MpkButton::NOTE_REPEAT, 15.0);
    b.pad_strike(1U, 0.75f, 25.0, 20.0);
    b.button_release(MpkButton::NOTE_REPEAT, 15.0);
    b.step_ms(20.0);
    const auto wait_bar1_fb = b.oled_ram_framebuffer();
    CHECK(is_looper_arm_vram(wait_bar1_fb));
    CHECK(page2_lit(wait_bar1_fb, 9U, 68U) >= 25);
    CHECK(page2_lit(wait_bar1_fb, 70U, 86U) == 0);  // "WAIT BAR 1" ends at x=68 (unlike "WAIT NEXT BAR" -> x=86!)

    const auto rs2 = wait_arm_through_count_in_to_rec(b, cap, 6500.0);
    // Count-in waited ~2.7s (Bar 1 rem + Bar 2 + Bar 3) before starting in Bar 4!
    CHECK(ticks_to_ms(rs2.count_in_start_tick - arm_tick) > 2200.0);
    // Step past c4_offset_ms so Loop 1's Bar 1 marker note fires at exact same offset from rs2.rec_start_tick!
    b.step_ms(c4_offset_ms + 40.0);
    bool aligned_to_bar1 = false;
    for (const auto& ev : filter_note_ons(cap.usb, 1U)) {
        if (ev.note == 60U && ev.tick >= rs2.rec_start_tick) {
            const double obs_off = ticks_to_ms(ev.tick - rs2.rec_start_tick);
            if (std::abs(obs_off - c4_offset_ms) < 25.0) {
                aligned_to_bar1 = true;
            }
        }
    }
    CHECK(aligned_to_bar1);

    // 3. Record 3-bar Loop 2 right now -> now un-muted loops are {4 bars, 3 bars} (NON-DIVISIBLE!)
    b.key_tap(16U, 100U, 40.0);
    const double el2 = ticks_to_ms(b.tick_count() - rs2.rec_start_tick);
    b.step_ms(2650.0 - el2);  // 2.65 bars -> exact 3 bars (3000 ms)
    b.button_tap(MpkButton::NOTE_REPEAT, 18.0, 20.0);

    // Arm PAD 3 mid-bar -> {4, 3} not divisible -> MUST show "WAIT NEXT BAR" (x=70..86 lit!) and count-in < 1200 ms!
    b.step_ms(200.0);
    cap.clear();
    const uint64_t arm3_tick = b.tick_count();
    b.button_press(MpkButton::NOTE_REPEAT, 15.0);
    b.pad_strike(2U, 0.75f, 25.0, 20.0);
    b.button_release(MpkButton::NOTE_REPEAT, 15.0);
    b.step_ms(20.0);
    const auto wait_next_fb = b.oled_ram_framebuffer();
    CHECK(is_looper_arm_vram(wait_next_fb));
    CHECK(page2_lit(wait_next_fb, 70U, 86U) >= 8);  // "WAIT NEXT BAR" reaches x=86!
    const auto rs3 = wait_arm_through_count_in_to_rec(b, cap, 3000.0);
    CHECK(ticks_to_ms(rs3.count_in_start_tick - arm3_tick) < 1200.0);
    b.button_tap(MpkButton::NOTE_REPEAT, 18.0, 20.0);  // Discard <0.5 bar

    // 4. Mute 3-bar Loop 2 -> only un-muted loop is 4-bar Loop 1 -> phrase-start sync RE-ENGAGES ("WAIT BAR 1")!
    b.button_press(MpkButton::NOTE_REPEAT, 15.0);
    b.pad_strike(1U, 0.75f, 25.0, 20.0);  // Mute PAD 2
    b.button_release(MpkButton::NOTE_REPEAT, 15.0);
    b.button_press(MpkButton::NOTE_REPEAT, 15.0);
    b.pad_strike(2U, 0.75f, 25.0, 20.0);  // Arm PAD 3
    b.button_release(MpkButton::NOTE_REPEAT, 15.0);
    b.step_ms(20.0);
    if (is_looper_arm_vram(b.oled_ram_framebuffer())) {
        CHECK(page2_lit(b.oled_ram_framebuffer(), 70U, 86U) == 0);  // Back to "WAIT BAR 1"!
    }
    b.button_tap(MpkButton::NOTE_REPEAT, 18.0, 20.0);  // Cancel

    cap.assert_protocol_invariants(b);
    tu::assert_app_runtime_flash_safety(b, fw);
}

// ============================================================================
// CUJ-46: F8 — Mid-Recording Fast Retake (FULL LEVEL + NOTE REPEAT)
// ============================================================================
void test_cuj46_f8_mid_recording_fast_retake(const MpkFirmwareImage& fw) {
    MpkPlayBoard b(fw, true);
    TimedCapture cap;
    cap.attach(b);
    b.boot();
    b.button_tap(MpkButton::INTERNAL_SOUNDS);
    set_bpm_via_tap_encoder(b, 240U);  // 1 bar = 1000 ms

    // 1. Arm PAD 3 (L3) and record "bad take" notes C3 (48), D3 (50), E3 (52)
    const auto rs1 = arm_slot_and_enter_recording(b, cap, 2U);
    b.key_tap(0U, 100U, 30.0);  // C3 (48)
    b.key_tap(2U, 100U, 30.0);  // D3 (50)
    b.key_tap(4U, 100U, 30.0);  // E3 (52)
    const double el = ticks_to_ms(b.tick_count() - rs1.rec_start_tick);
    if (el < 280.0) b.step_ms(280.0 - el);

    // 2. Press FULL LEVEL + NOTE REPEAT mid-recording -> instant Fast Retake on SAME slot L3!
    cap.clear();
    b.button_press(MpkButton::FULL_LEVEL, 15.0);
    b.button_tap(MpkButton::NOTE_REPEAT, 18.0, 15.0);
    b.button_release(MpkButton::FULL_LEVEL, 15.0);
    b.step_ms(20.0);

    // FULL LEVEL latch must NOT have toggled!
    CHECK(b.read_sram_u8(0x2000'3FF9U) == 0U);

    // OLED MUST prioritize "RETAKE L3" toast (Page 0 clean, Page 1 text at x=36..89 lit, NOT ARM/COUNT_IN!)
    const auto toast_fb = b.oled_ram_framebuffer();
    CHECK(!is_looper_arm_vram(toast_fb) && !is_fullscreen_bar_vram(toast_fb));
    int p0_lit = 0, p1_mid_lit = 0;
    for (uint8_t x = 0U; x < 128U; ++x) {
        if (toast_fb[x] != 0U) ++p0_lit;
        if (x >= 36U && x <= 90U && toast_fb[128U + x] != 0U) ++p1_mid_lit;
    }
    CHECK(p0_lit == 0 && p1_mid_lit >= 25);

    // After ~520 ms, "RETAKE L3" toast expires seamlessly into ARM / COUNT IN!
    b.step_ms(520.0);
    const auto post_toast_fb = b.oled_ram_framebuffer();
    CHECK(is_looper_arm_vram(post_toast_fb) || is_fullscreen_count_in_vram(post_toast_fb));

    // Wait through COUNT_IN -> RECORDING on L3, record ONLY G4 (67), commit 1-bar loop
    const auto rs2 = wait_arm_through_count_in_to_rec(b, cap, 3000.0);
    b.step_ms(80.0);
    b.key_tap(19U, 105U, 40.0);  // G4 (67)
    const double el2 = ticks_to_ms(b.tick_count() - rs2.rec_start_tick);
    if (el2 < 720.0) b.step_ms(720.0 - el2);
    b.button_tap(MpkButton::NOTE_REPEAT, 18.0, 20.0);

    // Verify Loop 3 (Ch 4 = ch 3) plays ONLY G4 (67), ZERO traces of discarded C3/D3/E3!
    b.step_ms(320.0);
    cap.clear();
    b.step_ms(1100.0);
    const auto l3_ons = filter_note_ons(cap.usb, 3U);
    CHECK(!l3_ons.empty());
    for (const auto& ev : l3_ons) {
        CHECK(ev.note == 67U);
    }

    // 3. Verify idle FULL LEVEL + NOTE REPEAT still arms first empty slot (L1) cleanly with NO retake toast
    b.button_press(MpkButton::FULL_LEVEL, 15.0);
    b.button_tap(MpkButton::NOTE_REPEAT, 18.0, 15.0);
    b.button_release(MpkButton::FULL_LEVEL, 15.0);
    b.step_ms(20.0);
    CHECK(is_looper_arm_vram(b.oled_ram_framebuffer()) || is_fullscreen_count_in_vram(b.oled_ram_framebuffer()));
    b.button_tap(MpkButton::NOTE_REPEAT, 18.0, 20.0);  // Cancel

    cap.assert_protocol_invariants(b);
    tu::assert_app_runtime_flash_safety(b, fw);
}

// ============================================================================
// CUJ-47: Group 2 Flash Pruning — Stock OLED Popups Removed (F-PAD, F1, F4, F5, F6-CC, F7)
// ============================================================================
void test_cuj47_group2_stock_oled_popups_removed(const MpkFirmwareImage& fw) {
    MpkPlayBoard b(fw, true);
    b.boot();
    b.step_ms(20.0);

    // Confirm Controller mode (INTERNAL SOUNDS OFF) and capture idle OLED framebuffer.
    CHECK(b.read_sram_u8(0x2000'4003U) == 0U);
    const auto ctrl_idle_fb = b.oled_ram_framebuffer();
    CHECK(b.oled().lit_count() > 40);

    // 1. F-PAD: Controller-mode Pad squeeze sends USB-MIDI Aftertouch WITHOUT popping up "PAD-" on OLED.
    (void)b.drain_usb_midi();
    b.set_pad_pressure(0U, 0.75f);
    b.step_ms(280.0);
    b.set_pad_pressure(0U, 0.98f);
    b.step_ms(40.0);
    b.set_pad_adc(0U, 0U);
    b.step_ms(30.0);
    {
        bool saw_on = false, saw_at = false, saw_off = false;
        for (const auto& m : b.drain_usb_midi()) {
            if (m.empty() || (m[0] & 0x0FU) != 9U) continue;
            const uint8_t hi = m[0] & 0xF0U;
            if (hi == 0x90U && m.size() == 3U && m[2] > 0U) saw_on = true;
            else if (hi == 0xA0U || hi == 0xD0U) saw_at = true;
            else if (hi == 0x80U) saw_off = true;
        }
        CHECK(saw_on && saw_at && saw_off);
    }
    CHECK(b.oled_ram_framebuffer() == ctrl_idle_fb);
    CHECK(b.oled().vram() == ctrl_idle_fb);

    // 2a. F1: Controller-mode Joystick X/Y sends USB-MIDI PB & CC WITHOUT overwriting OLED.
    (void)b.drain_usb_midi();
    b.set_joystick(0.0f, 0.9f, 35.0);
    b.set_joystick(0.9f, 0.0f, 35.0);
    b.set_joystick(0.0f, 0.0f, 35.0);
    {
        bool saw_pb_up = false, saw_pb_center = false, saw_cc_hi = false, saw_cc_zero = false;
        for (const auto& m : b.drain_usb_midi()) {
            if (m.size() == 3U && (m[0] & 0xF0U) == 0xE0U) {
                const int pb = (m[1] & 0x7FU) | ((m[2] & 0x7FU) << 7U);
                if (pb > 0x3000) saw_pb_up = true;
                if (pb == 0x2000) saw_pb_center = true;
            }
            if (m.size() == 3U && (m[0] & 0xF0U) == 0xB0U) {
                if (m[2] > 60U) saw_cc_hi = true;
                if (m[2] == 0U) saw_cc_zero = true;
            }
        }
        CHECK(saw_pb_up && saw_pb_center && saw_cc_hi && saw_cc_zero);
    }
    CHECK(b.oled_ram_framebuffer() == ctrl_idle_fb);

    // 3a. F5: Controller-mode Knob turn (unlocked AND locked soft-takeover) sends USB-MIDI CC
    // WITHOUT popping up OLED or drawing stray "<-"/"->" takeover arrows!
    (void)b.drain_usb_midi();
    b.sweep_knob(0U, 0.85f);
    {
        bool saw_ctrl_cc = false;
        for (const auto& m : b.drain_usb_midi()) {
            if (m.size() == 3U && (m[0] & 0xF0U) == 0xB0U && m[2] > 80U) saw_ctrl_cc = true;
        }
        CHECK(saw_ctrl_cc);
    }
    CHECK(b.oled_ram_framebuffer() == ctrl_idle_fb);

    // Engage soft-takeover lock in Controller mode: Bank B -> turn K1 low -> Bank A -> nudge K1 (locked!)
    b.button_tap(MpkButton::KNOB_BANK);
    b.sweep_knob(0U, 0.15f);
    b.button_tap(MpkButton::KNOB_BANK);
    (void)b.drain_usb_midi();
    b.set_knob(0U, 0.30f, 25.0);  // Locked below ~0.85: stock would draw "->" arrow at x=100!
    CHECK(b.oled_ram_framebuffer() == ctrl_idle_fb);
    CHECK(b.drain_usb_midi().empty());  // Soft-takeover still blocks CC until pickup!
    b.sweep_knob(0U, 0.92f);  // Crosses pickup -> emits CC, STILL zero OLED overwrite!
    {
        bool saw_unlocked_cc = false;
        for (const auto& m : b.drain_usb_midi()) {
            if (m.size() == 3U && (m[0] & 0xF0U) == 0xB0U && m[2] > 100U) saw_unlocked_cc = true;
        }
        CHECK(saw_unlocked_cc);
    }
    CHECK(b.oled_ram_framebuffer() == ctrl_idle_fb);

    // Switch to Internal Sounds ON and capture idle Voice screen.
    b.button_tap(MpkButton::INTERNAL_SOUNDS);
    b.step_ms(30.0);
    CHECK(b.read_sram_u8(0x2000'4003U) == 1U);
    const auto int_idle_fb = b.oled_ram_framebuffer();
    CHECK(int_idle_fb != ctrl_idle_fb);

    // 4. F7: Sustain pedal press/release sends CC 64 (USB + SAM) WITHOUT wiping Voice/Kit name on OLED.
    (void)b.drain_usb_midi();
    (void)b.drain_sam2635_midi();
    b.set_sustain(true, 25.0);
    b.set_sustain(false, 25.0);
    {
        bool usb_127 = false, usb_0 = false, sam_127 = false, sam_0 = false;
        for (const auto& m : b.drain_usb_midi()) {
            if (m.size() == 3U && m[0] == 0xB0U && m[1] == 64U) {
                if (m[2] == 127U) usb_127 = true;
                if (m[2] == 0U) usb_0 = true;
            }
        }
        for (const auto& m : b.drain_sam2635_midi()) {
            if (m.size() == 3U && m[0] == 0xB0U && m[1] == 64U) {
                if (m[2] == 127U) sam_127 = true;
                if (m[2] == 0U) sam_0 = true;
            }
        }
        CHECK(usb_127 && usb_0 && sam_127 && sam_0);
    }
    CHECK(b.oled_ram_framebuffer() == int_idle_fb);

    // 2b. F4: Internal-Sounds-ON Joystick X/Y sends Pitch Bend, Modwheel (CC 1), Expression (CC 11)
    // to BOTH USB & SAM WITHOUT overwriting OLED!
    (void)b.drain_usb_midi();
    (void)b.drain_sam2635_midi();
    b.set_joystick(0.0f, 0.9f, 35.0);   // Pitch Bend up
    b.set_joystick(0.9f, 0.0f, 35.0);   // Modwheel CC 1 up + PB center
    b.set_joystick(-0.9f, 0.0f, 35.0);  // Expression CC 11 down
    b.set_joystick(0.0f, 0.0f, 35.0);   // Center return
    {
        bool usb_pb = false, usb_cc1 = false, usb_cc11 = false;
        bool sam_pb = false, sam_cc1 = false, sam_cc11 = false;
        for (const auto& m : b.drain_usb_midi()) {
            if (m.size() == 3U && m[0] == 0xE0U) usb_pb = true;
            if (m.size() == 3U && m[0] == 0xB0U && m[1] == 1U && m[2] > 60U) usb_cc1 = true;
            if (m.size() == 3U && m[0] == 0xB0U && m[1] == 11U && m[2] < 60U) usb_cc11 = true;
        }
        for (const auto& m : b.drain_sam2635_midi()) {
            if (m.size() == 3U && m[0] == 0xE0U) sam_pb = true;
            if (m.size() == 3U && m[0] == 0xB0U && m[1] == 1U && m[2] > 60U) sam_cc1 = true;
            if (m.size() == 3U && m[0] == 0xB0U && m[1] == 11U && m[2] < 60U) sam_cc11 = true;
        }
        CHECK(usb_pb && usb_cc1 && usb_cc11);
        CHECK(sam_pb && sam_cc1 && sam_cc11);
    }
    CHECK(b.oled_ram_framebuffer() == int_idle_fb);

    // 5. F6-CC: Incoming USB-MIDI CC 74 & Pitch Bend still drive SAM2635 WITHOUT popping up OLED.
    (void)b.drain_sam2635_midi();
    const uint8_t rx_cc74[3] = {0xB0U, 74U, 96U};
    const uint8_t rx_pb[3] = {0xE0U, 0x00U, 0x60U};
    b.send_usb_midi(rx_cc74, sizeof(rx_cc74), 15.0);
    b.send_usb_midi(rx_pb, sizeof(rx_pb), 15.0);
    {
        const auto sam = b.drain_sam2635_midi();
        CHECK(tu::contains_exact(sam, {0xB0U, 74U, 96U}));
        CHECK(tu::contains_exact(sam, {0xE0U, 0x00U, 0x60U}));
    }
    CHECK(b.oled_ram_framebuffer() == int_idle_fb);

    // 3b. Regression check: Internal-Sounds-ON FX Knob turn STILL pops up "Filter" on OLED!
    (void)b.drain_sam2635_midi();
    b.sweep_knob(0U, 0.25f);
    b.sweep_knob(0U, 0.80f);
    {
        bool sam_cc74 = false;
        for (const auto& m : b.drain_sam2635_midi()) {
            if (m.size() == 3U && m[0] == 0xB0U && m[1] == 74U) sam_cc74 = true;
        }
        CHECK(sam_cc74);
    }
    CHECK(b.oled_ram_framebuffer() != int_idle_fb);
    CHECK(b.read_sram_u8(0x2000'3FBBU) == 9U);  // stock_fn_08010d7c FX knob popup active
    CHECK(b.read_sram_u8(0x2000'3FB9U) == 1U);  // 3s temporary popup timer active
    {
        const uint32_t label_ptr =
            static_cast<uint32_t>(b.read_sram_u8(0x2000'3F40U)) |
            (static_cast<uint32_t>(b.read_sram_u8(0x2000'3F41U)) << 8U) |
            (static_cast<uint32_t>(b.read_sram_u8(0x2000'3F42U)) << 16U) |
            (static_cast<uint32_t>(b.read_sram_u8(0x2000'3F43U)) << 24U);
        CHECK(label_ptr >= MPK_FLASH_BASE && label_ptr + 7U <= MPK_FLASH_BASE + fw.flash_bytes.size());
        CHECK(std::memcmp(fw.flash_bytes.data() + (label_ptr - MPK_FLASH_BASE), "Filter\0", 7U) == 0);
    }
    // Wait 3.2 s for FX Knob popup to auto-restore idle Voice screen
    b.step_ms(3200.0);
    CHECK(b.oled_ram_framebuffer() == int_idle_fb);

    // 2c. Looper OLED preservation: Joystick X/Y does NOT clobber v00.31 Looper OLED!
    b.button_press(MpkButton::NOTE_REPEAT, 20.0);
    const auto looper_fb = b.oled_ram_framebuffer();
    CHECK(is_looper_metro_overview_vram(looper_fb));
    b.set_joystick(0.0f, 0.9f, 30.0);
    b.set_joystick(0.9f, 0.0f, 30.0);
    b.set_joystick(0.0f, 0.0f, 30.0);
    CHECK(is_looper_metro_overview_vram(b.oled_ram_framebuffer()));
    b.button_release(MpkButton::NOTE_REPEAT, 20.0);

    tu::assert_app_runtime_flash_safety(b, fw);
}

// ============================================================================
// CUJ-48: Group 3 Flash Pruning Parity (D4, R2, R3, K6, K7)
//   1. K7: 128/128 GM voices bit-exact 6-byte default FX parity vs stock 0x0801A018
//   2. K6: 1-byte packed GM/Drum strings + ldrd ARP/BPM/NR popups render cleanly
//   3. D4/R3: oled_draw_char/string/bitmap (low-battery blink ON/OFF restore + critical icon)
//   4. R2/R3: Cold boot from bootloader with NOTE REPEAT + TAP TEMPO held -> App Mode + v00.31
// ============================================================================
void test_cuj48_group3_oled_boot_rodata_and_fx_parity(
    const MpkFirmwareImage& fw,
    const MpkFirmwareImage& stock) {
    // Helper: read 32-bit little-endian SRAM word
    auto read_sram_u32 = [](MpkPlayBoard& board, uint32_t addr) -> uint32_t {
        return static_cast<uint32_t>(board.read_sram_u8(addr + 0U)) |
               (static_cast<uint32_t>(board.read_sram_u8(addr + 1U)) << 8U) |
               (static_cast<uint32_t>(board.read_sram_u8(addr + 2U)) << 16U) |
               (static_cast<uint32_t>(board.read_sram_u8(addr + 3U)) << 24U);
    };

    // Helper: verify NUL-terminated Flash string matches expected ASCII exactly
    auto check_flash_cstr = [&](uint32_t ptr, const char* expected) {
        const size_t len = std::strlen(expected);
        CHECK(ptr >= MPK_FLASH_BASE);
        const uint32_t off = ptr - MPK_FLASH_BASE;
        CHECK(off + len + 1U <= fw.flash_bytes.size());
        CHECK(std::memcmp(fw.flash_bytes.data() + off, expected, len + 1U) == 0);
    };

    // ---- Parts 1 & 2: K7 (all 128 GM voices) + K6 (packed GM/Drum strings & ldrd popups) ----
    {
        MpkPlayBoard b(fw, true);
        b.boot();
        b.button_tap(MpkButton::INTERNAL_SOUNDS);
        b.step_ms(25.0);
        CHECK(b.read_sram_u8(0x2000'4003U) == 1U);

        // Stock 128 x 6B ro_sam_default_fx_table at 0x0801A018 (offset 0x1A018)
        constexpr uint32_t kStockFxTableOff = 0x1A018U;
        constexpr uint8_t kFxCcs[6] = {74U, 71U, 91U, 93U, 73U, 72U};
        CHECK(kStockFxTableOff + 128U * 6U <= stock.flash_bytes.size());

        std::array<std::array<uint8_t, 128>, 5> spot_voice_p2{};
        constexpr uint8_t kSpotVoices[5] = {0U, 1U, 48U, 80U, 127U};
        constexpr const char* kSpotVoiceNames[5] = {
            "(Grand) Piano 1",
            "(Bright) Piano 2",
            "String Ensemble 1",
            "Lead 1 (Square)",
            "Gunshot",
        };

        // Iterate ALL 128 GM voices via USB-MIDI Program Change {0xC0, v} -> sam_select_voice_or_kit(0, v)
        for (uint8_t v = 0U; v < 128U; ++v) {
            (void)b.drain_sam2635_midi();
            const uint8_t pc[2] = {0xC0U, v};
            b.send_usb_midi(pc, sizeof(pc), 4.0);

            const auto sam = b.drain_sam2635_midi();
            std::array<int, 6> seen_cc = {-1, -1, -1, -1, -1, -1};
            for (const auto& m : sam) {
                if (m.size() == 3U && m[0] == 0xB0U) {
                    for (int k = 0; k < 6; ++k) {
                        if (m[1] == kFxCcs[k]) seen_cc[k] = static_cast<int>(m[2]);
                    }
                }
            }
            for (int k = 0; k < 6; ++k) {
                const uint8_t expected = stock.flash_bytes[kStockFxTableOff + static_cast<size_t>(v) * 6U + static_cast<size_t>(k)];
                const uint8_t sram_val = static_cast<uint8_t>(tu::read_sram_u16(b, 0x2000'3C4AU + static_cast<uint32_t>(k) * 4U) & 0xFFU);
                CHECK(sram_val == expected);
                CHECK(seen_cc[k] == static_cast<int>(expected));
            }

            // K6 spot-checks on 1-byte packed GM voice names + OLED Page 2 render
            for (size_t s = 0U; s < 5U; ++s) {
                if (v == kSpotVoices[s]) {
                    const uint32_t str_ptr = read_sram_u32(b, 0x2000'0064U + static_cast<uint32_t>(v) * 4U);
                    check_flash_cstr(str_ptr, kSpotVoiceNames[s]);
                    const auto fb = b.oled_ram_framebuffer();
                    std::memcpy(spot_voice_p2[s].data(), fb.data() + 256U, 128U);
                    CHECK(popcount_bytes(spot_voice_p2[s].data(), 128U) >= 30);
                }
            }
        }
        // All 5 spot-checked voice names must render distinct Page 2 bitmaps
        for (size_t i = 0U; i < 5U; ++i) {
            for (size_t j = i + 1U; j < 5U; ++j) {
                CHECK(spot_voice_p2[i] != spot_voice_p2[j]);
            }
        }

        // K6 Drum Kit 1-byte packed string rendering parity (kits 0, 4, 9)
        constexpr uint8_t kSpotKits[3] = {0U, 4U, 9U};
        constexpr const char* kSpotKitNames[3] = {"Std. Set", "Tr808 Set", "CM-64/32"};
        std::array<std::array<uint8_t, 128>, 3> spot_kit_p2{};
        for (size_t i = 0U; i < 3U; ++i) {
            const uint8_t kit = kSpotKits[i];
            const uint32_t str_ptr = read_sram_u32(b, 0x2000'0264U + static_cast<uint32_t>(kit) * 4U);
            check_flash_cstr(str_ptr, kSpotKitNames[i]);
            const uint8_t pc9[2] = {0xC9U, kit};
            b.send_usb_midi(pc9, sizeof(pc9), 6.0);
            const auto fb = b.oled_ram_framebuffer();
            std::memcpy(spot_kit_p2[i].data(), fb.data() + 256U, 128U);
            CHECK(popcount_bytes(spot_kit_p2[i].data(), 128U) >= 25);
        }
        CHECK(spot_kit_p2[0] != spot_kit_p2[1]);
        CHECK(spot_kit_p2[1] != spot_kit_p2[2]);
        CHECK(spot_kit_p2[0] != spot_kit_p2[2]);

        // K6 ldrd-loaded ARP popup & Controller BPM idle screen parity (zero alignment faults!)
        b.button_press(MpkButton::ARP, 30.0);
        const auto arp_fb = b.oled_ram_framebuffer();
        CHECK(popcount_bytes(arp_fb.data(), 512U) >= 80);
        b.button_release(MpkButton::ARP, 20.0);

        // FAVORITES prompt (1-byte packed "Press a pad" / "To load Favorite")
        b.button_press(MpkButton::FAVORITES, 30.0);
        const auto fav_fb = b.oled_ram_framebuffer();
        CHECK(popcount_bytes(fav_fb.data(), 256U) >= 60);
        b.button_release(MpkButton::FAVORITES, 20.0);

        CHECK(!b.has_fault());
        tu::assert_app_runtime_flash_safety(b, fw);
    }

    // ---- Part 3: D4/R3 OLED Drawing Parity (Low-Battery Blink ON/OFF Restore & Critical Icon) ----
    {
        MpkPlayBoard b(fw, true);
        b.boot();
        b.step_ms(40.0);
        // Internal Sounds OFF -> stock Controller idle screen owns OLED (mod_v31_oled_owns_screen == 0)
        CHECK(b.read_sram_u8(0x2000'4003U) == 0U);
        const auto bg_fb = b.oled_ram_framebuffer();
        // Verify RAM_FACTORY_CAL_CONSTS[0..1] preserved {0x1B, 0x08} header from 11_sram_data_init.s
        CHECK(b.read_sram_u8(0x2000'0000U) == 0x1BU);
        CHECK(b.read_sram_u8(0x2000'0001U) == 0x08U);

        // Expected 27-byte low-battery icon pixels (ro_oled_inline_icon[2..28])
        constexpr std::array<uint8_t, 27> kLowBattPixels = {
            0x00, 0xFF, 0x81, 0xBD, 0x81, 0x81, 0x81, 0x81, 0x81, 0x81, 0x81, 0x81, 0x81, 0x81,
            0x81, 0x81, 0x81, 0x81, 0x81, 0x81, 0x81, 0x81, 0x81, 0xFF, 0x7E, 0x7E, 0x00,
        };

        // Enter low-battery warning (0xA6B <= 0xB00 < 0xB65 -> state 1 -> after 100 ms state 2)
        b.set_battery_adc(0xB00U, 150.0);
        CHECK(b.read_sram_u8(0x2000'3FFEU) == 2U);

        // Advance past 2.0 s blink interval -> low-battery icon blitted ON at x=101..127, page=0
        b.step_ms(2100.0);
        CHECK(b.read_sram_u8(0x2000'3FC1U) == 1U);
        {
            const auto fb_on = b.oled_ram_framebuffer();
            CHECK(std::memcmp(fb_on.data() + 101U, kLowBattPixels.data(), 27U) == 0);
        }

        // Advance another 2.0 s -> low-battery icon blinks OFF, restoring original background via 0x20000000!
        b.step_ms(2100.0);
        CHECK(b.read_sram_u8(0x2000'3FC1U) == 0U);
        {
            const auto fb_off = b.oled_ram_framebuffer();
            CHECK(std::memcmp(fb_off.data() + 101U, bg_fb.data() + 101U, 27U) == 0);
        }

        // Recover battery -> state returns to 0 cleanly
        b.set_battery_adc(0xE00U, 50.0);
        CHECK(b.read_sram_u8(0x2000'3FFEU) == 0U);

        // Drop below critical threshold (< 0xA6B) -> triggers 2-stage mute + SAM reset + fn_080118a2 critical icon
        b.set_battery_adc(0x900U, 450.0);
        CHECK(b.read_sram_u8(0x2000'3FFEU) == 4U);
        CHECK(b.amp_muted());
        CHECK(!b.sam2635_reset_n());
        {
            const auto fb_crit = b.oled_ram_framebuffer();
            // Centered 16x8 ro_ui_icon_data at x = (128 - 16) / 2 = 56, page = 0
            constexpr std::array<uint8_t, 16> kCritIconPixels = {
                0x7E, 0x42, 0x5A, 0x5A, 0x42, 0x5A, 0x5A, 0x42,
                0x42, 0x42, 0x42, 0x42, 0x7E, 0x18, 0x18, 0x00,
            };
            CHECK(std::memcmp(fb_crit.data() + 56U, kCritIconPixels.data(), 16U) == 0);
            // Rest of framebuffer must be cleared
            CHECK(popcount_bytes(fb_crit.data(), 56U) == 0);
            CHECK(popcount_bytes(fb_crit.data() + 72U, 512U - 72U) == 0);
        }
        CHECK(!b.has_fault());
        tu::assert_app_runtime_flash_safety(b, fw);
    }

    // ---- Part 4: R2/R3 Cold Boot Parity (NOTE REPEAT + TAP TEMPO held -> NO burn-in hang) ----
    {
        MpkPlayBoard b(fw, true);
        // Hold old factory OLED burn-in combo BEFORE cold boot from 0x08000000 bootloader!
        b.set_button(MpkButton::NOTE_REPEAT, true);
        b.set_button(MpkButton::TAP_TEMPO, true);
        const bool entered_bl = b.boot_from_bootloader(45'000U, 20.0);
        CHECK(!entered_bl);
        CHECK(b.booted());
        CHECK(!b.in_bootloader());
        CHECK(!b.has_fault());
        CHECK(!b.bootloader_region_touched());

        b.set_button(MpkButton::NOTE_REPEAT, false);
        b.set_button(MpkButton::TAP_TEMPO, false);
        b.step_ms(25.0);

        // Verify USB enumeration descriptor & version v00.31
        const auto dev_desc = b.usb_device_descriptor();
        CHECK(dev_desc[0] == 18U && dev_desc[1] == 0x01U);
        CHECK(dev_desc[8] == 0xE8U && dev_desc[9] == 0x09U);   // VID 0x09E8 (Akai)
        CHECK(dev_desc[10] == 0x50U && dev_desc[11] == 0x00U); // PID 0x0050 (MPK mini Play mk3)
        CHECK(b.usb_bcd_device() == 0x0031U);

        // Verify MIDI Universal Device Inquiry returns exact 35-byte v00.31 reply
        tu::assert_device_inquiry_version(b, fw);
        tu::assert_app_runtime_flash_safety(b, fw);
    }
}

// ============================================================================
// CUJ-49: Group 4 Flash Pruning — Clocks, IOMUX, Atomic ADC Mux & USB Core (D1, D2, D5, K1, K8)
// ============================================================================
void test_cuj49_group4_clocks_usb_iomux_and_adc_mux(const MpkFirmwareImage& fw, const MpkFirmwareImage& stock) {
    // ---- Part 1: D1 + D2 + K1 Cold-Boot Hardware Register Bit-Parity vs Stock v00.23 ----
    {
        MpkPlayBoard b_stock(stock, true);
        CHECK(!b_stock.boot_from_bootloader(45'000U, 20.0));
        CHECK(b_stock.booted() && !b_stock.has_fault());

        MpkPlayBoard b_v31(fw, true);
        CHECK(!b_v31.boot_from_bootloader(45'000U, 20.0));
        CHECK(b_v31.booted() && !b_v31.has_fault());

        constexpr uint32_t kRamSysCoreClk = 0x2000'028CU;
        constexpr uint32_t kCrmCfg        = 0x4002'1004U;
        constexpr uint32_t kCrmMisc1      = 0x4002'102CU;
        constexpr uint32_t kUsart1Baudr   = 0x4001'3808U;
        constexpr uint32_t kIomuxRemap    = 0x4001'0004U;
        constexpr uint32_t kIomuxRemap5   = 0x4001'0028U;
        constexpr uint32_t kIomuxRemap6   = 0x4001'002CU;

        // D1 + D2 Clock Invariants
        const uint32_t stk_sysclk = b_stock.core().mem_read32(kRamSysCoreClk);
        const uint32_t v31_sysclk = b_v31.core().mem_read32(kRamSysCoreClk);
        CHECK(stk_sysclk == 48'000'000U);
        CHECK(v31_sysclk == stk_sysclk);

        const uint32_t stk_misc1 = b_stock.core().mem_read32(kCrmMisc1);
        const uint32_t v31_misc1 = b_v31.core().mem_read32(kCrmMisc1);
        CHECK(stk_misc1 == 0x0200'0000U);  // CRM_PLL_FREF_8M (2 << 24), PLLCFGEN = 0
        CHECK(v31_misc1 == stk_misc1);

        const uint32_t stk_crm_cfg = b_stock.core().mem_read32(kCrmCfg);
        const uint32_t v31_crm_cfg = b_v31.core().mem_read32(kCrmCfg);
        CHECK(v31_crm_cfg == stk_crm_cfg);

        const uint32_t stk_baudr = b_stock.core().mem_read32(kUsart1Baudr) & 0xFFFFU;
        const uint32_t v31_baudr = b_v31.core().mem_read32(kUsart1Baudr) & 0xFFFFU;
        CHECK(stk_baudr == 0x0600U);  // 48 MHz / (16 * 31250) = 96.0 -> 0x0600
        CHECK(v31_baudr == stk_baudr);

        CHECK(b_stock.core().systick_load() == 959U);  // 48 MHz / 50 kHz - 1
        CHECK(b_v31.core().systick_load() == b_stock.core().systick_load());

        // K1 IOMUX Invariants (SWJ-DP only, SPI1 PB3..5 LEDs, USART1 PB6..7 SAM2635)
        const uint32_t stk_remap  = b_stock.core().mem_read32(kIomuxRemap);
        const uint32_t v31_remap  = b_v31.core().mem_read32(kIomuxRemap);
        const uint32_t stk_remap5 = b_stock.core().mem_read32(kIomuxRemap5);
        const uint32_t v31_remap5 = b_v31.core().mem_read32(kIomuxRemap5);
        const uint32_t stk_remap6 = b_stock.core().mem_read32(kIomuxRemap6);
        const uint32_t v31_remap6 = b_v31.core().mem_read32(kIomuxRemap6);
        CHECK(stk_remap  == 0x0200'0000U && v31_remap  == stk_remap);
        CHECK(stk_remap5 == 0x0001'0000U && v31_remap5 == stk_remap5);
        CHECK(stk_remap6 == 0x0001'0000U && v31_remap6 == stk_remap6);

        // Verify SAM2635 USART1 MIDI TX & SPI1 LED chain are live
        b_v31.button_tap(MpkButton::INTERNAL_SOUNDS);
        CHECK(b_v31.led_level(LED_INTERNAL_SOUNDS) > 0);
        (void)b_v31.drain_sam2635_midi();
        b_v31.key_tap(12U, 100U, 25.0);
        bool saw_sam_note = false;
        for (const auto& m : b_v31.drain_sam2635_midi()) {
            if (m.size() == 3U && (m[0] & 0xF0U) == 0x90U && m[2] > 0U) saw_sam_note = true;
        }
        CHECK(saw_sam_note);
        tu::assert_app_runtime_flash_safety(b_v31, fw);
    }

    // ---- Part 2: K8 Atomic GPIOB->SCR ADC Mux (0..7) + All 8 FSR Pads, 4 Knobs & Joystick X/Y ----
    {
        MpkPlayBoard b(fw, true);
        b.boot();
        b.step_ms(20.0);

        // Cycle through ADC ticks and verify all 8 PB0..PB2 mux states 0..7 are driven cleanly
        uint8_t seen_mux_mask = 0U;
        for (int i = 0; i < 64 && seen_mux_mask != 0xFFU; ++i) {
            b.step_ticks(2U);
            seen_mux_mask |= static_cast<uint8_t>(1U << (b.mux_sel() & 0x7U));
        }
        CHECK(seen_mux_mask == 0xFFU);

        // Verify all 8 FSR pads emit Note-On + Note-Off on USB MIDI Ch 10
        for (uint8_t p = 0U; p < 8U; ++p) {
            (void)b.drain_usb_midi();
            b.pad_strike(p, 0.80f, 25.0, 25.0);
            bool saw_on = false, saw_off = false;
            for (const auto& m : b.drain_usb_midi()) {
                if (m.size() == 3U && (m[0] & 0x0FU) == 9U) {
                    const uint8_t hi = m[0] & 0xF0U;
                    if (hi == 0x90U && m[2] > 0U) saw_on = true;
                    else if (hi == 0x80U || (hi == 0x90U && m[2] == 0U)) saw_off = true;
                }
            }
            CHECK(saw_on && saw_off);
        }

        // Verify all 4 knobs emit CC updates across ADC mux channels
        for (uint8_t k = 0U; k < 4U; ++k) {
            (void)b.drain_usb_midi();
            b.sweep_knob(k, 0.90f, 6);
            b.sweep_knob(k, 0.10f, 6);
            bool saw_cc = false;
            for (const auto& m : b.drain_usb_midi()) {
                if (m.size() == 3U && (m[0] & 0xF0U) == 0xB0U) saw_cc = true;
            }
            CHECK(saw_cc);
        }

        // Verify Joystick X (Pitch Bend) & Y (CC 1 Mod Wheel) read accurately
        (void)b.drain_usb_midi();
        b.set_joystick(0.90f, 0.0f, 12.0);
        b.set_joystick(0.0f, 0.90f, 12.0);
        b.set_joystick(0.0f, 0.0f, 12.0);
        bool saw_pb = false, saw_mod = false;
        for (const auto& m : b.drain_usb_midi()) {
            if (m.size() == 3U && (m[0] & 0xF0U) == 0xE0U) saw_pb = true;
            if (m.size() == 3U && (m[0] & 0xF0U) == 0xB0U && m[1] == 1U && m[2] > 10U) saw_mod = true;
        }
        CHECK(saw_pb && saw_mod);
        CHECK(!b.has_fault());
        tu::assert_app_runtime_flash_safety(b, fw);
    }

    // ---- Part 3: D5 USB Enumeration, MIDI/HID, ENUMDONE (TRDT==5) & SET_FEATURE(TEST_MODE) STALL ----
    {
        MpkPlayBoard b(fw, true);
        b.boot();
        b.step_ms(20.0);

        // Standard enumeration descriptors, Universal Device Inquiry & HID debug probe
        const auto dev_desc = b.usb_device_descriptor();
        CHECK(dev_desc[0] == 18U && dev_desc[1] == 0x01U);
        CHECK(dev_desc[8] == 0xE8U && dev_desc[9] == 0x09U);
        CHECK(dev_desc[10] == 0x50U && dev_desc[11] == 0x00U);
        CHECK(b.usb_bcd_device() == 0x0031U);
        tu::assert_device_inquiry_version(b, fw);

        (void)b.drain_hid_replies();
        b.send_hid_probe(0xC4U, 8.0);
        const auto hid_rep = b.drain_hid_replies();
        CHECK(!hid_rep.empty());

        // Exercise real Thumb-2 OTGFS1_IRQHandler (Bus Reset + ENUMDONE) & USB EP0 control paths
        // against an SRAM-backed mock OTGFS register bank (upper scratch SRAM 0x20007800..0x20007C00)
        constexpr uint32_t kUdev      = 0x2000'0434U;
        constexpr uint32_t kUsbReg    = 0x2000'7800U;  // OTGFS_GLOBAL (+0x0C GUSBCFG, +0x10 GRSTCTL, +0x14 GINTSTS, +0x18 GINTMSK)
        constexpr uint32_t kDevReg    = 0x2000'7900U;  // OTGFS_DEV (+0x00 DCFG, +0x04 DCTL, +0x08 DSTS)
        constexpr uint32_t kInEpBase  = 0x2000'7A00U;  // 4 x 0x20 B IN EP regs
        constexpr uint32_t kOutEpBase = 0x2000'7B00U;  // 4 x 0x20 B OUT EP regs

        auto& core = b.core();
        for (uint32_t a = kUsbReg; a < kOutEpBase + 0x100U; a += 4U) {
            core.mem_write32(a, 0U);
        }
        core.mem_write8(kUdev + 1U, 4U);  // 4 endpoints
        core.mem_write32(kUdev + 0x0CU, kUsbReg);
        core.mem_write32(kUdev + 0x10U, kDevReg);
        core.mem_write32(kUdev + 0x5E4U, 0x2000'02A0U);  // RAM_USBD_CLASS_CB
        core.mem_write32(kUdev + 0x5E8U, 0x2000'0408U);  // RAM_USBD_USER_CB
        core.mem_write32(kUdev + 0x5ECU, 0x2000'03B8U);  // RAM_USBD_DESC_CB
        for (uint32_t ep = 0U; ep < 4U; ++ep) {
            core.mem_write32(kUdev + 0x18U + ep * 4U, kInEpBase + ep * 0x20U);
            core.mem_write32(kUdev + 0x54U + ep * 4U, kOutEpBase + ep * 0x20U);
        }

        // Helper to invoke a Thumb function pointer from sram_ram_usbd_core_ops safely
        auto call_thumb2 = [&](uint32_t fn_addr, uint32_t r0, uint32_t r1) {
            const uint32_t ret_pc = core.pc() & ~1U;
            core.set_reg(0U, r0);
            core.set_reg(1U, r1);
            core.set_reg(14U, ret_pc | 1U);
            core.set_reg(15U, fn_addr & ~1U);
            CHECK(core.run_until_pc(ret_pc, 50'000U));
            CHECK(!b.has_fault());
        };

        // 1) USB Bus Reset callback (opens EP0 IN/OUT 64 B MPS, sets conn_state = DEFAULT)
        const uint32_t reset_cb_fn = core.mem_read32(0x2000'0398U);  // usbd_reset_callback
        call_thumb2(reset_cb_fn, kUdev, 0U);
        CHECK(core.mem_read8(kUdev + 0x112U) == 1U);  // conn_state == DEFAULT

        // 2) Fire OTGFS1 ENUMDONE IRQ (GINTSTS bit 13 = 0x2000) via real vector 83 with bogus TRDT=0xF
        core.mem_write32(kUsbReg + 0x0CU, 0x4000'3C40U);  // GUSBCFG with TRDT[13:10] = 0xF
        core.mem_write32(kUsbReg + 0x14U, 0x0000'2000U);  // GINTSTS = ENUMDONE, CMOD=0 (Device)
        core.mem_write32(kUsbReg + 0x18U, 0x0000'2000U);  // GINTMSK = ENUMDONE
        core.mem_write32(kDevReg + 0x08U, 0x0000'0006U);  // DSTS.ENUMSPD = 3 (FS 48 MHz)
        core.mem_write8(kUdev + 2U, 0U);
        core.mem_write16(kUdev + 4U, 0U);
        CHECK(core.invoke_exception_sync(83U, 200'000U));
        CHECK(!b.has_fault());

        const uint32_t gusbcfg_after = core.mem_read32(kUsbReg + 0x0CU);
        CHECK(((gusbcfg_after >> 10U) & 0xFU) == 5U);     // TRDT == 5 for 48 MHz HCLK
        CHECK((gusbcfg_after & ~0x0000'3C00U) == 0x4000'0040U);  // non-TRDT bits preserved
        CHECK(core.mem_read8(kUdev + 2U) == 1U);          // udev->speed == FS (1)
        CHECK(core.mem_read16(kUdev + 4U) == 64U);        // udev->mps == 64

        const uint32_t setup_stage_fn = core.mem_read32(0x2000'0390U);  // usbd_setup_stage_handler
        const uint32_t data_in_fn     = core.mem_read32(0x2000'038CU);  // usbd_data_in_stage_handler

        // 3) SET_FEATURE(TEST_MODE, wValue=2) MUST STALL EP0 IN & OUT cleanly and NOT touch DCTL!
        const uint8_t setup_test_mode[8] = {0x00U, 0x03U, 0x02U, 0x00U, 0x00U, 0x01U, 0x00U, 0x00U};
        core.mem_write_bytes(kUdev + 0x5CCU, setup_test_mode, sizeof(setup_test_mode));
        core.mem_write8(kUdev + 0x11EU, 0U);  // inept[0].stall = 0
        core.mem_write8(kUdev + 0x376U, 0U);  // outept[0].stall = 0
        core.mem_write32(kInEpBase, 0U);      // DIEPCTL0 = 0
        core.mem_write32(kOutEpBase, 0U);     // DOEPCTL0 = 0
        core.mem_write32(kDevReg + 4U, 0x1234'0000U);  // DCTL sentinel
        call_thumb2(setup_stage_fn, kUdev, 0U);
        CHECK(core.mem_read8(kUdev + 0x11EU) == 1U);
        CHECK(core.mem_read8(kUdev + 0x376U) == 1U);
        CHECK((core.mem_read32(kInEpBase) & 0x0020'0000U) != 0U);   // DIEPCTL0.STALL
        CHECK((core.mem_read32(kOutEpBase) & 0x0020'0000U) != 0U);  // DOEPCTL0.STALL
        CHECK(core.mem_read32(kDevReg + 4U) == 0x1234'0000U);       // DCTL untouched

        // 4) SET_FEATURE(DEVICE_REMOTE_WAKEUP, wValue=1) still succeeds without STALL
        const uint8_t setup_rwake[8] = {0x00U, 0x03U, 0x01U, 0x00U, 0x00U, 0x00U, 0x00U, 0x00U};
        core.mem_write_bytes(kUdev + 0x5CCU, setup_rwake, sizeof(setup_rwake));
        core.mem_write32(kUdev + 0x118U, 0U);  // remote_wakeup = 0
        core.mem_write8(kUdev + 0x11EU, 0U);
        core.mem_write8(kUdev + 0x376U, 0U);
        core.mem_write32(kInEpBase, 0U);
        core.mem_write32(kOutEpBase, 0U);
        call_thumb2(setup_stage_fn, kUdev, 0U);
        CHECK(core.mem_read32(kUdev + 0x118U) == 1U);
        CHECK(core.mem_read8(kUdev + 0x11EU) == 0U);
        CHECK(core.mem_read8(kUdev + 0x376U) == 0U);

        // 5) EP0 data_in_stage_handler returns cleanly without touching DCTL
        core.mem_write8(kUdev + 0x111U, 0U);  // idle EP0 state
        call_thumb2(data_in_fn, kUdev, 0U);
        CHECK(core.mem_read32(kDevReg + 4U) == 0x1234'0000U);
        tu::assert_app_runtime_flash_safety(b, fw);
    }
}

// ============================================================================
// CUJ-50: Group 5 Flash Pruning — Keybed, Buttons, Hold Timers & USART1 TX-Only (D3, D6, D7)
// ============================================================================
void test_cuj50_group5_keybed_buttons_timers_and_usart1_tx_only(const MpkFirmwareImage& fw,
                                                                const MpkFirmwareImage& stock) {
    auto advance_tick_20us = [](MpkPlayBoard& b, uint64_t delta_ticks) {
        const uint32_t lo = b.core().mem_read32(0x2000'3F20U);
        const uint32_t hi = b.core().mem_read32(0x2000'3F24U);
        const uint64_t later = ((static_cast<uint64_t>(hi) << 32) | static_cast<uint64_t>(lo)) + delta_ticks;
        b.core().mem_write32(0x2000'3F20U, static_cast<uint32_t>(later & 0xFFFFFFFFULL));
        b.core().mem_write32(0x2000'3F24U, static_cast<uint32_t>(later >> 32));
    };

    // ---- Part 1: All 12 panel buttons work cleanly after D3 + D6, including >2.5 s & >5.5 s holds ----
    {
        MpkPlayBoard b(fw, true);
        b.boot();
        b.step_ms(20.0);

        constexpr uint32_t kBtnStatesBase = 0x2000'3440U;
        auto btn_state = [&](uint8_t stock_id) -> uint8_t {
            return b.read_sram_u8(kBtnStatesBase + static_cast<uint32_t>(stock_id) * 16U + 8U);
        };

        auto hold_past_2s_and_5s = [&](MpkButton btn, uint8_t stock_id, bool realtime,
                                       auto&& check_while_held) {
            b.button_press(btn, 25.0);
            CHECK(btn_state(stock_id) == 2U);
            CHECK(!b.has_fault());
            check_while_held();

            // Hold past old 2.0 s timer (0x186A1 = 100,001 ticks = 2.00002 s) -> MUST stay state 2
            if (realtime) {
                b.step_ms(2600.0);
            } else {
                advance_tick_20us(b, 130'000ULL);  // +2.6 s
                b.step_ms(25.0);
            }
            CHECK(btn_state(stock_id) == 2U);
            CHECK(!b.has_fault());

            // Hold past old 5.0 s timer (0x3D091 = 250,001 ticks = 5.00002 s) -> MUST stay state 2
            if (realtime) {
                b.step_ms(3000.0);
            } else {
                advance_tick_20us(b, 150'000ULL);  // +3.0 s (5.6 s total)
                b.step_ms(25.0);
            }
            CHECK(btn_state(stock_id) == 2U);
            CHECK(!b.has_fault());

            b.button_release(btn, 30.0);
            CHECK(btn_state(stock_id) == 0U);
            CHECK(!b.has_fault());
        };

        // 1) FULL LEVEL (id 8): real-time >2.5 s & >5.5 s hold (former Snake 2s & Cal 5s triggers!)
        const int fl_before = b.led_level(LED_FULL_LEVEL);
        const uint8_t fl_flag_before = b.read_sram_u8(0x2000'3FF9U);
        CHECK(fl_before == 4 && fl_flag_before == 0U);
        hold_past_2s_and_5s(MpkButton::FULL_LEVEL, 8U, /*realtime=*/true, [&]() {});
        CHECK(b.led_level(LED_FULL_LEVEL) == 32);
        CHECK(b.read_sram_u8(0x2000'3FF9U) == 1U);
        b.button_tap(MpkButton::FULL_LEVEL);
        CHECK(b.led_level(LED_FULL_LEVEL) == 4);
        CHECK(b.read_sram_u8(0x2000'3FF9U) == 0U);

        // 2) KNOBS A/B (id 0)
        const int ka_before = b.led_level(LED_KNOB_BANK_A);
        const int kb_before = b.led_level(LED_KNOB_BANK_B);
        hold_past_2s_and_5s(MpkButton::KNOB_BANK, 0U, false, [&]() {
            CHECK(b.led_level(LED_KNOB_BANK_A) != ka_before);
            CHECK(b.led_level(LED_KNOB_BANK_B) != kb_before);
        });
        b.button_tap(MpkButton::KNOB_BANK);
        CHECK(b.led_level(LED_KNOB_BANK_A) == ka_before);

        // 3) DRUMS (id 4) & KEYS (id 5)
        hold_past_2s_and_5s(MpkButton::DRUMS, 4U, false, [&]() {
            CHECK(b.led_level(LED_DRUMS) == 32 && b.led_level(LED_KEYS) == 4);
            CHECK(b.read_sram_u8(0x2000'4004U) == 1U);
        });
        hold_past_2s_and_5s(MpkButton::KEYS, 5U, false, [&]() {
            CHECK(b.led_level(LED_KEYS) == 32 && b.led_level(LED_DRUMS) == 4);
            CHECK(b.read_sram_u8(0x2000'4004U) == 0U);
        });

        // 4) PADS A/B (id 1) in KEYS focus
        const int pa_before = b.led_level(LED_PAD_BANK_A);
        const int pb_before = b.led_level(LED_PAD_BANK_B);
        hold_past_2s_and_5s(MpkButton::PAD_BANK, 1U, false, [&]() {
            CHECK(b.led_level(LED_PAD_BANK_A) != pa_before);
            CHECK(b.led_level(LED_PAD_BANK_B) != pb_before);
        });
        b.button_tap(MpkButton::PAD_BANK);
        CHECK(b.led_level(LED_PAD_BANK_A) == pa_before);

        // 5) INTERNAL SOUNDS (id 2): short tap enters State C; >5.5 s hold runs v31 long-press cleanly
        b.button_tap(MpkButton::INTERNAL_SOUNDS);
        CHECK(b.led_level(LED_INTERNAL_SOUNDS) == 32);
        CHECK(!b.amp_muted());
        hold_past_2s_and_5s(MpkButton::INTERNAL_SOUNDS, 2U, false, [&]() {});
        CHECK(b.read_sram_u8(0x2000'3FB5U) == 0U);  // stock internal-sounds held flag cleared on release
        if (b.amp_muted()) {
            b.button_tap(MpkButton::INTERNAL_SOUNDS);
        }
        CHECK(!b.amp_muted());

        // 6) FAVORITES (id 3)
        hold_past_2s_and_5s(MpkButton::FAVORITES, 3U, false, [&]() {
            CHECK(b.led_level(LED_FAVORITES) == 32);
            CHECK(b.read_sram_u8(0x2000'3FB0U) == 1U);
        });
        CHECK(b.led_level(LED_FAVORITES) == 4);
        CHECK(b.read_sram_u8(0x2000'3FB0U) == 0U);

        // 7) NOTE REPEAT (id 9)
        hold_past_2s_and_5s(MpkButton::NOTE_REPEAT, 9U, false, [&]() {
            CHECK(b.led_level(LED_NOTE_REPEAT) == 32);
        });

        // 8) OCT- (id 10) & OCT+ (id 11)
        CHECK(b.read_sram_u8(0x2000'3FD1U) == 4U);  // Octave 0 (default 4)
        hold_past_2s_and_5s(MpkButton::OCT_MINUS, 10U, false, [&]() {
            CHECK(b.read_sram_u8(0x2000'3FD1U) == 3U);
        });
        CHECK(b.read_sram_u8(0x2000'3FD1U) == 3U);
        CHECK(b.led_level(LED_OCT_MINUS) == 32 && b.led_level(LED_OCT_PLUS) == 4);
        (void)b.drain_usb_midi();
        b.key_tap(0U, 100U, 20.0);
        {
            bool saw_c2 = false;
            for (const auto& m : b.drain_usb_midi()) {
                if (m.size() == 3U && (m[0] & 0xF0U) == 0x90U && m[1] == 36U && m[2] > 0U) saw_c2 = true;
            }
            CHECK(saw_c2);
        }
        hold_past_2s_and_5s(MpkButton::OCT_PLUS, 11U, false, [&]() {
            CHECK(b.read_sram_u8(0x2000'3FD1U) == 4U);
        });
        CHECK(b.read_sram_u8(0x2000'3FD1U) == 4U);
        CHECK(b.led_level(LED_OCT_MINUS) == 4 && b.led_level(LED_OCT_PLUS) == 4);

        // 9) ARP ON/OFF (id 12)
        CHECK(b.read_sram_u8(0x2000'3DD8U) == 0U);
        hold_past_2s_and_5s(MpkButton::ARP, 12U, false, [&]() {
            CHECK(b.read_sram_u8(0x2000'3FAEU) == 1U);
        });
        CHECK(b.read_sram_u8(0x2000'3FAEU) == 0U);
        CHECK(b.read_sram_u8(0x2000'3DD8U) == 1U);
        CHECK(b.led_level(LED_ARP) == 32);
        b.button_tap(MpkButton::ARP);
        CHECK(b.read_sram_u8(0x2000'3DD8U) == 0U);
        CHECK(b.led_level(LED_ARP) == 4);

        // 10) TAP TEMPO (id 13): >5.5 s hold + 3 taps (2 intervals) at 150 BPM (400 ms spacing)
        hold_past_2s_and_5s(MpkButton::TAP_TEMPO, 13U, false, [&]() {
            CHECK(b.read_sram_u8(0x2000'3FB8U) == 1U);
        });
        CHECK(b.read_sram_u8(0x2000'3FB8U) == 0U);
        b.step_ms(1600.0);  // Reset tap window (> 1500 ms 40-BPM threshold)
        b.button_tap(MpkButton::TAP_TEMPO);
        b.step_ms(372.0);
        b.button_tap(MpkButton::TAP_TEMPO);
        b.step_ms(372.0);
        b.button_tap(MpkButton::TAP_TEMPO);
        const uint16_t tapped_bpm = b.core().mem_read16(0x2000'3DE8U);
        CHECK(tapped_bpm >= 145U && tapped_bpm <= 155U);
        tu::assert_app_runtime_flash_safety(b, fw);
    }

    // ---- Part 2: Keybed secondary combos & Keys Arp path intact after D3 ----
    {
        MpkPlayBoard b(fw, true);
        b.boot();
        b.button_tap(MpkButton::INTERNAL_SOUNDS);
        b.step_ms(30.0);

        constexpr uint32_t kArpCfg = 0x2000'3DD8U;
        // Hold ARP ON/OFF in KEYS focus + [C3..C5] (div, mode, latch, oct, swing, sync)
        b.button_press(MpkButton::ARP, 20.0);
        b.key_tap(3U, 100U, 20.0);   // Time div = 3 (1/8T)
        CHECK(b.read_sram_u8(kArpCfg + 2U) == 3U);
        b.key_tap(10U, 100U, 20.0);  // Mode = 2 (INCL)
        CHECK(b.read_sram_u8(kArpCfg + 3U) == 2U);
        const uint8_t latch0 = b.read_sram_u8(kArpCfg + 6U);
        b.key_tap(14U, 100U, 20.0);  // Toggle latch
        CHECK(b.read_sram_u8(kArpCfg + 6U) == (latch0 ^ 1U));
        b.key_tap(14U, 100U, 20.0);  // Restore latch
        CHECK(b.read_sram_u8(kArpCfg + 6U) == latch0);
        b.key_tap(17U, 100U, 20.0);  // Oct = 2 (3 oct)
        CHECK(b.read_sram_u8(kArpCfg + 4U) == 2U);
        b.key_tap(21U, 100U, 20.0);  // Swing = 9 (59%)
        CHECK(b.read_sram_u8(kArpCfg + 5U) == 9U);
        const uint8_t sync0 = b.read_sram_u8(kArpCfg + 7U);
        b.key_tap(24U, 100U, 20.0);  // Toggle sync -> External
        CHECK(b.read_sram_u8(kArpCfg + 7U) == (sync0 ^ 1U));
        b.key_tap(24U, 100U, 20.0);  // Restore sync -> Internal
        CHECK(b.read_sram_u8(kArpCfg + 7U) == sync0);
        b.button_release(MpkButton::ARP, 25.0);
        CHECK(b.read_sram_u8(kArpCfg + 0U) == 0U);  // Secondary key suppressed Arp toggle

        // Enable Keys Arp and verify stock Arp key-input path emits arpeggiated notes
        b.button_tap(MpkButton::ARP);
        CHECK(b.read_sram_u8(kArpCfg + 0U) == 1U);
        (void)b.drain_usb_midi();
        (void)b.drain_sam2635_midi();
        b.key_press(0U, 100U);
        b.step_ms(550.0);
        b.key_release(0U);
        b.step_ms(40.0);
        int arp_note_ons = 0;
        for (const auto& m : b.drain_usb_midi()) {
            if (m.size() == 3U && (m[0] & 0xF0U) == 0x90U && m[2] > 0U) ++arp_note_ons;
        }
        CHECK(arp_note_ons >= 2);
        b.button_tap(MpkButton::ARP);  // Turn Arp back OFF

        // NOTE REPEAT + [C3..F3] quantize selection (ZERO leaked melodic notes)
        auto page0_lit_range = [](const std::array<uint8_t, Ssd1306Display::FB_SIZE>& fb, uint8_t x0, uint8_t x1) {
            int lit = 0;
            for (uint8_t x = x0; x <= x1; ++x) {
                if (fb[x] != 0U) ++lit;
            }
            return lit;
        };
        (void)b.drain_usb_midi();
        (void)b.drain_sam2635_midi();
        b.button_press(MpkButton::NOTE_REPEAT, 20.0);
        b.key_tap(0U, 100U, 20.0);  // Q1/4 50%
        b.key_tap(5U, 100U, 20.0);  // Q1/16T 50%
        b.button_release(MpkButton::NOTE_REPEAT, 25.0);
        b.step_ms(750.0);           // Wait for 700 ms QUANTIZE toast to return to idle
        CHECK(page0_lit_range(b.oled_ram_framebuffer(), 0U, 59U) >= 15);  // Unified quantize badge at top-left
        for (const auto& m : b.drain_usb_midi()) {
            CHECK(!((m.size() == 3U) && ((m[0] & 0xF0U) == 0x90U) && m[2] > 0U));
        }
        // Cycle quantize back OFF (75% -> 100% -> OFF)
        b.button_press(MpkButton::NOTE_REPEAT, 20.0);
        b.key_tap(5U, 100U, 20.0);
        b.key_tap(5U, 100U, 20.0);
        b.key_tap(5U, 100U, 20.0);
        b.button_release(MpkButton::NOTE_REPEAT, 25.0);
        b.step_ms(750.0);
        CHECK(page0_lit_range(b.oled_ram_framebuffer(), 0U, 61U) == 0);

        // INTERNAL SOUNDS + [C3..F3] metronome subdivision (suppresses speaker toggle, ZERO leaked notes)
        b.button_press(MpkButton::INTERNAL_SOUNDS, 15.0);
        b.button_tap(MpkButton::NOTE_REPEAT, 18.0, 15.0);  // Turn metronome ON
        b.button_release(MpkButton::INTERNAL_SOUNDS, 15.0);
        (void)b.drain_usb_midi();
        b.button_press(MpkButton::INTERNAL_SOUNDS, 20.0);
        b.key_tap(2U, 100U, 20.0);  // 1/8
        b.key_tap(5U, 100U, 20.0);  // 1/16T
        CHECK(b.read_sram_u8(0x2000'3FB6U) == 1U);  // RAM_INT_SOUNDS_SUPPRESS set
        b.button_release(MpkButton::INTERNAL_SOUNDS, 25.0);
        CHECK(!b.amp_muted());  // Speaker stayed ON (not toggled)
        for (const auto& m : b.drain_usb_midi()) {
            CHECK(!((m.size() == 3U) && ((m[0] & 0xF0U) == 0x90U) && m[2] > 0U));
        }
        CHECK(!b.has_fault());
        tu::assert_app_runtime_flash_safety(b, fw);
    }

    // ---- Part 3: D7 USART1 RXNE & NVIC disabled, vector redirected, CRT boot & SAM2635 TX intact ----
    {
        MpkPlayBoard b_stock(stock, true);
        CHECK(!b_stock.boot_from_bootloader(45'000U, 20.0));
        CHECK(b_stock.booted() && !b_stock.has_fault());

        MpkPlayBoard b_v31(fw, true);
        CHECK(!b_v31.boot_from_bootloader(45'000U, 20.0));
        CHECK(b_v31.booted() && !b_v31.has_fault());

        constexpr uint32_t kUsart1Baudr = 0x4001'3808U;
        constexpr uint32_t kUsart1Ctrl1 = 0x4001'380CU;
        constexpr uint32_t kNvicIser1   = 0xE000'E104U;  // IRQs 32..63; USART1_IRQn = 37 -> bit 5
        constexpr uint32_t kUsart1IrqBit = (1U << 5U);
        constexpr uint32_t kUsart1Rdbfie = (1U << 5U);   // CTRL1 bit 5 (RDBFIE / RXNEIE)
        constexpr uint32_t kUsart1UenTen = (1U << 13U) | (1U << 3U);

        // Stock had RDBFIE and NVIC USART1_IRQn enabled; v00.31 D7 disables both
        const uint32_t stk_ctrl1 = b_stock.core().mem_read32(kUsart1Ctrl1);
        const uint32_t v31_ctrl1 = b_v31.core().mem_read32(kUsart1Ctrl1);
        CHECK((stk_ctrl1 & kUsart1Rdbfie) != 0U);
        CHECK((v31_ctrl1 & kUsart1Rdbfie) == 0U);
        CHECK((v31_ctrl1 & kUsart1UenTen) == kUsart1UenTen);
        CHECK((b_v31.core().mem_read32(kUsart1Baudr) & 0xFFFFU) == 0x0600U);  // 31,250 bps

        const uint32_t stk_iser1 = b_stock.core().mem_read32(kNvicIser1);
        const uint32_t v31_iser1 = b_v31.core().mem_read32(kNvicIser1);
        CHECK((stk_iser1 & kUsart1IrqBit) != 0U);
        CHECK((v31_iser1 & kUsart1IrqBit) == 0U);

        // Vector table [53] (USART1_IRQHandler @ 0x0800A0D4) points to shared default stub ([52] @ 0x0800A0D0)
        const uint32_t vec52 = b_v31.core().mem_read32(0x0800'A0D0U);
        const uint32_t vec53 = b_v31.core().mem_read32(0x0800'A0D4U);
        CHECK(vec53 == vec52);

        // Verify SAM2635 MIDI TX over USART1 (DMA1_Ch4 + direct TX) is 100% functional
        b_v31.button_tap(MpkButton::INTERNAL_SOUNDS);
        CHECK(!b_v31.amp_muted());
        (void)b_v31.drain_sam2635_midi();
        (void)b_v31.drain_usb_midi();

        b_v31.key_tap(0U, 100U, 25.0);
        b_v31.key_tap(4U, 95U, 25.0);
        b_v31.pad_strike(0U, 0.80f, 25.0, 25.0);

        int sam_key_on = 0, sam_key_off = 0, sam_pad_on = 0;
        for (const auto& m : b_v31.drain_sam2635_midi()) {
            if (m.size() == 3U) {
                const uint8_t hi = m[0] & 0xF0U;
                const uint8_t ch = m[0] & 0x0FU;
                if (ch == 0U && hi == 0x90U && m[2] > 0U) ++sam_key_on;
                if (ch == 0U && (hi == 0x80U || (hi == 0x90U && m[2] == 0U))) ++sam_key_off;
                if (ch == 9U && hi == 0x90U && m[2] > 0U) ++sam_pad_on;
            }
        }
        CHECK(sam_key_on == 2 && sam_key_off == 2 && sam_pad_on >= 1);
        CHECK(!b_v31.has_fault());
        tu::assert_app_runtime_flash_safety(b_v31, fw);
    }
}

// ============================================================================
// CUJ-51: Group 6 Flash Pruning — Arp Note-List Rebuild (K2) & 32-bit udiv Parity (K3)
// ============================================================================
void test_cuj51_group6_arp_rebuild_and_udiv_parity(const MpkFirmwareImage& fw,
                                                   const MpkFirmwareImage& stock) {
    constexpr uint32_t kArpListA      = 0x2000'16C8U;
    constexpr uint32_t kArpListB      = 0x2000'1D18U;
    constexpr uint32_t kArpCfg        = 0x2000'3DD8U;
    constexpr uint32_t kLiveBpmU16    = 0x2000'3DE8U;
    constexpr uint32_t kMidiClkPeriod = 0x2000'3EE0U;
    constexpr uint32_t kTick20us      = 0x2000'3F20U;
    constexpr uint32_t kMidiClkPpqn   = 0x2000'3F60U;
    constexpr uint32_t kArpActiveCnt  = 0x2000'3F9CU;
    constexpr uint32_t kArpPhaseCur   = 0x2000'3FA2U;

    auto read_sram_bytes = [](MpkPlayBoard& b, uint32_t addr, uint32_t nbytes) {
        std::vector<uint8_t> out(nbytes, 0U);
        for (uint32_t i = 0U; i < nbytes; ++i) {
            out[i] = b.read_sram_u8(addr + i);
        }
        return out;
    };

    auto select_arp_param = [](MpkPlayBoard& b, uint8_t key_idx) {
        b.button_press(MpkButton::ARP, 18.0);
        b.key_tap(key_idx, 100U, 18.0);
        b.button_release(MpkButton::ARP, 20.0);
    };

    // ---- Part 1a: K2 Exhaustive 72-case Arp Note-List Parity Matrix (6 modes x 4 octaves x 1..3 keys) ----
    {
        MpkPlayBoard b_v31(fw, true);
        MpkPlayBoard b_stock(stock, true);
        b_v31.boot();
        b_stock.boot();
        b_v31.step_ms(20.0);
        b_stock.step_ms(20.0);

        // Set fast division 1/32 (key 6) and enable Arp on both boards
        select_arp_param(b_v31, 6U);
        select_arp_param(b_stock, 6U);
        b_v31.button_tap(MpkButton::ARP);
        b_stock.button_tap(MpkButton::ARP);
        CHECK(b_v31.read_sram_u8(kArpCfg + 0U) == 1U);
        CHECK(b_stock.read_sram_u8(kArpCfg + 0U) == 1U);

        // Non-sorted press order {7 (G3), 0 (C3), 4 (E3)} with distinct velocities so ORDER != UP
        // and every entry's velocity byte is verified bit-for-bit.
        const std::array<uint8_t, 3> kKeys = {7U, 0U, 4U};
        const std::array<uint8_t, 3> kVels = {110U, 80U, 95U};
        std::array<std::array<std::vector<uint8_t>, 3>, 4> mode0_lists{};
        int matrix_cases = 0;

        for (uint8_t mode = 0U; mode < 6U; ++mode) {
            select_arp_param(b_v31, static_cast<uint8_t>(8U + mode));
            select_arp_param(b_stock, static_cast<uint8_t>(8U + mode));
            CHECK(b_v31.read_sram_u8(kArpCfg + 3U) == mode);
            CHECK(b_stock.read_sram_u8(kArpCfg + 3U) == mode);

            for (uint8_t oct = 0U; oct < 4U; ++oct) {
                select_arp_param(b_v31, static_cast<uint8_t>(15U + oct));
                select_arp_param(b_stock, static_cast<uint8_t>(15U + oct));
                CHECK(b_v31.read_sram_u8(kArpCfg + 4U) == oct);
                CHECK(b_stock.read_sram_u8(kArpCfg + 4U) == oct);

                // Edge case: 0 keys held
                CHECK(b_v31.core().mem_read16(kArpActiveCnt) == 0U);
                CHECK(b_stock.core().mem_read16(kArpActiveCnt) == 0U);

                for (size_t kc = 1U; kc <= 3U; ++kc) {
                    const uint8_t key = kKeys[kc - 1U];
                    const uint8_t vel = kVels[kc - 1U];
                    b_v31.key_press(key, vel);
                    b_stock.key_press(key, vel);

                    const uint16_t cnt_v31   = b_v31.core().mem_read16(kArpActiveCnt);
                    const uint16_t cnt_stock = b_stock.core().mem_read16(kArpActiveCnt);
                    CHECK(cnt_v31 == cnt_stock);

                    const uint32_t base_notes = static_cast<uint32_t>(kc) * (static_cast<uint32_t>(oct) + 1U);
                    uint32_t exp_notes = base_notes;
                    if (mode == 2U && base_notes >= 3U) exp_notes = 2U * base_notes - 2U;
                    else if (mode == 3U) exp_notes = 2U * base_notes;
                    CHECK(cnt_v31 == static_cast<uint16_t>(exp_notes * 2U));

                    const auto list_b_v31   = read_sram_bytes(b_v31, kArpListB, static_cast<uint32_t>(cnt_v31) * 4U);
                    const auto list_b_stock = read_sram_bytes(b_stock, kArpListB, static_cast<uint32_t>(cnt_stock) * 4U);
                    CHECK(list_b_v31 == list_b_stock);

                    // Mode 5 (RAND) must produce the 100% identical (note, is_on) sequence to Mode 0 (UP)
                    // (byte 3 velocity can vary by +/-1 across separate key presses due to matrix scan phase,
                    // while all 4 bytes including exact velocity are verified above against lockstep stock v00.23).
                    if (mode == 0U) {
                        mode0_lists[oct][kc - 1U] = list_b_v31;
                    } else if (mode == 5U) {
                        const auto& ref = mode0_lists[oct][kc - 1U];
                        CHECK(list_b_v31.size() == ref.size());
                        for (size_t off = 0U; off < list_b_v31.size(); off += 4U) {
                            CHECK(list_b_v31[off + 0U] == ref[off + 0U]);
                            CHECK(list_b_v31[off + 1U] == ref[off + 1U]);
                            CHECK(list_b_v31[off + 2U] == ref[off + 2U]);
                        }
                    }

                    // For kc == 1 (first note pressed -> step idx == 0), scheduler copies LIST_B -> LIST_A;
                    // verify LIST_A matches stock byte-for-byte for modes 0..4 and as an exact multiset for mode 5.
                    if (kc == 1U) {
                        b_v31.step_ms(5.0);
                        b_stock.step_ms(5.0);
                        const uint16_t ph_v31   = b_v31.core().mem_read16(kArpPhaseCur);
                        const uint16_t ph_stock = b_stock.core().mem_read16(kArpPhaseCur);
                        if (ph_v31 == cnt_v31 && ph_stock == cnt_stock) {
                            const auto list_a_v31   = read_sram_bytes(b_v31, kArpListA, static_cast<uint32_t>(cnt_v31) * 4U);
                            const auto list_a_stock = read_sram_bytes(b_stock, kArpListA, static_cast<uint32_t>(cnt_stock) * 4U);
                            if (mode < 5U) {
                                CHECK(list_a_v31 == list_a_stock);
                            } else {
                                auto collect_pairs = [](const std::vector<uint8_t>& buf) {
                                    std::vector<uint32_t> evs;
                                    for (size_t off = 0U; off + 4U <= buf.size(); off += 4U) {
                                        evs.push_back(static_cast<uint32_t>(buf[off]) |
                                                      (static_cast<uint32_t>(buf[off + 1U]) << 8U) |
                                                      (static_cast<uint32_t>(buf[off + 2U]) << 16U) |
                                                      (static_cast<uint32_t>(buf[off + 3U]) << 24U));
                                    }
                                    std::sort(evs.begin(), evs.end());
                                    return evs;
                                };
                                CHECK(collect_pairs(list_a_v31) == collect_pairs(list_b_v31));
                            }
                        }
                    }
                    ++matrix_cases;
                }

                // Release all 3 held keys and confirm clean empty rebuild
                for (int kc = 2; kc >= 0; --kc) {
                    b_v31.key_release(kKeys[static_cast<size_t>(kc)]);
                    b_stock.key_release(kKeys[static_cast<size_t>(kc)]);
                }
                CHECK(b_v31.core().mem_read16(kArpActiveCnt) == 0U);
                CHECK(b_stock.core().mem_read16(kArpActiveCnt) == 0U);
                (void)b_v31.drain_usb_midi();
                (void)b_stock.drain_usb_midi();
            }
        }
        CHECK(matrix_cases == 72);
        CHECK(!b_v31.has_fault());
        CHECK(!b_stock.has_fault());
        tu::assert_app_runtime_flash_safety(b_v31, fw);
    }

    // ---- Part 1b: Live Arp MIDI Output Pitch Sequence Verification across ALL 6 Modes (2 octaves) ----
    {
        MpkPlayBoard b(fw, true);
        b.boot();
        b.step_ms(20.0);
        select_arp_param(b, 6U);   // 1/32 division (62.5 ms/step at 120 BPM)
        select_arp_param(b, 16U);  // 2 octaves (oct = 1)
        b.button_tap(MpkButton::ARP);
        CHECK(b.read_sram_u8(kArpCfg + 0U) == 1U);

        // Held keys pressed in order {7=G3(55), 0=C3(48), 4=E3(52)} across 2 octaves (+12 -> 60, 64, 67)
        const std::array<std::vector<uint8_t>, 5> kExpectedCycles = {{
            {48U, 52U, 55U, 60U, 64U, 67U},                                         // 0: UP
            {67U, 64U, 60U, 55U, 52U, 48U},                                         // 1: DOWN
            {48U, 52U, 55U, 60U, 64U, 67U, 64U, 60U, 55U, 52U},                     // 2: EXCL
            {48U, 52U, 55U, 60U, 64U, 67U, 67U, 64U, 60U, 55U, 52U, 48U},           // 3: INCL
            {55U, 48U, 52U, 67U, 60U, 64U},                                         // 4: ORDER
        }};
        const std::set<uint8_t> kAllowedPitches = {48U, 52U, 55U, 60U, 64U, 67U};

        for (uint8_t mode = 0U; mode < 6U; ++mode) {
            select_arp_param(b, static_cast<uint8_t>(8U + mode));
            (void)b.drain_usb_midi();
            b.key_press(7U, 100U);
            b.key_press(0U, 100U);
            b.key_press(4U, 100U);
            b.step_ms(1700.0);
            b.key_release(4U);
            b.key_release(0U);
            b.key_release(7U);
            b.step_ms(30.0);

            std::vector<uint8_t> pitches;
            for (const auto& m : b.drain_usb_midi()) {
                if (m.size() == 3U && (m[0] & 0xF0U) == 0x90U && m[2] > 0U) {
                    pitches.push_back(m[1]);
                }
            }
            CHECK(pitches.size() >= 12U);
            if (mode < 5U) {
                const auto& cyc = kExpectedCycles[mode];
                auto it = std::search(pitches.begin(), pitches.end(), cyc.begin(), cyc.end());
                if (it == pitches.end()) {
                    std::ostringstream oss;
                    oss << "CUJ-51 Part 1b mode=" << int(mode) << " got " << pitches.size() << " pitches:";
                    for (uint8_t p : pitches) oss << " " << int(p);
                    throw tu::AssertFailure(oss.str());
                }
            } else {
                for (uint8_t p : pitches) {
                    CHECK(kAllowedPitches.count(p) == 1U);
                }
            }
        }
        CHECK(!b.has_fault());
        tu::assert_app_runtime_flash_safety(b, fw);
    }

    // ---- Part 2a: K3 Keybed Velocity Interpolation udiv Parity (all 4 segments, white & black keys) ----
    {
        MpkPlayBoard b_v31(fw, true);
        MpkPlayBoard b_stock(stock, true);
        b_v31.boot();
        b_stock.boot();
        b_v31.step_ms(20.0);
        b_stock.step_ms(20.0);

        auto measure_key_vel = [](MpkPlayBoard& b, uint8_t key_idx, uint32_t dt_ticks) -> uint8_t {
            (void)b.drain_usb_midi();
            b.set_key_break(key_idx, true);
            b.step_ticks(dt_ticks);
            b.set_key_make(key_idx, true);
            b.step_ticks(20U);
            b.key_release(key_idx);
            uint8_t got_vel = 0U;
            for (const auto& m : b.drain_usb_midi()) {
                if (m.size() == 3U && (m[0] & 0xF0U) == 0x90U && m[2] > 0U) {
                    got_vel = m[2];
                }
            }
            return got_vel;
        };

        // Test white key (0=C3) and black key (1=C#3, 0.9x scaled) across all 4 piecewise segments + boundaries
        const std::array<uint32_t, 11> kDeltas = {
            60U, 100U, 140U, 141U, 300U, 400U, 700U, 1000U, 2500U, 4800U, 6000U
        };
        for (uint8_t key_idx : {uint8_t{0U}, uint8_t{1U}}) {
            uint8_t prev_vel = 127U;
            std::set<uint8_t> distinct_vels;
            for (uint32_t dt : kDeltas) {
                const uint8_t v_v31   = measure_key_vel(b_v31, key_idx, dt);
                const uint8_t v_stock = measure_key_vel(b_stock, key_idx, dt);
                CHECK(v_v31 > 0U && v_v31 <= 127U);
                CHECK(v_v31 == v_stock);
                CHECK(v_v31 <= prev_vel);
                prev_vel = v_v31;
                distinct_vels.insert(v_v31);
            }
            CHECK(distinct_vels.size() >= 6U);
            CHECK(measure_key_vel(b_v31, key_idx, 100U) == 127U);
            CHECK(measure_key_vel(b_v31, key_idx, 6000U) == 8U);
        }
        CHECK(!b_v31.has_fault());
        CHECK(!b_stock.has_fault());
        tu::assert_app_runtime_flash_safety(b_v31, fw);
    }

    // ---- Part 2b: K3 External USB-MIDI 0xF8 Clock udiv BPM Parity (60/120/200 BPM + zero/giant delta) ----
    {
        MpkPlayBoard b_v31(fw, true);
        MpkPlayBoard b_stock(stock, true);
        b_v31.boot();
        b_stock.boot();
        b_v31.step_ms(20.0);
        b_stock.step_ms(20.0);

        // Select External Clock (ARP + key 24 -> cfg[7] == 1) on both boards
        select_arp_param(b_v31, 24U);
        select_arp_param(b_stock, 24U);
        CHECK(b_v31.read_sram_u8(kArpCfg + 7U) == 1U);
        CHECK(b_stock.read_sram_u8(kArpCfg + 7U) == 1U);

        const uint8_t kClockPkt[4] = {0x0FU, 0xF8U, 0x00U, 0x00U};
        auto send_clock_pulse = [&](MpkPlayBoard& b) {
            CHECK(b.queue_usb_midi_rx_packets(kClockPkt, sizeof(kClockPkt)));
        };

        // Prime external clock lock with initial 0xF8 pulse (sets RAM_EXT_MIDI_CLK_ACTIVE=1, PPQN=0)
        send_clock_pulse(b_v31);
        send_clock_pulse(b_stock);
        b_v31.step_ms(2.0);
        b_stock.step_ms(2.0);

        // Feed 24 pulses per beat at 60 BPM (1000 ms), 120 BPM (500 ms), 200 BPM (300 ms)
        struct BpmCase {
            uint16_t expected_bpm;
            uint32_t beat_ticks;  // 50 kHz ticks per quarter note (24 PPQN)
        };
        const std::array<BpmCase, 3> kBpmCases = {{
            {60U,  50000U},
            {120U, 25000U},
            {200U, 15000U},
        }};

        for (const auto& tc : kBpmCases) {
            // Run 2 consecutive beats so the second beat measures exact steady-state period
            for (int beat = 0; beat < 2; ++beat) {
                uint32_t accum = 0U;
                for (uint32_t p = 1U; p <= 24U; ++p) {
                    const uint32_t target = (tc.beat_ticks * p) / 24U;
                    const uint32_t step = target - accum;
                    accum = target;
                    b_v31.step_ticks(step);
                    b_stock.step_ticks(step);
                    send_clock_pulse(b_v31);
                    send_clock_pulse(b_stock);
                }
            }
            b_v31.step_ms(2.0);
            b_stock.step_ms(2.0);
            const uint16_t bpm_v31   = b_v31.core().mem_read16(kLiveBpmU16);
            const uint16_t bpm_stock = b_stock.core().mem_read16(kLiveBpmU16);
            CHECK(bpm_v31 == bpm_stock);
            CHECK(bpm_v31 >= static_cast<uint16_t>(tc.expected_bpm - 1U) &&
                  bpm_v31 <= static_cast<uint16_t>(tc.expected_bpm + 1U));
        }

        // Edge case 1: Zero-delta (now == RAM_MIDI_CLK_PERIOD_TICK on 24th 0xF8 pulse):
        // hardware udiv guard MUST return 0 with ZERO divide-by-zero fault!
        {
            b_v31.core().mem_write32(kMidiClkPpqn, 47U);
            b_v31.core().mem_write16(kLiveBpmU16, 123U);
            send_clock_pulse(b_v31);
            for (int t = 0; t < 100 && b_v31.core().mem_read32(kMidiClkPpqn) == 47U; ++t) {
                const uint64_t next_t =
                    (static_cast<uint64_t>(b_v31.core().mem_read32(kTick20us + 4U)) << 32) |
                    static_cast<uint64_t>(b_v31.core().mem_read32(kTick20us));
                const uint64_t eq_t = next_t + 1ULL;
                b_v31.core().mem_write32(kMidiClkPeriod, static_cast<uint32_t>(eq_t & 0xFFFFFFFFULL));
                b_v31.core().mem_write32(kMidiClkPeriod + 4U, static_cast<uint32_t>(eq_t >> 32));
                b_v31.step_ticks(1U);
            }
            CHECK(b_v31.core().mem_read32(kMidiClkPpqn) == 48U);
            CHECK(!b_v31.has_fault());
            CHECK(b_v31.core().mem_read16(kLiveBpmU16) == 0U);
        }

        // Edge case 2: Giant-delta (delta >= 2^32 ticks, r3 != 0): MUST return 0 identically to stock, ZERO fault!
        {
            for (MpkPlayBoard* bp : {&b_v31, &b_stock}) {
                bp->core().mem_write32(kMidiClkPpqn, 71U);
                bp->core().mem_write16(kLiveBpmU16, 123U);
                const uint32_t cur_lo = bp->core().mem_read32(kTick20us);
                const uint32_t cur_hi = bp->core().mem_read32(kTick20us + 4U);
                bp->core().mem_write32(kMidiClkPeriod, cur_lo);
                bp->core().mem_write32(kMidiClkPeriod + 4U, cur_hi);
                bp->core().mem_write32(kTick20us + 4U, cur_hi + 2U);  // +2 * 2^32 ticks (> 47 hours)
                send_clock_pulse(*bp);
                bp->step_ms(3.0);
                CHECK(bp->core().mem_read32(kMidiClkPpqn) == 72U);
                CHECK(!bp->has_fault());
                CHECK(bp->core().mem_read16(kLiveBpmU16) == 0U);
            }
        }
        tu::assert_app_runtime_flash_safety(b_v31, fw);
    }

    // ---- Part 3: K2 Defensive 404-Entry Bounds Guard (malformed cfg[4]=127 & ORDER ord=250) ----
    {
        MpkPlayBoard b(fw, true);
        b.boot();
        b.step_ms(20.0);

        constexpr uint32_t kOledStrFmtBuf = 0x2000'2368U;  // Immediately follows RAM_ARP_NOTE_LIST_B (404 x 4 B)
        constexpr uint32_t kKeyStatesBase = 0x2000'2380U;
        constexpr uint32_t kSentinelWord  = 0xA55A'C33CU;

        // Enable Arp and plant sentinel right past entry 403 of RAM_ARP_NOTE_LIST_B
        b.button_tap(MpkButton::ARP);
        CHECK(b.read_sram_u8(kArpCfg + 0U) == 1U);
        b.core().mem_write32(kOledStrFmtBuf, kSentinelWord);
        b.core().mem_write32(kOledStrFmtBuf + 4U, kSentinelWord);

        // Case 3a: Malformed octs = 127 in INCL mode (mode 3) with 3 held keys -> Pass 2 & Pass 3 hit 404 cap
        b.core().mem_write8(kArpCfg + 3U, 3U);    // INCL
        b.core().mem_write8(kArpCfg + 4U, 127U);  // Malformed huge octave count
        b.key_press(0U, 100U);
        b.key_press(4U, 100U);
        b.key_press(7U, 100U);
        const uint16_t cap_cnt = b.core().mem_read16(kArpActiveCnt);
        CHECK(cap_cnt == 404U);
        CHECK(b.core().mem_read32(kOledStrFmtBuf) == kSentinelWord);
        CHECK(b.core().mem_read32(kOledStrFmtBuf + 4U) == kSentinelWord);
        CHECK(!b.has_fault());

        // Release keys and restore valid octs before ORDER OOB test
        b.key_release(7U);
        b.key_release(4U);
        b.key_release(0U);
        b.core().mem_write8(kArpCfg + 4U, 3U);

        // Case 3b: Malformed huge ord = 250 (idx = 498 -> 0x200024E0) in ORDER mode (mode 4):
        // Pass 1 MUST skip OOB slot without touching RAM_OLED_STR_FMT_BUF or key_states[11] (0x200024E0).
        constexpr uint32_t kOobOrdAddr = kArpListB + (250U - 1U) * 8U;  // 0x200024E0
        b.core().mem_write32(kOledStrFmtBuf, kSentinelWord);
        b.core().mem_write32(kOobOrdAddr, kSentinelWord);
        b.core().mem_write8(kKeyStatesBase + 5U * 32U + 0x1AU, 250U);  // Malformed ord=250 on key 5
        b.core().mem_write8(kKeyStatesBase + 5U * 32U + 0x1BU, 250U);
        b.core().mem_write8(kKeyStatesBase + 2U * 32U + 0x1AU, 1U);    // Valid ord=1 on key 2
        b.core().mem_write8(kKeyStatesBase + 2U * 32U + 0x1BU, 1U);
        // Hold ARP + tap key 12 (mode = 4 ORDER) to directly invoke keybed_dispatch_note_event
        select_arp_param(b, 12U);
        CHECK(b.read_sram_u8(kArpCfg + 3U) == 4U);
        CHECK(b.core().mem_read16(kArpActiveCnt) <= 404U);
        CHECK(b.core().mem_read16(kArpActiveCnt) == 8U);  // Only the 1 valid key x 4 octaves x 2 events
        CHECK(b.core().mem_read32(kOledStrFmtBuf) == kSentinelWord);
        CHECK(b.core().mem_read32(kOobOrdAddr) == kSentinelWord);
        CHECK(!b.has_fault());
        tu::assert_app_runtime_flash_safety(b, fw);
    }
}

// ============================================================================
// CUJ-52: Quantization Upgrades (#1 Wrap-Before-Clamp, #4 Soft Quantize + 700 ms
//         OLED Toast & Pad Cancel, #5 Clean Legato Overlap Auto-Trim)
// ============================================================================
void test_cuj52_quantize_upgrades_end_to_end(const MpkFirmwareImage& fw) {
    MpkPlayBoard b(fw, true);
    TimedCapture cap;
    cap.attach(b);
    b.boot();
    b.button_tap(MpkButton::INTERNAL_SOUNDS);
    set_bpm_via_tap_encoder(b, 240U);  // 1 bar = 1000 ms, 1 beat = 250 ms, 1 tick = 10.417 ms
    b.step_ms(1300.0);  // Let BPM toast expire

    auto lit_range = [](const std::array<uint8_t, Ssd1306Display::FB_SIZE>& fb,
                        uint16_t page_off, uint8_t x0, uint8_t x1) {
        int lit = 0;
        for (uint8_t x = x0; x <= x1; ++x) {
            if (fb[page_off + x] != 0U) ++lit;
        }
        return lit;
    };

    auto check_sticky_quant_screen = [&](const std::array<uint8_t, Ssd1306Display::FB_SIZE>& fb,
                                         bool expect_hard_100, bool expect_off) {
        // Row 0: "QUANTIZE" at x=0..47, right-aligned "OFF" (x=110), "SOFT 50%"/"SOFT 75%" (x=80), or "HARD 100%" (x=74)
        CHECK(lit_range(fb, 0U, 0U, 47U) >= 24);
        CHECK(lit_range(fb, 0U, 110U, 126U) >= 10);
        if (expect_off) {
            CHECK(lit_range(fb, 0U, 48U, 109U) == 0);
        } else if (expect_hard_100) {
            CHECK(lit_range(fb, 0U, 48U, 73U) == 0);
            CHECK(lit_range(fb, 0U, 74U, 79U) >= 2);
            CHECK(lit_range(fb, 0U, 74U, 126U) >= 28);
        } else {
            CHECK(lit_range(fb, 0U, 48U, 79U) == 0);
            CHECK(lit_range(fb, 0U, 80U, 85U) >= 2);
            CHECK(lit_range(fb, 0U, 80U, 126U) >= 24);
        }
        // Row 1 left: division label ("1/4".."1/16T" or "---") at x=0..29
        if (expect_off) {
            CHECK(lit_range(fb, 128U, 0U, 17U) >= 8);
            CHECK(lit_range(fb, 128U, 18U, 73U) == 0);  // NO 4-segment bar!
        } else {
            CHECK(lit_range(fb, 128U, 0U, 29U) >= 10);
            CHECK(lit_range(fb, 128U, 30U, 73U) == 0);  // NO 4-segment bar!
        }
        // Row 1 right: "SWING XX%" at x=74..126
        CHECK(lit_range(fb, 128U, 74U, 126U) >= 28);
        // Row 2: completely blank breathing room
        CHECK(lit_range(fb, 256U, 0U, 127U) == 0);
        // Row 3: live metronome beat bars
        int8_t active_step = -1;
        CHECK(is_page3_metro_bars_vram(fb, 4U, &active_step));
        CHECK(active_step >= 0 && active_step < 4);
    };

    // ---- Part A: Key cycle 50%->75%->100%->OFF, cross-key reset, sticky Quantize OLED (NO 4-seg bar,
    //              NO 700 ms timeout!), live Page 3 metro bars, instant NR release, instant Pad cancel ----
    {
        b.button_press(MpkButton::NOTE_REPEAT, 20.0);

        // Tap C3 (1/4) -> 50%
        b.key_tap(0U, 100U, 20.0);
        b.step_ms(20.0);
        const auto fb50 = b.oled_ram_framebuffer();
        check_sticky_quant_screen(fb50, false, false);

        // Hold NR past 1.0 s -> MUST STAY sticky on Quantize screen (NO 700 ms timeout!) with live Page 3 metro bars!
        b.step_ms(1050.0);
        const auto fb50_later = b.oled_ram_framebuffer();
        check_sticky_quant_screen(fb50_later, false, false);
        CHECK(std::memcmp(fb50.data(), fb50_later.data(), 384U) == 0);  // Top 3 pages rock-steady!
        b.step_ms(260.0);
        const auto fb50_beat2 = b.oled_ram_framebuffer();
        check_sticky_quant_screen(fb50_beat2, false, false);
        CHECK(std::memcmp(fb50_later.data() + 384U, fb50_beat2.data() + 384U, 128U) != 0);

        // Tap C3 again -> 75% (distinct right-aligned strength text)
        b.key_tap(0U, 100U, 20.0);
        b.step_ms(20.0);
        const auto fb75 = b.oled_ram_framebuffer();
        check_sticky_quant_screen(fb75, false, false);
        CHECK(std::memcmp(fb50.data() + 110U, fb75.data() + 110U, 18U) != 0);

        // Tap C3 again -> 100% (4-char "100%" at x=104..126)
        b.key_tap(0U, 100U, 20.0);
        b.step_ms(20.0);
        check_sticky_quant_screen(b.oled_ram_framebuffer(), true, false);

        // Tap C3 again -> OFF ("---" at x=0..17, "OFF" at x=110..126)
        b.key_tap(0U, 100U, 20.0);
        b.step_ms(20.0);
        check_sticky_quant_screen(b.oled_ram_framebuffer(), false, true);

        // Cross-key reset: C3 3x (100%) then F3 (1/16T) -> resets directly to 50%!
        b.key_tap(0U, 100U, 15.0);
        b.key_tap(0U, 100U, 15.0);
        b.key_tap(0U, 100U, 15.0);
        b.key_tap(5U, 100U, 20.0);  // F3 = 1/16T -> 50%
        b.step_ms(20.0);
        const auto fb_16t_50 = b.oled_ram_framebuffer();
        check_sticky_quant_screen(fb_16t_50, false, false);
        CHECK(lit_range(fb_16t_50, 128U, 0U, 29U) >= 18);  // 5-char "1/16T"

        // Release NR -> returns IMMEDIATELY (0 ms wait!) to Stock Idle with "Q1/16T 50%" top-left & "001" top-right!
        b.button_release(MpkButton::NOTE_REPEAT, 20.0);
        b.step_ms(25.0);
        const auto idle_after = b.oled_ram_framebuffer();
        CHECK(lit_range(idle_after, 0U, 0U, 59U) >= 24);
        CHECK(lit_range(idle_after, 0U, 60U, 109U) == 0);
        CHECK(lit_range(idle_after, 0U, 110U, 126U) >= 8);

        // Instant Pad Cancel (0 ms arming delay): NR held + tap C3 (sticky Quantize active) + strike empty Pad 0!
        b.button_press(MpkButton::NOTE_REPEAT, 20.0);
        b.key_tap(0U, 100U, 15.0);  // Q1/4 50%, sticky Quantize active
        b.step_ms(15.0);
        check_sticky_quant_screen(b.oled_ram_framebuffer(), false, false);
        b.pad_strike(0U, 0.80f, 20.0, 20.0);  // Instant cancel & arm!
        const auto arm_fb = b.oled_ram_framebuffer();
        CHECK(is_looper_arm_vram(arm_fb) || is_fullscreen_bar_vram(arm_fb));
        b.button_release(MpkButton::NOTE_REPEAT, 20.0);
        b.button_tap(MpkButton::NOTE_REPEAT, 18.0, 25.0);  // Cancel armed slot
    }

    // Helper: set exact quantize division & strength cleanly
    auto set_quant_mode = [&](uint8_t key_idx, uint8_t strength) {
        b.button_press(MpkButton::NOTE_REPEAT, 20.0);
        const uint8_t other = (key_idx == 0U) ? 1U : 0U;
        b.key_tap(other, 100U, 15.0);
        if (strength == 0U) {
            b.key_tap(other, 100U, 15.0);
            b.key_tap(other, 100U, 15.0);
            b.key_tap(other, 100U, 15.0);
        } else {
            for (uint8_t s = 0U; s < strength; ++s) {
                b.key_tap(key_idx, 100U, 15.0);
            }
        }
        b.button_release(MpkButton::NOTE_REPEAT, 20.0);
        b.step_ms(25.0);
    };

    // ---- Part B: #1 Wrap-Before-Clamp End-to-End (1.15-bar trimmed loop, early Beat-1 note at ~94t held 160 ms) ----
    {
        set_quant_mode(0U, 3U);  // Q1/4 100%
        const auto rs = arm_slot_and_enter_recording(b, cap, 0U);
        auto step_to_ms = [&](double target_ms) {
            const double cur = ticks_to_ms(b.tick_count() - rs.rec_start_tick);
            if (target_ms > cur) b.step_ms(target_ms - cur);
        };
        // Press C3 at 960 ms (~93t..94t after Break->Make, strictly < 96t) and hold across bar boundary until 1145 ms (~170 ms)
        step_to_ms(960.0);
        b.key_press(0U, 105U);
        step_to_ms(1145.0);
        b.key_release(0U);
        step_to_ms(1165.0);  // 1.165 bars (< 1.5 -> is_trim = 1, length = 1000 ms / 96t)
        b.button_tap(MpkButton::NOTE_REPEAT, 18.0, 20.0);

        b.step_ms(500.0);  // Mid-bar before next loop wrap
        cap.clear();
        b.step_ms(1500.0);  // Full loop + >500 ms tail so Beat-1 Note-On and matching Note-Off both land cleanly
        const auto ons = filter_note_ons(cap.usb, 1U);
        const auto offs = filter_note_offs(cap.usb, 1U);
        CHECK(!ons.empty() && !offs.empty());
        // Find matched C3 Note-On -> Note-Off pair and verify full ~170 ms duration (NOT chopped to ~20 ms!)
        double found_dur_ms = -1.0;
        for (const auto& on : ons) {
            if (on.note != 48U) continue;
            for (const auto& off : offs) {
                if (off.note == 48U && off.tick > on.tick) {
                    found_dur_ms = ticks_to_ms(off.tick - on.tick);
                    break;
                }
            }
            if (found_dur_ms > 0.0) break;
        }
        CHECK(found_dur_ms >= 110.0 && found_dur_ms <= 220.0);
        // Delete Loop 1 (NR + 4.1 s hold Pad 0)
        b.button_press(MpkButton::NOTE_REPEAT, 20.0);
        b.set_pad_pressure(0U, 0.80f);
        b.step_ms(4150.0);
        b.set_pad_pressure(0U, 0.0f);
        b.button_release(MpkButton::NOTE_REPEAT, 25.0);
    }

    // ---- Part C: #4 Soft Quantize 50% vs 100% Playback Timing ----
    {
        auto record_and_measure_gap_ms = [&](uint8_t strength) -> double {
            set_quant_mode(0U, strength);  // Q1/4 @ strength
            const auto rs = arm_slot_and_enter_recording(b, cap, 0U);
            auto step_to_ms = [&](double target_ms) {
                const double cur = ticks_to_ms(b.tick_count() - rs.rec_start_tick);
                if (target_ms > cur) b.step_ms(target_ms - cur);
            };
            // Hit C3 right on Beat 2 (~250 ms = 24t -> stays on 24t at both 50% and 100%)
            step_to_ms(242.0);
            b.key_tap(0U, 100U, 25.0);
            // Hit E3 ~8t early before Beat 3 (~416 ms = 40t -> 44t = 458 ms @ 50%, 48t = 500 ms @ 100%)
            step_to_ms(408.0);
            b.key_tap(4U, 100U, 25.0);
            step_to_ms(720.0);
            b.button_tap(MpkButton::NOTE_REPEAT, 18.0, 20.0);  // Commit 1-bar loop

            b.step_ms(300.0);
            cap.clear();
            b.step_ms(1300.0);
            const auto ons = filter_note_ons(cap.usb, 1U);
            double gap = -1.0;
            for (size_t i = 0; i + 1 < ons.size(); ++i) {
                if (ons[i].note == 48U && ons[i + 1].note == 52U) {
                    gap = ticks_to_ms(ons[i + 1].tick - ons[i].tick);
                    break;
                }
            }
            // Delete Loop 1
            b.button_press(MpkButton::NOTE_REPEAT, 20.0);
            b.set_pad_pressure(0U, 0.80f);
            b.step_ms(4150.0);
            b.set_pad_pressure(0U, 0.0f);
            b.button_release(MpkButton::NOTE_REPEAT, 25.0);
            return gap;
        };

        const double gap50 = record_and_measure_gap_ms(1U);
        const double gap100 = record_and_measure_gap_ms(3U);
        CHECK(gap50 >= 185.0 && gap50 <= 230.0);    // ~208 ms (pulled halfway from 166 ms toward 250 ms!)
        CHECK(gap100 >= 235.0 && gap100 <= 265.0);  // ~250 ms (hard snap to Beat 2!)
        CHECK(gap100 - gap50 >= 20.0);
    }

    // ---- Part D: #5 Same-Pitch Overlap Auto-Trim (Quant ON + Quant OFF) & Polyphonic Chord Preservation ----
    {
        // D1. Quant ON (Q1/8 100%, step = 12t = 125 ms): C3 held Beat 2 (24t) for ~135 ms (13t)
        //     + C3 struck at ~395 ms (~38t -> snaps back to 36t = 375 ms!)
        //     -> First C3 auto-trimmed to 11t (~114.6 ms) so Note-Off strictly precedes second Note-On!
        set_quant_mode(2U, 3U);  // Q1/8 100%
        {
            const auto rs = arm_slot_and_enter_recording(b, cap, 0U);
            auto step_to_ms = [&](double target_ms) {
                const double cur = ticks_to_ms(b.tick_count() - rs.rec_start_tick);
                if (target_ms > cur) b.step_ms(target_ms - cur);
            };
            step_to_ms(242.0);
            b.key_press(0U, 100U);  // C3 @ ~24t (250 ms)
            step_to_ms(385.0);
            b.key_release(0U);      // dur ~ 13t
            step_to_ms(395.0);
            b.key_tap(0U, 105U, 80.0);  // C3 @ ~38t..39t -> snaps back to 36t (375 ms)!
            step_to_ms(720.0);
            b.button_tap(MpkButton::NOTE_REPEAT, 18.0, 20.0);

            b.step_ms(300.0);
            cap.clear();
            b.step_ms(1300.0);
            // Collect chronological Ch 2 C3 Note-On / Note-Off events
            std::vector<std::pair<bool, uint64_t>> evs;
            for (const auto& m : cap.usb) {
                if (m.bytes.size() == 3U && (m.bytes[0] & 0x0FU) == 1U && m.bytes[1] == 48U) {
                    const uint8_t st = m.bytes[0] & 0xF0U;
                    if (st == 0x90U && m.bytes[2] > 0U) evs.push_back({true, m.tick});
                    else if (st == 0x80U || (st == 0x90U && m.bytes[2] == 0U)) evs.push_back({false, m.tick});
                }
            }
            bool saw_clean_legato = false;
            for (size_t i = 0; i + 2 < evs.size(); ++i) {
                if (evs[i].first && !evs[i + 1].first && evs[i + 2].first) {
                    const double off_to_on2_ms = ticks_to_ms(evs[i + 2].second - evs[i + 1].second);
                    const double on1_to_on2_ms = ticks_to_ms(evs[i + 2].second - evs[i].second);
                    if (std::abs(on1_to_on2_ms - 125.0) < 20.0 && off_to_on2_ms >= 5.0) {
                        saw_clean_legato = true;
                        break;
                    }
                }
            }
            CHECK(saw_clean_legato);
            b.button_press(MpkButton::NOTE_REPEAT, 20.0);
            b.set_pad_pressure(0U, 0.80f);
            b.step_ms(4150.0);
            b.set_pad_pressure(0U, 0.0f);
            b.button_release(MpkButton::NOTE_REPEAT, 25.0);
        }

        // D2. Quant OFF: full-bar drone C3 gets clean 1-tick wrap Note-Off + polyphonic chord (C3+E3+G3) preserved!
        set_quant_mode(0U, 0U);  // Quant OFF
        {
            const auto rs = arm_slot_and_enter_recording(b, cap, 0U);
            auto step_to_ms = [&](double target_ms) {
                const double cur = ticks_to_ms(b.tick_count() - rs.rec_start_tick);
                if (target_ms > cur) b.step_ms(target_ms - cur);
            };
            b.key_press(0U, 100U);  // C3 held full bar -> 95t clean wrap
            step_to_ms(100.0);
            b.key_press(4U, 95U);   // E3 overlapping polyphonically
            step_to_ms(200.0);
            b.key_press(7U, 95U);   // G3 overlapping polyphonically
            step_to_ms(550.0);
            b.key_release(4U);      // E3 dur ~ 450 ms
            step_to_ms(650.0);
            b.key_release(7U);      // G3 dur ~ 450 ms
            step_to_ms(1020.0);     // 1.02 bars -> trims to 1000 ms, C3 raw dur >= 96t -> trimmed to 95t!
            b.button_tap(MpkButton::NOTE_REPEAT, 18.0, 20.0);
            b.key_release(0U);

            b.step_ms(950.0);
            cap.clear();
            b.step_ms(2100.0);  // > 2 full cycles
            // Verify C3 has clean Note-Off ~10 ms before next Note-On (NOT same-tick collision!)
            std::vector<std::pair<bool, uint64_t>> c3_evs;
            double e3_dur = -1.0, g3_dur = -1.0;
            uint64_t e3_on = 0U, g3_on = 0U;
            for (const auto& m : cap.usb) {
                if (m.bytes.size() == 3U && (m.bytes[0] & 0x0FU) == 1U) {
                    const bool is_on = ((m.bytes[0] & 0xF0U) == 0x90U && m.bytes[2] > 0U);
                    const bool is_off = ((m.bytes[0] & 0xF0U) == 0x80U ||
                                         ((m.bytes[0] & 0xF0U) == 0x90U && m.bytes[2] == 0U));
                    if (m.bytes[1] == 48U && (is_on || is_off)) c3_evs.push_back({is_on, m.tick});
                    if (m.bytes[1] == 52U && is_on && e3_on == 0U) e3_on = m.tick;
                    if (m.bytes[1] == 52U && is_off && e3_on != 0U && e3_dur < 0.0) e3_dur = ticks_to_ms(m.tick - e3_on);
                    if (m.bytes[1] == 55U && is_on && g3_on == 0U) g3_on = m.tick;
                    if (m.bytes[1] == 55U && is_off && g3_on != 0U && g3_dur < 0.0) g3_dur = ticks_to_ms(m.tick - g3_on);
                }
            }
            bool saw_drone_gap = false;
            for (size_t i = 0; i + 2 < c3_evs.size(); ++i) {
                if (c3_evs[i].first && !c3_evs[i + 1].first && c3_evs[i + 2].first) {
                    const double gap_ms = ticks_to_ms(c3_evs[i + 2].second - c3_evs[i + 1].second);
                    if (gap_ms >= 5.0 && gap_ms <= 25.0) {
                        saw_drone_gap = true;
                        break;
                    }
                }
            }
            CHECK(saw_drone_gap);
            CHECK(e3_dur >= 400.0 && e3_dur <= 500.0);  // Polyphonic E3 untouched!
            CHECK(g3_dur >= 400.0 && g3_dur <= 500.0);  // Polyphonic G3 untouched!
        }
    }

    cap.assert_protocol_invariants(b);
    tu::assert_app_runtime_flash_safety(b, fw);
}

// ============================================================================
// CUJ-53: Idle Screen Alignment & Cleanup (No "Keys"/"Drums", 001 @ x=110,
//         Unified Quantize Badge @ (0,0) Sounds ON & (0,16) Sounds OFF)
// ============================================================================
void test_cuj53_idle_screen_alignment_and_quantize_badge(const MpkFirmwareImage& fw) {
    MpkPlayBoard b(fw, true);
    TimedCapture cap;
    cap.attach(b);
    b.boot();

    auto lit_range = [](const std::array<uint8_t, Ssd1306Display::FB_SIZE>& fb,
                        uint16_t page_off, uint8_t x0, uint8_t x1) {
        int lit = 0;
        for (uint8_t x = x0; x <= x1; ++x) {
            if (fb[page_off + x] != 0U) ++lit;
        }
        return lit;
    };

    // 1. Internal Sounds ON (KEYS mode, Voice 001): NO "Keys " at top-left, "001" flush top-right at x=110..126!
    b.button_tap(MpkButton::INTERNAL_SOUNDS);
    b.step_ms(50.0);
    {
        const auto fb = b.oled_ram_framebuffer();
        CHECK(lit_range(fb, 0U, 0U, 109U) == 0);    // Top-left & x=102..109 completely blank!
        CHECK(lit_range(fb, 0U, 110U, 126U) >= 10); // "001" flush top-right (128 - 18 = 110)
        CHECK(fb[127U] == 0U);                      // Trailing 1 px char gap at col 127
        CHECK(lit_range(fb, 256U, 0U, 100U) >= 20); // Voice name "(Grand) Piano 1" intact on Page 2
    }

    // 2. Switch to DRUMS mode (Kit 001): NO "Drums" at top-left, "001" flush top-right at x=110..126!
    b.button_tap(MpkButton::DRUMS);
    b.step_ms(50.0);
    {
        const auto fb = b.oled_ram_framebuffer();
        CHECK(lit_range(fb, 0U, 0U, 109U) == 0);
        CHECK(lit_range(fb, 0U, 110U, 126U) >= 10);
        CHECK(lit_range(fb, 256U, 0U, 80U) >= 15);  // "Std. Set" intact on Page 2
    }

    // 3. Switch back to KEYS mode, enable Q1/4 50% -> unified badge "Q1/4 50%" flush top-left (0, 0)
    b.button_tap(MpkButton::KEYS);
    b.step_ms(30.0);
    b.button_press(MpkButton::NOTE_REPEAT, 20.0);
    b.key_tap(0U, 100U, 20.0);  // Q1/4 50%
    b.button_release(MpkButton::NOTE_REPEAT, 20.0);
    b.step_ms(750.0);           // Wait for 700 ms toast expiry
    const auto fb_q14_50 = b.oled_ram_framebuffer();
    CHECK(lit_range(fb_q14_50, 0U, 0U, 47U) >= 18);    // "Q1/4 50%" (8 chars = 48 px)
    CHECK(lit_range(fb_q14_50, 0U, 48U, 109U) == 0);
    CHECK(lit_range(fb_q14_50, 0U, 110U, 126U) >= 10); // "001" untouched

    // 4. Switch to Q1/16T 75% (F3 x2) -> "Q1/16T 75%" (10 chars = 60 px) at x=0..59
    b.button_press(MpkButton::NOTE_REPEAT, 20.0);
    b.key_tap(5U, 100U, 20.0);  // Q1/16T 50%
    b.key_tap(5U, 100U, 20.0);  // Q1/16T 75%
    b.button_release(MpkButton::NOTE_REPEAT, 20.0);
    b.step_ms(750.0);
    const auto fb_q16t_75 = b.oled_ram_framebuffer();
    CHECK(lit_range(fb_q16t_75, 0U, 0U, 59U) >= 24);
    CHECK(lit_range(fb_q16t_75, 0U, 60U, 109U) == 0);
    CHECK(lit_range(fb_q16t_75, 0U, 110U, 126U) >= 10);
    CHECK(std::memcmp(fb_q14_50.data(), fb_q16t_75.data(), 60U) != 0);

    // 5. Cycle to Q1/16T 100% (F3 x1) -> bare "Q1/16T" (6 chars = 36 px) at x=0..35, cols 36..109 blank!
    b.button_press(MpkButton::NOTE_REPEAT, 20.0);
    b.key_tap(5U, 100U, 20.0);  // Q1/16T 100%
    b.button_release(MpkButton::NOTE_REPEAT, 20.0);
    b.step_ms(750.0);
    const auto fb_q16t_100 = b.oled_ram_framebuffer();
    CHECK(lit_range(fb_q16t_100, 0U, 0U, 35U) >= 16);
    CHECK(lit_range(fb_q16t_100, 0U, 36U, 109U) == 0);
    CHECK(lit_range(fb_q16t_100, 0U, 110U, 126U) >= 10);

    // 6. Turn Internal Sounds OFF -> Controller idle screen: bare "Q1/16T" at (0, 16), zero overlap with "BPM:120" @ x=65!
    b.button_tap(MpkButton::INTERNAL_SOUNDS);
    b.step_ms(60.0);
    {
        const auto fb = b.oled_ram_framebuffer();
        CHECK(lit_range(fb, 256U, 0U, 35U) >= 16);    // "Q1/16T" at Page 2 x=0..35
        CHECK(lit_range(fb, 256U, 36U, 64U) == 0);    // Clean blank gap before BPM:120
        CHECK(lit_range(fb, 256U, 65U, 110U) >= 18);  // "BPM:120" intact at x=65+
    }

    // 7. Longest badge "Q1/16T 50%" (60 px) on Sounds OFF -> x=0..59 lit, x=60..64 BLANK (5 px gap!), BPM:120 @ x=65 intact!
    b.button_press(MpkButton::NOTE_REPEAT, 20.0);
    b.key_tap(5U, 100U, 20.0);  // OFF
    b.key_tap(5U, 100U, 20.0);  // Q1/16T 50%
    b.button_release(MpkButton::NOTE_REPEAT, 20.0);
    b.step_ms(750.0);
    {
        const auto fb = b.oled_ram_framebuffer();
        CHECK(lit_range(fb, 256U, 0U, 59U) >= 24);    // "Q1/16T 50%" at x=0..59
        CHECK(lit_range(fb, 256U, 60U, 64U) == 0);    // 5 px gap before "BPM:120"!
        CHECK(lit_range(fb, 256U, 65U, 110U) >= 18);  // "BPM:120" completely untouched!
    }

    // 8. Turn Quantize OFF on Sounds OFF -> x=0..64 blank, "BPM:120" untouched!
    b.button_press(MpkButton::NOTE_REPEAT, 20.0);
    b.key_tap(5U, 100U, 20.0);  // 75%
    b.key_tap(5U, 100U, 20.0);  // 100%
    b.key_tap(5U, 100U, 20.0);  // OFF
    b.button_release(MpkButton::NOTE_REPEAT, 20.0);
    b.step_ms(750.0);
    {
        const auto fb = b.oled_ram_framebuffer();
        CHECK(lit_range(fb, 256U, 0U, 64U) == 0);
        CHECK(lit_range(fb, 256U, 65U, 110U) >= 18);
    }

    cap.assert_protocol_invariants(b);
    tu::assert_app_runtime_flash_safety(b, fw);
}

// ============================================================================
// CUJ-54: Shared Swing Quantization (Bidirectional ARP <-> NR Sync, Selected-Loop
//         Exit to Sticky Quantize, & Swung Playback Timing)
// ============================================================================
void test_cuj54_shared_swing_quantization_and_sticky_screen(const MpkFirmwareImage& fw) {
    MpkPlayBoard b(fw, true);
    TimedCapture cap;
    cap.attach(b);
    b.boot();
    b.button_tap(MpkButton::INTERNAL_SOUNDS);
    set_bpm_via_tap_encoder(b, 240U);  // 1 bar = 1000 ms, 1 beat = 250 ms, 1 tick = 10.417 ms
    b.step_ms(1300.0);

    constexpr uint32_t kArpSwingCfg = 0x2000'3DD8U + 5U;

    auto lit_range = [](const std::array<uint8_t, Ssd1306Display::FB_SIZE>& fb,
                        uint16_t page_off, uint8_t x0, uint8_t x1) {
        int lit = 0;
        for (uint8_t x = x0; x <= x1; ++x) {
            if (fb[page_off + x] != 0U) ++lit;
        }
        return lit;
    };

    // 1. Bidirectional Swing Sync: NOTE REPEAT + [G4..B4] updates RAM_LIVE_ARP_NR_CFG[5] & sticky Quantize OLED
    cap.clear();
    b.button_press(MpkButton::NOTE_REPEAT, 20.0);
    b.key_tap(19U, 100U, 20.0);  // G4 = SW 50% (0)
    b.step_ms(20.0);
    CHECK(b.read_sram_u8(kArpSwingCfg) == 0U);
    const auto fb_sw50 = b.oled_ram_framebuffer();
    CHECK(lit_range(fb_sw50, 0U, 0U, 47U) >= 24);     // "QUANTIZE"
    CHECK(lit_range(fb_sw50, 128U, 30U, 73U) == 0);   // NO 4-segment bar!
    CHECK(lit_range(fb_sw50, 128U, 74U, 126U) >= 28); // "SWING 50%"

    b.key_tap(23U, 100U, 20.0);  // B4 = SWING 64% (14)
    b.step_ms(20.0);
    CHECK(b.read_sram_u8(kArpSwingCfg) == 14U);
    const auto fb_sw64 = b.oled_ram_framebuffer();
    CHECK(lit_range(fb_sw64, 128U, 30U, 73U) == 0);
    CHECK(lit_range(fb_sw64, 128U, 74U, 126U) >= 28); // "SWING 64%"
    CHECK(std::memcmp(fb_sw50.data() + 128U + 74U, fb_sw64.data() + 128U + 74U, 53U) != 0);
    b.button_release(MpkButton::NOTE_REPEAT, 20.0);
    CHECK(filter_note_ons(cap.sam, 0U).empty() && filter_note_ons(cap.usb, 0U).empty());

    // 2. ARP ON/OFF + [SWING] in KEYS mode (G#4 = 55%) syncs directly to Looper Quantize screen!
    b.button_press(MpkButton::ARP, 20.0);
    b.key_tap(20U, 100U, 25.0);  // G#4 = SWING 55% (5)
    b.button_release(MpkButton::ARP, 25.0);
    CHECK(b.read_sram_u8(kArpSwingCfg) == 5U);
    b.button_press(MpkButton::NOTE_REPEAT, 20.0);
    b.key_tap(0U, 100U, 20.0);   // Q1/4 50% -> enters sticky Quantize screen showing SWING 55%!
    b.step_ms(20.0);
    const auto fb_sw55 = b.oled_ram_framebuffer();
    CHECK(std::memcmp(fb_sw55.data() + 128U + 74U, fb_sw50.data() + 128U + 74U, 53U) != 0);
    CHECK(std::memcmp(fb_sw55.data() + 128U + 74U, fb_sw64.data() + 128U + 74U, 53U) != 0);
    b.button_release(MpkButton::NOTE_REPEAT, 20.0);

    // 3. ARP ON/OFF + [SWING] in DRUMS mode (B4 = 64%) also syncs directly to Looper Quantize screen!
    b.button_tap(MpkButton::DRUMS);
    b.button_press(MpkButton::ARP, 20.0);
    b.key_tap(23U, 100U, 25.0);  // B4 = SWING 64% (14)
    b.button_release(MpkButton::ARP, 25.0);
    CHECK(b.read_sram_u8(kArpSwingCfg) == 14U);
    b.button_press(MpkButton::NOTE_REPEAT, 20.0);
    b.key_tap(0U, 100U, 20.0);   // Q1/4 75% -> shows exact SWING 64% pixels!
    b.step_ms(20.0);
    CHECK(std::memcmp(b.oled_ram_framebuffer().data() + 128U + 74U, fb_sw64.data() + 128U + 74U, 53U) == 0);
    b.button_release(MpkButton::NOTE_REPEAT, 20.0);
    b.button_tap(MpkButton::KEYS);

    // 4. Quantize & Swing keys work WHILE a loop IS selected (clear selection & enter sticky Quantize!)
    record_simple_1bar_melodic(b, cap, 0U, 12U);
    b.button_press(MpkButton::NOTE_REPEAT, 20.0);
    b.pad_strike(0U, 0.75f, 30.0, 25.0);  // Select + mute Loop 1
    CHECK(is_looper_bottom_bar_vram(b.oled_ram_framebuffer(), 1U));
    // Tap C3 while Loop 1 is selected -> clears selection & opens sticky Quantize screen!
    b.key_tap(0U, 100U, 20.0);  // Q1/4 100%
    b.step_ms(20.0);
    CHECK(lit_range(b.oled_ram_framebuffer(), 0U, 0U, 47U) >= 24);
    CHECK(lit_range(b.oled_ram_framebuffer(), 128U, 30U, 73U) == 0);
    CHECK(lit_range(b.oled_ram_framebuffer(), 256U, 0U, 127U) == 0);
    // Re-select Loop 1, then tap G4 (SWING 50%) -> again clears selection & opens sticky Quantize!
    b.pad_strike(0U, 0.75f, 30.0, 25.0);
    CHECK(is_looper_bottom_bar_vram(b.oled_ram_framebuffer(), 1U));
    b.key_tap(19U, 100U, 20.0);  // G4 = SWING 50%
    b.step_ms(20.0);
    CHECK(std::memcmp(b.oled_ram_framebuffer().data() + 128U + 74U, fb_sw50.data() + 128U + 74U, 53U) == 0);
    b.button_release(MpkButton::NOTE_REPEAT, 20.0);
    // Delete Loop 1
    b.button_press(MpkButton::NOTE_REPEAT, 20.0);
    b.set_pad_pressure(0U, 0.80f);
    b.step_ms(4150.0);
    b.set_pad_pressure(0U, 0.0f);
    b.button_release(MpkButton::NOTE_REPEAT, 25.0);

    // 5. End-to-End Swung Quantize Playback Timing: Q1/4 100% @ SW 64% (odd_off = 31t = 322.9 ms) vs SW 50% (24t = 250 ms)
    auto measure_q14_gap_ms = [&](uint8_t swing_key) -> double {
        b.button_press(MpkButton::NOTE_REPEAT, 20.0);
        b.key_tap(swing_key, 100U, 20.0);
        b.button_release(MpkButton::NOTE_REPEAT, 20.0);
        const auto rs = arm_slot_and_enter_recording(b, cap, 0U);
        auto step_to_ms = [&](double target_ms) {
            const double cur = ticks_to_ms(b.tick_count() - rs.rec_start_tick);
            if (target_ms > cur) b.step_ms(target_ms - cur);
        };
        // Hit C3 right on Beat 1 (~15 ms -> snaps to 0t) and E3 near straight Beat 2 (~250 ms = 24t -> snaps to odd_off!)
        step_to_ms(12.0);
        b.key_tap(0U, 100U, 25.0);
        step_to_ms(242.0);
        b.key_tap(4U, 100U, 25.0);
        step_to_ms(720.0);
        b.button_tap(MpkButton::NOTE_REPEAT, 18.0, 20.0);

        b.step_ms(350.0);
        cap.clear();
        b.step_ms(1400.0);
        const auto ons = filter_note_ons(cap.usb, 1U);
        double gap = -1.0;
        for (size_t i = 0; i + 1 < ons.size(); ++i) {
            if (ons[i].note == 48U && ons[i + 1].note == 52U) {
                gap = ticks_to_ms(ons[i + 1].tick - ons[i].tick);
                break;
            }
        }
        // Delete Loop 1
        b.button_press(MpkButton::NOTE_REPEAT, 20.0);
        b.set_pad_pressure(0U, 0.80f);
        b.step_ms(4150.0);
        b.set_pad_pressure(0U, 0.0f);
        b.button_release(MpkButton::NOTE_REPEAT, 25.0);
        return gap;
    };

    const double gap_sw50 = measure_q14_gap_ms(19U);  // G4 = 50% -> ~250 ms
    const double gap_sw64 = measure_q14_gap_ms(23U);  // B4 = 64% -> ~323 ms (31 ticks)
    CHECK(gap_sw50 >= 235.0 && gap_sw50 <= 265.0);
    CHECK(gap_sw64 >= 305.0 && gap_sw64 <= 340.0);
    CHECK(gap_sw64 - gap_sw50 >= 55.0);

    cap.assert_protocol_invariants(b);
    tu::assert_app_runtime_flash_safety(b, fw);
}

// ============================================================================
// CUJ-55: Full-Screen Alert on FULL LEVEL + NOTE REPEAT & NOTE REPEAT + FULL LEVEL
//         When All 8 Loops Full OR Memory 0% Full
// ============================================================================
void test_cuj55_full_loops_and_mem_full_alerts(const MpkFirmwareImage& fw) {
    auto is_full_alert_vram = [](const std::array<uint8_t, Ssd1306Display::FB_SIZE>& fb) -> bool {
        // Line 1 at x=16, y=4 (16 chars = 96 px -> cols 16..111 on Pages 0..1; margins 0..15 & 112..127 blank)
        int l1_lit = 0;
        for (uint8_t x = 0U; x < 128U; ++x) {
            const uint8_t top = static_cast<uint8_t>((fb[x] & 0xF0U) | (fb[128U + x] & 0x0FU));
            if (x < 16U || x >= 112U) {
                if (top != 0U) return false;
            } else if (top != 0U) {
                ++l1_lit;
            }
        }
        // Line 2 at x=7, y=18 ("DELETE A LOOP FIRST", 19 chars = 114 px -> cols 7..120 on Pages 2..3)
        int l2_lit = 0;
        for (uint8_t x = 0U; x < 128U; ++x) {
            const uint8_t bot = static_cast<uint8_t>((fb[256U + x] & 0xFCU) | (fb[384U + x] & 0x03U));
            if (x < 7U || x >= 121U) {
                if (bot != 0U) return false;
            } else if (bot != 0U) {
                ++l2_lit;
            }
        }
        return l1_lit >= 50 && l2_lit >= 65;
    };

    // Part A: All 8 Loops Full — both FL->NR and NR->FL orders (including while a loop is selected!)
    std::array<uint8_t, Ssd1306Display::FB_SIZE> loops_full_fb{};
    {
        MpkPlayBoard b(fw, true);
        TimedCapture cap;
        cap.attach(b);
        b.boot();
        b.button_tap(MpkButton::INTERNAL_SOUNDS);
        set_bpm_via_tap_encoder(b, 240U);
        b.step_ms(1300.0);

        for (uint8_t s = 0U; s < 8U; ++s) {
            record_simple_1bar_melodic(b, cap, s, static_cast<uint8_t>(s));
        }

        // Order 1: FULL LEVEL -> NOTE REPEAT
        b.button_press(MpkButton::FULL_LEVEL, 15.0);
        b.button_tap(MpkButton::NOTE_REPEAT, 18.0, 20.0);
        b.button_release(MpkButton::FULL_LEVEL, 20.0);
        CHECK(b.read_sram_u8(0x2000'3FF9U) == 0U);  // FULL LEVEL toggle suppressed!
        loops_full_fb = b.oled_ram_framebuffer();
        CHECK(is_full_alert_vram(loops_full_fb));

        // Stays visible after release for ~1.5 s, then expires cleanly back to stock idle
        b.step_ms(400.0);
        CHECK(b.oled_ram_framebuffer() == loops_full_fb);
        b.step_ms(1250.0);
        CHECK(!is_full_alert_vram(b.oled_ram_framebuffer()));

        // Order 2: NOTE REPEAT -> select Loop 1 -> FULL LEVEL -> immediately shows exact ALL 8 LOOPS FULL alert!
        b.button_press(MpkButton::NOTE_REPEAT, 20.0);
        b.pad_strike(0U, 0.75f, 30.0, 20.0);  // Select Loop 1
        CHECK(is_looper_bottom_bar_vram(b.oled_ram_framebuffer(), 1U));
        b.button_press(MpkButton::FULL_LEVEL, 25.0);
        CHECK(b.oled_ram_framebuffer() == loops_full_fb);  // Identical full-screen alert!
        b.button_release(MpkButton::FULL_LEVEL, 20.0);
        CHECK(b.read_sram_u8(0x2000'3FF9U) == 0U);
        b.button_release(MpkButton::NOTE_REPEAT, 25.0);
        CHECK(b.oled_ram_framebuffer() == loops_full_fb);  // Survives NR release!

        // Pressing bare NOTE REPEAT immediately dismisses the alert to Looper Overview so user can delete a loop
        b.button_press(MpkButton::NOTE_REPEAT, 25.0);
        CHECK(is_looper_metro_overview_vram(b.oled_ram_framebuffer()));
        b.button_release(MpkButton::NOTE_REPEAT, 20.0);

        cap.assert_protocol_invariants(b);
        tu::assert_app_runtime_flash_safety(b, fw);
    }

    // Part B: 0% Memory Full (1 loop uses all 1,400 pool slots, 7 slots still empty)
    {
        MpkPlayBoard b(fw, true);
        TimedCapture cap;
        cap.attach(b);
        b.boot();
        b.button_tap(MpkButton::INTERNAL_SOUNDS);
        set_bpm_via_tap_encoder(b, 240U);  // 1 bar = 1000 ms

        const auto rs = arm_slot_and_enter_recording(b, cap, 0U);
        b.step_ms(180.0);  // Offset so 140 batches (~3360 ms) finishes around 3.54 bars (is_trim=0 -> keeps all 1,400!)
        bool auto_finalized = false;
        for (int batch = 0; batch < 170; ++batch) {
            if (!is_fullscreen_bar_vram(b.oled_ram_framebuffer())) {
                auto_finalized = true;
                break;
            }
            for (uint8_t k = 2U; k < 12U; ++k) b.set_key_break(k, true);
            b.step_ms(4.0);
            for (uint8_t k = 2U; k < 12U; ++k) b.set_key_make(k, true);
            b.step_ms(10.0);
            for (uint8_t k = 2U; k < 12U; ++k) b.set_key_make(k, false);
            b.step_ms(2.0);
            for (uint8_t k = 2U; k < 12U; ++k) b.set_key_break(k, false);
            b.step_ms(8.0);
        }
        (void)rs;
        CHECK(auto_finalized);
        b.step_ms(30.0);

        // FL -> NR shows "LOOP MEMORY FULL" / "DELETE A LOOP FIRST"
        b.button_press(MpkButton::FULL_LEVEL, 15.0);
        b.button_tap(MpkButton::NOTE_REPEAT, 18.0, 20.0);
        b.button_release(MpkButton::FULL_LEVEL, 20.0);
        const auto mem_full_fb = b.oled_ram_framebuffer();
        CHECK(is_full_alert_vram(mem_full_fb));
        // Line 1 differs ("LOOP MEMORY FULL" vs "ALL 8 LOOPS FULL"), Line 2 ("DELETE A LOOP FIRST") is bit-identical!
        CHECK(std::memcmp(mem_full_fb.data(), loops_full_fb.data(), 256U) != 0);
        CHECK(std::memcmp(mem_full_fb.data() + 256U, loops_full_fb.data() + 256U, 256U) == 0);

        // NR + empty Pad 2 also shows exact "LOOP MEMORY FULL" alert!
        b.step_ms(1600.0);
        CHECK(!is_full_alert_vram(b.oled_ram_framebuffer()));
        b.button_press(MpkButton::NOTE_REPEAT, 20.0);
        b.pad_strike(1U, 0.75f, 30.0, 25.0);
        CHECK(b.oled_ram_framebuffer() == mem_full_fb);
        b.button_release(MpkButton::NOTE_REPEAT, 20.0);

        cap.assert_protocol_invariants(b);
        tu::assert_app_runtime_flash_safety(b, fw);
    }
}

// ============================================================================
// CUJ-56: Global Looper Volume (NOTE REPEAT + Encoder) & Reorganized Looper Overview OLED
// ============================================================================
void test_cuj56_global_looper_volume_and_reorganized_overview(const MpkFirmwareImage& fw) {
    MpkPlayBoard b(fw, true);
    TimedCapture cap;
    cap.attach(b);
    b.boot();
    b.button_tap(MpkButton::INTERNAL_SOUNDS);
    set_bpm_via_tap_encoder(b, 240U);
    b.step_ms(1300.0);

    // Record 3 loops: L1 (slot 0, bottom row), L2 (slot 1, bottom row), L5 (slot 4, top row)
    record_simple_1bar_melodic(b, cap, 0U, 0U);
    record_simple_1bar_melodic(b, cap, 1U, 4U);
    record_simple_1bar_melodic(b, cap, 4U, 7U);

    // Set L2 individual volume to 60 (100 - 10*4 = 60) and mute L2
    b.button_press(MpkButton::NOTE_REPEAT, 20.0);
    b.pad_strike(1U, 0.75f, 30.0, 20.0);  // Select & mute L2
    for (int i = 0; i < 10; ++i) b.encoder_turn(-1, 12.0);  // vol=60 & auto-unmutes
    b.pad_strike(1U, 0.75f, 30.0, 20.0);  // Re-mute L2 (stays at individual vol=60, muted=1)
    b.button_release(MpkButton::NOTE_REPEAT, 20.0);

    // 1. Hold NOTE REPEAT (no loop selected) -> verify reorganized Looper Overview OLED
    b.button_press(MpkButton::NOTE_REPEAT, 25.0);
    const auto ov100 = b.oled_ram_framebuffer();
    CHECK(is_looper_metro_overview_vram(ov100));
    CHECK(overview_pad_cell_state(ov100, 0U) == 'P');  // PAD 1 playing (solid bottom row)
    CHECK(overview_pad_cell_state(ov100, 1U) == 'M');  // PAD 2 muted (hollow bottom row)
    CHECK(overview_pad_cell_state(ov100, 2U) == '.');  // PAD 3 empty (dash)
    CHECK(overview_pad_cell_state(ov100, 4U) == 'P');  // PAD 5 playing (solid top row)
    CHECK(overview_pad_cell_state(ov100, 5U) == '.');  // PAD 6 empty (dash)

    // 2. Turn encoder CCW 12 clicks while holding NR (no loop selected): looper_master_vol 100% -> 52%!
    cap.clear();
    for (int i = 0; i < 12; ++i) b.encoder_turn(-1, 14.0);
    b.step_ms(20.0);
    const auto ov52 = b.oled_ram_framebuffer();
    CHECK(is_looper_metro_overview_vram(ov52));
    // Row 0 ("MEM") & Row 2 ("Q OFF") unchanged; Row 1 ("VOL 100%" -> "VOL 52%") CHANGED; right 2x4 grid unchanged!
    CHECK(std::memcmp(ov100.data(), ov52.data(), 66U) == 0);
    CHECK(std::memcmp(ov100.data() + 128U, ov52.data() + 128U, 66U) != 0);
    CHECK(std::memcmp(ov100.data() + 256U, ov52.data() + 256U, 66U) == 0);
    CHECK(overview_pad_cell_state(ov52, 1U) == 'M');  // Muted L2 STILL muted!

    // Verify proportional CC 7 emitted on SAM & USB for all 3 occupied loops (L1=52, L2=round(60*52/100)=31, L5=52)
    const auto cc_l1_sam = filter_ccs(cap.sam, 1U, 7U);
    const auto cc_l2_sam = filter_ccs(cap.sam, 2U, 7U);
    const auto cc_l5_sam = filter_ccs(cap.sam, 5U, 7U);
    const auto cc_l1_usb = filter_ccs(cap.usb, 1U, 7U);
    const auto cc_l2_usb = filter_ccs(cap.usb, 2U, 7U);
    const auto cc_l5_usb = filter_ccs(cap.usb, 5U, 7U);
    CHECK(!cc_l1_sam.empty() && cc_l1_sam.back().val == 52U);
    CHECK(!cc_l2_sam.empty() && cc_l2_sam.back().val == 31U);
    CHECK(!cc_l5_sam.empty() && cc_l5_sam.back().val == 52U);
    CHECK(!cc_l1_usb.empty() && cc_l1_usb.back().val == 52U);
    CHECK(!cc_l2_usb.empty() && cc_l2_usb.back().val == 31U);
    CHECK(!cc_l5_usb.empty() && cc_l5_usb.back().val == 52U);
    CHECK(filter_ccs(cap.sam, 3U, 7U).empty());  // Empty slot 2 (Ch 4) untouched!

    // Confirm L2 is STILL muted (zero Note Ons on Ch 3 while L1 & L5 play)
    cap.clear();
    b.step_ms(1150.0);
    CHECK(!filter_note_ons(cap.sam, 1U).empty());
    CHECK(filter_note_ons(cap.sam, 2U).empty());
    CHECK(!filter_note_ons(cap.sam, 5U).empty());

    // 3. Turning encoder from sticky Quantize screen exits Quantize to Overview & adjusts global VOL!
    b.key_tap(0U, 100U, 20.0);  // Enter sticky Quantize screen (Q1/4 50%)
    b.step_ms(20.0);
    CHECK(!is_looper_metro_overview_vram(b.oled_ram_framebuffer()));
    cap.clear();
    b.encoder_turn(12, 15.0);  // +48 -> 52 + 48 = 100%!
    b.step_ms(20.0);
    CHECK(is_looper_metro_overview_vram(b.oled_ram_framebuffer()));
    const auto cc_back_l2 = filter_ccs(cap.sam, 2U, 7U);
    CHECK(!cc_back_l2.empty() && cc_back_l2.back().val == 60U);  // Individual lp->volume 60 preserved!

    // 4. Individual selected-loop volume still works independently when a loop IS selected (and scales by master)
    b.encoder_turn(-12, 15.0);  // Master back to 52%
    b.set_pad_pressure(1U, 0.75f);
    b.step_ms(700.0);  // Tier 1 select L2 without unmuting
    b.set_pad_adc(1U, 0U);
    b.step_ms(20.0);
    CHECK(is_looper_bottom_bar_vram(b.oled_ram_framebuffer(), 1U));
    cap.clear();
    b.encoder_turn(5, 15.0);  // L2 individual vol: 60 -> 80, auto-unmutes, CC 7 = round(80*52/100) = 42!
    b.step_ms(20.0);
    const auto cc_sel_l2 = filter_ccs(cap.sam, 2U, 7U);
    CHECK(!cc_sel_l2.empty() && cc_sel_l2.back().val == 42U);
    CHECK(filter_ccs(cap.sam, 1U, 7U).empty());  // L1 NOT changed by individual L2 turn!

    b.button_release(MpkButton::NOTE_REPEAT, 20.0);
    cap.assert_protocol_invariants(b);
    tu::assert_app_runtime_flash_safety(b, fw);
}

}  // namespace

int main(int argc, char** argv) {
    try {
        const std::string filter = (argc > 1 && argv[1] != nullptr) ? std::string(argv[1]) : std::string();
        const MpkFirmwareImage fw = load_mpk_firmware_file(v31_fw_path());
        const MpkFirmwareImage stock = load_mpk_firmware_file(stock_fw_path());

        tu::CujStackTracker::instance().reset();
        int ran_count = 0;
        auto run = [&](const char* id, const char* name, auto&& fn) {
            if (!filter.empty() && std::string(id).find(filter) == std::string::npos) return;
            const std::string label = std::string(id) + " (" + name + ")";
            tu::CujStackTracker::instance().begin_case(label);
            std::cout << "[RUN ] " << id << ": " << name << std::flush;
            fn();
            const bool has_stack = tu::CujStackTracker::instance().active_has_sample();
            const StackUsage st = tu::CujStackTracker::instance().end_case();
            ++ran_count;
            std::cout << "\r[PASS] " << id << ": " << name;
            if (has_stack) {
                std::cout << "  [stack peak=" << st.peak_bytes << " B / " << st.stack_size
                          << " B, margin=" << st.free_margin_bytes << " B]";
            }
            std::cout << "\n";
        };

        run("CUJ-01", "Stock Baseline & Bootloader Safety", [&]() { test_cuj01_baseline_and_bootloader_safety(fw, stock); });
        run("CUJ-02", "Key Velocity Curves (FULL LEVEL + PAD 1..4)", [&]() { test_cuj02_key_velocity_curves(fw); });
        run("CUJ-03", "Pad Velocity Curves (FULL LEVEL + PAD 5..8)", [&]() { test_cuj03_pad_velocity_curves(fw); });
        run("CUJ-04", "Metronome Toggle & Volume-0 Restore (INTERNAL SOUNDS + NOTE REPEAT)", [&]() { test_cuj04_metronome_toggle_and_vol0_restore(fw); });
        run("CUJ-05", "Metronome Subdivisions & Tempo Range (40-240 BPM)", [&]() { test_cuj05_metronome_subdivs_and_tempo_range(fw); });
        run("CUJ-06", "Metronome Volume (INTERNAL SOUNDS + Encoder)", [&]() { test_cuj06_metronome_volume(fw); });
        run("CUJ-07", "Arm & Record Empty Loop (NOTE REPEAT + PAD N)", [&]() { test_cuj07_arm_and_record_empty_loop(fw); });
        run("CUJ-08", "Cancel Armed Recording ((Armed / Count-in) + NOTE REPEAT)", [&]() { test_cuj08_cancel_armed_recording(fw); });
        run("CUJ-09", "Stop Recording Short Partial Bar (< 1/2 bar) & Bar-1 Discard", [&]() { test_cuj09_stop_short_bar_and_bar1_discard(fw); });
        run("CUJ-10", "Stop Recording Long Partial Bar (>= 1/2 bar) Silence Pad", [&]() { test_cuj10_stop_long_bar_silence_pad(fw); });
        run("CUJ-11", "Quick Record (FULL LEVEL + NOTE REPEAT)", [&]() { test_cuj11_quick_record_first_empty(fw); });
        run("CUJ-12", "Loop Selection, Mute/Unmute & Release Clear (NOTE REPEAT + short tap)", [&]() { test_cuj12_select_mute_unmute_and_release_clear(fw); });
        run("CUJ-13", "Loop Volume Control (NOTE REPEAT + Selected + Encoder)", [&]() { test_cuj13_loop_volume_control(fw); });
        run("CUJ-14", "Loop Deletion & Memory Recovery (NOTE REPEAT + long press PAD N)", [&]() { test_cuj14_loop_deletion_and_memory_recovery(fw); });
        run("CUJ-15", "Multi-Bar Loop & Sustained Long Notes", [&]() { test_cuj15_multibar_sustained_notes(fw); });
        run("CUJ-16", "Mixed Multi-Bar Loop Lengths + Live BPM Sync", [&]() { test_cuj16_mixed_bar_lengths_and_bpm_sync(fw); });
        run("CUJ-17", "Per-Loop Lock, Opposite-Surface Disable & Channel Map", [&]() { test_cuj17_per_loop_lock_and_channel_map(fw); });
        run("CUJ-18", "6-Knob Snapshot Isolation & Non-Recorded Motion", [&]() { test_cuj18_fx_snapshot_and_non_recorded_motion(fw); });
        run("CUJ-19", "Master VOLUME Knob Preserves Loop Mix Balance", [&]() { test_cuj19_master_volume_preserves_loop_mix(fw); });
        run("CUJ-20", "FAVORITES LED Yield & Re-Paint Integrity", [&]() { test_cuj20_favorites_led_yield_and_repaint(fw); });
        run("CUJ-21", "Stock Minimal UI & Normal Drums Outside NOTE REPEAT", [&]() { test_cuj21_stock_minimal_ui_and_normal_drums(fw); });
        run("CUJ-22", "Remote HID Control (0xD0..0xD8) Verification", [&]() { test_cuj22_remote_hid_control(fw); });
        run("CUJ-23", "Focus-Aware ARP ON/OFF (KEYS Arp vs DRUMS Note Repeat)", [&]() { test_cuj23_focus_aware_arp_and_nr(fw); });
        run("CUJ-24", "USB MIDI Channel Mirroring (Ch 2..9, Ch 16) & 0% Pool Auto-Finalize", [&]() { test_cuj24_usb_mirroring_and_pool_full_autofinalize(fw); });
        run("CUJ-25", "DRUMS Focus Swapped Routing (Keys -> Ch 10, Chord Pads -> Ch 1)", [&]() { test_cuj25_drums_swapped_routing(fw); });
        run("CUJ-26", "Chord Pads Major/Minor Banks & PADS A/B + Key Root Audition", [&]() { test_cuj26_chord_pads_banks_and_root_audition(fw); });
        run("CUJ-27", "B1 Repro: Idle Voice/Kit/Preset Name Must Not Scroll Left", [&]() { test_cuj27_b1_idle_text_no_horizontal_scroll(fw); });
        run("CUJ-28", "B2 Repro: Pad & Key SOFT Curve Recording vs Playback Parity", [&]() { test_cuj28_b2_soft_curve_rec_vs_playback_parity(fw); });
        run("CUJ-29", "B3 Repro: Looper Progress Display No-Blink & Sleek Bar", [&]() { test_cuj29_b3_looper_oled_no_blink_and_sleek_bar(fw); });
        run("CUJ-30", "3-State INTERNAL SOUNDS (A/B/C), Long-Press & Tempo-Synced LED 5 Blink", [&]() { test_cuj30_int_sounds_3state_and_led5_sync(fw); });
        run("CUJ-31", "Hold INTERNAL SOUNDS Metronome OLED & Idle Visual Metronome Animation", [&]() { test_cuj31_metro_hold_oled_and_idle_anim(fw); });
        run("CUJ-32", "DRUMS Note Repeat Second-Key No Flam or Double-Trigger", [&]() { test_cuj32_drums_nr_second_key_no_flam_or_double_trigger(fw); });
        run("CUJ-33", "Metronome / Drums NR / Keys Arp / Looper Sync & Phase Lock", [&]() { test_cuj33_metronome_drums_nr_keys_arp_looper_sync(fw); });
        run("CUJ-34", "Symmetric NR+FL, Solid Hold LED, Loop-Bar Segments & 3-Tier Pad Hold", [&]() { test_cuj34_note_repeat_plus_full_level_press_order(fw); });
        run("CUJ-35", "Unified CC 7 = 100 Headroom & DRUMS Focus Per-Channel 6-FX + Loop Capture", [&]() { test_cuj35_unified_cc7_100_and_drums_per_channel_fx(fw); });
        run("CUJ-36", "Drums Note Repeat Live Pad Pressure Velocity", [&]() { test_cuj36_drums_nr_live_pad_pressure_velocity(fw); });
        run("CUJ-37", "Chord Pad Clean Triad — Zero Aftertouch / CC 1 & Normal Joystick Y", [&]() { test_cuj37_chord_pad_no_aftertouch_and_normal_joystick(fw); });
        run("CUJ-38", "Pre-Start Held Key, Chord Pad & Drum Pad Alignment at Recording Start", [&]() { test_cuj38_prestart_held_key_chord_drum_alignment(fw); });
        run("CUJ-39", "Idle OLED Screensaver Removed — No AKAI|s Overwrite After >5 min Idle", [&]() { test_cuj39_idle_oled_screensaver_removed(fw); });
        run("CUJ-40", "Adjusting Selected Loop Volume Auto-Unmutes", [&]() { test_cuj40_loop_volume_adjust_auto_unmutes(fw); });
        run("CUJ-41", "Unified Fixed-Anchor Looper OLED (O1 Pads, 4/6-Bar Metro, 2x Countdown & Bar #)", [&]() { test_cuj41_unified_looper_oled_screens(fw); });
        run("CUJ-42", "F1: Smooth Voice-Led Chords in Bank B (PADS A/B)", [&]() { test_cuj42_f1_smooth_voice_led_chords_bank_b(fw); });
        run("CUJ-43", "F4: Full (100%) Quantization (NR + [C3..F3]), Arp Bypass & OLED Badge", [&]() { test_cuj43_f4_full_quantization_and_oled_badge(fw); });
        run("CUJ-44", "F6: Golden Chord Guide LEDs ONLY While Holding DRUMS Button", [&]() { test_cuj44_f6_golden_chord_guide_leds(fw); });
        run("CUJ-45", "F7: Smart Phrase-Start Sync (Aligned vs Misaligned & Muted Loops)", [&]() { test_cuj45_f7_smart_phrase_start_sync(fw); });
        run("CUJ-46", "F8: Mid-Recording Fast Retake (FULL LEVEL + NOTE REPEAT)", [&]() { test_cuj46_f8_mid_recording_fast_retake(fw); });
        run("CUJ-47", "Group 2 Flash Pruning: Stock OLED Popups Removed (F-PAD, F1, F4, F5, F6-CC, F7)", [&]() { test_cuj47_group2_stock_oled_popups_removed(fw); });
        run("CUJ-48", "Group 3 Flash Pruning: OLED/Boot/Rodata/FX Parity (D4, R2, R3, K6, K7)", [&]() { test_cuj48_group3_oled_boot_rodata_and_fx_parity(fw, stock); });
        run("CUJ-49", "Group 4 Flash Pruning: Clocks/IOMUX/ADC Mux/USB Core Parity (D1, D2, D5, K1, K8)", [&]() { test_cuj49_group4_clocks_usb_iomux_and_adc_mux(fw, stock); });
        run("CUJ-50", "Group 5 Flash Pruning: Keybed, Buttons, Hold Timers & USART1 TX-Only (D3, D6, D7)", [&]() { test_cuj50_group5_keybed_buttons_timers_and_usart1_tx_only(fw, stock); });
        run("CUJ-51", "Group 6 Flash Pruning: Arp Note-List Rebuild (K2) & 32-bit udiv Parity (K3)", [&]() { test_cuj51_group6_arp_rebuild_and_udiv_parity(fw, stock); });
        run("CUJ-52", "Quantization Upgrades (#1 Wrap-Before-Clamp, #4 Soft Quantize + Toast, #5 Overlap Auto-Trim)", [&]() { test_cuj52_quantize_upgrades_end_to_end(fw); });
        run("CUJ-53", "Idle Screen Alignment & Cleanup (No Keys/Drums, 001 @ x=110, Unified Quantize Badge)", [&]() { test_cuj53_idle_screen_alignment_and_quantize_badge(fw); });
        run("CUJ-54", "Shared Swing Quantization (ARP <-> NR Sync, Selected-Loop Exit & Swung Timing)", [&]() { test_cuj54_shared_swing_quantization_and_sticky_screen(fw); });
        run("CUJ-55", "Full-Screen Alerts on FL+NR & NR+FL (All 8 Loops Full & 0% Memory Full)", [&]() { test_cuj55_full_loops_and_mem_full_alerts(fw); });
        run("CUJ-56", "Global Looper Volume (NOTE REPEAT + Encoder) & Reorganized Looper Overview OLED", [&]() { test_cuj56_global_looper_volume_and_reorganized_overview(fw); });

        tu::CujStackTracker::instance().print_summary(std::cout);
        if (filter.empty()) {
            CHECK(ran_count == 56);
            std::cout << "ALL 56 v00.31 CUJ TESTS PASSED (CUJ-01..CUJ-56).\n";
        } else {
            CHECK(ran_count > 0);
            std::cout << "FILTERED v00.31 CUJ TESTS PASSED (" << ran_count << " run).\n";
        }
        return 0;
    } catch (const std::exception& ex) {
        std::cerr << "\n[FAIL] " << ex.what() << "\n";
        return 1;
    }
}
