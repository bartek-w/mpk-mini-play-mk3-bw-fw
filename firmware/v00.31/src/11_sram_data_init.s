@ =============================================================================
@ 11_sram_data_init.s — Initialized .data section template (0x20000000..0x20000430, 1073 B)
@ Assembled to ELF .sram_data -> Pass 1 extracts & compresses via IAR LZ77 into sram_data.lz77.
@ All 183 Flash pointers and the internal SRAM pointer update automatically if code shifts.
@ =============================================================================
.syntax unified
.cpu cortex-m4
.thumb

.section .sram_data, "a", %progbits
.global __sram_data_template_start
__sram_data_template_start:

@ SRAM 0x20000000: Mutable 27x8 OLED status/battery background backup buffer (v00.31 D4: keep {27, 8} header, zero 30 B payload)
sram_ram_factory_cal_consts:
    .byte 0x1B, 0x08
    .zero 30  @ +0x002..+0x01F (populated at runtime before first restore in stock_fn_0801171c)

@ SRAM 0x20000020: String pointer table for Arp/NR divisions ('1/4  '..'1/32T')
sram_ram_time_div_str_ptrs:
    .word ro_str_1_4_0801b93c              @ +0x020: RO data ptr (0x0801B93C)
    .word ro_str_1_4t_0801b944             @ +0x024: RO data ptr (0x0801B944)
    .word ro_str_1_8_0801b94c              @ +0x028: RO data ptr (0x0801B94C)
    .word ro_str_1_8t_0801b954             @ +0x02C: RO data ptr (0x0801B954)
    .word ro_str_1_16_0801b95c             @ +0x030: RO data ptr (0x0801B95C)
    .word ro_str_1_16t_0801b964            @ +0x034: RO data ptr (0x0801B964)
    .word ro_str_1_32_0801b96c             @ +0x038: RO data ptr (0x0801B96C)
    .word ro_str_1_32t_0801b974            @ +0x03C: RO data ptr (0x0801B974)

@ SRAM 0x20000040: String pointer table for Arp modes ('UP '..'RND')
sram_ram_arp_mode_str_ptrs:
    .word ro_str_up_0801bbe4               @ +0x040: RO data ptr (0x0801BBE4)
    .word ro_str_dwn_0801bbe8              @ +0x044: RO data ptr (0x0801BBE8)
    .word ro_str_exc_0801bbec              @ +0x048: RO data ptr (0x0801BBEC)
    .word ro_str_inc_0801bbf0              @ +0x04C: RO data ptr (0x0801BBF0)
    .word ro_str_ord_0801bbf4              @ +0x050: RO data ptr (0x0801BBF4)
    .word ro_str_rnd_0801bbf8              @ +0x054: RO data ptr (0x0801BBF8)

@ SRAM 0x20000058: Default keybed Break->Make velocity curve breakpoints [4800,1000,400,140]
sram_ram_keybed_curve_ticks:
    .byte 0xC0, 0x12, 0xE8, 0x03, 0x90, 0x01, 0x8C, 0x00  @ +0x058

@ SRAM 0x20000060: Keybed velocity interpolation targets [120, 64, 32, 0]
sram_ram_keybed_vel_points:
    .byte 0x78, 0x40, 0x20, 0x00  @ +0x060

