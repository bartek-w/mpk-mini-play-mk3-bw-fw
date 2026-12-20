#!/usr/bin/env python3
"""Local End-to-End Hardware-in-the-Loop (HIL) Verification Suite for BW v00.31.

Runs all 7 acoustic/MIDI/OLED/LED HIL scenarios (`HIL-01`..`HIL-07`) directly against
a locally attached Akai MPK mini Play mk3 via `tools/mpk_hil.py` + `tools/hil_worker.py`
(Linux or macOS), storing raw WAVs, JSON reports, and walkthrough traces under `hil_runs/`.
"""

from __future__ import annotations

import argparse
from dataclasses import dataclass, field
from datetime import datetime, timezone
import json
from pathlib import Path
import statistics
import sys
from typing import Any, Callable

REPO_ROOT = Path(__file__).resolve().parent.parent
if str(REPO_ROOT) not in sys.path:
    sys.path.insert(0, str(REPO_ROOT))

from tools import hil_worker, mpk_hil  # noqa: E402


CH_LIVE_KEYS = 0   # Ch 1
CH_LOOP_1 = 1      # Ch 2
CH_LOOP_2 = 2      # Ch 3
CH_LIVE_DRUMS = 9  # Ch 10
CH_METRONOME = 15  # Ch 16

METRO_NOTE_DOWNBEAT = 76  # 0x4C (Beat 1, vel 120)
METRO_NOTE_BEAT = 71      # 0x47 (Beats 2-4, vel 96)
METRO_NOTE_SUBDIV = 67    # 0x43 (Off-beat subdivs, vel 64)


@dataclass
class ScenarioContext:
    out_dir: Path = mpk_hil.DEFAULT_OUT_ROOT
    audio_backend: str = hil_worker.DEFAULT_AUDIO_BACKEND
    audio_dev: str = hil_worker.DEFAULT_AUDIO_DEV
    audio_channels: int = hil_worker.DEFAULT_CHANNELS
    midi_port: str | None = None
    alsa_mixer: dict[str, Any] | bool | None = None
    audio_settle_ms: float = 1100.0
    volume_override: float | None = None

    def run_plan(self, plan: dict[str, Any], run_name: str, timeout_s: float = 90.0) -> mpk_hil.HilRunResult:
        del timeout_s  # kept for call-site parity
        p = dict(plan)
        if self.midi_port is not None:
            p["midi_port"] = self.midi_port
        if p.get("record_audio", True):
            p.setdefault("audio_backend", self.audio_backend)
            p.setdefault("audio_dev", self.audio_dev)
            p.setdefault("channels", self.audio_channels)
            p.setdefault("audio_settle_ms", self.audio_settle_ms)
            if self.alsa_mixer is not None:
                p["mixer"] = self.alsa_mixer
            if self.volume_override is not None:
                actions = list(p.get("actions", []))
                actions.insert(0, {"op": "volume", "val": self.volume_override})
                p["actions"] = actions
        return mpk_hil.run_hil_plan(
            p,
            run_name,
            out_root=self.out_dir,
        )


@dataclass
class CheckResult:
    name: str
    passed: bool
    detail: str


@dataclass
class ScenarioResult:
    scenario_id: str
    title: str
    passed: bool
    checks: list[CheckResult] = field(default_factory=list)
    metrics: dict[str, Any] = field(default_factory=dict)
    artifacts: list[str] = field(default_factory=list)
    error: str | None = None

    def to_dict(self) -> dict[str, Any]:
        return {
            "scenario_id": self.scenario_id,
            "title": self.title,
            "passed": self.passed,
            "error": self.error,
            "checks": [{"name": c.name, "passed": c.passed, "detail": c.detail} for c in self.checks],
            "metrics": self.metrics,
            "artifacts": self.artifacts,
        }


def _check(checks: list[CheckResult], name: str, cond: bool, detail: str) -> None:
    checks.append(CheckResult(name=name, passed=bool(cond), detail=detail))


def _intervals_ms(times: list[float]) -> list[float]:
    return [times[i + 1] - times[i] for i in range(len(times) - 1)]


def _note_on_events(
    midi_events: list[dict[str, Any]],
    channel: int,
    *,
    t0_ms: float | None = None,
    t1_ms: float | None = None,
    note: int | set[int] | None = None,
) -> list[dict[str, Any]]:
    notes = note if isinstance(note, set) else ({note} if note is not None else None)
    out: list[dict[str, Any]] = []
    for ev in midi_events:
        t = float(ev["t_ms"])
        if t0_ms is not None and t < t0_ms:
            continue
        if t1_ms is not None and t > t1_ms:
            continue
        if (int(ev["status"]) & 0xF0) != 0x90:
            continue
        if ev.get("channel") != channel:
            continue
        if (ev.get("data2") or 0) <= 0:
            continue
        if notes is not None and ev.get("data1") not in notes:
            continue
        out.append(ev)
    return out


# ---------------------------------------------------------------------------
# Reusable Timeline Action Builders & Deterministic Baseline Normalizer
# ---------------------------------------------------------------------------


def _arm_loop_actions(pad_idx: int) -> list[dict[str, Any]]:
    """Press `NOTE REPEAT + PAD N` cleanly without accidental cancel on release."""
    return [
        {"op": "button", "name": "note_repeat", "mode": "press"},
        {"op": "sleep", "ms": 30},
        {"op": "pad", "idx": pad_idx, "mode": "tap", "pressure": 0.85, "hold_ms": 40},
        {"op": "sleep", "ms": 20},
        {"op": "button", "name": "note_repeat", "mode": "release"},
    ]


def _wait_countin_to_rec_start_actions(timeout_ms: float = 8000.0) -> list[dict[str, Any]]:
    """Wait reliably through Count-In Beat 4 (`3x 9F 47`) to Recording Bar 1 Beat 1 (`9F 4C`)."""
    return [
        {
            "op": "wait_midi",
            "status_hex": "9F",
            "data1": METRO_NOTE_BEAT,
            "min_vel": 1,
            "min_count": 3,
            "timeout_ms": timeout_ms,
        },
        {
            "op": "wait_midi",
            "status_hex": "9F",
            "data1": METRO_NOTE_DOWNBEAT,
            "min_vel": 1,
            "min_count": 1,
            "timeout_ms": 3000.0,
        },
    ]


def _select_curve_actions(pad_idx: int) -> list[dict[str, Any]]:
    """Select key (`0..3`) or pad (`4..7`) velocity curve via `FULL LEVEL + PAD`."""
    return [
        {"op": "button", "name": "full_level", "mode": "press"},
        {"op": "sleep", "ms": 30},
        {"op": "pad", "idx": pad_idx, "mode": "tap", "pressure": 0.85, "hold_ms": 40},
        {"op": "sleep", "ms": 20},
        {"op": "button", "name": "full_level", "mode": "release"},
        {"op": "sleep", "ms": 40},
    ]


def reset_to_baseline(
    ctx: ScenarioContext,
    *,
    run_tag: str,
    target_voice: int = 0,
    target_kit: int = 0,
    target_bpm: int = 120,
    clear_loops: bool = True,
) -> dict[str, Any]:
    """Deterministically normalize hardware to clean State C, KEYS focus, 120 BPM, target voice/kit."""
    # Step 1: Inspect live state & occupied loop slots (hold NOTE REPEAT briefly to read Pad LEDs)
    inspect_plan = {
        "record_audio": False,
        "audio_settle_ms": 0,
        "tail_ms": 20,
        "actions": [
            {"op": "clear_overrides"},
            {"op": "sleep", "ms": 40},
            {"op": "button", "name": "note_repeat", "mode": "press"},
            {"op": "sleep", "ms": 70},
            {"op": "snapshot", "label": "nr_inspect", "screen": False, "leds": True, "state": True, "info": True},
            {"op": "sleep", "ms": 130},
            {"op": "snapshot", "label": "nr_inspect_b", "screen": False, "leds": True, "state": False, "info": False},
            {"op": "sleep", "ms": 130},
            {"op": "snapshot", "label": "nr_inspect_c", "screen": False, "leds": True, "state": False, "info": False},
            {"op": "button", "name": "note_repeat", "mode": "release"},
            {"op": "sleep", "ms": 40},
        ],
    }
    insp = ctx.run_plan(inspect_plan, f"{run_tag}_00_inspect", timeout_s=30.0)
    snap = insp.snapshot("nr_inspect")
    st = snap["state"]
    # OR pad LEDs across 3 samples (~130 ms apart) so a 200 ms blinking selected loop pad is never missed
    insp_led_snaps = [insp.snapshot(lbl)["leds"]["named"] for lbl in ("nr_inspect", "nr_inspect_b", "nr_inspect_c")]
    leds = {k: max(s.get(k, 0) for s in insp_led_snaps) for k in insp_led_snaps[0]}

    actions: list[dict[str, Any]] = []

    # Cancel any active armed/recording state if LED 13 was blinking, then clear occupied loops
    occupied_pads = [i for i in range(8) if leds.get(f"PAD_{i + 1}", 0) > 0]
    if clear_loops and occupied_pads:
        actions.append({"op": "button", "name": "note_repeat", "mode": "press"})
        actions.append({"op": "sleep", "ms": 60})
        for p in occupied_pads:
            actions.append({"op": "pad", "idx": p, "mode": "press", "pressure": 0.85})
            actions.append({"op": "sleep", "ms": 4200})
            actions.append({"op": "pad", "idx": p, "mode": "release"})
            actions.append({"op": "sleep", "ms": 80})
        actions.append({"op": "button", "name": "note_repeat", "mode": "release"})
        actions.append({"op": "sleep", "ms": 60})

    # Idempotent reset to State C (INTERNAL SOUNDS ON, Metronome OFF):
    # Long press (>= 650 ms) guarantees State B from any state; short tap steps B -> C.
    actions.extend(
        [
            {"op": "button", "name": "internal_sounds", "mode": "tap", "hold_ms": 760, "after_ms": 70},
            {"op": "button", "name": "internal_sounds", "mode": "tap", "hold_ms": 55, "after_ms": 70},
        ]
    )

    # Disable Drums Note Repeat if active
    if st.get("nr_on"):
        actions.extend(
            [
                {"op": "button", "name": "drums", "mode": "tap", "hold_ms": 40, "after_ms": 40},
                {"op": "button", "name": "arp", "mode": "tap", "hold_ms": 40, "after_ms": 40},
            ]
        )

    # Ensure KEYS focus
    actions.append({"op": "button", "name": "keys", "mode": "tap", "hold_ms": 40, "after_ms": 50})

    # Normalize KEYS octave offset to 0 (C3 = MIDI 48)
    cur_oct = int(st.get("octave_offset", 0))
    if cur_oct < 0:
        for _ in range(-cur_oct):
            actions.append({"op": "button", "name": "oct_up", "mode": "tap", "hold_ms": 40, "after_ms": 40})
    elif cur_oct > 0:
        for _ in range(cur_oct):
            actions.append({"op": "button", "name": "oct_down", "mode": "tap", "hold_ms": 40, "after_ms": 40})

    # Disable Keyboard Arp if active
    if st.get("arp_on"):
        actions.append({"op": "button", "name": "arp", "mode": "tap", "hold_ms": 40, "after_ms": 40})

    # Disable Full Level if active
    if st.get("full_level"):
        actions.append({"op": "button", "name": "full_level", "mode": "tap", "hold_ms": 40, "after_ms": 40})

    # Ensure Pad Bank A & Knob Bank A
    if st.get("pad_bank") == "B":
        actions.append({"op": "button", "name": "pad_bank", "mode": "tap", "hold_ms": 40, "after_ms": 40})
    if st.get("knob_bank") == "B":
        actions.append({"op": "button", "name": "knob_bank", "mode": "tap", "hold_ms": 40, "after_ms": 40})

    # Reset Key & Pad velocity curves to NORM
    actions.extend(_select_curve_actions(0))  # Key NORM
    actions.extend(_select_curve_actions(4))  # Pad NORM

    # Normalize BPM to target_bpm via ARP TAP TEMPO + Encoder
    cur_bpm = int(st.get("bpm", 120))
    if cur_bpm != target_bpm:
        actions.extend(
            [
                {"op": "button", "name": "tap_tempo", "mode": "press"},
                {"op": "sleep", "ms": 30},
                {"op": "encoder", "steps": target_bpm - cur_bpm, "settle_ms": 40},
                {"op": "button", "name": "tap_tempo", "mode": "release"},
                {"op": "sleep", "ms": 40},
            ]
        )

    # Normalize GM Voice in KEYS focus
    cur_voice = int(st.get("live_voice", 0))
    if cur_voice != target_voice:
        actions.append({"op": "encoder", "steps": target_voice - cur_voice, "settle_ms": 50})

    # Normalize Drum Kit if needed
    cur_kit = int(st.get("live_drum_kit", 0))
    if cur_kit != target_kit:
        actions.extend(
            [
                {"op": "button", "name": "drums", "mode": "tap", "hold_ms": 40, "after_ms": 40},
                {"op": "encoder", "steps": target_kit - cur_kit, "settle_ms": 40},
                {"op": "button", "name": "keys", "mode": "tap", "hold_ms": 40, "after_ms": 40},
            ]
        )

    actions.append({"op": "snapshot", "label": "baseline_done", "screen": False, "leds": True, "state": True, "info": False})

    norm_plan = {
        "record_audio": False,
        "audio_settle_ms": 0,
        "tail_ms": 30,
        "actions": actions,
    }
    timeout_s = max(35.0, 20.0 + 5.0 * len(occupied_pads))
    res = ctx.run_plan(norm_plan, f"{run_tag}_00_baseline", timeout_s=timeout_s)
    final_state = res.snapshot("baseline_done")["state"]

    # Second fine-adjustment pass if voice/BPM differed due to encoder step scaling
    fix_actions: list[dict[str, Any]] = []
    if int(final_state.get("live_voice", target_voice)) != target_voice:
        delta_v = (target_voice - int(final_state["live_voice"])) % 128
        if delta_v > 64:
            delta_v -= 128
        fix_actions.append({"op": "encoder", "steps": delta_v, "settle_ms": 50})
    if int(final_state.get("bpm", target_bpm)) != target_bpm:
        fix_actions.extend(
            [
                {"op": "button", "name": "tap_tempo", "mode": "press"},
                {"op": "sleep", "ms": 30},
                {"op": "encoder", "steps": target_bpm - int(final_state["bpm"]), "settle_ms": 40},
                {"op": "button", "name": "tap_tempo", "mode": "release"},
                {"op": "sleep", "ms": 40},
            ]
        )
    if fix_actions:
        fix_actions.append({"op": "snapshot", "label": "baseline_fixed", "screen": False, "leds": False, "state": True, "info": False})
        res2 = ctx.run_plan(
            {"record_audio": False, "audio_settle_ms": 0, "tail_ms": 20, "actions": fix_actions},
            f"{run_tag}_00_baseline_fix",
            timeout_s=25.0,
        )
        final_state = res2.snapshot("baseline_fixed")["state"]

    return final_state


