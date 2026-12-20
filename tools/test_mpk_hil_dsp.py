#!/usr/bin/env python3
"""Host-only unit tests & DSP self-verification for `hil_worker.py` and `mpk_hil.py`.

Generates synthetic stereo WAVs (pure sines, percussive pulse trains, filtered harmonic
complexes, FM/AM vibrato chords, and a 10-second 48 kHz benchmark WAV) in a temporary
directory and verifies every DSP, sync, MIDI-parser, and cross-platform audio helper
routine in pure Python stdlib.
"""

from __future__ import annotations

import array
import math
from pathlib import Path
import sys
import tempfile
import time
import unittest
import wave

REPO_ROOT = Path(__file__).resolve().parent.parent
if str(REPO_ROOT) not in sys.path:
    sys.path.insert(0, str(REPO_ROOT))

from tools import hil_worker, mpk_hil  # noqa: E402

SR = 48000


def _write_stereo_wav(path: Path, sr: int, left: list[float], right: list[float]) -> None:
    path.parent.mkdir(parents=True, exist_ok=True)
    n = min(len(left), len(right))
    interleaved = array.array("h", [0] * (2 * n))
    for i in range(n):
        lv = max(-32768, min(32767, int(round(left[i] * 32767.0))))
        rv = max(-32768, min(32767, int(round(right[i] * 32767.0))))
        interleaved[2 * i] = lv
        interleaved[2 * i + 1] = rv
    if sys.byteorder == "big":
        interleaved.byteswap()
    with wave.open(str(path), "wb") as wf:
        wf.setnchannels(2)
        wf.setsampwidth(2)
        wf.setframerate(sr)
        wf.writeframes(interleaved.tobytes())


def _add_percussive_hit(
    buf: list[float],
    sr: int,
    t_ms: float,
    amp: float,
    freq_hz: float,
    decay_ms: float = 45.0,
    harmonics: int = 4,
) -> None:
    i0 = int(round(t_ms * sr / 1000.0))
    dur_samps = int(round(min(decay_ms * 5.0, 280.0) * sr / 1000.0))
    tau = max(1.0, decay_ms * sr / 1000.0)
    attack = max(1.0, 1.5 * sr / 1000.0)
    for k in range(dur_samps):
        idx = i0 + k
        if idx >= len(buf):
            break
        env = (1.0 - math.exp(-k / attack)) * math.exp(-k / tau)
        t = k / float(sr)
        s = 0.0
        for h in range(1, harmonics + 1):
            f = freq_hz * h
            if f < sr * 0.45:
                s += math.sin(2.0 * math.pi * f * t) / float(h)
        buf[idx] += amp * env * s


def _synth_saw_chord(
    sr: int,
    dur_s: float,
    freqs_hz: list[float],
    *,
    amp: float = 0.25,
    fm_lfo_hz: float = 0.0,
    fm_depth_cents: float = 0.0,
    am_lfo_hz: float = 0.0,
    am_depth_db: float = 0.0,
    harmonics: int = 8,
) -> list[float]:
    n = int(round(sr * dur_s))
    out = [0.0] * n
    phases = [[0.0] * harmonics for _ in freqs_hz]
    inv_sr = 1.0 / float(sr)
    two_pi = 2.0 * math.pi

    for i in range(n):
        t = i * inv_sr
        fm_ratio = 1.0
        if fm_lfo_hz > 0.0 and fm_depth_cents > 0.0:
            cents = fm_depth_cents * math.sin(two_pi * fm_lfo_hz * t)
            fm_ratio = 2.0 ** (cents / 1200.0)
        am_gain = 1.0
        if am_lfo_hz > 0.0 and am_depth_db > 0.0:
            am_gain = 10.0 ** ((am_depth_db * math.sin(two_pi * am_lfo_hz * t)) / 20.0)

        acc = 0.0
        for ni, f0 in enumerate(freqs_hz):
            p_arr = phases[ni]
            for h in range(1, harmonics + 1):
                f = f0 * h * fm_ratio
                if f < sr * 0.45:
                    p_arr[h - 1] += two_pi * f * inv_sr
                    acc += math.sin(p_arr[h - 1]) / float(h)
        out[i] = amp * am_gain * acc / max(1.0, len(freqs_hz) * 1.4)
    return out


