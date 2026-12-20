/* Linker script for Custom Modded Akai MPK mini Play mk3 (AT32F415RBT7) Full 128 KiB Flash + SRAM */
MEMORY
{
    FLASH (rx) : ORIGIN = 0x08000000, LENGTH = 0x20000
    SRAM (rwx) : ORIGIN = 0x20000000, LENGTH = 0x08000
}

ENTRY(Reset_Handler)

SECTIONS
{
    /* ---- IMMUTABLE BOOTLOADER & STAGED COPY (from immutable_bootloader.s) ---- */
    .immutable_bl_active 0x08000000 :
    {
        KEEP(*(.immutable_bl_active))
    } > FLASH
    __assert_bl_active = ASSERT(SIZEOF(.immutable_bl_active) == 0x5000, "Error: Active Bootloader must span exact 0x08000000..0x08004FFF");

    .immutable_bl_staged 0x08005000 :
    {
        KEEP(*(.immutable_bl_staged))
    } > FLASH
    __assert_bl_staged = ASSERT(SIZEOF(.immutable_bl_staged) == 0x5000, "Error: Staged Bootloader must span exact 0x08005000..0x08009FFF");

    /* ---- MUTABLE APPLICATION & C/ASM MODS (0x0800A000..0x0801CBFD) ---- */
    .vectors 0x0800A000 :
    {
        KEEP(*(.vectors))
    } > FLASH

    .app_code :
    {
        KEEP(*(SORT(.app_code.*)))
        *(.text .text.*)
    } > FLASH

    .rodata_app :
    {
        KEEP(*(.rodata_app*))
        . = ALIGN(4);
        KEEP(*(.ad21_hooks))
        *(.rodata .rodata.*)
        . = ALIGN(4);
    } > FLASH

    .irq_stubs :
    {
        KEEP(*(.irq_stubs*))
    } > FLASH

    .lz77_data :
    {
        __iar_lz77_src = .;
        KEEP(*(.lz77_data))
        __iar_lz77_end = .;
    } > FLASH
    __assert_app_fit = ASSERT(ADDR(.lz77_data) + SIZEOF(.lz77_data) <= 0x0801C800, "Error: Application code + rodata + LZ77 overflows into 0x0801C800 SW-bootloader sentinel page");

    /* ---- IMMUTABLE SENTINEL, 11 KiB NVM, LAST PAGE & FIXED TRAILER (from immutable_nvm_and_last_page.s) ---- */
    .immutable_sentinel 0x0801CBFE :
    {
        KEEP(*(.immutable_sentinel))
    } > FLASH
    __assert_sentinel = ASSERT(SIZEOF(.immutable_sentinel) == 0x2, "Error: App sentinel must span exact 0x0801CBFE..0x0801CBFF");

    .immutable_nvm_reserved 0x0801CC00 :
    {
        KEEP(*(.immutable_nvm_reserved))
    } > FLASH
    __assert_nvm = ASSERT(SIZEOF(.immutable_nvm_reserved) == 0x2C00, "Error: NVM region must span exact 0x0801CC00..0x0801F7FF");

    .immutable_last_page 0x0801F800 :
    {
        KEEP(*(.immutable_last_page))
    } > FLASH
    __assert_last_page = ASSERT(SIZEOF(.immutable_last_page) == 0x07F0, "Error: Factory/preset Last Page must span exact 0x0801F800..0x0801FFEF");

    .immutable_trailer_hdr 0x0801FFF0 :
    {
        KEEP(*(.immutable_trailer_hdr))
    } > FLASH
    __assert_trailer_hdr = ASSERT(SIZEOF(.immutable_trailer_hdr) == 0x6, "Error: Trailer header must span exact 0x0801FFF0..0x0801FFF5");

    /* ---- MUTABLE TRAILER VERSION & CHECKSUM (from 12_tail_and_trailer.s) ---- */
    .trailer_version 0x0801FFF6 :
    {
        KEEP(*(.trailer_version))
    } > FLASH
    __assert_trailer_ver = ASSERT(SIZEOF(.trailer_version) == 0x2, "Error: Trailer version must span exact 0x0801FFF6..0x0801FFF7");

    .immutable_trailer_pad 0x0801FFF8 :
    {
        KEEP(*(.immutable_trailer_pad))
    } > FLASH
    __assert_trailer_pad = ASSERT(SIZEOF(.immutable_trailer_pad) == 0x6, "Error: Trailer pad must span exact 0x0801FFF8..0x0801FFFD");

    .trailer_checksum 0x0801FFFE :
    {
        KEEP(*(.trailer_checksum))
    } > FLASH
    __assert_trailer_sum = ASSERT(SIZEOF(.trailer_checksum) == 0x2, "Error: Trailer checksum must span exact 0x0801FFFE..0x0801FFFF");

    /* Runtime .data template compressed by Pass 1 into sram_data.lz77 (omitted from Flash objcopy) */
    .sram_data 0x20000000 :
    {
        KEEP(*(.sram_data))
    } > SRAM

    /* Modders' zero-initialized C globals placed in upper free SRAM (zeroed by mod_crt_init) */
    .mod_bss 0x20005020 (NOLOAD) :
    {
        . = ALIGN(4);
        __mod_bss_start = .;
        *(.bss .bss.* COMMON)
        . = ALIGN(4);
        __mod_bss_end = .;
    } > SRAM
    __assert_mod_bss = ASSERT(ADDR(.mod_bss) + SIZEOF(.mod_bss) <= 0x20008000, "Error: Mod .bss overflows 32 KiB SRAM");

    .mod_data_forbidden :
    {
        *(.data .data.*)
    } > SRAM
    __assert_no_mod_data = ASSERT(SIZEOF(.mod_data_forbidden) == 0, "Error: Initialized C .data is forbidden; use const or zero-init .bss");

    __iar_lz77_len_x2 = (__iar_lz77_end - __iar_lz77_src) << 1;
}
