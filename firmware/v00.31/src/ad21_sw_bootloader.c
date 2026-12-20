#include "ad21_fw.h"

#define SW_BL_ARMED_MAGIC        0x424F4F54u /* "BOOT" */
#define SW_BL_REBOOT_DELAY_TICKS 2500u       /* 50 ms @ 50 kHz SysTick */

static uint32_t g_sw_bl_reboot_magic;
static uint64_t g_sw_bl_reboot_start_tick;

static uint8_t sw_bl_match_magic(const volatile uint8_t *buf) {
    static const uint8_t kMagic[8] = {'A', 'D', '2', '1', 'B', 'O', 'O', 'T'};
    for (uint32_t i = 0u; i < 8u; ++i) {
        if (buf[i] != kMagic[i]) {
            return 0u;
        }
    }
    return 1u;
}

void mod_sw_bootloader_tick(void) {
    if (g_sw_bl_reboot_magic != SW_BL_ARMED_MAGIC) {
        return;
    }
    const uint64_t now = ad21_read_tick_20us();
    if ((now - g_sw_bl_reboot_start_tick) < (uint64_t)SW_BL_REBOOT_DELAY_TICKS) {
        return;
    }

    /* Disable IRQs, clear valid-app sentinel page 0x0801C800..0x0801CBFF, then reset.
     * Stock immutable bootloader checks *(0x0801CBFE/F) == 0xFF and enters Upgrade mode. */
    __asm__ volatile("cpsid i" ::: "memory");
    FLASH_Unlock();
    FLASH_ClearFlag(0x34u);
    FLASH_ErasePage(AD21_SENTINEL_PAGE_ADDR);
    FLASH_ClearFlag(0x34u);
    FLASH_Lock();
    __asm__ volatile("dsb" ::: "memory");
    AD21_SCB_AIRCR = AD21_SCB_AIRCR_RESET;
    for (;;) {
    }
}

uint8_t mod_sw_bootloader_handle_hid(const volatile uint8_t *rx, uint8_t *tx) {
    if (rx[2] == 0xC4u) {
        tx[2] = 0xE4u;
        usbd_send_ep(0x81u, tx, 32u);
        return 1u;
    }
    if (rx[2] == 0xB0u) {
        if (sw_bl_match_magic(&rx[3])) {
            static const uint8_t kMagic[8] = {'A', 'D', '2', '1', 'B', 'O', 'O', 'T'};
            tx[2] = 0xF0u;
            for (uint32_t i = 0u; i < 8u; ++i) {
                tx[3u + i] = kMagic[i];
            }
            usbd_send_ep(0x81u, tx, 32u);
            g_sw_bl_reboot_start_tick = ad21_read_tick_20us();
            g_sw_bl_reboot_magic = SW_BL_ARMED_MAGIC;
        } else {
            tx[2] = 0xE0u;
            usbd_send_ep(0x81u, tx, 32u);
        }
        return 1u;
    }
    return 0u;
}