class TestMidiParserAndHelpers(unittest.TestCase):
    def test_midi_stream_parser_running_status_sysex_and_realtime(self) -> None:
        parser = hil_worker.MidiStreamParser()
        # Note On Ch16 (9F 4C 78) + running status (47 60) + interleaved Clock (F8) inside Note On (90 30 [F8] 64)
        # + 2-byte Channel AT (D0 60) + running status AT (7F) + SysEx with interleaved F8
        stream = bytes([
            0x9F, 0x4C, 0x78,
            0x47, 0x60,
            0x90, 0x30, 0xF8, 0x64,
            0xD0, 0x60,
            0x7F,
            0xF0, 0x7F, 0xF8, 0x04, 0x01, 0x00, 0x64, 0xF7,
        ])
        evs = parser.feed(stream, 123.456)
        hexes = [e["hex"] for e in evs]
        self.assertEqual(
            hexes,
            [
                "9F 4C 78",
                "9F 47 60",
                "F8",
                "90 30 64",
                "D0 60",
                "D0 7F",
                "F8",
                "F0 7F 04 01 00 64 F7",
            ],
        )
        self.assertEqual(evs[0]["channel"], 15)
        self.assertEqual(evs[0]["data1"], 0x4C)
        self.assertEqual(evs[0]["data2"], 0x78)
        self.assertEqual(evs[4]["status_hex"], "D0")
        self.assertEqual(evs[4]["data1"], 0x60)
        self.assertIsNone(evs[4]["data2"])
        self.assertIsNone(evs[7]["channel"])

    def test_midi_event_matcher(self) -> None:
        ev = {"status": 0x9F, "channel": 15, "data1": 76, "data2": 120}
        self.assertTrue(hil_worker.midi_event_matches(ev, {"status_hex": "9F", "data1": 76, "min_vel": 1}))
        self.assertTrue(hil_worker.midi_event_matches(ev, {"status_hex": "9*", "channel": 15, "data1": [71, 76]}))
        self.assertFalse(hil_worker.midi_event_matches(ev, {"status_hex": "9F", "data1": 71}))
        self.assertFalse(hil_worker.midi_event_matches(ev, {"status_hex": "9F", "min_vel": 125}))
        self.assertEqual(hil_worker.alsa_port_to_rawmidi_dev("hw:1,0,0"), "/dev/snd/midiC1D0")

    def test_render_oled_ascii_matches_worker(self) -> None:
        vram = bytes([(i * 37) & 0xFF for i in range(512)])
        a1 = hil_worker.render_oled_ascii(vram)
        a2 = mpk_hil.render_oled_ascii(vram.hex())
        self.assertEqual(a1, a2)
        self.assertEqual(len(a1.splitlines()), 18)  # 2 borders + 16 half-block rows

    def test_generic_audio_backend_selection_and_commands(self) -> None:
        # Linux prefers arecord -> sounddevice -> sox -> ffmpeg
        self.assertEqual(
            hil_worker.resolve_audio_backend(
                "auto", platform="linux", which_fn=lambda b: "/usr/bin/arecord" if b == "arecord" else None, has_sounddevice=True
            ),
            "arecord",
        )
        self.assertEqual(
            hil_worker.resolve_audio_backend(
                "auto", platform="linux", which_fn=lambda _b: None, has_sounddevice=True
            ),
            "sounddevice",
        )
        # macOS prefers sounddevice -> sox -> ffmpeg
        self.assertEqual(
            hil_worker.resolve_audio_backend(
                "auto", platform="darwin", which_fn=lambda _b: "/opt/homebrew/bin/sox", has_sounddevice=True
            ),
            "sounddevice",
        )
        self.assertEqual(
            hil_worker.resolve_audio_backend(
                "auto", platform="darwin", which_fn=lambda b: "/opt/homebrew/bin/sox" if b == "sox" else None, has_sounddevice=False
            ),
            "sox",
        )
        self.assertEqual(
            hil_worker.resolve_audio_backend(
                "auto", platform="darwin", which_fn=lambda b: "/opt/homebrew/bin/ffmpeg" if b == "ffmpeg" else None, has_sounddevice=False
            ),
            "ffmpeg",
        )
        with self.assertRaises(RuntimeError):
            hil_worker.resolve_audio_backend(
                "auto", platform="darwin", which_fn=lambda _b: None, has_sounddevice=False
            )

        # ALSA capture parser
        sample_arecord = (
            "**** List of CAPTURE Hardware Devices ****\n"
            "card 0: PCH [HDA Intel PCH], device 0: Analog [Analog]\n"
            "card 2: USB [USB Audio], device 0: USB Audio [USB Audio]\n"
        )
        parsed = hil_worker.parse_arecord_capture_devices(sample_arecord)
        self.assertEqual(len(parsed), 2)
        self.assertEqual(parsed[0]["dev"], "hw:0,0")
        self.assertEqual(parsed[1]["dev"], "hw:2,0")

        # Command builders for macOS & Linux
        cap = hil_worker.AudioCaptureThread("auto", 48000, 2, 0.0, None)
        sox_mac_default = cap._build_sox_cmd(dev="auto", platform="darwin")
        self.assertIn("-d", sox_mac_default)
        sox_mac_named = cap._build_sox_cmd(dev="USB Audio", platform="darwin")
        self.assertIn("coreaudio", sox_mac_named)
        self.assertIn("USB Audio", sox_mac_named)
        ff_mac = cap._build_ffmpeg_cmd(dev="auto", platform="darwin")
        self.assertIn("avfoundation", ff_mac)
        self.assertIn(":default", ff_mac)
        ff_linux = cap._build_ffmpeg_cmd(dev="hw:0,0", platform="linux")
        self.assertIn("alsa", ff_linux)
        self.assertIn("hw:0,0", ff_linux)


