#!/usr/bin/env python3
"""Local HIL runner, pure-stdlib DSP/Sync analyzer, and CLI for Akai MPK mini Play mk3 (BW v00.31).

Executes synchronized timeline plans directly against a locally attached controller via
`tools/hil_worker.py`, stores `.json` + stereo `.wav` artifacts under `hil_runs/<run_name>/`,
and provides fast pure-Python stdlib DSP and MIDI/audio synchronization analysis routines.
"""

from __future__ import annotations

import argparse
import array
from dataclasses import dataclass
from itertools import accumulate
import json
import math
from pathlib import Path
import statistics
import sys
import wave
from typing import Any, Sequence

REPO_ROOT = Path(__file__).resolve().parent.parent
if str(REPO_ROOT) not in sys.path:
    sys.path.insert(0, str(REPO_ROOT))

from tools import hil_worker  # noqa: E402


DEFAULT_OUT_ROOT = REPO_ROOT / "hil_runs"

DB_FLOOR = -120.0
AMP_EPS = 1e-6

_FFT_TWIDDLE_CACHE: dict[int, tuple[list[int], list[list[tuple[float, float]]]]] = {}
_HANN_CACHE: dict[int, list[float]] = {}


# ---------------------------------------------------------------------------
# Local HIL Execution & Hardware Probe
# ---------------------------------------------------------------------------


def probe_device() -> dict[str, Any]:
    """Run local hardware probe (HID + MIDI + audio capture backend check)."""
    return hil_worker.run_probe()


def list_audio_inputs() -> dict[str, Any]:
    """List available local audio capture backends and input devices."""
    return hil_worker.list_audio_inputs()


@dataclass
class HilRunResult:
    run_name: str
    run_dir: Path
    json_path: Path
    wav_path: Path | None
    report: dict[str, Any]

    @property
    def audio_start_offset_ms(self) -> float:
        off = self.report.get("audio_start_offset_ms")
        return float(off) if off is not None else 0.0

    @property
    def midi(self) -> list[dict[str, Any]]:
        return self.report.get("midi", [])

    @property
    def snapshots(self) -> list[dict[str, Any]]:
        return self.report.get("snapshots", [])

    @property
    def marks(self) -> dict[str, float]:
        return self.report.get("marks", {})

    def mark(self, label: str) -> float:
        if label not in self.marks:
            raise KeyError(f"Mark {label!r} not found in run {self.run_name!r}; available: {sorted(self.marks)}")
        return float(self.marks[label])

    def snapshot(self, label: str) -> dict[str, Any]:
        for snap in self.snapshots:
            if snap.get("label") == label:
                return snap
        raise KeyError(f"Snapshot {label!r} not found in run {self.run_name!r}")

    def midi_in_window(
        self,
        t0_ms: float,
        t1_ms: float,
        *,
        channel: int | None = None,
        status_hi: int | None = None,
        note: int | Sequence[int] | None = None,
        min_vel: int | None = None,
    ) -> list[dict[str, Any]]:
        note_set = {int(n) for n in note} if isinstance(note, (list, tuple, set)) else ({int(note)} if note is not None else None)
        out: list[dict[str, Any]] = []
        for ev in self.midi:
            t = float(ev["t_ms"])
            if t < t0_ms or t > t1_ms:
                continue
            if channel is not None and ev.get("channel") != channel:
                continue
            if status_hi is not None and (int(ev["status"]) & 0xF0) != (status_hi & 0xF0):
                continue
            if note_set is not None and ev.get("data1") not in note_set:
                continue
            if min_vel is not None and (ev.get("data2") is None or int(ev["data2"]) < min_vel):
                continue
            out.append(ev)
        return out


def run_hil_plan(
    plan: dict[str, Any],
    run_name: str,
    *,
    out_root: str | Path = DEFAULT_OUT_ROOT,
) -> HilRunResult:
    """Execute a local HIL timeline plan and save report.json + optional audio.wav."""
    safe_name = "".join(c if c.isalnum() or c in "-_." else "_" for c in run_name)
    run_dir = Path(out_root) / safe_name
    run_dir.mkdir(parents=True, exist_ok=True)
    local_json = run_dir / "report.json"
    record_audio = bool(plan.get("record_audio", True))
    local_wav: Path | None = (run_dir / "audio.wav") if record_audio else None

    report = hil_worker.execute_timeline_plan(
        plan,
        out_wav_override=str(local_wav) if local_wav is not None else None,
    )
    local_json.write_text(json.dumps(report, indent=2), encoding="utf-8")
    if report.get("status") != "ok":
        raise RuntimeError(f"Local HIL plan {run_name!r} failed: {report.get('error')} (saved diagnostics in {run_dir})")
    return HilRunResult(
        run_name=run_name,
        run_dir=run_dir,
        json_path=local_json,
        wav_path=local_wav if (local_wav and local_wav.is_file()) else None,
        report=report,
    )


# ---------------------------------------------------------------------------
# OLED Helper
# ---------------------------------------------------------------------------


def render_oled_ascii(vram_hex: str | bytes) -> str:
    """Render 128x32 OLED VRAM (hex string or 512 raw bytes) as bordered ASCII half-blocks."""
    raw = bytes.fromhex(vram_hex) if isinstance(vram_hex, str) else bytes(vram_hex)
    return hil_worker.render_oled_ascii(raw)


# ---------------------------------------------------------------------------
# Pure-Stdlib DSP & Sync Analyzer
# ---------------------------------------------------------------------------


def _amp_to_db(val: float) -> float:
    if val <= AMP_EPS:
        return DB_FLOOR
    return max(DB_FLOOR, 20.0 * math.log10(val))


def load_wav_stereo(path: str | Path) -> tuple[int, list[float], list[float]]:
    """Load 16-bit PCM WAV file into `(sample_rate, left_floats, right_floats)` in `[-1.0, 1.0]`."""
    with wave.open(str(path), "rb") as wf:
        nch = wf.getnchannels()
        sw = wf.getsampwidth()
        sr = wf.getframerate()
        nframes = wf.getnframes()
        if sw != 2:
            raise ValueError(f"Expected 16-bit PCM WAV (sampwidth=2), got sampwidth={sw}")
        raw = wf.readframes(nframes)

    samples = array.array("h")
    samples.frombytes(raw)
    if sys.byteorder == "big":
        samples.byteswap()

    inv = 1.0 / 32768.0
    if nch == 1:
        mono = [s * inv for s in samples]
        return sr, mono, list(mono)
    if nch >= 2:
        left = [s * inv for s in samples[0::nch]]
        right = [s * inv for s in samples[1::nch]]
        return sr, left, right
    raise ValueError(f"Unsupported channel count: {nch}")


