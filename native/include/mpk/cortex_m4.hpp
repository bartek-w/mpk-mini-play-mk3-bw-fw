#pragma once

#include <array>
#include <cstdint>
#include <functional>
#include <optional>
#include <string>
#include <utility>
#include <vector>

namespace mpk {

inline constexpr uint32_t ALIAS_BASE = 0x0000'0000U;
inline constexpr uint32_t FLASH_BASE = 0x0800'0000U;
inline constexpr uint32_t SYSINFO_BASE = 0x1FFF'0000U;
inline constexpr uint32_t SYSINFO_SIZE = 0x0001'0000U;
inline constexpr uint32_t SRAM_BASE = 0x2000'0000U;
inline constexpr uint32_t SRAM_BB_BASE = 0x2200'0000U;
inline constexpr uint32_t PERIPH_BASE = 0x4000'0000U;
inline constexpr uint32_t PERIPH_SIZE = 0x0010'0000U;
inline constexpr uint32_t PERIPH_BB_BASE = 0x4200'0000U;
inline constexpr uint32_t BB_SIZE = 0x0200'0000U;
inline constexpr uint32_t PPB_BASE = 0xE000'0000U;
inline constexpr uint32_t PPB_SIZE = 0x0010'0000U;
inline constexpr uint32_t EXC_RETURN_THREAD_MSP = 0xFFFF'FFF9U;

class MmioDevice {
public:
    virtual ~MmioDevice() = default;
    virtual uint32_t read(uint32_t offset, uint8_t size) = 0;
    virtual void write(uint32_t offset, uint8_t size, uint32_t value) = 0;
    virtual void write_bit(uint32_t offset, uint8_t bit, uint8_t value) {
        const uint32_t cur = read(offset, 4U);
        const uint32_t next = (value & 1U) ? (cur | (1U << bit)) : (cur & ~(1U << bit));
        write(offset, 4U, next);
    }
};

struct CoreStats {
    uint64_t total_cycles = 0ULL;
    uint64_t total_insns = 0ULL;
    uint64_t systick_count = 0ULL;
    uint64_t irq_entries = 0ULL;
    uint64_t slice_count = 0ULL;
    std::vector<std::string> faults;
    std::vector<std::pair<uint32_t, std::string>> traps;
};

class CortexM4Core {
public:
    using HleFn = uint32_t (*)(CortexM4Core&, void* ctx);

    CortexM4Core(uint32_t flash_size, uint32_t sram_size, uint32_t cpu_freq_hz);

    // Setup & memory attachments
    void register_mmio(uint32_t start, uint32_t end, MmioDevice* device, uint32_t base = UINT32_MAX);
    void attach_sdram(uint32_t base_addr, std::vector<uint8_t>* sdram_backing);
    void attach_nor(uint32_t base_addr, const std::vector<uint8_t>* nor_backing);

    void register_tick_observer(std::function<void(uint64_t)> callback);
    void set_flash_write_callback(std::function<void(uint32_t addr, uint8_t size, uint32_t value)> cb);
    void set_sysreset_callback(std::function<void()> cb);
    void add_trap(uint32_t addr, std::string label, bool stop = true);
    void add_code_hook(uint32_t addr, std::function<void(uint32_t)> callback);
    void clear_code_hooks();
    void add_hle_shortcut(uint32_t addr, HleFn fn, void* ctx = nullptr);
    void clear_hle_shortcuts();
    void set_hle_systick_handler(HleFn fn, void* ctx = nullptr) noexcept {
        hle_systick_fn_ = fn;
        hle_systick_ctx_ = ctx;
    }

    uint32_t vector_entry(uint32_t exc_num) { return read_vector_u32(exc_num); }
    void stop_slice(uint32_t estimated_cycles = 16U);
    void break_run() noexcept {
        stopped_early_ = false;
        stop_requested_ = true;
    }

    // Firmware, SYSMEM & mutable NVM flash helpers
    void load_firmware(
        uint32_t base_addr,
        const std::vector<uint8_t>& data,
        std::optional<uint32_t> boot_sp = std::nullopt,
        std::optional<uint32_t> boot_reset = std::nullopt);
    void set_sysinfo_bytes(uint32_t offset, const uint8_t* data, size_t len);
    void fill_flash_range(uint32_t addr, uint32_t len, uint8_t value);
    void program_flash_and(uint32_t addr, uint8_t size, uint32_t value);
    void write_flash_nvram(uint32_t addr, const uint8_t* data, size_t len);

    // Reset & execution
    void reset(uint32_t vector_base = FLASH_BASE);
    void reset_to_app(
        uint32_t app_base,
        std::optional<uint32_t> sp = std::nullopt,
        std::optional<uint32_t> reset_pc = std::nullopt);

