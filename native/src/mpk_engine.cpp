#include "mpk/mpk_engine.hpp"

#include <algorithm>
#include <cmath>
#include <cstring>

namespace mpk {

namespace {

std::array<char, 17> read_preset_name_ascii(const MpkPlayBoard& board) noexcept {
    std::array<char, 17> out{};
    const auto& sram = board.core().sram_data();
    const uint32_t off = MPK_ACTIVE_PRESET_ADDR - SRAM_BASE;
    if (off + 16U <= sram.size()) {
        for (size_t i = 0U; i < 16U; ++i) {
            const uint8_t c = sram[off + i];
            if (c == 0U) break;
            out[i] = (c >= 0x20U && c < 0x7FU) ? static_cast<char>(c) : ' ';
        }
    }
    return out;
}

}  // namespace

MpkPlayEngine::MpkPlayEngine(
    const std::string& firmware_path,
    uint32_t sample_rate,
    bool usb_connected,
    const std::vector<uint8_t>* nvram)
    : MpkPlayEngine(
          load_mpk_firmware_file(firmware_path),
          sample_rate,
          usb_connected,
          nvram) {}

MpkPlayEngine::MpkPlayEngine(
    const MpkFirmwareImage& fw,
    uint32_t sample_rate,
    bool usb_connected,
    const std::vector<uint8_t>* nvram)
    : board_(fw, usb_connected, nvram),
      synth_(sample_rate),
      bridge_(sample_rate),
      synth_transport_(synth_, seq::MidiPort::DIN_MIDI),
      external_midi_transport_(seq::MidiPort::USB_PERF),
      sample_rate_(std::clamp(sample_rate, 8000U, 192000U)) {
    pending_cmds_.reserve(MAX_PENDING_CMDS);
    scratch_cmds_.reserve(MAX_PENDING_CMDS);
    scheduled_events_.reserve(MAX_SCHEDULED_EVENTS);
    rt_midi_scratch_.raw_bytes.reserve(64U);
    init_defaults();
}

void MpkPlayEngine::init_defaults() {
    last_active_note_.fill(-1);
    key_break_down_.fill(0U);
    key_pending_release_.fill(0U);

    synth_.reset();
    synth_.set_sample_rate(sample_rate_);
    synth_.set_channel_preset_index(0U, 4U);  // Grand Piano (Voice 0)
    synth_.set_channel_is_drum(9U, true);
    synth_.set_drum_kit_index(4U);
    synth_.set_channel_drum_kit_index(9U, 4U);
    synth_.set_reverb_mix(0.35f);
    synth_.set_reverb_size(0.55f);
    synth_.set_chorus_mix(0.30f);
    synth_.set_master_volume(1.0f);

    bridge_.reset();
    bridge_.set_sample_rate(sample_rate_);

    synth_transport_.connect();
    external_midi_transport_.set_accepted_port(seq::MidiPort::USB_PERF);
    board_.set_capture_streams(false);
    board_.set_sam2635_midi_callback(&MpkPlayEngine::on_sam_midi_rt, this);
    board_.set_usb_midi_callback(&MpkPlayEngine::on_usb_midi_rt, this);
    board_.set_usb_hid_callback(&MpkPlayEngine::on_usb_hid_rt, this);
}

void MpkPlayEngine::boot(bool enable_internal_sounds) {
    std::lock_guard<std::mutex> lk(engine_mutex_);
    {
        std::lock_guard<std::mutex> clk(cmd_mutex_);
        pending_cmds_.clear();
    }
    scheduled_events_.clear();
    last_active_note_.fill(-1);
    key_break_down_.fill(0U);
    key_pending_release_.fill(0U);
    tick_accum_ = 0.0;
    sam2635_midi_events_ = 0ULL;
    usb_midi_events_ = 0ULL;
    usb_hid_replies_.store(0ULL, std::memory_order_relaxed);
    faulted_ = false;
    {
        std::lock_guard<std::mutex> slk(snap_mutex_);
        monitor_head_ = 0U;
        monitor_count_ = 0U;
    }

    init_defaults();
    board_.set_volume_raw_norm(0.85f);  // Avoid booting with physical Master Volume knob at 0%
    board_.boot();
    if (enable_internal_sounds && board_.amp_muted()) {
        board_.button_tap(MpkButton::INTERNAL_SOUNDS, 18.0, 15.0);
    }
    mute_gain_ = (!board_.amp_muted() && board_.sam2635_reset_n()) ? 1.0f : 0.0f;
    update_snapshot_locked(0.0f, 0.0f);
}

void MpkPlayEngine::set_sample_rate(uint32_t sample_rate) {
    std::lock_guard<std::mutex> lk(engine_mutex_);
    sample_rate_ = std::clamp(sample_rate, 8000U, 192000U);
    synth_.set_sample_rate(sample_rate_);
    bridge_.set_sample_rate(sample_rate_);
}

bool MpkPlayEngine::load_sample_bank(const uint8_t* data, size_t size) {
    std::lock_guard<std::mutex> lk(engine_mutex_);
    const bool ok = synth_.load_sample_bank(data, size);
    std::lock_guard<std::mutex> slk(snap_mutex_);
    fast_snapshot_.sample_bank_loaded = synth_.has_sample_bank();
    fast_snapshot_.sample_bank_bytes = static_cast<uint64_t>(synth_.sample_bank_ram_bytes());
    return ok;
}

bool MpkPlayEngine::has_sample_bank() const {
    std::lock_guard<std::mutex> slk(snap_mutex_);
    return fast_snapshot_.sample_bank_loaded;
}

uint64_t MpkPlayEngine::sample_bank_ram_bytes() const {
    std::lock_guard<std::mutex> slk(snap_mutex_);
    return fast_snapshot_.sample_bank_bytes;
}

seq::MidiTransport& MpkPlayEngine::active_transport_ref() noexcept {
    switch (active_transport_kind_.load(std::memory_order_acquire)) {
        case seq::TransportKind::USB_MIDI_STUB:
            return usb_stub_transport_;
        case seq::TransportKind::EXTERNAL_USB_MIDI:
            return external_midi_transport_;
        case seq::TransportKind::BUILT_IN_SYNTH:
        case seq::TransportKind::BOTH_SYNTH_AND_EXTERNAL:
        default:
            return synth_transport_;
    }
}

const seq::MidiTransport& MpkPlayEngine::active_transport_ref() const noexcept {
    return const_cast<MpkPlayEngine*>(this)->active_transport_ref();
}

void MpkPlayEngine::push_cmd(const PendingCmd& cmd) {
    std::lock_guard<std::mutex> lk(cmd_mutex_);
    if (pending_cmds_.size() >= MAX_PENDING_CMDS) {
        pending_cmds_.erase(pending_cmds_.begin());
    }
    pending_cmds_.push_back(cmd);
}

void MpkPlayEngine::schedule_event(uint64_t due_tick, ScheduledKind kind, uint8_t a, uint8_t b) {
    if (scheduled_events_.size() >= MAX_SCHEDULED_EVENTS) {
        scheduled_events_.erase(scheduled_events_.begin());
    }
    ScheduledEvent ev{due_tick, kind, a, b};
    auto it = std::lower_bound(
        scheduled_events_.begin(),
        scheduled_events_.end(),
        due_tick,
        [](const ScheduledEvent& lhs, uint64_t rhs) { return lhs.due_tick < rhs; });
    scheduled_events_.insert(it, ev);
}

void MpkPlayEngine::execute_scheduled_event_locked(const ScheduledEvent& ev) {
    switch (ev.kind) {
        case ScheduledKind::KEY_MAKE_DOWN: {
            const uint8_t key = ev.a;
            if (key < 25U) {
                board_.set_key_make(key, true);
                if (key_pending_release_[key] != 0U) {
                    key_pending_release_[key] = 0U;
                    // Hold Make >= 250 us (15 ticks) before releasing so scan captures Note On
                    schedule_event(board_.tick_count() + 15ULL, ScheduledKind::KEY_BREAK_UP, key, 1U);
                }
            }
            break;
        }
        case ScheduledKind::KEY_BREAK_UP: {
            const uint8_t key = ev.a;
            if (key < 25U) {
                if (ev.b == 1U) {
                    board_.set_key_make(key, false);
                    schedule_event(board_.tick_count() + 20ULL, ScheduledKind::KEY_BREAK_UP, key, 0U);
                } else {
                    board_.set_key_break(key, false);
                    key_break_down_[key] = 0U;
                }
            }
            break;
        }
        case ScheduledKind::BTN_RELEASE:
            board_.set_button(static_cast<MpkButton>(ev.a), false);
            break;
        case ScheduledKind::ENC_PHASE:
            board_.set_encoder_pins(ev.a & 0x03U);
            break;
    }
}

void MpkPlayEngine::drain_due_scheduled_events_locked(uint64_t up_to_tick) {
    while (!scheduled_events_.empty() && scheduled_events_.front().due_tick <= up_to_tick) {
        const ScheduledEvent ev = scheduled_events_.front();
        scheduled_events_.erase(scheduled_events_.begin());
        execute_scheduled_event_locked(ev);
    }
}

void MpkPlayEngine::apply_command_locked(const PendingCmd& cmd) {
    const uint64_t now = board_.tick_count();
    switch (cmd.type) {
        case CmdType::KEY_EVENT: {
            const uint8_t key = cmd.u8_a;
            if (key >= 25U) break;
            if (cmd.bool_arg) {
                key_pending_release_[key] = 0U;
                if (key_break_down_[key] == 0U) {
                    key_break_down_[key] = 1U;
                    board_.set_key_break(key, true);
                    const uint32_t dt = keybed_velocity_to_dt_ticks(key, cmd.u8_b);
                    schedule_event(now + dt, ScheduledKind::KEY_MAKE_DOWN, key);
                } else {
                    board_.set_key_make(key, true);
                }
            } else {
                if (key_break_down_[key] != 0U) {
                    bool waiting_make = false;
                    for (const auto& ev : scheduled_events_) {
                        if (ev.kind == ScheduledKind::KEY_MAKE_DOWN && ev.a == key) {
                            waiting_make = true;
                            break;
                        }
                    }
                    if (waiting_make) {
                        key_pending_release_[key] = 1U;
                    } else {
                        board_.set_key_make(key, false);
                        schedule_event(now + 20ULL, ScheduledKind::KEY_BREAK_UP, key, 0U);
                    }
                }
            }
            break;
        }
        case CmdType::PAD_EVENT:
            board_.set_pad_pressure(cmd.u8_a, cmd.bool_arg ? cmd.f0 : 0.0f);
            break;
        case CmdType::BUTTON_EVENT:
            if (cmd.bool_arg && static_cast<MpkButton>(cmd.u8_a) == MpkButton::FAVORITES) {
                bridge_.set_user_override(0U, false);
                bridge_.set_user_override(9U, false);
            }
            board_.set_button(static_cast<MpkButton>(cmd.u8_a), cmd.bool_arg);
            break;
        case CmdType::TAP_BUTTON:
            if (static_cast<MpkButton>(cmd.u8_a) == MpkButton::FAVORITES) {
                bridge_.set_user_override(0U, false);
                bridge_.set_user_override(9U, false);
            }
            board_.set_button(static_cast<MpkButton>(cmd.u8_a), true);
            schedule_event(
                now + static_cast<uint64_t>(std::max(1.0, cmd.double_arg) * 50.0),
                ScheduledKind::BTN_RELEASE,
                cmd.u8_a);
            break;
        case CmdType::ENCODER_TURN: {
            if (cmd.i32_a == 0) break;
            bridge_.set_user_override(0U, false);
            bridge_.set_user_override(9U, false);
            static constexpr std::array<uint8_t, 4> kCw = {1U, 0U, 2U, 3U};
            static constexpr std::array<uint8_t, 4> kCcw = {2U, 0U, 1U, 3U};
            const auto& seq = (cmd.i32_a > 0) ? kCw : kCcw;
            const int n = std::min(16, std::abs(cmd.i32_a));
            uint64_t t = now;
            for (int step = 0; step < n; ++step) {
                for (const uint8_t pins : seq) {
                    schedule_event(t, ScheduledKind::ENC_PHASE, pins);
                    t += 50ULL;  // 1 ms per Gray phase
                }
                t += 2750ULL;  // 55 ms detent settle
            }
            break;
        }
        case CmdType::KNOB_SET:
            board_.set_knob_raw_norm(cmd.u8_a, cmd.f0);
            break;
        case CmdType::VOLUME_SET:
            board_.set_volume_raw_norm(cmd.f0);
            break;
        case CmdType::JOYSTICK_SET:
            board_.set_joystick_norm(cmd.f0, cmd.f1);
            break;
        case CmdType::SUSTAIN_SET:
            board_.set_sustain_pin(cmd.bool_arg);
            break;
        case CmdType::BATTERY_SET:
            board_.set_battery_adc_raw(cmd.u16_a);
            break;
        case CmdType::USB_MIDI_PKTS:
            board_.queue_usb_midi_rx_packets(cmd.payload.data(), cmd.payload_len);
            break;
        case CmdType::USB_HID_PROBE:
            board_.queue_usb_hid_rx(cmd.payload.data(), cmd.payload_len);
            break;
        case CmdType::SET_TRANSPORT: {
            active_transport_kind_.store(cmd.transport, std::memory_order_release);
            switch (cmd.transport) {
                case seq::TransportKind::BUILT_IN_SYNTH:
                    synth_transport_.connect();
                    break;
                case seq::TransportKind::USB_MIDI_STUB:
                    usb_stub_transport_.connect();
                    break;
                case seq::TransportKind::EXTERNAL_USB_MIDI:
                    external_midi_transport_.connect();
                    break;
                case seq::TransportKind::BOTH_SYNTH_AND_EXTERNAL:
                    synth_transport_.connect();
                    external_midi_transport_.connect();
                    break;
            }
            break;
        }
        case CmdType::SET_CHANNEL_SLOT:
            bridge_.set_user_override(cmd.u8_a, true);
            seq::apply_channel_slot_config(synth_, cmd.u8_a, cmd.slot_cfg);
            break;
        case CmdType::CLEAR_BRIDGE_OVERRIDES: {
            for (uint8_t ch = 0U; ch < 16U; ++ch) {
                bridge_.set_user_override(ch, false);
                synth_.set_channel_muted(ch, false);
                synth_.set_channel_volume(ch, 0.85f);
                synth_.set_channel_pan(ch, 0.0f);
                synth_.set_channel_reverb_send(ch, 0.35f);
                synth_.set_channel_chorus_send(ch, 0.20f);
            }
            const uint8_t pc0[2] = {0xC0U, bridge_.active_gm_program()};
            const uint8_t pc9[2] = {0xC9U, bridge_.active_drum_kit_pc()};
            bridge_.process_midi(pc0, sizeof(pc0), synth_);
            bridge_.process_midi(pc9, sizeof(pc9), synth_);
            break;
        }
        case CmdType::SET_CHANNEL_MUTED:
            synth_.set_channel_muted(cmd.u8_a, cmd.bool_arg);
            break;
        case CmdType::SET_MASTER_VOL:
            synth_.set_master_volume(cmd.f0);
            break;
        case CmdType::SET_MASTER_MUTED:
            synth_.set_master_muted(cmd.bool_arg);
            break;
        case CmdType::SET_MASTER_FX:
            synth_.set_reverb_mix(cmd.f0);
            synth_.set_reverb_size(cmd.f1);
            synth_.set_chorus_mix(cmd.f2);
            break;
        case CmdType::SET_DRUM_POLYPHONY:
            synth_.set_drum_polyphony(cmd.drum_polyphony);
            break;
        case CmdType::SYNTH_AUDITION_MIDI:
            synth_.process_midi_bytes(cmd.payload.data(), cmd.payload_len);
            break;
        case CmdType::SYNTH_ALL_NOTES_OFF:
            synth_.all_notes_off(cmd.i32_a);
            break;
        case CmdType::SYNTH_ALL_SOUND_OFF:
            synth_.all_sound_off(cmd.i32_a);
            break;
    }
}

void MpkPlayEngine::push_monitor_locked(seq::MidiPort port, const uint8_t* msg, size_t len) noexcept {
    const double ts_us = static_cast<double>(board_.tick_count()) * 20.0;
    const uint8_t stored_len = static_cast<uint8_t>(std::min<size_t>(len, 8U));
    if (monitor_count_ < MAX_MONITOR_EVENTS) {
        const size_t idx = (monitor_head_ + monitor_count_) % MAX_MONITOR_EVENTS;
        auto& slot = monitor_ring_[idx];
        slot.port = port;
        slot.timestamp_us = ts_us;
        slot.len = stored_len;
        std::memcpy(slot.bytes.data(), msg, stored_len);
        ++monitor_count_;
    } else {
        auto& slot = monitor_ring_[monitor_head_];
        slot.port = port;
        slot.timestamp_us = ts_us;
        slot.len = stored_len;
        std::memcpy(slot.bytes.data(), msg, stored_len);
        monitor_head_ = (monitor_head_ + 1U) % MAX_MONITOR_EVENTS;
    }
}

void MpkPlayEngine::on_sam_midi_rt(const uint8_t* msg, size_t len, void* ctx) {
    auto* self = static_cast<MpkPlayEngine*>(ctx);
    if (msg == nullptr || len == 0U) return;

    ++self->sam2635_midi_events_;
    const seq::TransportKind tk = self->active_transport_kind_.load(std::memory_order_acquire);
    if (tk == seq::TransportKind::BUILT_IN_SYNTH || tk == seq::TransportKind::BOTH_SYNTH_AND_EXTERNAL) {
        self->bridge_.process_midi(msg, len, self->synth_);
        seq::track_midi_active_notes(msg, len, self->last_active_note_);
    }
    std::lock_guard<std::mutex> slk(self->snap_mutex_);
    self->push_monitor_locked(seq::MidiPort::DIN_MIDI, msg, len);
}

void MpkPlayEngine::on_usb_midi_rt(const uint8_t* msg, size_t len, void* ctx) {
    auto* self = static_cast<MpkPlayEngine*>(ctx);
    if (msg == nullptr || len == 0U) return;

    ++self->usb_midi_events_;
    const bool is_sysex = (msg[0] == 0xF0U);
    const seq::MidiPort port = is_sysex ? seq::MidiPort::USB_EDITOR : seq::MidiPort::USB_PERF;

    const seq::TransportKind tk = self->active_transport_kind_.load(std::memory_order_acquire);
    if (!is_sysex && len <= self->rt_midi_scratch_.raw_bytes.capacity()) {
        self->rt_midi_scratch_.port = seq::MidiPort::USB_PERF;
        self->rt_midi_scratch_.timestamp_us = static_cast<double>(self->board_.tick_count()) * 20.0;
        self->rt_midi_scratch_.raw_bytes.assign(msg, msg + len);
        if (tk == seq::TransportKind::USB_MIDI_STUB) {
            self->usb_stub_transport_.send_midi(self->rt_midi_scratch_);
            seq::track_midi_active_notes(msg, len, self->last_active_note_);
        } else if (tk == seq::TransportKind::EXTERNAL_USB_MIDI ||
                   tk == seq::TransportKind::BOTH_SYNTH_AND_EXTERNAL) {
            self->external_midi_transport_.send_midi(self->rt_midi_scratch_);
            if (tk == seq::TransportKind::EXTERNAL_USB_MIDI) {
                seq::track_midi_active_notes(msg, len, self->last_active_note_);
            }
        }
    }

    std::lock_guard<std::mutex> slk(self->snap_mutex_);
    self->push_monitor_locked(port, msg, len);
}

void MpkPlayEngine::on_usb_hid_rt(const uint8_t*, void* ctx) {
    auto* self = static_cast<MpkPlayEngine*>(ctx);
    self->usb_hid_replies_.fetch_add(1ULL, std::memory_order_relaxed);
}

void MpkPlayEngine::process_audio(float* interleaved_lr, uint32_t num_frames) {
    if (interleaved_lr == nullptr || num_frames == 0U) {
        return;
    }

    std::unique_lock<std::mutex> lk(engine_mutex_, std::try_to_lock);
    if (!lk.owns_lock()) {
        std::memset(interleaved_lr, 0, static_cast<size_t>(num_frames) * 2U * sizeof(float));
        return;
    }

    if (!board_.booted() && !faulted_) {
        try {
            board_.boot();
        } catch (const std::exception&) {
            faulted_ = true;
        }
    }

    if (!faulted_) {
        std::lock_guard<std::mutex> clk(cmd_mutex_);
        scratch_cmds_.swap(pending_cmds_);
    }
    for (const auto& cmd : scratch_cmds_) {
        apply_command_locked(cmd);
    }
    scratch_cmds_.clear();

    if (board_.has_fault()) {
        faulted_ = true;
    }

    if (!faulted_) {
        tick_accum_ += (static_cast<double>(num_frames) * 50'000.0) / static_cast<double>(sample_rate_);
        const uint64_t advance = static_cast<uint64_t>(tick_accum_);
        tick_accum_ -= static_cast<double>(advance);
        const uint64_t target_tick = board_.tick_count() + advance;

        while (board_.tick_count() < target_tick && !board_.has_fault()) {
            drain_due_scheduled_events_locked(board_.tick_count());
            uint64_t next_tick = target_tick;
            if (!scheduled_events_.empty() && scheduled_events_.front().due_tick < next_tick) {
                next_tick = scheduled_events_.front().due_tick;
            }
            if (next_tick > board_.tick_count()) {
                board_.step_ticks(static_cast<uint32_t>(next_tick - board_.tick_count()));
            }
        }
        drain_due_scheduled_events_locked(board_.tick_count());
        if (board_.has_fault()) {
            faulted_ = true;
        }
    }

    if (faulted_) {
        std::memset(interleaved_lr, 0, static_cast<size_t>(num_frames) * 2U * sizeof(float));
        update_snapshot_locked(0.0f, 0.0f);
        return;
    }

    synth_.render_stereo(interleaved_lr, num_frames);
    bridge_.process_audio_eq(interleaved_lr, num_frames);

    const seq::TransportKind tk = active_transport_kind_.load(std::memory_order_acquire);
    const bool use_synth = (tk == seq::TransportKind::BUILT_IN_SYNTH ||
                            tk == seq::TransportKind::BOTH_SYNTH_AND_EXTERNAL);
    const bool hardware_audible = !board_.amp_muted() && board_.sam2635_reset_n();
    const float target_mute = (use_synth && hardware_audible) ? 1.0f : 0.0f;
    const float ramp_step = 1.0f / std::max(1.0f, 0.002f * static_cast<float>(sample_rate_));

    float peak_l = 0.0f;
    float peak_r = 0.0f;
    for (uint32_t i = 0U; i < num_frames; ++i) {
        if (mute_gain_ < target_mute) {
            mute_gain_ = std::min(target_mute, mute_gain_ + ramp_step);
        } else if (mute_gain_ > target_mute) {
            mute_gain_ = std::max(target_mute, mute_gain_ - ramp_step);
        }
        const float l = interleaved_lr[i * 2U + 0U] * mute_gain_;
        const float r = interleaved_lr[i * 2U + 1U] * mute_gain_;
        interleaved_lr[i * 2U + 0U] = l;
        interleaved_lr[i * 2U + 1U] = r;
        peak_l = std::max(peak_l, std::fabs(l));
        peak_r = std::max(peak_r, std::fabs(r));
    }

    update_snapshot_locked(peak_l, peak_r);
}

void MpkPlayEngine::update_snapshot_locked(float peak_l, float peak_r) {
    MpkFastSnapshot next{};
    next.oled_fb = board_.oled().vram();
    next.oled_generation = board_.oled().generation();
    next.oled_display_on = board_.oled().display_on();
    next.led_levels = board_.led_levels();
    next.amp_muted = board_.amp_muted();
    next.sam2635_reset_n = board_.sam2635_reset_n();
    next.snake_active = board_.snake_active();
    next.live_mode = board_.live_mode();
    next.live_voice = board_.live_voice();
    next.live_drum_kit = board_.live_drum_kit();
    next.active_gm_prog = bridge_.active_gm_program();
    next.active_preset_name = read_preset_name_ascii(board_);
    next.eq_low_norm = bridge_.eq_low_norm();
    next.eq_high_norm = bridge_.eq_high_norm();

    const seq::TransportKind tk = active_transport_kind_.load(std::memory_order_acquire);
    next.transport_kind = tk;
    if (tk == seq::TransportKind::BOTH_SYNTH_AND_EXTERNAL) {
        const auto ext_st = external_midi_transport_.status();
        next.transport_status = (ext_st == seq::TransportStatus::CONNECTED) ? ext_st : synth_transport_.status();
    } else {
        next.transport_status = active_transport_ref().status();
    }

    next.active_voices = static_cast<uint32_t>(synth_.active_voice_count());
    const uint16_t ch_mask = synth_.active_channel_mask();
    next.active_channel_mask = ch_mask;
    next.sample_bank_loaded = synth_.has_sample_bank();
    next.sample_bank_bytes = static_cast<uint64_t>(synth_.sample_bank_ram_bytes());
    for (size_t ch = 0U; ch < 16U; ++ch) {
        if (((ch_mask >> ch) & 1U) == 0U && tk == seq::TransportKind::BUILT_IN_SYNTH) {
            last_active_note_[ch] = -1;
        }
        next.last_active_note[ch] = last_active_note_[ch];
    }
    next.peak_l = peak_l;
    next.peak_r = peak_r;
    next.sam2635_midi_events = sam2635_midi_events_;
    next.usb_midi_events = usb_midi_events_;
    next.usb_hid_replies = usb_hid_replies_.load(std::memory_order_relaxed);
    next.flash_erases = board_.flash_erases();
    next.faulted = faulted_;

    std::lock_guard<std::mutex> slk(snap_mutex_);
    fast_snapshot_ = next;
}

MpkFastSnapshot MpkPlayEngine::read_fast_snapshot() const {
    std::lock_guard<std::mutex> slk(snap_mutex_);
    return fast_snapshot_;
}

std::vector<seq::MidiEvent> MpkPlayEngine::drain_monitor_events() {
    std::lock_guard<std::mutex> slk(snap_mutex_);
    std::vector<seq::MidiEvent> out;
    out.reserve(monitor_count_);
    for (size_t i = 0U; i < monitor_count_; ++i) {
        const size_t idx = (monitor_head_ + i) % MAX_MONITOR_EVENTS;
        const auto& slot = monitor_ring_[idx];
        seq::MidiEvent ev;
        ev.port = slot.port;
        ev.timestamp_us = slot.timestamp_us;
        ev.raw_bytes.assign(slot.bytes.data(), slot.bytes.data() + slot.len);
        out.push_back(std::move(ev));
    }
    monitor_head_ = 0U;
    monitor_count_ = 0U;
    return out;
}

std::vector<uint8_t> MpkPlayEngine::export_nvram() const {
    std::lock_guard<std::mutex> lk(engine_mutex_);
    return board_.snapshot_nvram();
}

std::string MpkPlayEngine::active_transport_detail() const {
    return active_transport_ref().status_detail();
}

void MpkPlayEngine::queue_key(uint8_t key_idx, uint8_t velocity, bool pressed) {
    PendingCmd cmd;
    cmd.type = CmdType::KEY_EVENT;
    cmd.u8_a = key_idx;
    cmd.u8_b = velocity;
    cmd.bool_arg = pressed;
    push_cmd(cmd);
}

void MpkPlayEngine::queue_pad(uint8_t pad_idx, float pressure, bool pressed) {
    PendingCmd cmd;
    cmd.type = CmdType::PAD_EVENT;
    cmd.u8_a = pad_idx;
    cmd.f0 = pressure;
    cmd.bool_arg = pressed;
    push_cmd(cmd);
}

void MpkPlayEngine::queue_button(MpkButton btn, bool pressed) {
    PendingCmd cmd;
    cmd.type = CmdType::BUTTON_EVENT;
    cmd.u8_a = static_cast<uint8_t>(btn);
    cmd.bool_arg = pressed;
    push_cmd(cmd);
}

void MpkPlayEngine::queue_tap_button(MpkButton btn, double hold_ms) {
    PendingCmd cmd;
    cmd.type = CmdType::TAP_BUTTON;
    cmd.u8_a = static_cast<uint8_t>(btn);
    cmd.double_arg = hold_ms;
    push_cmd(cmd);
}

void MpkPlayEngine::queue_encoder_turn(int steps) {
    PendingCmd cmd;
    cmd.type = CmdType::ENCODER_TURN;
    cmd.i32_a = steps;
    push_cmd(cmd);
}

void MpkPlayEngine::queue_knob(uint8_t knob_idx, float norm) {
    PendingCmd cmd;
    cmd.type = CmdType::KNOB_SET;
    cmd.u8_a = knob_idx;
    cmd.f0 = norm;
    push_cmd(cmd);
}

void MpkPlayEngine::queue_volume(float norm) {
    PendingCmd cmd;
    cmd.type = CmdType::VOLUME_SET;
    cmd.f0 = norm;
    push_cmd(cmd);
}

void MpkPlayEngine::queue_joystick(float axis12, float axis14) {
    PendingCmd cmd;
    cmd.type = CmdType::JOYSTICK_SET;
    cmd.f0 = axis12;
    cmd.f1 = axis14;
    push_cmd(cmd);
}

void MpkPlayEngine::queue_sustain(bool down) {
    PendingCmd cmd;
    cmd.type = CmdType::SUSTAIN_SET;
    cmd.bool_arg = down;
    push_cmd(cmd);
}

void MpkPlayEngine::queue_battery_adc(uint16_t raw12) {
    PendingCmd cmd;
    cmd.type = CmdType::BATTERY_SET;
    cmd.u16_a = raw12;
    push_cmd(cmd);
}

bool MpkPlayEngine::queue_usb_midi_in(const uint8_t* raw_midi, size_t len) {
    PendingCmd cmd;
    cmd.type = CmdType::USB_MIDI_PKTS;
    const size_t n = encode_usb_midi_packets(raw_midi, len, cmd.payload.data(), cmd.payload.size());
    if (n == 0U) {
        return false;
    }
    cmd.payload_len = static_cast<uint16_t>(n);
    push_cmd(cmd);
    return true;
}

bool MpkPlayEngine::queue_usb_sysex_in(const uint8_t* sysex_frame, size_t len) {
    if (sysex_frame == nullptr || len < 2U || sysex_frame[0] != 0xF0U || sysex_frame[len - 1U] != 0xF7U) {
        return false;
    }
    return queue_usb_midi_in(sysex_frame, len);
}

bool MpkPlayEngine::queue_usb_hid_probe(uint8_t opcode) {
    PendingCmd cmd;
    cmd.type = CmdType::USB_HID_PROBE;
    cmd.payload.fill(0U);
    cmd.payload[0] = 0x55U;
    cmd.payload[1] = 0x4FU;
    cmd.payload[2] = opcode;
    cmd.payload_len = 32U;
    push_cmd(cmd);
    return true;
}

void MpkPlayEngine::queue_set_transport(seq::TransportKind kind) {
    PendingCmd cmd;
    cmd.type = CmdType::SET_TRANSPORT;
    cmd.transport = kind;
    push_cmd(cmd);
}

void MpkPlayEngine::queue_set_channel_slot_config(uint8_t channel, const seq::SynthChannelSlotConfig& cfg) {
    PendingCmd cmd;
    cmd.type = CmdType::SET_CHANNEL_SLOT;
    cmd.u8_a = channel & 0x0FU;
    cmd.slot_cfg = cfg;
    push_cmd(cmd);
}

void MpkPlayEngine::queue_clear_bridge_overrides() {
    PendingCmd cmd;
    cmd.type = CmdType::CLEAR_BRIDGE_OVERRIDES;
    push_cmd(cmd);
}

void MpkPlayEngine::queue_set_channel_muted(uint8_t channel, bool muted) {
    PendingCmd cmd;
    cmd.type = CmdType::SET_CHANNEL_MUTED;
    cmd.u8_a = channel & 0x0FU;
    cmd.bool_arg = muted;
    push_cmd(cmd);
}

void MpkPlayEngine::queue_set_master_volume(float gain) {
    PendingCmd cmd;
    cmd.type = CmdType::SET_MASTER_VOL;
    cmd.f0 = gain;
    push_cmd(cmd);
}

void MpkPlayEngine::queue_set_master_muted(bool muted) {
    PendingCmd cmd;
    cmd.type = CmdType::SET_MASTER_MUTED;
    cmd.bool_arg = muted;
    push_cmd(cmd);
}

void MpkPlayEngine::queue_set_master_fx(float reverb_mix, float reverb_size, float chorus_mix) {
    PendingCmd cmd;
    cmd.type = CmdType::SET_MASTER_FX;
    cmd.f0 = reverb_mix;
    cmd.f1 = reverb_size;
    cmd.f2 = chorus_mix;
    push_cmd(cmd);
}

void MpkPlayEngine::queue_set_drum_polyphony(seq::DrumPolyphonyMode mode) {
    PendingCmd cmd;
    cmd.type = CmdType::SET_DRUM_POLYPHONY;
    cmd.drum_polyphony = mode;
    push_cmd(cmd);
}

void MpkPlayEngine::queue_synth_audition_midi(const uint8_t* data, size_t len) {
    if (data == nullptr || len == 0U || len > 16U) {
        return;
    }
    PendingCmd cmd;
    cmd.type = CmdType::SYNTH_AUDITION_MIDI;
    std::memcpy(cmd.payload.data(), data, len);
    cmd.payload_len = static_cast<uint16_t>(len);
    push_cmd(cmd);
}

void MpkPlayEngine::queue_synth_all_notes_off(int channel) {
    PendingCmd cmd;
    cmd.type = CmdType::SYNTH_ALL_NOTES_OFF;
    cmd.i32_a = channel;
    push_cmd(cmd);
}

void MpkPlayEngine::queue_synth_all_sound_off(int channel) {
    PendingCmd cmd;
    cmd.type = CmdType::SYNTH_ALL_SOUND_OFF;
    cmd.i32_a = channel;
    push_cmd(cmd);
}

}  // namespace mpk
