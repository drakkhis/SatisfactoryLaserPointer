#!/usr/bin/env python3
"""
Procedural PCM WAV sound generator for LaserPointer v2.0.0 toggle clicks.
Generates 44.1 kHz, 16-bit mono WAV files in build/assets/:
  - SW_LaserToggleOn.wav
  - SW_LaserToggleOff.wav
"""

from __future__ import annotations

import math
import struct
import wave
from pathlib import Path

REPO_ROOT = Path(__file__).resolve().parent.parent
OUT_DIR = REPO_ROOT / "build" / "assets"
SAMPLE_RATE = 44100


def _write_mono_wav(path: Path, samples: list[float]) -> None:
    path.parent.mkdir(parents=True, exist_ok=True)
    with wave.open(str(path), "wb") as wf:
        wf.setnchannels(1)
        wf.setsampwidth(2)
        wf.setframerate(SAMPLE_RATE)
        frames = bytearray()
        for s in samples:
            clamped = max(-1.0, min(1.0, s))
            frames.extend(struct.pack("<h", int(round(clamped * 32767.0))))
        wf.writeframes(bytes(frames))
    print(f"[OK] Generated audio WAV ({len(samples) / SAMPLE_RATE * 1000.0:.1f} ms) -> {path}")


def _synthesize_toggle(
    duration_sec: float,
    click_freq_hz: float,
    f_start_hz: float,
    f_end_hz: float,
    peak_gain: float,
) -> list[float]:
    n_samples = int(round(duration_sec * SAMPLE_RATE))
    samples: list[float] = []
    phase = 0.0
    for i in range(n_samples):
        t = float(i) / float(SAMPLE_RATE)
        progress = t / max(duration_sec, 1e-6)

        # Short mechanical switch transient (first ~10 ms)
        mech_env = math.exp(-t * 360.0)
        mech_click = (
            math.sin(2.0 * math.pi * click_freq_hz * t)
            + 0.45 * math.sin(2.0 * math.pi * (click_freq_hz * 2.15) * t)
        ) * mech_env

        # Subtle crisp diode sweep
        inst_freq = f_start_hz + (f_end_hz - f_start_hz) * progress
        phase += 2.0 * math.pi * inst_freq / float(SAMPLE_RATE)
        tone_env = (1.0 - math.exp(-t * 900.0)) * math.exp(-max(0.0, t - 0.004) * 68.0)
        fade_out = max(0.0, min(1.0, (duration_sec - t) / 0.008))
        tone = math.sin(phase) * tone_env * fade_out

        combined = peak_gain * (0.52 * mech_click + 0.58 * tone)
        samples.append(combined)

    peak = max((abs(s) for s in samples), default=1.0)
    if peak > peak_gain:
        scale = peak_gain / peak
        samples = [s * scale for s in samples]
    return samples


def main() -> int:
    on_samples = _synthesize_toggle(
        duration_sec=0.055,
        click_freq_hz=3200.0,
        f_start_hz=1800.0,
        f_end_hz=2600.0,
        peak_gain=0.65,
    )
    off_samples = _synthesize_toggle(
        duration_sec=0.050,
        click_freq_hz=2400.0,
        f_start_hz=1400.0,
        f_end_hz=900.0,
        peak_gain=0.55,
    )

    _write_mono_wav(OUT_DIR / "SW_LaserToggleOn.wav", on_samples)
    _write_mono_wav(OUT_DIR / "SW_LaserToggleOff.wav", off_samples)
    return 0


if __name__ == "__main__":
    raise SystemExit(main())
