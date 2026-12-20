#pragma once

#include <array>
#include <cstddef>
#include <cstdint>
#include <string>
#include <vector>

#include "mpk/cortex_m4.hpp"
#include "mpk/midi_codec.hpp"
#include "mpk/mpk_loader.hpp"
#include "mpk/ssd1306.hpp"

namespace mpk {

inline constexpr uint32_t MPK_CPU_HZ = 48'000'000U;
inline constexpr uint32_t MPK_SRAM_SIZE = 0x8000U;  // 32 KiB
inline constexpr uint32_t MPK_APP_STACK_BASE = 0x2000'401CU;  // Stock .bss ends at 0x2000401B
inline constexpr uint32_t MPK_APP_STACK_TOP = 0x2000'5020U;   // App vector[0] initial MSP
inline constexpr uint32_t MPK_APP_STACK_SIZE = MPK_APP_STACK_TOP - MPK_APP_STACK_BASE;  // 4,100 B
inline constexpr uint8_t MPK_STACK_CANARY_BYTE = 0xA5U;
inline constexpr uint32_t MPK_BL_PROTECTED_END = 0x0800'5000U;
inline constexpr uint32_t MPK_NVM_START = 0x0801'CC00U;
inline constexpr uint32_t MPK_NVM_ERASED_END = 0x0801'F800U;
inline constexpr uint32_t MPK_NVM_SIZE = MPK_FLASH_BASE + MPK_FLASH_SIZE - MPK_NVM_START;  // 13 KiB (0x3400)

// Firmware hook capability bits embedded by custom AD21 builds (AD21HOOK v1)
inline constexpr uint32_t MPK_HOOK_FLAG_SW_BOOTLOADER = 1U << 0;
inline constexpr uint32_t MPK_HOOK_FLAG_NO_SNAKE = 1U << 1;
inline constexpr uint32_t MPK_HOOK_FLAG_NO_FACTORY_TEST = 1U << 2;
inline constexpr uint32_t MPK_HOOK_FLAG_REMOTE_DEBUG = 1U << 3;
inline constexpr uint32_t MPK_HOOK_FLAG_SEQUENCER = 1U << 4;
inline constexpr uint32_t MPK_HOOK_FLAG_V28_PLAY_UI = 1U << 5;
inline constexpr uint32_t MPK_HOOK_FLAG_V29_LOOPER = 1U << 6;
inline constexpr uint32_t MPK_HOOK_FLAG_SAM_DIRECT_LAB = 1U << 7;
inline constexpr uint32_t MPK_HOOK_FLAG_V31_LOOPER = 1U << 8;

// Key SRAM inspection addresses (AT32F415RBT7 v00.23)
inline constexpr uint32_t MPK_TICK_20US_ADDR = 0x2000'3F20U;
inline constexpr uint32_t MPK_OLED_RAM_FB_ADDR = 0x2000'2DC0U;
inline constexpr uint32_t MPK_SNAKE_ACTIVE_ADDR = 0x2000'3FC3U;
inline constexpr uint32_t MPK_LIVE_MODE_ADDR = 0x2000'4004U;
inline constexpr uint32_t MPK_LIVE_VOICE_ADDR = 0x2000'4005U;
inline constexpr uint32_t MPK_LIVE_DRUM_KIT_ADDR = 0x2000'4006U;
inline constexpr uint32_t MPK_ACTIVE_PRESET_ADDR = 0x2000'3740U;
inline constexpr size_t MPK_PRESET_BYTES = 215U;

inline constexpr uint32_t MPK_BLACK_KEY_MASK = 0x0054'A54AU;

enum class MpkButton : uint8_t {
    KNOB_BANK = 0,
    PAD_BANK = 1,
    INTERNAL_SOUNDS = 2,
    FAVORITES = 3,
    DRUMS = 4,
    KEYS = 5,
    FULL_LEVEL = 6,
    NOTE_REPEAT = 7,
    OCT_MINUS = 8,
    OCT_PLUS = 9,
    ARP = 10,
    TAP_TEMPO = 11,
    COUNT = 12,
};

enum MpkLedId : uint8_t {
    LED_PAD_BANK_A = 0,
    LED_PAD_BANK_B = 1,
    LED_FAVORITES = 2,
    LED_KEYS = 3,
    LED_DRUMS = 4,
    LED_INTERNAL_SOUNDS = 5,
    LED_KNOB_BANK_A = 6,
    LED_KNOB_BANK_B = 7,
    LED_FULL_LEVEL = 8,
    LED_OCT_MINUS = 9,
    LED_ARP = 10,
    LED_TAP_TEMPO = 11,
    LED_OCT_PLUS = 12,
    LED_NOTE_REPEAT = 13,
};

struct KeyContact {
    uint8_t break_col = 0U;
    uint8_t make_col = 0U;
    uint8_t row = 0U;
};

/// Return `(break_col, make_col, row)` in the `10x8` scan matrix for key `0..24`.
KeyContact key_contacts(uint8_t key_idx);

/// Invert the firmware's piecewise Break->Make velocity curve into `20 us` ticks.
uint32_t keybed_velocity_to_dt_ticks(uint8_t key_idx, uint8_t velocity, uint32_t black_scale = 9U) noexcept;

/// Return scan matrix `(col in {8,9}, row in 0..7)` for a front-panel button.
std::pair<uint8_t, uint8_t> button_matrix_pos(MpkButton btn) noexcept;

/// Map pad `0..7` to 74HC595 LED bit index `16..23`.
uint8_t pad_led_index(uint8_t pad_idx) noexcept;

using HidReportCallback = void (*)(const uint8_t* report32, void* ctx);

struct StackUsage {
    uint32_t stack_base = MPK_APP_STACK_BASE;
    uint32_t stack_top = MPK_APP_STACK_TOP;
    uint32_t stack_size = MPK_APP_STACK_SIZE;
    uint32_t sp_min = MPK_APP_STACK_TOP;
    uint32_t sp_min_pc = 0U;
    uint32_t sp_peak_bytes = 0U;
    uint32_t canary_touched_bytes = 0U;
    uint32_t peak_bytes = 0U;
    uint32_t free_margin_bytes = MPK_APP_STACK_SIZE;
    bool canary_armed = false;
    bool overflowed = false;
};

/// Cycle-accurate AT32F415RBT7 hardware & peripheral emulator running unmodified AD21 v00.23.
class MpkPlayBoard {
public:
    explicit MpkPlayBoard(
        const MpkFirmwareImage& fw,
        bool usb_connected = true,
        const std::vector<uint8_t>* nvram = nullptr);

