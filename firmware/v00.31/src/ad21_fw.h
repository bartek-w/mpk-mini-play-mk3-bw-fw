#ifndef AD21_FW_H
#define AD21_FW_H

#include <stdint.h>

/* AD21HOOK v1 capability flags */
#define AD21_HOOK_FLAG_SW_BOOTLOADER   (1u << 0)
#define AD21_HOOK_FLAG_NO_SNAKE        (1u << 1)
#define AD21_HOOK_FLAG_NO_FACTORY_TEST (1u << 2)
#define AD21_HOOK_FLAG_REMOTE_DEBUG    (1u << 3)
#define AD21_HOOK_FLAG_SEQUENCER       (1u << 4)
#define AD21_HOOK_FLAG_V28_PLAY_UI     (1u << 5)
#define AD21_HOOK_FLAG_V29_LOOPER      (1u << 6)
#define AD21_HOOK_FLAG_SAM_DIRECT_LAB  (1u << 7)
#define AD21_HOOK_FLAG_V31_LOOPER      (1u << 8)

/* Fixed hardware registers & Cortex-M4 PPB */
#define AD21_SCB_AIRCR          (*(volatile uint32_t *)0xE000ED0Cu)
#define AD21_SCB_AIRCR_RESET    0x05FA0004u

/* Fixed 1 KiB Flash page containing the App-valid sentinel at 0x0801CBFE..0x0801CBFF */
#define AD21_SENTINEL_PAGE_ADDR 0x0801C800u

/* Stock SRAM variables (fixed addresses verified against disasm/inc/sram_map.inc) */
#define AD21_TICK_20US          (*(volatile uint64_t *)0x20003F20u)
#define AD21_USB_HID_RX_BUF     ((volatile uint8_t *)0x20003D98u)
#define AD21_USB_HID_TX_BUF     ((uint8_t *)0x20003DB8u)
#define AD21_USB_HID_RX_FLAG    (*(volatile uint8_t *)0x2000401Au)

/* Linker-provided section boundaries & AD21HOOK metadata */
extern const uint8_t __iar_lz77_end[];
extern uint32_t __mod_bss_start;
extern uint32_t __mod_bss_end;
extern const uint32_t ad21_hook_flags;

/* Stock firmware routines (symbolic across code shifts) */
extern void FLASH_Unlock(void);
extern void fn_080171c2(void);
#define FLASH_Lock fn_080171c2
extern void fn_0801748a(uint32_t flags);
#define FLASH_ClearFlag fn_0801748a
extern uint8_t FLASH_ErasePage(uint32_t page_addr);
extern uint8_t usbd_send_ep(uint8_t ep_addr, const uint8_t *buf, uint16_t len);
extern uint8_t fn_0800c428(uint32_t gpio_base, uint16_t pin_mask);

/* SAM2635, USB-MIDI, LED, OLED & Play-mode helpers (symbolic, verified ABIs) */
extern void sam_uart_enqueue(uint8_t len, const uint8_t *buf);
extern void sam_set_internal_sounds(uint8_t on);
extern void sam_select_voice_or_kit(uint8_t is_drum, uint8_t idx);
extern void sam_set_master_volume(uint8_t vol);
extern void sam_sync_preset_fx(uint8_t reset_defaults);
extern void usb_midi_send_note_on(uint8_t ch, int16_t note, uint8_t vel);
extern void usb_midi_send_note_off(uint8_t ch, int16_t note, uint8_t vel);
extern void usb_midi_send_cc(uint8_t ch, uint8_t cc, uint8_t val);
extern void usb_midi_send_pb(uint8_t ch, uint16_t pb14);
extern void led_set_brightness(uint8_t led, uint8_t level);
extern void led_clear_all(void);
extern void fn_0800e05c(uint8_t led, uint8_t blinks, uint32_t period_lo, uint32_t period_hi, uint8_t final_lvl);
extern void fn_0800e09e(uint8_t led, uint8_t level);
extern void arp_toggle_on_off(uint8_t on);
extern void oled_clear_vram(void);
extern void oled_draw_string(uint16_t x, uint16_t y, const char *str, const void *font_desc, uint16_t scroll);
extern void fn_0800fbe0(void);
extern void fn_08010c04(uint8_t is_drum, uint8_t idx);

/* Verified stock read-only LUTs (relocatable across builds) */
extern const uint8_t ro_drum_kit_pc_lut[];
extern const uint8_t ro_pad_led_lut[];
extern const uint8_t ro_pad_vel_lut[];
extern const uint8_t ro_pad_curve_aux_lut[];
extern const uint8_t ro_oled_font_5x8_desc[];
extern const uint8_t ro_knob_adc_lut[];

/* Shared mod startup & debug hooks */
extern void mod_crt_init(void);
extern uint16_t mod_adc_get_channel(uint8_t ch);
extern uint8_t mod_read_sustain_pin(uint32_t gpio_base, uint16_t pin_mask);

/* Shared SW Bootloader helpers for v00.26+ */
extern void mod_sw_bootloader_tick(void);
extern uint8_t mod_sw_bootloader_handle_hid(const volatile uint8_t *rx, uint8_t *tx);

static inline uint64_t ad21_read_tick_20us(void) {
    const volatile uint32_t *p = (const volatile uint32_t *)0x20003F20u;
    uint32_t hi1;
    uint32_t lo;
    uint32_t hi2;
    do {
        hi1 = p[1];
        lo = p[0];
        hi2 = p[1];
    } while (hi1 != hi2);
    return ((uint64_t)hi1 << 32u) | (uint64_t)lo;
}

#endif /* AD21_FW_H */