def _unpack_audio(audio: tuple[Sequence[float], Sequence[float]] | Sequence[float]) -> tuple[Sequence[float], Sequence[float], bool]:
    if isinstance(audio, tuple) and len(audio) == 2 and not isinstance(audio[0], (int, float)):
        return audio[0], audio[1], True
    return audio, audio, False  # type: ignore[return-value]


def audio_time_to_sample(t_ms: float, sr: int, audio_start_offset_ms: float = 0.0, n_samples: int | None = None) -> int:
    idx = int(round((t_ms - audio_start_offset_ms) * sr / 1000.0))
    if idx < 0:
        idx = 0
    if n_samples is not None and idx > n_samples:
        idx = n_samples
    return idx


def _slice_audio(
    audio: tuple[Sequence[float], Sequence[float]] | Sequence[float],
    sr: int,
    t0_ms: float,
    t1_ms: float,
    audio_start_offset_ms: float = 0.0,
) -> tuple[Sequence[float], Sequence[float], int, int]:
    left, right, is_stereo = _unpack_audio(audio)
    n = min(len(left), len(right))
    i0 = audio_time_to_sample(t0_ms, sr, audio_start_offset_ms, n)
    i1 = audio_time_to_sample(t1_ms, sr, audio_start_offset_ms, n)
    if i1 < i0:
        i1 = i0
    seg_l = left[i0:i1]
    seg_r = right[i0:i1] if (is_stereo and right is not left) else seg_l
    return seg_l, seg_r, i0, i1


def window_stats(
    audio: tuple[Sequence[float], Sequence[float]] | Sequence[float],
    sr: int,
    t0_ms: float,
    t1_ms: float,
    *,
    audio_start_offset_ms: float = 0.0,
) -> dict[str, Any]:
    """Compute stereo RMS, peak, clipping, L/R balance, and DC offset in `[t0_ms, t1_ms]`."""
    seg_l, seg_r, _, _ = _slice_audio(audio, sr, t0_ms, t1_ms, audio_start_offset_ms)
    n = len(seg_l)
    if n == 0:
        return {
            "n_samples": 0,
            "rms_l_db": DB_FLOOR,
            "rms_r_db": DB_FLOOR,
            "rms_db": DB_FLOOR,
            "peak_l_db": DB_FLOOR,
            "peak_r_db": DB_FLOOR,
            "peak_db": DB_FLOOR,
            "clipped": False,
            "clip_count": 0,
            "lr_diff_db": 0.0,
            "dc_l": 0.0,
            "dc_r": 0.0,
        }

    inv_n = 1.0 / n
    dc_l = math.fsum(seg_l) * inv_n
    dc_r = math.fsum(seg_r) * inv_n

    # AC RMS via sum(x^2)/n - mean^2 (exact & single-pass fast in C!)
    sq_l = math.fsum(x * x for x in seg_l) * inv_n - dc_l * dc_l
    sq_r = math.fsum(x * x for x in seg_r) * inv_n - dc_r * dc_r
    rms_l = math.sqrt(max(0.0, sq_l))
    rms_r = math.sqrt(max(0.0, sq_r))
    rms_stereo = math.sqrt(0.5 * (max(0.0, sq_l) + max(0.0, sq_r)))

    min_l, max_l = min(seg_l), max(seg_l)
    min_r, max_r = min(seg_r), max(seg_r)
    peak_l = max(abs(max_l - dc_l), abs(min_l - dc_l))
    peak_r = max(abs(max_r - dc_r), abs(min_r - dc_r))
    peak_both = max(peak_l, peak_r)

    clip_thresh = 32735.0 / 32768.0
    raw_peak_max = max(abs(max_l), abs(min_l), abs(max_r), abs(min_r))
    if raw_peak_max >= clip_thresh:
        if seg_l is seg_r:
            clip_count = sum(1 for x in seg_l if abs(x) >= clip_thresh)
        else:
            clip_count = sum(1 for x in seg_l if abs(x) >= clip_thresh) + sum(
                1 for x in seg_r if abs(x) >= clip_thresh
            )
    else:
        clip_count = 0

    rms_l_db = _amp_to_db(rms_l)
    rms_r_db = _amp_to_db(rms_r)
    return {
        "n_samples": n,
        "rms_l_db": round(rms_l_db, 3),
        "rms_r_db": round(rms_r_db, 3),
        "rms_db": round(_amp_to_db(rms_stereo), 3),
        "peak_l_db": round(_amp_to_db(peak_l), 3),
        "peak_r_db": round(_amp_to_db(peak_r), 3),
        "peak_db": round(_amp_to_db(peak_both), 3),
        "clipped": clip_count > 0,
        "clip_count": clip_count,
        "lr_diff_db": round(rms_l_db - rms_r_db, 3),
        "dc_l": round(dc_l, 6),
        "dc_r": round(dc_r, 6),
    }


def _stereo_rms_envelope(
    seg_l: Sequence[float],
    seg_r: Sequence[float],
    sr: int,
    hop_ms: float,
    win_ms: float,
) -> tuple[list[float], int, int]:
    """Fast prefix-sum stereo RMS linear amplitude envelope sampled at `hop_ms`."""
    n = len(seg_l)
    if n == 0:
        return [], 1, 1
    hop = max(1, int(round(sr * hop_ms / 1000.0)))
    win = max(1, int(round(sr * win_ms / 1000.0)))
    if win > n:
        win = n

    dc_l = math.fsum(seg_l) / n
    dc_r = math.fsum(seg_r) / n
    # Instantaneous stereo power p[i] = 0.5*((L-dc_l)^2 + (R-dc_r)^2)
    if seg_l is seg_r:
        pwr = [(x - dc_l) * (x - dc_l) for x in seg_l]
    else:
        pwr = [0.5 * ((xl - dc_l) * (xl - dc_l) + (xr - dc_r) * (xr - dc_r)) for xl, xr in zip(seg_l, seg_r)]

    csum = [0.0]
    csum.extend(accumulate(pwr))

    env: list[float] = []
    inv_w = 1.0 / win
    for start in range(0, n - win + 1, hop):
        mean_p = (csum[start + win] - csum[start]) * inv_w
        env.append(math.sqrt(mean_p) if mean_p > 0.0 else 0.0)
    return env, hop, win


