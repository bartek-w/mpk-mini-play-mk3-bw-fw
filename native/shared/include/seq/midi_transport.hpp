#pragma once

#include <array>
#include <atomic>
#include <cstddef>
#include <cstdint>
#include <functional>
#include <string>

#include "seq/built_in_synth.hpp"
#include "seq/midi_types.hpp"

namespace seq {

enum class TransportKind : uint8_t {
    BUILT_IN_SYNTH = 0,
    USB_MIDI_STUB = 1,
    EXTERNAL_USB_MIDI = 2,
    BOTH_SYNTH_AND_EXTERNAL = 3,
};

enum class TransportStatus : uint8_t {
    DISCONNECTED = 0,
    CONNECTED = 1,
    PREVIEW_STUB = 2,
    ERROR = 3,
};

inline const char* transport_status_name(TransportStatus st) noexcept {
    switch (st) {
        case TransportStatus::DISCONNECTED:
            return "DISCONNECTED";
        case TransportStatus::CONNECTED:
            return "CONNECTED";
        case TransportStatus::PREVIEW_STUB:
            return "PREVIEW_STUB";
        case TransportStatus::ERROR:
            return "ERROR";
    }
    return "UNKNOWN";
}

/// Abstract pluggable MIDI output/input backend decoupling sequencer timing from delivery target.
class MidiTransport {
public:
    virtual ~MidiTransport() = default;

    virtual TransportKind kind() const noexcept = 0;
    virtual const char* id() const noexcept = 0;
    virtual const char* display_name() const noexcept = 0;
    virtual bool is_implemented() const noexcept = 0;
    virtual TransportStatus status() const noexcept = 0;
    virtual std::string status_detail() const = 0;

    virtual bool connect() = 0;
    virtual void disconnect() = 0;
    virtual void send_midi(const MidiEvent& event) = 0;
    virtual void set_incoming_listener(std::function<void(const MidiEvent&)> listener) = 0;
};

/// Default transport forwarding sequencer performance MIDI to BuiltInSynth.
/// Filters strictly on `accepted_port_` (default DIN_MIDI) to ignore editor SysEx
/// and prevent double triggers when both USB and DIN paths exist.
class BuiltInSynthTransport final : public MidiTransport {
public:
    explicit BuiltInSynthTransport(BuiltInSynth& synth, MidiPort accepted_port = MidiPort::DIN_MIDI) noexcept;

    TransportKind kind() const noexcept override { return TransportKind::BUILT_IN_SYNTH; }
    const char* id() const noexcept override { return "built_in_synth"; }
    const char* display_name() const noexcept override { return "Built-in MIDI Synth"; }
    bool is_implemented() const noexcept override { return true; }
    TransportStatus status() const noexcept override { return status_.load(std::memory_order_acquire); }
    std::string status_detail() const override;

    bool connect() override;
    void disconnect() override;
    void send_midi(const MidiEvent& event) override;
    void set_incoming_listener(std::function<void(const MidiEvent&)> listener) override;

    void set_accepted_port(MidiPort port) noexcept { accepted_port_.store(port, std::memory_order_relaxed); }
    MidiPort accepted_port() const noexcept { return accepted_port_.load(std::memory_order_relaxed); }
    uint64_t sent_count() const noexcept { return sent_count_.load(std::memory_order_relaxed); }
    uint64_t filtered_count() const noexcept { return filtered_count_.load(std::memory_order_relaxed); }

private:
    BuiltInSynth& synth_;
    std::atomic<MidiPort> accepted_port_;
    std::atomic<TransportStatus> status_{TransportStatus::DISCONNECTED};
    std::atomic<uint64_t> sent_count_{0ULL};
    std::atomic<uint64_t> filtered_count_{0ULL};
    std::function<void(const MidiEvent&)> incoming_listener_;
};

/// Interface stub for a USB MIDI Peripheral transport.
/// Never opens hardware USB gadgets in stub mode; cleanly reports PREVIEW_STUB status.
class UsbMidiDeviceStubTransport final : public MidiTransport {
public:
    TransportKind kind() const noexcept override { return TransportKind::USB_MIDI_STUB; }
    const char* id() const noexcept override { return "usb_midi_stub"; }
    const char* display_name() const noexcept override { return "USB MIDI Peripheral Stub"; }
    bool is_implemented() const noexcept override { return false; }
    TransportStatus status() const noexcept override { return status_.load(std::memory_order_acquire); }
    std::string status_detail() const override;

