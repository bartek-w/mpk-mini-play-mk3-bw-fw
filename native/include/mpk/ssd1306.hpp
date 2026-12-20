#pragma once

#include <array>
#include <cstddef>
#include <cstdint>
#include <string>

namespace mpk {

/// Stateful SSD1306 128x32 SPI OLED display state machine and renderer.
class Ssd1306Display {
public:
    static constexpr int WIDTH = 128;
    static constexpr int HEIGHT = 32;
    static constexpr int PAGES = HEIGHT / 8;
    static constexpr size_t FB_SIZE = static_cast<size_t>(WIDTH * PAGES);  // 512 bytes

    Ssd1306Display() noexcept = default;

    void hard_reset() noexcept;
    void reset() noexcept;
    void write_bytes(const uint8_t* data, size_t len, bool is_data) noexcept;

    const std::array<uint8_t, FB_SIZE>& vram() const noexcept { return vram_; }
    uint64_t frame_count() const noexcept { return frame_count_; }
    uint64_t generation() const noexcept { return generation_; }
    bool display_on() const noexcept { return display_on_; }
    bool inverted() const noexcept { return inverted_; }
    bool entire_on() const noexcept { return entire_on_; }
    uint8_t contrast() const noexcept { return contrast_; }

    bool pixel(int x, int y) const noexcept;
    int lit_count() const noexcept;
    std::string render_ascii(char on = '#', char off = '.') const;

private:
    std::array<uint8_t, FB_SIZE> vram_{};
    bool display_on_ = false;
    bool inverted_ = false;
    bool entire_on_ = false;
    uint8_t contrast_ = 0x7FU;
    uint8_t addressing_mode_ = 2U;  // Power-on default: page addressing
    int col_start_ = 0;
    int col_end_ = WIDTH - 1;
    int page_start_ = 0;
    int page_end_ = PAGES - 1;
    int col_ = 0;
    int page_ = 0;
    uint64_t frame_count_ = 0ULL;
    uint64_t generation_ = 0ULL;

    uint8_t pending_cmd_ = 0U;
    bool has_pending_cmd_ = false;
    int pending_args_left_ = 0;
    std::array<uint8_t, 4> pending_args_{};
    int pending_args_len_ = 0;

    void write_gddram(const uint8_t* data, size_t len) noexcept;
    void write_cmd_byte(uint8_t b) noexcept;
    void finish_multibyte_cmd() noexcept;
};

}  // namespace mpk
