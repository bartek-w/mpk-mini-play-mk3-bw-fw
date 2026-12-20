#include "seq/midi_transport.hpp"

#include <cmath>
#include <cstring>

namespace seq {

// --- BuiltInSynthTransport ---

BuiltInSynthTransport::BuiltInSynthTransport(BuiltInSynth& synth, MidiPort accepted_port) noexcept
    : synth_(synth), accepted_port_(accepted_port) {}

std::string BuiltInSynthTransport::status_detail() const {
    if (status() == TransportStatus::CONNECTED) {
        return std::string("Audio synth active on ") + midi_port_name(accepted_port());
    }
    return "Built-in MIDI synth disconnected";
}

bool BuiltInSynthTransport::connect() {
    status_.store(TransportStatus::CONNECTED, std::memory_order_release);
    return true;
}

void BuiltInSynthTransport::disconnect() {
    status_.store(TransportStatus::DISCONNECTED, std::memory_order_release);
    synth_.all_sound_off();
}

void BuiltInSynthTransport::send_midi(const MidiEvent& event) {
    if (status_.load(std::memory_order_acquire) != TransportStatus::CONNECTED) {
        return;
    }
    if (event.port != accepted_port_.load(std::memory_order_relaxed)) {
        filtered_count_.fetch_add(1ULL, std::memory_order_relaxed);
        return;
    }
    synth_.process_midi(event);
    sent_count_.fetch_add(1ULL, std::memory_order_relaxed);
}

void BuiltInSynthTransport::set_incoming_listener(std::function<void(const MidiEvent&)> listener) {
    incoming_listener_ = std::move(listener);
}

// --- UsbMidiDeviceStubTransport ---

std::string UsbMidiDeviceStubTransport::status_detail() const {
    if (status() == TransportStatus::PREVIEW_STUB) {
        return "USB MIDI Peripheral mode is an interface stub (not implemented)";
    }
    return "USB MIDI Peripheral disconnected (stub)";
}

bool UsbMidiDeviceStubTransport::connect() {
    status_.store(TransportStatus::PREVIEW_STUB, std::memory_order_release);
    return false;
}

void UsbMidiDeviceStubTransport::disconnect() {
    status_.store(TransportStatus::DISCONNECTED, std::memory_order_release);
}

void UsbMidiDeviceStubTransport::send_midi(const MidiEvent&) {
    dropped_count_.fetch_add(1ULL, std::memory_order_relaxed);
}

void UsbMidiDeviceStubTransport::set_incoming_listener(std::function<void(const MidiEvent&)> listener) {
    incoming_listener_ = std::move(listener);
}

void UsbMidiDeviceStubTransport::deliver_incoming_from_host(const MidiEvent& event) {
    if (status_.load(std::memory_order_acquire) == TransportStatus::DISCONNECTED) {
        return;
    }
    incoming_count_.fetch_add(1ULL, std::memory_order_relaxed);
    if (incoming_listener_) {
        incoming_listener_(event);
    }
}

// --- ExternalMidiTransport ---

ExternalMidiTransport::ExternalMidiTransport(MidiPort accepted_port) noexcept
    : accepted_port_(accepted_port) {}

std::string ExternalMidiTransport::status_detail() const {
    if (status() == TransportStatus::CONNECTED) {
        return std::string("External USB MIDI output active on ") + midi_port_name(accepted_port());
    }
    return "External USB MIDI output disconnected";
}

bool ExternalMidiTransport::connect() {
    status_.store(TransportStatus::CONNECTED, std::memory_order_release);
    return true;
}

void ExternalMidiTransport::disconnect() {
    status_.store(TransportStatus::DISCONNECTED, std::memory_order_release);
}

void ExternalMidiTransport::set_wake_callback(WakeCallback fn, void* ctx) noexcept {
    wake_ctx_.store(ctx, std::memory_order_relaxed);
    wake_fn_.store(fn, std::memory_order_release);
}

void ExternalMidiTransport::send_midi(const MidiEvent& event) {
    if (status_.load(std::memory_order_acquire) != TransportStatus::CONNECTED) {
        return;
    }
    if (event.port != accepted_port_.load(std::memory_order_relaxed)) {
        filtered_count_.fetch_add(1ULL, std::memory_order_relaxed);
        return;
    }
    if (event.raw_bytes.empty()) {
        return;
    }
    const uint8_t status_byte = event.raw_bytes[0];
    if (filter_midi_clock_.load(std::memory_order_relaxed) && status_byte == 0xF8U) {
        filtered_count_.fetch_add(1ULL, std::memory_order_relaxed);
        return;
    }
    if (event.raw_bytes.size() > MAX_MSG_BYTES) {
        filtered_count_.fetch_add(1ULL, std::memory_order_relaxed);
        return;
    }

    const uint32_t wr = write_idx_.load(std::memory_order_relaxed);
    const uint32_t rd = read_idx_.load(std::memory_order_acquire);
    const uint32_t next_wr = (wr + 1U) & kMask;
    if (next_wr == rd) {
        overflow_count_.fetch_add(1ULL, std::memory_order_relaxed);
        return;
    }

    OutgoingMidiMsg& slot = ring_[wr];
    slot.timestamp_us = (std::isfinite(event.timestamp_us) && event.timestamp_us > 0.0)
                            ? static_cast<uint64_t>(event.timestamp_us + 0.5)
                            : 0ULL;
    slot.len = static_cast<uint8_t>(event.raw_bytes.size());
    std::memcpy(slot.data.data(), event.raw_bytes.data(), slot.len);
    write_idx_.store(next_wr, std::memory_order_release);
    sent_count_.fetch_add(1ULL, std::memory_order_relaxed);

    const WakeCallback fn = wake_fn_.load(std::memory_order_acquire);
    if (fn != nullptr) {
        fn(wake_ctx_.load(std::memory_order_relaxed));
    }
}

size_t ExternalMidiTransport::drain_outgoing(OutgoingMidiMsg* out, size_t max_count) noexcept {
    if (out == nullptr || max_count == 0U) {
        return 0U;
    }
    uint32_t rd = read_idx_.load(std::memory_order_relaxed);
    const uint32_t wr = write_idx_.load(std::memory_order_acquire);
    size_t count = 0U;
    while (rd != wr && count < max_count) {
        out[count++] = ring_[rd];
        rd = (rd + 1U) & kMask;
    }
    if (count > 0U) {
        read_idx_.store(rd, std::memory_order_release);
    }
    return count;
}

void ExternalMidiTransport::set_incoming_listener(std::function<void(const MidiEvent&)> listener) {
    incoming_listener_ = std::move(listener);
}

}  // namespace seq