# ---------------------------------------------------------------------------
# HIL-01: Metronome Audio & Timing (1/4, 1/4T, 3-Tier Accent, B->C->A Mute)
# ---------------------------------------------------------------------------


def run_hil_01(ctx: ScenarioContext) -> ScenarioResult:
    checks: list[CheckResult] = []
    reset_to_baseline(ctx, run_tag="hil01", target_voice=0, target_bpm=120)

    plan = {
        "record_audio": True,
        "tail_ms": 250,
        "actions": [
            # Enter State B (Metronome ON) and select 1/4 subdivision
            {"op": "button", "name": "internal_sounds", "mode": "tap", "hold_ms": 760, "after_ms": 50},
            {"op": "button", "name": "internal_sounds", "mode": "press"},
            {"op": "sleep", "ms": 30},
            {"op": "key", "idx": 0, "vel": 100, "mode": "tap", "hold_ms": 40},  # [C3 :: 1/4]
            {"op": "sleep", "ms": 20},
            {"op": "button", "name": "internal_sounds", "mode": "release"},
            # Wait for Beat 1 downbeat and capture 2 full bars (4.0 s) of 1/4 @ 120 BPM
            {"op": "wait_midi", "status_hex": "9F", "data1": METRO_NOTE_DOWNBEAT, "min_vel": 1, "timeout_ms": 4000},
            {"op": "mark", "label": "q_start"},
            {"op": "sleep", "ms": 4150},
            {"op": "mark", "label": "q_end"},
            # Switch to 1/4T ([C#3 :: 1/4T] = key idx 1)
            {"op": "button", "name": "internal_sounds", "mode": "press"},
            {"op": "sleep", "ms": 30},
            {"op": "key", "idx": 1, "vel": 100, "mode": "tap", "hold_ms": 40},
            {"op": "sleep", "ms": 20},
            {"op": "button", "name": "internal_sounds", "mode": "release"},
            {"op": "wait_midi", "status_hex": "9F", "data1": METRO_NOTE_DOWNBEAT, "min_vel": 1, "timeout_ms": 4000},
            {"op": "mark", "label": "qt_start"},
            {"op": "sleep", "ms": 4150},
            {"op": "mark", "label": "qt_end"},
            # Restore 1/4 before muting
            {"op": "button", "name": "internal_sounds", "mode": "press"},
            {"op": "sleep", "ms": 30},
            {"op": "key", "idx": 0, "vel": 100, "mode": "tap", "hold_ms": 40},
            {"op": "sleep", "ms": 20},
            {"op": "button", "name": "internal_sounds", "mode": "release"},
            # B -> C: Metronome OFF, Internal Sounds ON (wait 400 ms so last Woodblock click reverb settles)
            {"op": "button", "name": "internal_sounds", "mode": "tap", "hold_ms": 55, "after_ms": 400},
            {"op": "mark", "label": "state_c_quiet_start"},
            {"op": "sleep", "ms": 650},
            {"op": "mark", "label": "state_c_quiet_end"},
            {"op": "mark", "label": "state_c_note_start"},
            {"op": "key", "idx": 0, "vel": 100, "mode": "tap", "hold_ms": 260, "after_ms": 140},
            {"op": "mark", "label": "state_c_note_end"},
            # C -> A: Internal Sounds OFF (speaker muted, MIDI still sent; allow AC-coupled interfaces to settle amp-mute DC step)
            {"op": "button", "name": "internal_sounds", "mode": "tap", "hold_ms": 55, "after_ms": 850},
            {"op": "mark", "label": "state_a_note_start"},
            {"op": "key", "idx": 0, "vel": 100, "mode": "tap", "hold_ms": 260, "after_ms": 140},
            {"op": "mark", "label": "state_a_note_end"},
            # A -> C: Restore speaker ON
            {"op": "button", "name": "internal_sounds", "mode": "tap", "hold_ms": 55, "after_ms": 60},
        ],
    }

    res = ctx.run_plan(plan, "hil01_metronome_timing", timeout_s=60.0)
    assert res.wav_path is not None
    sr, left, right = mpk_hil.load_wav_stereo(res.wav_path)
    audio = (left, right)
    off = res.audio_start_offset_ms

    # Check clipping across active playback (1/4, 1/4T, State C), excluding the analog headphone-amp power-down DC step during C -> A
    full_stats = mpk_hil.window_stats(audio, sr, res.mark("q_start") - 50, res.mark("state_c_note_end"), audio_start_offset_ms=off)
    _check(checks, "no_clipping", not full_stats["clipped"], f"clip_count={full_stats['clip_count']} peak={full_stats['peak_db']} dBFS")

    # 1/4 analysis (include the Beat 1 click just before q_start)
    q0, q1 = res.mark("q_start") - 25.0, res.mark("q_end")
    q_midi = _note_on_events(res.midi, CH_METRONOME, t0_ms=q0, t1_ms=q1)
    q_onsets = mpk_hil.detect_onsets(
        audio, sr, q0, q1 + 150.0,
        threshold_db=-54.0, min_gap_ms=200.0, adaptive_drop_db=22.0, audio_start_offset_ms=off,
    )
    q_lat = mpk_hil.measure_action_to_audio_latency(q_midi, q_onsets, CH_METRONOME, max_latency_ms=150.0)
    pipe_lat_ms = float(q_lat["median_ms"]) if q_lat["median_ms"] is not None else 0.0
    aligned_off = off - pipe_lat_ms
    # Restrict 1/4 onsets to the matched [q0, q1] musical span after pipeline delay
    q_onsets_span = [o for o in q_onsets if (q0 + pipe_lat_ms - 20.0) <= float(o["t_ms"]) <= (q1 + pipe_lat_ms + 20.0)]
    q_midi_dt = _intervals_ms([float(e["t_ms"]) for e in q_midi])
    q_aud_dt = _intervals_ms([float(o["t_ms"]) for o in q_onsets_span])

    _check(
        checks,
        "quarter_midi_spacing",
        len(q_midi_dt) >= 7 and all(abs(dt - 500.0) <= 6.0 for dt in q_midi_dt),
        f"count={len(q_midi)} dt={[round(x, 2) for x in q_midi_dt[:10]]}",
    )
    _check(
        checks,
        "quarter_audio_spacing",
        len(q_aud_dt) >= 7 and all(abs(dt - 500.0) <= 12.0 for dt in q_aud_dt),
        f"count={len(q_onsets_span)} dt={[round(x, 2) for x in q_aud_dt[:10]]}",
    )
    _check(
        checks,
        "quarter_latency",
        q_lat["matched_count"] >= 7 and (q_lat["median_ms"] is not None and -2.0 <= q_lat["median_ms"] <= 35.0),
        f"matched={q_lat['matched_count']}/{q_lat['midi_note_on_count']} median={q_lat['median_ms']} ms std={q_lat['std_ms']} ms (backend={res.report['meta'].get('audio_backend')})",
    )

    # 1/4T analysis (6 hits/bar = 333.33 ms spacing)
    qt0, qt1 = res.mark("qt_start") - 25.0, res.mark("qt_end")
    qt_midi = _note_on_events(res.midi, CH_METRONOME, t0_ms=qt0, t1_ms=qt1)
    qt_onsets = mpk_hil.detect_onsets(
        audio, sr, qt0, qt1,
        threshold_db=-54.0, min_gap_ms=150.0, adaptive_drop_db=22.0, audio_start_offset_ms=aligned_off,
    )
    qt_midi_dt = _intervals_ms([float(e["t_ms"]) for e in qt_midi])
    qt_aud_dt = _intervals_ms([float(o["t_ms"]) for o in qt_onsets])

    _check(
        checks,
        "triplet_1_4T_midi_spacing",
        len(qt_midi_dt) >= 11 and all(abs(dt - 333.333) <= 6.0 for dt in qt_midi_dt),
        f"count={len(qt_midi)} dt={[round(x, 2) for x in qt_midi_dt[:12]]}",
    )
    _check(
        checks,
        "triplet_1_4T_audio_spacing",
        len(qt_aud_dt) >= 11 and all(abs(dt - 333.333) <= 12.0 for dt in qt_aud_dt),
        f"count={len(qt_onsets)} dt={[round(x, 2) for x in qt_aud_dt[:12]]}",
    )

    # 3-tier acoustic accent comparison across 1/4T clicks (Beat 1 = 76, Beat 3 = 71, Subdiv = 67)
    tier_rms: dict[int, list[float]] = {METRO_NOTE_DOWNBEAT: [], METRO_NOTE_BEAT: [], METRO_NOTE_SUBDIV: []}
    for ev in qt_midi:
        n = int(ev["data1"])
        if n in tier_rms:
            t_ev = float(ev["t_ms"])
            ws = mpk_hil.window_stats(audio, sr, t_ev - 5.0, t_ev + 80.0, audio_start_offset_ms=aligned_off)
            tier_rms[n].append(ws["rms_db"])
    t1_db = statistics.fmean(tier_rms[METRO_NOTE_DOWNBEAT]) if tier_rms[METRO_NOTE_DOWNBEAT] else -120.0
    t2_db = statistics.fmean(tier_rms[METRO_NOTE_BEAT]) if tier_rms[METRO_NOTE_BEAT] else -120.0
    t3_db = statistics.fmean(tier_rms[METRO_NOTE_SUBDIV]) if tier_rms[METRO_NOTE_SUBDIV] else -120.0
    _check(
        checks,
        "three_tier_acoustic_accent",
        (
            len(tier_rms[METRO_NOTE_DOWNBEAT]) >= 2
            and len(tier_rms[METRO_NOTE_BEAT]) >= 2
            and len(tier_rms[METRO_NOTE_SUBDIV]) >= 2
            and t3_db > -58.0
            and t1_db > t2_db + 1.0
            and t2_db > t3_db + 1.0
        ),
        f"Beat1(76)={t1_db:.2f} dBFS > Beats2-4(71)={t2_db:.2f} dBFS > Subdiv(67)={t3_db:.2f} dBFS",
    )

    # B -> C -> A speaker mute verification
    st_c_quiet = mpk_hil.window_stats(audio, sr, res.mark("state_c_quiet_start"), res.mark("state_c_quiet_end"), audio_start_offset_ms=aligned_off)
    st_c_note = mpk_hil.window_stats(audio, sr, res.mark("state_c_note_start"), res.mark("state_c_note_end"), audio_start_offset_ms=aligned_off)
    st_a_note = mpk_hil.window_stats(audio, sr, res.mark("state_a_note_start"), res.mark("state_a_note_end"), audio_start_offset_ms=aligned_off)
    st_a_midi = _note_on_events(res.midi, CH_LIVE_KEYS, t0_ms=res.mark("state_a_note_start") - 20, t1_ms=res.mark("state_a_note_end"))

    _check(
        checks,
        "state_b_to_c_metro_off_speaker_on",
        st_c_quiet["rms_db"] < -55.0 and st_c_note["rms_db"] > -55.0 and (st_c_note["rms_db"] - st_c_quiet["rms_db"]) >= 20.0,
        f"quiet_rms={st_c_quiet['rms_db']} dBFS, live_note_rms={st_c_note['rms_db']} dBFS (rise={st_c_note['rms_db'] - st_c_quiet['rms_db']:.1f} dB)",
    )
    _check(
        checks,
        "state_c_to_a_speaker_muted_midi_ok",
        st_a_note["rms_db"] < -55.0 and (st_c_note["rms_db"] - st_a_note["rms_db"]) >= 20.0 and len(st_a_midi) >= 1,
        f"stateA_rms={st_a_note['rms_db']} dBFS (drop={st_c_note['rms_db'] - st_a_note['rms_db']:.1f} dB), midi_notes={len(st_a_midi)}",
    )

    return ScenarioResult(
        scenario_id="HIL-01",
        title="Metronome Audio & Timing + INTERNAL SOUNDS 3-State Mute",
        passed=all(c.passed for c in checks),
        checks=checks,
        metrics={
            "quarter_latency": {k: v for k, v in q_lat.items() if k != "pairs"},
            "tier_rms_db": {"beat1_76": round(t1_db, 2), "beat2_4_71": round(t2_db, 2), "subdiv_67": round(t3_db, 2)},
            "state_c_note_rms_db": st_c_note["rms_db"],
            "state_a_note_rms_db": st_a_note["rms_db"],
        },
        artifacts=[str(res.json_path), str(res.wav_path)],
    )


