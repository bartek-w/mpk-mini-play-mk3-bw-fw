@ =============================================================================
@ 10_rodata_and_irq_stubs.s — .rodata UI strings, LUTs, descriptors & 61 IRQ stubs
@ v00.31 (D4, R2, K6): dead/duplicate strings removed; byte-only strings 1-byte packed
@ =============================================================================
.syntax unified
.cpu cortex-m4
.thumb

.section .rodata_app, "a", %progbits
    .p2align 2

@ ---- Strictly 4-byte aligned descriptors, ldrd/ldr templates, SysEx & LUTs ----
.global ro_oled_font_5x8_desc
ro_oled_font_5x8_desc:  @ SSD1306 Font 5x8 descriptor {0x7E200805, ptr ro_font_5x8_bitmap}
    .byte 0x05, 0x08, 0x20, 0x7E
    .word ro_font_5x8_bitmap       @ Relocatable ptr to bitmap (0x0801A814)
.global ro_str_bpm_ext_0801b98c
ro_str_bpm_ext_0801b98c:  @ 0x0801B98C: "BPM:EXT"
    .byte 0x42, 0x50, 0x4D, 0x3A, 0x45, 0x58, 0x54, 0x00
.global ro_str_arp_off_0801b9ac
ro_str_arp_off_0801b9ac:  @ 0x0801B9AC: "ARP Off"
    .byte 0x41, 0x52, 0x50, 0x20, 0x4F, 0x66, 0x66, 0x00
.global ro_str_oct_0_0801b9bc
ro_str_oct_0_0801b9bc:  @ 0x0801B9BC: "OCT:0"
    .byte 0x4F, 0x43, 0x54, 0x3A, 0x30, 0x00, 0x00, 0x00
.global ro_str_lat_off_0801b9c4
ro_str_lat_off_0801b9c4:  @ 0x0801B9C4: "LAT:Off"
    .byte 0x4C, 0x41, 0x54, 0x3A, 0x4F, 0x66, 0x66, 0x00
.global ro_midi_sam_pc_tmpl_a
ro_midi_sam_pc_tmpl_a:  @ SAM2635 Ch1 Bank0+PC template: B0 00 00 C0 00 (0x08011D4C)
    .byte 0xB0, 0x00, 0x00, 0xC0, 0x00, 0x00, 0x00, 0x00
.global ro_str_50_0801bc08
ro_str_50_0801bc08:  @ 0x0801BC08: "50%"
    .byte 0x35, 0x30, 0x25, 0x00
.global ro_str_000_0801bc10
ro_str_000_0801bc10:  @ 0x0801BC10: "000"
    .byte 0x30, 0x30, 0x30, 0x00
.global ro_keybed_black_key_mask
ro_keybed_black_key_mask:  @ 25-key chromatic black-key bitmask (0x0054A54A; bit i=1 for black keys)
    .byte 0x4A, 0xA5, 0x54, 0x00

.global ro_sysex_sam_codec_vol_0db_boot
ro_sysex_sam_codec_vol_0db_boot:  @ SAM2635 SysEx Port 0x12=0x0079 (0 dB Boot Init, ING=-27 dB, OUTG=0x39)
    .byte 0xF0, 0x00, 0x20, 0x00, 0x00, 0x00, 0x12, 0x33, 0x77, 0x12, 0x00, 0x00, 0x07, 0x09, 0x00, 0xF7
.global ro_sysex_univ_master_vol_127
ro_sysex_univ_master_vol_127:  @ Universal Realtime Master Volume = 127 (F0 7F 7F 04 01 00 7F F7)
    .byte 0xF0, 0x7F, 0x7F, 0x04, 0x01, 0x00, 0x7F, 0xF7
.global ro_drum_kit_pc_lut
ro_drum_kit_pc_lut:  @ 10 GS Drum Kit Program Change numbers [0,8,16,24,25,32,40,48,56,127] + pad
    .byte 0x00, 0x08, 0x10, 0x18, 0x19, 0x20, 0x28, 0x30, 0x38, 0x7F, 0x00, 0x00
.global ro_arp_swing_and_note_map
ro_arp_swing_and_note_map:  @ Arp Swing % lookup [50,55,59,61,64] & secondary function map
    .byte 0x01, 0x02, 0x03, 0x04, 0x06, 0x07, 0x08, 0x09