@ SRAM 0x20000064: Pointer table of 128 Roland GS / SAM2635 melodic voice names
sram_ram_gm_voice_str_ptrs:
    .word ro_str_grand_piano_1_0801b2fc    @ +0x064: RO data ptr (0x0801B2FC)
    .word ro_str_bright_piano_2_0801b018   @ +0x068: RO data ptr (0x0801B018)
    .word ro_str_el_grd_piano_3_0801b02c   @ +0x06C: RO data ptr (0x0801B02C)
    .word ro_str_honky_tonk_piano_0801b040 @ +0x070: RO data ptr (0x0801B040)
    .word ro_str_el_piano_1_0801b6d4       @ +0x074: RO data ptr (0x0801B6D4)
    .word ro_str_el_piano_2_0801b6e0       @ +0x078: RO data ptr (0x0801B6E0)
    .word ro_str_harpsichord_0801b6ec      @ +0x07C: RO data ptr (0x0801B6EC)
    .word ro_str_clavi_0801bae4            @ +0x080: RO data ptr (0x0801BAE4)
    .word ro_str_celesta_0801baec          @ +0x084: RO data ptr (0x0801BAEC)
    .word ro_str_glockenspiel_0801b30c     @ +0x088: RO data ptr (0x0801B30C)
    .word ro_str_music_box_0801b6f8        @ +0x08C: RO data ptr (0x0801B6F8)
    .word ro_str_vibraphone_0801b704       @ +0x090: RO data ptr (0x0801B704)
    .word ro_str_marimba_0801baf4          @ +0x094: RO data ptr (0x0801BAF4)
    .word ro_str_xylophone_0801b710        @ +0x098: RO data ptr (0x0801B710)
    .word ro_str_tubular_bells_0801b31c    @ +0x09C: RO data ptr (0x0801B31C)
    .word ro_str_santur_0801bafc           @ +0x0A0: RO data ptr (0x0801BAFC)
    .word ro_str_drawbar_organ_0801b32c    @ +0x0A4: RO data ptr (0x0801B32C)
    .word ro_str_percussive_organ_0801b054 @ +0x0A8: RO data ptr (0x0801B054)
    .word ro_str_rock_organ_0801b71c       @ +0x0AC: RO data ptr (0x0801B71C)
    .word ro_str_church_organ_0801b33c     @ +0x0B0: RO data ptr (0x0801B33C)
    .word ro_str_reed_organ_0801b728       @ +0x0B4: RO data ptr (0x0801B728)
    .word ro_str_accordion_french_0801b068 @ +0x0B8: RO data ptr (0x0801B068)
    .word ro_str_harmonica_0801b734        @ +0x0BC: RO data ptr (0x0801B734)
    .word ro_str_tango_accordion_0801b34c  @ +0x0C0: RO data ptr (0x0801B34C)
    .word ro_str_ac_guitar_nylon_0801b07c  @ +0x0C4: RO data ptr (0x0801B07C)
    .word ro_str_ac_guitar_steel_0801b090  @ +0x0C8: RO data ptr (0x0801B090)
    .word ro_str_el_guitar_jazz_0801b0a4   @ +0x0CC: RO data ptr (0x0801B0A4)
    .word ro_str_el_guitar_clean_0801b0b8  @ +0x0D0: RO data ptr (0x0801B0B8)
    .word ro_str_el_guitar_muted_0801b0cc  @ +0x0D4: RO data ptr (0x0801B0CC)
    .word ro_str_overdrive_guitar_0801b0e0 @ +0x0D8: RO data ptr (0x0801B0E0)
    .word ro_str_distortion_guitar_0801b0f4 @ +0x0DC: RO data ptr (0x0801B0F4)
    .word ro_str_guitar_harmonics_0801b108 @ +0x0E0: RO data ptr (0x0801B108)
    .word ro_str_acoustic_bass_0801b35c    @ +0x0E4: RO data ptr (0x0801B35C)
    .word ro_str_finger_bass_0801b740      @ +0x0E8: RO data ptr (0x0801B740)
    .word ro_str_picked_bass_0801b74c      @ +0x0EC: RO data ptr (0x0801B74C)
    .word ro_str_fretless_bass_0801b36c    @ +0x0F0: RO data ptr (0x0801B36C)
    .word ro_str_slap_bass_1_0801b758      @ +0x0F4: RO data ptr (0x0801B758)
    .word ro_str_slap_bass_2_0801b764      @ +0x0F8: RO data ptr (0x0801B764)
    .word ro_str_synth_bass_1_0801b37c     @ +0x0FC: RO data ptr (0x0801B37C)
    .word ro_str_synth_bass_2_0801b38c     @ +0x100: RO data ptr (0x0801B38C)
    .word ro_str_violin_0801bb04           @ +0x104: RO data ptr (0x0801BB04)
    .word ro_str_viola_0801bb0c            @ +0x108: RO data ptr (0x0801BB0C)
    .word ro_str_cello_0801bb14            @ +0x10C: RO data ptr (0x0801BB14)
    .word ro_str_contrabass_0801b770       @ +0x110: RO data ptr (0x0801B770)
    .word ro_str_tremolo_strings_0801b39c  @ +0x114: RO data ptr (0x0801B39C)
    .word ro_str_pizzicato_strings_0801b11c @ +0x118: RO data ptr (0x0801B11C)
    .word ro_str_orchestral_harp_0801b3ac  @ +0x11C: RO data ptr (0x0801B3AC)
    .word ro_str_timpani_0801bb1c          @ +0x120: RO data ptr (0x0801BB1C)
    .word ro_str_string_ensemble_1_0801b130 @ +0x124: RO data ptr (0x0801B130)
    .word ro_str_string_ensemble_2_0801b144 @ +0x128: RO data ptr (0x0801B144)
    .word ro_str_synth_strings_1_0801b3bc  @ +0x12C: RO data ptr (0x0801B3BC)
    .word ro_str_synth_strings_2_0801b3cc  @ +0x130: RO data ptr (0x0801B3CC)
    .word ro_str_choir_aahs_0801b77c       @ +0x134: RO data ptr (0x0801B77C)
    .word ro_str_voice_oohs_0801b788       @ +0x138: RO data ptr (0x0801B788)
    .word ro_str_synth_voice_0801b794      @ +0x13C: RO data ptr (0x0801B794)
    .word ro_str_orchestra_hit_0801b3dc    @ +0x140: RO data ptr (0x0801B3DC)
    .word ro_str_trumpet_0801bb24          @ +0x144: RO data ptr (0x0801BB24)
    .word ro_str_trombone_0801b7a0         @ +0x148: RO data ptr (0x0801B7A0)
    .word ro_str_tuba_0801bb2c             @ +0x14C: RO data ptr (0x0801BB2C)
    .word ro_str_muted_trumpet_0801b3ec    @ +0x150: RO data ptr (0x0801B3EC)
    .word ro_str_french_horn_0801b7ac      @ +0x154: RO data ptr (0x0801B7AC)
    .word ro_str_brass_section_0801b3fc    @ +0x158: RO data ptr (0x0801B3FC)
    .word ro_str_synth_brass_1_0801b40c    @ +0x15C: RO data ptr (0x0801B40C)
    .word ro_str_synth_brass_2_0801b41c    @ +0x160: RO data ptr (0x0801B41C)
    .word ro_str_soprano_sax_0801b7b8      @ +0x164: RO data ptr (0x0801B7B8)
    .word ro_str_alto_sax_0801b7c4         @ +0x168: RO data ptr (0x0801B7C4)
    .word ro_str_tenor_sax_0801b7d0        @ +0x16C: RO data ptr (0x0801B7D0)
    .word ro_str_baritone_sax_0801b42c     @ +0x170: RO data ptr (0x0801B42C)
    .word ro_str_oboe_0801bb34             @ +0x174: RO data ptr (0x0801BB34)
    .word ro_str_english_horn_0801b43c     @ +0x178: RO data ptr (0x0801B43C)
    .word ro_str_bassoon_0801bb3c          @ +0x17C: RO data ptr (0x0801BB3C)
    .word ro_str_clarinet_0801b7dc         @ +0x180: RO data ptr (0x0801B7DC)
    .word ro_str_piccolo_0801bb44          @ +0x184: RO data ptr (0x0801BB44)
    .word ro_str_flute_0801bb4c            @ +0x188: RO data ptr (0x0801BB4C)
    .word ro_str_recorder_0801b7e8         @ +0x18C: RO data ptr (0x0801B7E8)
    .word ro_str_pan_flute_0801b7f4        @ +0x190: RO data ptr (0x0801B7F4)
    .word ro_str_blown_bottle_0801b44c     @ +0x194: RO data ptr (0x0801B44C)
    .word ro_str_shakuhachi_0801b800       @ +0x198: RO data ptr (0x0801B800)
    .word ro_str_whistle_0801bb54          @ +0x19C: RO data ptr (0x0801BB54)
    .word ro_str_ocarina_0801bb5c          @ +0x1A0: RO data ptr (0x0801BB5C)
    .word ro_str_lead_1_square_0801b45c    @ +0x1A4: RO data ptr (0x0801B45C)
    .word ro_str_lead_2_sawtooth_0801b158  @ +0x1A8: RO data ptr (0x0801B158)
    .word ro_str_lead_3_calliope_0801b16c  @ +0x1AC: RO data ptr (0x0801B16C)
    .word ro_str_lead_4_chiff_0801b46c     @ +0x1B0: RO data ptr (0x0801B46C)
    .word ro_str_lead_5_charang_0801b180   @ +0x1B4: RO data ptr (0x0801B180)
    .word ro_str_lead_6_voice_0801b47c     @ +0x1B8: RO data ptr (0x0801B47C)
    .word ro_str_lead_7_fifths_0801b48c    @ +0x1BC: RO data ptr (0x0801B48C)
    .word ro_str_lead_8_bass_lead_0801b194 @ +0x1C0: RO data ptr (0x0801B194)
    .word ro_str_pad_1_fantasia_0801b1a8   @ +0x1C4: RO data ptr (0x0801B1A8)
    .word ro_str_pad_2_warm_0801b49c       @ +0x1C8: RO data ptr (0x0801B49C)
    .word ro_str_pad_3_polysynth_0801b1bc  @ +0x1CC: RO data ptr (0x0801B1BC)
    .word ro_str_pad_4_choir_0801b4ac      @ +0x1D0: RO data ptr (0x0801B4AC)
    .word ro_str_pad_5_bowed_0801b4bc      @ +0x1D4: RO data ptr (0x0801B4BC)
    .word ro_str_pad_6_metallic_0801b1d0   @ +0x1D8: RO data ptr (0x0801B1D0)
    .word ro_str_pad_7_halo_0801b4cc       @ +0x1DC: RO data ptr (0x0801B4CC)
    .word ro_str_pad_8_sweep_0801b4dc      @ +0x1E0: RO data ptr (0x0801B4DC)
    .word ro_str_fx_1_rain_0801b80c        @ +0x1E4: RO data ptr (0x0801B80C)
    .word ro_str_fx_2_soundtrack_0801b1e4  @ +0x1E8: RO data ptr (0x0801B1E4)
    .word ro_str_fx_3_crystal_0801b4ec     @ +0x1EC: RO data ptr (0x0801B4EC)
    .word ro_str_fx_4_atmosphere_0801b1f8  @ +0x1F0: RO data ptr (0x0801B1F8)
    .word ro_str_fx_5_brightness_0801b20c  @ +0x1F4: RO data ptr (0x0801B20C)
    .word ro_str_fx_6_goblins_0801b4fc     @ +0x1F8: RO data ptr (0x0801B4FC)
    .word ro_str_fx_7_echoes_0801b50c      @ +0x1FC: RO data ptr (0x0801B50C)
    .word ro_str_fx_8_sci_fi_0801b51c      @ +0x200: RO data ptr (0x0801B51C)
    .word ro_str_sitar_0801bb64            @ +0x204: RO data ptr (0x0801BB64)
    .word ro_str_banjo_0801bb6c            @ +0x208: RO data ptr (0x0801BB6C)
    .word ro_str_shamisen_0801b818         @ +0x20C: RO data ptr (0x0801B818)
    .word ro_str_koto_0801bb74             @ +0x210: RO data ptr (0x0801BB74)
    .word ro_str_kalimba_0801bb7c          @ +0x214: RO data ptr (0x0801BB7C)
    .word ro_str_bag_pipe_0801b824         @ +0x218: RO data ptr (0x0801B824)
    .word ro_str_fiddle_0801bb84           @ +0x21C: RO data ptr (0x0801BB84)
    .word ro_str_shanai_0801bb8c           @ +0x220: RO data ptr (0x0801BB8C)
    .word ro_str_tinkle_bell_0801b830      @ +0x224: RO data ptr (0x0801B830)
    .word ro_str_agogo_0801bb94            @ +0x228: RO data ptr (0x0801BB94)
    .word ro_str_steel_drums_0801b83c      @ +0x22C: RO data ptr (0x0801B83C)
    .word ro_str_woodblock_0801b848        @ +0x230: RO data ptr (0x0801B848)
    .word ro_str_taiko_drum_0801b854       @ +0x234: RO data ptr (0x0801B854)
    .word ro_str_melodic_tom_0801b860      @ +0x238: RO data ptr (0x0801B860)
    .word ro_str_synth_drum_0801b86c       @ +0x23C: RO data ptr (0x0801B86C)
    .word ro_str_reverse_cymbal_0801b52c   @ +0x240: RO data ptr (0x0801B52C)
    .word ro_str_gt_fret_noise_0801b53c    @ +0x244: RO data ptr (0x0801B53C)
    .word ro_str_breath_noise_0801b54c     @ +0x248: RO data ptr (0x0801B54C)
    .word ro_str_seashore_0801b878         @ +0x24C: RO data ptr (0x0801B878)
    .word ro_str_bird_tweet_0801b884       @ +0x250: RO data ptr (0x0801B884)
    .word ro_str_teleph_ring_0801b55c      @ +0x254: RO data ptr (0x0801B55C)
    .word ro_str_helicopter_0801b890       @ +0x258: RO data ptr (0x0801B890)
    .word ro_str_applause_0801b89c         @ +0x25C: RO data ptr (0x0801B89C)
    .word ro_str_gunshot_0801bb9c          @ +0x260: RO data ptr (0x0801BB9C)