# ---------------------------------------------------------------------------
# HIL-02: Melodic Keys Loop Record vs Playback Acoustic Parity (NORM & SOFT)
# ---------------------------------------------------------------------------


def run_hil_02(ctx: ScenarioContext) -> ScenarioResult:
    checks: list[CheckResult] = []
    artifacts: list[str] = []
    metrics: dict[str, Any] = {}
    curve_midi_vels: dict[str, list[int]] = {}

    for curve_name, curve_pad in (("norm", 0), ("soft", 1)):
        reset_to_baseline(ctx, run_tag=f"hil02_{curve_name}", target_voice=0, target_bpm=120)

        plan = {
            "record_audio": True,
            "tail_ms": 250,
            "actions": [
                *_select_curve_actions(curve_pad),
                *_arm_loop_actions(0),
                *_wait_countin_to_rec_start_actions(),
                {"op": "mark", "label": "rec_start"},
                {"op": "sleep", "ms": 250},
                {"op": "key", "idx": 0, "vel": 74, "mode": "tap", "hold_ms": 160},
                {"op": "sleep", "ms": 340},
                {"op": "key", "idx": 4, "vel": 88, "mode": "tap", "hold_ms": 160},
                {"op": "sleep", "ms": 340},
                # Sustained 500 ms note
                {"op": "key", "idx": 7, "vel": 82, "mode": "tap", "hold_ms": 500},
                {"op": "sleep", "ms": 100},
                # Stop at ~1850 ms (>= 1/2 bar -> silence-pads to 1 full bar = 2000 ms)
                {"op": "button", "name": "note_repeat", "mode": "tap", "hold_ms": 35},
                {"op": "mark", "label": "rec_stopped"},
                {"op": "sleep", "ms": 4300},
                {"op": "mark", "label": "play_end"},
            ],
        }
        res = ctx.run_plan(plan, f"hil02_melodic_parity_{curve_name}", timeout_s=60.0)
        assert res.wav_path is not None
        artifacts.extend([str(res.json_path), str(res.wav_path)])

        sr, left, right = mpk_hil.load_wav_stereo(res.wav_path)
        audio = (left, right)
        off = res.audio_start_offset_ms
        t_rec0 = res.mark("rec_start")
        t_stop = res.mark("rec_stopped")
        t_end = res.mark("play_end")

        rec_notes = _note_on_events(res.midi, CH_LIVE_KEYS, t0_ms=t_rec0, t1_ms=t_stop)
        play_notes = _note_on_events(res.midi, CH_LOOP_1, t0_ms=t_stop, t1_ms=t_end)
        curve_midi_vels[curve_name] = [int(e["data2"]) for e in rec_notes]

        # Match first playback cycle (3 notes) against the 3 recorded notes
        _check(
            checks,
            f"{curve_name}_midi_note_count",
            len(rec_notes) == 3 and len(play_notes) >= 3,
            f"rec={len(rec_notes)} play={len(play_notes)}",
        )
        if len(rec_notes) >= 3 and len(play_notes) >= 3:
            play_cycle = play_notes[:3]
            vel_match = [int(a["data2"]) == int(b["data2"]) for a, b in zip(rec_notes, play_cycle)]
            _check(
                checks,
                f"{curve_name}_midi_vel_parity",
                all(vel_match),
                f"rec_vels={[e['data2'] for e in rec_notes]} play_vels={[e['data2'] for e in play_cycle]}",
            )

            all_onsets = mpk_hil.detect_onsets(
                audio, sr, t_rec0, t_end + 150.0,
                threshold_db=-54.0, min_gap_ms=100.0, adaptive_drop_db=22.0, audio_start_offset_ms=off,
            )
            pipe_lat_ms = mpk_hil.estimate_audio_offset_ms(rec_notes + play_cycle, all_onsets)
            aligned_off = off - pipe_lat_ms

            win_durs = (220.0, 220.0, 520.0)
            rec_wins = [(float(e["t_ms"]) - 10.0, float(e["t_ms"]) + d) for e, d in zip(rec_notes, win_durs)]
            play_wins = [(float(e["t_ms"]) - 10.0, float(e["t_ms"]) + d) for e, d in zip(play_cycle, win_durs)]
            cmp = mpk_hil.compare_record_vs_playback(audio, sr, rec_wins, play_wins, audio_start_offset_ms=aligned_off)
            agg = cmp["aggregate"]
            metrics[curve_name] = {
                "pipeline_latency_ms": pipe_lat_ms,
                "aggregate": agg,
                "per_hit": cmp["per_hit"],
                "rec_vels": [e["data2"] for e in rec_notes],
                "play_vels": [e["data2"] for e in play_cycle],
            }
            _check(
                checks,
                f"{curve_name}_acoustic_rms_parity",
                agg["max_abs_delta_rms_db"] <= 2.5,
                f"mean_dRMS={agg['mean_delta_rms_db']} dB max_abs={agg['max_abs_delta_rms_db']} dB",
            )
            _check(
                checks,
                f"{curve_name}_acoustic_peak_parity",
                agg["max_abs_delta_peak_db"] <= 3.0,
                f"mean_dPeak={agg['mean_delta_peak_db']} dB max_abs={agg['max_abs_delta_peak_db']} dB",
            )
            _check(
                checks,
                f"{curve_name}_spectral_and_env_parity",
                0.85 <= agg["mean_centroid_ratio"] <= 1.15 and agg["min_env_corr"] >= 0.85,
                f"centroid_ratio={agg['mean_centroid_ratio']} min_env_corr={agg['min_env_corr']} max_dt={agg['max_abs_timing_offset_ms']} ms",
            )

            # Verify sustained 500 ms note stays audible during tail (+280..+470 ms) in playback
            sust_rec = mpk_hil.window_stats(audio, sr, float(rec_notes[2]["t_ms"]) + 280.0, float(rec_notes[2]["t_ms"]) + 470.0, audio_start_offset_ms=aligned_off)
            sust_play = mpk_hil.window_stats(audio, sr, float(play_cycle[2]["t_ms"]) + 280.0, float(play_cycle[2]["t_ms"]) + 470.0, audio_start_offset_ms=aligned_off)
            _check(
                checks,
                f"{curve_name}_sustained_500ms_parity",
                sust_play["rms_db"] > -56.0 and abs(sust_play["rms_db"] - sust_rec["rms_db"]) <= 3.0,
                f"sustain_tail rec={sust_rec['rms_db']} dBFS play={sust_play['rms_db']} dBFS",
            )

    if len(curve_midi_vels.get("norm", [])) >= 3 and len(curve_midi_vels.get("soft", [])) >= 3:
        soft_hotter = statistics.fmean(curve_midi_vels["soft"]) > statistics.fmean(curve_midi_vels["norm"])
        _check(
            checks,
            "soft_curve_hotter_than_norm",
            soft_hotter,
            f"norm={curve_midi_vels['norm']} soft={curve_midi_vels['soft']}",
        )

    return ScenarioResult(
        scenario_id="HIL-02",
        title="Melodic Keys Loop Record vs Playback Acoustic Parity (NORM & SOFT)",
        passed=all(c.passed for c in checks),
        checks=checks,
        metrics=metrics,
        artifacts=artifacts,
    )


