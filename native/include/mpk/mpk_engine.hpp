#pragma once

#include <array>
#include <atomic>
#include <cstdint>
#include <mutex>
#include <string>
#include <type_traits>
#include <vector>

#include "mpk/mpk_board.hpp"
#include "mpk/sam2635_bridge.hpp"
#include "seq/built_in_synth.hpp"
#include "seq/midi_transport.hpp"
#include "seq/synth_slot_config.hpp"

namespace mpk {

/// Allocation-free POD snapshot suitable for 60 Hz UI polling.
struct MpkFastSnapshot {
    std::array<uint8_t, Ssd1306Display::FB_SIZE> oled_fb{};
    uint64_t oled_generation = 0ULL;
    bool oled_display_on = false;
    std::array<int, 24> led_levels{};
    bool amp_muted = true;
    bool sam2635_reset_n = false;
    bool snake_active = false;
    uint8_t live_mode = 0U;
    uint8_t live_voice = 0U;
    uint8_t live_drum_kit = 0U;
    uint8_t active_gm_prog = 0U;
    std::array<char, 17> active_preset_name{};
    float eq_low_norm = 0.5f;
    float eq_high_norm = 0.5f;
    seq::TransportKind transport_kind = seq::TransportKind::BUILT_IN_SYNTH;
    seq::TransportStatus transport_status = seq::TransportStatus::CONNECTED;
    uint32_t active_voices = 0U;
    uint16_t active_channel_mask = 0U;
    bool sample_bank_loaded = false;
    uint64_t sample_bank_bytes = 0ULL;
    std::array<int8_t, 16> last_active_note{};
    float peak_l = 0.0f;
    float peak_r = 0.0f;
    uint64_t sam2635_midi_events = 0ULL;
    uint64_t usb_midi_events = 0ULL;
    uint64_t usb_hid_replies = 0ULL;
    uint32_t flash_erases = 0U;
    bool faulted = false;
};

static_assert(std::is_trivially_copyable_v<MpkFastSnapshot>, "MpkFastSnapshot must stay POD");

/// Thread-safe, RT-safe native engine uniting `MpkPlayBoard` (AT32F415RBT7 v00.23),
/// `Sam2635SynthBridge`, `seq::BuiltInSynth`, and pluggable `seq::MidiTransport` backends.
class MpkPlayEngine {
public:
    static constexpr size_t MAX_MONITOR_EVENTS = 512U;
    static constexpr size_t MAX_PENDING_CMDS = 512U;
    static constexpr size_t MAX_SCHEDULED_EVENTS = 512U;

    explicit MpkPlayEngine(
        const std::string& firmware_path = default_firmware_path(),
        uint32_t sample_rate = 48000U,
        bool usb_connected = true,
        const std::vector<uint8_t>* nvram = nullptr);

    explicit MpkPlayEngine(
        const MpkFirmwareImage& fw,
        uint32_t sample_rate = 48000U,
        bool usb_connected = true,
        const std::vector<uint8_t>* nvram = nullptr);

    MpkPlayEngine(const MpkPlayEngine&) = delete;
    MpkPlayEngine& operator=(const MpkPlayEngine&) = delete;

    void boot(bool enable_internal_sounds = true);
    void set_sample_rate(uint32_t sample_rate);
    bool load_sample_bank(const uint8_t* data, size_t size);
    bool has_sample_bank() const;
    uint64_t sample_bank_ram_bytes() const;

    /// Advance MCU time in exact lockstep with `num_frames` stereo PCM rendering (RT-safe).
    void process_audio(float* interleaved_lr, uint32_t num_frames);

    // --- Non-Blocking Thread-Safe Hardware Control Queues ---
    void queue_key(uint8_t key_idx, uint8_t velocity, bool pressed);
    void queue_pad(uint8_t pad_idx, float pressure, bool pressed);
    void queue_button(MpkButton btn, bool pressed);
    void queue_tap_button(MpkButton btn, double hold_ms = 20.0);
    void queue_encoder_turn(int steps);
    void queue_knob(uint8_t knob_idx, float norm);
    void queue_volume(float norm);
    void queue_joystick(float axis12, float axis14);
    void queue_sustain(bool down);
    void queue_battery_adc(uint16_t raw12);

    bool queue_usb_midi_in(const uint8_t* raw_midi, size_t len);
    bool queue_usb_sysex_in(const uint8_t* sysex_frame, size_t len);
    bool queue_usb_hid_probe(uint8_t opcode = 0xC4U);

    // --- Shared Synth & Transport Commands ---
    void queue_set_transport(seq::TransportKind kind);
    void queue_set_channel_slot_config(uint8_t channel, const seq::SynthChannelSlotConfig& cfg);
    void queue_clear_bridge_overrides();
    void queue_set_channel_muted(uint8_t channel, bool muted);
    void queue_set_master_volume(float gain);
    void queue_set_master_muted(bool muted);
    void queue_set_master_fx(float reverb_mix, float reverb_size, float chorus_mix);
    void queue_set_drum_polyphony(seq::DrumPolyphonyMode mode);
    void queue_synth_audition_midi(const uint8_t* data, size_t len);
    void queue_synth_all_notes_off(int channel = -1);
    void queue_synth_all_sound_off(int channel = -1);

    // --- Snapshots, Telemetry & NVRAM Persistence ---
    MpkFastSnapshot read_fast_snapshot() const;
    std::vector<seq::MidiEvent> drain_monitor_events();
    std::vector<uint8_t> export_nvram() const;
    std::string active_transport_detail() const;

