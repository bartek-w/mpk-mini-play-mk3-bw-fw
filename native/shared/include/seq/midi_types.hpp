#pragma once

#include <cstdint>
#include <vector>

namespace seq {

enum class MidiPort : uint8_t {
    DIN_MIDI = 0,
    USB_PERF = 1,
    USB_EDITOR = 2,
};

inline const char* midi_port_name(MidiPort port) noexcept {
    switch (port) {
        case MidiPort::DIN_MIDI:
            return "DIN_MIDI";
        case MidiPort::USB_PERF:
            return "USB_PERF";
        case MidiPort::USB_EDITOR:
            return "USB_EDITOR";
    }
    return "UNKNOWN";
}

struct MidiEvent {
    MidiPort port = MidiPort::DIN_MIDI;
    double timestamp_us = 0.0;
    std::vector<uint8_t> raw_bytes;
};

}  // namespace seq