# ---------------------------------------------------------------------------
# HIL-03: Drums Pad Loop Parity + DRUMS Focus CC 74 Filter Snapshot
# ---------------------------------------------------------------------------


def run_hil_03(ctx: ScenarioContext) -> ScenarioResult:
    checks: list[CheckResult] = []
    artifacts: list[str] = []
    metrics: dict[str, Any] = {}
    centroids_by_pass: dict[str, dict[str, float]] = {}
    notes_by_pass: dict[str, list[int]] = {}

    for mode_name, apply_dark_filter in (("neutral", False), ("dark_cc74", True)):
        reset_to_baseline(ctx, run_tag=f"hil03_{mode_name}", target_voice=0, target_kit=0, target_bpm=120)

        pre_actions: list[dict[str, Any]] = []
        post_actions: list[dict[str, Any]] = []
        if apply_dark_filter:
            # Enter DRUMS focus, sweep Knob 1 (FILTER CC 74) across 64 to unlock soft-takeover, then darken to 0.05
            pre_actions = [
                {"op": "button", "name": "drums", "mode": "tap", "hold_ms": 40, "after_ms": 50},
                {"op": "knob", "idx": 0, "val": 0.95, "settle_ms": 45},
                {"op": "knob", "idx": 0, "val": 0.50, "settle_ms": 45},
                {"op": "knob", "idx": 0, "val": 0.05, "settle_ms": 60},
                {"op": "button", "name": "keys", "mode": "tap", "hold_ms": 40, "after_ms": 50},
            ]
            # Restore DRUMS Filter back near default 64 before exiting
            post_actions = [
                {"op": "button", "name": "drums", "mode": "tap", "hold_ms": 40, "after_ms": 40},
                {"op": "knob", "idx": 0, "val": 0.56, "settle_ms": 45},
                {"op": "button", "name": "keys", "mode": "tap", "hold_ms": 40, "after_ms": 40},
            ]

        plan = {
            "record_audio": True,
            "tail_ms": 250,
            "actions": [
                *pre_actions,
                *_arm_loop_actions(0),
                *_wait_countin_to_rec_start_actions(),
                {"op": "mark", "label": "rec_start"},
                {"op": "sleep", "ms": 250},
                {"op": "pad", "idx": 0, "mode": "tap", "pressure": 0.85, "hold_ms": 50},
                {"op": "sleep", "ms": 450},
                {"op": "pad", "idx": 1, "mode": "tap", "pressure": 0.85, "hold_ms": 50},
                {"op": "sleep", "ms": 450},
                {"op": "pad", "idx": 2, "mode": "tap", "pressure": 0.85, "hold_ms": 50},
                {"op": "sleep", "ms": 350},
                {"op": "button", "name": "note_repeat", "mode": "tap", "hold_ms": 35},
                {"op": "mark", "label": "rec_stopped"},
                {"op": "sleep", "ms": 4300},
                {"op": "mark", "label": "play_end"},
                *post_actions,
            ],
        }

        res = ctx.run_plan(plan, f"hil03_drums_parity_{mode_name}", timeout_s=60.0)
        assert res.wav_path is not None
        artifacts.extend([str(res.json_path), str(res.wav_path)])

        sr, left, right = mpk_hil.load_wav_stereo(res.wav_path)
        audio = (left, right)
        off = res.audio_start_offset_ms
        t_rec0 = res.mark("rec_start")
        t_stop = res.mark("rec_stopped")
        t_end = res.mark("play_end")

        rec_hits = _note_on_events(res.midi, CH_LIVE_DRUMS, t0_ms=t_rec0, t1_ms=t_stop)
        play_hits = _note_on_events(res.midi, CH_LOOP_1, t0_ms=t_stop, t1_ms=t_end)
        notes_by_pass[mode_name] = [int(e["data1"]) for e in rec_hits]
        _check(
            checks,
            f"{mode_name}_drum_hit_count",
            len(rec_hits) == 3 and len(play_hits) >= 3,
            f"rec={len(rec_hits)} play={len(play_hits)}",
        )

        if apply_dark_filter:
            cc74_ch10 = [
                int(e["data2"])
                for e in res.midi
                if int(e["status"]) == (0xB0 | CH_LIVE_DRUMS) and e.get("data1") == 74
            ]
            cc74_ch2 = [
                int(e["data2"])
                for e in res.midi
                if int(e["status"]) == (0xB0 | CH_LOOP_1) and e.get("data1") == 74
            ]
            _check(
                checks,
                "dark_cc74_midi_snapshot",
                bool(cc74_ch10) and min(cc74_ch10) <= 20 and bool(cc74_ch2) and min(cc74_ch2) <= 20,
                f"Ch10 CC74={cc74_ch10[-5:]} Ch2 CC74={cc74_ch2[-5:]}",
            )

        if len(rec_hits) >= 3 and len(play_hits) >= 3:
            play_cycle = play_hits[:3]
            all_onsets = mpk_hil.detect_onsets(
                audio, sr, t_rec0, t_end + 150.0,
                threshold_db=-54.0, min_gap_ms=100.0, adaptive_drop_db=22.0, audio_start_offset_ms=off,
            )
            pipe_lat_ms = mpk_hil.estimate_audio_offset_ms(rec_hits + play_cycle, all_onsets)
            aligned_off = off - pipe_lat_ms

            rec_wins = [(float(e["t_ms"]) - 8.0, float(e["t_ms"]) + 200.0) for e in rec_hits]
            play_wins = [(float(e["t_ms"]) - 8.0, float(e["t_ms"]) + 200.0) for e in play_cycle]
            cmp = mpk_hil.compare_record_vs_playback(audio, sr, rec_wins, play_wins, audio_start_offset_ms=aligned_off)
            agg = cmp["aggregate"]
            mean_rec_c = statistics.fmean(h["rec_centroid_hz"] for h in cmp["per_hit"])
            mean_play_c = statistics.fmean(h["play_centroid_hz"] for h in cmp["per_hit"])
            centroids_by_pass[mode_name] = {"rec_hz": round(mean_rec_c, 1), "play_hz": round(mean_play_c, 1)}
            metrics[mode_name] = {
                "pipeline_latency_ms": pipe_lat_ms,
                "aggregate": agg,
                "per_hit": cmp["per_hit"],
                "mean_centroid": centroids_by_pass[mode_name],
            }

            _check(
                checks,
                f"{mode_name}_drum_rms_and_env_parity",
                agg["max_abs_delta_rms_db"] <= 2.5 and agg["min_env_corr"] >= 0.80,
                f"max_dRMS={agg['max_abs_delta_rms_db']} dB min_env_corr={agg['min_env_corr']} centroid_ratio={agg['mean_centroid_ratio']}",
            )
            _check(
                checks,
                f"{mode_name}_drum_centroid_parity",
                0.82 <= agg["mean_centroid_ratio"] <= 1.20,
                f"rec_centroid={mean_rec_c:.1f} Hz play_centroid={mean_play_c:.1f} Hz ratio={agg['mean_centroid_ratio']}",
            )

    if "neutral" in notes_by_pass and "dark_cc74" in notes_by_pass:
        _check(
            checks,
            "same_pad_bank_notes_both_passes",
            notes_by_pass["neutral"] == notes_by_pass["dark_cc74"],
            f"neutral={notes_by_pass['neutral']} dark_cc74={notes_by_pass['dark_cc74']}",
        )

    if "neutral" in centroids_by_pass and "dark_cc74" in centroids_by_pass:
        neu_rec = centroids_by_pass["neutral"]["rec_hz"]
        drk_rec = centroids_by_pass["dark_cc74"]["rec_hz"]
        drk_play = centroids_by_pass["dark_cc74"]["play_hz"]
        drop_rec_pct = 100.0 * (neu_rec - drk_rec) / max(neu_rec, 1.0)
        drop_play_pct = 100.0 * (centroids_by_pass["neutral"]["play_hz"] - drk_play) / max(centroids_by_pass["neutral"]["play_hz"], 1.0)
        metrics["filter_centroid_drop_pct"] = {"rec": round(drop_rec_pct, 1), "play": round(drop_play_pct, 1)}
        _check(
            checks,
            "dark_cc74_acoustic_centroid_shift",
            drop_rec_pct >= 15.0 and drop_play_pct >= 15.0,
            f"live_drop={drop_rec_pct:.1f}% ({neu_rec}->{drk_rec} Hz), loop_drop={drop_play_pct:.1f}% ({centroids_by_pass['neutral']['play_hz']}->{drk_play} Hz)",
        )

    return ScenarioResult(
        scenario_id="HIL-03",
        title="Drums Pad Loop Parity + DRUMS Focus CC 74 Filter Snapshot",
        passed=all(c.passed for c in checks),
        checks=checks,
        metrics=metrics,
        artifacts=artifacts,
    )


# ---------------------------------------------------------------------------
# HIL-04: Drums Note Repeat Live Pad Pressure Ramp + Drum Loop Capture
# ---------------------------------------------------------------------------