def detect_onsets(
    audio: tuple[Sequence[float], Sequence[float]] | Sequence[float],
    sr: int,
    t0_ms: float,
    t1_ms: float,
    threshold_db: float = -38.0,
    min_gap_ms: float = 45.0,
    *,
    hop_ms: float = 2.0,
    win_ms: float = 5.0,
    rise_db: float = 6.0,
    adaptive_drop_db: float | None = None,
    audio_start_offset_ms: float = 0.0,
) -> list[dict[str, Any]]:
    """Detect acoustic hit/note onsets using a fast 2 ms hop / 5 ms RMS energy-rise detector."""
    seg_l, seg_r, i0, _ = _slice_audio(audio, sr, t0_ms, t1_ms, audio_start_offset_ms)
    n = len(seg_l)
    if n == 0:
        return []

    env, hop, _ = _stereo_rms_envelope(seg_l, seg_r, sr, hop_ms=hop_ms, win_ms=win_ms)
    if not env:
        return []

    env_db = [_amp_to_db(v) for v in env]
    if adaptive_drop_db is not None:
        win_peak_db = max(env_db)
        if win_peak_db > threshold_db:
            threshold_db = max(threshold_db, win_peak_db - float(adaptive_drop_db))
    base_t_ms = audio_start_offset_ms + (1000.0 * i0 / float(sr))
    actual_hop_ms = 1000.0 * hop / float(sr)
    min_gap_hops = max(1, int(round(min_gap_ms / actual_hop_ms)))
    lookback_hops = max(2, int(round(8.0 / actual_hop_ms)))
    meas_hops = max(1, int(round(min(30.0, min_gap_ms * 0.8) / actual_hop_ms)))

    onsets: list[dict[str, Any]] = []
    last_onset_j = -min_gap_hops - 10
    rearm_db = threshold_db - 4.0

    for j in range(1, len(env_db)):
        cur_db = env_db[j]
        if cur_db < threshold_db:
            continue
        if (j - last_onset_j) < min_gap_hops:
            continue

        prev_slice = env_db[max(0, j - lookback_hops) : j]
        prev_min = min(prev_slice)
        prev_db = env_db[j - 1]

        crossed_from_quiet = prev_db < threshold_db and prev_min < rearm_db
        sharp_rise = (cur_db - prev_min) >= rise_db and (cur_db - prev_db) >= 1.5
        if not (crossed_from_quiet or sharp_rise):
            continue

        # Refine onset edge slightly backward within the immediate attack ramp
        edge_j = j
        local_end = min(len(env_db), j + max(2, int(round(12.0 / actual_hop_ms))))
        local_peak_db = max(env_db[j:local_end])
        edge_floor = max(threshold_db - 6.0, local_peak_db - 18.0)
        while edge_j > max(0, last_onset_j + min_gap_hops, j - 3):
            if env_db[edge_j - 1] >= edge_floor and (env_db[edge_j] - env_db[edge_j - 1]) >= 2.0:
                edge_j -= 1
            else:
                break

        # Measure hit RMS and true sample peak over the immediate post-onset window,
        # and refine onset edge to sub-ms sample accuracy (eliminates 5 ms window-width bias)
        win_samps = max(1, int(round(sr * win_ms / 1000.0)))
        s_scan0 = max(0, edge_j * hop - hop)
        s_scan1 = min(n, edge_j * hop + win_samps + hop)
        s_meas_end = min(n, edge_j * hop + win_samps + max(hop, int(round(min(35.0, min_gap_ms * 0.85) * sr / 1000.0))))

        meas_l = seg_l[s_scan0:s_meas_end]
        meas_r = seg_r[s_scan0:s_meas_end]
        if meas_l:
            ml_dc = math.fsum(meas_l) / len(meas_l)
            mr_dc = math.fsum(meas_r) / len(meas_r)
            p_l = max(abs(max(meas_l) - ml_dc), abs(min(meas_l) - ml_dc))
            p_r = max(abs(max(meas_r) - mr_dc), abs(min(meas_r) - mr_dc))
            hit_peak_amp = max(p_l, p_r)
            thresh_amp = 10.0 ** (threshold_db / 20.0)
            edge_amp = max(hit_peak_amp * 0.12, thresh_amp * 0.5)
            exact_samp = edge_j * hop
            for idx_s in range(s_scan0, s_scan1):
                if max(abs(seg_l[idx_s] - ml_dc), abs(seg_r[idx_s] - mr_dc)) >= edge_amp:
                    exact_samp = idx_s
                    break

            s0 = exact_samp
            s1 = min(n, s0 + max(hop, int(round(min(35.0, min_gap_ms * 0.85) * sr / 1000.0))))
            hit_l = seg_l[s0:s1]
            hit_r = seg_r[s0:s1]
            hl_dc = math.fsum(hit_l) / len(hit_l)
            hr_dc = math.fsum(hit_r) / len(hit_r)
            p_l2 = max(abs(max(hit_l) - hl_dc), abs(min(hit_l) - hl_dc))
            p_r2 = max(abs(max(hit_r) - hr_dc), abs(min(hit_r) - hr_dc))
            hit_peak_db = _amp_to_db(max(p_l2, p_r2))
            hit_rms_amp = math.sqrt(
                0.5
                * (
                    max(0.0, math.fsum(x * x for x in hit_l) / len(hit_l) - hl_dc * hl_dc)
                    + max(0.0, math.fsum(x * x for x in hit_r) / len(hit_r) - hr_dc * hr_dc)
                )
            )
            hit_rms_db = _amp_to_db(hit_rms_amp)
            t_onset_ms = base_t_ms + (1000.0 * exact_samp / float(sr))
        else:
            hit_peak_db = local_peak_db
            hit_rms_db = max(env_db[edge_j : min(len(env_db), edge_j + meas_hops)])
            t_onset_ms = base_t_ms + edge_j * actual_hop_ms

        onsets.append(
            {
                "t_ms": round(t_onset_ms, 3),
                "peak_db": round(hit_peak_db, 3),
                "rms_db": round(hit_rms_db, 3),
                "attack_db": round(local_peak_db, 3),
            }
        )
        last_onset_j = edge_j

    return onsets


