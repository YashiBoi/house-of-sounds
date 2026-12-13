#!/usr/bin/env python3
"""Convert free-license piano sample sets into House of Sounds packs.

Each pack: samples/<Pack>/NNN.flac (mono, 44.1 kHz, 16-bit, trimmed with a fade) + map.txt.
map.txt line: file lokey hikey lovel hivel root tune_cents gain_db  (tune = how sharp the sample is; the engine corrects it)
Usage: prepare_samples.py <out_dir> upright <sfz> | epiano <name> <sfz> | salamander <dir> <layers,comma>
"""
import os, re, subprocess, sys

SR = 44100
FADE = 1.2


def convert(src, dst, max_len):
    """One channel (summing a spaced stereo pair to mono cancels the highs), onset trimmed to 1 ms
    before the attack (so chords do not flam), cut to max_len with a fade, 44.1 kHz 16-bit FLAC."""
    import numpy as np
    raw = subprocess.run(["ffmpeg", "-v", "error", "-i", src, "-af", "pan=mono|c0=c0", "-ar", str(SR), "-f", "f32le", "-"],
                         check=True, capture_output=True).stdout
    x = np.frombuffer(raw, dtype=np.float32).copy()
    peak = float(np.max(np.abs(x))) if len(x) else 0.0
    onset = int(np.argmax(np.abs(x) > peak * 0.02)) if peak > 0 else 0
    start = max(0, onset - int(0.001 * SR))
    x = x[start:start + int(max_len * SR)]
    n = len(x); fl = min(int(FADE * SR), n // 2)
    if fl > 0:
        x[n - fl:] *= np.linspace(1.0, 0.0, fl, dtype=np.float32) ** 2
    x[: int(0.0005 * SR)] *= np.linspace(0.0, 1.0, int(0.0005 * SR), dtype=np.float32)  # 0.5 ms fade-in: no click at the cut
    subprocess.run(["ffmpeg", "-v", "error", "-y", "-f", "f32le", "-ar", str(SR), "-ac", "1", "-i", "-",
                    "-sample_fmt", "s16", "-compression_level", "8", dst], input=x.tobytes(), check=True)


def parse_sfz(path):
    text = open(path, encoding="utf-8", errors="replace").read()
    text = re.sub(r"//[^\n]*", "", text)
    defines = dict(re.findall(r"#define\s+(\$\w+)\s+(\S+)", text))
    text = re.sub(r"#define[^\n]*", "", text)
    for k, v in sorted(defines.items(), key=lambda kv: -len(kv[0])):
        text = text.replace(k, v)
    default_path = ""
    regions, group = [], {}
    # split into headers
    for hdr, body in re.findall(r"<(\w+)>([^<]*)", text):
        ops = {}
        # opcode values may contain spaces (sample=...); take until the next " key="
        for m in re.finditer(r"(\w+)=(.*?)(?=\s+\w+=|\s*$)", body.strip(), re.S):
            ops[m.group(1)] = m.group(2).strip()
        if hdr == "control":
            default_path = ops.get("default_path", "")
        elif hdr in ("group", "global", "master"):
            if hdr == "group":
                group = dict(ops)
        elif hdr == "region":
            r = dict(group); r.update(ops)
            if r.get("trigger", "attack") != "attack" or "sample" not in r:
                continue
            if "key" in r:
                r.setdefault("lokey", r["key"]); r.setdefault("hikey", r["key"]); r.setdefault("pitch_keycenter", r["key"])
            r["sample"] = os.path.join(os.path.dirname(path), default_path, r["sample"].replace("\\", "/"))
            regions.append(r)
    return regions


def write_pack(out, regions, max_len):
    os.makedirs(out, exist_ok=True)
    done, lines = {}, []
    for r in regions:
        src = r["sample"]
        if src not in done:
            name = f"{len(done):03d}.flac"
            convert(src, os.path.join(out, name), max_len)
            done[src] = name
        lines.append(" ".join(str(x) for x in [done[src], int(r.get("lokey", 0)), int(r.get("hikey", 127)),
                                                int(r.get("lovel", 1)), int(r.get("hivel", 127)),
                                                int(r.get("pitch_keycenter", 60)), -float(r.get("tune", 0)),  # map stores the sample's own offset (SFZ tune is the correction)
                                                float(r.get("volume", 0))]))
    open(os.path.join(out, "map.txt"), "w").write("\n".join(lines) + "\n")
    print(out, len(lines), "regions,", len(done), "files")


NOTE = {"C": 0, "C#": 1, "D": 2, "D#": 3, "E": 4, "F": 5, "F#": 6, "G": 7, "G#": 8, "A": 9, "A#": 10, "B": 11}


def salamander(src_dir, layers):
    files = os.listdir(os.path.join(src_dir, "Samples"))
    notes = set()
    for f in files:
        m = re.match(r"([A-G]#?)(\d)v(\d+)\.flac$", f)
        if m:
            notes.add((12 * (int(m.group(2)) + 1) + NOTE[m.group(1)], m.group(1) + m.group(2)))
    notes = sorted(notes)
    bounds = [1] + [int(round(127 * (i + 1) / len(layers))) for i in range(len(layers))]
    regions = []
    for li, layer in enumerate(layers):
        lo, hi = (bounds[li] + (1 if li else 0)), bounds[li + 1]
        for i, (n, nm) in enumerate(notes):
            lok = 21 if i == 0 else (notes[i - 1][0] + n) // 2 + 1
            hik = 108 if i == len(notes) - 1 else (n + notes[i + 1][0]) // 2
            regions.append({"sample": os.path.join(src_dir, "Samples", f"{nm}v{layer}.flac"), "lokey": lok, "hikey": hik,
                            "lovel": lo, "hivel": hi, "pitch_keycenter": n})
    return regions


if __name__ == "__main__":
    out, kind = sys.argv[1], sys.argv[2]
    if kind == "upright":
        write_pack(os.path.join(out, "Upright"), parse_sfz(sys.argv[3]), 6.0)
    elif kind == "epiano":
        write_pack(os.path.join(out, sys.argv[3]), parse_sfz(sys.argv[4]), 5.0)
    elif kind == "salamander":
        write_pack(os.path.join(out, "Grand"), salamander(sys.argv[3], sys.argv[4].split(",")), 6.0)