def run_hil_04(ctx: ScenarioContext) -> ScenarioResult:
    checks: list[CheckResult] = []
    reset_to_baseline(ctx, run_tag="hil04", target_voice=0, target_kit=0, target_bpm=120)

    plan = {
        "record_audio": True,
        "tail_ms": 250,
        "actions": [
            # Set Drums NR division to 1/8 (250 ms/hit @ 120 BPM) and enable Drums NR
            {"op": "button", "name": "drums", "mode": "tap", "hold_ms": 40, "after_ms": 40},
            {"op": "button", "name": "arp", "mode": "press"},
            {"op": "sleep", "ms": 30},
            {"op": "key", "idx": 2, "vel": 100, "mode": "tap", "hold_ms": 40},  # [D3 :: 1/8]
            {"op": "sleep", "ms": 20},
            {"op": "button", "name": "arp", "mode": "release"},
            {"op": "sleep", "ms": 40},
            {"op": "button", "name": "arp", "mode": "tap", "hold_ms": 40, "after_ms": 40},  # Drums NR ON
            {"op": "button", "name": "keys", "mode": "tap", "hold_ms": 40, "after_ms": 50},
            # Arm Loop 1 & wait for Recording Bar 1 Beat 1
            *_arm_loop_actions(0),
            *_wait_countin_to_rec_start_actions(),
            {"op": "mark", "label": "rec_start"},
            {"op": "sleep", "ms": 140},
            # Hold PAD 1 while ramping pressure 0.25 -> 0.92 -> 0.25 live
            {"op": "pad", "idx": 0, "mode": "press", "pressure": 0.25},
            {"op": "sleep", "ms": 560},
            {"op": "pad", "idx": 0, "mode": "pressure", "pressure": 0.58},
            {"op": "sleep", "ms": 80},
            {"op": "pad", "idx": 0, "mode": "pressure", "pressure": 0.92},
            {"op": "sleep", "ms": 580},
            {"op": "pad", "idx": 0, "mode": "pressure", "pressure": 0.55},
            {"op": "sleep", "ms": 80},
            {"op": "pad", "idx": 0, "mode": "pressure", "pressure": 0.25},
            {"op": "sleep", "ms": 360},
            {"op": "pad", "idx": 0, "mode": "release"},
            {"op": "sleep", "ms": 40},
            # Stop at ~1840 ms (>= 1/2 bar -> 1-bar loop on Ch 2)
            {"op": "button", "name": "note_repeat", "mode": "tap", "hold_ms": 35},
            {"op": "mark", "label": "rec_stopped"},
            {"op": "sleep", "ms": 4300},
            {"op": "mark", "label": "play_end"},
            # Turn Drums NR back OFF
            {"op": "button", "name": "drums", "mode": "tap", "hold_ms": 40, "after_ms": 30},
            {"op": "button", "name": "arp", "mode": "tap", "hold_ms": 40, "after_ms": 30},
            {"op": "button", "name": "keys", "mode": "tap", "hold_ms": 40, "after_ms": 30},
        ],
    }

    res = ctx.run_plan(plan, "hil04_drums_nr_pressure_ramp", timeout_s=60.0)
    assert res.wav_path is not None
    sr, left, right = mpk_hil.load_wav_stereo(res.wav_path)
    audio = (left, right)
    off = res.audio_start_offset_ms

    t_rec0 = res.mark("rec_start")
    t_stop = res.mark("rec_stopped")
    t_end = res.mark("play_end")

    rec_hits = _note_on_events(res.midi, CH_LIVE_DRUMS, t0_ms=t_rec0, t1_ms=t_stop)
    play_hits = _note_on_events(res.midi, CH_LOOP_1, t0_ms=t_stop, t1_ms=t_end)
    rec_vels = [int(e["data2"]) for e in rec_hits]
    play_vels = [int(e["data2"]) for e in play_hits[: max(len(rec_hits), 1)]]

    _check(
        checks,
        "live_nr_midi_pressure_ramp",
        len(rec_vels) >= 5 and min(rec_vels) <= 55 and max(rec_vels) >= 95 and rec_vels[0] < max(rec_vels) and rec_vels[-1] < max(rec_vels),
        f"rec_vels={rec_vels}",
    )
    _check(
        checks,
        "loop_playback_midi_pressure_ramp",
        len(play_vels) >= 5 and min(play_vels) <= 55 and max(play_vels) >= 95,
        f"play_vels={play_vels}",
    )

    all_onsets = mpk_hil.detect_onsets(
        audio, sr, t_rec0, t_end + 150.0,
        threshold_db=-54.0, min_gap_ms=100.0, adaptive_drop_db=22.0, audio_start_offset_ms=off,
    )
    pipe_lat_ms = mpk_hil.estimate_audio_offset_ms(rec_hits + play_hits[: len(rec_hits)], all_onsets)
    aligned_off = off - pipe_lat_ms

    def _hit_levels(events: list[dict[str, Any]]) -> list[tuple[int, float]]:
        out: list[tuple[int, float]] = []
        for e in events:
            t = float(e["t_ms"])
            st = mpk_hil.window_stats(audio, sr, t - 5.0, t + 140.0, audio_start_offset_ms=aligned_off)
            out.append((int(e["data2"]), st["rms_db"]))
        return out

    rec_lvls = _hit_levels(rec_hits)
    play_lvls = _hit_levels(play_hits[: len(rec_hits)]) if rec_hits else []

    rec_soft_db = [db for v, db in rec_lvls if v <= 60]
    rec_loud_db = [db for v, db in rec_lvls if v >= 95]
    play_soft_db = [db for v, db in play_lvls if v <= 60]
    play_loud_db = [db for v, db in play_lvls if v >= 95]

    rec_span = (statistics.fmean(rec_loud_db) - statistics.fmean(rec_soft_db)) if (rec_soft_db and rec_loud_db) else 0.0
    play_span = (statistics.fmean(play_loud_db) - statistics.fmean(play_soft_db)) if (play_soft_db and play_loud_db) else 0.0

    _check(
        checks,
        "live_acoustic_db_ramp",
        rec_span >= 5.0,
        f"live loud-soft={rec_span:.2f} dB (hits={[(v, round(db, 1)) for v, db in rec_lvls]})",
    )
    _check(
        checks,
        "playback_acoustic_db_ramp",
        play_span >= 5.0,
        f"play loud-soft={play_span:.2f} dB (hits={[(v, round(db, 1)) for v, db in play_lvls]})",
    )

    return ScenarioResult(
        scenario_id="HIL-04",
        title="Drums Note Repeat Live Pad Pressure Ramp + Drum Loop Capture",
        passed=all(c.passed for c in checks),
        checks=checks,
        metrics={
            "rec_vels": rec_vels,
            "play_vels": play_vels,
            "live_db_span": round(rec_span, 2),
            "play_db_span": round(play_span, 2),
        },
        artifacts=[str(res.json_path), str(res.wav_path)],
    )


# ---------------------------------------------------------------------------
# HIL-05: Chord Pad Clean Triad (No Aftertouch) + Pre-Start Held Alignment
# ---------------------------------------------------------------------------


def run_hil_05(ctx: ScenarioContext) -> ScenarioResult:
    checks: list[CheckResult] = []
    reset_to_baseline(ctx, run_tag="hil05", target_voice=0, target_bpm=120)

    plan = {
        "record_audio": True,
        "tail_ms": 250,
        "actions": [
            # --- Part A: Chord Pad (DRUMS mode PAD 1) clean triad with ZERO 0xD0 / ZERO CC 1 ---
            {"op": "button", "name": "drums", "mode": "tap", "hold_ms": 40, "after_ms": 60},
            {"op": "mark", "label": "chord_start"},
            {"op": "pad", "idx": 0, "mode": "press", "pressure": 0.55},
            {"op": "sleep", "ms": 40},
            {"op": "pad", "idx": 0, "mode": "pressure", "pressure": 0.15},
            {"op": "sleep", "ms": 350},
            {"op": "pad", "idx": 0, "mode": "pressure", "pressure": 0.98},
            {"op": "sleep", "ms": 450},
            {"op": "pad", "idx": 0, "mode": "release"},
            {"op": "sleep", "ms": 150},
            {"op": "mark", "label": "chord_end"},
            {"op": "button", "name": "keys", "mode": "tap", "hold_ms": 40, "after_ms": 60},
            # --- Part B: Pre-Start Held Alignment on Loop 1 (Ch 2) ---
            # Enable Metronome 1/4 (State B) so Beat 1 (9F 4C) provides exact hardware ground truth
            {"op": "button", "name": "internal_sounds", "mode": "tap", "hold_ms": 760, "after_ms": 40},
            {"op": "button", "name": "internal_sounds", "mode": "press"},
            {"op": "sleep", "ms": 30},
            {"op": "key", "idx": 0, "vel": 100, "mode": "tap", "hold_ms": 40},  # [C3 :: 1/4]
            {"op": "sleep", "ms": 20},
            {"op": "button", "name": "internal_sounds", "mode": "release"},
            # Arm Loop 1 cleanly after a Beat 1 downbeat -> ARMED_WAIT_BAR -> COUNT_IN
            {"op": "wait_midi", "status_hex": "9F", "data1": METRO_NOTE_DOWNBEAT, "min_vel": 1, "timeout_ms": 4000},
            {"op": "sleep", "ms": 150},
            *_arm_loop_actions(0),
            # Wait for Count-In Beat 1 (9F 4C), then Count-In Beats 2, 3, 4 (3x 9F 47), then +440 ms (~60 ms before Beat 1!)
            {"op": "wait_midi", "status_hex": "9F", "data1": METRO_NOTE_DOWNBEAT, "min_vel": 1, "timeout_ms": 4000},
            {"op": "wait_midi", "status_hex": "9F", "data1": METRO_NOTE_BEAT, "min_vel": 1, "min_count": 3, "timeout_ms": 4000},
            {"op": "sleep", "ms": 440},
            {"op": "mark", "label": "prestart_press"},
            {"op": "key", "idx": 0, "vel": 100, "mode": "press"},  # C3 pressed ~60 ms BEFORE Recording Beat 1!
            {"op": "wait_midi", "status_hex": "9F", "data1": METRO_NOTE_DOWNBEAT, "min_vel": 1, "timeout_ms": 1500},
            {"op": "mark", "label": "rec_start"},
            {"op": "sleep", "ms": 1000},  # Hold ~2 beats across Beat 1..Beat 3
            {"op": "key", "idx": 0, "mode": "release"},
            {"op": "sleep", "ms": 400},   # Stop at ~1400 ms (>= 0.5 bar -> 1-bar loop = 2000 ms)
            {"op": "button", "name": "note_repeat", "mode": "tap", "hold_ms": 35},
            {"op": "mark", "label": "rec_stopped"},
            # Audit 2 full playback bars with Metronome Beat 1 ground truth
            {"op": "wait_midi", "status_hex": "9F", "data1": METRO_NOTE_DOWNBEAT, "min_vel": 1, "timeout_ms": 4000},
            {"op": "mark", "label": "play_start"},
            {"op": "sleep", "ms": 4300},
            {"op": "mark", "label": "play_end"},
            # Return metronome to State C
            {"op": "button", "name": "internal_sounds", "mode": "tap", "hold_ms": 55},
        ],
    }

    res = ctx.run_plan(plan, "hil05_chord_no_at_and_prestart_align", timeout_s=60.0)
    assert res.wav_path is not None
    sr, left, right = mpk_hil.load_wav_stereo(res.wav_path)
    audio = (left, right)
    off = res.audio_start_offset_ms

    # ---- Part A checks: Chord Pad clean triad + ZERO 0xD0 / ZERO CC 1 ----
    t_ch0 = res.mark("chord_start")
    t_ch1 = res.mark("chord_end")
    triad_ons = _note_on_events(res.midi, CH_LIVE_KEYS, t0_ms=t_ch0 - 20, t1_ms=t_ch1)
    at_evs = [
        e for e in res.midi
        if int(e["status"]) == (0xD0 | CH_LIVE_KEYS) and t_ch0 - 20 <= float(e["t_ms"]) <= t_ch1
    ]
    cc1_evs = [
        e for e in res.midi
        if int(e["status"]) == (0xB0 | CH_LIVE_KEYS)
        and e.get("data1") == 1
        and t_ch0 - 20 <= float(e["t_ms"]) <= t_ch1
    ]
    _check(
        checks,
        "chord_pad_clean_triad",
        len(triad_ons) == 3 and sorted(int(e["data1"]) for e in triad_ons) == [48, 52, 55],
        f"notes={[e['data1'] for e in triad_ons]} vels={[e['data2'] for e in triad_ons]}",
    )
    _check(
        checks,
        "chord_pad_zero_at_and_cc1",
        len(at_evs) == 0 and len(cc1_evs) == 0,
        f"0xD0_count={len(at_evs)} cc1_count={len(cc1_evs)}",
    )

    # ---- Part B checks: Pre-Start Held C3 Alignment ----
    t_pre = res.mark("prestart_press")
    t_rec0 = res.mark("rec_start")
    t_p0 = res.mark("play_start") - 30.0
    t_p1 = res.mark("play_end")

    # Find exact live C3 Note On and exact Recording Beat 1 Metronome click
    live_c3 = _note_on_events(res.midi, CH_LIVE_KEYS, t0_ms=t_pre - 30, t1_ms=t_rec0 + 50, note=48)
    rec_b1_clicks = _note_on_events(res.midi, CH_METRONOME, t0_ms=t_rec0 - 80, t1_ms=t_rec0 + 50, note=METRO_NOTE_DOWNBEAT)
    lead_ms = (float(rec_b1_clicks[-1]["t_ms"]) - float(live_c3[0]["t_ms"])) if (live_c3 and rec_b1_clicks) else -999.0
    _check(
        checks,
        "prestart_c3_pressed_before_beat1",
        bool(live_c3) and bool(rec_b1_clicks) and 10.0 <= lead_ms <= 160.0,
        f"live_C3_lead_before_Beat1={lead_ms:.2f} ms (count={len(live_c3)})",
    )

    # Audit Loop 1 (Ch 2) playback alignment against Metronome Beat 1 downbeats (±10 ms) & ~2-beat hold
    metro_b1 = _note_on_events(res.midi, CH_METRONOME, t0_ms=t_p0, t1_ms=t_p1, note=METRO_NOTE_DOWNBEAT)
    loop1_on = _note_on_events(res.midi, CH_LOOP_1, t0_ms=t_p0, t1_ms=t_p1, note=48)
    loop1_off = [
        e for e in res.midi
        if (
            (int(e["status"]) == (0x80 | CH_LOOP_1))
            or (int(e["status"]) == (0x90 | CH_LOOP_1) and int(e.get("data2") or 0) == 0)
        )
        and int(e.get("data1") or -1) == 48
        and t_p0 <= float(e["t_ms"]) <= t_p1
    ]

    beat1_offsets_ms: list[float] = []
    hold_durs_ms: list[float] = []
    for on in loop1_on:
        t_on = float(on["t_ms"])
        if metro_b1:
            nearest = min(metro_b1, key=lambda m: abs(float(m["t_ms"]) - t_on))
            beat1_offsets_ms.append(t_on - float(nearest["t_ms"]))
        offs_after = [float(o["t_ms"]) - t_on for o in loop1_off if float(o["t_ms"]) > t_on + 100.0]
        if offs_after:
            hold_durs_ms.append(offs_after[0])

    max_abs_b1_err = max((abs(x) for x in beat1_offsets_ms), default=999.0)
    _check(
        checks,
        "loop1_c3_aligned_on_beat1",
        len(loop1_on) >= 2 and max_abs_b1_err <= 10.0,
        f"play_count={len(loop1_on)} offsets_ms={[round(x, 2) for x in beat1_offsets_ms]} max_abs={max_abs_b1_err:.2f} ms",
    )
    _check(
        checks,
        "loop1_c3_sustained_two_beats",
        bool(hold_durs_ms) and all(820.0 <= d <= 1180.0 for d in hold_durs_ms),
        f"hold_durs_ms={[round(d, 1) for d in hold_durs_ms]}",
    )

    # Verify audible sustained acoustic playback of Loop 1 C3 (+120..+420 ms after Beat 1, clear of Beat 1 & Beat 2 woodblocks!)
    sust_rms_list: list[float] = []
    for on in loop1_on[:2]:
        t_on = float(on["t_ms"])
        st = mpk_hil.window_stats(audio, sr, t_on + 120.0, t_on + 420.0, audio_start_offset_ms=off)
        sust_rms_list.append(st["rms_db"])
    min_sust_rms = min(sust_rms_list) if sust_rms_list else -120.0
    _check(
        checks,
        "loop1_c3_audible_acoustic_sustain",
        len(sust_rms_list) >= 2 and min_sust_rms > -56.0,
        f"sustain_window_rms_db={[round(x, 2) for x in sust_rms_list]} (threshold > -56.0 dBFS)",
    )

    return ScenarioResult(
        scenario_id="HIL-05",
        title="Chord Pad Clean Triad (No Aftertouch) & Pre-Start Held Alignment",
        passed=all(c.passed for c in checks),
        checks=checks,
        metrics={
            "chord_triad_notes": [int(e["data1"]) for e in triad_ons],
            "chord_at_count": len(at_evs),
            "chord_cc1_count": len(cc1_evs),
            "prestart_lead_ms": round(lead_ms, 2),
            "beat1_offsets_ms": [round(x, 2) for x in beat1_offsets_ms],
            "hold_durs_ms": [round(d, 1) for d in hold_durs_ms],
            "sustain_rms_db": [round(x, 2) for x in sust_rms_list],
        },
        artifacts=[str(res.json_path), str(res.wav_path)],
    )