@ SRAM 0x20000264: Pointer table of 10 GM/GS drum kit names ('Std. Set'..'CM-64/32')
sram_ram_drum_kit_str_ptrs:
    .word ro_str_std_set_0801b8a8          @ +0x264: RO data ptr (0x0801B8A8)
    .word ro_str_room_set_0801b8b4         @ +0x268: RO data ptr (0x0801B8B4)
    .word ro_str_power_set_0801b8c0        @ +0x26C: RO data ptr (0x0801B8C0)
    .word ro_str_elec_set_0801b8cc         @ +0x270: RO data ptr (0x0801B8CC)
    .word ro_str_tr808_set_0801b8d8        @ +0x274: RO data ptr (0x0801B8D8)
    .word ro_str_jazz_0801bba4             @ +0x278: RO data ptr (0x0801BBA4)
    .word ro_str_brush_0801bbac            @ +0x27C: RO data ptr (0x0801BBAC)
    .word ro_str_orchestra_0801b8e4        @ +0x280: RO data ptr (0x0801B8E4)
    .word ro_str_sfx_set_0801bbb4          @ +0x284: RO data ptr (0x0801BBB4)
    .word ro_str_cm_64_32_0801b8f0         @ +0x288: RO data ptr (0x0801B8F0)

@ SRAM 0x2000028C: SystemCoreClock initialized to 0x02DC6C00 (48,000,000 Hz); deref'd by C9>=10 fault
sram_ram_system_core_clock:
    .byte 0x00, 0x6C, 0xDC, 0x02  @ +0x28C