    bool connect() override;
    void disconnect() override;
    void send_midi(const MidiEvent& event) override;
    void set_incoming_listener(std::function<void(const MidiEvent&)> listener) override;

    /// Host delivery hook for testing incoming MIDI callbacks.
    void deliver_incoming_from_host(const MidiEvent& event);

    uint64_t dropped_count() const noexcept { return dropped_count_.load(std::memory_order_relaxed); }
    uint64_t incoming_count() const noexcept { return incoming_count_.load(std::memory_order_relaxed); }

private:
    std::atomic<TransportStatus> status_{TransportStatus::DISCONNECTED};
    std::atomic<uint64_t> dropped_count_{0ULL};
    std::atomic<uint64_t> incoming_count_{0ULL};
    std::function<void(const MidiEvent&)> incoming_listener_;
};

/// Real-time lock-free SPSC outgoing MIDI queue for external USB MIDI hardware hosts
/// (e.g. Akai MPK mini Play mk3). Producer (`send_midi`) runs on the audio callback thread with
/// zero mutexes or heap allocations; consumer (`drain_outgoing`) runs on a dedicated USB thread.
class ExternalMidiTransport final : public MidiTransport {
public:
    static constexpr size_t CAPACITY = 1024U;
    static constexpr size_t MAX_MSG_BYTES = 16U;

    struct OutgoingMidiMsg {
        uint64_t timestamp_us = 0ULL;
        uint8_t len = 0U;
        std::array<uint8_t, MAX_MSG_BYTES> data{};
    };

    using WakeCallback = void (*)(void*) noexcept;

    explicit ExternalMidiTransport(MidiPort accepted_port = MidiPort::DIN_MIDI) noexcept;

    TransportKind kind() const noexcept override { return TransportKind::EXTERNAL_USB_MIDI; }
    const char* id() const noexcept override { return "external_usb_midi"; }
    const char* display_name() const noexcept override { return "External USB MIDI Synth"; }
    bool is_implemented() const noexcept override { return true; }
    TransportStatus status() const noexcept override { return status_.load(std::memory_order_acquire); }
    std::string status_detail() const override;

    bool connect() override;
    void disconnect() override;
    void send_midi(const MidiEvent& event) override;
    void set_incoming_listener(std::function<void(const MidiEvent&)> listener) override;

    /// Single-consumer pop from the lock-free ring buffer. Returns count copied into `out`.
    size_t drain_outgoing(OutgoingMidiMsg* out, size_t max_count) noexcept;

    /// Registers an optional noexcept wakeup callback invoked from `send_midi` after publishing.
    void set_wake_callback(WakeCallback fn, void* ctx) noexcept;

    void set_accepted_port(MidiPort port) noexcept { accepted_port_.store(port, std::memory_order_relaxed); }
    MidiPort accepted_port() const noexcept { return accepted_port_.load(std::memory_order_relaxed); }
    void set_filter_midi_clock(bool enabled) noexcept { filter_midi_clock_.store(enabled, std::memory_order_relaxed); }
    bool filter_midi_clock() const noexcept { return filter_midi_clock_.load(std::memory_order_relaxed); }

    uint64_t sent_count() const noexcept { return sent_count_.load(std::memory_order_relaxed); }
    uint64_t filtered_count() const noexcept { return filtered_count_.load(std::memory_order_relaxed); }
    uint64_t overflow_count() const noexcept { return overflow_count_.load(std::memory_order_relaxed); }

private:
    static constexpr uint32_t kMask = static_cast<uint32_t>(CAPACITY - 1U);

    std::atomic<MidiPort> accepted_port_;
    std::atomic<bool> filter_midi_clock_{true};
    std::atomic<TransportStatus> status_{TransportStatus::DISCONNECTED};
    std::atomic<uint64_t> sent_count_{0ULL};
    std::atomic<uint64_t> filtered_count_{0ULL};
    std::atomic<uint64_t> overflow_count_{0ULL};

    std::array<OutgoingMidiMsg, CAPACITY> ring_{};
    std::atomic<uint32_t> write_idx_{0U};
    std::atomic<uint32_t> read_idx_{0U};

    std::atomic<WakeCallback> wake_fn_{nullptr};
    std::atomic<void*> wake_ctx_{nullptr};
    std::function<void(const MidiEvent&)> incoming_listener_;
};

}  // namespace seq
