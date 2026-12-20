#include "mpk/mpk_board.hpp"

#include <algorithm>
#include <cmath>
#include <cstdio>
#include <cstring>
#include <stdexcept>

namespace mpk {

namespace {

inline constexpr uint32_t kDefaultMainLoopHead = 0x0801'9CB6U;
inline constexpr uint32_t kSysTickExc = 15U;
inline constexpr uint32_t kTmr3Exc = 45U;
inline constexpr std::array<uint32_t, 4> kDefaultBootWaitAddrs = {
    0x0801'9AE6U,
    0x0801'9B10U,
    0x0801'9B9CU,
    0x0801'9BE2U,
};

inline constexpr uint32_t kBlMainLoopHead = 0x0800'413AU;
inline constexpr std::array<uint32_t, 5> kBlWaitAddrs = {
    0x0800'4080U,
    0x0800'2CF8U,
    0x0800'2D24U,
    0x0800'2A90U,
    0x0800'2B1AU,
};

inline constexpr uint32_t kDefaultUsbdInitAddr = 0x0801'9798U;
inline constexpr uint32_t kDefaultUsbdSendEpAddr = 0x0801'44CCU;
inline constexpr uint32_t kDefaultUsbdEptRecvAddr = 0x0801'466CU;
inline constexpr uint32_t kBlUsbdInitAddr = 0x0800'2400U;
inline constexpr uint32_t kBlUsbdSendEpAddr = 0x0800'342CU;

inline constexpr uint32_t kUsbConnStateAddr = 0x2000'0546U;
inline constexpr uint32_t kUsbMidiTxReadyAddr = 0x2000'0430U;
inline constexpr uint32_t kUsbMidiRxBufAddr = 0x2000'3D78U;
inline constexpr uint32_t kUsbMidiRxLenAddr = 0x2000'4018U;
inline constexpr uint32_t kUsbMidiRxFlagAddr = 0x2000'4019U;
inline constexpr uint32_t kUsbHidRxBufAddr = 0x2000'3D98U;
inline constexpr uint32_t kUsbHidRxFlagAddr = 0x2000'401AU;
inline constexpr uint32_t kAppDevDescAddr = 0x2000'03D4U;

inline constexpr uint32_t kBlUsbConnStateAddr = 0x2000'02AEU;
inline constexpr uint32_t kBlHidRxRingAddr = 0x2000'1630U;
inline constexpr uint32_t kBlHidRxRdAddr = 0x2000'173CU;
inline constexpr uint32_t kBlHidRxWrAddr = 0x2000'173EU;
inline constexpr uint32_t kBlDevDescAddr = 0x2000'0148U;

inline constexpr uint32_t kFlashKey1 = 0x4567'0123U;
inline constexpr uint32_t kFlashKey2 = 0xCDEF'89ABU;

inline constexpr uint16_t kPotAdcMin = 0x0000U;
inline constexpr uint16_t kPotAdcMax = 0x0E65U;
inline constexpr uint16_t kJoyAdcCenter = 0x0800U;

inline constexpr std::array<uint8_t, 8> kPadAdcLut = {1U, 3U, 2U, 0U, 7U, 4U, 5U, 6U};
inline constexpr std::array<uint8_t, 4> kKnobAdcLut = {15U, 10U, 9U, 8U};
inline constexpr uint8_t kVolumeAdcCh = 11U;
inline constexpr uint8_t kJoyAdcCh12 = 12U;
inline constexpr uint8_t kJoyAdcCh14 = 14U;
inline constexpr uint8_t kBatteryAdcCh = 16U;

uint32_t read_u32_le_raw(const uint8_t* p) noexcept {
    return static_cast<uint32_t>(p[0]) |
           (static_cast<uint32_t>(p[1]) << 8U) |
           (static_cast<uint32_t>(p[2]) << 16U) |
           (static_cast<uint32_t>(p[3]) << 24U);
}

int gpio_port_index_for_block(uint32_t base_blk) noexcept {
    switch (base_blk) {
        case 0x10800U: return 0;  // GPIOA
        case 0x10C00U: return 1;  // GPIOB
        case 0x11000U: return 2;  // GPIOC
        case 0x11400U: return 3;  // GPIOD
        default: return -1;
    }
}

uint32_t u32_read_slice(const std::vector<uint32_t>& regs, uint32_t word_off, uint32_t byte_off, uint8_t size) noexcept {
    const uint32_t idx = word_off >> 2U;
    const uint32_t val = (idx < regs.size()) ? regs[idx] : 0U;
    const uint32_t shift = (byte_off & 3U) * 8U;
    const uint32_t mask = (size >= 4U) ? 0xFFFF'FFFFU : ((1U << (size * 8U)) - 1U);
    return (val >> shift) & mask;
}

uint32_t u32_write_slice(
    std::vector<uint32_t>& regs,
    uint32_t word_off,
    uint32_t byte_off,
    uint8_t size,
    uint32_t value) noexcept {
    const uint32_t idx = word_off >> 2U;
    if (idx >= regs.size()) {
        return 0U;
    }
    const uint32_t shift = (byte_off & 3U) * 8U;
    const uint32_t raw_mask = (size >= 4U) ? 0xFFFF'FFFFU : ((1U << (size * 8U)) - 1U);
    const uint32_t mask = raw_mask << shift;
    const uint32_t old = regs[idx];
    const uint32_t next = (old & ~mask) | ((value << shift) & mask);
    regs[idx] = next;
    return next;
}

bool is_dma_readable_range(uint32_t addr, uint32_t len) noexcept {
    if (len == 0U) return false;
    const bool in_sram = (addr >= SRAM_BASE) && (addr <= SRAM_BASE + MPK_SRAM_SIZE) &&
                         (len <= (SRAM_BASE + MPK_SRAM_SIZE - addr));
    const bool in_flash = (addr >= MPK_FLASH_BASE) && (addr <= MPK_FLASH_BASE + MPK_FLASH_SIZE) &&
                          (len <= (MPK_FLASH_BASE + MPK_FLASH_SIZE - addr));
    return in_sram || in_flash;
}

}  // namespace

KeyContact key_contacts(uint8_t key_idx) {
    if (key_idx >= 25U) {
        throw std::out_of_range("key_idx must be 0..24");
    }
    const uint8_t raw = static_cast<uint8_t>(27U - key_idx);
    const uint8_t row = raw & 7U;
    const uint8_t break_col = static_cast<uint8_t>((raw >> 3U) * 2U);
    return KeyContact{break_col, static_cast<uint8_t>(break_col + 1U), row};
}

uint32_t keybed_velocity_to_dt_ticks(uint8_t key_idx, uint8_t velocity, uint32_t black_scale) noexcept {
    if (key_idx >= 25U) {
        return 1000U;
    }
    const int vel = std::clamp<int>(velocity, 1, 127);
    std::array<int, 4> p = {4800, 1000, 400, 140};
    if (((MPK_BLACK_KEY_MASK >> key_idx) & 1U) != 0U) {
        for (int& x : p) {
            x = (x * static_cast<int>(black_scale)) / 10;
        }
    }
    static constexpr std::array<int, 4> kVel = {120, 64, 32, 0};
    const int v_target = std::clamp(128 - vel, 1, 120);
    if (v_target == 1) {
        return static_cast<uint32_t>(std::max(10, p[3] / 2));
    }
    if (v_target >= kVel[0]) {
        return static_cast<uint32_t>(p[0] + 100);
    }
    for (size_t seg = 0; seg < 3U; ++seg) {
        const int hi_v = kVel[seg];
        const int lo_v = kVel[seg + 1U];
        if (v_target >= lo_v && v_target <= hi_v) {
            const int hi_dt = p[seg];
            const int lo_dt = p[seg + 1U];
            const int dt = lo_dt + ((v_target - lo_v) * (hi_dt - lo_dt)) / (hi_v - lo_v);
            return static_cast<uint32_t>(std::max(10, dt));
        }
    }
    return static_cast<uint32_t>(std::max(10, p[3] / 2));
}

std::pair<uint8_t, uint8_t> button_matrix_pos(MpkButton btn) noexcept {
    switch (btn) {
        case MpkButton::KNOB_BANK:       return {8U, 0U};
        case MpkButton::PAD_BANK:        return {8U, 1U};
        case MpkButton::INTERNAL_SOUNDS: return {8U, 2U};
        case MpkButton::FAVORITES:       return {8U, 3U};
        case MpkButton::DRUMS:           return {8U, 4U};
        case MpkButton::KEYS:            return {8U, 5U};
        case MpkButton::FULL_LEVEL:      return {9U, 0U};
        case MpkButton::NOTE_REPEAT:     return {9U, 1U};
        case MpkButton::OCT_MINUS:       return {9U, 2U};
        case MpkButton::OCT_PLUS:        return {9U, 3U};
        case MpkButton::ARP:             return {9U, 4U};
        case MpkButton::TAP_TEMPO:       return {9U, 5U};
        default:                         return {8U, 0U};
    }
}

uint8_t pad_led_index(uint8_t pad_idx) noexcept {
    static constexpr std::array<uint8_t, 8> kPadLedLut = {17U, 18U, 19U, 16U, 20U, 21U, 22U, 23U};
    return kPadLedLut[pad_idx & 7U];
}

uint32_t MpkPlayBoard::PeriphsMmio::read(uint32_t offset, uint8_t size) {
    return owner_.periph_read_impl(offset, size);
}

void MpkPlayBoard::PeriphsMmio::write(uint32_t offset, uint8_t size, uint32_t value) {
    owner_.periph_write_impl(offset, size, value);
}

MpkPlayBoard::MpkPlayBoard(
    const MpkFirmwareImage& fw,
    bool usb_connected,
    const std::vector<uint8_t>* nvram)
    : core_(MPK_FLASH_SIZE, MPK_SRAM_SIZE, MPK_CPU_HZ),
      usb_connected_(usb_connected),
      periph_mmio_(*this),
      periph_regs_(0x30000U / 4U, 0U) {
    periph_regs_[0x22010U >> 2U] = 0x80U;  // FLASH_CTRL.OPLK reset default
    core_.load_firmware(MPK_FLASH_BASE, fw.flash_bytes);
    if (nvram != nullptr) {
        if (nvram->size() != MPK_NVM_SIZE) {
            throw std::invalid_argument("Expected 13 KiB (0x3400) NVRAM snapshot");
        }
        core_.write_flash_nvram(MPK_NVM_START, nvram->data(), nvram->size());
    } else {
        // Erase 0x0801CC00..0x0801F7FF to 0xFF so blank NVM initializes "FAV: MPC" cleanly
        core_.fill_flash_range(MPK_NVM_START, MPK_NVM_ERASED_END - MPK_NVM_START, 0xFFU);
    }

    // Configure AT32F415 SYSMEM 0x1FFFF000..0x1FFFFFFF (zero-filled: 128 KiB flash, UID, USD bit 15 == 0)
    static constexpr std::array<uint8_t, 0x1000U> kZeroSysPage{};
    core_.set_sysinfo_bytes(0xF000U, kZeroSysPage.data(), kZeroSysPage.size());
    const uint8_t fsz[4] = {128U, 0U, 0U, 0U};
    core_.set_sysinfo_bytes(0xF7E0U, fsz, sizeof(fsz));
    static constexpr uint8_t kUid[12] = {'A', 'D', '2', '1', 'E', 'M', 'U', '0', '0', '0', '2', '3'};
    core_.set_sysinfo_bytes(0xF7E8U, kUid, sizeof(kUid));

    core_.register_mmio(PERIPH_BASE, PERIPH_BASE + 0x30000U, &periph_mmio_, PERIPH_BASE);
    core_.register_mmio(0x5000'0000U, 0x5004'0000U, &otg_mmio_, 0x5000'0000U);

    core_.set_flash_write_callback([this](uint32_t addr, uint8_t size, uint32_t value) {
        const uint32_t flash_ctrl = periph_regs_[0x22010U >> 2U];
        if (flash_unlocked_ && (flash_ctrl & 0x01U) != 0U &&
            addr >= MPK_FLASH_BASE && addr + size <= MPK_FLASH_BASE + MPK_FLASH_SIZE) {
            min_flash_written_addr_ = std::min(min_flash_written_addr_, addr);
            if (addr < MPK_BL_PROTECTED_END) {
                bootloader_region_touched_ = true;
            }
            if (!is_in_bootloader_pc() && addr < MPK_NVM_START) {
                app_code_region_touched_ = true;
            }
            core_.program_flash_and(addr, size, value);
        }
    });

    core_.set_sysreset_callback([this]() { ++sysreset_count_; });

    adc_channels_.fill(0U);
    adc_channels_[kJoyAdcCh12] = kJoyAdcCenter;
    adc_channels_[kJoyAdcCh14] = kJoyAdcCenter;
    adc_channels_[kBatteryAdcCh] = 0x0FFFU;
    led_pwm_ring_.fill(0x00FF'FFFFU);

    resolve_app_hooks_from_flash(core_.flash_data());
    install_hle_shortcuts();
}

void MpkPlayBoard::resolve_app_hooks_from_flash(const std::vector<uint8_t>& flash) {
    app_main_loop_head_ = kDefaultMainLoopHead;
    app_boot_wait_addrs_ = kDefaultBootWaitAddrs;
    app_usbd_init_addr_ = kDefaultUsbdInitAddr;
    app_usbd_send_ep_addr_ = kDefaultUsbdSendEpAddr;
    app_usbd_ept_recv_addr_ = kDefaultUsbdEptRecvAddr;
    fw_hook_flags_ = 0U;

    if (flash.size() < MPK_FLASH_SIZE) {
        return;
    }

    auto valid_app_pc = [](uint32_t addr) noexcept -> bool {
        const uint32_t a = addr & ~1U;
        return a >= MPK_AT32_APP_BASE && a < 0x0801'CBFEU;
    };

    constexpr uint32_t kHookMagic0 = 0x3132'4441U;  // "AD21"
    constexpr uint32_t kHookMagic1 = 0x4B4F'4F48U;  // "HOOK"
    constexpr uint32_t kHookStartOff = MPK_AT32_APP_BASE - MPK_FLASH_BASE;
    constexpr uint32_t kHookEndOff = 0x1CBFEU - 48U;

    for (uint32_t off = kHookStartOff; off <= kHookEndOff; off += 4U) {
        const uint8_t* p = flash.data() + off;
        if (read_u32_le_raw(p + 0U) != kHookMagic0 ||
            read_u32_le_raw(p + 4U) != kHookMagic1 ||
            read_u32_le_raw(p + 8U) != 1U) {
            continue;
        }
        const uint32_t flags = read_u32_le_raw(p + 12U);
        const uint32_t main_loop = read_u32_le_raw(p + 16U);
        const uint32_t usbd_init = read_u32_le_raw(p + 20U);
        const uint32_t usbd_send = read_u32_le_raw(p + 24U);
        const uint32_t usbd_recv = read_u32_le_raw(p + 28U);
        const uint32_t bw0 = read_u32_le_raw(p + 32U);
        const uint32_t bw1 = read_u32_le_raw(p + 36U);
        const uint32_t bw2 = read_u32_le_raw(p + 40U);
        const uint32_t bw3 = read_u32_le_raw(p + 44U);
        if (valid_app_pc(main_loop) && valid_app_pc(usbd_init) &&
            valid_app_pc(usbd_send) && valid_app_pc(usbd_recv) &&
            valid_app_pc(bw0) && valid_app_pc(bw1) && valid_app_pc(bw2) && valid_app_pc(bw3)) {
            fw_hook_flags_ = flags;
            app_main_loop_head_ = main_loop & ~1U;
            app_usbd_init_addr_ = usbd_init & ~1U;
            app_usbd_send_ep_addr_ = usbd_send & ~1U;
            app_usbd_ept_recv_addr_ = usbd_recv & ~1U;
            app_boot_wait_addrs_ = {bw0 & ~1U, bw1 & ~1U, bw2 & ~1U, bw3 & ~1U};
            return;
        }
    }
}

void MpkPlayBoard::install_hle_shortcuts() {
    core_.clear_hle_shortcuts();
    core_.add_hle_shortcut(app_usbd_init_addr_, &MpkPlayBoard::hle_usbd_init, this);
    core_.add_hle_shortcut(app_usbd_send_ep_addr_, &MpkPlayBoard::hle_usbd_send_ep, this);
    core_.add_hle_shortcut(app_usbd_ept_recv_addr_, &MpkPlayBoard::hle_usbd_ept_recv, this);
    core_.add_hle_shortcut(kBlUsbdInitAddr, &MpkPlayBoard::hle_bl_usbd_init, this);
    core_.add_hle_shortcut(kBlUsbdSendEpAddr, &MpkPlayBoard::hle_usbd_send_ep, this);
}

uint32_t MpkPlayBoard::hle_bl_usbd_init(CortexM4Core& core, void* ctx) {
    auto* self = static_cast<MpkPlayBoard*>(ctx);
    const uint8_t conn = self->usb_connected_ ? 3U : 1U;
    const uint8_t zero2[2] = {0U, 0U};
    core.mem_write_bytes(kBlUsbConnStateAddr, &conn, 1U);
    core.mem_write_bytes(kBlHidRxRdAddr, zero2, sizeof(zero2));
    core.mem_write_bytes(kBlHidRxWrAddr, zero2, sizeof(zero2));
    core.return_from_lr();
    return 8U;
}

uint32_t MpkPlayBoard::hle_usbd_init(CortexM4Core& core, void* ctx) {
    auto* self = static_cast<MpkPlayBoard*>(ctx);
    const uint8_t conn = self->usb_connected_ ? 3U : 1U;
    const uint8_t one = 1U;
    const uint8_t zeros[3] = {0U, 0U, 0U};
    core.mem_write_bytes(kUsbConnStateAddr, &conn, 1U);
    core.mem_write_bytes(kUsbMidiTxReadyAddr, &one, 1U);
    core.mem_write_bytes(kUsbMidiRxLenAddr, zeros, sizeof(zeros));
    core.return_from_lr();
    return 8U;
}

uint32_t MpkPlayBoard::hle_usbd_send_ep(CortexM4Core& core, void* ctx) {
    auto* self = static_cast<MpkPlayBoard*>(ctx);
    const uint32_t ep = core.reg(0U) & 0xFFU;
    const uint32_t buf = core.reg(1U);
    const uint32_t len = core.reg(2U) & 0xFFFFU;
    if (len > 0U && len <= self->dma_scratch_.size() && is_dma_readable_range(buf, len)) {
        core.mem_read_into(buf, self->dma_scratch_.data(), len);
        if (ep == 0x83U) {
            self->usb_decoder_.feed_packets(self->dma_scratch_.data(), len, &MpkPlayBoard::on_usb_parsed, self);
            const uint8_t one = 1U;
            core.mem_write_bytes(kUsbMidiTxReadyAddr, &one, 1U);
        } else if (ep == 0x81U) {
            std::array<uint8_t, 32> rep{};
            const size_t n = std::min<size_t>(len, rep.size());
            std::memcpy(rep.data(), self->dma_scratch_.data(), n);
            if (self->usb_hid_cb_ != nullptr) {
                self->usb_hid_cb_(rep.data(), self->usb_hid_ctx_);
            }
            if (self->capture_streams_) {
                self->captured_hid_reports_.push_back(rep);
            }
        }
    }
    core.set_reg(0U, 0U);
    core.return_from_lr();
    return 16U;
}

uint32_t MpkPlayBoard::hle_usbd_ept_recv(CortexM4Core& core, void*) {
    core.set_reg(0U, 0U);
    core.return_from_lr();
    return 8U;
}

void MpkPlayBoard::on_sam_parsed(const uint8_t* msg, size_t len, void* ctx) {
    auto* self = static_cast<MpkPlayBoard*>(ctx);
    if (self->sam_cb_ != nullptr) {
        self->sam_cb_(msg, len, self->sam_ctx_);
    }
    if (self->capture_streams_) {
        self->captured_sam_midi_.emplace_back(msg, msg + len);
    }
}

void MpkPlayBoard::on_usb_parsed(const uint8_t* msg, size_t len, void* ctx) {
    auto* self = static_cast<MpkPlayBoard*>(ctx);
    if (self->usb_midi_cb_ != nullptr) {
        self->usb_midi_cb_(msg, len, self->usb_midi_ctx_);
    }
    if (self->capture_streams_) {
        self->captured_usb_midi_.emplace_back(msg, msg + len);
    }
}

void MpkPlayBoard::latch_led_frame() noexcept {
    uint32_t word = 0x00FF'FFFFU;
    if ((gpio_odt_[1] & (1U << 11U)) != 0U) {  // PB11 SRCLR_N HIGH -> active
        word = static_cast<uint32_t>(spi1_shift_[0]) |
               (static_cast<uint32_t>(spi1_shift_[1]) << 8U) |
               (static_cast<uint32_t>(spi1_shift_[2]) << 16U);
    }
    const uint32_t evicted = led_pwm_ring_[led_ring_idx_];
    led_pwm_ring_[led_ring_idx_] = word;
    led_ring_idx_ = (led_ring_idx_ + 1U) & 31U;

    const uint32_t changed = evicted ^ word;
    if (changed != 0U) {
        for (size_t bit = 0U; bit < 24U; ++bit) {
            const uint32_t mask = 1U << bit;
            if ((changed & mask) != 0U) {
                led_on_counts_[bit] += ((word & mask) != 0U) ? -1 : 1;
            }
        }
    }
}

uint16_t MpkPlayBoard::gpio_idr(size_t port_idx) const noexcept {
    if (port_idx == 0U) {  // GPIOA: PA3/PA4 encoder, PA6 sustain (active LOW)
        uint16_t idr = 0xFFFFU;
        idr = static_cast<uint16_t>((idr & ~0x0018U) | ((encoder_pins_ & 0x3U) << 3U));
        if (sustain_down_) {
            idr = static_cast<uint16_t>(idr & ~(1U << 6U));
        }
        return idr;
    }
    if (port_idx == 2U) {  // GPIOC: cols 0..7 + rows on PC8..15 active LOW
        const uint16_t pc_odt = gpio_odt_[2];
        const uint16_t pb_odt = gpio_odt_[1];
        uint8_t pressed_rows = 0U;
        for (size_t col = 0U; col < 8U; ++col) {
            if ((pc_odt & (1U << col)) == 0U) {
                pressed_rows |= col_pressed_rows_[col];
            }
        }
        if ((pb_odt & (1U << 8U)) == 0U) {
            pressed_rows |= col_pressed_rows_[8];
        }
        if ((pb_odt & (1U << 9U)) == 0U) {
            pressed_rows |= col_pressed_rows_[9];
        }
        const uint16_t high = static_cast<uint16_t>(static_cast<uint8_t>(~pressed_rows)) << 8U;
        return static_cast<uint16_t>((pc_odt & 0x00FFU) | high);
    }
    return gpio_odt_[port_idx];
}

void MpkPlayBoard::trigger_adc_dma() {
    const uint32_t cctrl = periph_regs_[0x20008U >> 2U];
    if ((cctrl & 1U) == 0U) {
        return;
    }
    const uint32_t maddr = periph_regs_[0x20014U >> 2U];
    if (maddr < SRAM_BASE || maddr + 8U > SRAM_BASE + MPK_SRAM_SIZE) {
        return;
    }
    const uint8_t sel = mux_sel();
    uint8_t buf[8];
    const uint16_t vals[4] = {
        static_cast<uint16_t>(adc_channels_[sel & 3U] & 0x0FFFU),
        static_cast<uint16_t>(adc_channels_[4U + (sel & 3U)] & 0x0FFFU),
        static_cast<uint16_t>(adc_channels_[8U + sel] & 0x0FFFU),
        static_cast<uint16_t>(adc_channels_[16U] & 0x0FFFU),
    };
    for (size_t i = 0; i < 4U; ++i) {
        buf[i * 2U + 0U] = static_cast<uint8_t>(vals[i] & 0xFFU);
        buf[i * 2U + 1U] = static_cast<uint8_t>(vals[i] >> 8U);
    }
    core_.mem_write_bytes(maddr, buf, sizeof(buf));
    periph_regs_[0x20000U >> 2U] |= 0x0002U;  // DMA1_STS |= TC1
}

void MpkPlayBoard::complete_pending_uart_dma() noexcept {
    if (dma_ch4_pending_tc_) {
        dma_ch4_pending_tc_ = false;
        dma_ch4_poll_count_ = 0U;
        periph_regs_[0x20000U >> 2U] |= 0x2000U;
    }
}

void MpkPlayBoard::step_systick_hle_v023() {
    // [PATCH/HLE: AT32F415RBT7 v00.23] Exact C++ fast-path for SysTick_Handler (0x080169C0),
    // MatrixScan (0x0800A3AC), and LedPwm (0x0800DE5E).
    uint8_t tick_buf[8];
    core_.mem_read_into(MPK_TICK_20US_ADDR, tick_buf, sizeof(tick_buf));
    uint64_t tick = 0ULL;
    for (size_t i = 0; i < 8U; ++i) {
        tick |= static_cast<uint64_t>(tick_buf[i]) << (i * 8U);
    }
    ++tick;
    for (size_t i = 0; i < 8U; ++i) {
        tick_buf[i] = static_cast<uint8_t>((tick >> (i * 8U)) & 0xFFU);
    }
    core_.mem_write_bytes(MPK_TICK_20US_ADDR, tick_buf, sizeof(tick_buf));
    core_.stats_mut().systick_count += 1ULL;

    if (read_sram_u8(0x2000'3FECU) != 1U) {
        return;
    }

    // MatrixScan (0x0800A3AC)
    const uint8_t cur_rows = static_cast<uint8_t>(gpio_idr(2U) >> 8U);
    uint8_t col = read_sram_u8(0x2000'3FCDU);
    if (col < 10U) {
        const uint8_t prev = read_sram_u8(0x2000'3E1CU + col);
        const uint8_t diff = static_cast<uint8_t>(prev ^ cur_rows);
        if (diff != 0U) {
            uint8_t wr = read_sram_u8(0x2000'3FCEU);
            const uint32_t entry = 0x2000'29C0U + (static_cast<uint32_t>(wr & 0x1FU) << 4U);
            uint8_t rec[16]{};
            core_.mem_read_into(entry, rec, sizeof(rec));
            rec[0] = col;
            rec[1] = cur_rows;
            rec[2] = diff;
            std::memcpy(rec + 8U, tick_buf, sizeof(tick_buf));
            core_.mem_write_bytes(entry, rec, sizeof(rec));
            wr = static_cast<uint8_t>(wr + 1U);
            if (wr >= 0x20U) wr = 0U;
            core_.mem_write_bytes(0x2000'3FCEU, &wr, 1U);
        }
        core_.mem_write_bytes(0x2000'3E1CU + col, &cur_rows, 1U);
    }

    gpio_odt_[2] = 0x00FFU;
    gpio_odt_[1] |= 0x0300U;
    col = static_cast<uint8_t>(col + 1U);
    if (col >= 10U) col = 0U;
    core_.mem_write_bytes(0x2000'3FCDU, &col, 1U);
    if (col < 8U) {
        gpio_odt_[2] = static_cast<uint16_t>(~(1U << col));
    } else if (col == 8U) {
        gpio_odt_[1] &= static_cast<uint16_t>(~0x0100U);
    } else if (col == 9U) {
        gpio_odt_[1] &= static_cast<uint16_t>(~0x0200U);
    }

    // LED divider (0x20004009): runs LedPwm every 5 SysTicks (10 kHz)
    uint8_t led_div = static_cast<uint8_t>(read_sram_u8(0x2000'4009U) + 1U);
    if (led_div < 5U) {
        core_.mem_write_bytes(0x2000'4009U, &led_div, 1U);
        return;
    }
    led_div = 0U;
    core_.mem_write_bytes(0x2000'4009U, &led_div, 1U);

    // LedPwm (0x0800DE5E)
    const uint8_t state = read_sram_u8(0x2000'3FE9U);
    if (state == 1U) {
        gpio_odt_[1] &= static_cast<uint16_t>(~0x0010U);
        const uint8_t frame = read_sram_u8(0x2000'3FEAU);
        const uint32_t src = 0x2000'3BC8U + static_cast<uint32_t>(frame & 0x1FU) * 3U;
        periph_regs_[0x2003CU >> 2U] = src;
        periph_regs_[0x20034U >> 2U] = 3U;
        periph_regs_[0x20030U >> 2U] |= 1U;
        core_.mem_read_into(src, spi1_shift_.data(), 3U);
        periph_regs_[0x20000U >> 2U] |= 0x0200U;
        const uint8_t next_frame = static_cast<uint8_t>((frame + 1U) & 0x1FU);
        const uint8_t next_state = 2U;
        core_.mem_write_bytes(0x2000'3FEAU, &next_frame, 1U);
        core_.mem_write_bytes(0x2000'3FE9U, &next_state, 1U);
    } else if (state == 2U) {
        if ((periph_regs_[0x20000U >> 2U] & 0x0200U) != 0U) {
            periph_regs_[0x20000U >> 2U] &= ~0x0200U;
            periph_regs_[0x20030U >> 2U] &= ~1U;
            const bool rising = (gpio_odt_[1] & 0x0010U) == 0U;
            gpio_odt_[1] |= 0x0010U;
            if (rising) {
                latch_led_frame();
            }
            const uint8_t next_state = 1U;
            core_.mem_write_bytes(0x2000'3FE9U, &next_state, 1U);
        }
    }
}

uint32_t MpkPlayBoard::periph_read_impl(uint32_t offset, uint8_t size) {
    const uint32_t word_off = offset & ~3U;
    const uint32_t base_blk = word_off & ~0x3FFU;

    const int port_idx = gpio_port_index_for_block(base_blk);
    if (port_idx >= 0) {
        const uint32_t reg_off = word_off - base_blk;
        if (reg_off == 0x08U || reg_off == 0x0CU) {
            const uint32_t val = (reg_off == 0x08U)
                ? static_cast<uint32_t>(gpio_idr(static_cast<size_t>(port_idx)))
                : static_cast<uint32_t>(gpio_odt_[static_cast<size_t>(port_idx)]);
            const uint32_t mask = (size >= 4U) ? 0xFFFF'FFFFU : ((1U << (size * 8U)) - 1U);
            return (val >> ((offset & 3U) * 8U)) & mask;
        }
        return u32_read_slice(periph_regs_, word_off, offset & 3U, size);
    }

    if (word_off == 0x21000U) {  // CRM_CTRL
        const uint32_t idx = word_off >> 2U;
        uint32_t v = (periph_regs_[idx] == 0U) ? 0x0000'0001U : periph_regs_[idx];
        if ((v & 0x0000'0001U) != 0U) v |= 0x0000'0002U;
        if ((v & 0x0001'0000U) != 0U) v |= 0x0002'0000U;
        if ((v & 0x0100'0000U) != 0U) v |= 0x0200'0000U;
        const uint32_t mask = (size >= 4U) ? 0xFFFF'FFFFU : ((1U << (size * 8U)) - 1U);
        return (v >> ((offset & 3U) * 8U)) & mask;
    }
    if (word_off == 0x21004U) {  // CRM_CFG
        uint32_t v = periph_regs_[word_off >> 2U];
        v = (v & ~0x0CU) | ((v & 0x03U) << 2U);
        const uint32_t mask = (size >= 4U) ? 0xFFFF'FFFFU : ((1U << (size * 8U)) - 1U);
        return (v >> ((offset & 3U) * 8U)) & mask;
    }

    if (word_off == 0x2200CU) {  // FLASH_STS -> 0 (OPERATE_DONE == 4 via 0x08017492)
        return 0U;
    }
    if (word_off == 0x13008U || word_off == 0x03808U) {  // SPI1 / SPI2 STS -> TDBE=1
        return 0x0002U;
    }
    if (word_off == 0x20000U && dma_ch4_pending_tc_) {  // DMA1_STS
        ++dma_ch4_poll_count_;
        if (dma_ch4_poll_count_ >= 4U) {
            complete_pending_uart_dma();
        }
    }
    if (word_off == 0x13800U) {  // USART1_STS
        const uint32_t sts = 0x00C0U | ((usart1_rx_count_ > 0U) ? 0x0020U : 0U);
        const uint32_t mask = (size >= 4U) ? 0xFFFF'FFFFU : ((1U << (size * 8U)) - 1U);
        return (sts >> ((offset & 3U) * 8U)) & mask;
    }
    if (word_off == 0x13804U) {  // USART1_DT
        if (usart1_rx_count_ == 0U) {
            return 0U;
        }
        const uint8_t b = usart1_rx_ring_[usart1_rx_head_];
        usart1_rx_head_ = (usart1_rx_head_ + 1U) % usart1_rx_ring_.size();
        --usart1_rx_count_;
        return b;
    }

    return u32_read_slice(periph_regs_, word_off, offset & 3U, size);
}

void MpkPlayBoard::periph_write_impl(uint32_t offset, uint8_t size, uint32_t value) {
    const uint32_t word_off = offset & ~3U;
    const uint32_t base_blk = word_off & ~0x3FFU;

    const int port_idx = gpio_port_index_for_block(base_blk);
    if (port_idx >= 0) {
        const uint32_t reg_off = word_off - base_blk;
        if (reg_off == 0x0CU || reg_off == 0x10U || reg_off == 0x14U) {
            const uint16_t old_odt = gpio_odt_[static_cast<size_t>(port_idx)];
            uint16_t new_odt = old_odt;
            if (reg_off == 0x0CU) {
                const uint32_t shift = (offset & 3U) * 8U;
                const uint32_t raw_mask = (size >= 4U) ? 0xFFFF'FFFFU : ((1U << (size * 8U)) - 1U);
                const uint32_t mask = raw_mask << shift;
                new_odt = static_cast<uint16_t>(((old_odt & ~mask) | ((value << shift) & mask)) & 0xFFFFU);
            } else if (reg_off == 0x10U) {
                const uint32_t mask = (size >= 4U) ? 0xFFFF'FFFFU : ((1U << (size * 8U)) - 1U);
                const uint32_t w = value & mask;
                if ((offset & 3U) == 2U) {
                    new_odt = static_cast<uint16_t>(old_odt & ~(w & 0xFFFFU));
                } else {
                    new_odt = static_cast<uint16_t>((old_odt | (w & 0xFFFFU)) & ~((w >> 16U) & 0xFFFFU));
                }
            } else {
                new_odt = static_cast<uint16_t>(old_odt & ~(value & 0xFFFFU));
            }
            gpio_odt_[static_cast<size_t>(port_idx)] = new_odt;
            if (port_idx == 1) {  // GPIOB
                if (((old_odt & ~new_odt) & (1U << 10U)) != 0U) {
                    oled_.reset();
                }
                if ((((~old_odt & new_odt) & (1U << 4U)) != 0U) ||
                    (((old_odt & ~new_odt) & (1U << 11U)) != 0U)) {
                    latch_led_frame();
                }
            }
            return;
        }
        u32_write_slice(periph_regs_, word_off, offset & 3U, size, value);
        return;
    }

    if (word_off == 0x0410U) {  // TMR3_ISTS rc_w0
        const uint32_t cur = periph_regs_[0x0410U >> 2U];
        const uint32_t w = (size == 4U) ? value : (value | 0xFFFF'0000U);
        periph_regs_[0x0410U >> 2U] = cur & w;
        return;
    }

    if (word_off == 0x0380CU) {  // SPI2_DT direct OLED write
        if ((gpio_odt_[1] & (1U << 12U)) == 0U) {
            const uint8_t b = static_cast<uint8_t>(value & 0xFFU);
            oled_.write_bytes(&b, 1U, (gpio_odt_[1] & (1U << 14U)) != 0U);
        }
        return;
    }

    if (word_off == 0x1300CU) {  // SPI1_DT direct LED shift write
        spi1_shift_[0] = spi1_shift_[1];
        spi1_shift_[1] = spi1_shift_[2];
        spi1_shift_[2] = static_cast<uint8_t>(value & 0xFFU);
        return;
    }

    if (word_off == 0x13804U) {  // USART1_DT direct serial TX
        if (sam2635_reset_n()) {
            sam_parser_.feed_byte(static_cast<uint8_t>(value & 0xFFU), &MpkPlayBoard::on_sam_parsed, this);
        }
        return;
    }

    if (word_off == 0x12408U) {  // ADC1_CTRL2
        const uint32_t next = u32_write_slice(periph_regs_, word_off, offset & 3U, size, value);
        periph_regs_[word_off >> 2U] = next & ~((1U << 2U) | (1U << 3U) | (1U << 22U));
        if ((value & (1U << 22U)) != 0U) {
            trigger_adc_dma();
        }
        return;
    }

    if (word_off == 0x20004U) {  // DMA1_CLR
        periph_regs_[0x20000U >> 2U] &= ~value;
        return;
    }

    if (word_off == 0x20030U || word_off == 0x20044U || word_off == 0x20058U) {
        const uint32_t old = periph_regs_[word_off >> 2U];
        const uint32_t next = u32_write_slice(periph_regs_, word_off, offset & 3U, size, value);
        if ((old & 1U) == 0U && (next & 1U) != 0U) {
            const uint32_t cnt = periph_regs_[(word_off + 4U) >> 2U] & 0xFFFFU;
            const uint32_t maddr = periph_regs_[(word_off + 12U) >> 2U];
            if (cnt > 0U && cnt <= dma_scratch_.size() && is_dma_readable_range(maddr, cnt)) {
                core_.mem_read_into(maddr, dma_scratch_.data(), cnt);
                if (word_off == 0x20030U) {  // Ch3 -> SPI1 (74HC595)
                    for (uint32_t i = 0; i < cnt; ++i) {
                        spi1_shift_[0] = spi1_shift_[1];
                        spi1_shift_[1] = spi1_shift_[2];
                        spi1_shift_[2] = dma_scratch_[i];
                    }
                    periph_regs_[0x20000U >> 2U] |= 0x0200U;
                } else if (word_off == 0x20044U) {  // Ch4 -> USART1 (SAM2635)
                    if (sam2635_reset_n()) {
                        sam_parser_.feed_bytes(dma_scratch_.data(), cnt, &MpkPlayBoard::on_sam_parsed, this);
                    }
                    dma_ch4_pending_tc_ = true;
                    dma_ch4_poll_count_ = 0U;
                } else {  // Ch5 -> SPI2 (SSD1306)
                    if ((gpio_odt_[1] & (1U << 12U)) == 0U) {
                        oled_.write_bytes(dma_scratch_.data(), cnt, (gpio_odt_[1] & (1U << 14U)) != 0U);
                    }
                    periph_regs_[0x20000U >> 2U] |= 0x20000U;
                }
            }
        }
        return;
    }

    if (word_off == 0x22004U) {  // FLASH_UNLOCK
        if (flash_last_key_ == kFlashKey1 && value == kFlashKey2) {
            flash_unlocked_ = true;
            periph_regs_[0x22010U >> 2U] &= ~0x80U;  // Hardware clears FLASH_CTRL.LOCK
        }
        flash_last_key_ = value;
        return;
    }
    if (word_off == 0x22008U) {  // FLASH_USD_UNLOCK
        usd_region_touched_ = true;
        if (usd_last_key_ == kFlashKey1 && value == kFlashKey2) {
            periph_regs_[0x22010U >> 2U] |= 0x200U;  // FLASH_CTRL.USDULKS
        }
        usd_last_key_ = value;
        return;
    }
    if (word_off == 0x22010U) {  // FLASH_CTRL
        const uint32_t next = u32_write_slice(periph_regs_, word_off, offset & 3U, size, value);
        if ((next & 0x0001'0030U) != 0U) {  // USDPRGM (0x10) / USDERS (0x20) / FAP_HL_DIS (0x10000)
            usd_region_touched_ = true;
        }
        if ((next & 0x80U) != 0U) {
            flash_unlocked_ = false;
        }
        if ((next & 0x44U) == 0x44U) {  // FLASH_CTRL.BANKERS (0x04) | ERSTR (0x40) mass erase
            if (flash_unlocked_) {
                min_flash_erased_addr_ = std::min(min_flash_erased_addr_, MPK_FLASH_BASE);
                bootloader_region_touched_ = true;
                app_code_region_touched_ = true;
                core_.fill_flash_range(MPK_FLASH_BASE, MPK_FLASH_SIZE, 0xFFU);
                ++flash_erases_;
            }
            periph_regs_[word_off >> 2U] = next & ~0x40U;
            return;
        }
        if ((next & 0x42U) == 0x42U) {
            const uint32_t page_addr = periph_regs_[0x22014U >> 2U] & ~0x3FFU;
            if (flash_unlocked_ && page_addr >= MPK_FLASH_BASE && page_addr < MPK_FLASH_BASE + MPK_FLASH_SIZE) {
                min_flash_erased_addr_ = std::min(min_flash_erased_addr_, page_addr);
                if (page_addr < MPK_BL_PROTECTED_END) {
                    bootloader_region_touched_ = true;
                }
                if (!is_in_bootloader_pc() && page_addr < MPK_NVM_START) {
                    app_code_region_touched_ = true;
                }
                core_.fill_flash_range(page_addr, 0x400U, 0xFFU);
                ++flash_erases_;
            }
            periph_regs_[word_off >> 2U] = next & ~0x40U;
        }
        return;
    }
    if (word_off == 0x2207CU || (word_off >= 0x22160U && word_off <= 0x22170U)) {
        // SLIB & irreversible boot-extension (BTM) registers
        u32_write_slice(periph_regs_, word_off, offset & 3U, size, value);
        usd_region_touched_ = true;
        if (word_off == 0x2216CU) {  // FLASH->btm_mode_set
            bootloader_region_touched_ = true;
        }
        if (word_off == 0x22170U && periph_regs_[word_off >> 2U] == 0xA35F'6D24U) {
            periph_regs_[0x22080U >> 2U] |= 0x04U;  // FLASH->slib_misc_sts.slib_ulkf
        }
        return;
    }

    u32_write_slice(periph_regs_, word_off, offset & 3U, size, value);
}

bool MpkPlayBoard::is_in_bootloader_pc() const noexcept {
    return core_.vtor() == MPK_FLASH_BASE && (core_.pc() & ~1U) < MPK_AT32_APP_BASE;
}

bool MpkPlayBoard::systick_enabled() const noexcept {
    return (core_.systick_ctrl() & 0x03U) == 0x03U;
}

bool MpkPlayBoard::tmr3_enabled() const noexcept {
    return ((periph_regs_[0x0400U >> 2U] & 0x01U) != 0U) &&
           ((periph_regs_[0x040CU >> 2U] & 0x01U) != 0U);
}

bool MpkPlayBoard::pump_host_rx() {
    if (!usb_connected_) {
        return false;
    }
    if (is_in_bootloader_pc()) {
        if (usb_hid_rx_count_ == 0U) {
            return false;
        }
        const uint16_t rd = static_cast<uint16_t>(read_sram_u8(kBlHidRxRdAddr)) |
                            (static_cast<uint16_t>(read_sram_u8(kBlHidRxRdAddr + 1U)) << 8U);
        const uint16_t wr = static_cast<uint16_t>(read_sram_u8(kBlHidRxWrAddr)) |
                            (static_cast<uint16_t>(read_sram_u8(kBlHidRxWrAddr + 1U)) << 8U);
        const uint16_t next_wr = static_cast<uint16_t>((wr + 0x20U) & 0x7FU);
        if (next_wr == (rd & 0x7FU)) {
            return false;
        }
        const RxSlot& slot = usb_hid_rx_ring_[usb_hid_rx_head_];
        core_.mem_write_bytes(kBlHidRxRingAddr + (wr & 0x7FU), slot.data.data(), 32U);
        const uint8_t wr_bytes[2] = {
            static_cast<uint8_t>(next_wr & 0xFFU),
            static_cast<uint8_t>(next_wr >> 8U),
        };
        core_.mem_write_bytes(kBlHidRxWrAddr, wr_bytes, sizeof(wr_bytes));
        usb_hid_rx_head_ = (usb_hid_rx_head_ + 1U) % usb_hid_rx_ring_.size();
        --usb_hid_rx_count_;
        return true;
    }
    bool injected = false;
    if (usb_midi_rx_count_ > 0U && read_sram_u8(kUsbMidiRxFlagAddr) == 0U) {
        const RxSlot& slot = usb_midi_rx_ring_[usb_midi_rx_head_];
        core_.mem_write_bytes(kUsbMidiRxBufAddr, slot.data.data(), slot.len);
        const uint8_t l = slot.len;
        const uint8_t one = 1U;
        core_.mem_write_bytes(kUsbMidiRxLenAddr, &l, 1U);
        core_.mem_write_bytes(kUsbMidiRxFlagAddr, &one, 1U);
        usb_midi_rx_head_ = (usb_midi_rx_head_ + 1U) % usb_midi_rx_ring_.size();
        --usb_midi_rx_count_;
        injected = true;
    }
    if (usb_hid_rx_count_ > 0U && read_sram_u8(kUsbHidRxFlagAddr) == 0U) {
        const RxSlot& slot = usb_hid_rx_ring_[usb_hid_rx_head_];
        const uint8_t one = 1U;
        core_.mem_write_bytes(kUsbHidRxBufAddr, slot.data.data(), 32U);
        core_.mem_write_bytes(kUsbHidRxFlagAddr, &one, 1U);
        usb_hid_rx_head_ = (usb_hid_rx_head_ + 1U) % usb_hid_rx_ring_.size();
        --usb_hid_rx_count_;
        injected = true;
    }
    return injected;
}

bool MpkPlayBoard::queue_usb_midi_rx_packets(const uint8_t* packets, size_t len) noexcept {
    if (packets == nullptr || len == 0U || (len & 3U) != 0U) {
        return false;
    }
    const size_t chunks = (len + 31U) / 32U;
    if (usb_midi_rx_count_ + chunks > usb_midi_rx_ring_.size()) {
        return false;
    }
    for (size_t off = 0U; off < len; off += 32U) {
        const size_t n = std::min<size_t>(32U, len - off);
        const size_t tail = (usb_midi_rx_head_ + usb_midi_rx_count_) % usb_midi_rx_ring_.size();
        usb_midi_rx_ring_[tail].len = static_cast<uint8_t>(n);
        std::memcpy(usb_midi_rx_ring_[tail].data.data(), packets + off, n);
        ++usb_midi_rx_count_;
    }
    return true;
}

bool MpkPlayBoard::queue_usb_hid_rx(const uint8_t* report32, size_t len) noexcept {
    if (report32 == nullptr || len == 0U || usb_hid_rx_count_ >= usb_hid_rx_ring_.size()) {
        return false;
    }
    const size_t tail = (usb_hid_rx_head_ + usb_hid_rx_count_) % usb_hid_rx_ring_.size();
    usb_hid_rx_ring_[tail].data.fill(0U);
    const size_t n = std::min<size_t>(len, 32U);
    std::memcpy(usb_hid_rx_ring_[tail].data.data(), report32, n);
    usb_hid_rx_ring_[tail].len = 32U;
    ++usb_hid_rx_count_;
    return true;
}

void MpkPlayBoard::hard_reset(bool preserve_buttons) {
    std::fill(periph_regs_.begin(), periph_regs_.end(), 0U);
    periph_regs_[0x22010U >> 2U] = 0x80U;  // FLASH_CTRL.OPLK reset default
    gpio_odt_.fill(0U);
    if (!preserve_buttons) {
        col_pressed_rows_.fill(0U);
    }
    spi1_shift_.fill(0U);
    led_pwm_ring_.fill(0x00FF'FFFFU);
    led_ring_idx_ = 0U;
    led_on_counts_.fill(0);
    dma_ch4_pending_tc_ = false;
    dma_ch4_poll_count_ = 0U;
    flash_last_key_ = 0U;
    usd_last_key_ = 0U;
    flash_unlocked_ = false;
    usb_midi_rx_head_ = 0U;
    usb_midi_rx_count_ = 0U;
    usb_hid_rx_head_ = 0U;
    usb_hid_rx_count_ = 0U;
    usart1_rx_head_ = 0U;
    usart1_rx_count_ = 0U;
    tmr3_tick_count_ = 0U;
    main_loop_boost_ticks_ = 0U;
    last_key_ring_wr_ = 0U;
    oled_.hard_reset();
    booted_ = false;
    in_bootloader_ = false;
    core_.reset(MPK_FLASH_BASE);
    paint_app_stack_canary();
    resolve_app_hooks_from_flash(core_.flash_data());
    install_hle_shortcuts();
}

bool MpkPlayBoard::boot_from_bootloader(uint32_t max_ticks, double run_after_ms) {
    hard_reset(true);
    for (const uint32_t wait_pc : app_boot_wait_addrs_) {
        core_.add_code_hook(wait_pc, [this](uint32_t) { core_.break_run(); });
    }
    for (const uint32_t wait_pc : kBlWaitAddrs) {
        core_.add_code_hook(wait_pc, [this](uint32_t) { core_.break_run(); });
    }
    bool reached_bl = false;
    bool reached_app = false;
    bool hit_bl_hook = false;
    core_.add_code_hook(kBlMainLoopHead, [&hit_bl_hook, this](uint32_t) {
        hit_bl_hook = true;
        core_.break_run();
    });

    for (uint32_t t = 0U; t < max_ticks; ++t) {
        if (core_.run_until_pc(app_main_loop_head_, 2'000U)) {
            reached_app = true;
            break;
        }
        if (hit_bl_hook || (core_.pc() & ~1U) == kBlMainLoopHead) {
            reached_bl = true;
            break;
        }
        if (has_fault()) {
            core_.clear_code_hooks();
            throw std::runtime_error("MCU fault during cold bootloader boot: " + core_.stats().faults.front());
        }
        if ((core_.primask() & 1U) == 0U && systick_enabled()) {
            if (systick_hle_enabled_ && !is_in_bootloader_pc()) {
                step_systick_hle_v023();
            } else {
                core_.invoke_exception_sync(kSysTickExc, 200'000U);
            }
        }
        ++tick_count_;
        if (!is_in_bootloader_pc() && (tick_count_ % 5ULL) == 0ULL) {
            complete_pending_uart_dma();
            if ((core_.primask() & 1U) == 0U && tmr3_enabled()) {
                periph_regs_[0x0410U >> 2U] |= 1U;
                pump_host_rx();
                core_.invoke_exception_sync(kTmr3Exc, 200'000U);
            }
        }
        if (has_fault()) {
            core_.clear_code_hooks();
            throw std::runtime_error("MCU fault during cold boot ISR: " + core_.stats().faults.front());
        }
    }

    core_.clear_code_hooks();
    if (!reached_bl && !reached_app) {
        char buf[128];
        std::snprintf(
            buf,
            sizeof(buf),
            "AT32F415 did not reach bootloader HID loop or app main loop (pc=0x%08X vtor=0x%08X)",
            core_.pc(),
            core_.vtor());
        throw std::runtime_error(buf);
    }
    in_bootloader_ = reached_bl;
    booted_ = reached_app;
    if (reached_app) {
        last_key_ring_wr_ = read_sram_u8(0x2000'3FCEU);
    }
    if (run_after_ms > 0.0) {
        if (in_bootloader_) {
            step_bootloader_ms(run_after_ms);
        } else {
            step_ms(run_after_ms);
        }
    }
    return in_bootloader_;
}

void MpkPlayBoard::run_bootloader_loop(double wait_ms, bool stop_on_hid_reply) {
    const size_t replies_before = captured_hid_reports_.size();
    const uint32_t start_resets = sysreset_count_;
    core_.add_code_hook(0x0800'2A90U, [this](uint32_t) { core_.break_run(); });
    core_.add_code_hook(0x0800'2B1AU, [this](uint32_t) { core_.break_run(); });

    const uint32_t ticks = static_cast<uint32_t>(std::max<int64_t>(1LL, std::llround(wait_ms * 50.0)));
    for (uint32_t t = 0U; t < ticks; ++t) {
        if (has_fault()) {
            in_bootloader_ = false;
            break;
        }
        pump_host_rx();
        core_.run_until_pc(kBlMainLoopHead, 200'000U);
        if (sysreset_count_ != start_resets) {
            core_.clear_code_hooks();
            in_bootloader_ = false;
            boot_from_bootloader(45'000U, 15.0);
            return;
        }
        if (has_fault()) {
            in_bootloader_ = false;
            break;
        }
        if ((core_.primask() & 1U) == 0U && systick_enabled()) {
            core_.invoke_exception_sync(kSysTickExc, 200'000U);
        }
        ++tick_count_;
        if (stop_on_hid_reply && captured_hid_reports_.size() > replies_before) {
            break;
        }
    }
    core_.clear_code_hooks();
}

void MpkPlayBoard::step_bootloader_ms(double ms) {
    if (!in_bootloader_) {
        throw std::runtime_error("step_bootloader_ms called when MCU is not in bootloader");
    }
    if (ms <= 0.0) return;
    run_bootloader_loop(ms, false);
}

void MpkPlayBoard::paint_app_stack_canary() {
    std::array<uint8_t, MPK_APP_STACK_SIZE> canary{};
    canary.fill(MPK_STACK_CANARY_BYTE);
    core_.mem_write_bytes(MPK_APP_STACK_BASE, canary.data(), canary.size());
    stack_canary_armed_ = true;
}

StackUsage MpkPlayBoard::app_stack_usage() const noexcept {
    StackUsage u{};
    const uint32_t top = core_.stack_initial_sp();
    const uint32_t base = MPK_APP_STACK_BASE;
    u.stack_base = base;
    u.stack_top = top;
    u.stack_size = (top > base) ? (top - base) : 0U;
    u.sp_min = core_.stack_min_sp();
    u.sp_min_pc = core_.stack_min_pc();
    u.sp_peak_bytes = (top >= u.sp_min) ? (top - u.sp_min) : 0U;
    u.canary_armed = stack_canary_armed_;

    uint32_t canary_touched = 0U;
    bool bottom_clobbered = false;
    if (stack_canary_armed_ && top > base && top <= SRAM_BASE + core_.sram_size() && base >= SRAM_BASE) {
        const auto& sram = core_.sram_data();
        const uint32_t off_base = base - SRAM_BASE;
        const uint32_t off_top = top - SRAM_BASE;
        for (uint32_t off = off_base; off < off_top; ++off) {
            if (sram[off] != MPK_STACK_CANARY_BYTE) {
                canary_touched = off_top - off;
                if (off == off_base) {
                    bottom_clobbered = true;
                }
                break;
            }
        }
    }
    u.canary_touched_bytes = canary_touched;
    u.peak_bytes = std::max(u.sp_peak_bytes, u.canary_touched_bytes);
    u.overflowed = (u.stack_size == 0U) || (u.sp_min < base) || bottom_clobbered || (u.peak_bytes >= u.stack_size);
    u.free_margin_bytes = (!u.overflowed && u.peak_bytes < u.stack_size) ? (u.stack_size - u.peak_bytes) : 0U;
    return u;
}

void MpkPlayBoard::boot(uint32_t max_ticks, double run_after_ms) {
    core_.reset(MPK_AT32_APP_BASE);
    paint_app_stack_canary();
    resolve_app_hooks_from_flash(core_.flash_data());
    install_hle_shortcuts();
    for (const uint32_t wait_pc : app_boot_wait_addrs_) {
        core_.add_code_hook(wait_pc, [this](uint32_t) { core_.break_run(); });
    }

    bool reached_main = false;
    for (uint32_t t = 0U; t < max_ticks; ++t) {
        if (core_.run_until_pc(app_main_loop_head_, 2'000U)) {
            reached_main = true;
            break;
        }
        if (has_fault()) {
            core_.clear_code_hooks();
            throw std::runtime_error("MCU fault during boot: " + core_.stats().faults.front());
        }
        if ((core_.primask() & 1U) == 0U && systick_enabled()) {
            if (systick_hle_enabled_) {
                step_systick_hle_v023();
            } else {
                core_.invoke_exception_sync(kSysTickExc, 200'000U);
            }
        }
        ++tick_count_;
        if ((tick_count_ % 5ULL) == 0ULL) {
            complete_pending_uart_dma();
            if ((core_.primask() & 1U) == 0U && tmr3_enabled()) {
                periph_regs_[0x0410U >> 2U] |= 1U;
                pump_host_rx();
                core_.invoke_exception_sync(kTmr3Exc, 200'000U);
            }
        }
        if (has_fault()) {
            core_.clear_code_hooks();
            throw std::runtime_error("MCU fault during boot ISR: " + core_.stats().faults.front());
        }
    }

    core_.clear_code_hooks();
    if (!reached_main) {
        throw std::runtime_error("AT32F415 firmware did not reach main loop during boot");
    }
    last_key_ring_wr_ = read_sram_u8(0x2000'3FCEU);
    booted_ = true;
    if (run_after_ms > 0.0) {
        step_ms(run_after_ms);
    }
}

void MpkPlayBoard::step_ticks(uint32_t ticks_20us, uint32_t foreground_insns_per_pass) {
    if (!booted_) {
        boot();
    }
    const uint32_t start_resets = sysreset_count_;
    for (uint32_t t = 0U; t < ticks_20us; ++t) {
        if (has_fault()) {
            return;
        }
        if ((core_.primask() & 1U) == 0U && systick_enabled()) {
            if (systick_hle_enabled_) {
                step_systick_hle_v023();
            } else {
                core_.invoke_exception_sync(kSysTickExc, 200'000U);
            }
        }
        ++tick_count_;
        if ((tick_count_ % 5ULL) == 0ULL) {
            complete_pending_uart_dma();
            if ((core_.primask() & 1U) == 0U && tmr3_enabled()) {
                periph_regs_[0x0410U >> 2U] |= 1U;
                const bool rx_injected = pump_host_rx();
                if (rx_injected && main_loop_boost_ticks_ < 4U) {
                    main_loop_boost_ticks_ = 4U;
                }
                core_.invoke_exception_sync(kTmr3Exc, 200'000U);
            }
            const uint8_t cur_wr = read_sram_u8(0x2000'3FCEU);
            if (cur_wr != last_key_ring_wr_) {
                last_key_ring_wr_ = cur_wr;
                if (main_loop_boost_ticks_ < 4U) {
                    main_loop_boost_ticks_ = 4U;
                }
            }
            ++tmr3_tick_count_;
            if (!has_fault() && (main_loop_boost_ticks_ > 0U || (tmr3_tick_count_ & 3U) == 0U)) {
                core_.run_until_pc(app_main_loop_head_, foreground_insns_per_pass);
                if (sysreset_count_ != start_resets) {
                    boot_from_bootloader(45'000U, 15.0);
                    return;
                }
            }
            if (sysreset_count_ != start_resets) {
                boot_from_bootloader(45'000U, 15.0);
                return;
            }
            if (main_loop_boost_ticks_ > 0U) {
                --main_loop_boost_ticks_;
            }
        }
    }
}

void MpkPlayBoard::step_ms(double ms) {
    const int64_t ticks = std::max<int64_t>(0LL, std::llround(ms * 50.0));
    step_ticks(static_cast<uint32_t>(ticks));
}

void MpkPlayBoard::set_key_break(uint8_t key_idx, bool down) noexcept {
    if (key_idx >= 25U) return;
    const KeyContact kc = key_contacts(key_idx);
    const uint8_t mask = static_cast<uint8_t>(1U << kc.row);
    if (down) col_pressed_rows_[kc.break_col] |= mask;
    else col_pressed_rows_[kc.break_col] &= static_cast<uint8_t>(~mask);
}

void MpkPlayBoard::set_key_make(uint8_t key_idx, bool down) noexcept {
    if (key_idx >= 25U) return;
    const KeyContact kc = key_contacts(key_idx);
    const uint8_t mask = static_cast<uint8_t>(1U << kc.row);
    if (down) col_pressed_rows_[kc.make_col] |= mask;
    else col_pressed_rows_[kc.make_col] &= static_cast<uint8_t>(~mask);
}

void MpkPlayBoard::set_button(MpkButton btn, bool down) noexcept {
    const auto [col, row] = button_matrix_pos(btn);
    const uint8_t mask = static_cast<uint8_t>(1U << row);
    if (down) col_pressed_rows_[col] |= mask;
    else col_pressed_rows_[col] &= static_cast<uint8_t>(~mask);
}

void MpkPlayBoard::set_pad_adc(uint8_t pad_idx, uint16_t adc12) noexcept {
    if (pad_idx >= 8U) return;
    adc_channels_[kPadAdcLut[pad_idx]] = static_cast<uint16_t>(std::min<uint16_t>(adc12, 0x0FFFU));
}

void MpkPlayBoard::set_pad_pressure(uint8_t pad_idx, float norm) noexcept {
    const float c = std::clamp(norm, 0.0f, 1.0f);
    const uint16_t adc = (c <= 0.0f) ? 0U : static_cast<uint16_t>(std::lround(520.0f + c * (3900.0f - 520.0f)));
    set_pad_adc(pad_idx, adc);
}

void MpkPlayBoard::set_knob_raw_norm(uint8_t knob_idx, float norm) noexcept {
    if (knob_idx >= 4U) return;
    const float c = std::clamp(norm, 0.0f, 1.0f);
    adc_channels_[kKnobAdcLut[knob_idx]] = static_cast<uint16_t>(std::lround(kPotAdcMin + c * (kPotAdcMax - kPotAdcMin)));
}

void MpkPlayBoard::set_volume_raw_norm(float norm) noexcept {
    const float c = std::clamp(norm, 0.0f, 1.0f);
    adc_channels_[kVolumeAdcCh] = static_cast<uint16_t>(std::lround(kPotAdcMin + c * (kPotAdcMax - kPotAdcMin)));
}

void MpkPlayBoard::set_joystick_raw(uint16_t ch12_adc, uint16_t ch14_adc) noexcept {
    adc_channels_[kJoyAdcCh12] = std::min<uint16_t>(ch12_adc, 0x0FFFU);
    adc_channels_[kJoyAdcCh14] = std::min<uint16_t>(ch14_adc, 0x0FFFU);
}

void MpkPlayBoard::set_joystick_norm(float axis12, float axis14) noexcept {
    auto to_adc = [](float v) noexcept -> uint16_t {
        v = std::clamp(v, -1.0f, 1.0f);
        if (v >= 0.0f) {
            return static_cast<uint16_t>(std::lround(kJoyAdcCenter + v * (0x0FFFU - kJoyAdcCenter)));
        }
        return static_cast<uint16_t>(std::lround(kJoyAdcCenter + v * kJoyAdcCenter));
    };
    set_joystick_raw(to_adc(axis12), to_adc(axis14));
}

void MpkPlayBoard::set_battery_adc_raw(uint16_t adc12) noexcept {
    adc_channels_[kBatteryAdcCh] = std::min<uint16_t>(adc12, 0x0FFFU);
}

void MpkPlayBoard::key_press(uint8_t key_idx, uint8_t velocity) {
    const uint32_t dt = keybed_velocity_to_dt_ticks(key_idx, velocity);
    set_key_break(key_idx, true);
    step_ticks(dt);
    set_key_make(key_idx, true);
    step_ticks(15U);
}

void MpkPlayBoard::key_release(uint8_t key_idx) {
    set_key_make(key_idx, false);
    step_ticks(20U);
    set_key_break(key_idx, false);
    step_ticks(60U);
}

void MpkPlayBoard::key_tap(uint8_t key_idx, uint8_t velocity, double hold_ms) {
    key_press(key_idx, velocity);
    step_ms(hold_ms);
    key_release(key_idx);
}

void MpkPlayBoard::pad_strike(uint8_t pad_idx, float pressure, double hold_ms, double release_ms) {
    set_pad_pressure(pad_idx, pressure);
    step_ms(std::max(25.0, hold_ms));
    set_pad_adc(pad_idx, 0U);
    step_ms(release_ms);
}

void MpkPlayBoard::button_press(MpkButton btn, double settle_ms) {
    set_button(btn, true);
    if (settle_ms > 0.0) step_ms(settle_ms);
}

void MpkPlayBoard::button_release(MpkButton btn, double settle_ms) {
    set_button(btn, false);
    if (settle_ms > 0.0) step_ms(settle_ms);
}

void MpkPlayBoard::button_tap(MpkButton btn, double hold_ms, double after_ms) {
    button_press(btn, hold_ms);
    button_release(btn, after_ms);
}

void MpkPlayBoard::encoder_turn(int steps, double detent_wait_ms) {
    if (steps == 0) return;
    static constexpr std::array<uint8_t, 4> kCw = {1U, 0U, 2U, 3U};
    static constexpr std::array<uint8_t, 4> kCcw = {2U, 0U, 1U, 3U};
    const auto& seq = (steps > 0) ? kCw : kCcw;
    const int n = std::abs(steps);
    for (int i = 0; i < n; ++i) {
        for (const uint8_t pins : seq) {
            set_encoder_pins(pins);
            step_ms(1.0);
        }
        if (detent_wait_ms > 0.0) {
            step_ms(detent_wait_ms);
        }
    }
}

void MpkPlayBoard::set_knob(uint8_t knob_idx, float norm, double settle_ms) {
    set_knob_raw_norm(knob_idx, norm);
    if (settle_ms > 0.0) step_ms(settle_ms);
}

void MpkPlayBoard::sweep_knob(uint8_t knob_idx, float target_norm, int steps) {
    set_knob(knob_idx, 0.0f, 5.0);
    set_knob(knob_idx, 1.0f, 5.0);
    for (int i = 1; i <= steps; ++i) {
        const float frac = 1.0f - (1.0f - target_norm) * (static_cast<float>(i) / static_cast<float>(steps));
        set_knob(knob_idx, frac, 4.0);
    }
}

void MpkPlayBoard::set_volume(float norm, double settle_ms) {
    set_volume_raw_norm(norm);
    if (settle_ms > 0.0) step_ms(settle_ms);
}

void MpkPlayBoard::set_joystick(float axis12, float axis14, double settle_ms) {
    set_joystick_norm(axis12, axis14);
    if (settle_ms > 0.0) step_ms(settle_ms);
}

void MpkPlayBoard::set_sustain(bool down, double settle_ms) {
    set_sustain_pin(down);
    if (settle_ms > 0.0) step_ms(settle_ms);
}

void MpkPlayBoard::set_battery_adc(uint16_t raw12, double settle_ms) {
    set_battery_adc_raw(raw12);
    if (settle_ms > 0.0) step_ms(settle_ms);
}

void MpkPlayBoard::send_usb_midi(const uint8_t* raw_midi, size_t len, double wait_ms) {
    const std::vector<uint8_t> pkts = encode_usb_midi_message(raw_midi, len);
    if (!queue_usb_midi_rx_packets(pkts.data(), pkts.size())) {
        throw std::runtime_error("USB MIDI RX ring buffer full");
    }
    const size_t min_chunks = (pkts.size() + 31U) / 32U;
    step_ms(std::max(wait_ms, static_cast<double>(min_chunks) * 1.0 + 4.0));
}

void MpkPlayBoard::send_sysex(const uint8_t* sysex_frame, size_t len, double wait_ms) {
    if (sysex_frame == nullptr || len < 2U || sysex_frame[0] != 0xF0U || sysex_frame[len - 1U] != 0xF7U) {
        throw std::invalid_argument("SysEx frame must start with 0xF0 and end with 0xF7");
    }
    send_usb_midi(sysex_frame, len, wait_ms);
}

void MpkPlayBoard::send_hid_probe(uint8_t opcode, double wait_ms) {
    std::array<uint8_t, 32> rep{};
    rep[0] = 0x55U;
    rep[1] = 0x4FU;
    rep[2] = opcode;
    send_raw_hid_report(rep.data(), rep.size(), wait_ms);
}

void MpkPlayBoard::send_raw_hid_report(const uint8_t* report32, size_t len, double wait_ms) {
    if (!queue_usb_hid_rx(report32, len)) {
        throw std::runtime_error("USB HID RX ring buffer full");
    }
    if (in_bootloader_) {
        const bool is_finish_c3 = (len >= 3U && report32[0] == 0x55U && report32[1] == 0x4FU && report32[2] == 0xC3U);
        run_bootloader_loop(wait_ms, !is_finish_c3);
    } else {
        step_ms(wait_ms);
    }
}

std::array<uint8_t, 18> MpkPlayBoard::usb_device_descriptor() {
    std::array<uint8_t, 18> desc{};
    const uint32_t addr = in_bootloader_ ? kBlDevDescAddr : kAppDevDescAddr;
    core_.mem_read_into(addr, desc.data(), desc.size());
    return desc;
}

uint16_t MpkPlayBoard::usb_bcd_device() {
    const auto desc = usb_device_descriptor();
    return static_cast<uint16_t>(desc[12]) | (static_cast<uint16_t>(desc[13]) << 8U);
}

std::vector<std::vector<uint8_t>> MpkPlayBoard::drain_sam2635_midi() {
    std::vector<std::vector<uint8_t>> out;
    out.swap(captured_sam_midi_);
    return out;
}

std::vector<std::vector<uint8_t>> MpkPlayBoard::drain_usb_midi() {
    std::vector<std::vector<uint8_t>> out;
    out.swap(captured_usb_midi_);
    return out;
}

std::vector<std::array<uint8_t, 32>> MpkPlayBoard::drain_hid_replies() {
    std::vector<std::array<uint8_t, 32>> out;
    out.swap(captured_hid_reports_);
    return out;
}

uint8_t MpkPlayBoard::read_sram_u8(uint32_t addr) {
    return core_.mem_read8(addr);
}

std::array<uint8_t, Ssd1306Display::FB_SIZE> MpkPlayBoard::oled_ram_framebuffer() {
    std::array<uint8_t, Ssd1306Display::FB_SIZE> fb{};
    core_.mem_read_into(MPK_OLED_RAM_FB_ADDR, fb.data(), fb.size());
    return fb;
}

std::array<uint8_t, MPK_PRESET_BYTES> MpkPlayBoard::active_preset_bytes() {
    std::array<uint8_t, MPK_PRESET_BYTES> out{};
    core_.mem_read_into(MPK_ACTIVE_PRESET_ADDR, out.data(), out.size());
    return out;
}

std::vector<uint8_t> MpkPlayBoard::snapshot_nvram() const {
    const auto& fl = core_.flash_data();
    const uint32_t off = MPK_NVM_START - MPK_FLASH_BASE;
    return std::vector<uint8_t>(fl.begin() + off, fl.begin() + off + MPK_NVM_SIZE);
}

}  // namespace mpk
