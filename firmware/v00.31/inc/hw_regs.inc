@ Auto-generated hardware MMIO, SYSMEM, and fixed-partition constants (AT32F415RBT7 AD21)

.equ FLASH_BL_MARKER_ACTIVE        , 0x08004FFF  @ Active Bootloader end / integrity marker (0x06)
.equ FLASH_BL_STAGED_BASE          , 0x08005000  @ Staged Bootloader copy start (0x08005000..0x08009FFF)
.equ FLASH_BL_MARKER_STAGED        , 0x08009FFF  @ Staged Bootloader end / integrity marker (0x06)
.equ FLASH_NVM_START               , 0x0801CC00  @ 11 KiB User Favorites NVM start (0x0801CC00..0x0801F7FF)
.equ FLASH_FAV_SLOTS_BASE          , 0x0801D000  @ Favorites Flash page base (8 x 1 KiB pages, Slots 1..8)
.equ FLASH_SETTINGS_BACKUP         , 0x0801F000  @ 2 KiB Settings/Calibration Backup page (0x0801F000..0x0801F7FF)
.equ FLASH_SETTINGS_BACKUP_FLAG6   , 0x0801F006  @ Backup page validity byte +6
.equ FLASH_SETTINGS_BACKUP_FLAG7   , 0x0801F007  @ Backup page validity byte +7
.equ FLASH_SETTINGS_BACKUP_LAYOUT  , 0x0801F7F5  @ Backup page layout marker (+0x7F5 == 0x10)
.equ FLASH_LAST_PAGE               , 0x0801F800  @ 2 KiB Primary Factory Settings, Serials & Defaults (0x0801F800)
.equ FLASH_TRAILER_LAYOUT          , 0x0801FFF5  @ Trailer settings layout byte (0x10)
.equ FLASH_TRAILER_VER_MAJ         , 0x0801FFF6  @ Trailer BCD major version byte (0x00)
.equ FLASH_TRAILER_VER_MIN         , 0x0801FFF7  @ Trailer BCD minor version byte (0x23 in v00.23, 0x24 in v00.24)
.equ FLASH_OB_KEY1                 , 0x1FFFAC00  @ Option-byte / unlock magic prefix
.equ SYSMEM_FLASH_SIZE             , 0x1FFFF7E0  @ AT32F415 internal Flash size in KiB (u32 read -> 128)
.equ SYSMEM_UID_BASE               , 0x1FFFF7E8  @ 96-bit AT32F415 Unique Device ID word 0
.equ SYSMEM_UID_W0_HI              , 0x1FFFF7EA  @ Unique Device ID +2 (unaligned read)
.equ SYSMEM_UID_W1                 , 0x1FFFF7EC  @ Unique Device ID word 1
.equ USD_BASE                      , 0x1FFFF800  @ User System Data (Option Bytes base)
.equ USD_DATA0                     , 0x1FFFF804  @ User System Data byte DATA0 (0x1FFFF804)
.equ USD_DATA1                     , 0x1FFFF806  @ User System Data byte DATA1 (0x1FFFF806; EPP0..3 start at 0x1FFFF808)
.equ NVIC_VECTTAB_TBLOFF_MASK      , 0x1FFFFF80  @ SCB->VTOR TBLOFF 29-bit address mask (~0xE000007F in fn_0801666e)
.equ HW_TMR3_BASE                  , 0x40000400  @ TMR3 base (10 kHz / 100 us system timer)
.equ HW_TMR4_BASE                  , 0x40000800  @ TMR4 base
.equ HW_TMR5_BASE                  , 0x40000C00  @ TMR5 base
.equ HW_SPI2_BASE                  , 0x40003800  @ SPI2 base (OLED SSD1306 3 MHz TX)
.equ HW_SPI2_DT                    , 0x4000380C  @ SPI2 data register (TX byte / DMA1_Ch5 CPADDR target)
.equ HW_PWC_LDO_ERRATA             , 0x40007050  @ AT32F415 PWC LDO tuning/errata register (+0x50)
.equ HW_IOMUX_REMAP                , 0x40010004  @ IOMUX_REMAP (SWJ_CFG + USART1/SPI1 remap)
.equ HW_IOMUX_REMAP2               , 0x4001001C  @ IOMUX_REMAP2
.equ HW_IOMUX_REMAP3               , 0x40010020  @ IOMUX_REMAP3
.equ HW_IOMUX_REMAP4               , 0x40010024  @ IOMUX_REMAP4
.equ HW_IOMUX_REMAP5               , 0x40010028  @ IOMUX_REMAP5
.equ HW_IOMUX_REMAP6               , 0x4001002C  @ IOMUX_REMAP6
.equ HW_IOMUX_REMAP7               , 0x40010030  @ IOMUX_REMAP7
.equ HW_IOMUX_REMAP8               , 0x40010034  @ IOMUX_REMAP8
.equ HW_GPIOA_BASE                 , 0x40010800  @ GPIOA (PA0..2 ADC muxes, PA3..4 Enc, PA5 Batt, PA6 Sust, PA15 AMP_MUTE)
.equ HW_GPIOB_BASE                 , 0x40010C00  @ GPIOB (PB0..2 Mux, PB3..5 SPI1 LEDs, PB6..7 USART1, PB8..9 BtnCols, PB10..15 OLED/SRCLR)
.equ HW_GPIOC_BASE                 , 0x40011000  @ GPIOC (PC0..7 Keybed Cols out, PC8..15 Matrix Rows in)
.equ HW_GPIOD_BASE                 , 0x40011400  @ GPIOD (PD2 SAM2635 RESET_N active-LOW)
.equ HW_ADC1_BASE                  , 0x40012400  @ ADC1 (Pad FSRs, Knobs K1..K4, Volume, Joystick X/Y, Battery PA5)
.equ HW_ADC1_ODT                   , 0x4001244C  @ ADC1 regular conversion data register (DMA1_Ch1 CPADDR source)
.equ HW_TMR1_BASE                  , 0x40012C00  @ TMR1 base
.equ HW_SPI1_BASE                  , 0x40013000  @ SPI1 base (74HC595 24-LED shift chain)
.equ HW_SPI1_DT                    , 0x4001300C  @ SPI1 data register (DMA1_Ch3 CPADDR target)
.equ HW_USART1_BASE                , 0x40013800  @ USART1 base (31,250 bps MIDI to/from SAM2635)
.equ HW_USART1_DT                  , 0x40013804  @ USART1 data register (DMA1_Ch4 CPADDR target)
.equ HW_DMA1_STS                   , 0x40020000  @ DMA1 interrupt status register (TC1=0x2, TC3=0x200, TC4=0x2000, TC5=0x20000)
.equ HW_DMA1_CLR                   , 0x40020004  @ DMA1 interrupt flag clear register
.equ HW_DMA1_CH1_CTRL              , 0x40020008  @ DMA1 Channel 1 CTRL (ADC1 -> RAM_ADC_DMA_RAW)
.equ HW_DMA1_CH1_MADDR             , 0x40020014  @ DMA1 Channel 1 CMADDR
.equ HW_DMA1_CH2_CTRL              , 0x4002001C  @ DMA1 Channel 2 CTRL
.equ HW_DMA1_CH3_CTRL              , 0x40020030  @ DMA1 Channel 3 CTRL (LED PWM SPI1 TX)
.equ HW_DMA1_CH3_MADDR             , 0x4002003C  @ DMA1 Channel 3 CMADDR
.equ HW_DMA1_CH4_CTRL              , 0x40020044  @ DMA1 Channel 4 CTRL (SAM2635 USART1 TX)
.equ HW_DMA1_CH4_MADDR             , 0x40020050  @ DMA1 Channel 4 CMADDR
.equ HW_DMA1_CH5_CTRL              , 0x40020058  @ DMA1 Channel 5 CTRL (SSD1306 SPI2 TX)
.equ HW_DMA1_CH5_MADDR             , 0x40020064  @ DMA1 Channel 5 CMADDR
.equ HW_DMA1_CH6_CTRL              , 0x4002006C  @ DMA1 Channel 6 CTRL
.equ HW_DMA1_CH7_CTRL              , 0x40020080  @ DMA1 Channel 7 CTRL
.equ HW_DMA2_STS                   , 0x40020400  @ DMA2 interrupt status
.equ HW_DMA2_CLR                   , 0x40020404  @ DMA2 interrupt clear
.equ HW_DMA2_CH1_CTRL              , 0x40020408  @ DMA2 Channel 1 CTRL
.equ HW_DMA2_CH2_CTRL              , 0x4002041C  @ DMA2 Channel 2 CTRL
.equ HW_DMA2_CH3_CTRL              , 0x40020430  @ DMA2 Channel 3 CTRL
.equ HW_DMA2_CH4_CTRL              , 0x40020444  @ DMA2 Channel 4 CTRL
.equ HW_DMA2_CH5_CTRL              , 0x40020458  @ DMA2 Channel 5 CTRL
.equ HW_CRM_CTRL                   , 0x40021000  @ CRM clock control register (HEXTEN/PLLEN/ready bits)
.equ HW_CRM_CFG                    , 0x40021004  @ CRM clock configuration register
.equ HW_CRM_CLKINT                 , 0x40021008  @ CRM clock interrupt register
.equ HW_CRM_AHBEN                  , 0x40021014  @ CRM AHB peripheral clock enable
.equ HW_CRM_APB2EN                 , 0x40021018  @ CRM APB2 peripheral clock enable
.equ HW_CRM_APB1EN                 , 0x4002101C  @ CRM APB1 peripheral clock enable
.equ HW_CRM_MISC1                  , 0x4002102C  @ CRM MISC1 / PLL multi register
.equ HW_CRM_MISC2                  , 0x40021030  @ CRM MISC2
.equ HW_FLASH_PSR                  , 0x40022000  @ FLASH performance/wait-state control (PSR)
.equ HW_FLASH_UNLOCK               , 0x40022004  @ FLASH bank 1 unlock register (KEY1=0x45670123, KEY2=0xCDEF89AB)
.equ HW_FLASH_USD_UNLOCK           , 0x40022008  @ FLASH USD unlock register
.equ HW_FLASH_STS                  , 0x4002200C  @ FLASH status register
.equ HW_FLASH_CTRL                 , 0x40022010  @ FLASH control register (PG=1, PER=2, STRT=0x40, LOCK=0x80)
.equ HW_FLASH_ADDR                 , 0x40022014  @ FLASH target address register
.equ HW_FLASH_USD_STS              , 0x4002201C  @ FLASH USD status / option bits
.equ PPB_SYSTICK_CTRL              , 0xE000E010  @ SysTick Control and Status Register
.equ PPB_SYSTICK_LOAD              , 0xE000E014  @ SysTick Reload Value Register (959 -> 50 kHz @ 48 MHz)
.equ PPB_SYSTICK_VAL               , 0xE000E018  @ SysTick Current Value Register
.equ PPB_NVIC_ISER0                , 0xE000E100  @ NVIC Interrupt Set-Enable Register 0
.equ PPB_NVIC_ICER0                , 0xE000E180  @ NVIC Interrupt Clear-Enable Register 0
.equ PPB_NVIC_IPR0                 , 0xE000E400  @ NVIC Interrupt Priority Register 0
.equ PPB_SCB_VTOR                  , 0xE000ED08  @ System Control Block Vector Table Offset Register (0x0800A000)
.equ PPB_SCB_AIRCR                 , 0xE000ED0C  @ Application Interrupt and Reset Control Register
.equ PPB_SCB_SHPR1                 , 0xE000ED18  @ System Handler Priority Registers
.equ PPB_DBGMCU_IDCODE             , 0xE0042000  @ AT32F415 MCU IDCODE / revision register