# ---------------------------------------------------------------------------
# HIL-06: Full Sync Stress — Metronome 1/4 + Drums NR 1/4 L1 + Keys Arp 1/4 L2
# ---------------------------------------------------------------------------


def run_hil_06(ctx: ScenarioContext) -> ScenarioResult:
    checks: list[CheckResult] = []
    reset_to_baseline(ctx, run_tag="hil06", target_voice=0, target_kit=0, target_bpm=120)

    plan = {
        "record_audio": True,
        "tail_ms": 250,
        "actions": [
            # Configure Keys Arp 1/4 ON
            {"op": "button", "name": "arp", "mode": "press"},
            {"op": "sleep", "ms": 30},
            {"op": "key", "idx": 0, "vel": 100, "mode": "tap", "hold_ms": 40},  # [C3 :: 1/4]
            {"op": "sleep", "ms": 20},
            {"op": "button", "name": "arp", "mode": "release"},
            {"op": "sleep", "ms": 30},
            {"op": "button", "name": "arp", "mode": "tap", "hold_ms": 40, "after_ms": 40},
            # Configure Drums NR 1/4 ON
            {"op": "button", "name": "drums", "mode": "tap", "hold_ms": 40, "after_ms": 40},
            {"op": "button", "name": "arp", "mode": "press"},
            {"op": "sleep", "ms": 30},
            {"op": "key", "idx": 0, "vel": 100, "mode": "tap", "hold_ms": 40},
            {"op": "sleep", "ms": 20},
            {"op": "button", "name": "arp", "mode": "release"},
            {"op": "sleep", "ms": 30},
            {"op": "button", "name": "arp", "mode": "tap", "hold_ms": 40, "after_ms": 40},
            {"op": "button", "name": "keys", "mode": "tap", "hold_ms": 40, "after_ms": 40},
            # Enable Metronome 1/4 (State B)
            {"op": "button", "name": "internal_sounds", "mode": "tap", "hold_ms": 760, "after_ms": 40},
            {"op": "button", "name": "internal_sounds", "mode": "press"},
            {"op": "sleep", "ms": 30},
            {"op": "key", "idx": 0, "vel": 100, "mode": "tap", "hold_ms": 40},
            {"op": "sleep", "ms": 20},
            {"op": "button", "name": "internal_sounds", "mode": "release"},
            # --- Record Loop 1 (PAD 1, 2 bars of 1/4 Drums NR) ---
            {"op": "wait_midi", "status_hex": "9F", "data1": METRO_NOTE_DOWNBEAT, "min_vel": 1, "timeout_ms": 4000},
            {"op": "sleep", "ms": 150},
            *_arm_loop_actions(0),
            # Wait for Count-In Beat 1 -> enter PAD 1 hold late in Count-In Beat 4 -> clean Beat 1 start!
            {"op": "wait_midi", "status_hex": "9F", "data1": METRO_NOTE_DOWNBEAT, "min_vel": 1, "timeout_ms": 4000},
            {"op": "sleep", "ms": 1750},
            {"op": "pad", "idx": 0, "mode": "press", "pressure": 0.85},
            # Wait for Rec Bar 1 Beat 1 & Rec Bar 2 Beat 1 -> release & stop at Bar 2 Beat 4.5
            {"op": "wait_midi", "status_hex": "9F", "data1": METRO_NOTE_DOWNBEAT, "min_vel": 1, "min_count": 2, "timeout_ms": 6000},
            {"op": "sleep", "ms": 1750},
            {"op": "pad", "idx": 0, "mode": "release"},
            {"op": "button", "name": "note_repeat", "mode": "tap", "hold_ms": 35},
            # --- Record Loop 2 (PAD 2, 2 bars of 1/4 Keys Arp) ---
            {"op": "wait_midi", "status_hex": "9F", "data1": METRO_NOTE_DOWNBEAT, "min_vel": 1, "timeout_ms": 4000},
            {"op": "sleep", "ms": 150},
            *_arm_loop_actions(1),
            {"op": "wait_midi", "status_hex": "9F", "data1": METRO_NOTE_DOWNBEAT, "min_vel": 1, "timeout_ms": 4000},
            {"op": "sleep", "ms": 1750},
            {"op": "key", "idx": 12, "vel": 95, "mode": "press"},  # C4
            {"op": "wait_midi", "status_hex": "9F", "data1": METRO_NOTE_DOWNBEAT, "min_vel": 1, "min_count": 2, "timeout_ms": 6000},
            {"op": "sleep", "ms": 1750},
            {"op": "key", "idx": 12, "mode": "release"},
            {"op": "button", "name": "note_repeat", "mode": "tap", "hold_ms": 35},
            # Disable live Arp & Drums NR so only Metronome + Loop 1 + Loop 2 play during audit
            {"op": "sleep", "ms": 60},
            {"op": "button", "name": "arp", "mode": "tap", "hold_ms": 35, "after_ms": 30},
            {"op": "button", "name": "drums", "mode": "tap", "hold_ms": 35, "after_ms": 30},
            {"op": "button", "name": "arp", "mode": "tap", "hold_ms": 35, "after_ms": 30},
            {"op": "button", "name": "keys", "mode": "tap", "hold_ms": 35, "after_ms": 30},
            # Audit 2 full bars + wrap (5.2 s = 10+ beats @ 500 ms)
            {"op": "wait_midi", "status_hex": "9F", "data1": METRO_NOTE_DOWNBEAT, "min_vel": 1, "timeout_ms": 4000},
            {"op": "mark", "label": "audit_start"},
            {"op": "sleep", "ms": 5200},
            {"op": "mark", "label": "audit_end"},
            # Return metronome to State C
            {"op": "button", "name": "internal_sounds", "mode": "tap", "hold_ms": 55},
        ],
    }

    res = ctx.run_plan(plan, "hil06_full_sync_stress", timeout_s=90.0)
    assert res.wav_path is not None
    sr, left, right = mpk_hil.load_wav_stereo(res.wav_path)
    audio = (left, right)
    off = res.audio_start_offset_ms

    t0 = res.mark("audit_start") - 25.0
    t1 = res.mark("audit_end")

    audit_stats = mpk_hil.window_stats(audio, sr, t0, t1, audio_start_offset_ms=off)
    _check(checks, "no_clipping_3_engines", not audit_stats["clipped"], f"clip_count={audit_stats['clip_count']} peak={audit_stats['peak_db']} dBFS")

    m_ev = _note_on_events(res.midi, CH_METRONOME, t0_ms=t0, t1_ms=t1)
    l1_ev = _note_on_events(res.midi, CH_LOOP_1, t0_ms=t0, t1_ms=t1)
    l2_ev = _note_on_events(res.midi, CH_LOOP_2, t0_ms=t0, t1_ms=t1)

    m_dt = _intervals_ms([float(e["t_ms"]) for e in m_ev])
    l1_dt = _intervals_ms([float(e["t_ms"]) for e in l1_ev])
    l2_dt = _intervals_ms([float(e["t_ms"]) for e in l2_ev])

    _check(
        checks,
        "midi_lockstep_counts_and_spacing",
        len(m_dt) >= 9 and len(l1_dt) >= 9 and len(l2_dt) >= 9
        and all(abs(d - 500.0) <= 6.0 for d in m_dt)
        and all(abs(d - 500.0) <= 6.0 for d in l1_dt)
        and all(abs(d - 500.0) <= 6.0 for d in l2_dt),
        f"counts=(metro:{len(m_ev)}, L1:{len(l1_ev)}, L2:{len(l2_ev)}) max_err=({max((abs(d-500) for d in m_dt), default=99):.2f}, {max((abs(d-500) for d in l1_dt), default=99):.2f}, {max((abs(d-500) for d in l2_dt), default=99):.2f}) ms",
    )

    # Cross-channel phase spread on each beat (including loop wrap)
    spreads: list[float] = []
    for me in m_ev:
        tm = float(me["t_ms"])
        c1 = [float(e["t_ms"]) for e in l1_ev if abs(float(e["t_ms"]) - tm) <= 60.0]
        c2 = [float(e["t_ms"]) for e in l2_ev if abs(float(e["t_ms"]) - tm) <= 60.0]
        if c1 and c2:
            ts = [tm, c1[0], c2[0]]
            spreads.append(max(ts) - min(ts))
    max_spread = max(spreads) if spreads else 999.0
    _check(
        checks,
        "cross_channel_phase_spread",
        len(spreads) >= 9 and max_spread <= 10.0,
        f"aligned_beats={len(spreads)} max_spread={max_spread:.2f} ms",
    )

    # Real analog audio onset spacing across 2 bars + wrap
    raw_aud_onsets = mpk_hil.detect_onsets(
        audio, sr, t0, t1 + 150.0,
        threshold_db=-54.0, min_gap_ms=250.0, adaptive_drop_db=22.0, audio_start_offset_ms=off,
    )
    pipe_lat_ms = mpk_hil.estimate_audio_offset_ms(m_ev, raw_aud_onsets, CH_METRONOME)
    aud_onsets = [o for o in raw_aud_onsets if (t0 + pipe_lat_ms - 25.0) <= float(o["t_ms"]) <= (t1 + pipe_lat_ms + 25.0)]
    aud_dt = _intervals_ms([float(o["t_ms"]) for o in aud_onsets])
    max_aud_err = max((abs(d - 500.0) for d in aud_dt), default=999.0)
    _check(
        checks,
        "audio_onset_spacing_across_wrap",
        len(aud_dt) >= 9 and max_aud_err <= 10.0,
        f"audio_onsets={len(aud_onsets)} max_err={max_aud_err:.2f} ms dt={[round(x, 1) for x in aud_dt[:12]]}",
    )

    return ScenarioResult(
        scenario_id="HIL-06",
        title="Full Sync Stress — Metronome 1/4 + Drums NR 1/4 L1 + Keys Arp 1/4 L2 (2 Bars + Wrap)",
        passed=all(c.passed for c in checks),
        checks=checks,
        metrics={
            "midi_counts": {"metro": len(m_ev), "loop1": len(l1_ev), "loop2": len(l2_ev)},
            "max_cross_channel_spread_ms": round(max_spread, 3),
            "audio_onset_count": len(aud_onsets),
            "audio_intervals_ms": [round(x, 2) for x in aud_dt],
        },
        artifacts=[str(res.json_path), str(res.wav_path)],
    )