.global ro_data_0801b934
ro_data_0801b934:  @ 0x0801B934: hex:02 04 06 08 02 0c 08 10
    .byte 0x02, 0x04, 0x06, 0x08, 0x02, 0x0C, 0x08, 0x10
.global ro_knob_adc_lut
ro_knob_adc_lut:  @ Analog mux ADC channel LUT for K1..K4 + Volume [15,10,9,8,11] + pad
    .byte 0x0F, 0x0A, 0x09, 0x08, 0x0B, 0x00, 0x00, 0x00
.global ro_oled_resync_cmd_2s
ro_oled_resync_cmd_2s:  @ SSD1306 2.0 s origin resync command prefix (D3 00 00 10; 5th byte 0x40 in next block / DMA reads 5 B from 0x0801BACC: D3 00 00 10 40)
    .byte 0xD3, 0x00, 0x00, 0x10
@ [v31-audit] ro_data_0801bad0: DO NOT DELETE OR MOVE! Supplies byte 5 (0x40) for 5-byte DMA from ro_oled_resync_cmd_2s!
.global ro_data_0801bad0
ro_data_0801bad0:  @ 0x0801BAD0: "@"
    .byte 0x40, 0x00, 0x00, 0x00
.global ro_pad_adc_lut
ro_pad_adc_lut:  @ Analog mux ADC channel LUT for Pads 1..8 [1,3,2,0,7,4,5,6]
    .byte 0x01, 0x03, 0x02, 0x00, 0x07, 0x04, 0x05, 0x06
.global ro_pad_led_lut
ro_pad_led_lut:  @ 74HC595 LED index LUT for Pads 1..8 [17,18,19,16,20,21,22,23]
    .byte 0x11, 0x12, 0x13, 0x10, 0x14, 0x15, 0x16, 0x17