    // --- Direct Accessors for Host Testing / Transport Wiring ---
    MpkPlayBoard& board() noexcept { return board_; }
    const MpkPlayBoard& board() const noexcept { return board_; }
    seq::BuiltInSynth& synth() noexcept { return synth_; }
    const seq::BuiltInSynth& synth() const noexcept { return synth_; }
    seq::BuiltInSynthTransport& synth_transport() noexcept { return synth_transport_; }
    seq::UsbMidiDeviceStubTransport& usb_stub_transport() noexcept { return usb_stub_transport_; }
    seq::ExternalMidiTransport& external_midi_transport() noexcept { return external_midi_transport_; }
    const seq::ExternalMidiTransport& external_midi_transport() const noexcept { return external_midi_transport_; }

private:
    enum class CmdType : uint8_t {
        KEY_EVENT,
        PAD_EVENT,
        BUTTON_EVENT,
        TAP_BUTTON,
        ENCODER_TURN,
        KNOB_SET,
        VOLUME_SET,
        JOYSTICK_SET,
        SUSTAIN_SET,
        BATTERY_SET,
        USB_MIDI_PKTS,
        USB_HID_PROBE,
        SET_TRANSPORT,
        SET_CHANNEL_SLOT,
        CLEAR_BRIDGE_OVERRIDES,
        SET_CHANNEL_MUTED,
        SET_MASTER_VOL,
        SET_MASTER_MUTED,
        SET_MASTER_FX,
        SET_DRUM_POLYPHONY,
        SYNTH_AUDITION_MIDI,
        SYNTH_ALL_NOTES_OFF,
        SYNTH_ALL_SOUND_OFF,
    };

    struct PendingCmd {
        CmdType type = CmdType::BUTTON_EVENT;
        uint8_t u8_a = 0U;
        uint8_t u8_b = 0U;
        uint16_t u16_a = 0U;
        int32_t i32_a = 0;
        bool bool_arg = false;
        double double_arg = 0.0;
        float f0 = 0.0f;
        float f1 = 0.0f;
        float f2 = 0.0f;
        seq::TransportKind transport = seq::TransportKind::BUILT_IN_SYNTH;
        seq::DrumPolyphonyMode drum_polyphony = seq::DrumPolyphonyMode::POLY_FULL;
        seq::SynthChannelSlotConfig slot_cfg{};
        std::array<uint8_t, 512> payload{};
        uint16_t payload_len = 0U;
    };

    enum class ScheduledKind : uint8_t {
        KEY_MAKE_DOWN,
        KEY_BREAK_UP,
        BTN_RELEASE,
        ENC_PHASE,
    };

    struct ScheduledEvent {
        uint64_t due_tick = 0ULL;
        ScheduledKind kind = ScheduledKind::BTN_RELEASE;
        uint8_t a = 0U;
        uint8_t b = 0U;
    };

    struct MonitorSlot {
        seq::MidiPort port = seq::MidiPort::DIN_MIDI;
        double timestamp_us = 0.0;
        uint8_t len = 0U;
        std::array<uint8_t, 8> bytes{};
    };

    MpkPlayBoard board_;
    seq::BuiltInSynth synth_;
    Sam2635SynthBridge bridge_;
    seq::BuiltInSynthTransport synth_transport_;
    seq::UsbMidiDeviceStubTransport usb_stub_transport_;
    seq::ExternalMidiTransport external_midi_transport_;
    std::atomic<seq::TransportKind> active_transport_kind_{seq::TransportKind::BUILT_IN_SYNTH};
    uint32_t sample_rate_ = 48000U;
    double tick_accum_ = 0.0;
    float mute_gain_ = 1.0f;

    // Key Break->Make non-blocking refcounting / deferred release
    std::array<uint8_t, 25> key_break_down_{};
    std::array<uint8_t, 25> key_pending_release_{};

    uint64_t sam2635_midi_events_ = 0ULL;
    uint64_t usb_midi_events_ = 0ULL;
    std::atomic<uint64_t> usb_hid_replies_{0ULL};
    bool faulted_ = false;

    mutable std::mutex engine_mutex_;
    mutable std::mutex cmd_mutex_;
    mutable std::mutex snap_mutex_;

    std::vector<PendingCmd> pending_cmds_;
    std::vector<PendingCmd> scratch_cmds_;
    std::vector<ScheduledEvent> scheduled_events_;
    seq::MidiEvent rt_midi_scratch_{};
    std::array<MonitorSlot, MAX_MONITOR_EVENTS> monitor_ring_{};
    size_t monitor_head_ = 0U;
    size_t monitor_count_ = 0U;
    std::array<int8_t, 16> last_active_note_{};
    MpkFastSnapshot fast_snapshot_{};

    void init_defaults();
    seq::MidiTransport& active_transport_ref() noexcept;
    const seq::MidiTransport& active_transport_ref() const noexcept;
    void push_cmd(const PendingCmd& cmd);
    void schedule_event(uint64_t due_tick, ScheduledKind kind, uint8_t a = 0U, uint8_t b = 0U);
    void apply_command_locked(const PendingCmd& cmd);
    void execute_scheduled_event_locked(const ScheduledEvent& ev);
    void drain_due_scheduled_events_locked(uint64_t up_to_tick);
    void push_monitor_locked(seq::MidiPort port, const uint8_t* msg, size_t len) noexcept;
    void update_snapshot_locked(float peak_l, float peak_r);

    static void on_sam_midi_rt(const uint8_t* msg, size_t len, void* ctx);
    static void on_usb_midi_rt(const uint8_t* msg, size_t len, void* ctx);
    static void on_usb_hid_rt(const uint8_t* rep32, void* ctx);
};

}  // namespace mpk