@ SRAM 0x20000290: CRM AHB/APB prescaler shift tables
sram_ram_ahb_apb_prescalers:
    .byte 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x01, 0x02, 0x03, 0x04, 0x06, 0x07, 0x08, 0x09  @ +0x290

@ SRAM 0x200002A0: OTGFS USB device class handler vtable (init/clear/setup/in/out)
sram_ram_usbd_class_cb:
    .word usbd_ad21_class_init             @ +0x2A0: Thumb fn ptr (0x08014381)
    .word fn_080143e2                      @ +0x2A4: Thumb fn ptr (0x080143E3)
    .word fn_0801440a                      @ +0x2A8: Thumb fn ptr (0x0801440B)
    .byte 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00  @ +0x2AC
    .word fn_08014468                      @ +0x2B4: Thumb fn ptr (0x08014469)
    .word fn_08014490                      @ +0x2B8: Thumb fn ptr (0x08014491)
    .byte 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00  @ +0x2BC
    .word fn_08014460                      @ +0x2C8: Thumb fn ptr (0x08014461)

@ SRAM 0x200002CC: Full USB Configuration Descriptor (133 B: IF0 HID + IF1 Audio + IF2 MIDI)
sram_ram_usb_config_desc:
    .byte 0x09, 0x02, 0x85, 0x00, 0x03, 0x01, 0x00, 0x80, 0x32, 0x09, 0x04, 0x00, 0x00, 0x02, 0x03, 0x00  @ +0x2CC
    .byte 0x00, 0x00  @ +0x2DC