class TestMpkHilDsp(unittest.TestCase):
    _tmpdir: tempfile.TemporaryDirectory[str]
    tmp_dir: Path

    @classmethod
    def setUpClass(cls) -> None:
        cls._tmpdir = tempfile.TemporaryDirectory(prefix="mpk_hil_dsp_test_")
        cls.tmp_dir = Path(cls._tmpdir.name)

    @classmethod
    def tearDownClass(cls) -> None:
        cls._tmpdir.cleanup()

    def test_load_wav_and_window_stats(self) -> None:
        n = int(SR * 0.5)
        amp_l = 0.5
        amp_r = 0.25  # -6.02 dB relative to L
        dc_l = 0.05
        left = [dc_l + amp_l * math.sin(2.0 * math.pi * 1000.0 * i / SR) for i in range(n)]
        right = [amp_r * math.sin(2.0 * math.pi * 1000.0 * i / SR) for i in range(n)]
        wav_path = self.tmp_dir / "stats_test.wav"
        _write_stereo_wav(wav_path, SR, left, right)

        sr, l_out, r_out = mpk_hil.load_wav_stereo(wav_path)
        self.assertEqual(sr, SR)
        self.assertEqual(len(l_out), n)

        st = mpk_hil.window_stats((l_out, r_out), sr, 50.0, 450.0)
        exp_rms_l = 20.0 * math.log10(amp_l / math.sqrt(2.0))
        exp_rms_r = 20.0 * math.log10(amp_r / math.sqrt(2.0))
        self.assertAlmostEqual(st["rms_l_db"], exp_rms_l, delta=0.15)
        self.assertAlmostEqual(st["rms_r_db"], exp_rms_r, delta=0.15)
        self.assertAlmostEqual(st["lr_diff_db"], 6.02, delta=0.15)
        self.assertAlmostEqual(st["dc_l"], dc_l, delta=0.002)
        self.assertFalse(st["clipped"])

        # Clipping detection check
        left_clip = list(l_out)
        left_clip[10000] = 1.0
        st_clip = mpk_hil.window_stats((left_clip, r_out), sr, 0.0, 500.0)
        self.assertTrue(st_clip["clipped"])
        self.assertGreaterEqual(st_clip["clip_count"], 1)

    def test_detect_onsets_and_action_latency(self) -> None:
        dur_s = 3.0
        n = int(SR * dur_s)
        buf = [0.0] * n
        hit_times_ms = [200.0, 700.0, 1200.0, 1533.33, 1866.67, 2200.0]
        amps = [0.6, 0.35, 0.20, 0.65, 0.30, 0.55]
        for t_ms, a in zip(hit_times_ms, amps):
            _add_percussive_hit(buf, SR, t_ms, a, freq_hz=440.0, decay_ms=55.0)

        onsets = mpk_hil.detect_onsets((buf, buf), SR, 0.0, 2900.0, threshold_db=-38.0, min_gap_ms=45.0)
        self.assertEqual(len(onsets), len(hit_times_ms))
        for det, exp in zip(onsets, hit_times_ms):
            self.assertAlmostEqual(det["t_ms"], exp, delta=4.0)

        # Pair synthetic MIDI Note Ons 12.0 ms earlier than audio hits
        midi_events = [
            {"t_ms": t - 12.0, "status": 0x9F, "channel": 15, "data1": 76, "data2": 120}
            for t in hit_times_ms
        ]
        lat = mpk_hil.measure_action_to_audio_latency(midi_events, onsets, channel=15, note=76)
        self.assertEqual(lat["matched_count"], len(hit_times_ms))
        self.assertEqual(lat["unmatched_midi_count"], 0)
        self.assertAlmostEqual(lat["median_ms"], 12.0, delta=3.5)
        self.assertLess(lat["std_ms"], 2.5)

        # Also verify estimate_audio_offset_ms works for larger pipeline delays (e.g. 117.5 ms)
        shifted_midi = [
            {"t_ms": t - 117.5, "status": 0x9F, "channel": 15, "data1": 76, "data2": 120}
            for t in hit_times_ms
        ]
        lat_wide = mpk_hil.measure_action_to_audio_latency(shifted_midi, onsets, channel=15)
        self.assertEqual(lat_wide["matched_count"], len(hit_times_ms))
        self.assertAlmostEqual(lat_wide["median_ms"], 117.5, delta=3.5)
        est_off = mpk_hil.estimate_audio_offset_ms(shifted_midi, onsets, channel=15)
        self.assertAlmostEqual(est_off, 117.5, delta=3.5)

        # Verify adaptive_drop_db filters weak -38 dB background blips while keeping main hits
        buf_blip = list(buf)
        _add_percussive_hit(buf_blip, SR, 450.0, 0.015, freq_hz=440.0, decay_ms=25.0)
        onsets_adapt = mpk_hil.detect_onsets(
            (buf_blip, buf_blip), SR, 0.0, 2900.0, threshold_db=-45.0, min_gap_ms=45.0, adaptive_drop_db=22.0
        )
        self.assertEqual(len(onsets_adapt), len(hit_times_ms))

    def test_spectral_centroid_sines_and_filter_shift(self) -> None:
        for freq in (440.0, 2000.0, 5000.0):
            tone = [0.4 * math.sin(2.0 * math.pi * freq * i / SR) for i in range(4096)]
            c = mpk_hil.spectral_centroid_hz(tone, SR)
            self.assertAlmostEqual(c, freq, delta=20.0)

        # Bright multi-harmonic sound vs heavily low-pass darkened version
        bright = [0.0] * 4096
        dark = [0.0] * 4096
        for i in range(4096):
            t = i / float(SR)
            bright[i] = sum((0.3 / h) * math.sin(2.0 * math.pi * 300.0 * h * t) for h in range(1, 18))
            dark[i] = sum((0.3 / (h * h * h)) * math.sin(2.0 * math.pi * 300.0 * h * t) for h in range(1, 5))
        c_bright = mpk_hil.spectral_centroid_hz(bright, SR)
        c_dark = mpk_hil.spectral_centroid_hz(dark, SR)
        self.assertGreater(c_bright, c_dark * 2.5)

    def test_compare_record_vs_playback_parity_and_mismatch(self) -> None:
        n = int(SR * 4.0)
        buf = [0.0] * n
        # Identical record (t=200, 700 ms) vs playback (t=2200, 2700 ms)
        _add_percussive_hit(buf, SR, 200.0, 0.5, 440.0, decay_ms=60.0)
        _add_percussive_hit(buf, SR, 700.0, 0.4, 660.0, decay_ms=60.0)
        _add_percussive_hit(buf, SR, 2200.0, 0.5, 440.0, decay_ms=60.0)
        _add_percussive_hit(buf, SR, 2700.0, 0.4, 660.0, decay_ms=60.0)

        cmp_eq = mpk_hil.compare_record_vs_playback(
            (buf, buf),
            SR,
            rec_windows=[(180.0, 420.0), (680.0, 920.0)],
            play_windows=[(2180.0, 2420.0), (2680.0, 2920.0)],
        )
        agg = cmp_eq["aggregate"]
        self.assertAlmostEqual(agg["mean_delta_rms_db"], 0.0, delta=0.1)
        self.assertAlmostEqual(agg["mean_delta_peak_db"], 0.0, delta=0.1)
        self.assertAlmostEqual(agg["mean_centroid_ratio"], 1.0, delta=0.02)
        self.assertGreater(agg["min_env_corr"], 0.99)
        self.assertAlmostEqual(agg["mean_timing_offset_ms"], 0.0, delta=1.5)

        # Playback attenuated by -6 dB and shifted late by +12 ms
        buf2 = [0.0] * n
        _add_percussive_hit(buf2, SR, 200.0, 0.6, 500.0, decay_ms=60.0)
        _add_percussive_hit(buf2, SR, 2212.0, 0.3, 500.0, decay_ms=60.0)
        cmp_diff = mpk_hil.compare_record_vs_playback(
            (buf2, buf2),
            SR,
            rec_windows=[(180.0, 420.0)],
            play_windows=[(2180.0, 2420.0)],
        )
        h0 = cmp_diff["per_hit"][0]
        self.assertAlmostEqual(h0["delta_rms_db"], -6.02, delta=0.35)
        self.assertAlmostEqual(h0["timing_offset_ms"], 12.0, delta=2.5)
        self.assertGreater(h0["env_corr"], 0.95)

    def test_measure_vibrato_modulation_fm_am_and_clean_chord(self) -> None:
        chord_hz = [130.81, 164.81, 196.00]  # C3 Major triad
        clean = _synth_saw_chord(SR, 0.9, chord_hz)
        fm_vib = _synth_saw_chord(SR, 0.9, chord_hz, fm_lfo_hz=5.5, fm_depth_cents=35.0)
        am_vib = _synth_saw_chord(SR, 0.9, chord_hz, am_lfo_hz=6.0, am_depth_db=2.2)

        r_clean = mpk_hil.measure_vibrato_modulation(clean, SR, expected_hz=5.5)
        r_fm = mpk_hil.measure_vibrato_modulation(fm_vib, SR, expected_hz=5.5)
        r_am = mpk_hil.measure_vibrato_modulation(am_vib, SR, expected_hz=6.0)

        self.assertFalse(r_clean["modulation_detected"])
        self.assertLess(r_clean["fm_depth_cents"], 3.0)

        self.assertTrue(r_fm["modulation_detected"])
        self.assertAlmostEqual(r_fm["fm_lfo_hz"], 5.5, delta=0.5)
        self.assertAlmostEqual(r_fm["fm_depth_cents"], 35.0, delta=6.0)
        self.assertGreater(r_fm["fm_snr_db"], 12.0)

        self.assertTrue(r_am["modulation_detected"])
        self.assertAlmostEqual(r_am["am_lfo_hz"], 6.0, delta=0.5)
        self.assertAlmostEqual(r_am["am_depth_db"], 2.2, delta=0.5)
        self.assertGreater(r_am["am_snr_db"], 12.0)

        # Detuned dual-sawtooth triad (6 oscillators, simulating SAM2635 Voice 81 Lead 2)
        detuned_hz = [130.81, 131.6, 164.81, 165.8, 196.00, 197.2]
        lead2_clean = _synth_saw_chord(SR, 0.95, detuned_hz)
        lead2_vib = _synth_saw_chord(SR, 0.95, detuned_hz, fm_lfo_hz=4.75, fm_depth_cents=45.0)
        r_l2_clean = mpk_hil.measure_vibrato_modulation(lead2_clean, SR, lfo_min_hz=4.2, lfo_max_hz=9.0)
        r_l2_vib = mpk_hil.measure_vibrato_modulation(lead2_vib, SR, lfo_min_hz=4.2, lfo_max_hz=9.0)
        self.assertLess(r_l2_clean["fm_depth_cents"], 12.0)
        self.assertGreater(r_l2_vib["fm_depth_cents"], 30.0)
        self.assertGreater(r_l2_vib["fm_snr_db"], 15.0)
        self.assertAlmostEqual(r_l2_vib["fm_lfo_hz"], 4.75, delta=0.5)

    def test_10s_48khz_stereo_performance_under_1s(self) -> None:
        dur_s = 10.0
        n = int(SR * dur_s)
        buf = [0.0] * n
        for k in range(18):
            _add_percussive_hit(buf, SR, 250.0 + k * 500.0, 0.45, 520.0, decay_ms=45.0, harmonics=3)
        wav_path = self.tmp_dir / "bench_10s.wav"
        _write_stereo_wav(wav_path, SR, buf, buf)

        t0 = time.monotonic()
        sr, left, right = mpk_hil.load_wav_stereo(wav_path)
        st = mpk_hil.window_stats((left, right), sr, 0.0, 10000.0)
        onsets = mpk_hil.detect_onsets((left, right), sr, 0.0, 10000.0)
        c = mpk_hil.spectral_centroid_hz((left[12000:16096], right[12000:16096]), sr)
        elapsed_s = time.monotonic() - t0

        self.assertEqual(len(onsets), 18)
        self.assertFalse(st["clipped"])
        self.assertGreater(c, 400.0)
        self.assertLess(elapsed_s, 1.0, f"10s 48kHz stereo analysis took {elapsed_s:.3f}s (budget < 1.0s)")

    def test_empty_silent_and_mono_edge_cases(self) -> None:
        # Empty buffer edge cases
        st_empty = mpk_hil.window_stats([], SR, 0.0, 100.0)
        self.assertEqual(st_empty["n_samples"], 0)
        self.assertFalse(st_empty["clipped"])
        self.assertEqual(mpk_hil.detect_onsets([], SR, 0.0, 100.0), [])
        self.assertEqual(mpk_hil.spectral_centroid_hz([], SR), 0.0)
        mv_empty = mpk_hil.measure_vibrato_modulation([], SR, expected_hz=5.0)
        self.assertFalse(mv_empty["modulation_detected"])
        self.assertIn("fs_env_hz", mv_empty)
        self.assertEqual(mv_empty["fm_at_expected_cents"], 0.0)

        # Mono clip_count must not double-count clipped samples
        mono = [0.0] * 4800
        mono[100] = 1.0
        mono[200] = -1.0
        st_mono = mpk_hil.window_stats(mono, SR, 0.0, 100.0)
        self.assertTrue(st_mono["clipped"])
        self.assertEqual(st_mono["clip_count"], 2)

        # Pure silence has no vibrato false positive and centroid_ratio == 0.0 when one side is silent
        silent = [0.0] * int(SR * 1.0)
        mv_sil = mpk_hil.measure_vibrato_modulation(silent, SR)
        self.assertFalse(mv_sil["modulation_detected"])
        cmp_sil = mpk_hil.compare_record_vs_playback(
            (silent, silent), SR, rec_windows=[(0.0, 300.0)], play_windows=[(400.0, 700.0)]
        )
        self.assertEqual(cmp_sil["aggregate"]["mean_centroid_ratio"], 0.0)

        # Subdevice != 0 in alsa_port_to_rawmidi_dev falls back to None
        self.assertEqual(mpk_hil.hil_worker.alsa_port_to_rawmidi_dev("hw:1,0,0"), "/dev/snd/midiC1D0")
        self.assertIsNone(mpk_hil.hil_worker.alsa_port_to_rawmidi_dev("hw:1,0,1"))


if __name__ == "__main__":
    unittest.main(verbosity=2)