# ---------------------------------------------------------------------------
# HIL-07: Looper & Count-In UX Walkthrough Trace (OLED + LEDs + Audio + Timing)
# ---------------------------------------------------------------------------


def _format_walkthrough_md(
    res: mpk_hil.HilRunResult,
    audio_onsets: list[dict[str, Any]],
) -> str:
    lines: list[str] = [
        "# HIL-07 Looper & Count-In UX Walkthrough Trace (`v00.31`)",
        "",
        f"- **Generated:** `{datetime.now(timezone.utc).isoformat()}`",
        f"- **Report JSON:** `{res.json_path}`",
        f"- **Stereo WAV:** `{res.wav_path}`",
        f"- **MIDI Events:** `{len(res.midi)}` | **Audio Onsets:** `{len(audio_onsets)}` | **Snapshots:** `{len(res.snapshots)}`",
        "",
    ]

    prev_t: float | None = None
    for idx, snap in enumerate(res.snapshots, start=1):
        t_ms = float(snap["t_ms"])
        dt_str = f"+{t_ms - prev_t:.1f} ms" if prev_t is not None else "0.0 ms"
        prev_t = t_ms

        leds_named = snap.get("leds", {}).get("named", {})
        panel_leds = " ".join(f"{k}={v}" for k, v in leds_named.items() if not k.startswith("PAD_") and v > 0)
        pad_leds = " ".join(f"P{i}={leds_named.get(f'PAD_{i}', 0)}" for i in range(1, 9) if leds_named.get(f"PAD_{i}", 0) > 0)
        st = snap.get("state", {})
        tick = snap.get("info", {}).get("tick_20us")

        lines.extend(
            [
                f"## Step {idx:02d}: `{snap['label']}` (`t = {t_ms:.1f} ms`, `Δ = {dt_str}`)",
                f"- **MCU Tick (20 us):** `{tick}` | **Focus:** `{st.get('keys_drums_mode')}` | **BPM:** `{st.get('bpm')}` | **Internal Sounds:** `{st.get('internal_sounds_on')}`",
                f"- **Panel LEDs:** `{panel_leds or 'all 0'}`",
                f"- **Pad LEDs:** `{pad_leds or 'all 0'}`",
            ]
        )
        scr = snap.get("screen", {})
        if "ascii" in scr:
            lines.append("")
            lines.append("```text")
            lines.append(scr["ascii"])
            lines.append("```")
        lines.append("")

    if audio_onsets:
        lines.append("## Detected Audio Onsets")
        lines.append("")
        lines.append("| # | Time (ms) | Peak (dBFS) | RMS (dBFS) |")
        lines.append("|---:|---:|---:|---:|")
        for i, o in enumerate(audio_onsets[:40], start=1):
            lines.append(f"| {i} | {o['t_ms']:.1f} | {o['peak_db']:.2f} | {o['rms_db']:.2f} |")
        lines.append("")

    return "\n".join(lines)