@ SRAM 0x200002DE: Embedded HID descriptor inside USB Config Descriptor (+0x12)
sram_ram_usb_hid_desc:
    .byte 0x09, 0x21, 0x11, 0x01, 0x00, 0x01, 0x22, 0x34, 0x00, 0x07, 0x05, 0x81, 0x03, 0x20, 0x00, 0x01  @ +0x2DE
    .byte 0x07, 0x05, 0x01, 0x03, 0x20, 0x00, 0x01, 0x09, 0x04, 0x01, 0x00, 0x00, 0x01, 0x01, 0x00, 0x00  @ +0x2EE
    .byte 0x09, 0x24, 0x01, 0x00, 0x01, 0x09, 0x00, 0x01, 0x02, 0x09, 0x04, 0x02, 0x00, 0x02, 0x01, 0x03  @ +0x2FE
    .byte 0x00, 0x00, 0x07, 0x24, 0x01, 0x00, 0x01, 0x41, 0x00, 0x06, 0x24, 0x02, 0x01, 0x01, 0x00, 0x06  @ +0x30E
    .byte 0x24, 0x02, 0x02, 0x02, 0x00, 0x09, 0x24, 0x03, 0x01, 0x03, 0x01, 0x02, 0x01, 0x00, 0x09, 0x24  @ +0x31E
    .byte 0x03, 0x02, 0x04, 0x01, 0x01, 0x01, 0x00, 0x09, 0x05, 0x02, 0x02, 0x20, 0x00, 0x00, 0x00, 0x00  @ +0x32E
    .byte 0x05, 0x25, 0x01, 0x01, 0x01, 0x09, 0x05, 0x83, 0x02, 0x20, 0x00, 0x00, 0x00, 0x00, 0x05, 0x25  @ +0x33E
    .byte 0x01, 0x01, 0x03, 0x00, 0x00, 0x00  @ +0x34E

