#include "mpk/midi_codec.hpp"

#include <stdexcept>

namespace mpk {

namespace {

size_t channel_msg_total_len(uint8_t status) noexcept {
    switch (status & 0xF0U) {
        case 0xC0U:
        case 0xD0U:
            return 2U;
        case 0x80U:
        case 0x90U:
        case 0xA0U:
        case 0xB0U:
        case 0xE0U:
            return 3U;
        default:
            return 0U;
    }
}

size_t common_msg_data_len(uint8_t status) noexcept {
    switch (status) {
        case 0xF1U:
        case 0xF3U:
            return 1U;
        case 0xF2U:
            return 2U;
        default:
            return 0U;
    }
}

}  // namespace

void SerialMidiParser::reset() noexcept {
    running_status_ = 0U;
    in_sysex_ = false;
    sysex_overflow_ = false;
    expected_ = 0U;
    len_ = 0U;
}

void SerialMidiParser::feed_byte(uint8_t b, MidiMsgCallback cb, void* ctx) noexcept {
    if (b >= 0xF8U) {
        if (cb != nullptr) {
            cb(&b, 1U, ctx);
        }
        return;
    }

    if (b == 0xF0U) {
        in_sysex_ = true;
        sysex_overflow_ = false;
        running_status_ = 0U;
        expected_ = 0U;
        buf_[0] = 0xF0U;
        len_ = 1U;
        return;
    }

    if (b == 0xF7U) {
        if (in_sysex_) {
            if (!sysex_overflow_ && len_ < MAX_MSG_BYTES) {
                buf_[len_++] = 0xF7U;
                if (cb != nullptr) {
                    cb(buf_.data(), len_, ctx);
                }
            }
            len_ = 0U;
            in_sysex_ = false;
            sysex_overflow_ = false;
        }
        running_status_ = 0U;
        return;
    }

    if (b & 0x80U) {
        in_sysex_ = false;
        sysex_overflow_ = false;
        len_ = 0U;
        if (b >= 0xF1U) {
            running_status_ = 0U;
            const size_t need = common_msg_data_len(b);
            if (need == 0U) {
                expected_ = 0U;
                if (cb != nullptr) {
                    cb(&b, 1U, ctx);
                }
            } else {
                buf_[0] = b;
                len_ = 1U;
                expected_ = need + 1U;
            }
        } else {
            running_status_ = b;
            buf_[0] = b;
            len_ = 1U;
            expected_ = channel_msg_total_len(b);
        }
        return;
    }

    if (in_sysex_) {
        if (!sysex_overflow_) {
            if (len_ + 1U < MAX_MSG_BYTES) {
                buf_[len_++] = b;
            } else {
                sysex_overflow_ = true;
            }
        }
        return;
    }

    if (len_ == 0U) {
        if (running_status_ == 0U) {
            return;
        }
        expected_ = channel_msg_total_len(running_status_);
        if (expected_ == 0U) {
            return;
        }
        buf_[0] = running_status_;
        len_ = 1U;
    }

    if (len_ < MAX_MSG_BYTES) {
        buf_[len_++] = b;
    }
    if (expected_ > 0U && len_ == expected_) {
        if (cb != nullptr) {
            cb(buf_.data(), len_, ctx);
        }
        len_ = 0U;
    }
}

void SerialMidiParser::feed_bytes(const uint8_t* data, size_t len, MidiMsgCallback cb, void* ctx) noexcept {
    if (data == nullptr) {
        return;
    }
    for (size_t i = 0U; i < len; ++i) {
        feed_byte(data[i], cb, ctx);
    }
}

void UsbMidiPacketDecoder::reset() noexcept {
    sysex_overflow_ = false;
    sysex_len_ = 0U;
}

void UsbMidiPacketDecoder::feed_packet(const uint8_t* pkt4, MidiMsgCallback cb, void* ctx) noexcept {
    if (pkt4 == nullptr) {
        return;
    }
    const uint8_t cin = pkt4[0] & 0x0FU;
    const uint8_t b1 = pkt4[1];
    const uint8_t b2 = pkt4[2];
    const uint8_t b3 = pkt4[3];

    auto append_sysex = [&](uint8_t byte) noexcept {
        if (!sysex_overflow_) {
            if (sysex_len_ < MAX_SYSEX_BYTES) {
                sysex_buf_[sysex_len_++] = byte;
            } else {
                sysex_overflow_ = true;
            }
        }
    };
    auto flush_sysex = [&]() noexcept {
        if (!sysex_overflow_ && sysex_len_ > 0U && cb != nullptr) {
            cb(sysex_buf_.data(), sysex_len_, ctx);
        }
        sysex_len_ = 0U;
        sysex_overflow_ = false;
    };

    switch (cin) {
        case 0x8U:
        case 0x9U:
        case 0xAU:
        case 0xBU:
        case 0xEU:
        case 0x3U: {
            const uint8_t msg[3] = {b1, b2, b3};
            if (cb != nullptr) cb(msg, 3U, ctx);
            break;
        }
        case 0xCU:
        case 0xDU:
        case 0x2U: {
            const uint8_t msg[2] = {b1, b2};
            if (cb != nullptr) cb(msg, 2U, ctx);
            break;
        }
        case 0x5U:
        case 0xFU:
            if (sysex_len_ > 0U && b1 == 0xF7U) {
                append_sysex(0xF7U);
                flush_sysex();
            } else if (b1 != 0xF0U) {
                if (cb != nullptr) cb(&b1, 1U, ctx);
            }
            break;
        case 0x4U:
            if (sysex_len_ == 0U && b1 == 0xF0U) {
                sysex_overflow_ = false;
            }
            append_sysex(b1);
            append_sysex(b2);
            append_sysex(b3);
            break;
        case 0x6U:
            append_sysex(b1);
            append_sysex(b2);
            flush_sysex();
            break;
        case 0x7U:
            append_sysex(b1);
            append_sysex(b2);
            append_sysex(b3);
            flush_sysex();
            break;
        default:
            break;
    }
}

void UsbMidiPacketDecoder::feed_packets(const uint8_t* data, size_t len, MidiMsgCallback cb, void* ctx) noexcept {
    if (data == nullptr) {
        return;
    }
    const size_t aligned = len & ~size_t{3U};
    for (size_t off = 0U; off < aligned; off += 4U) {
        feed_packet(data + off, cb, ctx);
    }
}

size_t encode_usb_midi_packets(
    const uint8_t* msg,
    size_t len,
    uint8_t* out_pkts,
    size_t max_out_bytes,
    uint8_t cable) noexcept {
    if (msg == nullptr || len == 0U || out_pkts == nullptr) {
        return 0U;
    }
    const uint8_t cn = static_cast<uint8_t>((cable & 0x0FU) << 4U);
    auto emit = [&](size_t& pos, uint8_t b0, uint8_t b1, uint8_t b2, uint8_t b3) noexcept -> bool {
        if (pos + 4U > max_out_bytes) {
            return false;
        }
        out_pkts[pos + 0U] = b0;
        out_pkts[pos + 1U] = b1;
        out_pkts[pos + 2U] = b2;
        out_pkts[pos + 3U] = b3;
        pos += 4U;
        return true;
    };

    size_t out_pos = 0U;
    if (len >= 2U && msg[0] == 0xF0U && msg[len - 1U] == 0xF7U) {
        size_t i = 0U;
        while (len - i > 3U) {
            if (!emit(out_pos, static_cast<uint8_t>(cn | 0x04U), msg[i], msg[i + 1U], msg[i + 2U])) {
                return 0U;
            }
            i += 3U;
        }
        const size_t rem = len - i;
        if (rem == 1U) {
            if (!emit(out_pos, static_cast<uint8_t>(cn | 0x05U), msg[i], 0x00U, 0x00U)) return 0U;
        } else if (rem == 2U) {
            if (!emit(out_pos, static_cast<uint8_t>(cn | 0x06U), msg[i], msg[i + 1U], 0x00U)) return 0U;
        } else if (rem == 3U) {
            if (!emit(out_pos, static_cast<uint8_t>(cn | 0x07U), msg[i], msg[i + 1U], msg[i + 2U])) return 0U;
        }
        return out_pos;
    }

    const uint8_t status = msg[0];
    if (status >= 0xF8U) {
        return emit(out_pos, static_cast<uint8_t>(cn | 0x0FU), status, 0x00U, 0x00U) ? out_pos : 0U;
    }
    const uint8_t hi = status & 0xF0U;
    if ((hi == 0xC0U || hi == 0xD0U) && len >= 2U) {
        return emit(out_pos, static_cast<uint8_t>(cn | (status >> 4U)), status, msg[1], 0x00U) ? out_pos : 0U;
    }
    if ((hi == 0x80U || hi == 0x90U || hi == 0xA0U || hi == 0xB0U || hi == 0xE0U) && len >= 3U) {
        return emit(out_pos, static_cast<uint8_t>(cn | (status >> 4U)), status, msg[1], msg[2]) ? out_pos : 0U;
    }
    return 0U;
}

std::vector<uint8_t> encode_usb_midi_message(const uint8_t* msg, size_t len, uint8_t cable) {
    if (msg == nullptr || len == 0U) {
        return {};
    }
    const size_t cap = ((len + 2U) / 3U + 1U) * 4U;
    std::vector<uint8_t> out(cap, 0U);
    const size_t n = encode_usb_midi_packets(msg, len, out.data(), out.size(), cable);
    if (n == 0U) {
        throw std::invalid_argument("Unsupported MIDI message for USB packet encoding");
    }
    out.resize(n);
    return out;
}

}  // namespace mpk