def run_hil_07(ctx: ScenarioContext) -> ScenarioResult:
    checks: list[CheckResult] = []
    reset_to_baseline(ctx, run_tag="hil07", target_voice=0, target_bpm=120)

    plan = {
        "record_audio": True,
        "tail_ms": 250,
        "actions": [
            # Sync mid-bar deterministically: Metro ON -> wait Beat 1 -> sleep 350 ms -> Metro OFF (State C)
            {"op": "button", "name": "internal_sounds", "mode": "tap", "hold_ms": 760},
            {"op": "wait_midi", "status_hex": "9F", "data1": METRO_NOTE_DOWNBEAT, "min_vel": 1, "timeout_ms": 4000},
            {"op": "sleep", "ms": 350},
            {"op": "button", "name": "internal_sounds", "mode": "tap", "hold_ms": 55},
            # 1. Arm Loop 1 mid-bar -> guaranteed ARMED_WAIT_BAR
            *_arm_loop_actions(0),
            {"op": "sleep", "ms": 80},
            {"op": "snapshot", "label": "01_armed_wait_bar"},
            # 2. Wait for Count-In Beat 1 (temporary metronome unmute!)
            {"op": "wait_midi", "status_hex": "9F", "data1": METRO_NOTE_DOWNBEAT, "min_vel": 1, "timeout_ms": 4000},
            {"op": "mark", "label": "count_in_start"},
            {"op": "sleep", "ms": 120},
            {"op": "snapshot", "label": "02_count_in_beat1"},
            # 3. Count-In Beat 3 progress snapshot
            {"op": "wait_midi", "status_hex": "9F", "data1": METRO_NOTE_BEAT, "min_vel": 1, "min_count": 2, "timeout_ms": 3000},
            {"op": "sleep", "ms": 80},
            {"op": "snapshot", "label": "03_count_in_beat3"},
            # 4. Recording Start Beat 1 -> auto-mute metronome after 'start' click
            {"op": "wait_midi", "status_hex": "9F", "data1": METRO_NOTE_DOWNBEAT, "min_vel": 1, "timeout_ms": 3000},
            {"op": "mark", "label": "rec_start"},
            {"op": "sleep", "ms": 140},
            {"op": "snapshot", "label": "04_recording_beat1"},
            # Play two piano notes & stop >= 1/2 bar to form 1-bar loop
            {"op": "sleep", "ms": 180},
            {"op": "key", "idx": 0, "vel": 95, "mode": "tap", "hold_ms": 140},
            {"op": "sleep", "ms": 320},
            {"op": "key", "idx": 4, "vel": 95, "mode": "tap", "hold_ms": 140},
            {"op": "sleep", "ms": 320},
            {"op": "button", "name": "note_repeat", "mode": "tap", "hold_ms": 35},
            {"op": "mark", "label": "rec_stopped"},
            {"op": "sleep", "ms": 2150},
            {"op": "snapshot", "label": "05_idle_playing"},
            # 5. Hold NOTE REPEAT -> solid LED 13 (32), PAD 1 bright (32), Looper Overview OLED
            {"op": "button", "name": "note_repeat", "mode": "press"},
            {"op": "sleep", "ms": 120},
            {"op": "snapshot", "label": "06_nr_held_overview"},
            # 6. Short-tap PAD 1 (< 650 ms) -> Mute + Select; verify full 1-bar (> 2000 ms) silence
            {"op": "pad", "idx": 0, "mode": "tap", "pressure": 0.85, "hold_ms": 120},
            {"op": "sleep", "ms": 120},
            {"op": "snapshot", "label": "07_short_tap_mute_select"},
            {"op": "mark", "label": "muted_window_start"},
            {"op": "sleep", "ms": 2150},
            {"op": "mark", "label": "muted_window_end"},
            # 7. Short-tap PAD 1 again -> Unmute + Select; verify playback resumes across 1 full bar
            {"op": "pad", "idx": 0, "mode": "tap", "pressure": 0.85, "hold_ms": 120},
            {"op": "sleep", "ms": 120},
            {"op": "snapshot", "label": "08_short_tap_unmute_select"},
            {"op": "mark", "label": "unmuted_window_start"},
            {"op": "sleep", "ms": 2150},
            {"op": "mark", "label": "unmuted_window_end"},
            # 8. Release & re-hold NOTE REPEAT, then 800 ms long-press PAD 1 -> Select-Only (no mute!)
            {"op": "button", "name": "note_repeat", "mode": "release"},
            {"op": "sleep", "ms": 100},
            {"op": "button", "name": "note_repeat", "mode": "press"},
            {"op": "sleep", "ms": 80},
            {"op": "pad", "idx": 0, "mode": "press", "pressure": 0.85},
            {"op": "sleep", "ms": 800},
            {"op": "pad", "idx": 0, "mode": "release"},
            {"op": "sleep", "ms": 120},
            {"op": "snapshot", "label": "09_long_press_select_only"},
            # 9. Hold PAD 1 to 2.25 s -> DELETE warning -> release (< 4.0 s) to abort!
            {"op": "pad", "idx": 0, "mode": "press", "pressure": 0.85},
            {"op": "sleep", "ms": 2250},
            {"op": "snapshot", "label": "10_delete_warn_2s"},
            {"op": "pad", "idx": 0, "mode": "release"},
            {"op": "sleep", "ms": 140},
            {"op": "snapshot", "label": "11_delete_aborted"},
            {"op": "sleep", "ms": 130},
            {"op": "snapshot", "label": "11b_delete_aborted_blink", "screen": False},
            {"op": "sleep", "ms": 130},
            {"op": "snapshot", "label": "11c_delete_aborted_blink", "screen": False},
            # 10. Hold PAD 1 to 4.25 s -> Confirm Delete -> PAD 1 LED=0, memory reclaimed!
            {"op": "pad", "idx": 0, "mode": "press", "pressure": 0.85},
            {"op": "sleep", "ms": 4250},
            {"op": "pad", "idx": 0, "mode": "release"},
            {"op": "sleep", "ms": 140},
            {"op": "snapshot", "label": "12_deleted_4s"},
            {"op": "sleep", "ms": 130},
            {"op": "snapshot", "label": "12b_deleted_4s_blink", "screen": False},
            {"op": "sleep", "ms": 130},
            {"op": "snapshot", "label": "12c_deleted_4s_blink", "screen": False},
            {"op": "button", "name": "note_repeat", "mode": "release"},
            {"op": "sleep", "ms": 120},
            {"op": "snapshot", "label": "13_final_idle"},
        ],
    }

    res = ctx.run_plan(plan, "hil07_ux_walkthrough", timeout_s=75.0)
    assert res.wav_path is not None
    sr, left, right = mpk_hil.load_wav_stereo(res.wav_path)
    audio = (left, right)
    off = res.audio_start_offset_ms

    onsets = mpk_hil.detect_onsets(
        audio, sr, res.mark("count_in_start") - 30, res.snapshots[-1]["t_ms"],
        threshold_db=-54.0, min_gap_ms=80.0, adaptive_drop_db=22.0, audio_start_offset_ms=off,
    )

    walkthrough_md = _format_walkthrough_md(res, onsets)
    md_path = res.run_dir / "hil07_walkthrough.md"
    md_path.write_text(walkthrough_md, encoding="utf-8")

    # Verify key state/LED/MIDI/audio milestones
    snap_nr_hold = res.snapshot("06_nr_held_overview")
    abort_snaps = [res.snapshot(lbl) for lbl in ("11_delete_aborted", "11b_delete_aborted_blink", "11c_delete_aborted_blink")]
    del_snaps = [res.snapshot(lbl) for lbl in ("12_deleted_4s", "12b_deleted_4s_blink", "12c_deleted_4s_blink")]

    # Confirm metronome auto-muted during recording (no 9F 47 beats after rec_start)
    rec_metro_beats = _note_on_events(
        res.midi, CH_METRONOME, t0_ms=res.mark("rec_start") + 50, t1_ms=res.mark("rec_stopped"), note=METRO_NOTE_BEAT
    )
    _check(
        checks,
        "metronome_auto_muted_during_rec",
        len(rec_metro_beats) == 0,
        f"unexpected_rec_metro_beats={len(rec_metro_beats)}",
    )

    nr_led = snap_nr_hold["leds"]["named"].get("NOTE_REPEAT", 0)
    pad1_led = snap_nr_hold["leds"]["named"].get("PAD_1", 0)
    _check(
        checks,
        "nr_solid_hold_led_and_pad1_bright",
        nr_led == 32 and pad1_led == 32,
        f"NOTE_REPEAT={nr_led} PAD_1={pad1_led}",
    )

    # Verify Loop 1 genuinely played (>= 2 notes) before muting, emitted 0 notes across a full > 1-bar
    # (2150 ms) muted window with quiet audio, and resumed (>= 2 notes) across a full bar after unmuting.
    pre_mute_notes = _note_on_events(
        res.midi, CH_LOOP_1, t0_ms=res.mark("rec_stopped"), t1_ms=res.mark("muted_window_start")
    )
    muted_loop_notes = _note_on_events(
        res.midi, CH_LOOP_1, t0_ms=res.mark("muted_window_start"), t1_ms=res.mark("muted_window_end")
    )
    unmuted_loop_notes = _note_on_events(
        res.midi, CH_LOOP_1, t0_ms=res.mark("unmuted_window_start"), t1_ms=res.mark("unmuted_window_end")
    )
    muted_audio = mpk_hil.window_stats(
        audio, sr, res.mark("muted_window_start") + 250.0, res.mark("muted_window_end"), audio_start_offset_ms=off
    )
    _check(
        checks,
        "short_tap_muted_loop",
        len(pre_mute_notes) >= 2 and len(muted_loop_notes) == 0 and len(unmuted_loop_notes) >= 2 and muted_audio["rms_db"] < -52.0,
        f"pre_mute={len(pre_mute_notes)} muted={len(muted_loop_notes)} unmuted={len(unmuted_loop_notes)} muted_rms={muted_audio['rms_db']} dBFS",
    )

    # Long press select-only + abort delete keeps Loop 1 alive (PAD_1 blinks 200ms/200ms while selected ->
    # 3 samples spaced ~130ms apart guarantee hitting the 200ms ON window); 4 s hold deletes it (PAD_1 == 0 across all 3).
    pad1_abort_vals = [s["leds"]["named"].get("PAD_1", 0) for s in abort_snaps]
    pad1_del_vals = [s["leds"]["named"].get("PAD_1", 0) for s in del_snaps]
    _check(
        checks,
        "delete_abort_preserved_and_4s_deleted",
        max(pad1_abort_vals) > 0 and max(pad1_del_vals) == 0,
        f"PAD_1 after_abort={pad1_abort_vals}, after_4s_delete={pad1_del_vals}",
    )

    # All 13 OLED walkthrough frames captured with valid 512 B OLED VRAM
    oled_snaps = [s for s in res.snapshots if "screen" in s]
    _check(
        checks,
        "all_13_oled_frames_captured",
        len(oled_snaps) == 13 and all(len(s.get("screen", {}).get("vram_hex", "")) == 1024 for s in oled_snaps),
        f"oled_snapshots={len(oled_snaps)} total_snapshots={len(res.snapshots)}",
    )

    return ScenarioResult(
        scenario_id="HIL-07",
        title="Looper & Count-In UX Walkthrough Trace",
        passed=all(c.passed for c in checks),
        checks=checks,
        metrics={
            "snapshot_count": len(res.snapshots),
            "audio_onset_count": len(onsets),
            "walkthrough_md": str(md_path),
        },
        artifacts=[str(res.json_path), str(res.wav_path), str(md_path)],
    )


SCENARIOS: dict[str, Callable[[ScenarioContext], ScenarioResult]] = {
    "HIL-01": run_hil_01,
    "HIL-02": run_hil_02,
    "HIL-03": run_hil_03,
    "HIL-04": run_hil_04,
    "HIL-05": run_hil_05,
    "HIL-06": run_hil_06,
    "HIL-07": run_hil_07,
}


def _print_result(res: ScenarioResult) -> None:
    tag = "PASS" if res.passed else "FAIL"
    print(f"\n[{tag}] {res.scenario_id}: {res.title}")
    if res.error:
        print(f"  ERROR: {res.error}")
    for c in res.checks:
        ctag = "OK  " if c.passed else "FAIL"
        print(f"  [{ctag}] {c.name}: {c.detail}")
    if res.artifacts:
        print(f"  Artifacts: {', '.join(res.artifacts)}")


def _parse_alsa_mixer_arg(spec: str | None) -> dict[str, Any] | None:
    if not spec:
        return None
    out: dict[str, Any] = {}
    for item in spec.split(","):
        item = item.strip()
        if not item:
            continue
        if "=" not in item:
            raise ValueError(f"Invalid --alsa-mixer item {item!r}; expected key=value (e.g. card=0,line_boost=1,capture=61)")
        k, v = item.split("=", 1)
        out[k.strip()] = int(v.strip())
    return out


def main(argv: list[str] | None = None) -> int:
    ap = argparse.ArgumentParser(description=__doc__)
    ap.add_argument("--only", nargs="+", choices=list(SCENARIOS.keys()), help="Run only selected HIL scenario(s)")
    ap.add_argument(
        "--audio-backend",
        default=hil_worker.DEFAULT_AUDIO_BACKEND,
        choices=hil_worker.SUPPORTED_AUDIO_BACKENDS,
        help="Audio capture backend ('auto' selects arecord on Linux, sounddevice/sox/ffmpeg on macOS)",
    )
    ap.add_argument(
        "--audio-dev",
        default=hil_worker.DEFAULT_AUDIO_DEV,
        help="Audio input device ('auto', 'default', device index/name, or ALSA hw:X,Y)",
    )
    ap.add_argument("--audio-channels", type=int, default=hil_worker.DEFAULT_CHANNELS, help="Audio input channels (1 or 2)")
    ap.add_argument("--midi-port", default=None, help="Optional MIDI input port override")
    ap.add_argument(
        "--alsa-mixer",
        default=None,
        help="Optional Linux ALSA mixer setup (e.g. 'card=0,line_boost=1,capture=61'); omitted by default",
    )
    ap.add_argument("--out-dir", type=Path, default=mpk_hil.DEFAULT_OUT_ROOT)
    ap.add_argument("--audio-settle-ms", type=float, default=1100.0)
    ap.add_argument("--volume", type=float, default=None, help="Optional master VOLUME override (0.0..1.0)")
    ap.add_argument("--probe", action="store_true", help="Run quick local device probe and exit")
    ap.add_argument("--list-audio", action="store_true", help="List available local audio input backends/devices and exit")
    args = ap.parse_args(argv)

    if args.list_audio:
        print(json.dumps(mpk_hil.list_audio_inputs(), indent=2))
        return 0

    if args.probe:
        rep = mpk_hil.probe_device()
        print(json.dumps(rep, indent=2))
        return 0 if rep.get("status") == "ok" else 1

    ctx = ScenarioContext(
        out_dir=args.out_dir,
        audio_backend=args.audio_backend,
        audio_dev=args.audio_dev,
        audio_channels=args.audio_channels,
        midi_port=args.midi_port,
        alsa_mixer=_parse_alsa_mixer_arg(args.alsa_mixer),
        audio_settle_ms=args.audio_settle_ms,
        volume_override=args.volume,
    )
    ctx.out_dir.mkdir(parents=True, exist_ok=True)

    selected = args.only if args.only else list(SCENARIOS.keys())
    results: list[ScenarioResult] = []
    for sid in selected:
        fn = SCENARIOS[sid]
        try:
            r = fn(ctx)
        except Exception as exc:
            r = ScenarioResult(
                scenario_id=sid,
                title=sid,
                passed=False,
                error=f"{type(exc).__name__}: {exc}",
            )
        _print_result(r)
        results.append(r)

    summary_path = ctx.out_dir / "suite_summary.json"
    summary_payload = {
        "timestamp_utc": datetime.now(timezone.utc).isoformat(),
        "passed": sum(1 for r in results if r.passed),
        "total": len(results),
        "results": [r.to_dict() for r in results],
    }
    summary_path.write_text(json.dumps(summary_payload, indent=2), encoding="utf-8")

    print(f"\n=== HIL v00.31 Summary: {summary_payload['passed']}/{summary_payload['total']} passed -> {summary_path} ===")
    return 0 if all(r.passed for r in results) else 1


if __name__ == "__main__":
    raise SystemExit(main())
