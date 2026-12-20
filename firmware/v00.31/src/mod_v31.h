#ifndef MOD_V31_H
#define MOD_V31_H

#include <stdint.h>

/* Active RAM 128-byte pad velocity LUT referenced by 05_timers_adc_pads_and_favs.s */
extern uint8_t g_v31_pad_vel_lut[128];

/* Lifecycle hooks (08_usb_core_and_main.s) */
void mod_v31_early_init(void);
void mod_v31_post_boot_sync(void);
void mod_v31_tick(void);

/* Button & keybed hooks (03_buttons_factory_and_snake.s, 01_keybed_and_arp.s) */
uint8_t mod_v31_on_btn_press(uint8_t btn_id);
uint8_t mod_v31_on_btn_release(uint8_t btn_id);
void mod_v31_on_post_fav_release(void);
uint8_t mod_v31_on_key(uint8_t key_idx, uint8_t *key_state);

/* Arp / Note Repeat / Tap Tempo hooks (01_keybed_and_arp.s, 05_timers_adc_pads_and_favs.s) */
void keybed_dispatch_note_event(void); /* K2: arp_rebuild_note_list (modes 0..5 x oct 1..4) */
void mod_v31_on_arp_note_on_isr(int16_t note, uint8_t vel);
void mod_v31_on_arp_note_off_isr(int16_t note);
void mod_v31_on_nr_gate_isr(uint8_t gate_on);
void mod_v31_on_tap_tempo(void);

/* Pad FSR hooks (05_timers_adc_pads_and_favs.s) */
uint8_t mod_v31_on_pad_hit_isr(uint8_t pad_idx, uint8_t vel);
uint8_t mod_v31_on_pad_rel_isr(uint8_t pad_idx);
uint8_t mod_v31_on_at_skip_pad(uint8_t pad_idx);
void mod_v31_on_fav_loaded(void);

/* Encoder, Knobs, Master Volume & SAM hooks (06_usb_class_pots_and_oled_drv.s, 04_oled_ui_and_sam2635.s) */
uint8_t mod_v31_on_encoder_pre(int8_t delta);
void mod_v31_on_bpm_changed(void);
void mod_v31_set_master_volume(uint8_t vol);
void mod_v31_on_internal_sounds_changed(uint8_t on);
uint8_t mod_v31_oled_owns_screen(void);
void *mod_v31_knob_takeover_ptr(void *stock_ptr, uint8_t int_on, uint8_t bank, uint8_t knob);
void mod_v31_knob_send_fx_cc(uint8_t cc, uint8_t val);
void mod_v31_arm_drum_fx_takeover(void);
void mod_v31_load_sam_default_fx(void);

#endif /* MOD_V31_H */