@ ---- 1-byte packed byte-read-only ASCII strings (128 GM + 10 Drums + UI/USB/Div/Mode) ----
.global ro_str_device_configuration_0801af9c
ro_str_device_configuration_0801af9c: .asciz "Device Configuration"
.global ro_str_to_load_favorite_0801afb4
ro_str_to_load_favorite_0801afb4: .asciz "To load Favorite"
.global ro_str_to_store_favorite_0801afc8
ro_str_to_store_favorite_0801afc8: .asciz "To store Favorite"
.global ro_str_bright_piano_2_0801b018
ro_str_bright_piano_2_0801b018: .asciz "(Bright) Piano 2"
.global ro_str_el_grd_piano_3_0801b02c
ro_str_el_grd_piano_3_0801b02c: .asciz "(El. Grd) Piano 3"
.global ro_str_honky_tonk_piano_0801b040
ro_str_honky_tonk_piano_0801b040: .asciz "Honky-tonk Piano"
.global ro_str_percussive_organ_0801b054
ro_str_percussive_organ_0801b054: .asciz "Percussive Organ"
.global ro_str_accordion_french_0801b068
ro_str_accordion_french_0801b068: .asciz "Accordion (French)"
.global ro_str_ac_guitar_nylon_0801b07c
ro_str_ac_guitar_nylon_0801b07c: .asciz "Ac. Guitar (Nylon)"
.global ro_str_ac_guitar_steel_0801b090
ro_str_ac_guitar_steel_0801b090: .asciz "Ac. Guitar (Steel)"
.global ro_str_el_guitar_jazz_0801b0a4
ro_str_el_guitar_jazz_0801b0a4: .asciz "El. Guitar (Jazz)"
.global ro_str_el_guitar_clean_0801b0b8
ro_str_el_guitar_clean_0801b0b8: .asciz "El. Guitar (Clean)"
.global ro_str_el_guitar_muted_0801b0cc
ro_str_el_guitar_muted_0801b0cc: .asciz "El. Guitar (Muted)"
.global ro_str_overdrive_guitar_0801b0e0
ro_str_overdrive_guitar_0801b0e0: .asciz "Overdrive Guitar"
.global ro_str_distortion_guitar_0801b0f4
ro_str_distortion_guitar_0801b0f4: .asciz "Distortion Guitar"
.global ro_str_guitar_harmonics_0801b108
ro_str_guitar_harmonics_0801b108: .asciz "Guitar Harmonics"
.global ro_str_pizzicato_strings_0801b11c
ro_str_pizzicato_strings_0801b11c: .asciz "Pizzicato Strings"
.global ro_str_string_ensemble_1_0801b130
ro_str_string_ensemble_1_0801b130: .asciz "String Ensemble 1"
.global ro_str_string_ensemble_2_0801b144
ro_str_string_ensemble_2_0801b144: .asciz "String Ensemble 2"
.global ro_str_lead_2_sawtooth_0801b158
ro_str_lead_2_sawtooth_0801b158: .asciz "Lead 2 (Sawtooth)"
.global ro_str_lead_3_calliope_0801b16c
ro_str_lead_3_calliope_0801b16c: .asciz "Lead 3 (Calliope)"
.global ro_str_lead_5_charang_0801b180
ro_str_lead_5_charang_0801b180: .asciz "Lead 5 (Charang)"
.global ro_str_lead_8_bass_lead_0801b194
ro_str_lead_8_bass_lead_0801b194: .asciz "Lead 8 (Bass Lead)"
.global ro_str_pad_1_fantasia_0801b1a8
ro_str_pad_1_fantasia_0801b1a8: .asciz "Pad 1 (Fantasia)"
.global ro_str_pad_3_polysynth_0801b1bc
ro_str_pad_3_polysynth_0801b1bc: .asciz "Pad 3 (Polysynth)"
.global ro_str_pad_6_metallic_0801b1d0
ro_str_pad_6_metallic_0801b1d0: .asciz "Pad 6 (Metallic)"
.global ro_str_fx_2_soundtrack_0801b1e4
ro_str_fx_2_soundtrack_0801b1e4: .asciz "FX 2 (Soundtrack)"
.global ro_str_fx_4_atmosphere_0801b1f8
ro_str_fx_4_atmosphere_0801b1f8: .asciz "FX 4 (Atmosphere)"
.global ro_str_fx_5_brightness_0801b20c
ro_str_fx_5_brightness_0801b20c: .asciz "FX 5 (Brightness)"
.global ro_str_mpk_mini_play_mk3_0801b220
ro_str_mpk_mini_play_mk3_0801b220: .asciz "MPK mini Play mk3"
.global ro_str_akai_professional_0801b234
ro_str_akai_professional_0801b234: .asciz "Akai Professional"
.global ro_str_device_interface_0801b248
ro_str_device_interface_0801b248: .asciz "Device Interface"
.global ro_str_release_time_0801b29c
ro_str_release_time_0801b29c: .asciz "Release Time"
.global ro_str_grand_piano_1_0801b2fc
ro_str_grand_piano_1_0801b2fc: .asciz "(Grand) Piano 1"
.global ro_str_glockenspiel_0801b30c
ro_str_glockenspiel_0801b30c: .asciz "Glockenspiel"
.global ro_str_tubular_bells_0801b31c
ro_str_tubular_bells_0801b31c: .asciz "Tubular Bells"
.global ro_str_drawbar_organ_0801b32c
ro_str_drawbar_organ_0801b32c: .asciz "Drawbar Organ"
.global ro_str_church_organ_0801b33c
ro_str_church_organ_0801b33c: .asciz "Church Organ"
.global ro_str_tango_accordion_0801b34c
ro_str_tango_accordion_0801b34c: .asciz "Tango Accordion"
.global ro_str_acoustic_bass_0801b35c
ro_str_acoustic_bass_0801b35c: .asciz "Acoustic Bass"
.global ro_str_fretless_bass_0801b36c
ro_str_fretless_bass_0801b36c: .asciz "Fretless Bass"
.global ro_str_synth_bass_1_0801b37c
ro_str_synth_bass_1_0801b37c: .asciz "Synth Bass 1"
.global ro_str_synth_bass_2_0801b38c
ro_str_synth_bass_2_0801b38c: .asciz "Synth Bass 2"
.global ro_str_tremolo_strings_0801b39c
ro_str_tremolo_strings_0801b39c: .asciz "Tremolo Strings"
.global ro_str_orchestral_harp_0801b3ac
ro_str_orchestral_harp_0801b3ac: .asciz "Orchestral Harp"
.global ro_str_synth_strings_1_0801b3bc
ro_str_synth_strings_1_0801b3bc: .asciz "Synth Strings 1"
.global ro_str_synth_strings_2_0801b3cc
ro_str_synth_strings_2_0801b3cc: .asciz "Synth Strings 2"
.global ro_str_orchestra_hit_0801b3dc
ro_str_orchestra_hit_0801b3dc: .asciz "Orchestra Hit"
.global ro_str_muted_trumpet_0801b3ec
ro_str_muted_trumpet_0801b3ec: .asciz "Muted Trumpet"
.global ro_str_brass_section_0801b3fc
ro_str_brass_section_0801b3fc: .asciz "Brass Section"
.global ro_str_synth_brass_1_0801b40c
ro_str_synth_brass_1_0801b40c: .asciz "Synth Brass 1"
.global ro_str_synth_brass_2_0801b41c
ro_str_synth_brass_2_0801b41c: .asciz "Synth Brass 2"
.global ro_str_baritone_sax_0801b42c
ro_str_baritone_sax_0801b42c: .asciz "Baritone Sax"
.global ro_str_english_horn_0801b43c
ro_str_english_horn_0801b43c: .asciz "English Horn"
.global ro_str_blown_bottle_0801b44c
ro_str_blown_bottle_0801b44c: .asciz "Blown Bottle"
.global ro_str_lead_1_square_0801b45c
ro_str_lead_1_square_0801b45c: .asciz "Lead 1 (Square)"
.global ro_str_lead_4_chiff_0801b46c
ro_str_lead_4_chiff_0801b46c: .asciz "Lead 4 (Chiff)"
.global ro_str_lead_6_voice_0801b47c
ro_str_lead_6_voice_0801b47c: .asciz "Lead 6 (Voice)"
.global ro_str_lead_7_fifths_0801b48c
ro_str_lead_7_fifths_0801b48c: .asciz "Lead 7 (Fifths)"
.global ro_str_pad_2_warm_0801b49c
ro_str_pad_2_warm_0801b49c: .asciz "Pad 2 (Warm)"
.global ro_str_pad_4_choir_0801b4ac
ro_str_pad_4_choir_0801b4ac: .asciz "Pad 4 (Choir)"
.global ro_str_pad_5_bowed_0801b4bc
ro_str_pad_5_bowed_0801b4bc: .asciz "Pad 5 (Bowed)"
.global ro_str_pad_7_halo_0801b4cc
ro_str_pad_7_halo_0801b4cc: .asciz "Pad 7 (Halo)"
.global ro_str_pad_8_sweep_0801b4dc
ro_str_pad_8_sweep_0801b4dc: .asciz "Pad 8 (Sweep)"
.global ro_str_fx_3_crystal_0801b4ec
ro_str_fx_3_crystal_0801b4ec: .asciz "FX 3 (Crystal)"
.global ro_str_fx_6_goblins_0801b4fc
ro_str_fx_6_goblins_0801b4fc: .asciz "FX 6 (Goblins)"
.global ro_str_fx_7_echoes_0801b50c
ro_str_fx_7_echoes_0801b50c: .asciz "FX 7 (Echoes)"
.global ro_str_fx_8_sci_fi_0801b51c
ro_str_fx_8_sci_fi_0801b51c: .asciz "FX 8 (Sci-fi)"
.global ro_str_reverse_cymbal_0801b52c
ro_str_reverse_cymbal_0801b52c: .asciz "Reverse Cymbal"
.global ro_str_gt_fret_noise_0801b53c
ro_str_gt_fret_noise_0801b53c: .asciz "Gt. Fret Noise"
.global ro_str_breath_noise_0801b54c
ro_str_breath_noise_0801b54c: .asciz "Breath Noise"
.global ro_str_teleph_ring_0801b55c
ro_str_teleph_ring_0801b55c: .asciz "Teleph. Ring"
.global ro_str_note_repeat_0801b5d8
ro_str_note_repeat_0801b5d8: .asciz "NOTE REPEAT"
.global ro_str_press_a_pad_0801b5e4
ro_str_press_a_pad_0801b5e4: .asciz "Press a pad"
.global ro_str_resonance_0801b62c
ro_str_resonance_0801b62c: .asciz "Resonance"
.global ro_str_reverb_amt_0801b638
ro_str_reverb_amt_0801b638: .asciz "Reverb Amt"
.global ro_str_chorus_amt_0801b644
ro_str_chorus_amt_0801b644: .asciz "Chorus Amt"
.global ro_str_attack_time_0801b650
ro_str_attack_time_0801b650: .asciz "Attack Time"
.global ro_str_el_piano_1_0801b6d4
ro_str_el_piano_1_0801b6d4: .asciz "El. Piano 1"
.global ro_str_el_piano_2_0801b6e0
ro_str_el_piano_2_0801b6e0: .asciz "El. Piano 2"
.global ro_str_harpsichord_0801b6ec
ro_str_harpsichord_0801b6ec: .asciz "Harpsichord"
.global ro_str_music_box_0801b6f8
ro_str_music_box_0801b6f8: .asciz "Music Box"
.global ro_str_vibraphone_0801b704
ro_str_vibraphone_0801b704: .asciz "Vibraphone"
.global ro_str_xylophone_0801b710
ro_str_xylophone_0801b710: .asciz "Xylophone"
.global ro_str_rock_organ_0801b71c
ro_str_rock_organ_0801b71c: .asciz "Rock Organ"
.global ro_str_reed_organ_0801b728
ro_str_reed_organ_0801b728: .asciz "Reed Organ"
.global ro_str_harmonica_0801b734
ro_str_harmonica_0801b734: .asciz "Harmonica"
.global ro_str_finger_bass_0801b740
ro_str_finger_bass_0801b740: .asciz "Finger Bass"
.global ro_str_picked_bass_0801b74c
ro_str_picked_bass_0801b74c: .asciz "Picked Bass"
.global ro_str_slap_bass_1_0801b758
ro_str_slap_bass_1_0801b758: .asciz "Slap Bass 1"
.global ro_str_slap_bass_2_0801b764
ro_str_slap_bass_2_0801b764: .asciz "Slap Bass 2"
.global ro_str_contrabass_0801b770
ro_str_contrabass_0801b770: .asciz "Contrabass"
.global ro_str_choir_aahs_0801b77c
ro_str_choir_aahs_0801b77c: .asciz "Choir Aahs"
.global ro_str_voice_oohs_0801b788
ro_str_voice_oohs_0801b788: .asciz "Voice Oohs"
.global ro_str_synth_voice_0801b794
ro_str_synth_voice_0801b794: .asciz "Synth Voice"
.global ro_str_trombone_0801b7a0
ro_str_trombone_0801b7a0: .asciz "Trombone"
.global ro_str_french_horn_0801b7ac
ro_str_french_horn_0801b7ac: .asciz "French Horn"
.global ro_str_soprano_sax_0801b7b8
ro_str_soprano_sax_0801b7b8: .asciz "Soprano Sax"
.global ro_str_alto_sax_0801b7c4
ro_str_alto_sax_0801b7c4: .asciz "Alto Sax"
.global ro_str_tenor_sax_0801b7d0
ro_str_tenor_sax_0801b7d0: .asciz "Tenor Sax"
.global ro_str_clarinet_0801b7dc
ro_str_clarinet_0801b7dc: .asciz "Clarinet"
.global ro_str_recorder_0801b7e8
ro_str_recorder_0801b7e8: .asciz "Recorder"
.global ro_str_pan_flute_0801b7f4
ro_str_pan_flute_0801b7f4: .asciz "Pan Flute"
.global ro_str_shakuhachi_0801b800
ro_str_shakuhachi_0801b800: .asciz "Shakuhachi"
.global ro_str_fx_1_rain_0801b80c
ro_str_fx_1_rain_0801b80c: .asciz "FX 1 (Rain)"
.global ro_str_shamisen_0801b818
ro_str_shamisen_0801b818: .asciz "Shamisen"
.global ro_str_bag_pipe_0801b824
ro_str_bag_pipe_0801b824: .asciz "Bag Pipe"
.global ro_str_tinkle_bell_0801b830
ro_str_tinkle_bell_0801b830: .asciz "Tinkle Bell"
.global ro_str_steel_drums_0801b83c
ro_str_steel_drums_0801b83c: .asciz "Steel Drums"
.global ro_str_woodblock_0801b848
ro_str_woodblock_0801b848: .asciz "Woodblock"
.global ro_str_taiko_drum_0801b854
ro_str_taiko_drum_0801b854: .asciz "Taiko Drum"
.global ro_str_melodic_tom_0801b860
ro_str_melodic_tom_0801b860: .asciz "Melodic Tom"
.global ro_str_synth_drum_0801b86c
ro_str_synth_drum_0801b86c: .asciz "Synth Drum"
.global ro_str_seashore_0801b878
ro_str_seashore_0801b878: .asciz "Seashore"
.global ro_str_bird_tweet_0801b884
ro_str_bird_tweet_0801b884: .asciz "Bird Tweet"
.global ro_str_helicopter_0801b890
ro_str_helicopter_0801b890: .asciz "Helicopter"
.global ro_str_applause_0801b89c
ro_str_applause_0801b89c: .asciz "Applause"
.global ro_str_std_set_0801b8a8
ro_str_std_set_0801b8a8: .asciz "Std. Set"
.global ro_str_room_set_0801b8b4
ro_str_room_set_0801b8b4: .asciz "Room Set"
.global ro_str_power_set_0801b8c0
ro_str_power_set_0801b8c0: .asciz "Power Set"
.global ro_str_elec_set_0801b8cc
ro_str_elec_set_0801b8cc: .asciz "Elec. Set"
.global ro_str_tr808_set_0801b8d8
ro_str_tr808_set_0801b8d8: .asciz "Tr808 Set"
.global ro_str_orchestra_0801b8e4
ro_str_orchestra_0801b8e4: .asciz "Orchestra"
.global ro_str_cm_64_32_0801b8f0
ro_str_cm_64_32_0801b8f0: .asciz "CM-64/32"
.global ro_str_1_4_0801b93c
ro_str_1_4_0801b93c: .asciz "1/4  "
.global ro_str_1_4t_0801b944
ro_str_1_4t_0801b944: .asciz "1/4T "
.global ro_str_1_8_0801b94c
ro_str_1_8_0801b94c: .asciz "1/8  "
.global ro_str_1_8t_0801b954
ro_str_1_8t_0801b954: .asciz "1/8T "
.global ro_str_1_16_0801b95c
ro_str_1_16_0801b95c: .asciz "1/16 "
.global ro_str_1_16t_0801b964
ro_str_1_16t_0801b964: .asciz "1/16T"
.global ro_str_1_32_0801b96c
ro_str_1_32_0801b96c: .asciz "1/32 "
.global ro_str_1_32t_0801b974
ro_str_1_32t_0801b974: .asciz "1/32T"
.global ro_str_filter_0801b9fc
ro_str_filter_0801b9fc: .asciz "Filter"
.global ro_str_eq_low_0801ba04
ro_str_eq_low_0801ba04: .asciz "EQ Low"
.global ro_str_eq_high_0801ba0c
ro_str_eq_high_0801ba0c: .asciz "EQ High"
.global ro_str_clavi_0801bae4
ro_str_clavi_0801bae4: .asciz "Clavi"
.global ro_str_celesta_0801baec
ro_str_celesta_0801baec: .asciz "Celesta"
.global ro_str_marimba_0801baf4
ro_str_marimba_0801baf4: .asciz "Marimba"
.global ro_str_santur_0801bafc
ro_str_santur_0801bafc: .asciz "Santur"
.global ro_str_violin_0801bb04
ro_str_violin_0801bb04: .asciz "Violin"
.global ro_str_viola_0801bb0c
ro_str_viola_0801bb0c: .asciz "Viola"
.global ro_str_cello_0801bb14
ro_str_cello_0801bb14: .asciz "Cello"
.global ro_str_timpani_0801bb1c
ro_str_timpani_0801bb1c: .asciz "Timpani"
.global ro_str_trumpet_0801bb24
ro_str_trumpet_0801bb24: .asciz "Trumpet"
.global ro_str_tuba_0801bb2c
ro_str_tuba_0801bb2c: .asciz "Tuba"
.global ro_str_oboe_0801bb34
ro_str_oboe_0801bb34: .asciz "Oboe"
.global ro_str_bassoon_0801bb3c
ro_str_bassoon_0801bb3c: .asciz "Bassoon"
.global ro_str_piccolo_0801bb44
ro_str_piccolo_0801bb44: .asciz "Piccolo"
.global ro_str_flute_0801bb4c
ro_str_flute_0801bb4c: .asciz "Flute"
.global ro_str_whistle_0801bb54
ro_str_whistle_0801bb54: .asciz "Whistle"
.global ro_str_ocarina_0801bb5c
ro_str_ocarina_0801bb5c: .asciz "Ocarina"
.global ro_str_sitar_0801bb64
ro_str_sitar_0801bb64: .asciz "Sitar"
.global ro_str_banjo_0801bb6c
ro_str_banjo_0801bb6c: .asciz "Banjo"
.global ro_str_koto_0801bb74
ro_str_koto_0801bb74: .asciz "Koto"
.global ro_str_kalimba_0801bb7c
ro_str_kalimba_0801bb7c: .asciz "Kalimba"
.global ro_str_fiddle_0801bb84
ro_str_fiddle_0801bb84: .asciz "Fiddle"
.global ro_str_shanai_0801bb8c
ro_str_shanai_0801bb8c: .asciz "Shanai"
.global ro_str_agogo_0801bb94
ro_str_agogo_0801bb94: .asciz "Agogo"
.global ro_str_gunshot_0801bb9c
ro_str_gunshot_0801bb9c: .asciz "Gunshot"
.global ro_str_jazz_0801bba4
ro_str_jazz_0801bba4: .asciz "Jazz"
.global ro_str_brush_0801bbac
ro_str_brush_0801bbac: .asciz "Brush"
.global ro_str_sfx_set_0801bbb4
ro_str_sfx_set_0801bbb4: .asciz "SFX Set"
.global ro_str_up_0801bbe4
ro_str_up_0801bbe4: .asciz "UP "
.global ro_str_dwn_0801bbe8
ro_str_dwn_0801bbe8: .asciz "DWN"
.global ro_str_exc_0801bbec
ro_str_exc_0801bbec: .asciz "EXC"
.global ro_str_inc_0801bbf0
ro_str_inc_0801bbf0: .asciz "INC"
.global ro_str_ord_0801bbf4
ro_str_ord_0801bbf4: .asciz "ORD"
.global ro_str_rnd_0801bbf8
ro_str_rnd_0801bbf8: .asciz "RND"
    .p2align 2

