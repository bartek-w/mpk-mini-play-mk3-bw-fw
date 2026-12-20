#pragma once

#include <array>
#include <cstddef>
#include <cstdint>
#include <vector>

namespace mpk {

using MidiMsgCallback = void (*)(const uint8_t* msg, size_t len, void* ctx);

/// Zero-allocation RT-safe serial MIDI byte-stream parser (Running Status, SysEx, Real-Time).
class SerialMidiParser {
public:
    static constexpr size_t MAX_MSG_BYTES = 512U;

    SerialMidiParser() noexcept = default;

    void reset() noexcept;
    void feed_byte(uint8_t b, MidiMsgCallback cb, void* ctx) noexcept;
    void feed_bytes(const uint8_t* data, size_t len, MidiMsgCallback cb, void* ctx) noexcept;

private:
    uint8_t running_status_ = 0U;
    bool in_sysex_ = false;
    bool sysex_overflow_ = false;
    size_t expected_ = 0U;
    size_t len_ = 0U;
    std::array<uint8_t, MAX_MSG_BYTES> buf_{};
};

/// Zero-allocation RT-safe 4-byte USB-MIDI Event Packet decoder (`[CIN|CN, b0, b1, b2]`).
class UsbMidiPacketDecoder {
public:
    static constexpr size_t MAX_SYSEX_BYTES = 512U;

    UsbMidiPacketDecoder() noexcept = default;

    void reset() noexcept;
    void feed_packet(const uint8_t* pkt4, MidiMsgCallback cb, void* ctx) noexcept;
    void feed_packets(const uint8_t* data, size_t len, MidiMsgCallback cb, void* ctx) noexcept;

private:
    bool sysex_overflow_ = false;
    size_t sysex_len_ = 0U;
    std::array<uint8_t, MAX_SYSEX_BYTES> sysex_buf_{};
};

/// Encode a raw MIDI channel or SysEx message into 4-byte USB-MIDI packets.
/// Returns number of bytes written to `out_pkts` (0 on invalid input or insufficient capacity).
size_t encode_usb_midi_packets(
    const uint8_t* msg,
    size_t len,
    uint8_t* out_pkts,
    size_t max_out_bytes,
    uint8_t cable = 0U) noexcept;

/// Convenience vector wrapper for non-RT host callers and unit tests.
std::vector<uint8_t> encode_usb_midi_message(const uint8_t* msg, size_t len, uint8_t cable = 0U);

}  // namespace mpk
