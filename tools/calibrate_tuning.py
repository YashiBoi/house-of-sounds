#!/usr/bin/env python3
"""Measure the pitch of every sample in a pack and write a tuning correction into map.txt (column 7, cents).

Pianos are stretch-tuned and old e-pianos drift; this makes every key land within a few cents of equal
temperament at the region's root. Keys below MIDI 36 and above 96 keep their original tune (pitch
detection on very low/high piano notes is unreliable). Usage: calibrate_tuning.py <pack_dir> [...]
"""
import subprocess, sys, os
import numpy as np

SR = 44100


def load(path):
    raw = subprocess.run(["ffmpeg", "-v", "error", "-i", path, "-f", "f32le", "-ac", "1", "-ar", str(SR), "-"],
                         check=True, capture_output=True).stdout
    return np.frombuffer(raw, dtype=np.float32)


def detect(x, f0):
    a, n = int(0.12 * SR), 8192
    if len(x) < a + n:
        a = max(0, len(x) - n)
    seg = x[a:a + n].astype(np.float64)
    if len(seg) < 2048 or np.max(np.abs(seg)) < 1e-3:
        return None
    seg = seg * np.hanning(len(seg))
    spec = np.fft.rfft(seg, 4 * len(seg))
    r = np.fft.irfft(np.abs(spec) ** 2)[: len(seg)]
    r /= r[0]
    lo, hi = int(SR / (f0 * 1.06)), int(SR / (f0 * 0.94)) + 1
    if hi >= len(r) - 1:
        return None
    lag = lo + int(np.argmax(r[lo:hi]))
    if r[lag] < 0.3:
        return None
    a_, b_, c_ = r[lag - 1], r[lag], r[lag + 1]
    d = a_ - 2 * b_ + c_
    off = 0.5 * (a_ - c_) / d if d != 0 else 0
    return SR / (lag + off)


def run(pack):
    mp = os.path.join(pack, "map.txt")
    lines = [l.split() for l in open(mp) if l.strip()]
    cache, changed = {}, 0
    for t in lines:
        root, tune = int(t[5]), float(t[6])
        if root < 36 or root > 96:
            continue
        f0 = 440.0 * 2 ** ((root - 69 + tune / 100.0) / 12.0)  # where the current map says the sample sits
        if t[0] not in cache:
            cache[t[0]] = load(os.path.join(pack, t[0]))
        hz = detect(cache[t[0]], f0)
        if hz is None:
            continue
        # the sample's true pitch, expressed as the tune value that makes key=root play at equal temperament
        measured = 1200 * np.log2(hz / (440.0 * 2 ** ((root - 69) / 12.0)))
        if abs(measured) <= 40:
            t[6] = f"{measured:.1f}"
            changed += 1
    open(mp, "w").write("\n".join(" ".join(t) for t in lines) + "\n")
    print(pack, "calibrated", changed, "of", len(lines), "regions")


if __name__ == "__main__":
    for p in sys.argv[1:]:
        run(p)