    uint64_t step_cycles(uint64_t cycles, uint32_t max_slice = 7200U);
    uint64_t step_us(double us);
    uint64_t step_ms(double ms);

    /// Execute starting from current PC until `(pc() & ~1U) == target_pc` (stepping off first if already there).
    bool run_until_pc(uint32_t target_pc, uint32_t max_insns);

    /// Enter exception `exc_num` synchronously on MSP and run until its `EXC_RETURN` completes.
    bool invoke_exception_sync(uint32_t exc_num, uint32_t max_insns = 500'000U);

    /// Convenience helper for HLE shortcuts returning via `LR` (supports `EXC_RETURN`).
    void return_from_lr() { bx_write_pc(r_[14], r_[15]); }

    // NVIC / interrupts
    void set_irq_pending(uint32_t irq);
    void clear_irq_pending(uint32_t irq);
    bool is_irq_enabled(uint32_t irq) const noexcept;
    std::vector<uint32_t> enabled_irqs() const;

    // Memory accessors (bus-routed)
    uint8_t mem_read8(uint32_t addr);
    uint16_t mem_read16(uint32_t addr);
    uint32_t mem_read32(uint32_t addr);
    void mem_write8(uint32_t addr, uint8_t value);
    void mem_write16(uint32_t addr, uint16_t value);
    void mem_write32(uint32_t addr, uint32_t value);

    // Direct SRAM/Flash/SDRAM/NOR block helpers
    std::vector<uint8_t> mem_read_bytes(uint32_t addr, size_t len);
    void mem_read_into(uint32_t addr, uint8_t* dst, size_t len);
    void mem_write_bytes(uint32_t addr, const uint8_t* data, size_t len);

    // CPU register accessors
    uint32_t reg(size_t idx) const noexcept { return r_[idx & 0xFU]; }
    void set_reg(size_t idx, uint32_t val) noexcept { r_[idx & 0xFU] = val; }
    uint32_t pc() const noexcept { return r_[15]; }
    uint32_t sp() const noexcept { return r_[13]; }
    uint32_t xpsr() const noexcept;
    void set_xpsr(uint32_t val) noexcept;
    uint8_t apsr_ge() const noexcept { return ge_; }
    void set_apsr_ge(uint8_t ge) noexcept { ge_ = ge & 0x0FU; }
    uint32_t primask() const noexcept { return primask_; }
    void set_primask(uint32_t val) noexcept { primask_ = val & 1U; }
    uint32_t vtor() const noexcept { return vtor_; }
    uint32_t cpu_freq_hz() const noexcept { return cpu_freq_hz_; }
    double sim_time_us() const noexcept {
        return (static_cast<double>(stats_.total_cycles) * 1'000'000.0) / static_cast<double>(cpu_freq_hz_);
    }

    // Stack pointer high-water mark (MSP/SP minimum tracking)
    void reset_stack_watermark() noexcept {
        stack_initial_sp_ = r_[13];
        stack_min_sp_ = r_[13];
        stack_min_pc_ = r_[15] & ~1U;
    }
    uint32_t stack_initial_sp() const noexcept { return stack_initial_sp_; }
    uint32_t stack_min_sp() const noexcept { return stack_min_sp_; }
    uint32_t stack_min_pc() const noexcept { return stack_min_pc_; }
    uint32_t stack_peak_bytes() const noexcept {
        return (stack_initial_sp_ >= stack_min_sp_) ? (stack_initial_sp_ - stack_min_sp_) : 0U;
    }

    const CoreStats& stats() const noexcept { return stats_; }
    CoreStats& stats_mut() noexcept { return stats_; }
    const std::vector<uint8_t>& flash_data() const noexcept { return flash_data_; }
    const std::vector<uint8_t>& sram_data() const noexcept { return sram_data_; }
    uint32_t flash_size() const noexcept { return flash_size_; }
    uint32_t sram_size() const noexcept { return sram_size_; }

    // SysTick & PPB inspect/config helpers
    uint32_t systick_ctrl() const noexcept { return systick_ctrl_; }
    void set_systick_ctrl(uint32_t v) noexcept { systick_ctrl_ = v; }
    uint32_t systick_load() const noexcept { return systick_load_; }
    void set_systick_load(uint32_t v) noexcept { systick_load_ = v & 0x00FF'FFFFU; }
    uint32_t systick_val() const noexcept { return systick_val_; }
    bool systick_pending() const noexcept { return systick_pending_; }
    bool pendsv_pending() const noexcept { return pendsv_pending_; }
    uint32_t cpacr() const noexcept { return cpacr_; }
    uint32_t fpccr() const noexcept { return fpccr_; }
    const std::array<uint32_t, 8>& nvic_iser() const noexcept { return nvic_iser_; }
    const std::array<uint32_t, 8>& nvic_ispr() const noexcept { return nvic_ispr_; }
    std::array<uint8_t, 12>& shpr_mut() noexcept { return shpr_; }

    uint32_t read_bus(uint32_t addr, uint8_t size);
    void write_bus(uint32_t addr, uint8_t size, uint32_t value);

private:
    struct MmioRegion {
        uint32_t start = 0U;
        uint32_t end = 0U;
        uint32_t base = 0U;
        MmioDevice* dev = nullptr;
    };

    struct CodeHook {
        uint32_t addr = 0U;
        std::function<void(uint32_t)> cb;
        bool is_trap = false;
        bool stop = false;
        std::string label;
    };

    enum class DecOp : uint8_t {
        INVALID = 0,
        T16_LSL_IMM,
        T16_MOV_REG_S,
        T16_LSR_IMM,
        T16_ASR_IMM,
        T16_ADD_REG,
        T16_SUB_REG,
        T16_ADD_IMM3,
        T16_SUB_IMM3,
        T16_MOV_IMM,
        T16_CMP_IMM,
        T16_ADD_IMM8,
        T16_SUB_IMM8,
        T16_ALU_AND,
        T16_ALU_EOR,
        T16_ALU_LSL,
        T16_ALU_LSR,
        T16_ALU_ASR,
        T16_ALU_ORR,
        T16_ALU_MUL,
        T16_ALU_BIC,
        T16_ALU_MVN,
        T16_ALU_TST,
        T16_ALU_RSB0,
        T16_ALU_CMP,
        T16_ALU_CMN,
        T16_ALU_ADC,
        T16_ALU_SBC,
        T16_ADD_HI,
        T16_CMP_HI,
        T16_MOV_HI,
        T16_BX,
        T16_LDR_LIT,
        T16_LDR_REG,
        T16_LDRB_REG,
        T16_LDRH_REG,
        T16_LDRSB_REG,
        T16_LDRSH_REG,
        T16_STR_REG,
        T16_STRB_REG,
        T16_STRH_REG,
        T16_LDR_IMM,
        T16_STR_IMM,
        T16_LDRB_IMM,
        T16_STRB_IMM,
        T16_LDRH_IMM,
        T16_STRH_IMM,
        T16_LDR_SP,
        T16_STR_SP,
        T16_SET_IMM32,
        T16_ADD_SP_IMM,
        T16_ADD_SP_SIGNED,
        T16_CBZ,
        T16_CBNZ,
        T16_EXT,
        T16_PUSH,
        T16_POP_NOPC,
        T16_POP_PC,
        T16_B_COND,
        T16_B,
        T16_NOP,
        T32_BL,
        T32_B,
        T32_B_COND,
        T32_MOVT,
        T32_ADDW_SUBW,
        T32_MOD_IMM,
        T32_LDR_IMM12,
        T32_STR_IMM12,
        T32_LDRB_IMM12,
        T32_STRB_IMM12,
        T32_LDRH_IMM12,
        T32_STRH_IMM12,
        T32_PUSH,
        T32_POP_NOPC,
        T32_POP_PC,
        T32_DP_SHIFT,
        T32_LDR_REG,
        T32_LDRB_REG,
        T32_LDRH_REG,
        T32_STR_REG,
        T32_STRB_REG,
        T32_STRH_REG,
        T32_UBFX,
        T32_LDR_LIT,
        T32_LDRD_IMM,
        T32_STRD_IMM,
        T32_MULDIV,
        T32_EXT,
        STOP_TARGET,
        HLE_SHORTCUT,
        COUNT,
    };

    struct DecodedInsn {
        DecOp op = DecOp::INVALID;
        uint8_t rd = 0U;
        uint8_t rn = 0U;
        uint8_t rm = 0U;
        uint32_t imm = 0U;
    };

    static_assert(sizeof(DecodedInsn) == 8, "DecodedInsn must stay 8 bytes for L1 cache");

    uint32_t flash_size_;
    uint32_t sram_size_;
    uint32_t cpu_freq_hz_;
    std::vector<uint8_t> flash_data_;
    std::vector<uint8_t> sram_data_;
    std::vector<uint8_t> sysinfo_data_;
    std::vector<DecodedInsn> decoded_flash_;

    uint32_t sdram_base_ = 0U;
    uint32_t sdram_size_ = 0U;
    std::vector<uint8_t>* sdram_backing_ = nullptr;

    uint32_t nor_base_ = 0U;
    uint32_t nor_size_ = 0U;
    const std::vector<uint8_t>* nor_backing_ = nullptr;

    bool has_non_flash_hooks_ = false;
    bool suppress_traps_ = false;
    uint32_t active_stop_pc_ = UINT32_MAX;

    // Architectural CPU registers
    std::array<uint32_t, 16> r_{};
    bool n_ = false;
    bool z_ = false;
    bool c_ = false;
    bool v_ = false;
    uint8_t ge_ = 0U;
    uint8_t it_state_ = 0U;
    uint32_t vtor_ = FLASH_BASE;
    uint32_t primask_ = 0U;
    uint32_t basepri_ = 0U;
    uint32_t faultmask_ = 0U;
    uint32_t control_ = 0U;
    uint32_t active_exc_ = 0U;

    // FPU system control registers (CPACR/FPCCR boilerplate)
    uint32_t cpacr_ = 0U;
    uint32_t fpccr_ = 0xC000'0000U;
    uint32_t aircr_prigroup_ = 0U;
    bool flash_dirty_ = false;

    // SysTick & NVIC
    uint32_t systick_ctrl_ = 0U;
    uint32_t systick_load_ = 0U;
    uint32_t systick_val_ = 0U;
    uint64_t systick_accum_cycles_ = 0ULL;
    std::array<uint32_t, 8> nvic_iser_{};
    std::array<uint32_t, 8> nvic_ispr_{};
    std::array<uint8_t, 240> nvic_ipr_{};
    std::array<uint8_t, 12> shpr_{};
    bool systick_pending_ = false;
    bool pendsv_pending_ = false;
    std::vector<std::pair<uint32_t, int>> active_exc_stack_;

    // Bus routing & hooks
    std::vector<MmioRegion> mmio_regions_;
    std::vector<MmioRegion> ext_mmio_regions_;
    std::array<MmioRegion, PERIPH_SIZE / 256U> mmio_page_cache_{};
    std::vector<uint8_t> mmio_page_valid_;
    std::vector<std::function<void(uint64_t)>> tick_observers_;
    std::function<void(uint32_t, uint8_t, uint32_t)> flash_write_cb_;
    std::function<void()> sysreset_cb_;
    std::vector<CodeHook> code_hooks_;

    struct HleHook {
        uint32_t addr = 0U;
        HleFn fn = nullptr;
        void* ctx = nullptr;
    };
    std::vector<HleHook> hle_shortcuts_;
    HleFn hle_systick_fn_ = nullptr;
    void* hle_systick_ctx_ = nullptr;

    bool stop_requested_ = false;
    bool stopped_early_ = false;
    bool halted_wfi_ = false;
    bool trap_hit_ = false;
    uint32_t stack_initial_sp_ = 0U;
    uint32_t stack_min_sp_ = 0xFFFF'FFFFU;
    uint32_t stack_min_pc_ = 0U;
    CoreStats stats_;

    const MmioRegion* lookup_mmio(uint32_t abs_addr);
    uint32_t ppb_read_word(uint32_t word_addr, bool clear_systick_flag);
    uint32_t ppb_read(uint32_t abs_addr, uint8_t size);
    void ppb_write_word(uint32_t word_addr, uint32_t value);
    void ppb_write(uint32_t abs_addr, uint8_t size, uint32_t value);
    bool try_run_hle_at_pc(uint32_t& out_cycles);
    bool run_hooks_at_addr(uint32_t pc_cur);

    int current_exec_priority() const noexcept;
    int exc_priority(uint32_t exc_num) const noexcept;
    std::optional<std::pair<uint32_t, int>> next_pending_exception() const noexcept;
    uint32_t read_vector_u32(uint32_t exc_num);
    void enter_exception(uint32_t exc_num, int prio);
    void exit_exception();

    uint64_t systick_period_cycles() const noexcept;
    void advance_systick(uint64_t delta_cycles);

    uint16_t fetch16(uint32_t addr);
    bool eval_cond(uint8_t cond) const noexcept;
    void branch_write_pc(uint32_t addr, uint32_t insn_pc);
    void bx_write_pc(uint32_t target, uint32_t insn_pc);
    void load_write_pc(uint32_t target, uint32_t insn_pc);
    void fault(const std::string& msg);

    void predecode_flash();
    DecodedInsn predecode_one(uint32_t idx) const noexcept;
    void apply_hooks_to_decode_cache();
    uint32_t exec_slice(uint32_t max_insns, uint32_t* out_insns = nullptr);
    void step_one();
    void exec_thumb16(uint32_t insn_pc, uint16_t hw1, bool exec, bool in_it);
    void exec_thumb32(uint32_t insn_pc, uint16_t hw1, uint16_t hw2, bool exec);
};

}  // namespace mpk