# ---- Radix-2 Cooley-Tukey FFT (Pure Python, Cached Twiddles) ----


def _get_fft_plan(n: int) -> tuple[list[int], list[list[tuple[float, float]]]]:
    plan = _FFT_TWIDDLE_CACHE.get(n)
    if plan is not None:
        return plan
    if n <= 0 or (n & (n - 1)) != 0:
        raise ValueError(f"FFT size must be a power of 2, got {n}")
    bits = n.bit_length() - 1
    bitrev = [0] * n
    for i in range(n):
        r = 0
        x = i
        for _ in range(bits):
            r = (r << 1) | (x & 1)
            x >>= 1
        bitrev[i] = r

    stages: list[list[tuple[float, float]]] = []
    half = 1
    while half < n:
        step = half << 1
        ang = -2.0 * math.pi / step
        tw = [(math.cos(ang * k), math.sin(ang * k)) for k in range(half)]
        stages.append(tw)
        half = step

    plan = (bitrev, stages)
    _FFT_TWIDDLE_CACHE[n] = plan
    return plan


def _get_hann(n: int) -> list[float]:
    w = _HANN_CACHE.get(n)
    if w is not None:
        return w
    if n <= 1:
        w = [1.0] * max(1, n)
    else:
        scale = 2.0 * math.pi / (n - 1)
        w = [0.5 * (1.0 - math.cos(scale * i)) for i in range(n)]
    _HANN_CACHE[n] = w
    return w


