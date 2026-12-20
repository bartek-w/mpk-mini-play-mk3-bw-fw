#include "mpk/cortex_m4.hpp"

#include <algorithm>
#include <cmath>
#include <cstring>
#include <sstream>
#include <stdexcept>

namespace mpk {

namespace {

inline uint32_t sign_extend(uint32_t val, unsigned bits) noexcept {
    if (bits == 0U || bits >= 32U) return val;
    const uint32_t mask = (bits == 32U) ? 0xFFFF'FFFFU : ((1U << bits) - 1U);
    const uint32_t m = 1U << (bits - 1U);
    const uint32_t v = val & mask;
    return (v ^ m) - m;
}

inline uint32_t ror32(uint32_t v, unsigned n) noexcept {
    n &= 31U;
    if (n == 0U) return v;
    return (v >> n) | (v << (32U - n));
}

inline uint32_t add_with_carry(uint32_t x, uint32_t y, uint32_t carry_in, bool& out_c, bool& out_v) noexcept {
    const uint64_t usum = static_cast<uint64_t>(x) + static_cast<uint64_t>(y) + static_cast<uint64_t>(carry_in & 1U);
    const int64_t ssum = static_cast<int64_t>(static_cast<int32_t>(x)) +
                         static_cast<int64_t>(static_cast<int32_t>(y)) +
                         static_cast<int64_t>(carry_in & 1U);
    const uint32_t result = static_cast<uint32_t>(usum);
    out_c = (result != usum);
    out_v = (static_cast<int64_t>(static_cast<int32_t>(result)) != ssum);
    return result;
}

inline uint32_t shift_c(uint32_t val, uint8_t type, uint8_t amount, bool carry_in, bool& carry_out) noexcept {
    if (amount == 0U) {
        carry_out = carry_in;
        return val;
    }
    switch (type & 3U) {
        case 0U: {  // LSL
            if (amount < 32U) {
                carry_out = ((val >> (32U - amount)) & 1U) != 0U;
                return val << amount;
            }
            if (amount == 32U) {
                carry_out = (val & 1U) != 0U;
                return 0U;
            }
            carry_out = false;
            return 0U;
        }
        case 1U: {  // LSR
            if (amount < 32U) {
                carry_out = ((val >> (amount - 1U)) & 1U) != 0U;
                return val >> amount;
            }
            if (amount == 32U) {
                carry_out = (val >> 31U) != 0U;
                return 0U;
            }
            carry_out = false;
            return 0U;
        }
        case 2U: {  // ASR
            if (amount < 32U) {
                carry_out = ((val >> (amount - 1U)) & 1U) != 0U;
                const uint32_t shifted = val >> amount;
                const uint32_t sign = (val >> 31U) ? (~0U << (32U - amount)) : 0U;
                return shifted | sign;
            }
            carry_out = (val >> 31U) != 0U;
            return carry_out ? 0xFFFF'FFFFU : 0U;
        }
        case 3U: {  // ROR
            const unsigned n = amount & 31U;
            if (n == 0U) {
                carry_out = (val >> 31U) != 0U;
                return val;
            }
            const uint32_t res = ror32(val, n);
            carry_out = (res >> 31U) != 0U;
            return res;
        }
    }
    carry_out = carry_in;
    return val;
}

inline void decode_imm_shift(uint8_t type, uint8_t imm5, uint8_t& out_type, uint8_t& out_n) noexcept {
    switch (type & 3U) {
        case 0U:
            out_type = 0U;
            out_n = imm5;
            break;
        case 1U:
            out_type = 1U;
            out_n = (imm5 == 0U) ? 32U : imm5;
            break;
        case 2U:
            out_type = 2U;
            out_n = (imm5 == 0U) ? 32U : imm5;
            break;
        case 3U:
            if (imm5 == 0U) {
                out_type = 4U;  // RRX
                out_n = 1U;
            } else {
                out_type = 3U;
                out_n = imm5;
            }
            break;
    }
}

inline uint32_t shift_c_with_rrx(uint32_t val, uint8_t type, uint8_t amount, bool carry_in, bool& carry_out) noexcept {
    if (type == 4U) {
        carry_out = (val & 1U) != 0U;
        return (val >> 1U) | (carry_in ? 0x8000'0000U : 0U);
    }
    return shift_c(val, type, amount, carry_in, carry_out);
}

inline uint32_t thumb_expand_imm_c(uint32_t imm12, bool carry_in, bool& carry_out) noexcept {
    const uint32_t top2 = (imm12 >> 10U) & 3U;
    if (top2 == 0U) {
        const uint32_t byte = imm12 & 0xFFU;
        carry_out = carry_in;
        switch ((imm12 >> 8U) & 3U) {
            case 0U: return byte;
            case 1U: return (byte << 16U) | byte;
            case 2U: return (byte << 24U) | (byte << 8U);
            case 3U: return (byte << 24U) | (byte << 16U) | (byte << 8U) | byte;
        }
    }
    const uint32_t unrotated = 0x80U | (imm12 & 0x7FU);
    const unsigned rot = (imm12 >> 7U) & 0x1FU;
    const uint32_t res = ror32(unrotated, rot);
    carry_out = (res >> 31U) != 0U;
    return res;
}

inline uint8_t advance_it(uint8_t it) noexcept {
    if ((it & 0x07U) == 0U) {
        return 0U;
    }
    return static_cast<uint8_t>((it & 0xE0U) | ((it << 1U) & 0x1FU));
}

template <typename T>
inline T read_le(const uint8_t* ptr) noexcept {
    T v{};
    std::memcpy(&v, ptr, sizeof(T));
    return v;
}

template <typename T>
inline void write_le(uint8_t* ptr, T v) noexcept {
    std::memcpy(ptr, &v, sizeof(T));
}

inline uint32_t mask_size(uint32_t v, uint8_t size) noexcept {
    if (size == 1U) return v & 0xFFU;
    if (size == 2U) return v & 0xFFFFU;
    return v;
}

inline int popcount16(uint16_t v) noexcept {
    int c = 0;
    while (v) {
        v &= static_cast<uint16_t>(v - 1U);
        ++c;
    }
    return c;
}

}  // namespace

CortexM4Core::CortexM4Core(uint32_t flash_size, uint32_t sram_size, uint32_t cpu_freq_hz)
    : flash_size_(flash_size),
      sram_size_(sram_size),
      cpu_freq_hz_(std::max<uint32_t>(1U, cpu_freq_hz)),
      flash_data_(flash_size, 0xFFU),
      sram_data_(sram_size, 0x00U),
      sysinfo_data_(SYSINFO_SIZE, 0xFFU),
      decoded_flash_(flash_size / 2U),
      mmio_page_valid_(PERIPH_SIZE / 256U, 0U) {
    if (0xF7E0U + 2U <= SYSINFO_SIZE) {
        write_le<uint16_t>(sysinfo_data_.data() + 0xF7E0U, static_cast<uint16_t>(flash_size_ / 1024U));
    }
    static constexpr char kUid[12] = {'K', 'S', 'P', '-', 'E', 'M', 'U', '-', '0', '0', '0', '1'};
    if (0xF7E8U + 12U <= SYSINFO_SIZE) {
        std::memcpy(sysinfo_data_.data() + 0xF7E8U, kUid, sizeof(kUid));
    }
}

void CortexM4Core::register_mmio(uint32_t start, uint32_t end, MmioDevice* device, uint32_t base) {
    const uint32_t base_addr = (base == UINT32_MAX) ? start : base;
    if (start >= PERIPH_BASE && end <= PERIPH_BASE + PERIPH_SIZE) {
        mmio_regions_.push_back(MmioRegion{start, end, base_addr, device});
        std::fill(mmio_page_valid_.begin(), mmio_page_valid_.end(), 0U);
    } else {
        ext_mmio_regions_.push_back(MmioRegion{start, end, base_addr, device});
    }
}

void CortexM4Core::attach_sdram(uint32_t base_addr, std::vector<uint8_t>* sdram_backing) {
    sdram_base_ = base_addr;
    sdram_backing_ = sdram_backing;
    sdram_size_ = (sdram_backing != nullptr) ? static_cast<uint32_t>(sdram_backing->size()) : 0U;
}

void CortexM4Core::attach_nor(uint32_t base_addr, const std::vector<uint8_t>* nor_backing) {
    nor_base_ = base_addr;
    nor_backing_ = nor_backing;
    nor_size_ = (nor_backing != nullptr) ? static_cast<uint32_t>(nor_backing->size()) : 0U;
}

void CortexM4Core::register_tick_observer(std::function<void(uint64_t)> callback) {
    tick_observers_.push_back(std::move(callback));
}

void CortexM4Core::set_flash_write_callback(std::function<void(uint32_t, uint8_t, uint32_t)> cb) {
    flash_write_cb_ = std::move(cb);
}

void CortexM4Core::set_sysreset_callback(std::function<void()> cb) {
    sysreset_cb_ = std::move(cb);
}

void CortexM4Core::add_trap(uint32_t addr, std::string label, bool stop) {
    CodeHook h;
    h.addr = addr & ~1U;
    h.is_trap = true;
    h.stop = stop;
    h.label = std::move(label);
    code_hooks_.push_back(std::move(h));
    apply_hooks_to_decode_cache();
}

void CortexM4Core::add_code_hook(uint32_t addr, std::function<void(uint32_t)> callback) {
    CodeHook h;
    h.addr = addr & ~1U;
    h.cb = std::move(callback);
    h.is_trap = false;
    code_hooks_.push_back(std::move(h));
    apply_hooks_to_decode_cache();
}

void CortexM4Core::clear_code_hooks() {
    code_hooks_.clear();
    has_non_flash_hooks_ = false;
    predecode_flash();
}

void CortexM4Core::add_hle_shortcut(uint32_t addr, HleFn fn, void* ctx) {
    HleHook h;
    h.addr = addr & ~1U;
    h.fn = fn;
    h.ctx = ctx;
    hle_shortcuts_.push_back(h);
    apply_hooks_to_decode_cache();
}

void CortexM4Core::clear_hle_shortcuts() {
    hle_shortcuts_.clear();
    predecode_flash();
}

void CortexM4Core::stop_slice(uint32_t) {
    stopped_early_ = true;
    stop_requested_ = true;
}

void CortexM4Core::load_firmware(
    uint32_t base_addr,
    const std::vector<uint8_t>& data,
    std::optional<uint32_t> boot_sp,
    std::optional<uint32_t> boot_reset) {
    if (base_addr < FLASH_BASE) {
        throw std::invalid_argument("Firmware base_addr below FLASH_BASE");
    }
    const uint32_t rel_off = base_addr - FLASH_BASE;
    if (rel_off > flash_size_ || data.size() > static_cast<size_t>(flash_size_ - rel_off)) {
        throw std::invalid_argument("Firmware image outside Flash bounds");
    }
    std::fill(flash_data_.begin(), flash_data_.end(), 0xFFU);
    if (rel_off > 0U) {
        // Zero unpopulated bootloader flash while keeping it read-only so firmware
        // null-pointer accesses at 0x00000000 read 0 instead of 0xFF dirty flags.
        std::fill(flash_data_.begin(), flash_data_.begin() + rel_off, 0x00U);
    }
    if (!data.empty()) {
        std::memcpy(flash_data_.data() + rel_off, data.data(), data.size());
    }
    if (rel_off > 0U && data.size() >= 8U && (boot_sp.has_value() || boot_reset.has_value())) {
        const uint32_t sp = boot_sp.value_or(read_le<uint32_t>(data.data()));
        const uint32_t rst = boot_reset.value_or(read_le<uint32_t>(data.data() + 4U));
        write_le<uint32_t>(flash_data_.data(), sp);
        write_le<uint32_t>(flash_data_.data() + 4U, rst);
    }
    predecode_flash();
}

void CortexM4Core::set_sysinfo_bytes(uint32_t offset, const uint8_t* data, size_t len) {
    if (data == nullptr || len == 0U) {
        return;
    }
    if (offset >= SYSINFO_SIZE || len > static_cast<size_t>(SYSINFO_SIZE - offset)) {
        throw std::out_of_range("set_sysinfo_bytes outside SYSINFO bounds");
    }
    std::memcpy(sysinfo_data_.data() + offset, data, len);
}

void CortexM4Core::fill_flash_range(uint32_t addr, uint32_t len, uint8_t value) {
    if (len == 0U) {
        return;
    }
    if (addr < FLASH_BASE || (addr - FLASH_BASE) > flash_size_ ||
        len > (flash_size_ - (addr - FLASH_BASE))) {
        throw std::out_of_range("fill_flash_range outside Flash bounds");
    }
    const uint32_t off = addr - FLASH_BASE;
    std::memset(flash_data_.data() + off, value, len);
    flash_dirty_ = true;
}

void CortexM4Core::program_flash_and(uint32_t addr, uint8_t size, uint32_t value) {
    if (size == 0U || size > 4U) {
        return;
    }
    if (addr < FLASH_BASE || (addr - FLASH_BASE) >= flash_size_ ||
        size > (flash_size_ - (addr - FLASH_BASE))) {
        return;
    }
    const uint32_t off = addr - FLASH_BASE;
    for (uint8_t i = 0U; i < size; ++i) {
        flash_data_[off + i] &= static_cast<uint8_t>((value >> (8U * i)) & 0xFFU);
    }
    flash_dirty_ = true;
}

void CortexM4Core::write_flash_nvram(uint32_t addr, const uint8_t* data, size_t len) {
    if (data == nullptr || len == 0U) {
        return;
    }
    if (addr < FLASH_BASE || (addr - FLASH_BASE) > flash_size_ ||
        len > static_cast<size_t>(flash_size_ - (addr - FLASH_BASE))) {
        throw std::out_of_range("write_flash_nvram outside Flash bounds");
    }
    std::memcpy(flash_data_.data() + (addr - FLASH_BASE), data, len);
    flash_dirty_ = true;
}

void CortexM4Core::reset(uint32_t vector_base) {
    if (flash_size_ < 8U || vector_base < FLASH_BASE || (vector_base - FLASH_BASE) > (flash_size_ - 8U)) {
        throw std::invalid_argument("reset vector_base outside Flash bounds");
    }
    if (flash_dirty_) {
        predecode_flash();
    }
    vtor_ = vector_base;
    const uint32_t off = vector_base - FLASH_BASE;
    const uint32_t sp = read_le<uint32_t>(flash_data_.data() + off);
    const uint32_t reset_vec = read_le<uint32_t>(flash_data_.data() + off + 4U);
    r_.fill(0U);
    r_[13] = sp;
    r_[14] = 0xFFFF'FFFFU;
    r_[15] = reset_vec & ~1U;
    n_ = z_ = c_ = v_ = false;
    ge_ = 0U;
    it_state_ = 0U;
    primask_ = 0U;
    basepri_ = 0U;
    faultmask_ = 0U;
    control_ = 0U;
    active_exc_ = 0U;
    active_exc_stack_.clear();
    cpacr_ = 0U;
    fpccr_ = 0xC000'0000U;
    systick_ctrl_ = 0U;
    systick_load_ = 0U;
    systick_val_ = 0U;
    systick_accum_cycles_ = 0ULL;
    systick_pending_ = false;
    pendsv_pending_ = false;
    nvic_iser_.fill(0U);
    nvic_ispr_.fill(0U);
    stop_requested_ = false;
    stopped_early_ = false;
    halted_wfi_ = false;
    trap_hit_ = false;
    aircr_prigroup_ = 0U;
    reset_stack_watermark();
}

void CortexM4Core::reset_to_app(
    uint32_t app_base,
    std::optional<uint32_t> sp,
    std::optional<uint32_t> reset_pc) {
    reset(app_base);
    if (sp.has_value()) {
        r_[13] = *sp;
    }
    if (reset_pc.has_value()) {
        r_[15] = (*reset_pc) & ~1U;
    }
    reset_stack_watermark();
}

uint32_t CortexM4Core::xpsr() const noexcept {
    uint32_t x = (1U << 24U) | (active_exc_ & 0x1FFU);
    if (n_) x |= (1U << 31U);
    if (z_) x |= (1U << 30U);
    if (c_) x |= (1U << 29U);
    if (v_) x |= (1U << 28U);
    x |= (static_cast<uint32_t>(ge_ & 0x0FU) << 16U);
    x |= (static_cast<uint32_t>(it_state_ & 0x03U) << 25U);
    x |= (static_cast<uint32_t>((it_state_ >> 2U) & 0x3FU) << 10U);
    return x;
}

void CortexM4Core::set_xpsr(uint32_t val) noexcept {
    n_ = (val & (1U << 31U)) != 0U;
    z_ = (val & (1U << 30U)) != 0U;
    c_ = (val & (1U << 29U)) != 0U;
    v_ = (val & (1U << 28U)) != 0U;
    ge_ = static_cast<uint8_t>((val >> 16U) & 0x0FU);
    it_state_ = static_cast<uint8_t>(((val >> 25U) & 0x03U) | (((val >> 10U) & 0x3FU) << 2U));
    active_exc_ = val & 0x1FFU;
}

// --- NVIC & Exceptions ---

void CortexM4Core::set_irq_pending(uint32_t irq) {
    if (irq < 240U) {
        nvic_ispr_[irq >> 5U] |= (1U << (irq & 31U));
    }
}

void CortexM4Core::clear_irq_pending(uint32_t irq) {
    if (irq < 240U) {
        nvic_ispr_[irq >> 5U] &= ~(1U << (irq & 31U));
    }
}

bool CortexM4Core::is_irq_enabled(uint32_t irq) const noexcept {
    if (irq >= 240U) return false;
    return ((nvic_iser_[irq >> 5U] >> (irq & 31U)) & 1U) != 0U;
}

std::vector<uint32_t> CortexM4Core::enabled_irqs() const {
    std::vector<uint32_t> out;
    for (uint32_t w = 0; w < 8U; ++w) {
        const uint32_t bits = nvic_iser_[w];
        for (uint32_t b = 0; b < 32U; ++b) {
            if ((bits >> b) & 1U) {
                out.push_back(w * 32U + b);
            }
        }
    }
    return out;
}

int CortexM4Core::current_exec_priority() const noexcept {
    if (active_exc_stack_.empty()) {
        return 256;
    }
    return active_exc_stack_.back().second;
}

int CortexM4Core::exc_priority(uint32_t exc_num) const noexcept {
    if (exc_num == 14U) return shpr_[10];
    if (exc_num == 15U) return shpr_[11];
    if (exc_num >= 16U && exc_num < 256U) return nvic_ipr_[exc_num - 16U];
    return 0;
}

std::optional<std::pair<uint32_t, int>> CortexM4Core::next_pending_exception() const noexcept {
    if ((primask_ & 1U) != 0U || (faultmask_ & 1U) != 0U) {
        return std::nullopt;
    }
    const int cur_prio = (basepri_ != 0U)
                             ? std::min<int>(current_exec_priority(), static_cast<int>(basepri_))
                             : current_exec_priority();
    std::optional<std::pair<uint32_t, int>> best;

    if (systick_pending_) {
        const int prio = exc_priority(15U);
        if (prio < cur_prio) {
            best = {15U, prio};
        }
    }
    if (pendsv_pending_) {
        const int prio = exc_priority(14U);
        if (prio < cur_prio && (!best.has_value() || prio < best->second || (prio == best->second && 14U < best->first))) {
            best = {14U, prio};
        }
    }
    for (uint32_t w = 0; w < 8U; ++w) {
        uint32_t active = nvic_iser_[w] & nvic_ispr_[w];
        while (active != 0U) {
            const uint32_t lsb = active & (~active + 1U);
            const uint32_t bit = static_cast<uint32_t>(__builtin_ctz(lsb));
            const uint32_t irq = w * 32U + bit;
            if (irq >= 240U) {
                break;
            }
            const int prio = nvic_ipr_[irq];
            const uint32_t exc = 16U + irq;
            if (prio < cur_prio && (!best.has_value() || prio < best->second || (prio == best->second && exc < best->first))) {
                best = {exc, prio};
            }
            active ^= lsb;
        }
    }
    return best;
}

uint32_t CortexM4Core::read_vector_u32(uint32_t exc_num) {
    const uint32_t addr = vtor_ + exc_num * 4U;
    if (addr >= FLASH_BASE && addr <= FLASH_BASE + flash_size_ - 4U) {
        return read_le<uint32_t>(flash_data_.data() + (addr - FLASH_BASE));
    }
    if (addr < flash_size_ - 4U) {
        return read_le<uint32_t>(flash_data_.data() + addr);
    }
    return mem_read32(addr);
}

void CortexM4Core::enter_exception(uint32_t exc_num, int prio) {
    if (exc_num == 15U) {
        systick_pending_ = false;
    } else if (exc_num == 14U) {
        pendsv_pending_ = false;
    } else if (exc_num >= 16U) {
        clear_irq_pending(exc_num - 16U);
    }

    const uint32_t old_sp = r_[13];
    const uint32_t align = (old_sp >> 2U) & 1U;
    const uint32_t new_sp = (old_sp - 32U) & ~7U;
    const uint32_t saved_xpsr = xpsr() | (align << 9U);

    uint32_t frame[8] = {
        r_[0], r_[1], r_[2], r_[3], r_[12], r_[14], r_[15], saved_xpsr,
    };
    mem_write_bytes(new_sp, reinterpret_cast<const uint8_t*>(frame), sizeof(frame));

    r_[13] = new_sp;
    r_[14] = EXC_RETURN_THREAD_MSP;
    it_state_ = 0U;
    active_exc_ = exc_num & 0x1FFU;
    active_exc_stack_.emplace_back(exc_num, prio);
    stats_.irq_entries += 1;

    const uint32_t vec = read_vector_u32(exc_num);
    r_[15] = vec & ~1U;
    if (new_sp < stack_min_sp_) {
        stack_min_sp_ = new_sp;
        stack_min_pc_ = r_[15];
    }
}

void CortexM4Core::exit_exception() {
    const uint32_t cur_sp = r_[13];
    uint32_t frame[8];
    mem_read_into(cur_sp, reinterpret_cast<uint8_t*>(frame), sizeof(frame));
    if (!stats_.faults.empty()) {
        return;
    }
    const uint32_t saved_xpsr = frame[7];
    const uint32_t align = (saved_xpsr >> 9U) & 1U;
    const uint32_t new_sp = cur_sp + 32U + (align * 4U);

    r_[0] = frame[0];
    r_[1] = frame[1];
    r_[2] = frame[2];
    r_[3] = frame[3];
    r_[12] = frame[4];
    r_[14] = frame[5];
    r_[13] = new_sp;
    if (!active_exc_stack_.empty()) {
        active_exc_stack_.pop_back();
    }
    set_xpsr(saved_xpsr & ~(1U << 9U));
    r_[15] = frame[6] & ~1U;
}

// --- Memory Bus ---

const CortexM4Core::MmioRegion* CortexM4Core::lookup_mmio(uint32_t abs_addr) {
    if (abs_addr >= PERIPH_BASE && abs_addr < PERIPH_BASE + PERIPH_SIZE) {
        const uint32_t rel = abs_addr - PERIPH_BASE;
        const uint32_t page_idx = rel >> 8U;
        if (mmio_page_valid_[page_idx]) {
            return &mmio_page_cache_[page_idx];
        }
        for (auto it = mmio_regions_.rbegin(); it != mmio_regions_.rend(); ++it) {
            if (abs_addr >= it->start && abs_addr < it->end) {
                mmio_page_cache_[page_idx] = *it;
                mmio_page_valid_[page_idx] = 1U;
                return &mmio_page_cache_[page_idx];
            }
        }
        return nullptr;
    }
    for (auto it = ext_mmio_regions_.rbegin(); it != ext_mmio_regions_.rend(); ++it) {
        if (abs_addr >= it->start && abs_addr < it->end) {
            return &(*it);
        }
    }
    return nullptr;
}

uint32_t CortexM4Core::ppb_read_word(uint32_t word_addr, bool clear_systick_flag) {
    if (word_addr == 0xE000'E010U) {
        const uint32_t val = systick_ctrl_;
        if (clear_systick_flag) {
            systick_ctrl_ &= ~(1U << 16U);
        }
        return val;
    }
    if (word_addr == 0xE000'E014U) return systick_load_;
    if (word_addr == 0xE000'E018U) return systick_val_;
    if (word_addr == 0xE000'E01CU) return cpu_freq_hz_ / 8000U;
    if (word_addr >= 0xE000'E100U && word_addr < 0xE000'E120U) {
        return nvic_iser_[(word_addr - 0xE000'E100U) >> 2U];
    }
    if (word_addr >= 0xE000'E180U && word_addr < 0xE000'E1A0U) {
        return nvic_iser_[(word_addr - 0xE000'E180U) >> 2U];
    }
    if (word_addr >= 0xE000'E200U && word_addr < 0xE000'E220U) {
        return nvic_ispr_[(word_addr - 0xE000'E200U) >> 2U];
    }
    if (word_addr >= 0xE000'E280U && word_addr < 0xE000'E2A0U) {
        return nvic_ispr_[(word_addr - 0xE000'E280U) >> 2U];
    }
    if (word_addr >= 0xE000'E400U && word_addr < 0xE000'E4F0U) {
        const uint32_t idx = word_addr - 0xE000'E400U;
        uint32_t out = 0U;
        for (uint8_t i = 0; i < 4U && idx + i < nvic_ipr_.size(); ++i) {
            out |= static_cast<uint32_t>(nvic_ipr_[idx + i]) << (8U * i);
        }
        return out;
    }
    if (word_addr == 0xE000'ED04U) {
        uint32_t v = systick_pending_ ? (1U << 26U) : 0U;
        if (pendsv_pending_) v |= (1U << 28U);
        return v;
    }
    if (word_addr == 0xE000'ED08U) return vtor_;
    if (word_addr == 0xE000'ED0CU) {
        return 0xFA05'0000U | ((aircr_prigroup_ & 0x7U) << 8U);
    }
    if (word_addr >= 0xE000'ED18U && word_addr < 0xE000'ED24U) {
        const uint32_t idx = word_addr - 0xE000'ED18U;
        uint32_t out = 0U;
        for (uint8_t i = 0; i < 4U && idx + i < shpr_.size(); ++i) {
            out |= static_cast<uint32_t>(shpr_[idx + i]) << (8U * i);
        }
        return out;
    }
    if (word_addr == 0xE000'ED88U) return cpacr_;
    if (word_addr == 0xE000'EF34U) return fpccr_;
    if (word_addr == 0xE004'2000U) return 0x7003'0245U;  // DBGMCU_IDCODE (AT32F415)
    return 0U;
}

uint32_t CortexM4Core::ppb_read(uint32_t abs_addr, uint8_t size) {
    const uint32_t word_val = ppb_read_word(abs_addr & ~3U, true);
    const uint32_t shift = (abs_addr & 3U) * 8U;
    return mask_size(word_val >> shift, size);
}

void CortexM4Core::ppb_write_word(uint32_t word_addr, uint32_t value) {
    if (word_addr == 0xE000'E010U) {
        systick_ctrl_ = (systick_ctrl_ & (1U << 16U)) | (value & 0x7U);
    } else if (word_addr == 0xE000'E014U) {
        systick_load_ = value & 0x00FF'FFFFU;
    } else if (word_addr == 0xE000'E018U) {
        systick_val_ = 0U;
        systick_accum_cycles_ = 0ULL;
        systick_ctrl_ &= ~(1U << 16U);
    } else if (word_addr >= 0xE000'E100U && word_addr < 0xE000'E120U) {
        nvic_iser_[(word_addr - 0xE000'E100U) >> 2U] |= value;
    } else if (word_addr >= 0xE000'E180U && word_addr < 0xE000'E1A0U) {
        nvic_iser_[(word_addr - 0xE000'E180U) >> 2U] &= ~value;
    } else if (word_addr >= 0xE000'E200U && word_addr < 0xE000'E220U) {
        nvic_ispr_[(word_addr - 0xE000'E200U) >> 2U] |= value;
    } else if (word_addr >= 0xE000'E280U && word_addr < 0xE000'E2A0U) {
        nvic_ispr_[(word_addr - 0xE000'E280U) >> 2U] &= ~value;
    } else if (word_addr >= 0xE000'E400U && word_addr < 0xE000'E4F0U) {
        const uint32_t idx = word_addr - 0xE000'E400U;
        for (uint8_t i = 0; i < 4U && idx + i < nvic_ipr_.size(); ++i) {
            nvic_ipr_[idx + i] = static_cast<uint8_t>((value >> (8U * i)) & 0xFFU);
        }
    } else if (word_addr == 0xE000'ED04U) {
        if (value & (1U << 28U)) pendsv_pending_ = true;
        if (value & (1U << 27U)) pendsv_pending_ = false;
        if (value & (1U << 26U)) systick_pending_ = true;
        if (value & (1U << 25U)) systick_pending_ = false;
    } else if (word_addr == 0xE000'ED08U) {
        vtor_ = value & ~0x7FU;
    } else if (word_addr == 0xE000'ED0CU) {
        if ((value >> 16U) == 0x05FAU) {
            aircr_prigroup_ = (value >> 8U) & 0x7U;
            if ((value & 0x04U) != 0U) {
                break_run();
                if (sysreset_cb_) {
                    sysreset_cb_();
                }
            }
        }
    } else if (word_addr >= 0xE000'ED18U && word_addr < 0xE000'ED24U) {
        const uint32_t idx = word_addr - 0xE000'ED18U;
        for (uint8_t i = 0; i < 4U && idx + i < shpr_.size(); ++i) {
            shpr_[idx + i] = static_cast<uint8_t>((value >> (8U * i)) & 0xFFU);
        }
    } else if (word_addr == 0xE000'ED88U) {
        cpacr_ = value;
    } else if (word_addr == 0xE000'EF34U) {
        fpccr_ = value;
    }
}

void CortexM4Core::ppb_write(uint32_t abs_addr, uint8_t size, uint32_t value) {
    const uint32_t word_addr = abs_addr & ~3U;
    if (size == 4U && (abs_addr & 3U) == 0U) {
        ppb_write_word(word_addr, value);
        return;
    }
    // Byte/halfword PPB accesses (e.g. NVIC_IPR, SHPR, ICSR PendSV bits).
    if (word_addr >= 0xE000'E400U && word_addr < 0xE000'E4F0U) {
        const uint32_t idx = abs_addr - 0xE000'E400U;
        for (uint8_t i = 0; i < size && idx + i < nvic_ipr_.size(); ++i) {
            nvic_ipr_[idx + i] = static_cast<uint8_t>((value >> (8U * i)) & 0xFFU);
        }
        return;
    }
    if (word_addr >= 0xE000'ED18U && word_addr < 0xE000'ED24U) {
        const uint32_t idx = abs_addr - 0xE000'ED18U;
        for (uint8_t i = 0; i < size && idx + i < shpr_.size(); ++i) {
            shpr_[idx + i] = static_cast<uint8_t>((value >> (8U * i)) & 0xFFU);
        }
        return;
    }
    const uint32_t byte_off = abs_addr & 3U;
    const uint32_t shift = byte_off * 8U;
    const uint32_t field_mask = (size == 1U) ? (0xFFU << shift) : (0xFFFFU << shift);
    uint32_t merged = (word_addr == 0xE000'ED04U) ? 0U : ppb_read_word(word_addr, false);
    merged = (merged & ~field_mask) | ((value << shift) & field_mask);
    ppb_write_word(word_addr, merged);
}

uint32_t CortexM4Core::read_bus(uint32_t addr, uint8_t size) {
    // SRAM (fast path)
    if (addr >= SRAM_BASE && sram_size_ >= size && addr <= SRAM_BASE + sram_size_ - size) {
        const uint32_t off = addr - SRAM_BASE;
        if (size == 4U) return read_le<uint32_t>(sram_data_.data() + off);
        if (size == 2U) return read_le<uint16_t>(sram_data_.data() + off);
        return sram_data_[off];
    }
    // Flash (fast path)
    if (addr >= FLASH_BASE && flash_size_ >= size && addr <= FLASH_BASE + flash_size_ - size) {
        const uint32_t off = addr - FLASH_BASE;
        if (size == 4U) return read_le<uint32_t>(flash_data_.data() + off);
        if (size == 2U) return read_le<uint16_t>(flash_data_.data() + off);
        return flash_data_[off];
    }
    // External SDRAM (e.g. 0xC0000000, 8 MB)
    if (sdram_backing_ != nullptr && sdram_size_ >= size &&
        addr >= sdram_base_ && addr <= sdram_base_ + sdram_size_ - size) {
        const uint32_t off = addr - sdram_base_;
        if (size == 4U) return read_le<uint32_t>(sdram_backing_->data() + off);
        if (size == 2U) return read_le<uint16_t>(sdram_backing_->data() + off);
        return (*sdram_backing_)[off];
    }
    // External NOR Flash (e.g. 0x60000000, 2 MB)
    if (nor_backing_ != nullptr && nor_size_ >= size &&
        addr >= nor_base_ && addr <= nor_base_ + nor_size_ - size) {
        const uint32_t off = addr - nor_base_;
        if (size == 4U) return read_le<uint32_t>(nor_backing_->data() + off);
        if (size == 2U) return read_le<uint16_t>(nor_backing_->data() + off);
        return (*nor_backing_)[off];
    }
    // Boot alias at 0x00000000
    if (flash_size_ >= size && addr <= flash_size_ - size) {
        if (size == 4U) return read_le<uint32_t>(flash_data_.data() + addr);
        if (size == 2U) return read_le<uint16_t>(flash_data_.data() + addr);
        return flash_data_[addr];
    }
    // Peripherals & extended MMIO windows (AHB2 GPIO, OTG_FS, FMC)
    if (const MmioRegion* hit = lookup_mmio(addr)) {
        return hit->dev->read(addr - hit->base, size);
    }
    if (addr >= PERIPH_BASE && addr < PERIPH_BASE + PERIPH_SIZE) {
        return 0U;
    }
    // PPB
    if (addr >= PPB_BASE && addr < PPB_BASE + PPB_SIZE) {
        return ppb_read(addr, size);
    }
    // System info / option bytes
    if (size > 0U && size <= 4U && addr >= SYSINFO_BASE && addr <= SYSINFO_BASE + SYSINFO_SIZE - size) {
        const uint32_t off = addr - SYSINFO_BASE;
        if (size == 4U) return read_le<uint32_t>(sysinfo_data_.data() + off);
        if (size == 2U) return read_le<uint16_t>(sysinfo_data_.data() + off);
        return sysinfo_data_[off];
    }
    // SRAM bit-band alias
    if (addr >= SRAM_BB_BASE && addr < SRAM_BB_BASE + BB_SIZE) {
        const uint32_t off = addr - SRAM_BB_BASE;
        const uint32_t byte_off = off >> 5U;
        const uint32_t bit = (off >> 2U) & 7U;
        if (byte_off >= sram_size_) return 0U;
        return (sram_data_[byte_off] >> bit) & 1U;
    }
    // Peripheral bit-band alias
    if (addr >= PERIPH_BB_BASE && addr < PERIPH_BB_BASE + BB_SIZE) {
        const uint32_t off = addr - PERIPH_BB_BASE;
        const uint32_t byte_off = off >> 5U;
        const uint32_t bit = (off >> 2U) & 7U;
        const uint32_t word_addr = PERIPH_BASE + (byte_off & ~3U);
        const uint32_t bit_in_word = ((byte_off & 3U) * 8U) + bit;
        if (const MmioRegion* hit = lookup_mmio(word_addr)) {
            return (hit->dev->read(word_addr - hit->base, 4U) >> bit_in_word) & 1U;
        }
        return 0U;
    }

    std::ostringstream oss;
    oss << "Unmapped memory read addr=0x" << std::hex << addr << " size=" << std::dec << int(size)
        << " PC=0x" << std::hex << r_[15];
    fault(oss.str());
    return 0U;
}

void CortexM4Core::write_bus(uint32_t addr, uint8_t size, uint32_t value) {
    // SRAM (fast path)
    if (addr >= SRAM_BASE && sram_size_ >= size && addr <= SRAM_BASE + sram_size_ - size) {
        const uint32_t off = addr - SRAM_BASE;
        if (size == 4U) { write_le<uint32_t>(sram_data_.data() + off, value); return; }
        if (size == 2U) { write_le<uint16_t>(sram_data_.data() + off, static_cast<uint16_t>(value)); return; }
        sram_data_[off] = static_cast<uint8_t>(value);
        return;
    }
    // External SDRAM
    if (sdram_backing_ != nullptr && sdram_size_ >= size &&
        addr >= sdram_base_ && addr <= sdram_base_ + sdram_size_ - size) {
        const uint32_t off = addr - sdram_base_;
        if (size == 4U) { write_le<uint32_t>(sdram_backing_->data() + off, value); return; }
        if (size == 2U) { write_le<uint16_t>(sdram_backing_->data() + off, static_cast<uint16_t>(value)); return; }
        (*sdram_backing_)[off] = static_cast<uint8_t>(value);
        return;
    }
    // Flash write callback / ignored alias
    if (addr >= FLASH_BASE && flash_size_ >= size && addr <= FLASH_BASE + flash_size_ - size) {
        if (flash_write_cb_) {
            flash_write_cb_(addr, size, mask_size(value, size));
        }
        return;
    }
    if (nor_backing_ != nullptr && nor_size_ >= size &&
        addr >= nor_base_ && addr <= nor_base_ + nor_size_ - size) {
        return;  // Parallel NOR writes are handled via HLE HAL_NOR hooks
    }
    if (flash_size_ >= size && addr <= flash_size_ - size) {
        return;
    }
    // Peripherals & extended MMIO windows
    if (const MmioRegion* hit = lookup_mmio(addr)) {
        hit->dev->write(addr - hit->base, size, mask_size(value, size));
        return;
    }
    if (addr >= PERIPH_BASE && addr < PERIPH_BASE + PERIPH_SIZE) {
        return;
    }
    // PPB
    if (addr >= PPB_BASE && addr < PPB_BASE + PPB_SIZE) {
        ppb_write(addr, size, mask_size(value, size));
        return;
    }
    // SRAM bit-band alias
    if (addr >= SRAM_BB_BASE && addr < SRAM_BB_BASE + BB_SIZE) {
        const uint32_t off = addr - SRAM_BB_BASE;
        const uint32_t byte_off = off >> 5U;
        const uint32_t bit = (off >> 2U) & 7U;
        if (byte_off >= sram_size_) return;
        const uint8_t mask = static_cast<uint8_t>(1U << bit);
        if (value & 1U) sram_data_[byte_off] |= mask;
        else sram_data_[byte_off] &= static_cast<uint8_t>(~mask);
        return;
    }
    // Peripheral bit-band alias (routes via MmioDevice::write_bit for TIMx->SR rc_w0 safety)
    if (addr >= PERIPH_BB_BASE && addr < PERIPH_BB_BASE + BB_SIZE) {
        const uint32_t off = addr - PERIPH_BB_BASE;
        const uint32_t byte_off = off >> 5U;
        const uint32_t bit = (off >> 2U) & 7U;
        const uint32_t word_addr = PERIPH_BASE + (byte_off & ~3U);
        const uint32_t bit_in_word = ((byte_off & 3U) * 8U) + bit;
        if (const MmioRegion* hit = lookup_mmio(word_addr)) {
            hit->dev->write_bit(
                word_addr - hit->base,
                static_cast<uint8_t>(bit_in_word),
                static_cast<uint8_t>(value & 1U));
        }
        return;
    }
    if (addr >= SYSINFO_BASE && addr < SYSINFO_BASE + SYSINFO_SIZE) {
        return;
    }

    std::ostringstream oss;
    oss << "Unmapped memory write addr=0x" << std::hex << addr << " size=" << std::dec << int(size)
        << " val=0x" << std::hex << value << " PC=0x" << std::hex << r_[15];
    fault(oss.str());
}

uint8_t CortexM4Core::mem_read8(uint32_t addr) { return static_cast<uint8_t>(read_bus(addr, 1U)); }
uint16_t CortexM4Core::mem_read16(uint32_t addr) { return static_cast<uint16_t>(read_bus(addr, 2U)); }
uint32_t CortexM4Core::mem_read32(uint32_t addr) { return read_bus(addr, 4U); }
void CortexM4Core::mem_write8(uint32_t addr, uint8_t value) { write_bus(addr, 1U, value); }
void CortexM4Core::mem_write16(uint32_t addr, uint16_t value) { write_bus(addr, 2U, value); }
void CortexM4Core::mem_write32(uint32_t addr, uint32_t value) { write_bus(addr, 4U, value); }

void CortexM4Core::mem_read_into(uint32_t addr, uint8_t* dst, size_t len) {
    if (len == 0U || dst == nullptr) return;
    if (addr >= SRAM_BASE && addr <= SRAM_BASE + sram_size_ && len <= static_cast<size_t>(SRAM_BASE + sram_size_ - addr)) {
        std::memcpy(dst, sram_data_.data() + (addr - SRAM_BASE), len);
        return;
    }
    if (sdram_backing_ != nullptr && addr >= sdram_base_ && addr <= sdram_base_ + sdram_size_ &&
        len <= static_cast<size_t>(sdram_base_ + sdram_size_ - addr)) {
        std::memcpy(dst, sdram_backing_->data() + (addr - sdram_base_), len);
        return;
    }
    if (nor_backing_ != nullptr && addr >= nor_base_ && addr <= nor_base_ + nor_size_ &&
        len <= static_cast<size_t>(nor_base_ + nor_size_ - addr)) {
        std::memcpy(dst, nor_backing_->data() + (addr - nor_base_), len);
        return;
    }
    if (addr >= FLASH_BASE && addr <= FLASH_BASE + flash_size_ && len <= static_cast<size_t>(FLASH_BASE + flash_size_ - addr)) {
        std::memcpy(dst, flash_data_.data() + (addr - FLASH_BASE), len);
        return;
    }
    for (size_t i = 0; i < len; ++i) {
        dst[i] = mem_read8(addr + static_cast<uint32_t>(i));
    }
}

std::vector<uint8_t> CortexM4Core::mem_read_bytes(uint32_t addr, size_t len) {
    std::vector<uint8_t> out(len);
    mem_read_into(addr, out.data(), len);
    return out;
}

void CortexM4Core::mem_write_bytes(uint32_t addr, const uint8_t* data, size_t len) {
    if (len == 0U || data == nullptr) return;
    if (addr >= SRAM_BASE && addr <= SRAM_BASE + sram_size_ && len <= static_cast<size_t>(SRAM_BASE + sram_size_ - addr)) {
        std::memcpy(sram_data_.data() + (addr - SRAM_BASE), data, len);
        return;
    }
    if (sdram_backing_ != nullptr && addr >= sdram_base_ && addr <= sdram_base_ + sdram_size_ &&
        len <= static_cast<size_t>(sdram_base_ + sdram_size_ - addr)) {
        std::memcpy(sdram_backing_->data() + (addr - sdram_base_), data, len);
        return;
    }
    for (size_t i = 0; i < len; ++i) {
        mem_write8(addr + static_cast<uint32_t>(i), data[i]);
    }
}

// --- SysTick & Schedulers ---

uint64_t CortexM4Core::systick_period_cycles() const noexcept {
    if ((systick_ctrl_ & 1U) == 0U || systick_load_ == 0U) {
        return 0ULL;
    }
    const uint64_t mult = (systick_ctrl_ & 4U) ? 1ULL : 8ULL;
    return static_cast<uint64_t>(systick_load_ + 1U) * mult;
}

void CortexM4Core::advance_systick(uint64_t delta_cycles) {
    const uint64_t period = systick_period_cycles();
    if (period == 0ULL) {
        systick_val_ = 0U;
        return;
    }
    systick_accum_cycles_ += delta_cycles;
    while (systick_accum_cycles_ >= period) {
        systick_accum_cycles_ -= period;
        systick_ctrl_ |= (1U << 16U);
        if (systick_ctrl_ & 2U) {
            systick_pending_ = true;
            stats_.systick_count += 1;
        }
    }
    const uint64_t rem = period - systick_accum_cycles_;
    const uint64_t mult = (systick_ctrl_ & 4U) ? 1ULL : 8ULL;
    const uint64_t q = rem / mult;
    systick_val_ = (q > 0ULL) ? static_cast<uint32_t>(q - 1ULL) : 0U;
}

uint64_t CortexM4Core::step_cycles(uint64_t cycles, uint32_t max_slice) {
    uint64_t remaining = cycles;
    uint64_t executed_total = 0ULL;
    stop_requested_ = false;

    while (remaining > 0ULL && !stop_requested_ && stats_.faults.empty()) {
        if (auto pending = next_pending_exception()) {
            if (pending->first == 15U && hle_systick_fn_ != nullptr) {
                const uint32_t cyc = hle_systick_fn_(*this, hle_systick_ctx_);
                if (cyc > 0U) {
                    systick_pending_ = false;
                    stats_.irq_entries += 1;
                    stats_.total_cycles += cyc;
                    executed_total += cyc;
                    remaining = (remaining > cyc) ? (remaining - cyc) : 0ULL;
                    advance_systick(cyc);
                    for (const auto& obs : tick_observers_) {
                        obs(cyc);
                    }
                    continue;
                }
            }
            enter_exception(pending->first, pending->second);
        }

        uint32_t slice_len = static_cast<uint32_t>(std::min<uint64_t>(remaining, max_slice));
        const uint64_t period = systick_period_cycles();
        if (period > 0ULL) {
            const uint64_t until_systick = (period > systick_accum_cycles_) ? (period - systick_accum_cycles_) : 1ULL;
            if (until_systick < slice_len) {
                slice_len = static_cast<uint32_t>(until_systick);
            }
        }

        stopped_early_ = false;
        halted_wfi_ = false;
        trap_hit_ = false;
        uint32_t slice_insns = 0U;
        const uint32_t executed = exec_slice(slice_len, &slice_insns);
        stats_.slice_count += 1;
        stats_.total_insns += slice_insns;

        if (!stats_.faults.empty()) {
            break;
        }
        if (stop_requested_ && !stopped_early_ && !halted_wfi_) {
            break;
        }

        const uint32_t elapsed = halted_wfi_ ? slice_len : std::max<uint32_t>(1U, executed);
        if (stopped_early_ || halted_wfi_) {
            stop_requested_ = false;
        }

        stats_.total_cycles += elapsed;
        executed_total += elapsed;
        remaining = (remaining > elapsed) ? (remaining - elapsed) : 0ULL;

        advance_systick(elapsed);
        for (const auto& obs : tick_observers_) {
            obs(elapsed);
        }
    }
    return executed_total;
}

uint64_t CortexM4Core::step_us(double us) {
    const double cyc_d = us * (static_cast<double>(cpu_freq_hz_) / 1'000'000.0);
    const uint64_t cycles = static_cast<uint64_t>(std::max<long long>(1LL, std::llround(cyc_d)));
    return step_cycles(cycles);
}

uint64_t CortexM4Core::step_ms(double ms) {
    return step_us(ms * 1000.0);
}

bool CortexM4Core::try_run_hle_at_pc(uint32_t& out_cycles) {
    if (hle_shortcuts_.empty() || it_state_ != 0U) {
        return false;
    }
    const uint32_t pc_cur = r_[15] & ~1U;
    for (const auto& h : hle_shortcuts_) {
        if (h.addr == pc_cur && h.fn != nullptr) {
            const uint32_t cyc = h.fn(*this, h.ctx);
            if (cyc > 0U) {
                out_cycles = cyc;
                return true;
            }
            return false;
        }
    }
    return false;
}

bool CortexM4Core::run_hooks_at_addr(uint32_t pc_cur) {
    if (!suppress_traps_ && pc_cur == active_stop_pc_) {
        stopped_early_ = false;
        halted_wfi_ = false;
        stop_requested_ = true;
        trap_hit_ = true;
        return true;
    }
    if (code_hooks_.empty()) {
        return false;
    }
    for (const auto& h : code_hooks_) {
        if (h.addr == pc_cur) {
            if (h.is_trap) {
                if (suppress_traps_) continue;
                stats_.traps.emplace_back(pc_cur, h.label);
                if (h.stop) {
                    stopped_early_ = false;
                    halted_wfi_ = false;
                    stop_requested_ = true;
                    trap_hit_ = true;
                    return true;
                }
            } else if (h.cb) {
                h.cb(pc_cur);
            }
        }
    }
    return false;
}

bool CortexM4Core::run_until_pc(uint32_t target_pc, uint32_t max_insns) {
    const uint32_t target = target_pc & ~1U;
    uint64_t remaining_budget = max_insns;

    // If already positioned right on `target`, step one instruction off it with traps suppressed.
    if ((r_[15] & ~1U) == target && remaining_budget > 0ULL && stats_.faults.empty()) {
        suppress_traps_ = true;
        stop_requested_ = false;
        stopped_early_ = false;
        halted_wfi_ = false;
        trap_hit_ = false;
        for (const auto& h : code_hooks_) {
            if (h.addr == target && !h.is_trap && h.cb) {
                h.cb(target);
            }
        }
        uint32_t cyc = 1U;
        if (!try_run_hle_at_pc(cyc)) {
            step_one();
            cyc = 1U;
        }
        suppress_traps_ = false;
        remaining_budget -= 1ULL;
        stats_.total_insns += 1ULL;
        stats_.total_cycles += cyc;
        if ((r_[15] & ~1U) == target && stats_.faults.empty()) {
            return true;
        }
    }

    struct StopTargetGuard {
        CortexM4Core& core;
        uint32_t prev_stop = UINT32_MAX;
        uint32_t patched_idx = UINT32_MAX;
        DecodedInsn saved_dec{};

        StopTargetGuard(CortexM4Core& c, uint32_t tgt) noexcept
            : core(c), prev_stop(c.active_stop_pc_) {
            c.active_stop_pc_ = tgt;
            if (tgt >= FLASH_BASE && c.flash_size_ >= 2U && tgt <= FLASH_BASE + c.flash_size_ - 2U) {
                const uint32_t idx = (tgt - FLASH_BASE) >> 1U;
                if (idx < c.decoded_flash_.size() &&
                    c.decoded_flash_[idx].op != DecOp::INVALID &&
                    c.decoded_flash_[idx].op != DecOp::HLE_SHORTCUT &&
                    c.decoded_flash_[idx].op != DecOp::STOP_TARGET) {
                    patched_idx = idx;
                    saved_dec = c.decoded_flash_[idx];
                    c.decoded_flash_[idx].op = DecOp::STOP_TARGET;
                }
            }
        }

        ~StopTargetGuard() noexcept {
            if (patched_idx != UINT32_MAX) {
                core.decoded_flash_[patched_idx] = saved_dec;
            }
            core.active_stop_pc_ = prev_stop;
        }
    } guard(*this, target);

    if (max_insns <= 200U) {
        while (remaining_budget > 0ULL && stats_.faults.empty()) {
            const uint32_t pc_cur = r_[15] & ~1U;
            if (pc_cur == target) {
                return true;
            }
            if (run_hooks_at_addr(pc_cur)) {
                return (r_[15] & ~1U) == target && stats_.faults.empty();
            }
            uint32_t hle_cyc = 1U;
            if (!try_run_hle_at_pc(hle_cyc)) {
                step_one();
                hle_cyc = 1U;
            }
            remaining_budget -= 1ULL;
            stats_.total_insns += 1ULL;
            stats_.total_cycles += hle_cyc;
        }
        return (r_[15] & ~1U) == target && stats_.faults.empty();
    }

    // Scale cycle chunk to insn budget (~2x max) while monitoring stops cleanly.
    uint64_t cyc_budget = static_cast<uint64_t>(remaining_budget) * 2ULL;
    while (cyc_budget > 0ULL && stats_.faults.empty()) {
        stop_requested_ = false;
        stopped_early_ = false;
        halted_wfi_ = false;
        trap_hit_ = false;
        const uint32_t pc_cur = r_[15] & ~1U;
        if (it_state_ != 0U || pc_cur < FLASH_BASE || pc_cur >= FLASH_BASE + flash_size_) {
            if (pc_cur == target) {
                return stats_.faults.empty();
            }
            if (run_hooks_at_addr(pc_cur)) {
                if (trap_hit_ && (r_[15] & ~1U) == target) {
                    return stats_.faults.empty();
                }
                break;
            }
            step_one();
            stats_.total_insns += 1ULL;
            stats_.total_cycles += 1ULL;
            cyc_budget -= 1ULL;
            if ((r_[15] & ~1U) == target) {
                return stats_.faults.empty();
            }
            continue;
        }
        const uint32_t chunk = static_cast<uint32_t>(std::min<uint64_t>(cyc_budget, 100'000U));
        uint32_t slice_insns = 0U;
        const uint32_t elapsed = std::max<uint32_t>(1U, exec_slice(chunk, &slice_insns));
        stats_.total_insns += slice_insns;
        stats_.total_cycles += elapsed;
        cyc_budget = (cyc_budget > elapsed) ? (cyc_budget - elapsed) : 0ULL;

        if (trap_hit_ && (r_[15] & ~1U) == target) {
            return stats_.faults.empty();
        }
        if (halted_wfi_ || (stop_requested_ && !stopped_early_)) {
            break;
        }
    }
    return (r_[15] & ~1U) == target && stats_.faults.empty();
}

bool CortexM4Core::invoke_exception_sync(uint32_t exc_num, uint32_t max_insns) {
    if (!stats_.faults.empty()) {
        return false;
    }
    if ((primask_ & 1U) != 0U || (faultmask_ & 1U) != 0U) {
        return true;
    }
    const int cur_prio = (basepri_ != 0U)
                             ? std::min<int>(current_exec_priority(), static_cast<int>(basepri_))
                             : current_exec_priority();
    if (exc_priority(exc_num) >= cur_prio) {
        return true;
    }

    const size_t entry_depth = active_exc_stack_.size();
    stop_requested_ = false;
    stopped_early_ = false;
    halted_wfi_ = false;
    trap_hit_ = false;
    enter_exception(exc_num, exc_priority(exc_num));

    suppress_traps_ = true;
    uint64_t cyc_budget = static_cast<uint64_t>(max_insns) * 2ULL;
    while (active_exc_stack_.size() > entry_depth && cyc_budget > 0ULL && stats_.faults.empty()) {
        stop_requested_ = false;
        stopped_early_ = false;
        halted_wfi_ = false;
        if (it_state_ != 0U || r_[15] < FLASH_BASE || r_[15] >= FLASH_BASE + flash_size_) {
            step_one();
            stats_.total_insns += 1ULL;
            stats_.total_cycles += 1ULL;
            cyc_budget -= 1ULL;
            continue;
        }
        const uint32_t chunk = static_cast<uint32_t>(std::min<uint64_t>(cyc_budget, 100'000U));
        uint32_t slice_insns = 0U;
        const uint32_t elapsed = std::max<uint32_t>(1U, exec_slice(chunk, &slice_insns));
        stats_.total_insns += slice_insns;
        stats_.total_cycles += elapsed;
        cyc_budget = (cyc_budget > elapsed) ? (cyc_budget - elapsed) : 0ULL;
        if (halted_wfi_) {
            break;
        }
    }
    suppress_traps_ = false;
    stop_requested_ = false;
    stopped_early_ = false;
    return active_exc_stack_.size() <= entry_depth && stats_.faults.empty();
}

// --- Instruction Execution ---

void CortexM4Core::fault(const std::string& msg) {
    stats_.faults.push_back(msg);
    stop_requested_ = true;
}

uint16_t CortexM4Core::fetch16(uint32_t addr) {
    if (addr >= FLASH_BASE && flash_size_ >= 2U && addr <= FLASH_BASE + flash_size_ - 2U) {
        return read_le<uint16_t>(flash_data_.data() + (addr - FLASH_BASE));
    }
    if (flash_size_ >= 2U && addr <= flash_size_ - 2U) {
        return read_le<uint16_t>(flash_data_.data() + addr);
    }
    if (addr >= SRAM_BASE && sram_size_ >= 2U && addr <= SRAM_BASE + sram_size_ - 2U) {
        return read_le<uint16_t>(sram_data_.data() + (addr - SRAM_BASE));
    }
    std::ostringstream oss;
    oss << "Instruction fetch out of executable memory at 0x" << std::hex << addr;
    fault(oss.str());
    return 0U;
}

bool CortexM4Core::eval_cond(uint8_t cond) const noexcept {
    switch (cond & 0xEU) {
        case 0x0U: return (cond & 1U) ? !z_ : z_;
        case 0x2U: return (cond & 1U) ? !c_ : c_;
        case 0x4U: return (cond & 1U) ? !n_ : n_;
        case 0x6U: return (cond & 1U) ? !v_ : v_;
        case 0x8U: return (cond & 1U) ? (!c_ || z_) : (c_ && !z_);
        case 0xAU: return (cond & 1U) ? (n_ != v_) : (n_ == v_);
        case 0xCU: return (cond & 1U) ? (z_ || (n_ != v_)) : (!z_ && (n_ == v_));
        default: return true;
    }
}

void CortexM4Core::branch_write_pc(uint32_t addr, uint32_t) {
    r_[15] = addr & ~1U;
}

void CortexM4Core::bx_write_pc(uint32_t target, uint32_t) {
    if ((target & 0xF000'0000U) == 0xF000'0000U && !active_exc_stack_.empty()) {
        exit_exception();
        stop_slice(24U);
        return;
    }
    r_[15] = target & ~1U;
}

void CortexM4Core::load_write_pc(uint32_t target, uint32_t insn_pc) {
    bx_write_pc(target, insn_pc);
}

void CortexM4Core::apply_hooks_to_decode_cache() {
    has_non_flash_hooks_ = false;
    const uint32_t halfwords = flash_size_ >> 1U;
    for (size_t i = 0U; i < hle_shortcuts_.size(); ++i) {
        const auto& h = hle_shortcuts_[i];
        if (h.addr >= FLASH_BASE && h.addr < FLASH_BASE + flash_size_ && i < 256U) {
            const uint32_t idx = (h.addr - FLASH_BASE) >> 1U;
            if (idx < halfwords) {
                decoded_flash_[idx].op = DecOp::HLE_SHORTCUT;
                decoded_flash_[idx].rd = static_cast<uint8_t>(i);
            }
        }
    }
    for (const auto& h : code_hooks_) {
        if (h.addr >= FLASH_BASE && h.addr < FLASH_BASE + flash_size_) {
            const uint32_t idx = (h.addr - FLASH_BASE) >> 1U;
            if (idx < halfwords) {
                decoded_flash_[idx].op = DecOp::INVALID;
            }
        } else {
            has_non_flash_hooks_ = true;
        }
    }
}

void CortexM4Core::predecode_flash() {
    const uint32_t halfwords = flash_size_ >> 1U;
    decoded_flash_.resize(halfwords + 4U);
    for (uint32_t idx = 0U; idx < halfwords; ++idx) {
        decoded_flash_[idx] = predecode_one(idx);
    }
    for (uint32_t pad = 0U; pad < 4U; ++pad) {
        decoded_flash_[halfwords + pad] = DecodedInsn{};
    }
    apply_hooks_to_decode_cache();
    flash_dirty_ = false;
}

CortexM4Core::DecodedInsn CortexM4Core::predecode_one(uint32_t idx) const noexcept {
    DecodedInsn d{};
    const uint32_t insn_pc = FLASH_BASE + (idx << 1U);
    const uint32_t pc_read = insn_pc + 4U;
    const uint32_t halfwords = flash_size_ >> 1U;
    const uint16_t hw1 = read_le<uint16_t>(flash_data_.data() + (idx << 1U));

    if (hw1 < 0xE800U) {
        const uint16_t top3 = hw1 >> 13U;
        if (top3 == 0U) {
            const uint16_t op = (hw1 >> 11U) & 3U;
            if (op != 3U) {
                const uint8_t imm5 = static_cast<uint8_t>((hw1 >> 6U) & 0x1FU);
                d.rn = static_cast<uint8_t>((hw1 >> 3U) & 7U);
                d.rd = static_cast<uint8_t>(hw1 & 7U);
                if (op == 0U) {
                    if (imm5 == 0U) {
                        d.op = DecOp::T16_MOV_REG_S;
                    } else {
                        d.op = DecOp::T16_LSL_IMM;
                        d.imm = imm5;
                    }
                } else if (op == 1U) {
                    d.op = DecOp::T16_LSR_IMM;
                    d.imm = (imm5 == 0U) ? 32U : imm5;
                } else {
                    d.op = DecOp::T16_ASR_IMM;
                    d.imm = (imm5 == 0U) ? 32U : imm5;
                }
                return d;
            }
            const uint16_t subop = (hw1 >> 9U) & 3U;
            d.rd = static_cast<uint8_t>(hw1 & 7U);
            d.rn = static_cast<uint8_t>((hw1 >> 3U) & 7U);
            d.rm = static_cast<uint8_t>((hw1 >> 6U) & 7U);
            d.imm = d.rm;
            if (subop == 0U) d.op = DecOp::T16_ADD_REG;
            else if (subop == 1U) d.op = DecOp::T16_SUB_REG;
            else if (subop == 2U) d.op = DecOp::T16_ADD_IMM3;
            else d.op = DecOp::T16_SUB_IMM3;
            return d;
        }
        if (top3 == 1U) {
            const uint16_t op = (hw1 >> 11U) & 3U;
            d.rd = static_cast<uint8_t>((hw1 >> 8U) & 7U);
            d.rn = d.rd;
            d.imm = hw1 & 0xFFU;
            if (op == 0U) d.op = DecOp::T16_MOV_IMM;
            else if (op == 1U) d.op = DecOp::T16_CMP_IMM;
            else if (op == 2U) d.op = DecOp::T16_ADD_IMM8;
            else d.op = DecOp::T16_SUB_IMM8;
            return d;
        }
        if (top3 == 2U) {
            if ((hw1 & 0xFC00U) == 0x4000U) {
                const uint16_t op = (hw1 >> 6U) & 0xFU;
                d.rm = static_cast<uint8_t>((hw1 >> 3U) & 7U);
                d.rd = static_cast<uint8_t>(hw1 & 7U);
                switch (op) {
                    case 0x0U: d.op = DecOp::T16_ALU_AND; return d;
                    case 0x1U: d.op = DecOp::T16_ALU_EOR; return d;
                    case 0x2U: d.op = DecOp::T16_ALU_LSL; return d;
                    case 0x3U: d.op = DecOp::T16_ALU_LSR; return d;
                    case 0x4U: d.op = DecOp::T16_ALU_ASR; return d;
                    case 0x5U: d.op = DecOp::T16_ALU_ADC; return d;
                    case 0x6U: d.op = DecOp::T16_ALU_SBC; return d;
                    case 0x8U: d.op = DecOp::T16_ALU_TST; return d;
                    case 0x9U: d.op = DecOp::T16_ALU_RSB0; return d;
                    case 0xAU: d.op = DecOp::T16_ALU_CMP; return d;
                    case 0xBU: d.op = DecOp::T16_ALU_CMN; return d;
                    case 0xCU: d.op = DecOp::T16_ALU_ORR; return d;
                    case 0xDU: d.op = DecOp::T16_ALU_MUL; return d;
                    case 0xEU: d.op = DecOp::T16_ALU_BIC; return d;
                    case 0xFU: d.op = DecOp::T16_ALU_MVN; return d;
                    default: return d;
                }
            }
            if ((hw1 & 0xFC00U) == 0x4400U) {
                const uint16_t op = (hw1 >> 8U) & 3U;
                if (op == 3U && (hw1 & 0x0080U) == 0U) {
                    const uint8_t rm = static_cast<uint8_t>((hw1 >> 3U) & 0xFU);
                    if (rm != 15U) {
                        d.op = DecOp::T16_BX;
                        d.rm = rm;
                    }
                    return d;
                }
                const uint8_t dn = static_cast<uint8_t>((hw1 >> 7U) & 1U);
                const uint8_t rd = static_cast<uint8_t>((dn << 3U) | (hw1 & 7U));
                const uint8_t rm = static_cast<uint8_t>((hw1 >> 3U) & 0xFU);
                if (rd != 15U && rm != 15U && op <= 2U) {
                    d.rd = rd;
                    d.rm = rm;
                    if (op == 0U) d.op = DecOp::T16_ADD_HI;
                    else if (op == 1U) d.op = DecOp::T16_CMP_HI;
                    else d.op = DecOp::T16_MOV_HI;
                }
                return d;
            }
            if ((hw1 & 0xF800U) == 0x4800U) {
                d.op = DecOp::T16_LDR_LIT;
                d.rd = static_cast<uint8_t>((hw1 >> 8U) & 7U);
                d.imm = (pc_read & ~3U) + ((hw1 & 0xFFU) << 2U);
                return d;
            }
            const uint16_t op = (hw1 >> 9U) & 7U;
            d.rm = static_cast<uint8_t>((hw1 >> 6U) & 7U);
            d.rn = static_cast<uint8_t>((hw1 >> 3U) & 7U);
            d.rd = static_cast<uint8_t>(hw1 & 7U);
            switch (op) {
                case 0U: d.op = DecOp::T16_STR_REG; break;
                case 1U: d.op = DecOp::T16_STRH_REG; break;
                case 2U: d.op = DecOp::T16_STRB_REG; break;
                case 3U: d.op = DecOp::T16_LDRSB_REG; break;
                case 4U: d.op = DecOp::T16_LDR_REG; break;
                case 5U: d.op = DecOp::T16_LDRH_REG; break;
                case 6U: d.op = DecOp::T16_LDRB_REG; break;
                case 7U: d.op = DecOp::T16_LDRSH_REG; break;
            }
            return d;
        }
        if (top3 == 3U || top3 == 4U) {
            d.rn = static_cast<uint8_t>((hw1 >> 3U) & 7U);
            d.rd = static_cast<uint8_t>(hw1 & 7U);
            const uint32_t imm5 = (hw1 >> 6U) & 0x1FU;
            const uint16_t sel = (hw1 >> 11U) & 0x1FU;
            switch (sel) {
                case 0b01100U: d.op = DecOp::T16_STR_IMM; d.imm = imm5 << 2U; break;
                case 0b01101U: d.op = DecOp::T16_LDR_IMM; d.imm = imm5 << 2U; break;
                case 0b01110U: d.op = DecOp::T16_STRB_IMM; d.imm = imm5; break;
                case 0b01111U: d.op = DecOp::T16_LDRB_IMM; d.imm = imm5; break;
                case 0b10000U: d.op = DecOp::T16_STRH_IMM; d.imm = imm5 << 1U; break;
                case 0b10001U: d.op = DecOp::T16_LDRH_IMM; d.imm = imm5 << 1U; break;
                case 0b10010U: d.op = DecOp::T16_STR_SP; d.rd = static_cast<uint8_t>((hw1 >> 8U) & 7U); d.imm = (hw1 & 0xFFU) << 2U; break;
                case 0b10011U: d.op = DecOp::T16_LDR_SP; d.rd = static_cast<uint8_t>((hw1 >> 8U) & 7U); d.imm = (hw1 & 0xFFU) << 2U; break;
            }
            return d;
        }
        if (top3 == 5U) {
            if ((hw1 & 0xF000U) == 0xA000U) {
                d.rd = static_cast<uint8_t>((hw1 >> 8U) & 7U);
                const uint32_t imm32 = (hw1 & 0xFFU) << 2U;
                if (hw1 & 0x0800U) {
                    d.op = DecOp::T16_ADD_SP_IMM;
                    d.imm = imm32;
                } else {
                    d.op = DecOp::T16_SET_IMM32;
                    d.imm = (pc_read & ~3U) + imm32;
                }
                return d;
            }
            if ((hw1 & 0xFF00U) == 0xB000U) {
                const int32_t imm = static_cast<int32_t>((hw1 & 0x7FU) << 2U);
                d.op = DecOp::T16_ADD_SP_SIGNED;
                d.imm = static_cast<uint32_t>((hw1 & 0x0080U) ? -imm : imm);
                return d;
            }
            if ((hw1 & 0xF500U) == 0xB100U) {
                const uint32_t i = (hw1 >> 9U) & 1U;
                const uint32_t imm5 = (hw1 >> 3U) & 0x1FU;
                const uint32_t target = pc_read + ((i << 6U) | (imm5 << 1U));
                if (target >= FLASH_BASE && target < FLASH_BASE + flash_size_ && (target & 1U) == 0U) {
                    d.op = (hw1 & 0x0800U) ? DecOp::T16_CBNZ : DecOp::T16_CBZ;
                    d.rn = static_cast<uint8_t>(hw1 & 7U);
                    d.imm = (target - FLASH_BASE) >> 1U;
                }
                return d;
            }
            if ((hw1 & 0xFF00U) == 0xB200U) {
                d.op = DecOp::T16_EXT;
                d.rm = static_cast<uint8_t>((hw1 >> 6U) & 3U);
                d.rn = static_cast<uint8_t>((hw1 >> 3U) & 7U);
                d.rd = static_cast<uint8_t>(hw1 & 7U);
                return d;
            }
            if ((hw1 & 0xFE00U) == 0xB400U) {
                const uint16_t mask = static_cast<uint16_t>((hw1 & 0xFFU) | ((hw1 & 0x0100U) ? (1U << 14U) : 0U));
                d.op = DecOp::T16_PUSH;
                d.rm = static_cast<uint8_t>(popcount16(mask) * 4);
                d.imm = mask;
                return d;
            }
            if ((hw1 & 0xFE00U) == 0xBC00U) {
                const uint16_t mask = static_cast<uint16_t>(hw1 & 0xFFU);
                const bool has_pc = (hw1 & 0x0100U) != 0U;
                d.op = has_pc ? DecOp::T16_POP_PC : DecOp::T16_POP_NOPC;
                d.rm = static_cast<uint8_t>(popcount16(mask) * 4);
                d.imm = mask;
                return d;
            }
            if (hw1 == 0xBF00U || hw1 == 0xBF10U || hw1 == 0xBF20U || hw1 == 0xBF40U) {
                d.op = DecOp::T16_NOP;
                return d;
            }
            return d;
        }
        if (top3 == 6U && (hw1 & 0xF000U) == 0xD000U) {
            const uint8_t cond = static_cast<uint8_t>((hw1 >> 8U) & 0xFU);
            if (cond < 0xEU) {
                const uint32_t target = pc_read + sign_extend(static_cast<uint32_t>(hw1 & 0xFFU) << 1U, 9U);
                if (target >= FLASH_BASE && target < FLASH_BASE + flash_size_ && (target & 1U) == 0U) {
                    d.op = DecOp::T16_B_COND;
                    d.rm = cond;
                    d.imm = (target - FLASH_BASE) >> 1U;
                }
            }
            return d;
        }
        if ((hw1 & 0xF800U) == 0xE000U) {
            const uint32_t target = pc_read + sign_extend(static_cast<uint32_t>(hw1 & 0x7FFU) << 1U, 12U);
            if (target >= FLASH_BASE && target < FLASH_BASE + flash_size_ && (target & 1U) == 0U) {
                d.op = DecOp::T16_B;
                d.imm = (target - FLASH_BASE) >> 1U;
            }
            return d;
        }
        return d;
    }

    if (idx + 1U >= halfwords) {
        return d;
    }
    const uint16_t hw2 = read_le<uint16_t>(flash_data_.data() + ((idx + 1U) << 1U));
    const uint16_t op1 = (hw1 >> 11U) & 3U;

    if (op1 == 1U) {
        if (hw1 == 0xE92DU && (hw2 & 0xA000U) == 0U) {
            d.op = DecOp::T32_PUSH;
            d.rm = static_cast<uint8_t>(popcount16(hw2) * 4);
            d.imm = hw2;
            return d;
        }
        if (hw1 == 0xE8BDU && (hw2 & 0x2000U) == 0U) {
            const uint16_t mask = static_cast<uint16_t>(hw2 & 0x7FFFU);
            const bool has_pc = (hw2 & 0x8000U) != 0U;
            d.op = has_pc ? DecOp::T32_POP_PC : DecOp::T32_POP_NOPC;
            d.rm = static_cast<uint8_t>(popcount16(mask) * 4);
            d.imm = mask;
            return d;
        }
        if ((hw1 & 0xFE00U) == 0xE800U) {
            const bool p_bit = (hw1 & 0x0100U) != 0U;
            const bool u_bit = (hw1 & 0x0080U) != 0U;
            const bool bit6 = (hw1 & 0x0040U) != 0U;
            const bool w_bit = (hw1 & 0x0020U) != 0U;
            const bool l_bit = (hw1 & 0x0010U) != 0U;
            const uint8_t rn = static_cast<uint8_t>(hw1 & 0xFU);
            const uint8_t rt = static_cast<uint8_t>((hw2 >> 12U) & 0xFU);
            const uint8_t rt2 = static_cast<uint8_t>((hw2 >> 8U) & 0xFU);
            if (bit6 && p_bit && !w_bit && rn != 15U && rt != 15U && rt2 != 15U) {
                const uint32_t imm32 = static_cast<uint32_t>(hw2 & 0xFFU) << 2U;
                d.op = l_bit ? DecOp::T32_LDRD_IMM : DecOp::T32_STRD_IMM;
                d.rd = rt;
                d.rn = rn;
                d.rm = rt2;
                d.imm = u_bit ? imm32 : (0U - imm32);
                return d;
            }
        }
        if ((hw1 & 0xFE00U) == 0xEA00U) {
            const uint8_t op = static_cast<uint8_t>((hw1 >> 5U) & 0xFU);
            const bool S = (hw1 & 0x0010U) != 0U;
            const uint8_t rn = static_cast<uint8_t>(hw1 & 0xFU);
            const uint8_t rd = static_cast<uint8_t>((hw2 >> 8U) & 0xFU);
            const uint8_t rm = static_cast<uint8_t>(hw2 & 0xFU);
            const bool valid_op = (op == 0U || op == 1U || op == 2U || op == 3U || op == 4U ||
                                   op == 8U || op == 10U || op == 11U || op == 13U || op == 14U);
            const bool valid_rn = (rn != 15U || op == 2U || op == 3U);
            const bool valid_rd = (rd != 15U || S);
            if (valid_op && valid_rn && valid_rd && rm != 15U) {
                const uint8_t imm3 = static_cast<uint8_t>((hw2 >> 12U) & 7U);
                const uint8_t imm2 = static_cast<uint8_t>((hw2 >> 6U) & 3U);
                const uint8_t stype_raw = static_cast<uint8_t>((hw2 >> 4U) & 3U);
                uint8_t stype = 0U, shift_n = 0U;
                decode_imm_shift(stype_raw, static_cast<uint8_t>((imm3 << 2U) | imm2), stype, shift_n);
                d.op = DecOp::T32_DP_SHIFT;
                d.rd = rd;
                d.rn = rn;
                d.rm = rm;
                d.imm = static_cast<uint32_t>(op) |
                        (S ? 0x10U : 0U) |
                        (static_cast<uint32_t>(stype) << 5U) |
                        (static_cast<uint32_t>(shift_n) << 8U);
            }
            return d;
        }
        return d;
    }

    if (op1 == 2U) {
        if ((hw2 & 0x8000U) == 0U) {
            const uint32_t i = (hw1 >> 10U) & 1U;
            const uint32_t imm3 = (hw2 >> 12U) & 7U;
            const uint32_t imm8 = hw2 & 0xFFU;
            const uint8_t rn = static_cast<uint8_t>(hw1 & 0xFU);
            const uint8_t rd = static_cast<uint8_t>((hw2 >> 8U) & 0xFU);
            if ((hw1 & 0x0200U) == 0U) {
                const uint8_t op = static_cast<uint8_t>((hw1 >> 5U) & 0xFU);
                const bool S = (hw1 & 0x0010U) != 0U;
                const uint32_t imm12 = (i << 11U) | (imm3 << 8U) | imm8;
                const bool valid_op = (op == 0U || op == 1U || op == 2U || op == 3U || op == 4U ||
                                       op == 8U || op == 10U || op == 11U || op == 13U || op == 14U);
                const bool valid_rn = (rn != 15U || op == 2U || op == 3U);
                const bool valid_rd = (rd != 15U || S);
                if (valid_op && valid_rn && valid_rd) {
                    bool imm_c = false;
                    const uint32_t exp = thumb_expand_imm_c(imm12, false, imm_c);
                    const bool updates_c_rot = ((imm12 >> 10U) & 3U) != 0U;
                    d.op = DecOp::T32_MOD_IMM;
                    d.rd = rd;
                    d.rn = rn;
                    d.rm = static_cast<uint8_t>(op | (S ? 0x80U : 0U) | (updates_c_rot ? (0x40U | (imm_c ? 0x20U : 0U)) : 0U));
                    d.imm = exp;
                }
                return d;
            }
            const uint8_t op = static_cast<uint8_t>((hw1 >> 4U) & 0x1FU);
            const uint32_t imm12 = (i << 11U) | (imm3 << 8U) | imm8;
            if (op == 0x04U && rd != 15U) {
                d.op = DecOp::T32_MOD_IMM;
                d.rd = rd;
                d.rn = 15U;
                d.rm = 2U;
                d.imm = (static_cast<uint32_t>(rn) << 12U) | imm12;
                return d;
            }
            if (op == 0x0CU && rd != 15U) {
                d.op = DecOp::T32_MOVT;
                d.rd = rd;
                d.imm = ((static_cast<uint32_t>(rn) << 12U) | imm12) << 16U;
                return d;
            }
            if ((op == 0x00U || op == 0x0AU) && rn != 15U && rd != 15U) {
                d.op = DecOp::T32_ADDW_SUBW;
                d.rd = rd;
                d.rn = rn;
                d.rm = (op == 0x0AU) ? 1U : 0U;
                d.imm = imm12;
                return d;
            }
            if (op == 0x1CU && rn != 15U && rd != 15U) {
                const uint8_t imm5 = static_cast<uint8_t>((imm3 << 2U) | ((hw2 >> 6U) & 3U));
                const uint32_t width = (hw2 & 0x1FU) + 1U;
                const uint32_t mask = (width >= 32U) ? 0xFFFF'FFFFU : ((1U << width) - 1U);
                d.op = DecOp::T32_UBFX;
                d.rd = rd;
                d.rn = rn;
                d.rm = imm5;
                d.imm = mask;
                return d;
            }
            return d;
        }
        const uint32_t S = (hw1 >> 10U) & 1U;
        const uint32_t J1 = (hw2 >> 13U) & 1U;
        const uint32_t J2 = (hw2 >> 11U) & 1U;
        const uint32_t b_op = hw2 & 0xD000U;
        if (b_op == 0xD000U || b_op == 0x9000U) {
            const uint32_t I1 = (~(J1 ^ S)) & 1U;
            const uint32_t I2 = (~(J2 ^ S)) & 1U;
            const uint32_t imm25 = (S << 24U) | (I1 << 23U) | (I2 << 22U) |
                                   ((static_cast<uint32_t>(hw1) & 0x3FFU) << 12U) |
                                   ((static_cast<uint32_t>(hw2) & 0x7FFU) << 1U);
            const uint32_t target = pc_read + sign_extend(imm25, 25U);
            if (target >= FLASH_BASE && target < FLASH_BASE + flash_size_ && (target & 1U) == 0U) {
                d.op = (b_op == 0xD000U) ? DecOp::T32_BL : DecOp::T32_B;
                d.imm = (target - FLASH_BASE) >> 1U;
            }
            return d;
        }
        if (b_op == 0x8000U) {
            const uint8_t cond = static_cast<uint8_t>((hw1 >> 6U) & 0xFU);
            if (cond < 0xEU) {
                const uint32_t imm21 = (S << 20U) | (J2 << 19U) | (J1 << 18U) |
                                       ((static_cast<uint32_t>(hw1) & 0x3FU) << 12U) |
                                       ((static_cast<uint32_t>(hw2) & 0x7FFU) << 1U);
                const uint32_t target = pc_read + sign_extend(imm21, 21U);
                if (target >= FLASH_BASE && target < FLASH_BASE + flash_size_ && (target & 1U) == 0U) {
                    d.op = DecOp::T32_B_COND;
                    d.rm = cond;
                    d.imm = (target - FLASH_BASE) >> 1U;
                }
            }
            return d;
        }
    }

    if (op1 == 3U && (hw1 & 0xFE00U) == 0xF800U) {
        const uint8_t sz = static_cast<uint8_t>((hw1 >> 5U) & 3U);
        const bool is_load = (hw1 & 0x0010U) != 0U;
        const bool is_signed = (hw1 & 0x0100U) != 0U;
        const bool u_bit = (hw1 & 0x0080U) != 0U;
        const uint8_t rn = static_cast<uint8_t>(hw1 & 0xFU);
        const uint8_t rt = static_cast<uint8_t>((hw2 >> 12U) & 0xFU);
        if (rn == 15U && rt != 15U && is_load && sz == 2U && !is_signed) {
            const uint32_t base = pc_read & ~3U;
            const uint32_t imm12 = hw2 & 0xFFFU;
            d.op = DecOp::T32_LDR_LIT;
            d.rd = rt;
            d.imm = u_bit ? (base + imm12) : (base - imm12);
            return d;
        }
        if (rn != 15U && rt != 15U && u_bit) {
            d.rd = rt;
            d.rn = rn;
            d.rm = is_signed ? 1U : 0U;
            d.imm = hw2 & 0xFFFU;
            if (is_load) {
                if (sz == 2U && !is_signed) d.op = DecOp::T32_LDR_IMM12;
                else if (sz == 1U) d.op = DecOp::T32_LDRH_IMM12;
                else if (sz == 0U) d.op = DecOp::T32_LDRB_IMM12;
            } else if (!is_signed) {
                if (sz == 2U) d.op = DecOp::T32_STR_IMM12;
                else if (sz == 1U) d.op = DecOp::T32_STRH_IMM12;
                else if (sz == 0U) d.op = DecOp::T32_STRB_IMM12;
            }
        } else if (rn != 15U && rt != 15U && !u_bit && (hw2 & 0x0FC0U) == 0U) {
            const uint8_t rm = static_cast<uint8_t>(hw2 & 0xFU);
            if (rm != 15U) {
                const uint8_t sh = static_cast<uint8_t>((hw2 >> 4U) & 3U);
                d.rd = rt;
                d.rn = rn;
                d.rm = rm;
                d.imm = static_cast<uint32_t>(sh) | (is_signed ? 0x80U : 0U);
                if (is_load) {
                    if (sz == 2U && !is_signed) d.op = DecOp::T32_LDR_REG;
                    else if (sz == 1U) d.op = DecOp::T32_LDRH_REG;
                    else if (sz == 0U) d.op = DecOp::T32_LDRB_REG;
                } else if (!is_signed) {
                    if (sz == 2U) d.op = DecOp::T32_STR_REG;
                    else if (sz == 1U) d.op = DecOp::T32_STRH_REG;
                    else if (sz == 0U) d.op = DecOp::T32_STRB_REG;
                }
            }
        }
        return d;
    }

    if (op1 == 3U) {
        if ((hw1 & 0xFF80U) == 0xFA00U && (hw2 & 0xF0F0U) == 0xF080U) {
            const uint8_t op1_dp = static_cast<uint8_t>((hw1 >> 4U) & 7U);
            const uint8_t rn = static_cast<uint8_t>(hw1 & 0xFU);
            const uint8_t rd = static_cast<uint8_t>((hw2 >> 8U) & 0xFU);
            const uint8_t rm = static_cast<uint8_t>(hw2 & 0xFU);
            if (rd != 15U && rm != 15U && (op1_dp == 0U || op1_dp == 1U || op1_dp == 4U || op1_dp == 5U)) {
                d.op = DecOp::T32_EXT;
                d.rd = rd;
                d.rn = rn;
                d.rm = rm;
                d.imm = op1_dp;
            }
            return d;
        }
        const uint8_t rn = static_cast<uint8_t>(hw1 & 0xFU);
        const uint8_t rd = static_cast<uint8_t>((hw2 >> 8U) & 0xFU);
        const uint8_t rm = static_cast<uint8_t>(hw2 & 0xFU);
        if (rd != 15U && rn != 15U && rm != 15U) {
            if ((hw1 & 0xFFF0U) == 0xFB00U && (hw2 & 0xF0F0U) == 0xF000U) {
                d.op = DecOp::T32_MULDIV;
                d.rd = rd;
                d.rn = rn;
                d.rm = rm;
                d.imm = 0U;
                return d;
            }
            if ((hw1 & 0xFFF0U) == 0xFB90U && (hw2 & 0xF0F0U) == 0xF0F0U) {
                d.op = DecOp::T32_MULDIV;
                d.rd = rd;
                d.rn = rn;
                d.rm = rm;
                d.imm = 1U;
                return d;
            }
            if ((hw1 & 0xFFF0U) == 0xFBB0U && (hw2 & 0xF0F0U) == 0xF0F0U) {
                d.op = DecOp::T32_MULDIV;
                d.rd = rd;
                d.rn = rn;
                d.rm = rm;
                d.imm = 2U;
                return d;
            }
        }
        return d;
    }

    return d;
}

uint32_t CortexM4Core::exec_slice(uint32_t max_insns, uint32_t* out_insns) {
    const int32_t budget = static_cast<int32_t>(std::min<uint32_t>(max_insns, 0x3FFF'FFFFU));
    int32_t rem = budget;
    int32_t abort_adjust = 0;
    uint32_t insns_executed = 0U;
    auto consumed_cycles = [&]() noexcept -> uint32_t {
        if (out_insns != nullptr) *out_insns = insns_executed;
        const int32_t used = budget - (rem + abort_adjust);
        return static_cast<uint32_t>(std::max<int32_t>(0, used));
    };

    uint32_t* const regs = r_.data();
    uint8_t* const sram = sram_data_.data();
    const uint8_t* const flash = flash_data_.data();
    uint8_t* const sdram = (sdram_backing_ != nullptr) ? sdram_backing_->data() : nullptr;
    const uint32_t sdram_base = sdram_base_;
    const uint32_t sdram_sz = sdram_size_;
    const uint32_t sram_sz = sram_size_;
    const uint32_t flash_sz = flash_size_;
    const DecodedInsn* const code = decoded_flash_.data();
    uint32_t pc_idx = 0U;

    auto fast_read32 = [&](uint32_t addr) noexcept -> uint32_t {
        const uint32_t soff = addr - SRAM_BASE;
        if (sram_sz >= 4U && soff <= sram_sz - 4U) return read_le<uint32_t>(sram + soff);
        const uint32_t foff = addr - FLASH_BASE;
        if (flash_sz >= 4U && foff <= flash_sz - 4U) return read_le<uint32_t>(flash + foff);
        if (sdram != nullptr && sdram_sz >= 4U) {
            const uint32_t doff = addr - sdram_base;
            if (doff <= sdram_sz - 4U) return read_le<uint32_t>(sdram + doff);
        }
        regs[15] = FLASH_BASE + (pc_idx << 1U);
        const uint32_t val = read_bus(addr, 4U);
        if (stop_requested_ || !stats_.faults.empty()) { abort_adjust += rem; rem = 0; }
        return val;
    };
    auto fast_read16 = [&](uint32_t addr) noexcept -> uint16_t {
        const uint32_t soff = addr - SRAM_BASE;
        if (sram_sz >= 2U && soff <= sram_sz - 2U) return read_le<uint16_t>(sram + soff);
        const uint32_t foff = addr - FLASH_BASE;
        if (flash_sz >= 2U && foff <= flash_sz - 2U) return read_le<uint16_t>(flash + foff);
        if (sdram != nullptr && sdram_sz >= 2U) {
            const uint32_t doff = addr - sdram_base;
            if (doff <= sdram_sz - 2U) return read_le<uint16_t>(sdram + doff);
        }
        regs[15] = FLASH_BASE + (pc_idx << 1U);
        const uint16_t val = static_cast<uint16_t>(read_bus(addr, 2U));
        if (stop_requested_ || !stats_.faults.empty()) { abort_adjust += rem; rem = 0; }
        return val;
    };
    auto fast_read8 = [&](uint32_t addr) noexcept -> uint8_t {
        const uint32_t soff = addr - SRAM_BASE;
        if (soff < sram_sz) return sram[soff];
        const uint32_t foff = addr - FLASH_BASE;
        if (foff < flash_sz) return flash[foff];
        if (sdram != nullptr && sdram_sz >= 1U) {
            const uint32_t doff = addr - sdram_base;
            if (doff < sdram_sz) return sdram[doff];
        }
        regs[15] = FLASH_BASE + (pc_idx << 1U);
        const uint8_t val = static_cast<uint8_t>(read_bus(addr, 1U));
        if (stop_requested_ || !stats_.faults.empty()) { abort_adjust += rem; rem = 0; }
        return val;
    };
    auto fast_write32 = [&](uint32_t addr, uint32_t val) noexcept {
        const uint32_t soff = addr - SRAM_BASE;
        if (sram_sz >= 4U && soff <= sram_sz - 4U) {
            write_le<uint32_t>(sram + soff, val);
            return;
        }
        if (sdram != nullptr && sdram_sz >= 4U) {
            const uint32_t doff = addr - sdram_base;
            if (doff <= sdram_sz - 4U) {
                write_le<uint32_t>(sdram + doff, val);
                return;
            }
        }
        regs[15] = FLASH_BASE + (pc_idx << 1U);
        write_bus(addr, 4U, val);
        if (stop_requested_ || !stats_.faults.empty()) { abort_adjust += rem; rem = 0; }
    };
    auto fast_write16 = [&](uint32_t addr, uint16_t val) noexcept {
        const uint32_t soff = addr - SRAM_BASE;
        if (sram_sz >= 2U && soff <= sram_sz - 2U) {
            write_le<uint16_t>(sram + soff, val);
            return;
        }
        if (sdram != nullptr && sdram_sz >= 2U) {
            const uint32_t doff = addr - sdram_base;
            if (doff <= sdram_sz - 2U) {
                write_le<uint16_t>(sdram + doff, val);
                return;
            }
        }
        regs[15] = FLASH_BASE + (pc_idx << 1U);
        write_bus(addr, 2U, val);
        if (stop_requested_ || !stats_.faults.empty()) { abort_adjust += rem; rem = 0; }
    };
    auto fast_write8 = [&](uint32_t addr, uint8_t val) noexcept {
        const uint32_t soff = addr - SRAM_BASE;
        if (soff < sram_sz) {
            sram[soff] = val;
            return;
        }
        if (sdram != nullptr && sdram_sz >= 1U) {
            const uint32_t doff = addr - sdram_base;
            if (doff < sdram_sz) {
                sdram[doff] = val;
                return;
            }
        }
        regs[15] = FLASH_BASE + (pc_idx << 1U);
        write_bus(addr, 1U, val);
        if (stop_requested_ || !stats_.faults.empty()) { abort_adjust += rem; rem = 0; }
    };

    auto eval_cond_local = [](uint8_t cond, bool n, bool z, bool c, bool v) noexcept -> bool {
        switch (cond & 0xEU) {
            case 0x0U: return (cond & 1U) ? !z : z;
            case 0x2U: return (cond & 1U) ? !c : c;
            case 0x4U: return (cond & 1U) ? !n : n;
            case 0x6U: return (cond & 1U) ? !v : v;
            case 0x8U: return (cond & 1U) ? (!c || z) : (c && !z);
            case 0xAU: return (cond & 1U) ? (n != v) : (n == v);
            case 0xCU: return (cond & 1U) ? (z || (n != v)) : (!z && (n == v));
            default: return true;
        }
    };

    auto run_hooks_at_pc = [&]() -> bool {
        return run_hooks_at_addr(regs[15] & ~1U);
    };

    while (rem > 0 && !stop_requested_ && stats_.faults.empty()) {
        const uint32_t pc_off = (regs[15] & ~1U) - FLASH_BASE;
        if ((has_non_flash_hooks_ || active_stop_pc_ != UINT32_MAX || it_state_ != 0U || pc_off >= flash_sz) &&
            run_hooks_at_pc()) {
            return consumed_cycles();
        }

        if (it_state_ != 0U || pc_off >= flash_sz) {
            uint32_t hle_cyc = 0U;
            if (it_state_ == 0U && try_run_hle_at_pc(hle_cyc)) {
                insns_executed += 1U;
                rem -= static_cast<int32_t>(hle_cyc);
            } else {
                step_one();
                insns_executed += 1U;
                rem -= 1;
            }
            continue;
        }

        pc_idx = pc_off >> 1U;
        bool ln = n_, lz = z_, lc = c_, lv = v_;

#if defined(__GNUC__) || defined(__clang__)
        static const void* const kDispatch[] = {
            &&op_INVALID,
            &&op_T16_LSL_IMM,
            &&op_T16_MOV_REG_S,
            &&op_T16_LSR_IMM,
            &&op_T16_ASR_IMM,
            &&op_T16_ADD_REG,
            &&op_T16_SUB_REG,
            &&op_T16_ADD_IMM3,
            &&op_T16_SUB_IMM3,
            &&op_T16_MOV_IMM,
            &&op_T16_CMP_IMM,
            &&op_T16_ADD_IMM8,
            &&op_T16_SUB_IMM8,
            &&op_T16_ALU_AND,
            &&op_T16_ALU_EOR,
            &&op_T16_ALU_LSL,
            &&op_T16_ALU_LSR,
            &&op_T16_ALU_ASR,
            &&op_T16_ALU_ORR,
            &&op_T16_ALU_MUL,
            &&op_T16_ALU_BIC,
            &&op_T16_ALU_MVN,
            &&op_T16_ALU_TST,
            &&op_T16_ALU_RSB0,
            &&op_T16_ALU_CMP,
            &&op_T16_ALU_CMN,
            &&op_T16_ALU_ADC,
            &&op_T16_ALU_SBC,
            &&op_T16_ADD_HI,
            &&op_T16_CMP_HI,
            &&op_T16_MOV_HI,
            &&op_T16_BX,
            &&op_T16_LDR_LIT,
            &&op_T16_LDR_REG,
            &&op_T16_LDRB_REG,
            &&op_T16_LDRH_REG,
            &&op_T16_LDRSB_REG,
            &&op_T16_LDRSH_REG,
            &&op_T16_STR_REG,
            &&op_T16_STRB_REG,
            &&op_T16_STRH_REG,
            &&op_T16_LDR_IMM,
            &&op_T16_STR_IMM,
            &&op_T16_LDRB_IMM,
            &&op_T16_STRB_IMM,
            &&op_T16_LDRH_IMM,
            &&op_T16_STRH_IMM,
            &&op_T16_LDR_SP,
            &&op_T16_STR_SP,
            &&op_T16_SET_IMM32,
            &&op_T16_ADD_SP_IMM,
            &&op_T16_ADD_SP_SIGNED,
            &&op_T16_CBZ,
            &&op_T16_CBNZ,
            &&op_T16_EXT,
            &&op_T16_PUSH,
            &&op_T16_POP_NOPC,
            &&op_T16_POP_PC,
            &&op_T16_B_COND,
            &&op_T16_B,
            &&op_T16_NOP,
            &&op_T32_BL,
            &&op_T32_B,
            &&op_T32_B_COND,
            &&op_T32_MOVT,
            &&op_T32_ADDW_SUBW,
            &&op_T32_MOD_IMM,
            &&op_T32_LDR_IMM12,
            &&op_T32_STR_IMM12,
            &&op_T32_LDRB_IMM12,
            &&op_T32_STRB_IMM12,
            &&op_T32_LDRH_IMM12,
            &&op_T32_STRH_IMM12,
            &&op_T32_PUSH,
            &&op_T32_POP_NOPC,
            &&op_T32_POP_PC,
            &&op_T32_DP_SHIFT,
            &&op_T32_LDR_REG,
            &&op_T32_LDRB_REG,
            &&op_T32_LDRH_REG,
            &&op_T32_STR_REG,
            &&op_T32_STRB_REG,
            &&op_T32_STRH_REG,
            &&op_T32_UBFX,
            &&op_T32_LDR_LIT,
            &&op_T32_LDRD_IMM,
            &&op_T32_STRD_IMM,
            &&op_T32_MULDIV,
            &&op_T32_EXT,
            &&op_STOP_TARGET,
            &&op_HLE_SHORTCUT,
        };
        static_assert(
            sizeof(kDispatch) / sizeof(kDispatch[0]) == static_cast<size_t>(DecOp::COUNT),
            "kDispatch table out of sync with DecOp enum");
        const DecodedInsn* ins = nullptr;
        #define NEXT_FAST() \
            do { \
                if (__builtin_expect(regs[13] < stack_min_sp_, 0)) { \
                    stack_min_sp_ = regs[13]; \
                    stack_min_pc_ = FLASH_BASE + (pc_idx << 1U); \
                } \
                if (rem <= 0) goto fast_exit; \
                ins = &code[pc_idx]; \
                ++insns_executed; \
                goto *kDispatch[static_cast<size_t>(ins->op)]; \
            } while (0)

        NEXT_FAST();

        op_STOP_TARGET: {
            --insns_executed;
            regs[15] = FLASH_BASE + (pc_idx << 1U);
            n_ = ln; z_ = lz; c_ = lc; v_ = lv;
            if (!suppress_traps_ && (regs[15] & ~1U) == active_stop_pc_) {
                stopped_early_ = false;
                halted_wfi_ = false;
                stop_requested_ = true;
                trap_hit_ = true;
                return consumed_cycles();
            }
            goto op_INVALID;
        }

        op_HLE_SHORTCUT: {
            const uint32_t pc_cur = FLASH_BASE + (pc_idx << 1U);
            if (!suppress_traps_ && pc_cur == active_stop_pc_) {
                --insns_executed;
                regs[15] = pc_cur;
                n_ = ln; z_ = lz; c_ = lc; v_ = lv;
                stopped_early_ = false;
                halted_wfi_ = false;
                stop_requested_ = true;
                trap_hit_ = true;
                return consumed_cycles();
            }
            regs[15] = pc_cur;
            n_ = ln; z_ = lz; c_ = lc; v_ = lv;
            const uint32_t hle_cycles = hle_shortcuts_[ins->rd].fn(*this, hle_shortcuts_[ins->rd].ctx);
            if (hle_cycles == 0U) {
                --insns_executed;
                goto op_INVALID;
            }
            rem -= static_cast<int32_t>(hle_cycles);
            if (stop_requested_ || !stats_.faults.empty()) {
                return consumed_cycles();
            }
            const uint32_t next_off = (regs[15] & ~1U) - FLASH_BASE;
            if (next_off >= flash_sz) {
                return consumed_cycles();
            }
            pc_idx = next_off >> 1U;
            ln = n_; lz = z_; lc = c_; lv = v_;
            NEXT_FAST();
        }

        op_INVALID: {
            --insns_executed;
            regs[15] = FLASH_BASE + (pc_idx << 1U);
            n_ = ln; z_ = lz; c_ = lc; v_ = lv;
            do {
                if (run_hooks_at_pc()) {
                    return consumed_cycles();
                }
                uint32_t hle_cyc = 0U;
                if (it_state_ == 0U && try_run_hle_at_pc(hle_cyc)) {
                    ++insns_executed;
                    rem -= static_cast<int32_t>(hle_cyc);
                } else {
                    step_one();
                    ++insns_executed;
                    rem -= 1;
                }
            } while (it_state_ != 0U && rem > 0 && !stop_requested_ && stats_.faults.empty());
            if (stop_requested_ || !stats_.faults.empty()) {
                return consumed_cycles();
            }
            const uint32_t next_off = (regs[15] & ~1U) - FLASH_BASE;
            if (next_off >= flash_sz) {
                return consumed_cycles();
            }
            pc_idx = next_off >> 1U;
            ln = n_; lz = z_; lc = c_; lv = v_;
            NEXT_FAST();
        }
        op_T16_LSL_IMM: {
            const uint32_t v = regs[ins->rn];
            lc = ((v >> (32U - ins->imm)) & 1U) != 0U;
            const uint32_t r = v << ins->imm;
            regs[ins->rd] = r; ln = (r >> 31U) != 0U; lz = (r == 0U);
            ++pc_idx; rem -= 1; NEXT_FAST();
        }
        op_T16_MOV_REG_S: {
            const uint32_t r = regs[ins->rn];
            regs[ins->rd] = r; ln = (r >> 31U) != 0U; lz = (r == 0U);
            ++pc_idx; rem -= 1; NEXT_FAST();
        }
        op_T16_LSR_IMM: {
            const uint32_t r = shift_c(regs[ins->rn], 1U, static_cast<uint8_t>(ins->imm), lc, lc);
            regs[ins->rd] = r; ln = (r >> 31U) != 0U; lz = (r == 0U);
            ++pc_idx; rem -= 1; NEXT_FAST();
        }
        op_T16_ASR_IMM: {
            const uint32_t r = shift_c(regs[ins->rn], 2U, static_cast<uint8_t>(ins->imm), lc, lc);
            regs[ins->rd] = r; ln = (r >> 31U) != 0U; lz = (r == 0U);
            ++pc_idx; rem -= 1; NEXT_FAST();
        }
        op_T16_ADD_REG: {
            const uint32_t r = add_with_carry(regs[ins->rn], regs[ins->rm], 0U, lc, lv);
            regs[ins->rd] = r; ln = (r >> 31U) != 0U; lz = (r == 0U);
            ++pc_idx; rem -= 1; NEXT_FAST();
        }
        op_T16_SUB_REG: {
            const uint32_t r = add_with_carry(regs[ins->rn], ~regs[ins->rm], 1U, lc, lv);
            regs[ins->rd] = r; ln = (r >> 31U) != 0U; lz = (r == 0U);
            ++pc_idx; rem -= 1; NEXT_FAST();
        }
        op_T16_ADD_IMM3: {
            const uint32_t r = add_with_carry(regs[ins->rn], ins->imm, 0U, lc, lv);
            regs[ins->rd] = r; ln = (r >> 31U) != 0U; lz = (r == 0U);
            ++pc_idx; rem -= 1; NEXT_FAST();
        }
        op_T16_SUB_IMM3: {
            const uint32_t r = add_with_carry(regs[ins->rn], ~ins->imm, 1U, lc, lv);
            regs[ins->rd] = r; ln = (r >> 31U) != 0U; lz = (r == 0U);
            ++pc_idx; rem -= 1; NEXT_FAST();
        }
        op_T16_MOV_IMM: {
            regs[ins->rd] = ins->imm; ln = false; lz = (ins->imm == 0U);
            ++pc_idx; rem -= 1; NEXT_FAST();
        }
        op_T16_CMP_IMM: {
            const uint32_t r = add_with_carry(regs[ins->rn], ~ins->imm, 1U, lc, lv);
            ln = (r >> 31U) != 0U; lz = (r == 0U);
            ++pc_idx; rem -= 1; NEXT_FAST();
        }
        op_T16_ADD_IMM8: {
            const uint32_t r = add_with_carry(regs[ins->rd], ins->imm, 0U, lc, lv);
            regs[ins->rd] = r; ln = (r >> 31U) != 0U; lz = (r == 0U);
            ++pc_idx; rem -= 1; NEXT_FAST();
        }
        op_T16_SUB_IMM8: {
            const uint32_t r = add_with_carry(regs[ins->rd], ~ins->imm, 1U, lc, lv);
            regs[ins->rd] = r; ln = (r >> 31U) != 0U; lz = (r == 0U);
            ++pc_idx; rem -= 1; NEXT_FAST();
        }
        op_T16_ALU_AND: {
            const uint32_t r = regs[ins->rd] & regs[ins->rm];
            regs[ins->rd] = r; ln = (r >> 31U) != 0U; lz = (r == 0U);
            ++pc_idx; rem -= 1; NEXT_FAST();
        }
        op_T16_ALU_EOR: {
            const uint32_t r = regs[ins->rd] ^ regs[ins->rm];
            regs[ins->rd] = r; ln = (r >> 31U) != 0U; lz = (r == 0U);
            ++pc_idx; rem -= 1; NEXT_FAST();
        }
        op_T16_ALU_LSL: {
            const uint32_t r = shift_c(regs[ins->rd], 0U, static_cast<uint8_t>(regs[ins->rm] & 0xFFU), lc, lc);
            regs[ins->rd] = r; ln = (r >> 31U) != 0U; lz = (r == 0U);
            ++pc_idx; rem -= 1; NEXT_FAST();
        }
        op_T16_ALU_LSR: {
            const uint32_t r = shift_c(regs[ins->rd], 1U, static_cast<uint8_t>(regs[ins->rm] & 0xFFU), lc, lc);
            regs[ins->rd] = r; ln = (r >> 31U) != 0U; lz = (r == 0U);
            ++pc_idx; rem -= 1; NEXT_FAST();
        }
        op_T16_ALU_ASR: {
            const uint32_t r = shift_c(regs[ins->rd], 2U, static_cast<uint8_t>(regs[ins->rm] & 0xFFU), lc, lc);
            regs[ins->rd] = r; ln = (r >> 31U) != 0U; lz = (r == 0U);
            ++pc_idx; rem -= 1; NEXT_FAST();
        }
        op_T16_ALU_ORR: {
            const uint32_t r = regs[ins->rd] | regs[ins->rm];
            regs[ins->rd] = r; ln = (r >> 31U) != 0U; lz = (r == 0U);
            ++pc_idx; rem -= 1; NEXT_FAST();
        }
        op_T16_ALU_MUL: {
            const uint32_t r = regs[ins->rd] * regs[ins->rm];
            regs[ins->rd] = r; ln = (r >> 31U) != 0U; lz = (r == 0U);
            ++pc_idx; rem -= 1; NEXT_FAST();
        }
        op_T16_ALU_BIC: {
            const uint32_t r = regs[ins->rd] & ~regs[ins->rm];
            regs[ins->rd] = r; ln = (r >> 31U) != 0U; lz = (r == 0U);
            ++pc_idx; rem -= 1; NEXT_FAST();
        }
        op_T16_ALU_MVN: {
            const uint32_t r = ~regs[ins->rm];
            regs[ins->rd] = r; ln = (r >> 31U) != 0U; lz = (r == 0U);
            ++pc_idx; rem -= 1; NEXT_FAST();
        }
        op_T16_ALU_TST: {
            const uint32_t r = regs[ins->rd] & regs[ins->rm];
            ln = (r >> 31U) != 0U; lz = (r == 0U);
            ++pc_idx; rem -= 1; NEXT_FAST();
        }
        op_T16_ALU_RSB0: {
            const uint32_t r = add_with_carry(~regs[ins->rm], 0U, 1U, lc, lv);
            regs[ins->rd] = r; ln = (r >> 31U) != 0U; lz = (r == 0U);
            ++pc_idx; rem -= 1; NEXT_FAST();
        }
        op_T16_ALU_CMP: {
            const uint32_t r = add_with_carry(regs[ins->rd], ~regs[ins->rm], 1U, lc, lv);
            ln = (r >> 31U) != 0U; lz = (r == 0U);
            ++pc_idx; rem -= 1; NEXT_FAST();
        }
        op_T16_ALU_CMN: {
            const uint32_t r = add_with_carry(regs[ins->rd], regs[ins->rm], 0U, lc, lv);
            ln = (r >> 31U) != 0U; lz = (r == 0U);
            ++pc_idx; rem -= 1; NEXT_FAST();
        }
        op_T16_ALU_ADC: {
            const uint32_t r = add_with_carry(regs[ins->rd], regs[ins->rm], lc ? 1U : 0U, lc, lv);
            regs[ins->rd] = r; ln = (r >> 31U) != 0U; lz = (r == 0U);
            ++pc_idx; rem -= 1; NEXT_FAST();
        }
        op_T16_ALU_SBC: {
            const uint32_t r = add_with_carry(regs[ins->rd], ~regs[ins->rm], lc ? 1U : 0U, lc, lv);
            regs[ins->rd] = r; ln = (r >> 31U) != 0U; lz = (r == 0U);
            ++pc_idx; rem -= 1; NEXT_FAST();
        }
        op_T16_ADD_HI: {
            regs[ins->rd] += regs[ins->rm];
            ++pc_idx; rem -= 1; NEXT_FAST();
        }
        op_T16_CMP_HI: {
            const uint32_t r = add_with_carry(regs[ins->rd], ~regs[ins->rm], 1U, lc, lv);
            ln = (r >> 31U) != 0U; lz = (r == 0U);
            ++pc_idx; rem -= 1; NEXT_FAST();
        }
        op_T16_MOV_HI: {
            regs[ins->rd] = regs[ins->rm];
            ++pc_idx; rem -= 1; NEXT_FAST();
        }
        op_T16_BX: {
            const uint32_t target = regs[ins->rm];
            if ((target & 0xF000'0000U) == 0xF000'0000U && !active_exc_stack_.empty()) {
                n_ = ln; z_ = lz; c_ = lc; v_ = lv;
                exit_exception();
                stop_slice(24U);
                rem -= 12;
                return consumed_cycles();
            }
            rem -= 3;
            const uint32_t t = (target & ~1U) - FLASH_BASE;
            if (t < flash_sz) {
                pc_idx = t >> 1U;
                NEXT_FAST();
            }
            regs[15] = target & ~1U; goto fast_exit_direct;
        }
        op_T16_LDR_LIT: {
            regs[ins->rd] = fast_read32(ins->imm);
            ++pc_idx; rem -= 2; NEXT_FAST();
        }
        op_T16_LDR_REG: {
            regs[ins->rd] = fast_read32(regs[ins->rn] + regs[ins->rm]);
            ++pc_idx; rem -= 2; NEXT_FAST();
        }
        op_T16_LDRB_REG: {
            regs[ins->rd] = fast_read8(regs[ins->rn] + regs[ins->rm]);
            ++pc_idx; rem -= 2; NEXT_FAST();
        }
        op_T16_LDRH_REG: {
            regs[ins->rd] = fast_read16(regs[ins->rn] + regs[ins->rm]);
            ++pc_idx; rem -= 2; NEXT_FAST();
        }
        op_T16_LDRSB_REG: {
            regs[ins->rd] = sign_extend(fast_read8(regs[ins->rn] + regs[ins->rm]), 8U);
            ++pc_idx; rem -= 2; NEXT_FAST();
        }
        op_T16_LDRSH_REG: {
            regs[ins->rd] = sign_extend(fast_read16(regs[ins->rn] + regs[ins->rm]), 16U);
            ++pc_idx; rem -= 2; NEXT_FAST();
        }
        op_T16_STR_REG: {
            fast_write32(regs[ins->rn] + regs[ins->rm], regs[ins->rd]);
            ++pc_idx; rem -= 2; NEXT_FAST();
        }
        op_T16_STRB_REG: {
            fast_write8(regs[ins->rn] + regs[ins->rm], static_cast<uint8_t>(regs[ins->rd]));
            ++pc_idx; rem -= 2; NEXT_FAST();
        }
        op_T16_STRH_REG: {
            fast_write16(regs[ins->rn] + regs[ins->rm], static_cast<uint16_t>(regs[ins->rd]));
            ++pc_idx; rem -= 2; NEXT_FAST();
        }
        op_T16_LDR_IMM: {
            regs[ins->rd] = fast_read32(regs[ins->rn] + ins->imm);
            ++pc_idx; rem -= 2; NEXT_FAST();
        }
        op_T16_STR_IMM: {
            fast_write32(regs[ins->rn] + ins->imm, regs[ins->rd]);
            ++pc_idx; rem -= 2; NEXT_FAST();
        }
        op_T16_LDRB_IMM: {
            regs[ins->rd] = fast_read8(regs[ins->rn] + ins->imm);
            ++pc_idx; rem -= 2; NEXT_FAST();
        }
        op_T16_STRB_IMM: {
            fast_write8(regs[ins->rn] + ins->imm, static_cast<uint8_t>(regs[ins->rd]));
            ++pc_idx; rem -= 2; NEXT_FAST();
        }
        op_T16_LDRH_IMM: {
            regs[ins->rd] = fast_read16(regs[ins->rn] + ins->imm);
            ++pc_idx; rem -= 2; NEXT_FAST();
        }
        op_T16_STRH_IMM: {
            fast_write16(regs[ins->rn] + ins->imm, static_cast<uint16_t>(regs[ins->rd]));
            ++pc_idx; rem -= 2; NEXT_FAST();
        }
        op_T16_LDR_SP: {
            regs[ins->rd] = fast_read32(regs[13] + ins->imm);
            ++pc_idx; rem -= 2; NEXT_FAST();
        }
        op_T16_STR_SP: {
            fast_write32(regs[13] + ins->imm, regs[ins->rd]);
            ++pc_idx; rem -= 2; NEXT_FAST();
        }
        op_T16_SET_IMM32: {
            regs[ins->rd] = ins->imm;
            ++pc_idx; rem -= 1; NEXT_FAST();
        }
        op_T16_ADD_SP_IMM: {
            regs[ins->rd] = regs[13] + ins->imm;
            ++pc_idx; rem -= 1; NEXT_FAST();
        }
        op_T16_ADD_SP_SIGNED: {
            regs[13] += ins->imm;
            ++pc_idx; rem -= 1; NEXT_FAST();
        }
        op_T16_CBZ: {
            if (regs[ins->rn] == 0U) {
                pc_idx = ins->imm;
                rem -= 2;
            } else {
                ++pc_idx;
                rem -= 1;
            }
            NEXT_FAST();
        }
        op_T16_CBNZ: {
            if (regs[ins->rn] != 0U) {
                pc_idx = ins->imm;
                rem -= 2;
            } else {
                ++pc_idx;
                rem -= 1;
            }
            NEXT_FAST();
        }
        op_T16_EXT: {
            const uint32_t v = regs[ins->rn];
            switch (ins->rm) {
                case 0U: regs[ins->rd] = sign_extend(v & 0xFFFFU, 16U); break;
                case 1U: regs[ins->rd] = sign_extend(v & 0xFFU, 8U); break;
                case 2U: regs[ins->rd] = v & 0xFFFFU; break;
                default: regs[ins->rd] = v & 0xFFU; break;
            }
            ++pc_idx; rem -= 1; NEXT_FAST();
        }
        op_T16_PUSH: {
            uint32_t addr = regs[13] - ins->rm;
            regs[13] = addr;
            uint32_t m = ins->imm;
            while (m != 0U) {
                const uint32_t bit = static_cast<uint32_t>(__builtin_ctz(m));
                fast_write32(addr, regs[bit]);
                addr += 4U;
                m &= (m - 1U);
            }
            ++pc_idx; rem -= 1 + static_cast<int32_t>(ins->rm >> 2U); NEXT_FAST();
        }
        op_T16_POP_NOPC: {
            uint32_t addr = regs[13];
            uint32_t m = ins->imm;
            while (m != 0U) {
                const uint32_t bit = static_cast<uint32_t>(__builtin_ctz(m));
                regs[bit] = fast_read32(addr);
                addr += 4U;
                m &= (m - 1U);
            }
            regs[13] = addr;
            ++pc_idx; rem -= 1 + static_cast<int32_t>(ins->rm >> 2U); NEXT_FAST();
        }
        op_T16_POP_PC: {
            uint32_t addr = regs[13];
            uint32_t m = ins->imm;
            while (m != 0U) {
                const uint32_t bit = static_cast<uint32_t>(__builtin_ctz(m));
                regs[bit] = fast_read32(addr);
                addr += 4U;
                m &= (m - 1U);
            }
            const uint32_t new_pc = fast_read32(addr);
            regs[13] = addr + 4U;
            if ((new_pc & 0xF000'0000U) == 0xF000'0000U && !active_exc_stack_.empty()) {
                n_ = ln; z_ = lz; c_ = lc; v_ = lv;
                exit_exception();
                stop_slice(24U);
                rem -= 12 + static_cast<int32_t>(ins->rm >> 2U);
                return consumed_cycles();
            }
            rem -= 2 + static_cast<int32_t>(ins->rm >> 2U);
            const uint32_t t = (new_pc & ~1U) - FLASH_BASE;
            if (t < flash_sz) {
                pc_idx = t >> 1U;
                NEXT_FAST();
            }
            regs[15] = new_pc & ~1U; goto fast_exit_direct;
        }
        op_T16_B_COND: {
            if (eval_cond_local(ins->rm, ln, lz, lc, lv)) {
                pc_idx = ins->imm;
                rem -= 2;
            } else {
                ++pc_idx;
                rem -= 1;
            }
            NEXT_FAST();
        }
        op_T16_B: {
            pc_idx = ins->imm;
            rem -= 2; NEXT_FAST();
        }
        op_T16_NOP: {
            ++pc_idx; rem -= 1; NEXT_FAST();
        }
        op_T32_BL: {
            regs[14] = (FLASH_BASE + ((pc_idx + 2U) << 1U)) | 1U;
            pc_idx = ins->imm;
            rem -= 3; NEXT_FAST();
        }
        op_T32_B: {
            pc_idx = ins->imm;
            rem -= 2; NEXT_FAST();
        }
        op_T32_B_COND: {
            if (eval_cond_local(ins->rm, ln, lz, lc, lv)) {
                pc_idx = ins->imm;
                rem -= 2;
            } else {
                pc_idx += 2U;
                rem -= 1;
            }
            NEXT_FAST();
        }
        op_T32_MOVT: {
            regs[ins->rd] = (regs[ins->rd] & 0xFFFFU) | ins->imm;
            pc_idx += 2U; rem -= 1; NEXT_FAST();
        }
        op_T32_ADDW_SUBW: {
            regs[ins->rd] = ins->rm ? (regs[ins->rn] - ins->imm) : (regs[ins->rn] + ins->imm);
            pc_idx += 2U; rem -= 1; NEXT_FAST();
        }
        op_T32_MOD_IMM: {
            const uint8_t meta = ins->rm;
            const uint8_t dp_op = meta & 0xFU;
            const bool S = (meta & 0x80U) != 0U;
            const uint32_t imm32 = ins->imm;
            uint32_t res = 0U;
            bool oc = (meta & 0x40U) ? ((meta & 0x20U) != 0U) : lc;
            bool ov = lv;
            switch (dp_op) {
                case 0x0U: res = regs[ins->rn] & imm32; break;
                case 0x1U: res = regs[ins->rn] & ~imm32; break;
                case 0x2U: res = (ins->rn == 15U) ? imm32 : (regs[ins->rn] | imm32); break;
                case 0x3U: res = (ins->rn == 15U) ? ~imm32 : (regs[ins->rn] | ~imm32); break;
                case 0x4U: res = regs[ins->rn] ^ imm32; break;
                case 0x8U: res = add_with_carry(regs[ins->rn], imm32, 0U, oc, ov); break;
                case 0xAU: res = add_with_carry(regs[ins->rn], imm32, lc ? 1U : 0U, oc, ov); break;
                case 0xBU: res = add_with_carry(regs[ins->rn], ~imm32, lc ? 1U : 0U, oc, ov); break;
                case 0xDU: res = add_with_carry(regs[ins->rn], ~imm32, 1U, oc, ov); break;
                default:   res = add_with_carry(~regs[ins->rn], imm32, 1U, oc, ov); break;
            }
            if (ins->rd != 15U) regs[ins->rd] = res;
            if (S) { ln = (res >> 31U) != 0U; lz = (res == 0U); lc = oc; lv = ov; }
            pc_idx += 2U; rem -= 1; NEXT_FAST();
        }
        op_T32_LDR_IMM12: {
            regs[ins->rd] = fast_read32(regs[ins->rn] + ins->imm);
            pc_idx += 2U; rem -= 2; NEXT_FAST();
        }
        op_T32_STR_IMM12: {
            fast_write32(regs[ins->rn] + ins->imm, regs[ins->rd]);
            pc_idx += 2U; rem -= 2; NEXT_FAST();
        }
        op_T32_LDRB_IMM12: {
            const uint32_t v = fast_read8(regs[ins->rn] + ins->imm);
            regs[ins->rd] = ins->rm ? sign_extend(v, 8U) : v;
            pc_idx += 2U; rem -= 2; NEXT_FAST();
        }
        op_T32_STRB_IMM12: {
            fast_write8(regs[ins->rn] + ins->imm, static_cast<uint8_t>(regs[ins->rd]));
            pc_idx += 2U; rem -= 2; NEXT_FAST();
        }
        op_T32_LDRH_IMM12: {
            const uint32_t v = fast_read16(regs[ins->rn] + ins->imm);
            regs[ins->rd] = ins->rm ? sign_extend(v, 16U) : v;
            pc_idx += 2U; rem -= 2; NEXT_FAST();
        }
        op_T32_STRH_IMM12: {
            fast_write16(regs[ins->rn] + ins->imm, static_cast<uint16_t>(regs[ins->rd]));
            pc_idx += 2U; rem -= 2; NEXT_FAST();
        }
        op_T32_PUSH: {
            uint32_t addr = regs[13] - ins->rm;
            regs[13] = addr;
            uint32_t m = ins->imm;
            while (m != 0U) {
                const uint32_t bit = static_cast<uint32_t>(__builtin_ctz(m));
                fast_write32(addr, regs[bit]);
                addr += 4U;
                m &= (m - 1U);
            }
            pc_idx += 2U; rem -= 1 + static_cast<int32_t>(ins->rm >> 2U); NEXT_FAST();
        }
        op_T32_POP_NOPC: {
            uint32_t addr = regs[13];
            uint32_t m = ins->imm;
            while (m != 0U) {
                const uint32_t bit = static_cast<uint32_t>(__builtin_ctz(m));
                regs[bit] = fast_read32(addr);
                addr += 4U;
                m &= (m - 1U);
            }
            regs[13] = addr;
            pc_idx += 2U; rem -= 1 + static_cast<int32_t>(ins->rm >> 2U); NEXT_FAST();
        }
        op_T32_POP_PC: {
            uint32_t addr = regs[13];
            uint32_t m = ins->imm;
            while (m != 0U) {
                const uint32_t bit = static_cast<uint32_t>(__builtin_ctz(m));
                regs[bit] = fast_read32(addr);
                addr += 4U;
                m &= (m - 1U);
            }
            const uint32_t new_pc = fast_read32(addr);
            regs[13] = addr + 4U;
            if ((new_pc & 0xF000'0000U) == 0xF000'0000U && !active_exc_stack_.empty()) {
                n_ = ln; z_ = lz; c_ = lc; v_ = lv;
                exit_exception();
                stop_slice(24U);
                rem -= 12 + static_cast<int32_t>(ins->rm >> 2U);
                return consumed_cycles();
            }
            rem -= 2 + static_cast<int32_t>(ins->rm >> 2U);
            const uint32_t t = (new_pc & ~1U) - FLASH_BASE;
            if (t < flash_sz) {
                pc_idx = t >> 1U;
                NEXT_FAST();
            }
            regs[15] = new_pc & ~1U; goto fast_exit_direct;
        }
        op_T32_DP_SHIFT: {
            const uint32_t imm = ins->imm;
            const uint8_t dp_op = static_cast<uint8_t>(imm & 0xFU);
            const bool S = (imm & 0x10U) != 0U;
            const uint8_t stype = static_cast<uint8_t>((imm >> 5U) & 7U);
            const uint8_t shift_n = static_cast<uint8_t>((imm >> 8U) & 0x3FU);
            bool shifter_c = lc;
            const uint32_t shifted = shift_c_with_rrx(regs[ins->rm], stype, shift_n, lc, shifter_c);
            const uint32_t op1_val = (ins->rn == 15U) ? 0U : regs[ins->rn];
            uint32_t res = 0U;
            bool oc = shifter_c;
            bool ov = lv;
            switch (dp_op) {
                case 0x0U: res = op1_val & shifted; break;
                case 0x1U: res = op1_val & ~shifted; break;
                case 0x2U: res = (ins->rn == 15U) ? shifted : (op1_val | shifted); break;
                case 0x3U: res = (ins->rn == 15U) ? ~shifted : (op1_val | ~shifted); break;
                case 0x4U: res = op1_val ^ shifted; break;
                case 0x8U: res = add_with_carry(op1_val, shifted, 0U, oc, ov); break;
                case 0xAU: res = add_with_carry(op1_val, shifted, lc ? 1U : 0U, oc, ov); break;
                case 0xBU: res = add_with_carry(op1_val, ~shifted, lc ? 1U : 0U, oc, ov); break;
                case 0xDU: res = add_with_carry(op1_val, ~shifted, 1U, oc, ov); break;
                default:   res = add_with_carry(~op1_val, shifted, 1U, oc, ov); break;
            }
            if (ins->rd != 15U) regs[ins->rd] = res;
            if (S) {
                ln = (res >> 31U) != 0U;
                lz = (res == 0U);
                lc = oc;
                lv = ov;
            }
            pc_idx += 2U; rem -= 1; NEXT_FAST();
        }
        op_T32_LDR_REG: {
            regs[ins->rd] = fast_read32(regs[ins->rn] + (regs[ins->rm] << (ins->imm & 3U)));
            pc_idx += 2U; rem -= 2; NEXT_FAST();
        }
        op_T32_LDRB_REG: {
            const uint32_t v = fast_read8(regs[ins->rn] + (regs[ins->rm] << (ins->imm & 3U)));
            regs[ins->rd] = (ins->imm & 0x80U) ? sign_extend(v, 8U) : v;
            pc_idx += 2U; rem -= 2; NEXT_FAST();
        }
        op_T32_LDRH_REG: {
            const uint32_t v = fast_read16(regs[ins->rn] + (regs[ins->rm] << (ins->imm & 3U)));
            regs[ins->rd] = (ins->imm & 0x80U) ? sign_extend(v, 16U) : v;
            pc_idx += 2U; rem -= 2; NEXT_FAST();
        }
        op_T32_STR_REG: {
            fast_write32(regs[ins->rn] + (regs[ins->rm] << (ins->imm & 3U)), regs[ins->rd]);
            pc_idx += 2U; rem -= 2; NEXT_FAST();
        }
        op_T32_STRB_REG: {
            fast_write8(regs[ins->rn] + (regs[ins->rm] << (ins->imm & 3U)), static_cast<uint8_t>(regs[ins->rd]));
            pc_idx += 2U; rem -= 2; NEXT_FAST();
        }
        op_T32_STRH_REG: {
            fast_write16(regs[ins->rn] + (regs[ins->rm] << (ins->imm & 3U)), static_cast<uint16_t>(regs[ins->rd]));
            pc_idx += 2U; rem -= 2; NEXT_FAST();
        }
        op_T32_UBFX: {
            regs[ins->rd] = (regs[ins->rn] >> ins->rm) & ins->imm;
            pc_idx += 2U; rem -= 1; NEXT_FAST();
        }
        op_T32_LDR_LIT: {
            regs[ins->rd] = fast_read32(ins->imm);
            pc_idx += 2U; rem -= 2; NEXT_FAST();
        }
        op_T32_LDRD_IMM: {
            const uint32_t addr = regs[ins->rn] + ins->imm;
            const uint32_t v0 = fast_read32(addr);
            const uint32_t v1 = fast_read32(addr + 4U);
            regs[ins->rd] = v0;
            regs[ins->rm] = v1;
            pc_idx += 2U; rem -= 3; NEXT_FAST();
        }
        op_T32_STRD_IMM: {
            const uint32_t addr = regs[ins->rn] + ins->imm;
            fast_write32(addr, regs[ins->rd]);
            fast_write32(addr + 4U, regs[ins->rm]);
            pc_idx += 2U; rem -= 3; NEXT_FAST();
        }
        op_T32_MULDIV: {
            if (ins->imm == 0U) {
                regs[ins->rd] = regs[ins->rn] * regs[ins->rm];
                pc_idx += 2U; rem -= 1; NEXT_FAST();
            } else if (ins->imm == 1U) {
                const int32_t a = static_cast<int32_t>(regs[ins->rn]);
                const int32_t b = static_cast<int32_t>(regs[ins->rm]);
                int32_t q = 0;
                if (b == 0) q = 0;
                else if (a == INT32_MIN && b == -1) q = INT32_MIN;
                else q = a / b;
                regs[ins->rd] = static_cast<uint32_t>(q);
                pc_idx += 2U; rem -= 4; NEXT_FAST();
            } else {
                regs[ins->rd] = (regs[ins->rm] == 0U) ? 0U : (regs[ins->rn] / regs[ins->rm]);
                pc_idx += 2U; rem -= 4; NEXT_FAST();
            }
        }
        op_T32_EXT: {
            const uint32_t v = regs[ins->rm];
            uint32_t ext = 0U;
            switch (ins->imm) {
                case 0U: ext = sign_extend(v & 0xFFFFU, 16U); break;
                case 1U: ext = v & 0xFFFFU; break;
                case 4U: ext = sign_extend(v & 0xFFU, 8U); break;
                default: ext = v & 0xFFU; break;
            }
            regs[ins->rd] = (ins->rn == 15U) ? ext : (regs[ins->rn] + ext);
            pc_idx += 2U; rem -= 1; NEXT_FAST();
        }

        fast_exit:
        regs[15] = FLASH_BASE + (pc_idx << 1U);
        fast_exit_direct:
        n_ = ln; z_ = lz; c_ = lc; v_ = lv;
        #undef NEXT_FAST
        break;
#else
        step_one();
        insns_executed += 1U;
        rem -= 1;
#endif
    }
    return consumed_cycles();
}

void CortexM4Core::step_one() {
    const uint32_t insn_pc = r_[15] & ~1U;
    const uint16_t hw1 = fetch16(insn_pc);
    if (!stats_.faults.empty()) return;

    const bool in_it = (it_state_ != 0U);
    bool exec = true;
    if (in_it) {
        exec = eval_cond(static_cast<uint8_t>((it_state_ >> 4U) & 0xFU));
        it_state_ = advance_it(it_state_);
    }

    if (hw1 >= 0xE800U) {
        const uint16_t hw2 = fetch16(insn_pc + 2U);
        if (!stats_.faults.empty()) return;
        exec_thumb32(insn_pc, hw1, hw2, exec);
    } else {
        exec_thumb16(insn_pc, hw1, exec, in_it);
    }
    if (r_[13] < stack_min_sp_) {
        stack_min_sp_ = r_[13];
        stack_min_pc_ = insn_pc;
    }
}

void CortexM4Core::exec_thumb16(uint32_t insn_pc, uint16_t hw1, bool exec, bool in_it) {
    if (!exec) {
        r_[15] = insn_pc + 2U;
        return;
    }
    const uint32_t pc_read = insn_pc + 4U;
    const bool setflags = !in_it;
    auto read_r = [&](unsigned reg) noexcept -> uint32_t {
        return (reg == 15U) ? pc_read : r_[reg];
    };

    const uint16_t top3 = hw1 >> 13U;
    if (top3 == 0U) {
        const uint16_t op = (hw1 >> 11U) & 3U;
        if (op != 3U) {
            const uint8_t imm5 = static_cast<uint8_t>((hw1 >> 6U) & 0x1FU);
            const unsigned rm = (hw1 >> 3U) & 7U;
            const unsigned rd = hw1 & 7U;
            uint32_t res = 0U;
            bool carry = c_;
            if (op == 0U) {
                res = (imm5 == 0U) ? r_[rm] : shift_c(r_[rm], 0U, imm5, c_, carry);
            } else if (op == 1U) {
                res = shift_c(r_[rm], 1U, (imm5 == 0U) ? 32U : imm5, c_, carry);
            } else {
                res = shift_c(r_[rm], 2U, (imm5 == 0U) ? 32U : imm5, c_, carry);
            }
            r_[rd] = res;
            if (setflags) {
                n_ = (res >> 31U) != 0U;
                z_ = (res == 0U);
                c_ = carry;
            }
            r_[15] = insn_pc + 2U;
            return;
        }
        const uint16_t subop = (hw1 >> 9U) & 3U;
        const unsigned r3 = (hw1 >> 6U) & 7U;
        const unsigned rn = (hw1 >> 3U) & 7U;
        const unsigned rd = hw1 & 7U;
        const uint32_t op2_val = (subop & 2U) ? static_cast<uint32_t>(r3) : r_[r3];
        const bool is_sub = (subop & 1U) != 0U;
        bool oc = false, ov = false;
        const uint32_t res = is_sub
            ? add_with_carry(r_[rn], ~op2_val, 1U, oc, ov)
            : add_with_carry(r_[rn], op2_val, 0U, oc, ov);
        r_[rd] = res;
        if (setflags) {
            n_ = (res >> 31U) != 0U;
            z_ = (res == 0U);
            c_ = oc;
            v_ = ov;
        }
        r_[15] = insn_pc + 2U;
        return;
    }

    if (top3 == 1U) {
        const uint16_t op = (hw1 >> 11U) & 3U;
        const unsigned rn = (hw1 >> 8U) & 7U;
        const uint32_t imm8 = hw1 & 0xFFU;
        if (op == 0U) {
            r_[rn] = imm8;
            if (setflags) { n_ = false; z_ = (imm8 == 0U); }
        } else if (op == 1U) {
            bool oc = false, ov = false;
            const uint32_t res = add_with_carry(r_[rn], ~imm8, 1U, oc, ov);
            n_ = (res >> 31U) != 0U;
            z_ = (res == 0U);
            c_ = oc;
            v_ = ov;
        } else {
            bool oc = false, ov = false;
            const uint32_t res = (op == 2U)
                ? add_with_carry(r_[rn], imm8, 0U, oc, ov)
                : add_with_carry(r_[rn], ~imm8, 1U, oc, ov);
            r_[rn] = res;
            if (setflags) {
                n_ = (res >> 31U) != 0U;
                z_ = (res == 0U);
                c_ = oc;
                v_ = ov;
            }
        }
        r_[15] = insn_pc + 2U;
        return;
    }

    if (top3 == 2U) {
        if ((hw1 & 0xFC00U) == 0x4000U) {
            const uint16_t op = (hw1 >> 6U) & 0xFU;
            const unsigned rm = (hw1 >> 3U) & 7U;
            const unsigned rd = hw1 & 7U;
            const uint32_t a = r_[rd];
            const uint32_t b = r_[rm];
            uint32_t res = 0U;
            bool oc = c_, ov = v_;
            bool write_rd = true;
            bool always_flags = false;
            switch (op) {
                case 0x0U: res = a & b; break;
                case 0x1U: res = a ^ b; break;
                case 0x2U: res = shift_c(a, 0U, static_cast<uint8_t>(b & 0xFFU), c_, oc); break;
                case 0x3U: res = shift_c(a, 1U, static_cast<uint8_t>(b & 0xFFU), c_, oc); break;
                case 0x4U: res = shift_c(a, 2U, static_cast<uint8_t>(b & 0xFFU), c_, oc); break;
                case 0x5U: res = add_with_carry(a, b, c_ ? 1U : 0U, oc, ov); break;
                case 0x6U: res = add_with_carry(a, ~b, c_ ? 1U : 0U, oc, ov); break;
                case 0x7U: res = shift_c(a, 3U, static_cast<uint8_t>(b & 0xFFU), c_, oc); break;
                case 0x8U: res = a & b; write_rd = false; always_flags = true; break;
                case 0x9U: res = add_with_carry(~b, 0U, 1U, oc, ov); break;
                case 0xAU: res = add_with_carry(a, ~b, 1U, oc, ov); write_rd = false; always_flags = true; break;
                case 0xBU: res = add_with_carry(a, b, 0U, oc, ov); write_rd = false; always_flags = true; break;
                case 0xCU: res = a | b; break;
                case 0xDU: res = a * b; break;
                case 0xEU: res = a & ~b; break;
                case 0xFU: res = ~b; break;
            }
            if (write_rd) r_[rd] = res;
            if (setflags || always_flags) {
                n_ = (res >> 31U) != 0U;
                z_ = (res == 0U);
                c_ = oc;
                v_ = ov;
            }
            r_[15] = insn_pc + 2U;
            return;
        }
        if ((hw1 & 0xFC00U) == 0x4400U) {
            const uint16_t op = (hw1 >> 8U) & 3U;
            if (op == 3U) {
                const unsigned rm = (hw1 >> 3U) & 0xFU;
                const uint32_t target = read_r(rm);
                if (hw1 & 0x0080U) {
                    r_[14] = (insn_pc + 2U) | 1U;
                    branch_write_pc(target, insn_pc);
                } else {
                    bx_write_pc(target, insn_pc);
                }
                return;
            }
            const unsigned dn = (hw1 >> 7U) & 1U;
            const unsigned rd = (dn << 3U) | (hw1 & 7U);
            const unsigned rm = (hw1 >> 3U) & 0xFU;
            if (op == 0U) {
                const uint32_t res = read_r(rd) + read_r(rm);
                if (rd == 15U) { branch_write_pc(res, insn_pc); return; }
                r_[rd] = res;
            } else if (op == 1U) {
                bool oc = false, ov = false;
                const uint32_t res = add_with_carry(read_r(rd), ~read_r(rm), 1U, oc, ov);
                n_ = (res >> 31U) != 0U;
                z_ = (res == 0U);
                c_ = oc;
                v_ = ov;
            } else {
                const uint32_t res = read_r(rm);
                if (rd == 15U) { branch_write_pc(res, insn_pc); return; }
                r_[rd] = res;
            }
            r_[15] = insn_pc + 2U;
            return;
        }
        if ((hw1 & 0xF800U) == 0x4800U) {
            const unsigned rt = (hw1 >> 8U) & 7U;
            const uint32_t addr = (pc_read & ~3U) + ((hw1 & 0xFFU) << 2U);
            r_[rt] = mem_read32(addr);
            r_[15] = insn_pc + 2U;
            return;
        }
        const uint16_t op = (hw1 >> 9U) & 7U;
        const unsigned rm = (hw1 >> 6U) & 7U;
        const unsigned rn = (hw1 >> 3U) & 7U;
        const unsigned rt = hw1 & 7U;
        const uint32_t addr = r_[rn] + r_[rm];
        switch (op) {
            case 0U: mem_write32(addr, r_[rt]); break;
            case 1U: mem_write16(addr, static_cast<uint16_t>(r_[rt])); break;
            case 2U: mem_write8(addr, static_cast<uint8_t>(r_[rt])); break;
            case 3U: r_[rt] = sign_extend(mem_read8(addr), 8U); break;
            case 4U: r_[rt] = mem_read32(addr); break;
            case 5U: r_[rt] = mem_read16(addr); break;
            case 6U: r_[rt] = mem_read8(addr); break;
            case 7U: r_[rt] = sign_extend(mem_read16(addr), 16U); break;
        }
        r_[15] = insn_pc + 2U;
        return;
    }

    if (top3 == 3U || top3 == 4U) {
        const unsigned rn = (hw1 >> 3U) & 7U;
        const unsigned rt = hw1 & 7U;
        const uint32_t imm5 = (hw1 >> 6U) & 0x1FU;
        const uint16_t sel = (hw1 >> 11U) & 0x1FU;
        switch (sel) {
            case 0b01100U: mem_write32(r_[rn] + (imm5 << 2U), r_[rt]); break;
            case 0b01101U: r_[rt] = mem_read32(r_[rn] + (imm5 << 2U)); break;
            case 0b01110U: mem_write8(r_[rn] + imm5, static_cast<uint8_t>(r_[rt])); break;
            case 0b01111U: r_[rt] = mem_read8(r_[rn] + imm5); break;
            case 0b10000U: mem_write16(r_[rn] + (imm5 << 1U), static_cast<uint16_t>(r_[rt])); break;
            case 0b10001U: r_[rt] = mem_read16(r_[rn] + (imm5 << 1U)); break;
            case 0b10010U: mem_write32(r_[13] + ((hw1 & 0xFFU) << 2U), r_[(hw1 >> 8U) & 7U]); break;
            case 0b10011U: r_[(hw1 >> 8U) & 7U] = mem_read32(r_[13] + ((hw1 & 0xFFU) << 2U)); break;
        }
        r_[15] = insn_pc + 2U;
        return;
    }

    if (top3 == 5U) {
        if ((hw1 & 0xF000U) == 0xA000U) {
            const unsigned rd = (hw1 >> 8U) & 7U;
            const uint32_t imm32 = (hw1 & 0xFFU) << 2U;
            r_[rd] = (hw1 & 0x0800U) ? (r_[13] + imm32) : ((pc_read & ~3U) + imm32);
            r_[15] = insn_pc + 2U;
            return;
        }
        if ((hw1 & 0xFF00U) == 0xB000U) {
            const uint32_t imm = (hw1 & 0x7FU) << 2U;
            r_[13] = (hw1 & 0x0080U) ? (r_[13] - imm) : (r_[13] + imm);
            r_[15] = insn_pc + 2U;
            return;
        }
        if ((hw1 & 0xF500U) == 0xB100U) {
            const bool nonzero = (hw1 & 0x0800U) != 0U;
            const uint32_t i = (hw1 >> 9U) & 1U;
            const uint32_t imm5 = (hw1 >> 3U) & 0x1FU;
            const unsigned rn = hw1 & 7U;
            const bool cond = nonzero ? (r_[rn] != 0U) : (r_[rn] == 0U);
            if (cond) {
                branch_write_pc(pc_read + ((i << 6U) | (imm5 << 1U)), insn_pc);
            } else {
                r_[15] = insn_pc + 2U;
            }
            return;
        }
        if ((hw1 & 0xFF00U) == 0xB200U) {
            const uint16_t op = (hw1 >> 6U) & 3U;
            const unsigned rm = (hw1 >> 3U) & 7U;
            const unsigned rd = hw1 & 7U;
            const uint32_t v = r_[rm];
            switch (op) {
                case 0U: r_[rd] = sign_extend(v & 0xFFFFU, 16U); break;
                case 1U: r_[rd] = sign_extend(v & 0xFFU, 8U); break;
                case 2U: r_[rd] = v & 0xFFFFU; break;
                case 3U: r_[rd] = v & 0xFFU; break;
            }
            r_[15] = insn_pc + 2U;
            return;
        }
        if ((hw1 & 0xFE00U) == 0xB400U) {
            const uint16_t mask = static_cast<uint16_t>((hw1 & 0xFFU) | ((hw1 & 0x0100U) ? (1U << 14U) : 0U));
            const uint32_t nregs = static_cast<uint32_t>(popcount16(mask));
            uint32_t addr = r_[13] - 4U * nregs;
            r_[13] = addr;
            for (unsigned i = 0; i < 16U; ++i) {
                if ((mask >> i) & 1U) {
                    mem_write32(addr, r_[i]);
                    addr += 4U;
                }
            }
            r_[15] = insn_pc + 2U;
            return;
        }
        if ((hw1 & 0xFFE0U) == 0xB660U) {
            const bool disable = (hw1 & 0x0010U) != 0U;
            if (hw1 & 0x0002U) primask_ = disable ? 1U : 0U;
            if (hw1 & 0x0001U) faultmask_ = disable ? 1U : 0U;
            r_[15] = insn_pc + 2U;
            return;
        }
        if ((hw1 & 0xFF00U) == 0xBA00U) {
            const uint16_t op = (hw1 >> 6U) & 3U;
            const unsigned rm = (hw1 >> 3U) & 7U;
            const unsigned rd = hw1 & 7U;
            const uint32_t v = r_[rm];
            if (op == 0U) {
                r_[rd] = ((v & 0xFFU) << 24U) | ((v & 0xFF00U) << 8U) |
                         ((v >> 8U) & 0xFF00U) | ((v >> 24U) & 0xFFU);
                r_[15] = insn_pc + 2U;
                return;
            }
            if (op == 1U) {
                r_[rd] = ((v & 0x00FF'00FFU) << 8U) | ((v >> 8U) & 0x00FF'00FFU);
                r_[15] = insn_pc + 2U;
                return;
            }
            if (op == 3U) {
                const uint32_t swapped16 = ((v & 0xFFU) << 8U) | ((v >> 8U) & 0xFFU);
                r_[rd] = sign_extend(swapped16, 16U);
                r_[15] = insn_pc + 2U;
                return;
            }
        }
        if ((hw1 & 0xFE00U) == 0xBC00U) {
            const uint16_t mask = static_cast<uint16_t>((hw1 & 0xFFU) | ((hw1 & 0x0100U) ? (1U << 15U) : 0U));
            uint32_t addr = r_[13];
            for (unsigned i = 0; i < 8U; ++i) {
                if ((mask >> i) & 1U) {
                    r_[i] = mem_read32(addr);
                    addr += 4U;
                }
            }
            uint32_t new_pc = 0U;
            const bool pop_pc = (mask & (1U << 15U)) != 0U;
            if (pop_pc) {
                new_pc = mem_read32(addr);
                addr += 4U;
            }
            r_[13] = addr;
            if (pop_pc) {
                load_write_pc(new_pc, insn_pc);
                return;
            }
            r_[15] = insn_pc + 2U;
            return;
        }
        if ((hw1 & 0xFF00U) == 0xBF00U) {
            const uint8_t mask = static_cast<uint8_t>(hw1 & 0xFU);
            if (mask != 0U) {
                it_state_ = static_cast<uint8_t>(hw1 & 0xFFU);
            } else if (hw1 == 0xBF30U && !next_pending_exception().has_value()) {
                halted_wfi_ = true;
                stop_requested_ = true;
            }
            r_[15] = insn_pc + 2U;
            return;
        }
    }

    if (top3 == 6U) {
        if ((hw1 & 0xF000U) == 0xC000U) {
            const bool is_load = (hw1 & 0x0800U) != 0U;
            const unsigned rn = (hw1 >> 8U) & 7U;
            const uint8_t reglist = static_cast<uint8_t>(hw1 & 0xFFU);
            uint32_t addr = r_[rn];
            if (is_load) {
                const bool wback = ((reglist >> rn) & 1U) == 0U;
                for (unsigned i = 0; i < 8U; ++i) {
                    if ((reglist >> i) & 1U) {
                        r_[i] = mem_read32(addr);
                        addr += 4U;
                    }
                }
                if (wback) r_[rn] = addr;
            } else {
                for (unsigned i = 0; i < 8U; ++i) {
                    if ((reglist >> i) & 1U) {
                        mem_write32(addr, r_[i]);
                        addr += 4U;
                    }
                }
                r_[rn] = addr;
            }
            r_[15] = insn_pc + 2U;
            return;
        }
        const uint8_t cond = static_cast<uint8_t>((hw1 >> 8U) & 0xFU);
        if (cond == 0xFU) {
            r_[15] = insn_pc + 2U;
            enter_exception(11U, exc_priority(11U));
            stop_slice(16U);
            return;
        }
        if (cond < 0xEU) {
            if (eval_cond(cond)) {
                const uint32_t off = sign_extend(static_cast<uint32_t>(hw1 & 0xFFU) << 1U, 9U);
                branch_write_pc(pc_read + off, insn_pc);
            } else {
                r_[15] = insn_pc + 2U;
            }
            return;
        }
    }

    if ((hw1 & 0xF800U) == 0xE000U) {
        const uint32_t off = sign_extend(static_cast<uint32_t>(hw1 & 0x7FFU) << 1U, 12U);
        branch_write_pc(pc_read + off, insn_pc);
        return;
    }

    std::ostringstream oss;
    oss << "Unhandled Thumb-16 opcode 0x" << std::hex << hw1 << " at PC=0x" << insn_pc;
    fault(oss.str());
}

void CortexM4Core::exec_thumb32(uint32_t insn_pc, uint16_t hw1, uint16_t hw2, bool exec) {
    if (!exec) {
        r_[15] = insn_pc + 4U;
        return;
    }
    const uint32_t pc_read = insn_pc + 4U;
    auto read_r = [&](unsigned reg) noexcept -> uint32_t {
        return (reg == 15U) ? pc_read : r_[reg];
    };

    const uint16_t op1 = (hw1 >> 11U) & 3U;

    if (op1 == 1U) {
        if ((hw1 & 0xFE00U) == 0xE800U) {
            const uint8_t sub = static_cast<uint8_t>((hw1 >> 4U) & 0x1FU);
            const unsigned rn = hw1 & 0xFU;
            const bool p_bit = (hw1 & 0x0100U) != 0U;
            const bool u_bit = (hw1 & 0x0080U) != 0U;
            const bool bit6 = (hw1 & 0x0040U) != 0U;
            const bool w_bit = (hw1 & 0x0020U) != 0U;
            const bool l_bit = (hw1 & 0x0010U) != 0U;

            if (!bit6 && (p_bit != u_bit)) {
                const uint16_t mask = hw2;
                const uint32_t nregs = static_cast<uint32_t>(popcount16(mask));
                uint32_t addr = u_bit ? r_[rn] : (r_[rn] - 4U * nregs);
                const uint32_t wb_val = u_bit ? (r_[rn] + 4U * nregs) : (r_[rn] - 4U * nregs);
                bool branched = false;
                uint32_t new_pc = 0U;

                if (l_bit) {
                    for (unsigned i = 0; i < 15U; ++i) {
                        if ((mask >> i) & 1U) {
                            r_[i] = mem_read32(addr);
                            addr += 4U;
                        }
                    }
                    if (mask & (1U << 15U)) {
                        new_pc = mem_read32(addr);
                        branched = true;
                    }
                    if (w_bit) r_[rn] = wb_val;
                } else {
                    for (unsigned i = 0; i < 16U; ++i) {
                        if ((mask >> i) & 1U) {
                            mem_write32(addr, read_r(i));
                            addr += 4U;
                        }
                    }
                    if (w_bit) r_[rn] = wb_val;
                }
                if (branched) {
                    load_write_pc(new_pc, insn_pc);
                } else {
                    r_[15] = insn_pc + 4U;
                }
                return;
            }

            if (bit6 && (p_bit || w_bit)) {
                const unsigned rt = (hw2 >> 12U) & 0xFU;
                const unsigned rt2 = (hw2 >> 8U) & 0xFU;
                const uint32_t imm32 = static_cast<uint32_t>(hw2 & 0xFFU) << 2U;
                const uint32_t base = (rn == 15U) ? (pc_read & ~3U) : r_[rn];
                const uint32_t offset_addr = u_bit ? (base + imm32) : (base - imm32);
                const uint32_t addr = p_bit ? offset_addr : base;
                if (l_bit) {
                    r_[rt] = mem_read32(addr);
                    r_[rt2] = mem_read32(addr + 4U);
                } else {
                    mem_write32(addr, r_[rt]);
                    mem_write32(addr + 4U, r_[rt2]);
                }
                if (w_bit && rn != 15U) {
                    r_[rn] = offset_addr;
                }
                r_[15] = insn_pc + 4U;
                return;
            }

            if (sub == 0x04U || sub == 0x05U) {
                const uint32_t imm32 = static_cast<uint32_t>(hw2 & 0xFFU) << 2U;
                const uint32_t addr = r_[rn] + imm32;
                const unsigned rt = (hw2 >> 12U) & 0xFU;
                if (sub == 0x05U) {
                    r_[rt] = mem_read32(addr);
                } else {
                    const unsigned rd = (hw2 >> 8U) & 0xFU;
                    mem_write32(addr, r_[rt]);
                    r_[rd] = 0U;
                }
                r_[15] = insn_pc + 4U;
                return;
            }
            if ((hw1 & 0xFFF0U) == 0xE8D0U) {
                const unsigned op_tb = (hw2 >> 4U) & 0xFU;
                const unsigned rm = hw2 & 0xFU;
                const uint32_t base = read_r(rn);
                if (op_tb == 0U) {
                    const uint8_t halfwords = mem_read8(base + r_[rm]);
                    branch_write_pc(pc_read + 2U * static_cast<uint32_t>(halfwords), insn_pc);
                    return;
                }
                if (op_tb == 1U) {
                    const uint16_t halfwords = mem_read16(base + (r_[rm] << 1U));
                    branch_write_pc(pc_read + 2U * static_cast<uint32_t>(halfwords), insn_pc);
                    return;
                }
                if (op_tb == 4U || op_tb == 5U) {
                    const unsigned rt = (hw2 >> 12U) & 0xFU;
                    r_[rt] = (op_tb == 4U) ? mem_read8(r_[rn]) : mem_read16(r_[rn]);
                    r_[15] = insn_pc + 4U;
                    return;
                }
            }
            if ((hw1 & 0xFFF0U) == 0xE8C0U) {
                const unsigned op_ex = (hw2 >> 4U) & 0xFU;
                const unsigned rd = hw2 & 0xFU;
                const unsigned rt = (hw2 >> 12U) & 0xFU;
                if (op_ex == 4U) { mem_write8(r_[rn], static_cast<uint8_t>(r_[rt])); r_[rd] = 0U; r_[15] = insn_pc + 4U; return; }
                if (op_ex == 5U) { mem_write16(r_[rn], static_cast<uint16_t>(r_[rt])); r_[rd] = 0U; r_[15] = insn_pc + 4U; return; }
            }
        }

        if ((hw1 & 0xFE00U) == 0xEA00U) {
            const uint8_t op = static_cast<uint8_t>((hw1 >> 5U) & 0xFU);
            const bool S = (hw1 & 0x0010U) != 0U;
            const unsigned rn = hw1 & 0xFU;
            const unsigned rd = (hw2 >> 8U) & 0xFU;
            const unsigned rm = hw2 & 0xFU;
            const uint8_t imm3 = static_cast<uint8_t>((hw2 >> 12U) & 7U);
            const uint8_t imm2 = static_cast<uint8_t>((hw2 >> 6U) & 3U);
            const uint8_t stype_raw = static_cast<uint8_t>((hw2 >> 4U) & 3U);
            uint8_t stype = 0U, shift_n = 0U;
            decode_imm_shift(stype_raw, static_cast<uint8_t>((imm3 << 2U) | imm2), stype, shift_n);

            bool shifter_c = c_;
            const uint32_t shifted = shift_c_with_rrx(r_[rm], stype, shift_n, c_, shifter_c);
            const bool valid_rn = (rn != 15U || op == 2U || op == 3U);
            const bool valid_rd = (rd != 15U || S);
            const uint32_t op1_val = (rn == 15U) ? 0U : r_[rn];

            uint32_t res = 0U;
            bool oc = shifter_c, ov = v_;
            const bool write_rd = (rd != 15U);
            bool ok = valid_rn && valid_rd && (rm != 15U);

            if (ok) {
                switch (op) {
                    case 0x0U: res = op1_val & shifted; break;
                    case 0x1U: res = op1_val & ~shifted; break;
                    case 0x2U: res = (rn == 15U) ? shifted : (op1_val | shifted); break;
                    case 0x3U: res = (rn == 15U) ? ~shifted : (op1_val | ~shifted); break;
                    case 0x4U: res = op1_val ^ shifted; break;
                    case 0x8U: res = add_with_carry(op1_val, shifted, 0U, oc, ov); break;
                    case 0xAU: res = add_with_carry(op1_val, shifted, c_ ? 1U : 0U, oc, ov); break;
                    case 0xBU: res = add_with_carry(op1_val, ~shifted, c_ ? 1U : 0U, oc, ov); break;
                    case 0xDU: res = add_with_carry(op1_val, ~shifted, 1U, oc, ov); break;
                    case 0xEU: res = add_with_carry(~op1_val, shifted, 1U, oc, ov); break;
                    default: ok = false; break;
                }
            }
            if (ok) {
                if (write_rd) r_[rd] = res;
                if (S) {
                    n_ = (res >> 31U) != 0U;
                    z_ = (res == 0U);
                    c_ = oc;
                    v_ = ov;
                }
                r_[15] = insn_pc + 4U;
                return;
            }
        }
    }

    if (op1 == 2U) {
        if ((hw2 & 0x8000U) == 0U) {
            const uint32_t i = (hw1 >> 10U) & 1U;
            const uint32_t imm3 = (hw2 >> 12U) & 7U;
            const uint32_t imm8 = hw2 & 0xFFU;
            const unsigned rn = hw1 & 0xFU;
            const unsigned rd = (hw2 >> 8U) & 0xFU;

            if ((hw1 & 0x0200U) == 0U) {
                const uint8_t op = static_cast<uint8_t>((hw1 >> 5U) & 0xFU);
                const bool S = (hw1 & 0x0010U) != 0U;
                const uint32_t imm12 = (i << 11U) | (imm3 << 8U) | imm8;
                bool imm_c = c_;
                const uint32_t imm32 = thumb_expand_imm_c(imm12, c_, imm_c);

                const bool valid_rn = (rn != 15U || op == 2U || op == 3U);
                const bool valid_rd = (rd != 15U || S);
                uint32_t res = 0U;
                bool oc = imm_c, ov = v_;
                const bool write_rd = (rd != 15U);
                bool ok = valid_rn && valid_rd;
                if (ok) {
                    switch (op) {
                        case 0x0U: res = r_[rn] & imm32; break;
                        case 0x1U: res = r_[rn] & ~imm32; break;
                        case 0x2U: res = (rn == 15U) ? imm32 : (r_[rn] | imm32); break;
                        case 0x3U: res = (rn == 15U) ? ~imm32 : (r_[rn] | ~imm32); break;
                        case 0x4U: res = r_[rn] ^ imm32; break;
                        case 0x8U: res = add_with_carry(r_[rn], imm32, 0U, oc, ov); break;
                        case 0xAU: res = add_with_carry(r_[rn], imm32, c_ ? 1U : 0U, oc, ov); break;
                        case 0xBU: res = add_with_carry(r_[rn], ~imm32, c_ ? 1U : 0U, oc, ov); break;
                        case 0xDU: res = add_with_carry(r_[rn], ~imm32, 1U, oc, ov); break;
                        case 0xEU: res = add_with_carry(~r_[rn], imm32, 1U, oc, ov); break;
                        default: ok = false; break;
                    }
                }
                if (ok) {
                    if (write_rd) r_[rd] = res;
                    if (S) {
                        n_ = (res >> 31U) != 0U;
                        z_ = (res == 0U);
                        c_ = oc;
                        v_ = ov;
                    }
                    r_[15] = insn_pc + 4U;
                    return;
                }
            } else {
                const uint8_t op = static_cast<uint8_t>((hw1 >> 4U) & 0x1FU);
                const uint32_t imm12 = (i << 11U) | (imm3 << 8U) | imm8;
                const uint8_t imm5 = static_cast<uint8_t>((imm3 << 2U) | ((hw2 >> 6U) & 3U));
                if (op == 0x00U) {
                    const uint32_t base = (rn == 15U) ? (pc_read & ~3U) : r_[rn];
                    r_[rd] = base + imm12;
                    r_[15] = insn_pc + 4U;
                    return;
                }
                if (op == 0x04U) {
                    r_[rd] = (static_cast<uint32_t>(rn) << 12U) | imm12;
                    r_[15] = insn_pc + 4U;
                    return;
                }
                if (op == 0x0AU) {
                    const uint32_t base = (rn == 15U) ? (pc_read & ~3U) : r_[rn];
                    r_[rd] = base - imm12;
                    r_[15] = insn_pc + 4U;
                    return;
                }
                if (op == 0x0CU) {
                    const uint32_t top16 = (static_cast<uint32_t>(rn) << 12U) | imm12;
                    r_[rd] = (r_[rd] & 0xFFFFU) | (top16 << 16U);
                    r_[15] = insn_pc + 4U;
                    return;
                }
                if (op == 0x10U || op == 0x12U) {
                    const uint32_t sat_to = (hw2 & 0x1FU) + 1U;
                    uint8_t stype = 0U, shift_n = 0U;
                    decode_imm_shift((op == 0x12U) ? 2U : 0U, imm5, stype, shift_n);
                    bool dummy = false;
                    const int32_t shifted = static_cast<int32_t>(shift_c(r_[rn], stype, shift_n, false, dummy));
                    const int32_t max_v = static_cast<int32_t>((1ULL << (sat_to - 1U)) - 1ULL);
                    const int32_t min_v = -max_v - 1;
                    int32_t out_v = shifted;
                    if (shifted > max_v) out_v = max_v;
                    else if (shifted < min_v) out_v = min_v;
                    r_[rd] = static_cast<uint32_t>(out_v);
                    r_[15] = insn_pc + 4U;
                    return;
                }
                if (op == 0x14U) {
                    const uint32_t width = (hw2 & 0x1FU) + 1U;
                    const uint32_t mask = (width >= 32U) ? 0xFFFF'FFFFU : ((1U << width) - 1U);
                    r_[rd] = sign_extend((r_[rn] >> imm5) & mask, width);
                    r_[15] = insn_pc + 4U;
                    return;
                }
                if (op == 0x16U) {
                    const uint32_t msb = hw2 & 0x1FU;
                    const uint32_t width = (msb >= imm5) ? (msb - imm5 + 1U) : 1U;
                    const uint32_t mask = (width >= 32U) ? 0xFFFF'FFFFU : (((1U << width) - 1U) << imm5);
                    const uint32_t src = (rn == 15U) ? 0U : ((r_[rn] << imm5) & mask);
                    r_[rd] = (r_[rd] & ~mask) | src;
                    r_[15] = insn_pc + 4U;
                    return;
                }
                if (op == 0x18U || op == 0x1AU) {
                    const uint32_t sat_to = hw2 & 0x1FU;
                    uint8_t stype = 0U, shift_n = 0U;
                    decode_imm_shift((op == 0x1AU) ? 2U : 0U, imm5, stype, shift_n);
                    bool dummy = false;
                    const int32_t shifted = static_cast<int32_t>(shift_c(r_[rn], stype, shift_n, false, dummy));
                    const int32_t max_v = static_cast<int32_t>((1ULL << sat_to) - 1ULL);
                    int32_t out_v = shifted;
                    if (shifted > max_v) out_v = max_v;
                    else if (shifted < 0) out_v = 0;
                    r_[rd] = static_cast<uint32_t>(out_v);
                    r_[15] = insn_pc + 4U;
                    return;
                }
                if (op == 0x1CU) {
                    const uint32_t width = (hw2 & 0x1FU) + 1U;
                    const uint32_t mask = (width >= 32U) ? 0xFFFF'FFFFU : ((1U << width) - 1U);
                    r_[rd] = (r_[rn] >> imm5) & mask;
                    r_[15] = insn_pc + 4U;
                    return;
                }
            }
        } else {
            const uint32_t S = (hw1 >> 10U) & 1U;
            const uint32_t J1 = (hw2 >> 13U) & 1U;
            const uint32_t J2 = (hw2 >> 11U) & 1U;
            const uint32_t b_op = hw2 & 0xD000U;

            if (b_op == 0xD000U) {
                const uint32_t I1 = (~(J1 ^ S)) & 1U;
                const uint32_t I2 = (~(J2 ^ S)) & 1U;
                const uint32_t imm25 = (S << 24U) | (I1 << 23U) | (I2 << 22U) |
                                       ((static_cast<uint32_t>(hw1) & 0x3FFU) << 12U) |
                                       ((static_cast<uint32_t>(hw2) & 0x7FFU) << 1U);
                r_[14] = pc_read | 1U;
                branch_write_pc(pc_read + sign_extend(imm25, 25U), insn_pc);
                return;
            }
            if (b_op == 0x9000U) {
                const uint32_t I1 = (~(J1 ^ S)) & 1U;
                const uint32_t I2 = (~(J2 ^ S)) & 1U;
                const uint32_t imm25 = (S << 24U) | (I1 << 23U) | (I2 << 22U) |
                                       ((static_cast<uint32_t>(hw1) & 0x3FFU) << 12U) |
                                       ((static_cast<uint32_t>(hw2) & 0x7FFU) << 1U);
                branch_write_pc(pc_read + sign_extend(imm25, 25U), insn_pc);
                return;
            }
            if ((hw2 & 0xD000U) == 0x8000U) {
                const uint8_t cond = static_cast<uint8_t>((hw1 >> 6U) & 0xFU);
                if (cond < 0xEU) {
                    if (eval_cond(cond)) {
                        const uint32_t imm21 = (S << 20U) | (J2 << 19U) | (J1 << 18U) |
                                               ((static_cast<uint32_t>(hw1) & 0x3FU) << 12U) |
                                               ((static_cast<uint32_t>(hw2) & 0x7FFU) << 1U);
                        branch_write_pc(pc_read + sign_extend(imm21, 21U), insn_pc);
                    } else {
                        r_[15] = insn_pc + 4U;
                    }
                    return;
                }
                if ((hw1 & 0xFFE0U) == 0xF380U) {  // MSR
                    const unsigned rn = hw1 & 0xFU;
                    const uint8_t sysm = static_cast<uint8_t>(hw2 & 0xFFU);
                    const uint32_t v = r_[rn];
                    if ((sysm & 0xF8U) == 0U) {
                        if (hw2 & 0x0800U) {
                            n_ = (v & (1U << 31U)) != 0U;
                            z_ = (v & (1U << 30U)) != 0U;
                            c_ = (v & (1U << 29U)) != 0U;
                            v_ = (v & (1U << 28U)) != 0U;
                        }
                        if (hw2 & 0x0400U) {
                            ge_ = static_cast<uint8_t>((v >> 16U) & 0x0FU);
                        }
                    } else if (sysm == 8U || sysm == 9U) {
                        r_[13] = v;
                        if (sysm == 8U) {
                            stack_initial_sp_ = v;
                            stack_min_sp_ = v;
                            stack_min_pc_ = insn_pc;
                        }
                    } else if (sysm == 16U) {
                        primask_ = v & 1U;
                    } else if (sysm == 17U) {
                        basepri_ = v & 0xFFU;
                    } else if (sysm == 18U) {
                        if ((v & 0xFFU) != 0U && (basepri_ == 0U || (v & 0xFFU) < basepri_)) basepri_ = v & 0xFFU;
                    } else if (sysm == 19U) {
                        faultmask_ = v & 1U;
                    } else if (sysm == 20U) {
                        control_ = v & 3U;
                    }
                    r_[15] = insn_pc + 4U;
                    return;
                }
                if ((hw1 & 0xFFE0U) == 0xF3E0U) {  // MRS
                    const unsigned rd = (hw2 >> 8U) & 0xFU;
                    const uint8_t sysm = static_cast<uint8_t>(hw2 & 0xFFU);
                    uint32_t res = 0U;
                    if (sysm <= 3U) {
                        const uint32_t full = xpsr();
                        res = full & 0xF00F'0000U;
                        if ((sysm & 1U) != 0U) res |= (full & 0x1FFU);
                        if ((sysm & 2U) != 0U) res |= (full & 0x0700'FC00U);
                    } else if (sysm == 5U || sysm == 6U || sysm == 7U) {
                        res = xpsr() & 0x1FFU;
                    } else if (sysm == 8U || sysm == 9U) {
                        res = r_[13];
                    } else if (sysm == 16U) {
                        res = primask_;
                    } else if (sysm == 17U) {
                        res = basepri_;
                    } else if (sysm == 19U) {
                        res = faultmask_;
                    } else if (sysm == 20U) {
                        res = control_;
                    }
                    r_[rd] = res;
                    r_[15] = insn_pc + 4U;
                    return;
                }
                if (hw1 == 0xF3AFU || hw1 == 0xF3BFU) {
                    r_[15] = insn_pc + 4U;
                    return;
                }
            }
        }
    }

    if (op1 == 3U) {
        if ((hw1 & 0xFE00U) == 0xF800U) {
            const uint8_t sz = static_cast<uint8_t>((hw1 >> 5U) & 3U);
            const bool is_load = (hw1 & 0x0010U) != 0U;
            const bool is_signed = (hw1 & 0x0100U) != 0U;
            const bool u_bit = (hw1 & 0x0080U) != 0U;
            const unsigned rn = hw1 & 0xFU;
            const unsigned rt = (hw2 >> 12U) & 0xFU;

            if (is_load && rt == 15U && (sz == 0U || (sz == 1U && is_signed))) {
                // Hint NOPs: PLD / PLDW (sz == 0, !is_signed) and PLI (sz == 0, is_signed) and hint halfword.
                r_[15] = insn_pc + 4U;
                return;
            }

            uint32_t addr = 0U;
            uint32_t wb_val = 0U;
            bool wback = false;

            if (rn == 15U) {
                const uint32_t imm12 = hw2 & 0xFFFU;
                const uint32_t base = pc_read & ~3U;
                addr = u_bit ? (base + imm12) : (base - imm12);
            } else if (u_bit) {
                addr = r_[rn] + (hw2 & 0xFFFU);
            } else if ((hw2 & 0x0800U) == 0U) {
                const unsigned rm = hw2 & 0xFU;
                const uint8_t sh = static_cast<uint8_t>((hw2 >> 4U) & 3U);
                addr = r_[rn] + (r_[rm] << sh);
            } else {
                const uint8_t puw = static_cast<uint8_t>((hw2 >> 8U) & 7U);
                const uint32_t imm8 = hw2 & 0xFFU;
                if (puw == 0b110U) {
                    addr = r_[rn] + imm8;
                } else {
                    const bool P = (puw & 4U) != 0U;
                    const bool U_add = (puw & 2U) != 0U;
                    const bool W = (puw & 1U) != 0U;
                    const uint32_t off_addr = U_add ? (r_[rn] + imm8) : (r_[rn] - imm8);
                    addr = P ? off_addr : r_[rn];
                    wback = W;
                    wb_val = off_addr;
                }
            }

            if (is_load) {
                uint32_t v = 0U;
                if (sz == 0U) {
                    v = mem_read8(addr);
                    if (is_signed) v = sign_extend(v, 8U);
                } else if (sz == 1U) {
                    v = mem_read16(addr);
                    if (is_signed) v = sign_extend(v, 16U);
                } else {
                    v = mem_read32(addr);
                }
                if (wback && rn != rt) r_[rn] = wb_val;
                if (rt == 15U) {
                    load_write_pc(v, insn_pc);
                    return;
                }
                r_[rt] = v;
            } else {
                const uint32_t v = read_r(rt);
                if (sz == 0U) mem_write8(addr, static_cast<uint8_t>(v));
                else if (sz == 1U) mem_write16(addr, static_cast<uint16_t>(v));
                else mem_write32(addr, v);
                if (wback) r_[rn] = wb_val;
            }
            r_[15] = insn_pc + 4U;
            return;
        }

        // Data-processing (register): 0xFA00..0xFAFF (mask 0xFF00U exposes UADD8/SEL/REV/CLZ/SXT/UXT)
        if ((hw1 & 0xFF00U) == 0xFA00U) {
            const uint8_t op1_dp = static_cast<uint8_t>((hw1 >> 4U) & 7U);
            const bool S = (hw1 & 0x0010U) != 0U;
            const unsigned rn = hw1 & 0xFU;
            const unsigned rd = (hw2 >> 8U) & 0xFU;
            const unsigned rm = hw2 & 0xFU;
            const uint8_t op2_dp = static_cast<uint8_t>((hw2 >> 4U) & 0xFU);

            // Cortex-M4 DSP: UADD8 Rd, Rn, Rm
            if ((hw1 & 0xFFF0U) == 0xFA80U && (hw2 & 0xF0F0U) == 0xF040U) {
                const uint32_t a = r_[rn];
                const uint32_t b = r_[rm];
                uint32_t out = 0U;
                uint8_t ge = 0U;
                for (unsigned i = 0; i < 4U; ++i) {
                    const uint32_t sum = ((a >> (i * 8U)) & 0xFFU) + ((b >> (i * 8U)) & 0xFFU);
                    out |= (sum & 0xFFU) << (i * 8U);
                    if (sum >= 0x100U) ge |= static_cast<uint8_t>(1U << i);
                }
                r_[rd] = out;
                ge_ = ge;
                r_[15] = insn_pc + 4U;
                return;
            }

            // Cortex-M4 DSP: SEL Rd, Rn, Rm
            if ((hw1 & 0xFFF0U) == 0xFAA0U && (hw2 & 0xF0F0U) == 0xF080U) {
                const uint32_t a = r_[rn];
                const uint32_t b = r_[rm];
                uint32_t out = 0U;
                for (unsigned i = 0; i < 4U; ++i) {
                    const uint32_t mask = 0xFFU << (i * 8U);
                    out |= (((ge_ >> i) & 1U) ? a : b) & mask;
                }
                r_[rd] = out;
                r_[15] = insn_pc + 4U;
                return;
            }

            if ((hw1 & 0xFF80U) == 0xFA00U) {
                if ((hw2 & 0xF0F0U) == 0xF000U && (op1_dp >> 1U) <= 3U) {
                    const uint8_t stype = static_cast<uint8_t>((hw1 >> 5U) & 3U);
                    bool oc = c_;
                    const uint32_t res = shift_c(r_[rn], stype, static_cast<uint8_t>(r_[rm] & 0xFFU), c_, oc);
                    r_[rd] = res;
                    if (S) {
                        n_ = (res >> 31U) != 0U;
                        z_ = (res == 0U);
                        c_ = oc;
                    }
                    r_[15] = insn_pc + 4U;
                    return;
                }
                if ((hw2 & 0xF080U) == 0xF080U && op1_dp <= 5U && (op2_dp & 0xCU) == 0x8U) {
                    const uint8_t rot = static_cast<uint8_t>((hw2 >> 4U) & 3U);
                    const uint32_t rotated = ror32(r_[rm], rot * 8U);
                    if (op1_dp == 2U || op1_dp == 3U) {
                        const uint32_t lo = (op1_dp == 2U)
                            ? (sign_extend(rotated & 0xFFU, 8U) & 0xFFFFU)
                            : (rotated & 0xFFU);
                        const uint32_t hi = (op1_dp == 2U)
                            ? (sign_extend((rotated >> 16U) & 0xFFU, 8U) & 0xFFFFU)
                            : ((rotated >> 16U) & 0xFFU);
                        if (rn == 15U) {
                            r_[rd] = (hi << 16U) | lo;
                        } else {
                            // SXTAB16 / UXTAB16 perform two independent 16-bit lane adds with no carry across bit 15.
                            const uint32_t sum_lo = ((r_[rn] & 0xFFFFU) + lo) & 0xFFFFU;
                            const uint32_t sum_hi = (((r_[rn] >> 16U) & 0xFFFFU) + hi) & 0xFFFFU;
                            r_[rd] = (sum_hi << 16U) | sum_lo;
                        }
                    } else {
                        const uint32_t ext = (op1_dp == 0U) ? sign_extend(rotated & 0xFFFFU, 16U)
                                           : (op1_dp == 1U) ? (rotated & 0xFFFFU)
                                           : (op1_dp == 4U) ? sign_extend(rotated & 0xFFU, 8U)
                                                            : (rotated & 0xFFU);
                        r_[rd] = (rn == 15U) ? ext : (r_[rn] + ext);
                    }
                    r_[15] = insn_pc + 4U;
                    return;
                }
            }

            if ((hw1 & 0xFFF0U) == 0xFA90U && (hw2 & 0xF0C0U) == 0xF080U && rn == rm) {
                const uint32_t v = r_[rm];
                if (op2_dp == 0x8U) {
                    r_[rd] = ((v & 0xFFU) << 24U) | ((v & 0xFF00U) << 8U) |
                             ((v >> 8U) & 0xFF00U) | ((v >> 24U) & 0xFFU);
                } else if (op2_dp == 0x9U) {
                    r_[rd] = ((v & 0x00FF'00FFU) << 8U) | ((v >> 8U) & 0x00FF'00FFU);
                } else if (op2_dp == 0xAU) {
                    uint32_t rev = 0U;
                    for (int b = 0; b < 32; ++b) {
                        rev = (rev << 1U) | ((v >> b) & 1U);
                    }
                    r_[rd] = rev;
                } else {
                    const uint32_t swapped16 = ((v & 0xFFU) << 8U) | ((v >> 8U) & 0xFFU);
                    r_[rd] = sign_extend(swapped16, 16U);
                }
                r_[15] = insn_pc + 4U;
                return;
            }
            if ((hw1 & 0xFFF0U) == 0xFAB0U && (hw2 & 0xF0F0U) == 0xF080U && rn == rm) {
                const uint32_t v = r_[rm];
                r_[rd] = (v == 0U) ? 32U : static_cast<uint32_t>(__builtin_clz(v));
                r_[15] = insn_pc + 4U;
                return;
            }
        }

        if ((hw1 & 0xFF80U) == 0xFB00U) {
            const uint8_t op1_m = static_cast<uint8_t>((hw1 >> 4U) & 7U);
            const uint8_t op2_m = static_cast<uint8_t>((hw2 >> 4U) & 3U);
            const unsigned rn = hw1 & 0xFU;
            const unsigned ra = (hw2 >> 12U) & 0xFU;
            const unsigned rd = (hw2 >> 8U) & 0xFU;
            const unsigned rm = hw2 & 0xFU;
            if (op1_m == 0U && op2_m == 0U) {
                r_[rd] = (ra == 15U) ? (r_[rn] * r_[rm]) : (r_[rn] * r_[rm] + r_[ra]);
                r_[15] = insn_pc + 4U;
                return;
            }
            if (op1_m == 0U && op2_m == 1U) {
                r_[rd] = r_[ra] - (r_[rn] * r_[rm]);
                r_[15] = insn_pc + 4U;
                return;
            }
            // Cortex-M4 DSP: SMULBB/BT/TB/TT & SMLABB/BT/TB/TT (op1_m == 1, hw2[7:6] == 0)
            if (op1_m == 1U && (hw2 & 0x00C0U) == 0U) {
                const bool n_hi = (hw2 & 0x0020U) != 0U;
                const bool m_hi = (hw2 & 0x0010U) != 0U;
                const int32_t op1_s16 = static_cast<int16_t>(n_hi ? (r_[rn] >> 16U) : r_[rn]);
                const int32_t op2_s16 = static_cast<int16_t>(m_hi ? (r_[rm] >> 16U) : r_[rm]);
                const int64_t prod = static_cast<int64_t>(op1_s16) * static_cast<int64_t>(op2_s16);
                if (ra == 15U) {
                    r_[rd] = static_cast<uint32_t>(static_cast<int32_t>(prod));
                } else {
                    const int64_t acc = prod + static_cast<int64_t>(static_cast<int32_t>(r_[ra]));
                    r_[rd] = static_cast<uint32_t>(acc);
                }
                r_[15] = insn_pc + 4U;
                return;
            }
        }

        if ((hw1 & 0xFF80U) == 0xFB80U) {
            const uint8_t op1_m = static_cast<uint8_t>((hw1 >> 4U) & 7U);
            const uint8_t op2_m = static_cast<uint8_t>((hw2 >> 4U) & 0xFU);
            const unsigned rn = hw1 & 0xFU;
            const unsigned rdlo = (hw2 >> 12U) & 0xFU;
            const unsigned rdhi = (hw2 >> 8U) & 0xFU;
            const unsigned rm = hw2 & 0xFU;

            if (op1_m == 0U && op2_m == 0U) {
                const int64_t p = static_cast<int64_t>(static_cast<int32_t>(r_[rn])) *
                                  static_cast<int64_t>(static_cast<int32_t>(r_[rm]));
                r_[rdlo] = static_cast<uint32_t>(static_cast<uint64_t>(p) & 0xFFFF'FFFFULL);
                r_[rdhi] = static_cast<uint32_t>(static_cast<uint64_t>(p) >> 32U);
                r_[15] = insn_pc + 4U;
                return;
            }
            if (op1_m == 1U && op2_m == 0xFU) {
                const int32_t a = static_cast<int32_t>(r_[rn]);
                const int32_t b = static_cast<int32_t>(r_[rm]);
                int32_t q = 0;
                if (b == 0) q = 0;
                else if (a == INT32_MIN && b == -1) q = INT32_MIN;
                else q = a / b;
                r_[rdhi] = static_cast<uint32_t>(q);
                r_[15] = insn_pc + 4U;
                return;
            }
            if (op1_m == 2U && op2_m == 0U) {
                const uint64_t p = static_cast<uint64_t>(r_[rn]) * static_cast<uint64_t>(r_[rm]);
                r_[rdlo] = static_cast<uint32_t>(p & 0xFFFF'FFFFULL);
                r_[rdhi] = static_cast<uint32_t>(p >> 32U);
                r_[15] = insn_pc + 4U;
                return;
            }
            if (op1_m == 3U && op2_m == 0xFU) {
                r_[rdhi] = (r_[rm] == 0U) ? 0U : (r_[rn] / r_[rm]);
                r_[15] = insn_pc + 4U;
                return;
            }
            if (op1_m == 4U && op2_m == 0U) {
                const int64_t prod = static_cast<int64_t>(static_cast<int32_t>(r_[rn])) *
                                     static_cast<int64_t>(static_cast<int32_t>(r_[rm]));
                const uint64_t acc = (static_cast<uint64_t>(r_[rdhi]) << 32U) | r_[rdlo];
                const uint64_t p = acc + static_cast<uint64_t>(prod);
                r_[rdlo] = static_cast<uint32_t>(p & 0xFFFF'FFFFULL);
                r_[rdhi] = static_cast<uint32_t>(p >> 32U);
                r_[15] = insn_pc + 4U;
                return;
            }
            if (op1_m == 6U && op2_m == 0U) {
                const uint64_t acc = (static_cast<uint64_t>(r_[rdhi]) << 32U) | r_[rdlo];
                const uint64_t p = acc + static_cast<uint64_t>(r_[rn]) * static_cast<uint64_t>(r_[rm]);
                r_[rdlo] = static_cast<uint32_t>(p & 0xFFFF'FFFFULL);
                r_[rdhi] = static_cast<uint32_t>(p >> 32U);
                r_[15] = insn_pc + 4U;
                return;
            }
        }
    }

    std::ostringstream oss;
    oss << "Unhandled Thumb-32 opcode 0x" << std::hex << hw1 << " 0x" << hw2 << " at PC=0x" << insn_pc;
    fault(oss.str());
}

}  // namespace mpk