@ SRAM 0x20000354: HID Vendor Report Descriptor (UsagePage 0xFFA0, 32 B IN/OUT)
sram_ram_usb_hid_report_desc:
    .byte 0x06, 0xA0, 0xFF, 0x09, 0x01, 0xA1, 0x01, 0x09, 0x02, 0xA1, 0x00, 0x06, 0xA1, 0xFF, 0x09, 0x03  @ +0x354
    .byte 0x09, 0x04, 0x15, 0x18, 0x25, 0x7F, 0x35, 0x00, 0x45, 0xFF, 0x75, 0x08, 0x95, 0x20, 0x81, 0x02  @ +0x364
    .byte 0x09, 0x05, 0x09, 0x06, 0x15, 0x80, 0x25, 0x7F, 0x35, 0x00, 0x45, 0xFF, 0x75, 0x08, 0x95, 0x20  @ +0x374
    .byte 0x91, 0x02, 0xC0, 0xC0  @ +0x384

@ SRAM 0x20000388: USB core descriptor/control callback pointer block
sram_ram_usbd_core_ops:
    .word fn_0801982c                      @ +0x388: Thumb fn ptr (0x0801982D)
    .word fn_080198b4                      @ +0x38C: Thumb fn ptr (0x080198B5)
    .word fn_080197da                      @ +0x390: Thumb fn ptr (0x080197DB)
    .word fn_08019a06                      @ +0x394: Thumb fn ptr (0x08019A07)
    .word fn_0801999c                      @ +0x398: Thumb fn ptr (0x0801999D)
    .word fn_080199ea                      @ +0x39C: Thumb fn ptr (0x080199EB)
    .word fn_080199cc                      @ +0x3A0: Thumb fn ptr (0x080199CD)
    .word fn_08019a4a                      @ +0x3A4: Thumb fn ptr (0x08019A4B)
    .word fn_08019a58                      @ +0x3A8: Thumb fn ptr (0x08019A59)
    .word fn_08019a66                      @ +0x3AC: Thumb fn ptr (0x08019A67)
    .word fn_08019a7c                      @ +0x3B0: Thumb fn ptr (0x08019A7D)

@ SRAM 0x200003B4: Pointer to RAM_USBD_CORE_OPS
sram_ram_usbd_core_ops_ptr:
    .word sram_ram_usbd_core_ops           @ +0x3B4: SRAM self-ptr (0x20000388)