@ =============================================================================
@ 61 Default Weak Interrupt Handler Infinite-Loop Stubs (b.w .)
@ =============================================================================
.section .irq_stubs, "ax", %progbits
    .p2align 2

.global NMI_Handler_stub
.thumb_func
NMI_Handler_stub:
.global HardFault_Handler_stub
.thumb_func
HardFault_Handler_stub:
.global MemManage_Handler_stub
.thumb_func
MemManage_Handler_stub:
.global BusFault_Handler_stub
.thumb_func
BusFault_Handler_stub:
.global UsageFault_Handler_stub
.thumb_func
UsageFault_Handler_stub:
.global SVC_Handler_stub
.thumb_func
SVC_Handler_stub:
.global DebugMon_Handler_stub
.thumb_func
DebugMon_Handler_stub:
.global PendSV_Handler_stub
.thumb_func
PendSV_Handler_stub:
.global IRQ0_Stub_stub
.thumb_func
IRQ0_Stub_stub:
.global IRQ1_Stub_stub
.thumb_func
IRQ1_Stub_stub:
.global IRQ2_Stub_stub
.thumb_func
IRQ2_Stub_stub:
.global IRQ3_Stub_stub
.thumb_func
IRQ3_Stub_stub:
.global IRQ4_Stub_stub
.thumb_func
IRQ4_Stub_stub:
.global IRQ5_Stub_stub
.thumb_func
IRQ5_Stub_stub:
.global IRQ6_Stub_stub
.thumb_func
IRQ6_Stub_stub:
.global IRQ7_Stub_stub
.thumb_func
IRQ7_Stub_stub:
.global IRQ8_Stub_stub
.thumb_func
IRQ8_Stub_stub:
.global IRQ9_Stub_stub
.thumb_func
IRQ9_Stub_stub:
.global IRQ10_Stub_stub
.thumb_func
IRQ10_Stub_stub:
.global IRQ11_Stub_stub
.thumb_func
IRQ11_Stub_stub:
.global IRQ12_Stub_stub
.thumb_func
IRQ12_Stub_stub:
.global IRQ13_Stub_stub
.thumb_func
IRQ13_Stub_stub:
.global IRQ14_Stub_stub
.thumb_func
IRQ14_Stub_stub:
.global IRQ15_Stub_stub
.thumb_func
IRQ15_Stub_stub:
.global IRQ16_Stub_stub
.thumb_func
IRQ16_Stub_stub:
.global IRQ17_Stub_stub
.thumb_func
IRQ17_Stub_stub:
.global IRQ18_Stub_stub
.thumb_func
IRQ18_Stub_stub:
.global IRQ19_Stub_stub
.thumb_func
IRQ19_Stub_stub:
.global IRQ20_Stub_stub
.thumb_func
IRQ20_Stub_stub:
.global IRQ21_Stub_stub
.thumb_func
IRQ21_Stub_stub:
.global IRQ22_Stub_stub
.thumb_func
IRQ22_Stub_stub:
.global IRQ23_Stub_stub
.thumb_func
IRQ23_Stub_stub:
.global IRQ24_Stub_stub
.thumb_func
IRQ24_Stub_stub:
.global IRQ25_Stub_stub
.thumb_func
IRQ25_Stub_stub:
.global IRQ26_Stub_stub
.thumb_func
IRQ26_Stub_stub:
.global IRQ27_Stub_stub
.thumb_func
IRQ27_Stub_stub:
.global IRQ28_Stub_stub
.thumb_func
IRQ28_Stub_stub:
.global IRQ30_Stub_stub
.thumb_func
IRQ30_Stub_stub:
.global IRQ31_Stub_stub
.thumb_func
IRQ31_Stub_stub:
.global IRQ32_Stub_stub
.thumb_func
IRQ32_Stub_stub:
.global IRQ33_Stub_stub
.thumb_func
IRQ33_Stub_stub:
.global IRQ34_Stub_stub
.thumb_func
IRQ34_Stub_stub:
.global IRQ35_Stub_stub
.thumb_func
IRQ35_Stub_stub:
.global IRQ36_Stub_stub
.thumb_func
IRQ36_Stub_stub:
.global IRQ38_Stub_stub
.thumb_func
IRQ38_Stub_stub:
.global IRQ39_Stub_stub
.thumb_func
IRQ39_Stub_stub:
.global IRQ40_Stub_stub
.thumb_func
IRQ40_Stub_stub:
.global IRQ41_Stub_stub
.thumb_func
IRQ41_Stub_stub:
.global IRQ42_Stub_stub
.thumb_func
IRQ42_Stub_stub:
.global IRQ49_Stub_stub
.thumb_func
IRQ49_Stub_stub:
.global IRQ50_Stub_stub
.thumb_func
IRQ50_Stub_stub:
.global IRQ52_Stub_stub
.thumb_func
IRQ52_Stub_stub:
.global IRQ53_Stub_stub
.thumb_func
IRQ53_Stub_stub:
.global IRQ56_Stub_stub
.thumb_func
IRQ56_Stub_stub:
.global IRQ57_Stub_stub
.thumb_func
IRQ57_Stub_stub:
.global IRQ58_Stub_stub
.thumb_func
IRQ58_Stub_stub:
.global IRQ59_Stub_stub
.thumb_func
IRQ59_Stub_stub:
.global IRQ70_Stub_stub
.thumb_func
IRQ70_Stub_stub:
.global IRQ71_Stub_stub
.thumb_func
IRQ71_Stub_stub:
.global IRQ72_Stub_stub
.thumb_func
IRQ72_Stub_stub:
.global IRQ75_Stub_stub
.thumb_func
IRQ75_Stub_stub:
    b.n .
    .p2align 2