    MpkPlayBoard(const MpkPlayBoard&) = delete;
    MpkPlayBoard& operator=(const MpkPlayBoard&) = delete;

    // --- Execution Lifecycle ---
    void boot(uint32_t max_ticks = 30'000U, double run_after_ms = 15.0);
    /// Reset MCU + peripherals to vector 0x08000000 (hardware reset semantics).
    void hard_reset(bool preserve_buttons = true);
    /// Boot starting directly from the on-chip bootloader (`0x08000000`).
    /// Returns true if it entered Bootloader USB HID mode, false if it jumped to App main loop.
    bool boot_from_bootloader(uint32_t max_ticks = 45'000U, double run_after_ms = 15.0);
    void step_bootloader_ms(double ms);
    void step_ticks(uint32_t ticks_20us, uint32_t foreground_insns_per_pass = 8'000U);
    void step_ms(double ms);
    bool booted() const noexcept { return booted_; }
    bool in_bootloader() const noexcept { return in_bootloader_; }
    bool has_fault() const noexcept { return !core_.stats().faults.empty(); }
    uint64_t tick_count() const noexcept { return tick_count_; }
    uint32_t sysreset_count() const noexcept { return sysreset_count_; }

    /// Toggle version-specific AT32F415RBT7 v00.23 SysTick HLE fast-path (default ON).
    void set_systick_hle(bool enabled) noexcept { systick_hle_enabled_ = enabled; }
    bool systick_hle_enabled() const noexcept { return systick_hle_enabled_; }

    // --- RT Stream Callbacks & Capture Control ---
    void set_capture_streams(bool enabled) noexcept { capture_streams_ = enabled; }
    void set_sam2635_midi_callback(MidiMsgCallback cb, void* ctx) noexcept {
        sam_cb_ = cb;
        sam_ctx_ = ctx;
    }
    void set_usb_midi_callback(MidiMsgCallback cb, void* ctx) noexcept {
        usb_midi_cb_ = cb;
        usb_midi_ctx_ = ctx;
    }
    void set_usb_hid_callback(HidReportCallback cb, void* ctx) noexcept {
        usb_hid_cb_ = cb;
        usb_hid_ctx_ = ctx;
    }

    // --- Raw Contact / Pin / ADC Primitives (Non-Blocking, RT-safe) ---
    void set_key_break(uint8_t key_idx, bool down) noexcept;
    void set_key_make(uint8_t key_idx, bool down) noexcept;
    void set_button(MpkButton btn, bool down) noexcept;
    void set_encoder_pins(uint8_t pins_2bit) noexcept {
        const uint8_t masked = pins_2bit & 0x03U;
        if (masked != encoder_pins_) {
            encoder_pins_ = masked;
            if (main_loop_boost_ticks_ < 8U) {
                main_loop_boost_ticks_ = 8U;
            }
        }
    }
    void set_pad_adc(uint8_t pad_idx, uint16_t adc12) noexcept;
    void set_pad_pressure(uint8_t pad_idx, float norm) noexcept;
    void set_knob_raw_norm(uint8_t knob_idx, float norm) noexcept;
    void set_volume_raw_norm(float norm) noexcept;
    void set_joystick_raw(uint16_t ch12_adc, uint16_t ch14_adc) noexcept;
    void set_joystick_norm(float axis12, float axis14) noexcept;
    void set_sustain_pin(bool down) noexcept {
        if (down != sustain_down_) {
            sustain_down_ = down;
            if (main_loop_boost_ticks_ < 4U) {
                main_loop_boost_ticks_ = 4U;
            }
        }
    }
    void set_battery_adc_raw(uint16_t adc12) noexcept;

    bool queue_usb_midi_rx_packets(const uint8_t* packets, size_t len) noexcept;
    bool queue_usb_hid_rx(const uint8_t* report32, size_t len) noexcept;

    // --- Synchronous High-Level Controls (for unit tests) ---
    void key_press(uint8_t key_idx, uint8_t velocity = 100U);
    void key_release(uint8_t key_idx);
    void key_tap(uint8_t key_idx, uint8_t velocity = 100U, double hold_ms = 25.0);

    void pad_strike(uint8_t pad_idx, float pressure = 0.8f, double hold_ms = 30.0, double release_ms = 25.0);

    void button_press(MpkButton btn, double settle_ms = 15.0);
    void button_release(MpkButton btn, double settle_ms = 10.0);
    void button_tap(MpkButton btn, double hold_ms = 18.0, double after_ms = 10.0);

    void encoder_turn(int steps, double detent_wait_ms = 55.0);
    void set_knob(uint8_t knob_idx, float norm, double settle_ms = 6.0);
    void sweep_knob(uint8_t knob_idx, float target_norm, int steps = 8);
    void set_volume(float norm, double settle_ms = 6.0);
    void set_joystick(float axis12, float axis14, double settle_ms = 5.0);
    void set_sustain(bool down, double settle_ms = 6.0);
    void set_battery_adc(uint16_t raw12, double settle_ms = 10.0);

    void send_usb_midi(const uint8_t* raw_midi, size_t len, double wait_ms = 10.0);
    void send_sysex(const uint8_t* sysex_frame, size_t len, double wait_ms = 15.0);
    void send_hid_probe(uint8_t opcode = 0xC4U, double wait_ms = 5.0);
    /// Send a 32-byte HID packet to whichever mode (Bootloader or App) is currently active.
    void send_raw_hid_report(const uint8_t* report32, size_t len, double wait_ms = 3.0);

    std::vector<std::vector<uint8_t>> drain_sam2635_midi();
    std::vector<std::vector<uint8_t>> drain_usb_midi();
    std::vector<std::array<uint8_t, 32>> drain_hid_replies();

    // --- State Inspection & Persistence ---
    bool sam2635_reset_n() const noexcept { return (gpio_odt_[3] & (1U << 2U)) != 0U; }
    bool amp_muted() const noexcept { return (gpio_odt_[0] & (1U << 15U)) != 0U; }
    uint8_t mux_sel() const noexcept { return static_cast<uint8_t>(gpio_odt_[1] & 0x7U); }
    int led_level(uint8_t led_id) const noexcept {
        return (led_id < 24U) ? led_on_counts_[led_id] : 0;
    }
    const std::array<int, 24>& led_levels() const noexcept { return led_on_counts_; }

    const Ssd1306Display& oled() const noexcept { return oled_; }
    std::array<uint8_t, Ssd1306Display::FB_SIZE> oled_ram_framebuffer();
    bool snake_active() { return read_sram_u8(MPK_SNAKE_ACTIVE_ADDR) == 1U; }
    uint8_t live_mode() { return read_sram_u8(MPK_LIVE_MODE_ADDR); }
    uint8_t live_voice() { return read_sram_u8(MPK_LIVE_VOICE_ADDR); }
    uint8_t live_drum_kit() { return read_sram_u8(MPK_LIVE_DRUM_KIT_ADDR); }
    uint8_t read_sram_u8(uint32_t addr);
    std::array<uint8_t, MPK_PRESET_BYTES> active_preset_bytes();
    std::vector<uint8_t> snapshot_nvram() const;
    std::vector<uint8_t> snapshot_flash() const { return core_.flash_data(); }
    std::array<uint8_t, 18> usb_device_descriptor();
    uint16_t usb_bcd_device();
    uint32_t flash_erases() const noexcept { return flash_erases_; }
    uint32_t min_flash_erased_addr() const noexcept { return min_flash_erased_addr_; }
    uint32_t min_flash_written_addr() const noexcept { return min_flash_written_addr_; }
    bool bootloader_region_touched() const noexcept { return bootloader_region_touched_; }
    bool usd_region_touched() const noexcept { return usd_region_touched_; }
    bool app_code_region_touched() const noexcept { return app_code_region_touched_; }
    uint32_t fw_hook_flags() const noexcept { return fw_hook_flags_; }
    StackUsage app_stack_usage() const noexcept;

    CortexM4Core& core() noexcept { return core_; }
    const CortexM4Core& core() const noexcept { return core_; }

private:
    class PeriphsMmio final : public MmioDevice {
    public:
        explicit PeriphsMmio(MpkPlayBoard& owner) noexcept : owner_(owner) {}
        uint32_t read(uint32_t offset, uint8_t size) override;
        void write(uint32_t offset, uint8_t size, uint32_t value) override;
    private:
        MpkPlayBoard& owner_;
    };

    class OtgFsMmio final : public MmioDevice {
    public:
        uint32_t read(uint32_t, uint8_t) override { return 0U; }
        void write(uint32_t, uint8_t, uint32_t) override {}
    };

    struct RxSlot {
        std::array<uint8_t, 32> data{};
        uint8_t len = 0U;
    };

    CortexM4Core core_;
    bool usb_connected_ = true;
    bool booted_ = false;
    bool in_bootloader_ = false;
    bool stack_canary_armed_ = false;
    bool capture_streams_ = true;
    bool systick_hle_enabled_ = true;

    // Dynamic App hook addresses (defaulting to stock v00.23, overridden by AD21HOOK table)
    uint32_t app_main_loop_head_ = 0x0801'9CB6U;
    std::array<uint32_t, 4> app_boot_wait_addrs_ = {
        0x0801'9AE6U,
        0x0801'9B10U,
        0x0801'9B9CU,
        0x0801'9BE2U,
    };
    uint32_t app_usbd_init_addr_ = 0x0801'9798U;
    uint32_t app_usbd_send_ep_addr_ = 0x0801'44CCU;
    uint32_t app_usbd_ept_recv_addr_ = 0x0801'466CU;
    uint32_t fw_hook_flags_ = 0U;

    PeriphsMmio periph_mmio_;
    OtgFsMmio otg_mmio_;
    std::vector<uint32_t> periph_regs_;  // 0x30000 / 4 words (O(1) RT MMIO backing)
    Ssd1306Display oled_;

    // GPIOs A=0, B=1, C=2, D=3
    std::array<uint16_t, 4> gpio_odt_{};
    std::array<uint16_t, 17> adc_channels_{};
    std::array<uint8_t, 10> col_pressed_rows_{};
    uint8_t encoder_pins_ = 0x03U;
    bool sustain_down_ = false;

    // 74HC595 24-LED 32-frame PWM ring
    std::array<uint8_t, 3> spi1_shift_{};
    std::array<uint32_t, 32> led_pwm_ring_{};
    size_t led_ring_idx_ = 0U;
    std::array<int, 24> led_on_counts_{};

    // USART1 / FLASH / DMA state
    std::array<uint8_t, 1024> dma_scratch_{};
    bool dma_ch4_pending_tc_ = false;
    uint32_t dma_ch4_poll_count_ = 0U;
    uint32_t flash_last_key_ = 0U;
    uint32_t usd_last_key_ = 0U;
    bool flash_unlocked_ = false;
    uint32_t flash_erases_ = 0U;
    uint32_t min_flash_erased_addr_ = UINT32_MAX;
    uint32_t min_flash_written_addr_ = UINT32_MAX;
    bool bootloader_region_touched_ = false;
    bool usd_region_touched_ = false;
    bool app_code_region_touched_ = false;
    uint32_t sysreset_count_ = 0U;
    uint64_t tick_count_ = 0ULL;
    uint32_t tmr3_tick_count_ = 0U;
    uint32_t main_loop_boost_ticks_ = 0U;
    uint8_t last_key_ring_wr_ = 0U;

    // Host RX ring buffers (zero-alloc)
    static constexpr size_t RX_MIDI_CAP = 32U;
    static constexpr size_t RX_HID_CAP = 8U;
    std::array<RxSlot, RX_MIDI_CAP> usb_midi_rx_ring_{};
    size_t usb_midi_rx_head_ = 0U;
    size_t usb_midi_rx_count_ = 0U;
    std::array<RxSlot, RX_HID_CAP> usb_hid_rx_ring_{};
    size_t usb_hid_rx_head_ = 0U;
    size_t usb_hid_rx_count_ = 0U;
    std::array<uint8_t, 16> usart1_rx_ring_{};
    size_t usart1_rx_head_ = 0U;
    size_t usart1_rx_count_ = 0U;

    // Stream parsers & callbacks
    SerialMidiParser sam_parser_;
    UsbMidiPacketDecoder usb_decoder_;
    MidiMsgCallback sam_cb_ = nullptr;
    void* sam_ctx_ = nullptr;
    MidiMsgCallback usb_midi_cb_ = nullptr;
    void* usb_midi_ctx_ = nullptr;
    HidReportCallback usb_hid_cb_ = nullptr;
    void* usb_hid_ctx_ = nullptr;

    std::vector<std::vector<uint8_t>> captured_sam_midi_;
    std::vector<std::vector<uint8_t>> captured_usb_midi_;
    std::vector<std::array<uint8_t, 32>> captured_hid_reports_;

    uint32_t periph_read_impl(uint32_t offset, uint8_t size);
    void periph_write_impl(uint32_t offset, uint8_t size, uint32_t value);
    uint16_t gpio_idr(size_t port_idx) const noexcept;
    void latch_led_frame() noexcept;
    void trigger_adc_dma();
    void complete_pending_uart_dma() noexcept;
    void step_systick_hle_v023();
    bool pump_host_rx();
    bool tmr3_enabled() const noexcept;
    bool systick_enabled() const noexcept;
    void paint_app_stack_canary();
    void resolve_app_hooks_from_flash(const std::vector<uint8_t>& flash);
    void install_hle_shortcuts();

    static uint32_t hle_usbd_init(CortexM4Core& core, void* ctx);
    static uint32_t hle_usbd_send_ep(CortexM4Core& core, void* ctx);
    static uint32_t hle_usbd_ept_recv(CortexM4Core& core, void* ctx);
    static uint32_t hle_bl_usbd_init(CortexM4Core& core, void* ctx);
    bool is_in_bootloader_pc() const noexcept;
    void run_bootloader_loop(double wait_ms, bool stop_on_hid_reply);

    static void on_sam_parsed(const uint8_t* msg, size_t len, void* ctx);
    static void on_usb_parsed(const uint8_t* msg, size_t len, void* ctx);
};

}  // namespace mpk