@ SRAM 0x200003B8: USBD descriptor getter vtable (device/lang/mfr/prod/sn/cfg)
sram_ram_usbd_desc_cb:
    .word usb_desc_get_device              @ +0x3B8: Thumb fn ptr (0x0801A9F1)
    .word usb_desc_get_langid              @ +0x3BC: Thumb fn ptr (0x0801A9F9)
    .word usb_desc_get_mfr                 @ +0x3C0: Thumb fn ptr (0x0801AA13)
    .word usb_desc_get_product             @ +0x3C4: Thumb fn ptr (0x0801AA01)
    .word usb_desc_get_serial              @ +0x3C8: Thumb fn ptr (0x0801AA25)
    .word usb_desc_get_config_str          @ +0x3CC: Thumb fn ptr (0x0801AA33)
    .word usb_desc_get_interface           @ +0x3D0: Thumb fn ptr (0x0801AA45)

@ SRAM 0x200003D4: USB Device Descriptor (VID=0x09E8, PID=0x0050, bcdDevice @ +12/+13 = 0x200003E0)
sram_ram_usb_device_desc:
    .byte 0x12, 0x01, 0x00, 0x02, 0x00, 0x00, 0x00, 0x40, 0xE8, 0x09, 0x50, 0x00, 0x31, 0x00, 0x01, 0x02  @ +0x3D4
    .byte 0x00, 0x01, 0x00, 0x00  @ +0x3E4

@ SRAM 0x200003E8: USB String 0 LangID Descriptor (0x0409 en-US)
sram_ram_usb_langid_desc:
    .byte 0x04, 0x03, 0x09, 0x04  @ +0x3E8

@ SRAM 0x200003EC: USB Serial Number UTF-16LE string descriptor buffer
sram_ram_usb_serial_str_wide:
    .byte 0x1A, 0x03, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00  @ +0x3EC
    .byte 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00  @ +0x3FC

@ SRAM 0x20000408: USBD user lifecycle callback table
sram_ram_usbd_user_cb:
    .word fn_080147b2                      @ +0x408: Thumb fn ptr (0x080147B3)
    .word fn_080147b4                      @ +0x40C: Thumb fn ptr (0x080147B5)
    .word fn_080147c6                      @ +0x410: Thumb fn ptr (0x080147C7)
    .word fn_080147c8                      @ +0x414: Thumb fn ptr (0x080147C9)
    .word fn_080147ca                      @ +0x418: Thumb fn ptr (0x080147CB)
    .word fn_080147cc                      @ +0x41C: Thumb fn ptr (0x080147CD)
    .word fn_080147ce                      @ +0x420: Thumb fn ptr (0x080147CF)

@ SRAM 0x20000424..0x2000042B: Dead Snake game vars zeroed in place (v00.31 D4)
sram_ram_snake_speed_ms:
    .byte 0x00, 0x00  @ +0x424
sram_ram_snake_tmp_u16:
    .byte 0x00, 0x00  @ +0x426
sram_ram_snake_cell_val:
    .byte 0x00, 0x00  @ +0x428
sram_ram_snake_dir_prev:
    .byte 0x00, 0x00  @ +0x42A

@ SRAM 0x2000042C: Black-key velocity scale factor / 10 (default 9 -> 0.9x; SysEx 0x13)
sram_ram_black_key_scale:
    .byte 0x09  @ +0x42C

@ SRAM 0x2000042D: Arp initialized flag / step index
sram_ram_arp_pending_chord_idx:
    .byte 0x01  @ +0x42D

@ SRAM 0x2000042E: Arp initialized octave tracker
sram_ram_arp_oct_state:
    .byte 0x01  @ +0x42E

@ SRAM 0x2000042F: OLED boot initialization active flag
sram_ram_oled_boot_delay_flag:
    .byte 0x02  @ +0x42F

@ SRAM 0x20000430: USB EP 0x83 MIDI TX idle flag (1=ready, 0=busy)
sram_ram_usb_midi_tx_ready:
    .byte 0x01  @ +0x430
.global __sram_data_template_end
__sram_data_template_end:
