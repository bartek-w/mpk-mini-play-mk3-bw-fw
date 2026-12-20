#include "mpk/ssd1306.hpp"

#include <algorithm>

namespace mpk {

void Ssd1306Display::hard_reset() noexcept {
    vram_.fill(0U);
    display_on_ = false;
    inverted_ = false;
    entire_on_ = false;
    contrast_ = 0x7FU;
    addressing_mode_ = 2U;
    col_start_ = 0;
    col_end_ = WIDTH - 1;
    page_start_ = 0;
    page_end_ = PAGES - 1;
    col_ = 0;
    page_ = 0;
    frame_count_ = 0ULL;
    generation_ = 0ULL;
    pending_cmd_ = 0U;
    has_pending_cmd_ = false;
    pending_args_left_ = 0;
    pending_args_len_ = 0;
}

void Ssd1306Display::reset() noexcept {
    display_on_ = false;
    inverted_ = false;
    entire_on_ = false;
    col_ = 0;
    page_ = 0;
    pending_cmd_ = 0U;
    has_pending_cmd_ = false;
    pending_args_left_ = 0;
    pending_args_len_ = 0;
}

void Ssd1306Display::write_bytes(const uint8_t* data, size_t len, bool is_data) noexcept {
    if (data == nullptr || len == 0U) {
        return;
    }
    if (is_data) {
        write_gddram(data, len);
        ++generation_;
        if (len == FB_SIZE) {
            ++frame_count_;
        }
    } else {
        for (size_t i = 0U; i < len; ++i) {
            write_cmd_byte(data[i]);
        }
    }
}

void Ssd1306Display::write_gddram(const uint8_t* data, size_t len) noexcept {
    for (size_t i = 0U; i < len; ++i) {
        if (page_ >= 0 && page_ < PAGES && col_ >= 0 && col_ < WIDTH) {
            vram_[static_cast<size_t>(page_ * WIDTH + col_)] = data[i];
        }
        ++col_;
        if (col_ > col_end_ || col_ >= WIDTH) {
            col_ = col_start_;
            if (addressing_mode_ == 0U) {
                ++page_;
                if (page_ > page_end_ || page_ >= PAGES) {
                    page_ = page_start_;
                }
            }
        }
    }
}

void Ssd1306Display::write_cmd_byte(uint8_t b) noexcept {
    if (pending_args_left_ > 0) {
        if (pending_args_len_ < static_cast<int>(pending_args_.size())) {
            pending_args_[static_cast<size_t>(pending_args_len_++)] = b;
        }
        --pending_args_left_;
        if (pending_args_left_ == 0) {
            finish_multibyte_cmd();
        }
        return;
    }

    switch (b) {
        case 0x20U:
        case 0x81U:
        case 0x8DU:
        case 0xA8U:
        case 0xD3U:
        case 0xD5U:
        case 0xD9U:
        case 0xDAU:
        case 0xDBU:
            pending_cmd_ = b;
            has_pending_cmd_ = true;
            pending_args_left_ = 1;
            pending_args_len_ = 0;
            return;
        case 0x21U:
        case 0x22U:
            pending_cmd_ = b;
            has_pending_cmd_ = true;
            pending_args_left_ = 2;
            pending_args_len_ = 0;
            return;
        case 0xA4U:
            entire_on_ = false;
            return;
        case 0xA5U:
            entire_on_ = true;
            return;
        case 0xA6U:
            inverted_ = false;
            return;
        case 0xA7U:
            inverted_ = true;
            return;
        case 0xAEU:
            display_on_ = false;
            return;
        case 0xAFU:
            display_on_ = true;
            return;
        default:
            break;
    }

    if (b <= 0x0FU) {
        col_ = (col_ & 0xF0) | static_cast<int>(b);
    } else if (b >= 0x10U && b <= 0x1FU) {
        col_ = (col_ & 0x0F) | (static_cast<int>(b & 0x0FU) << 4);
    } else if (b >= 0xB0U && b <= 0xB7U) {
        page_ = static_cast<int>(b & 0x07U) % PAGES;
    }
}

void Ssd1306Display::finish_multibyte_cmd() noexcept {
    if (!has_pending_cmd_) {
        return;
    }
    const uint8_t cmd = pending_cmd_;
    has_pending_cmd_ = false;
    if (cmd == 0x20U && pending_args_len_ >= 1) {
        addressing_mode_ = pending_args_[0] & 0x03U;
    } else if (cmd == 0x21U && pending_args_len_ >= 2) {
        col_start_ = std::min<int>(pending_args_[0] & 0x7FU, WIDTH - 1);
        col_end_ = std::min<int>(pending_args_[1] & 0x7FU, WIDTH - 1);
        col_ = col_start_;
    } else if (cmd == 0x22U && pending_args_len_ >= 2) {
        page_start_ = static_cast<int>(pending_args_[0] & 0x07U) % PAGES;
        page_end_ = static_cast<int>(pending_args_[1] & 0x07U) % PAGES;
        page_ = page_start_;
    } else if (cmd == 0x81U && pending_args_len_ >= 1) {
        contrast_ = pending_args_[0];
    }
}

bool Ssd1306Display::pixel(int x, int y) const noexcept {
    if (x < 0 || x >= WIDTH || y < 0 || y >= HEIGHT) {
        return false;
    }
    const int page = y >> 3;
    const uint8_t bit = static_cast<uint8_t>(1U << (y & 7));
    const bool lit = (vram_[static_cast<size_t>(page * WIDTH + x)] & bit) != 0U;
    return inverted_ ? !lit : lit;
}

int Ssd1306Display::lit_count() const noexcept {
    int n = 0;
    for (int y = 0; y < HEIGHT; ++y) {
        for (int x = 0; x < WIDTH; ++x) {
            if (pixel(x, y)) {
                ++n;
            }
        }
    }
    return n;
}

std::string Ssd1306Display::render_ascii(char on, char off) const {
    std::string out;
    out.reserve(static_cast<size_t>((WIDTH + 1) * HEIGHT));
    for (int y = 0; y < HEIGHT; ++y) {
        if (y > 0) {
            out.push_back('\n');
        }
        for (int x = 0; x < WIDTH; ++x) {
            out.push_back(pixel(x, y) ? on : off);
        }
    }
    return out;
}

}  // namespace mpk
