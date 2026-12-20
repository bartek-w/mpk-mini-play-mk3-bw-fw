@ Auto-generated complete 32 KiB SRAM map (0x20000000..0x20007FFF)
.equ RAM_DATA_START,                0x20000000
.equ RAM_DATA_SIZE,                 0x00000431
.equ RAM_BSS_START,                 0x20000434
.equ RAM_BSS_END,                   0x2000401C
.equ RAM_BSS_SIZE,                  0x00003BE8  @ 15,336 B cleared by __iar_zero_init3

.equ RAM_FACTORY_CAL_CONSTS        , 0x20000000  @ [.data] 32 B: Mutable 27x8 OLED status/battery glyph buffer initialized from Flash (identical to ro_oled_inline_icon 0x0801AEE4)
.equ RAM_TIME_DIV_STR_PTRS         , 0x20000020  @ [.data] 8 x ptr (32 B): String pointer table for Arp/NR divisions ('1/4  '..'1/32T')
.equ RAM_ARP_MODE_STR_PTRS         , 0x20000040  @ [.data] 6 x ptr (24 B): String pointer table for Arp modes ('UP '..'RND')
.equ RAM_KEYBED_CURVE_TICKS        , 0x20000058  @ [.data] 4 x u16 (8 B): Default keybed Break->Make velocity curve breakpoints [4800,1000,400,140]
.equ RAM_KEYBED_VEL_POINTS         , 0x20000060  @ [.data] 4 x u8 (4 B): Keybed velocity interpolation targets [120, 64, 32, 0]
.equ RAM_GM_VOICE_STR_PTRS         , 0x20000064  @ [.data] 128 x ptr (512 B): Pointer table of 128 Roland GS / SAM2635 melodic voice names
.equ RAM_DRUM_KIT_STR_PTRS         , 0x20000264  @ [.data] 10 x ptr (40 B): Pointer table of 10 GM/GS drum kit names ('Std. Set'..'CM-64/32')
.equ RAM_SYSTEM_CORE_CLOCK         , 0x2000028C  @ [.data] u32 (4 B): SystemCoreClock initialized to 0x02DC6C00 (48,000,000 Hz); deref'd by C9>=10 fault
.equ RAM_AHB_APB_PRESCALERS        , 0x20000290  @ [.data] 16 B: CRM AHB/APB prescaler shift tables
.equ RAM_USBD_CLASS_CB             , 0x200002A0  @ [.data] 44 B: OTGFS USB device class handler vtable (init/clear/setup/in/out)
.equ RAM_USB_CONFIG_DESC           , 0x200002CC  @ [.data] 133 B: Full USB Configuration Descriptor (133 B: IF0 HID + IF1 Audio + IF2 MIDI)
.equ RAM_USB_HID_DESC              , 0x200002DE  @ [.data] 9 B: Embedded HID descriptor inside USB Config Descriptor (+0x12)
.equ RAM_USB_HID_REPORT_DESC       , 0x20000354  @ [.data] 52 B: HID Vendor Report Descriptor (UsagePage 0xFFA0, 32 B IN/OUT)
.equ RAM_USBD_CORE_OPS             , 0x20000388  @ [.data] 44 B: USB core descriptor/control callback pointer block
.equ RAM_USBD_CORE_OPS_PTR         , 0x200003B4  @ [.data] ptr (4 B): Pointer to RAM_USBD_CORE_OPS
.equ RAM_USBD_DESC_CB              , 0x200003B8  @ [.data] 28 B: USBD descriptor getter vtable (device/lang/mfr/prod/sn/cfg)
.equ RAM_USB_DEVICE_DESC           , 0x200003D4  @ [.data] 18 B: USB Device Descriptor (VID=0x09E8, PID=0x0050, bcdDevice @ +12/+13 = 0x200003E0)
.equ RAM_USB_LANGID_DESC           , 0x200003E8  @ [.data] 4 B: USB String 0 LangID Descriptor (0x0409 en-US)
.equ RAM_USB_SERIAL_STR_WIDE       , 0x200003EC  @ [.data] 28 B: USB Serial Number UTF-16LE string descriptor buffer
.equ RAM_USBD_USER_CB              , 0x20000408  @ [.data] 28 B: USBD user lifecycle callback table
.equ RAM_SNAKE_SPEED_MS            , 0x20000424  @ [.data] u16 (2 B): Snake game tick interval in 20 us units / speed setting
.equ RAM_SNAKE_TMP_U16             , 0x20000426  @ [.data] u16 (2 B): Snake timer/score temporary halfword
.equ RAM_SNAKE_CELL_VAL            , 0x20000428  @ [.data] u16 (2 B): Snake head/grid cell accumulator
.equ RAM_SNAKE_DIR_PREV            , 0x2000042A  @ [.data] u16 (2 B): Snake previous state/direction
.equ RAM_BLACK_KEY_SCALE           , 0x2000042C  @ [.data] u8 (1 B): Black-key velocity scale factor / 10 (default 9 -> 0.9x; SysEx 0x13)
.equ RAM_ARP_PENDING_CHORD_IDX     , 0x2000042D  @ [.data] u8 (1 B): Arp initialized flag / step index
.equ RAM_ARP_OCT_STATE             , 0x2000042E  @ [.data] u8 (1 B): Arp initialized octave tracker
.equ RAM_OLED_BOOT_DELAY_FLAG      , 0x2000042F  @ [.data] u8 (1 B): OLED boot initialization active flag
.equ RAM_USB_MIDI_TX_READY         , 0x20000430  @ [.data] u8 (1 B): USB EP 0x83 MIDI TX idle flag (1=ready, 0=busy)
.equ RAM_USBD_UDEV                 , 0x20000434  @ [.bss] 2708 B: OTGFS USB device stack handle (`udev`, +0x112=0x20000546 conn_state)
.equ RAM_FLASH_SECTOR_CACHE        , 0x20000EC8  @ [.bss] 2048 B: 2 KiB RAM mirror for Last Page (0x0801F800) serials/cal/factory presets
.equ RAM_ARP_NOTE_LIST_A           , 0x200016C8  @ [.bss] 1616 B: Arp sorted/chord note buffer A
.equ RAM_ARP_NOTE_LIST_B           , 0x20001D18  @ [.bss] 1616 B: Arp held-key order / working buffer B
.equ RAM_OLED_STR_FMT_BUF          , 0x20002368  @ [.bss] 24 B: Temporary formatted ASCII buffer for OLED menu strings
.equ RAM_KEYBED_KEY_STATES         , 0x20002380  @ [.bss] 1024 B: Per-key timing/velocity/note state array (break/make ticks + latched notes)
.equ RAM_LED_STATES                , 0x20002780  @ [.bss] 576 B: 24 LED state structs (brightness, blink period, countdown ticks)
.equ RAM_KEY_SCAN_RING             , 0x200029C0  @ [.bss] 512 B: 32 x 16 B scan transition ring buffer (col, cur_rows, diff, tick_20us)
.equ RAM_USB_MIDI_TX_RING          , 0x20002BC0  @ [.bss] 512 B: USB-MIDI 4-byte packet TX ring buffer (512 B)
.equ RAM_OLED_VRAM                 , 0x20002DC0  @ [.bss] 512 B: SSD1306 128x32 OLED framebuffer (4 pages x 128 columns, LSB top)
.equ RAM_SAM_UART_TX_RING          , 0x20002FC0  @ [.bss] 512 B: SAM2635 USART1 raw MIDI TX ring buffer
.equ RAM_PAD_STATES                , 0x200031C0  @ [.bss] 384 B: 8 x 48 B Pad FSR FSM structs (state, peak, last_ms, note, aftertouch)
.equ RAM_SAM_UART_RX_RING          , 0x20003340  @ [.bss] 256 B: USART1 RX byte ring buffer (populated by USART1_IRQHandler)
.equ RAM_BTN_STATES                , 0x20003440  @ [.bss] 256 B: 12+ x 16 B button debounce & hold timer state structs
.equ RAM_SYSEX_TX_BUF              , 0x20003540  @ [.bss] 256 B: SysEx reply assembly buffer (224 B Preset / 35 B Device Inquiry -> EP 0x83)
.equ RAM_SYSEX_RX_BUF              , 0x20003640  @ [.bss] 256 B: Incoming USB-MIDI SysEx assembly buffer
.equ RAM_ACTIVE_PRESET             , 0x20003740  @ [.bss] 215 B: Active 215-byte AD21 preset RAM mirror (+205=voice, +206=drum_kit)
.equ RAM_ACTIVE_PRESET_JOY_X       , 0x2000375F  @ [.bss] 3 B: Active preset +0x1F (31): Joystick X axis controller-mode mapping
.equ RAM_ACTIVE_PRESET_JOY_Y       , 0x20003762  @ [.bss] 3 B: Active preset +0x22 (34): Joystick Y axis controller-mode mapping
.equ RAM_SNAKE_BODY_X              , 0x20003818  @ [.bss] 204 B: Snake game body X-coordinate array (padded to 0x200038E4)
.equ RAM_SNAKE_BODY_Y              , 0x200038E4  @ [.bss] 204 B: Snake game body Y-coordinate array
.equ RAM_SNAKE_GRID_A              , 0x200039B0  @ [.bss] 200 B: Snake 32x9 occupancy / display matrix A
.equ RAM_SNAKE_GRID_B              , 0x20003A78  @ [.bss] 200 B: Snake grid scratch / render matrix B
.equ RAM_ADC_FILTERED              , 0x20003B40  @ [.bss] 128 B: 16+ x 8 B filtered ADC channels (Pads 0..7, Knobs, Vol, Joy, Batt)
.equ RAM_ADC_BATT_CH16             , 0x20003BC0  @ [.bss] 8 B: Filtered ADC channel 16 struct (PA5 Battery voltage)
.equ RAM_LED_PWM_RING              , 0x20003BC8  @ [.bss] 96 B: 74HC595 32-frame x 3-byte PWM shift-out DMA buffer (active-LOW bits)
.equ RAM_KNOB_TAKEOVER_STATE       , 0x20003C28  @ [.bss] 64 B: Knobs Bank A/B + Live SAM FX values & soft-takeover states (64 B)
.equ RAM_NR_GATE_STATE             , 0x20003C68  @ [.bss] 64 B: Note Repeat per-pad timing & retrigger state table
.equ RAM_USB_STRING_BUF            , 0x20003CA8  @ [.bss] 64 B: Temporary UTF-16LE USB string descriptor formatting buffer
.equ RAM_SYS_TEMP_STATE            , 0x20003CE8  @ [.bss] 48 B: Preset SysEx write / knob refresh staging struct
.equ RAM_TAP_TEMPO_INTERVALS       , 0x20003D18  @ [.bss] 32 B: Recent Tap Tempo tap-interval history array
.equ RAM_USB_MIDI_TX_DMA_PKT       , 0x20003D38  @ [.bss] 32 B: 32 B EP 0x83 USB-MIDI bulk IN transfer staging packet
.equ RAM_SAM_UART_DMA_BUF          , 0x20003D58  @ [.bss] 32 B: 32 B USART1 DMA1_Ch4 TX transfer staging chunk
.equ RAM_USB_MIDI_RX_BUF           , 0x20003D78  @ [.bss] 32 B: 32 B EP 0x02 USB-MIDI bulk OUT RX staging buffer
.equ RAM_USB_HID_RX_BUF            , 0x20003D98  @ [.bss] 32 B: 32 B EP 0x01 HID OUT RX staging buffer
.equ RAM_USB_HID_TX_BUF            , 0x20003DB8  @ [.bss] 32 B: 32 B EP 0x81 HID IN reply buffer (55 49 E4 ...)
.equ RAM_LIVE_ARP_NR_CFG           , 0x20003DD8  @ [.bss] 16 B: Live Arp/NR parameters mirror (div @+2, mode @+3, oct @+4, swing @+5, latch @+6, clk @+7)
.equ RAM_LIVE_BPM_U16              , 0x20003DE8  @ [.bss] u16 (2 B): Active tempo BPM (60..240, default 120) — lives at RAM_LIVE_ARP_NR_CFG + 0x10
.equ RAM_OLED_TEMP_PARAMS          , 0x20003DEC  @ [.bss] 16 B: OLED parameter display cache/debounce
.equ RAM_ADC_DMA_RAW               , 0x20003DFC  @ [.bss] 16 B: Raw 4 x u16 ADC1 DMA1_Ch1 target ([0]=PA0, [1]=PA1, [2]=PA2, [3]=PA5 Batt)
.equ RAM_BTN_MENU_TIMERS           , 0x20003E0C  @ [.bss] 16 B: OLED parameter popup hold/expiry timestamps (UI timers)
.equ RAM_MATRIX_PREV_ROWS          , 0x20003E1C  @ [.bss] 10+ B: 10-col previous GPIOC>>8 row snapshot for debounced edge detect
.equ RAM_KNOB_SCAN_STATE           , 0x20003E28  @ [.bss] 12 B: Knob polling timestamp / last mux step
.equ RAM_UI_TIMER_A                , 0x20003E34  @ [.bss] 12 B: OLED popup/mode overlay timestamp A
.equ RAM_UI_TIMER_B                , 0x20003E40  @ [.bss] 12 B: OLED popup/mode overlay timestamp B
.equ RAM_UI_TIMER_C                , 0x20003E4C  @ [.bss] 12 B: OLED popup/mode overlay timestamp C
.equ RAM_OLED_POPUP_TICK           , 0x20003E58  @ [.bss] u64 (8 B): Timestamp of last parameter change triggering temporary OLED popup
.equ RAM_VOICE_DISP_TICK           , 0x20003E60  @ [.bss] u64 (8 B): Timestamp of last voice/kit change on OLED
.equ RAM_FAV_PROMPT_TICK_A         , 0x20003E68  @ [.bss] u64 (8 B): Favorite load/store prompt display timer A
.equ RAM_FAV_PROMPT_TICK_B         , 0x20003E70  @ [.bss] u64 (8 B): Favorite load/store prompt display timer B
.equ RAM_SCREENSAVER_TICK          , 0x20003E78  @ [.bss] u64 (8 B): Idle Akai logo screensaver activation timer
.equ RAM_SNAKE_FRAME_TICK          , 0x20003E80  @ [.bss] u64 (8 B): Snake game frame step timestamp
.equ RAM_SNAKE_FOOD_TICK           , 0x20003E88  @ [.bss] u64 (8 B): Snake game food/gameover timestamp
.equ RAM_TAP_BLINK_TICK            , 0x20003E90  @ [.bss] u64 (8 B): Tap Tempo LED beat flash timestamp
.equ RAM_SUSTAIN_TICK              , 0x20003E98  @ [.bss] u64 (8 B): Sustain pedal (PA6) raw sample timestamp
.equ RAM_ARP_LAST_TICK             , 0x20003EA0  @ [.bss] u64 (8 B): Arpeggiator last internal clock step timestamp
.equ RAM_TAP_LAST_TICK             , 0x20003EA8  @ [.bss] u64 (8 B): Last Tap Tempo button press timestamp (delta 250..1000 ms)
.equ RAM_KNOB_COOLDOWN_TICK        , 0x20003EB0  @ [.bss] u64 (8 B): Knob ADC settle / 2 ms cooldown timestamp
.equ RAM_JOY_SCAN_TICK             , 0x20003EB8  @ [.bss] u64 (8 B): Joystick polling timestamp
.equ RAM_ENC_SCAN_TICK             , 0x20003EC0  @ [.bss] u64 (8 B): Encoder idle / fast-step timestamp
.equ RAM_ENC_THROTTLE_TICK         , 0x20003EC8  @ [.bss] u64 (8 B): 50 ms / 10 ms encoder detent throttle timestamp
.equ RAM_MIDI_CLK_PULSE_TICK       , 0x20003ED0  @ [.bss] u64 (8 B): Incoming external MIDI clock pulse timestamp
.equ RAM_MIDI_CLK_TIMEOUT_TICK     , 0x20003ED8  @ [.bss] u64 (8 B): 1 s external MIDI clock loss watchdog timestamp
.equ RAM_MIDI_CLK_PERIOD_TICK      , 0x20003EE0  @ [.bss] u64 (8 B): Measured external MIDI clock tick period
.equ RAM_USB_TX_WATCHDOG_TICK      , 0x20003EE8  @ [.bss] u64 (8 B): 5 ms (250 ticks) USB EP 0x83 IN completion watchdog
.equ RAM_OLED_REFRESH_TICK         , 0x20003EF0  @ [.bss] u64 (8 B): 10 ms (500 ticks) OLED frame transfer cadence timestamp
.equ RAM_OLED_RESYNC_TICK          , 0x20003EF8  @ [.bss] u64 (8 B): 2.0 s (0x186A1 ticks) OLED origin command DMA resync timestamp
.equ RAM_PAD_LAST_SCAN_TICK        , 0x20003F00  @ [.bss] u64 (8 B): Pad FSR 100 us scan cycle timestamp
.equ RAM_BATT_SAMPLE_TICK          , 0x20003F08  @ [.bss] u64 (8 B): Battery ADC monitor sample timestamp
.equ RAM_BATT_SHUTDOWN_TICK        , 0x20003F10  @ [.bss] u64 (8 B): Low-battery shutdown 2-stage PA15->PD2 timer
.equ RAM_CLK_SUBDIV_TICK           , 0x20003F18  @ [.bss] u64 (8 B): Internal Arp/NR sub-tick accumulator
.equ RAM_TICK_20US                 , 0x20003F20  @ [.bss] u64 (8 B): Monotonic 50 kHz (20 us) tick counter incremented in SysTick_Handler
.equ RAM_UI_DISPLAY_TICK           , 0x20003F28  @ [.bss] u64 (8 B): OLED idle screen revert timer
.equ RAM_NR_FLASH_TICK             , 0x20003F30  @ [.bss] u64 (8 B): Note Repeat flash/step timer
.equ RAM_SNAKE_BTN_TICK            , 0x20003F38  @ [.bss] u64 (8 B): Snake directional / restart cooldown timer
.equ RAM_UI_SPLASH_STEP            , 0x20003F40  @ [.bss] u32 (4 B): Boot splash animation / phase counter
.equ RAM_UART_RX_ERR_CNT           , 0x20003F44  @ [.bss] u32 (4 B): USART1 error/status counter
.equ RAM_ARP_LAST_CLK_INDEX        , 0x20003F48  @ [.bss] u32 (4 B): Arp phase/clock step accumulator
.equ RAM_ARP_CLOCK_CNT             , 0x20003F4C  @ [.bss] u32 (4 B): Global 24 PPQN pulse / Arp tick counter
.equ RAM_JOY_CALIB_OR_MIDI         , 0x20003F50  @ [.bss] u32 (4 B): USB/Joystick state word
.equ RAM_JOY_AXIS_X_FILTER         , 0x20003F54  @ [.bss] u32 (4 B): Joystick X axis working accumulator
.equ RAM_JOY_AXIS_Y_FILTER         , 0x20003F58  @ [.bss] u32 (4 B): Joystick Y axis working accumulator
.equ RAM_JOY_LAST_SENT             , 0x20003F5C  @ [.bss] u32 (4 B): Last sent Pitch Bend / Joystick CC cache
.equ RAM_MIDI_CLK_PPQN_CNT         , 0x20003F60  @ [.bss] u32 (4 B): External MIDI clock 24 PPQN divider
.equ RAM_ARP_PPQN_POS              , 0x20003F64  @ [.bss] u32 (4 B): Internal/External PPQN counter
.equ RAM_ARP_TICK_PERIOD           , 0x20003F68  @ [.bss] u32 (4 B): 20 us ticks per 1/96 note step ((3,000,000 / bpm) / 96)
.equ RAM_UI_POPUP_MASK             , 0x20003F6C  @ [.bss] u32 (4 B): OLED parameter display request flags
.equ RAM_UI_CAL_VAL0               , 0x20003F70  @ [.bss] u32 (4 B): OLED calibration display value 0
.equ RAM_UI_CAL_VAL1               , 0x20003F74  @ [.bss] u32 (4 B): OLED calibration display value 1
.equ RAM_UI_CAL_VAL2               , 0x20003F78  @ [.bss] u32 (4 B): OLED calibration display value 2
.equ RAM_USB_OTGFS_STATE0          , 0x20003F7C  @ [.bss] u32 (4 B): OTGFS device core state variable 0
.equ RAM_USB_OTGFS_STATE1          , 0x20003F80  @ [.bss] u32 (4 B): OTGFS device core state / EP config word
.equ RAM_USB_OTGFS_STATE2          , 0x20003F84  @ [.bss] u32 (4 B): OTGFS device core state variable 2
.equ RAM_USB_OTGFS_STATE3          , 0x20003F88  @ [.bss] u32 (4 B): OTGFS device core state variable 3
.equ RAM_OLED_SPI_INIT_CNT         , 0x20003F8C  @ [.bss] u32 (4 B): OLED SPI2 init / frame sequence counter
.equ RAM_SNAKE_SCORE_U16           , 0x20003F90  @ [.bss] u16 (2 B): Snake game current length / score
.equ RAM_SNAKE_SPEED_CTR           , 0x20003F92  @ [.bss] u16 (2 B): Snake frame divider / high score
.equ RAM_JOY_CENTER_X              , 0x20003F94  @ [.bss] u16 (2 B): Joystick X center calibration (ADC ch 12, default ~0x0800)
.equ RAM_JOY_CENTER_Y              , 0x20003F96  @ [.bss] u16 (2 B): Joystick Y center calibration (ADC ch 14, default ~0x0800)
.equ RAM_SAM_UART_RX_WR            , 0x20003F98  @ [.bss] u16 (2 B): USART1 RX ring write index
.equ RAM_SAM_UART_RX_RD            , 0x20003F9A  @ [.bss] u16 (2 B): USART1 RX ring read index
.equ RAM_ARP_ACTIVE_NOTES          , 0x20003F9C  @ [.bss] u16 (2 B): Active held key bitmask / arp count
.equ RAM_KEYBED_SEMITONE_SHIFT     , 0x20003F9E  @ [.bss] i16 (2 B): Cumulative keybed transposition (octave * 12 + transpose - 12)
.equ RAM_ARP_STEP_IDX              , 0x20003FA0  @ [.bss] u16 (2 B): Current Arpeggiator sequence index
.equ RAM_ARP_PHASE_CUR             , 0x20003FA2  @ [.bss] u16 (2 B): Current Arpeggiator phase/step toggle
.equ RAM_VOL_POT_PREV              , 0x20003FA4  @ [.bss] u16 (2 B): Volume pot previous raw>>5 reading for 2-sample hysteresis
.equ RAM_VOL_POT_LAST              , 0x20003FA6  @ [.bss] u16 (2 B): Volume pot last emitted 7-bit CC 7 value
.equ RAM_USB_MIDI_TX_WR            , 0x20003FA8  @ [.bss] u16 (2 B): USB-MIDI TX ring write offset (& 0x1FF)
.equ RAM_USB_MIDI_TX_RD            , 0x20003FAA  @ [.bss] u16 (2 B): USB-MIDI TX ring read offset (& 0x1FF)
.equ RAM_SYSEX_RX_LEN              , 0x20003FAC  @ [.bss] u16 (2 B): Incoming SysEx byte length in RAM_SYSEX_RX_BUF
.equ RAM_ARP_BTN_HELD              , 0x20003FAE  @ [.bss] u8 (1 B): 1 while ARP button is held
.equ RAM_ARP_SEC_MODIFIED          , 0x20003FAF  @ [.bss] u8 (1 B): 1 if a secondary Arp parameter key was pressed while holding ARP
.equ RAM_FAV_BTN_HELD              , 0x20003FB0  @ [.bss] u8 (1 B): 1 while FAVORITES button is held (select slot via Pad 1..8)
.equ RAM_NR_BTN_HELD               , 0x20003FB1  @ [.bss] u8 (1 B): 1 while NOTE REPEAT button is held
.equ RAM_NR_SEC_MODIFIED           , 0x20003FB2  @ [.bss] u8 (1 B): 1 if secondary NR parameter key pressed while holding NR
.equ RAM_INTERNAL_BTN_HELD         , 0x20003FB3  @ [.bss] u8 (1 B): 1 while INTERNAL SOUNDS button is held
.equ RAM_SAVE_FAV_MODE             , 0x20003FB4  @ [.bss] u8 (1 B): 1 when Save-To-Fav chord/combo is active (FAVORITES + INTERNAL)
.equ RAM_PAD_BANK_BTN_HELD         , 0x20003FB5  @ [.bss] u8 (1 B): 1 while PAD BANK A/B is held
.equ RAM_PAD_BANK_CUR              , 0x20003FB6  @ [.bss] u8 (1 B): Active Pad Bank (0 = Bank A, 1 = Bank B)
.equ RAM_FULL_LEVEL_HELD           , 0x20003FB7  @ [.bss] u8 (1 B): 1 while FULL LEVEL is held
.equ RAM_KNOB_BANK_CUR             , 0x20003FB8  @ [.bss] u8 (1 B): Active Knob Bank (0 = Bank A, 1 = Bank B)
.equ RAM_UI_SCREEN_MODE            , 0x20003FB9  @ [.bss] u8 (1 B): Active OLED screen/popup mode enum
.equ RAM_LIVE_DRUM_BROWSE_FLAG     , 0x20003FBA  @ [.bss] u8 (1 B): Encoder browse / voice-drum sync state
.equ RAM_OLED_DIRTY_FLAG           , 0x20003FBB  @ [.bss] u8 (1 B): 1 when OLED needs full/section redraw
.equ RAM_OLED_POPUP_ACTIVE         , 0x20003FBC  @ [.bss] u8 (1 B): 1 while parameter popup overlay is visible
.equ RAM_OLED_PARAM_ID             , 0x20003FBD  @ [.bss] u8 (1 B): Currently displayed parameter ID in OLED popup
.equ RAM_OLED_PARAM_VAL            , 0x20003FBE  @ [.bss] u8 (1 B): Currently displayed parameter value in OLED popup
.equ RAM_OLED_BOOT_FLAG            , 0x20003FBF  @ [.bss] u8 (1 B): OLED idle/clock indicator flag
.equ RAM_OLED_TEMPO_MODE           , 0x20003FC0  @ [.bss] u8 (1 B): OLED tempo overlay sub-state
.equ RAM_OLED_VOICE_CHG_FLAG       , 0x20003FC1  @ [.bss] u8 (1 B): OLED voice/kit label refresh flag
.equ RAM_OLED_FAV_POPUP            , 0x20003FC2  @ [.bss] u8 (1 B): OLED Favorites confirmation banner flag
.equ RAM_SNAKE_ACTIVE              , 0x20003FC3  @ [.bss] u8 (1 B): 1 when Snake Easter-egg mini-game is running
.equ RAM_SNAKE_STATE               , 0x20003FC4  @ [.bss] u8 (1 B): Snake game state (running/gameover/pause)
.equ RAM_SNAKE_DIR                 , 0x20003FC5  @ [.bss] u8 (1 B): Snake movement direction (0..3)
.equ RAM_SNAKE_FOOD_X              , 0x20003FC6  @ [.bss] u8 (1 B): Snake food X grid position
.equ RAM_SNAKE_FOOD_Y              , 0x20003FC7  @ [.bss] u8 (1 B): Snake food Y grid position
.equ RAM_SNAKE_GROW_FLAG           , 0x20003FC8  @ [.bss] u8 (1 B): Snake tail growth pending flag
.equ RAM_ADC_MUX_SEL               , 0x20003FC9  @ [.bss] u8 (1 B): Active PB0..PB2 analog mux channel select (0..7)
.equ RAM_ADC_DMA_READY             , 0x20003FCA  @ [.bss] u8 (1 B): ADC1 mux scan pipeline state
.equ RAM_ADC_MUX_SETTLE            , 0x20003FCB  @ [.bss] u8 (1 B): ADC mux settle wait state
.equ RAM_ADC_MUX_NEXT              , 0x20003FCC  @ [.bss] u8 (1 B): ADC mux next channel step
.equ RAM_MATRIX_CUR_COL            , 0x20003FCD  @ [.bss] u8 (1 B): Active 10x8 scan matrix column (0..9) in SysTick MatrixScan
.equ RAM_KEY_RING_WR               , 0x20003FCE  @ [.bss] u8 (1 B): Key/button scan event ring write pointer (0..31)
.equ RAM_KEY_RING_RD               , 0x20003FCF  @ [.bss] u8 (1 B): Key/button scan event ring read pointer (0..31)
.equ RAM_KEYBED_OCTAVE             , 0x20003FD0  @ [.bss] u8 (1 B): Current Keybed octave (0..8, default 4 = 0)
.equ RAM_KEYBED_TRANSPOSE          , 0x20003FD1  @ [.bss] u8 (1 B): Transpose setting / oct blink step
.equ RAM_OCT_LED_DIR               , 0x20003FD2  @ [.bss] u8 (1 B): Octave LED blink direction/indicator
.equ RAM_TAP_COUNT_M1              , 0x20003FD3  @ [.bss] u8 (1 B): Tap Tempo tap count - 1 (1..3 valid intervals)
.equ RAM_HELD_KEYS_CNT             , 0x20003FD4  @ [.bss] u8 (1 B): Count of physically depressed piano keys
.equ RAM_ARP_NOTE_HELD_FLAG        , 0x20003FD5  @ [.bss] u8 (1 B): Note Repeat / Arp note-active flag
.equ RAM_TAP_HELD_FLAG             , 0x20003FD6  @ [.bss] u8 (1 B): 1 while TAP TEMPO button is held
.equ RAM_TAP_RESET_FLAG            , 0x20003FD7  @ [.bss] u8 (1 B): Tap Tempo window reset flag
.equ RAM_SUSTAIN_STATE             , 0x20003FD8  @ [.bss] u8 (1 B): Debounced Sustain Pedal (PA6) state (0=up, 1=down)
.equ RAM_ARP_GATE_ACTIVE           , 0x20003FD9  @ [.bss] u8 (1 B): Arp note gate ON/OFF flag
.equ RAM_ARP_ACTIVE                , 0x20003FDA  @ [.bss] u8 (1 B): Arpeggiator enabled (0=OFF, 1=ON)
.equ RAM_ARP_LATCH_RUNNING         , 0x20003FDB  @ [.bss] u8 (1 B): Arp latch running state
.equ RAM_STARTUP_SPLASH_DONE       , 0x20003FDC  @ [.bss] u8 (1 B): Initial startup matrix/splash settled flag
.equ RAM_ARP_STEP_ACTIVE           , 0x20003FDD  @ [.bss] u8 (1 B): Arp current step active flag
.equ RAM_TAP_IDX_CUR               , 0x20003FDE  @ [.bss] u8 (1 B): Tap Tempo circular buffer write slot
.equ RAM_TAP_IDX_VALID             , 0x20003FDF  @ [.bss] u8 (1 B): Tap Tempo valid sample count
.equ RAM_ARP_CUR_NOTE              , 0x20003FE0  @ [.bss] u8 (1 B): Arp currently sounding MIDI note number
.equ RAM_ARP_CUR_VEL               , 0x20003FE1  @ [.bss] u8 (1 B): Arp currently sounding note velocity
.equ RAM_KNOB_CUR_IDX              , 0x20003FE2  @ [.bss] u8 (1 B): Current Knob scanning index (0..3)
.equ RAM_LIVE_KEYS_CH              , 0x20003FE3  @ [.bss] u8 (1 B): Active MIDI channel for Keybed + Knobs in Controller mode (0..15)
.equ RAM_LIVE_PADS_CH              , 0x20003FE4  @ [.bss] u8 (1 B): Active MIDI channel for Pads in Controller mode (default 9 = Ch 10)
.equ RAM_ENC_LAST_PINS             , 0x20003FE5  @ [.bss] u8 (1 B): Previous PA3/PA4 quadrature pin sample
.equ RAM_ENC_PREV_DIR              , 0x20003FE6  @ [.bss] u8 (1 B): Encoder quadrature previous state (1=CCW, 2=CW)
.equ RAM_ENC_SETTLE_CNT            , 0x20003FE7  @ [.bss] u8 (1 B): Encoder quadrature edge stability counter
.equ RAM_JOY_ACTIVE_AXIS           , 0x20003FE8  @ [.bss] u8 (1 B): Joystick polling axis toggle
.equ RAM_LED_PWM_FSM               , 0x20003FE9  @ [.bss] u8 (1 B): 74HC595 LedPwm DMA FSM state (1=start SPI1 DMA, 2=latch PB4 HIGH)
.equ RAM_LED_PWM_FRAME             , 0x20003FEA  @ [.bss] u8 (1 B): Current 74HC595 PWM frame index (0..31)
.equ RAM_LED_GLOBAL_MODE           , 0x20003FEB  @ [.bss] u8 (1 B): LED global test / all-on mode flag
.equ RAM_SYSTICK_SCAN_EN           , 0x20003FEC  @ [.bss] u8 (1 B): 1 to enable SysTick MatrixScan + LedPwm
.equ RAM_FACTORY_TEST_MODE         , 0x20003FED  @ [.bss] u8 (1 B): 1 when booted with Factory Test combo (PC12+PC8 on PB9=0)
.equ RAM_BOOT_SPLASH_STATE         , 0x20003FEE  @ [.bss] u8 (1 B): Boot OLED splash / standalone auto-enable state
.equ RAM_SYSEX_DEV_ID              , 0x20003FEF  @ [.bss] u8 (1 B): Unit MIDI SysEx Device ID byte
.equ RAM_SYSEX_INQ_FLAG0           , 0x20003FF0  @ [.bss] u8 (1 B): SysEx config/version inquiry field 0
.equ RAM_SYSEX_INQ_FLAG1           , 0x20003FF1  @ [.bss] u8 (1 B): SysEx config/version inquiry field 1
.equ RAM_SYSEX_INQ_FLAG2           , 0x20003FF2  @ [.bss] u8 (1 B): SysEx config/version inquiry field 2
.equ RAM_EXT_MIDI_CLK_ACTIVE       , 0x20003FF3  @ [.bss] u8 (1 B): 1 when external USB-MIDI 0xF8 Clock is locking Arp/NR
.equ RAM_USB_MIDI_RT_FLAG          , 0x20003FF4  @ [.bss] u8 (1 B): USB-MIDI realtime clock start/continue flag
.equ RAM_OLED_DMA_FSM              , 0x20003FF5  @ [.bss] u8 (1 B): SSD1306 SPI2 DMA FSM state (0=idle, 2=2s origin cmd, 4=wait cmd TC5, etc.)
.equ RAM_FAV_ACTIVE_SLOT           , 0x20003FF6  @ [.bss] u8 (1 B): Currently selected Favorite slot index (0..7)
.equ RAM_NR_RETRIG_STATE           , 0x20003FF7  @ [.bss] u8 (1 B): Note Repeat pad retrigger state
.equ RAM_PAD_AFTERTOUCH_MODE       , 0x20003FF8  @ [.bss] u8 (1 B): Pad Aftertouch mode (0=Off, 1=PolyAT 0xA9, 2=ChAT 0xD9)
.equ RAM_FULL_LEVEL_ACTIVE         , 0x20003FF9  @ [.bss] u8 (1 B): 1 when Full Level (pads velocity=127) is ON
.equ RAM_NOTE_REPEAT_ACTIVE        , 0x20003FFA  @ [.bss] u8 (1 B): 1 when Note Repeat is ON
.equ RAM_PAD_NR_FLAG               , 0x20003FFB  @ [.bss] u8 (1 B): Note Repeat active pad bitmask / latched gate
.equ RAM_PAD_SCAN_CUR_IDX          , 0x20003FFC  @ [.bss] u8 (1 B): Active Pad FSR scan index (0..7) in 100 us ISR
.equ RAM_PRESET_DIRTY_OR_INIT      , 0x20003FFD  @ [.bss] u8 (1 B): Active preset modified / Favorites dirty flag
.equ RAM_BATT_LOW_SHUTDOWN         , 0x20003FFE  @ [.bss] u8 (1 B): Low-battery shutdown state (0=OK, 1=warning/mute, 2=SAM powered down)
.equ RAM_CLK_SUBTICK_PHASE         , 0x20003FFF  @ [.bss] u8 (1 B): Internal 1/96 step divider counter
.equ RAM_ARP_DIV_CUR               , 0x20004000  @ [.bss] u8 (1 B): Active Arp/NR time division index (0..7)
.equ RAM_ARP_SWING_CUR             , 0x20004001  @ [.bss] u8 (1 B): Active Arp/NR swing percentage offset (0..14 -> 50%..64%)
.equ RAM_ARP_CLK_EXT_CUR           , 0x20004002  @ [.bss] u8 (1 B): Active Clock Source (0=Internal, 1=External)
.equ RAM_INTERNAL_SOUNDS_ON        , 0x20004003  @ [.bss] u8 (1 B): 1 when Internal Sounds speaker/SAM2635 output is ON
.equ RAM_KEYS_DRUMS_MODE           , 0x20004004  @ [.bss] u8 (1 B): Live edit focus (0=Keys melodic voice, 1=Drums kit)
.equ RAM_LIVE_VOICE                , 0x20004005  @ [.bss] u8 (1 B): Live SAM2635 Keys GM voice index (0..127)
.equ RAM_LIVE_DRUM_KIT             , 0x20004006  @ [.bss] u8 (1 B): Live SAM2635 Drum kit index (0..9 -> LUT 0x0801B8FC)
.equ RAM_SAM_UART_TX_WR            , 0x20004007  @ [.bss] u8 (1 B): USART1 SAM2635 TX ring write index
.equ RAM_SAM_UART_TX_RD            , 0x20004008  @ [.bss] u8 (1 B): USART1 SAM2635 TX ring read index
.equ RAM_LED_SYSTICK_DIV           , 0x20004009  @ [.bss] u8 (1 B): 50 kHz SysTick -> 10 kHz LedPwm divider (0..4)
.equ RAM_TEST_KEYBED_PASS          , 0x2000400A  @ [.bss] u8 (1 B): Factory Test: Keybed scan verification state
.equ RAM_TEST_BTN_STATE_A          , 0x2000400B  @ [.bss] u8 (1 B): Factory Test: button matrix test state A
.equ RAM_TEST_BTN_STATE_B          , 0x2000400C  @ [.bss] u8 (1 B): Factory Test: button matrix test state B
.equ RAM_TEST_T20_STATUS           , 0x2000400D  @ [.bss] u8 (1 B): Factory Test: T20 test status
.equ RAM_TEST_T30_STATUS           , 0x2000400E  @ [.bss] u8 (1 B): Factory Test: T30 test status
.equ RAM_TEST_A10_STATUS           , 0x2000400F  @ [.bss] u8 (1 B): Factory Test: A10 test status
.equ RAM_TEST_A20_STATUS           , 0x20004010  @ [.bss] u8 (1 B): Factory Test: A20 test status
.equ RAM_TEST_STEP_LO              , 0x20004011  @ [.bss] u8 (1 B): Factory Test: subtest step counter lo
.equ RAM_TEST_STEP_HI              , 0x20004012  @ [.bss] u8 (1 B): Factory Test: subtest step counter hi
.equ RAM_TEST_ENC_STEPS            , 0x20004013  @ [.bss] u8 (1 B): Factory Test: encoder CW/CCW check
.equ RAM_TEST_BATT_VLED            , 0x20004014  @ [.bss] u8 (1 B): Factory Test: VLED / battery ADC check
.equ RAM_TEST_PADS_MASK            , 0x20004015  @ [.bss] u8 (1 B): Factory Test: 8-pad test pass bitmask
.equ RAM_TEST_SAM_STAGE            , 0x20004016  @ [.bss] u8 (1 B): Factory Test: SAM2635 audio test toggle
.equ RAM_TEST_SAM_RUNNING          , 0x20004017  @ [.bss] u8 (1 B): Factory Test: 1 while SAM2635 NRPN 3751H=23H auto-test active
.equ RAM_USB_MIDI_RX_LEN           , 0x20004018  @ [.bss] u8 (1 B): USB EP 0x02 received MIDI byte count (up to 32 B)
.equ RAM_USB_MIDI_RX_FLAG          , 0x20004019  @ [.bss] u8 (1 B): USB EP 0x02 MIDI RX pending flag (1=packet ready)
.equ RAM_USB_HID_RX_FLAG           , 0x2000401A  @ [.bss] u8 (1 B): USB EP 0x01 HID RX pending flag (1=report ready)
.equ RAM_USB_OTG_STATE_BYTE        , 0x2000401B  @ [.bss] u8 (1 B): Last .bss byte: OTGFS EP status byte
.equ RAM_STACK_BASE                , 0x2000401C  @ [.stack] 4100 B: Main Cortex-M4 MSP stack bottom (0x2000401C..0x2000501F)
.equ RAM_STACK_TOP                 , 0x20005020  @ [stack_top] 0 B (end): Initial MSP top loaded from vector[0] (0x20005020); 0x20005020..0x20007FFF unused