def fft_real_mag(samples: Sequence[float], fft_size: int) -> list[float]:
    """Compute one-sided magnitude spectrum `[0 .. fft_size//2]` of real input via radix-2 FFT."""
    bitrev, stages = _get_fft_plan(fft_size)
    n_in = min(len(samples), fft_size)
    re = [0.0] * fft_size
    im = [0.0] * fft_size
    if n_in > 0:
        mean = math.fsum(samples[:n_in]) / n_in
        win = _get_hann(n_in)
        for i in range(n_in):
            re[bitrev[i]] = (samples[i] - mean) * win[i]

    half = 1
    for tw in stages:
        step = half << 1
        for start in range(0, fft_size, step):
            for k in range(half):
                wr, wi = tw[k]
                i1 = start + k
                i2 = i1 + half
                tr = wr * re[i2] - wi * im[i2]
                ti = wr * im[i2] + wi * re[i2]
                ur = re[i1]
                ui = im[i1]
                re[i1] = ur + tr
                im[i1] = ui + ti
                re[i2] = ur - tr
                im[i2] = ui - ti
        half = step

    n_bins = (fft_size // 2) + 1
    return [math.hypot(re[k], im[k]) for k in range(n_bins)]


def spectral_centroid_hz(
    buf: tuple[Sequence[float], Sequence[float]] | Sequence[float],
    sr: int,
    *,
    fft_size: int = 2048,
    f_min_hz: float = 60.0,
    f_max_hz: float = 12000.0,
) -> float:
    """Compute spectral centroid (Hz) over `[f_min_hz, f_max_hz]` using 2048-pt Hann FFT."""
    left, right, is_stereo = _unpack_audio(buf)
    n = min(len(left), len(right))
    if n == 0:
        return 0.0

    # Average up to 4 frames spread across `buf` for stable timbre measurement on longer notes
    if n <= fft_size:
        starts = [0]
    else:
        n_frames = min(4, max(1, n // (fft_size // 2)))
        if n_frames == 1:
            starts = [(n - fft_size) // 2]
        else:
            span = n - fft_size
            starts = [int(round(i * span / (n_frames - 1))) for i in range(n_frames)]

    n_bins = (fft_size // 2) + 1
    mag_acc = [0.0] * n_bins
    for st in starts:
        end = min(n, st + fft_size)
        ml = fft_real_mag(left[st:end], fft_size)
        if is_stereo and right is not left:
            mr = fft_real_mag(right[st:end], fft_size)
            for k in range(n_bins):
                mag_acc[k] += math.hypot(ml[k], mr[k]) * 0.7071067811865476
        else:
            for k in range(n_bins):
                mag_acc[k] += ml[k]

    df = sr / float(fft_size)
    k_lo = max(1, int(math.ceil(f_min_hz / df)))
    k_hi = min(n_bins - 1, int(math.floor(f_max_hz / df)))
    if k_hi < k_lo:
        return 0.0

    num = 0.0
    den = 0.0
    for k in range(k_lo, k_hi + 1):
        m = mag_acc[k]
        num += (k * df) * m
        den += m
    if den <= 1e-9:
        return 0.0
    return round(num / den, 2)


def _pearson_corr(a: Sequence[float], b: Sequence[float]) -> float:
    n = min(len(a), len(b))
    if n < 2:
        return 1.0 if n == 1 else 0.0
    ma = math.fsum(a[:n]) / n
    mb = math.fsum(b[:n]) / n
    num = 0.0
    da = 0.0
    db = 0.0
    for i in range(n):
        xa = a[i] - ma
        xb = b[i] - mb
        num += xa * xb
        da += xa * xa
        db += xb * xb
    den = math.sqrt(da * db)
    if den <= 1e-12:
        return 0.0
    return max(-1.0, min(1.0, num / den))


def _best_lag_corr(env_a: Sequence[float], env_b: Sequence[float], max_lag: int) -> tuple[float, int]:
    """Find best Pearson correlation and lag (b relative to a) within `[-max_lag, +max_lag]`."""
    n = min(len(env_a), len(env_b))
    if n < 3:
        return _pearson_corr(env_a, env_b), 0
    best_r = -2.0
    best_lag = 0
    lim = min(max_lag, n - 3)
    for lag in range(-lim, lim + 1):
        if lag >= 0:
            r = _pearson_corr(env_a[: n - lag], env_b[lag:n])
        else:
            al = -lag
            r = _pearson_corr(env_a[al:n], env_b[: n - al])
        if r > best_r:
            best_r = r
            best_lag = lag
    return best_r, best_lag


def compare_record_vs_playback(
    audio: tuple[Sequence[float], Sequence[float]] | Sequence[float],
    sr: int,
    rec_windows: Sequence[tuple[float, float]],
    play_windows: Sequence[tuple[float, float]],
    *,
    audio_start_offset_ms: float = 0.0,
    env_hop_ms: float = 5.0,
) -> dict[str, Any]:
    """Compare live recording audio windows vs corresponding playback loop audio windows."""
    if len(rec_windows) != len(play_windows):
        raise ValueError(
            f"rec_windows ({len(rec_windows)}) and play_windows ({len(play_windows)}) must have equal length"
        )
    if not rec_windows:
        raise ValueError("rec_windows must not be empty")

    per_hit: list[dict[str, Any]] = []
    for idx, ((r0, r1), (p0, p1)) in enumerate(zip(rec_windows, play_windows)):
        st_rec = window_stats(audio, sr, r0, r1, audio_start_offset_ms=audio_start_offset_ms)
        st_play = window_stats(audio, sr, p0, p1, audio_start_offset_ms=audio_start_offset_ms)

        rl, rr, _, _ = _slice_audio(audio, sr, r0, r1, audio_start_offset_ms)
        pl, pr, _, _ = _slice_audio(audio, sr, p0, p1, audio_start_offset_ms)

        c_rec = spectral_centroid_hz((rl, rr), sr)
        c_play = spectral_centroid_hz((pl, pr), sr)
        c_ratio = (c_play / c_rec) if (c_rec > 1.0 and c_play > 1.0) else 0.0

        # 5 ms RMS envelopes for Pearson correlation + sub-window lag alignment
        env_rec, _, _ = _stereo_rms_envelope(rl, rr, sr, hop_ms=env_hop_ms, win_ms=env_hop_ms)
        env_play, _, _ = _stereo_rms_envelope(pl, pr, sr, hop_ms=env_hop_ms, win_ms=env_hop_ms)
        zero_lag_corr = _pearson_corr(env_rec, env_play)
        max_lag_hops = max(1, int(round(20.0 / env_hop_ms)))
        aligned_corr, best_lag_hops = _best_lag_corr(env_rec, env_play, max_lag=max_lag_hops)

        # Prefer high-resolution 1 ms onset detection inside each hit window for timing offset
        rec_on = detect_onsets(
            audio, sr, r0, r1, threshold_db=max(-48.0, st_rec["peak_db"] - 24.0),
            min_gap_ms=40.0, hop_ms=1.0, win_ms=4.0, audio_start_offset_ms=audio_start_offset_ms,
        )
        play_on = detect_onsets(
            audio, sr, p0, p1, threshold_db=max(-48.0, st_play["peak_db"] - 24.0),
            min_gap_ms=40.0, hop_ms=1.0, win_ms=4.0, audio_start_offset_ms=audio_start_offset_ms,
        )
        if rec_on and play_on:
            timing_offset_ms = (play_on[0]["t_ms"] - p0) - (rec_on[0]["t_ms"] - r0)
        else:
            timing_offset_ms = best_lag_hops * env_hop_ms

        per_hit.append(
            {
                "idx": idx,
                "rec_window_ms": [round(r0, 3), round(r1, 3)],
                "play_window_ms": [round(p0, 3), round(p1, 3)],
                "rec_rms_db": st_rec["rms_db"],
                "play_rms_db": st_play["rms_db"],
                "delta_rms_db": round(st_play["rms_db"] - st_rec["rms_db"], 3),
                "rec_peak_db": st_rec["peak_db"],
                "play_peak_db": st_play["peak_db"],
                "delta_peak_db": round(st_play["peak_db"] - st_rec["peak_db"], 3),
                "rec_centroid_hz": c_rec,
                "play_centroid_hz": c_play,
                "delta_centroid_hz": round(c_play - c_rec, 2),
                "centroid_ratio": round(c_ratio, 4),
                "env_corr": round(aligned_corr, 4),
                "env_corr_zero_lag": round(zero_lag_corr, 4),
                "timing_offset_ms": round(timing_offset_ms, 3),
            }
        )

    d_rms = [h["delta_rms_db"] for h in per_hit]
    d_peak = [h["delta_peak_db"] for h in per_hit]
    d_cent = [h["delta_centroid_hz"] for h in per_hit]
    c_rat = [h["centroid_ratio"] for h in per_hit]
    corrs = [h["env_corr"] for h in per_hit]
    toffs = [h["timing_offset_ms"] for h in per_hit]

    return {
        "per_hit": per_hit,
        "aggregate": {
            "count": len(per_hit),
            "mean_delta_rms_db": round(statistics.fmean(d_rms), 3),
            "max_abs_delta_rms_db": round(max(abs(x) for x in d_rms), 3),
            "mean_delta_peak_db": round(statistics.fmean(d_peak), 3),
            "max_abs_delta_peak_db": round(max(abs(x) for x in d_peak), 3),
            "mean_delta_centroid_hz": round(statistics.fmean(d_cent), 2),
            "mean_centroid_ratio": round(statistics.fmean(c_rat), 4),
            "mean_env_corr": round(statistics.fmean(corrs), 4),
            "min_env_corr": round(min(corrs), 4),
            "mean_timing_offset_ms": round(statistics.fmean(toffs), 3),
            "max_abs_timing_offset_ms": round(max(abs(x) for x in toffs), 3),
        },
    }


def measure_action_to_audio_latency(
    midi_events: Sequence[dict[str, Any]],
    audio_onsets: Sequence[dict[str, Any]],
    channel: int,
    note: int | Sequence[int] | None = None,
    *,
    max_latency_ms: float = 150.0,
    min_latency_ms: float = -5.0,
) -> dict[str, Any]:
    """Pair MIDI Note Ons on `channel` (0..15) to nearest subsequent audio onset in `[min, max]` ms."""
    note_set = (
        {int(n) for n in note}
        if isinstance(note, (list, tuple, set))
        else ({int(note)} if note is not None else None)
    )
    filtered = [
        ev
        for ev in midi_events
        if (int(ev["status"]) & 0xF0) == 0x90
        and ev.get("channel") == int(channel)
        and (ev.get("data2") or 0) > 0
        and (note_set is None or ev.get("data1") in note_set)
    ]

    used_onsets: set[int] = set()
    pairs: list[dict[str, Any]] = []
    latencies: list[float] = []

    for ev in filtered:
        t_m = float(ev["t_ms"])
        best_idx = -1
        best_abs = float("inf")
        best_dt = 0.0
        for oi, on in enumerate(audio_onsets):
            if oi in used_onsets:
                continue
            dt = float(on["t_ms"]) - t_m
            if min_latency_ms <= dt <= max_latency_ms:
                # Prefer earliest positive match closest to MIDI timestamp
                score = abs(dt) if dt >= 0.0 else (abs(dt) + 2.0)
                if score < best_abs:
                    best_abs = score
                    best_idx = oi
                    best_dt = dt
        if best_idx >= 0:
            used_onsets.add(best_idx)
            latencies.append(best_dt)
            pairs.append(
                {
                    "t_midi_ms": round(t_m, 3),
                    "t_audio_ms": round(float(audio_onsets[best_idx]["t_ms"]), 3),
                    "latency_ms": round(best_dt, 3),
                    "note": ev.get("data1"),
                    "vel": ev.get("data2"),
                }
            )

    if latencies:
        std_ms = statistics.stdev(latencies) if len(latencies) >= 2 else 0.0
        summary = {
            "min_ms": round(min(latencies), 3),
            "median_ms": round(statistics.median(latencies), 3),
            "mean_ms": round(statistics.fmean(latencies), 3),
            "max_ms": round(max(latencies), 3),
            "std_ms": round(std_ms, 3),
        }
    else:
        summary = {"min_ms": None, "median_ms": None, "mean_ms": None, "max_ms": None, "std_ms": None}

    return {
        "channel": int(channel),
        "midi_note_on_count": len(filtered),
        "matched_count": len(pairs),
        "unmatched_midi_count": len(filtered) - len(pairs),
        **summary,
        "pairs": pairs,
    }


def estimate_audio_offset_ms(
    midi_events: Sequence[dict[str, Any]],
    audio_onsets: Sequence[dict[str, Any]],
    channel: int | None = None,
    *,
    min_latency_ms: float = -15.0,
    max_latency_ms: float = 180.0,
) -> float:
    """Estimate median `(audio_onset_ms - midi_note_on_ms)` pipeline latency offset in ms.

    Returns `0.0` if no MIDI Note On / audio onset pairs match within `[min_latency_ms, max_latency_ms]`.
    When slicing audio aligned to MIDI event timestamps, add this offset to `[t_midi0, t_midi1]`
    (equivalently, pass `audio_start_offset_ms = raw_audio_start_offset_ms - pipeline_lat_ms`).
    """
    filtered = sorted(
        (
            ev
            for ev in midi_events
            if (int(ev["status"]) & 0xF0) == 0x90
            and (ev.get("data2") or 0) > 0
            and (channel is None or ev.get("channel") == int(channel))
        ),
        key=lambda e: float(e["t_ms"]),
    )
    used_onsets: set[int] = set()
    latencies: list[float] = []
    for ev in filtered:
        t_m = float(ev["t_ms"])
        best_idx = -1
        best_abs = float("inf")
        best_dt = 0.0
        for oi, on in enumerate(audio_onsets):
            if oi in used_onsets:
                continue
            dt = float(on["t_ms"]) - t_m
            if min_latency_ms <= dt <= max_latency_ms:
                score = abs(dt) if dt >= 0.0 else (abs(dt) + 2.0)
                if score < best_abs:
                    best_abs = score
                    best_idx = oi
                    best_dt = dt
        if best_idx >= 0:
            used_onsets.add(best_idx)
            latencies.append(best_dt)
    if not latencies:
        return 0.0
    return round(statistics.median(latencies), 3)


def _detrend_linear(xs: Sequence[float]) -> list[float]:
    n = len(xs)
    if n < 2:
        return [0.0] * n
    mean_x = 0.5 * (n - 1)
    mean_y = math.fsum(xs) / n
    num = 0.0
    den = 0.0
    for i, y in enumerate(xs):
        dx = i - mean_x
        num += dx * (y - mean_y)
        den += dx * dx
    slope = num / den if den > 1e-12 else 0.0
    intercept = mean_y - slope * mean_x
    return [y - (intercept + slope * i) for i, y in enumerate(xs)]


def _lfo_spectrum_peak(
    track: Sequence[float],
    fs_hz: float,
    lfo_min_hz: float,
    lfo_max_hz: float,
    expected_hz: float | None = None,
) -> dict[str, Any]:
    """Compute Hann-windowed single-sided DFT modulation peak & SNR in `[lfo_min_hz, lfo_max_hz]`."""
    n = len(track)
    if n < 8:
        return {
            "peak_hz": 0.0,
            "peak_amp": 0.0,
            "snr_db": 0.0,
            "expected_amp": 0.0 if expected_hz is not None else None,
        }

    dt = _detrend_linear(track)
    win = _get_hann(n)
    w_sum = math.fsum(win)
    scale = 2.0 / w_sum if w_sum > 1e-12 else 0.0
    xw = [v * w for v, w in zip(dt, win)]

    def eval_amp(freq_hz: float) -> float:
        ang = -2.0 * math.pi * freq_hz / fs_hz
        c_acc = 0.0
        s_acc = 0.0
        for i, val in enumerate(xw):
            th = ang * i
            c_acc += val * math.cos(th)
            s_acc += val * math.sin(th)
        return math.hypot(c_acc, s_acc) * scale

    max_scan = min(fs_hz * 0.45, 20.0)
    freqs = [1.0 + 0.25 * i for i in range(int((max_scan - 1.0) / 0.25) + 1)]
    amps = [eval_amp(f) for f in freqs]

    peak_hz = 0.0
    peak_amp = -1.0
    for f, a in zip(freqs, amps):
        if lfo_min_hz <= f <= lfo_max_hz and a > peak_amp:
            peak_amp = a
            peak_hz = f
    if peak_amp < 0.0:
        peak_amp = 0.0

    bg = [a for f, a in zip(freqs, amps) if abs(f - peak_hz) > 1.25]
    floor = statistics.median(bg) if bg else 1e-9
    snr_db = 20.0 * math.log10(max(peak_amp, 1e-9) / max(floor, 1e-9))

    exp_amp: float | None = None
    if expected_hz is not None:
        exp_amp = round(eval_amp(expected_hz), 4)

    return {
        "peak_hz": round(peak_hz, 2),
        "peak_amp": round(peak_amp, 4),
        "snr_db": round(snr_db, 2),
        "expected_amp": exp_amp,
    }


def measure_vibrato_modulation(
    buf: tuple[Sequence[float], Sequence[float]] | Sequence[float],
    sr: int,
    expected_hz: float | None = None,
    *,
    hop_ms: float = 15.0,
    win_ms: float = 50.0,
    lfo_min_hz: float = 3.5,
    lfo_max_hz: float = 9.0,
) -> dict[str, Any]:
    """Detect periodic FM/AM/timbre LFO modulation (3.5..9 Hz) in a sustained note or chord window."""
    left, right, is_stereo = _unpack_audio(buf)
    n = min(len(left), len(right))
    if n == 0:
        out_empty: dict[str, Any] = {
            "frames": 0,
            "fs_env_hz": 0.0,
            "modulation_detected": False,
            "fm_lfo_hz": 0.0,
            "fm_depth_cents": 0.0,
            "fm_snr_db": 0.0,
            "am_lfo_hz": 0.0,
            "am_depth_db": 0.0,
            "am_snr_db": 0.0,
            "centroid_lfo_hz": 0.0,
            "centroid_mod_pct": 0.0,
            "centroid_snr_db": 0.0,
            "anchor_hz": 0.0,
        }
        if expected_hz is not None:
            out_empty["fm_at_expected_cents"] = 0.0
            out_empty["am_at_expected_db"] = 0.0
        return out_empty

    # Mix to mono for coherent harmonic peak tracking
    if is_stereo and right is not left:
        mono = [0.5 * (xl + xr) for xl, xr in zip(left[:n], right[:n])]
    else:
        mono = list(left[:n])

    hop = max(1, int(round(sr * hop_ms / 1000.0)))
    win = max(64, int(round(sr * win_ms / 1000.0)))
    if win > n // 2:
        win = max(64, n // 2)
    fft_size = 1
    while fft_size < max(8192, win):
        fft_size <<= 1
    df = sr / float(fft_size)
    n_bins = (fft_size // 2) + 1

    starts = list(range(0, max(1, n - win + 1), hop))
    if len(starts) < 8:
        out_short: dict[str, Any] = {
            "frames": len(starts),
            "fs_env_hz": round(sr / float(hop), 3),
            "modulation_detected": False,
            "fm_lfo_hz": 0.0,
            "fm_depth_cents": 0.0,
            "fm_snr_db": 0.0,
            "am_lfo_hz": 0.0,
            "am_depth_db": 0.0,
            "am_snr_db": 0.0,
            "centroid_lfo_hz": 0.0,
            "centroid_mod_pct": 0.0,
            "centroid_snr_db": 0.0,
            "anchor_hz": 0.0,
        }
        if expected_hz is not None:
            out_short["fm_at_expected_cents"] = 0.0
            out_short["am_at_expected_db"] = 0.0
        return out_short

    frame_mags: list[list[float]] = []
    am_db_track: list[float] = []
    centroid_track: list[float] = []
    avg_mag = [0.0] * n_bins

    k_c_lo = max(1, int(math.ceil(80.0 / df)))
    k_c_hi = min(n_bins - 1, int(math.floor(10000.0 / df)))

    for st in starts:
        seg = mono[st : min(n, st + win)]
        m_seg = math.fsum(seg) / len(seg)
        rms = math.sqrt(max(0.0, math.fsum((x - m_seg) ** 2 for x in seg) / len(seg)))
        am_db_track.append(_amp_to_db(rms))

        mags = fft_real_mag(seg, fft_size)
        frame_mags.append(mags)
        for k in range(n_bins):
            avg_mag[k] += mags[k]

        c_num = 0.0
        c_den = 0.0
        for k in range(k_c_lo, k_c_hi + 1):
            mk = mags[k]
            c_num += (k * df) * mk
            c_den += mk
        centroid_track.append(c_num / c_den if c_den > 1e-9 else 0.0)

    # Select up to 5 strongest local spectral peaks in [240 Hz, 2400 Hz] separated by >= 35 Hz
    # (falling back to [100 Hz, 3200 Hz] for low single-tone signals). Tracking the frame-by-frame
    # median cents deviation across multiple chord harmonics cancels polyphonic inter-note beating
    # while preserving common-mode LFO vibrato cleanly even on rich detuned sawtooth triads.
    iso_gap = max(2, int(round(35.0 / df)))
    anchors: list[int] = []
    for f_lo, f_hi in ((240.0, 2400.0), (100.0, 3200.0)):
        k_a_lo = max(3, int(math.ceil(f_lo / df)))
        k_a_hi = min(n_bins - 4, int(math.floor(f_hi / df)))
        if k_a_hi < k_a_lo:
            continue
        max_avg = max(avg_mag[k_a_lo : k_a_hi + 1])
        if max_avg <= 1e-12:
            continue
        peaks: list[tuple[float, int]] = []
        for k in range(k_a_lo, k_a_hi + 1):
            v = avg_mag[k]
            if v >= max_avg * 0.12 and v >= avg_mag[k - 1] and v >= avg_mag[k + 1]:
                peaks.append((v, k))
        peaks.sort(reverse=True)
        for _, k in peaks:
            if all(abs(k - prev) >= iso_gap for prev in anchors):
                anchors.append(k)
                if len(anchors) >= 5:
                    break
        if anchors:
            break
    if not anchors:
        k_fb_lo = max(3, int(math.ceil(100.0 / df)))
        k_fb_hi = min(n_bins - 4, int(math.floor(3200.0 / df)))
        anchors = [max(range(k_fb_lo, k_fb_hi + 1), key=lambda k: avg_mag[k])]
    anchor_hz = anchors[0] * df

    per_anchor_cents: list[list[float]] = []
    for k_anc in anchors:
        search_half = max(2, int(round(k_anc * 0.045)))
        k_lo = max(1, k_anc - search_half)
        k_hi = min(n_bins - 2, k_anc + search_half)
        f_track: list[float] = []
        for mags in frame_mags:
            kp = max(range(k_lo, k_hi + 1), key=lambda k: mags[k])
            ym = math.log(max(mags[kp - 1], 1e-12))
            y0 = math.log(max(mags[kp], 1e-12))
            yp = math.log(max(mags[kp + 1], 1e-12))
            denom = ym - 2.0 * y0 + yp
            delta = 0.5 * (ym - yp) / denom if abs(denom) > 1e-12 else 0.0
            delta = max(-0.5, min(0.5, delta))
            f_track.append((kp + delta) * df)
        med_f = statistics.median(f_track)
        per_anchor_cents.append([1200.0 * math.log2(max(f, 1.0) / max(med_f, 1.0)) for f in f_track])

    fm_cents_track = [
        statistics.median(track[i] for track in per_anchor_cents) for i in range(len(starts))
    ]

    mean_c = statistics.fmean(centroid_track)
    centroid_pct_track = [
        (100.0 * (c - mean_c) / mean_c) if mean_c > 1.0 else 0.0 for c in centroid_track
    ]

    fs_env = sr / float(hop)
    fm_res = _lfo_spectrum_peak(fm_cents_track, fs_env, lfo_min_hz, lfo_max_hz, expected_hz)
    am_res = _lfo_spectrum_peak(am_db_track, fs_env, lfo_min_hz, lfo_max_hz, expected_hz)
    ce_res = _lfo_spectrum_peak(centroid_pct_track, fs_env, lfo_min_hz, lfo_max_hz, expected_hz)

    detected = (
        (fm_res["peak_amp"] >= 6.0 and fm_res["snr_db"] >= 7.0)
        or (am_res["peak_amp"] >= 0.45 and am_res["snr_db"] >= 7.0)
        or (ce_res["peak_amp"] >= 2.5 and ce_res["snr_db"] >= 7.0)
    )

    out: dict[str, Any] = {
        "frames": len(starts),
        "fs_env_hz": round(fs_env, 2),
        "anchor_hz": round(anchor_hz, 2),
        "modulation_detected": bool(detected),
        "fm_lfo_hz": fm_res["peak_hz"],
        "fm_depth_cents": round(fm_res["peak_amp"], 2),
        "fm_snr_db": fm_res["snr_db"],
        "am_lfo_hz": am_res["peak_hz"],
        "am_depth_db": round(am_res["peak_amp"], 3),
        "am_snr_db": am_res["snr_db"],
        "centroid_lfo_hz": ce_res["peak_hz"],
        "centroid_mod_pct": round(ce_res["peak_amp"], 2),
        "centroid_snr_db": ce_res["snr_db"],
    }
    if expected_hz is not None:
        out["fm_at_expected_cents"] = fm_res["expected_amp"]
        out["am_at_expected_db"] = am_res["expected_amp"]
    return out


# ---------------------------------------------------------------------------
# CLI Entrypoint
# ---------------------------------------------------------------------------


def main(argv: list[str] | None = None) -> int:
    ap = argparse.ArgumentParser(description=__doc__)
    ap.add_argument("--out-dir", type=Path, default=DEFAULT_OUT_ROOT)
    ap.add_argument("--audio-backend", default=hil_worker.DEFAULT_AUDIO_BACKEND, choices=hil_worker.SUPPORTED_AUDIO_BACKENDS)
    ap.add_argument("--audio-dev", default=hil_worker.DEFAULT_AUDIO_DEV, help="Audio input device ('auto', 'default', index, name, or ALSA dev)")
    ap.add_argument("--midi-port", default=None, help="Optional MIDI input port override")
    ap.add_argument("--probe", action="store_true", help="Probe local Akai HID/MIDI/audio health")
    ap.add_argument("--list-audio", action="store_true", help="List available local audio input backends and devices")
    ap.add_argument("--plan", type=Path, help="Execute a JSON timeline plan file")
    ap.add_argument("--run-name", default="adhoc", help="Run folder name under --out-dir")
    ap.add_argument("--analyze-wav", type=Path, help="Run quick stats + onset + centroid summary on a WAV file")
    args = ap.parse_args(argv)

    if args.list_audio:
        print(json.dumps(list_audio_inputs(), indent=2))
        return 0

    if args.analyze_wav is not None:
        sr, left, right = load_wav_stereo(args.analyze_wav)
        dur_ms = 1000.0 * len(left) / float(sr)
        stats = window_stats((left, right), sr, 0.0, dur_ms)
        onsets = detect_onsets((left, right), sr, 0.0, dur_ms)
        cent = spectral_centroid_hz((left, right), sr)
        print(
            json.dumps(
                {
                    "wav": str(args.analyze_wav),
                    "sample_rate": sr,
                    "duration_ms": round(dur_ms, 2),
                    "stats": stats,
                    "spectral_centroid_hz": cent,
                    "onset_count": len(onsets),
                    "onsets": onsets[:32],
                },
                indent=2,
            )
        )
        return 0

    if args.probe:
        rep = probe_device()
        print(json.dumps(rep, indent=2))
        return 0 if rep.get("status") == "ok" else 1

    if args.plan is not None:
        plan = json.loads(args.plan.read_text(encoding="utf-8"))
        plan.setdefault("audio_backend", args.audio_backend)
        plan.setdefault("audio_dev", args.audio_dev)
        if args.midi_port is not None:
            plan["midi_port"] = args.midi_port
        res = run_hil_plan(
            plan,
            args.run_name,
            out_root=args.out_dir,
        )
        print(
            json.dumps(
                {
                    "status": res.report.get("status"),
                    "run_dir": str(res.run_dir),
                    "json_path": str(res.json_path),
                    "wav_path": str(res.wav_path) if res.wav_path else None,
                    "midi_count": len(res.midi),
                    "snapshot_count": len(res.snapshots),
                    "marks": res.marks,
                },
                indent=2,
            )
        )
        return 0

    ap.error("Specify one of --probe, --list-audio, --plan, or --analyze-wav")
    return 2


if __name__ == "__main__":
    raise SystemExit(main())
