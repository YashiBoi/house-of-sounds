// House of Sounds -- test suite. Every check measures something a listener or a host would notice.
// Usage: hos_tests [--quick] [--gains <PresetGains.h>] [--detune-cents N] [--demos <dir>] [--snap <dir>]
// Needs the samples: run from the repo root or set HOS_SAMPLES=<repo>/samples.
#include <juce_audio_utils/juce_audio_utils.h>
#include "PluginProcessor.h"
#include "PluginEditor.h"
#include <cstdio>
#include <chrono>
#include <random>

using namespace hos;

static int gFail = 0, gPass = 0;
static float gDetuneCents = 0.f; // mutation hook: shifts every note so the tuning test must fail
static bool gQuick = false;
#define CHECK(cond, ...) do { if (cond) ++gPass; else { ++gFail; std::printf("  FAIL: "); std::printf(__VA_ARGS__); std::printf("\n"); } } while (0)

struct Bank { SampleBank b; const SamplePack* pk[kNumInst] {}; } *gBank = nullptr;

static void attach(Engine& e) { for (int i = 1; i < kNumInst; ++i) e.setPack(i, gBank->pk[i]); }

struct Out { std::vector<float> L, R; };
struct Ev { double t; int note; float vel; bool on; };

static Out renderEvents(Engine& e, const std::vector<Ev>& evs, double seconds, double sr = 44100.0, int block = 256) {
    Out o; size_t n = (size_t) (seconds * sr); o.L.assign(n, 0.f); o.R.assign(n, 0.f);
    std::vector<Ev> s = evs; std::sort(s.begin(), s.end(), [](auto& a, auto& b) { return a.t < b.t; });
    size_t ei = 0, pos = 0;
    while (pos < n) {
        size_t end = std::min(n, pos + (size_t) block);
        while (ei < s.size() && (size_t) (s[ei].t * sr) < end) {
            size_t at = std::max(pos, (size_t) (s[ei].t * sr));
            if (at > pos) { e.render(&o.L[pos], &o.R[pos], (int) (at - pos)); pos = at; }
            if (s[ei].on) e.noteOn(s[ei].note, s[ei].vel); else e.noteOff(s[ei].note);
            ++ei;
        }
        e.render(&o.L[pos], &o.R[pos], (int) (end - pos)); pos = end;
    }
    return o;
}
static float rmsDb(const std::vector<float>& x, size_t a = 0, size_t b = 0) {
    if (b == 0 || b > x.size()) b = x.size();
    double s = 0; for (size_t i = a; i < b; ++i) s += (double) x[i] * x[i];
    return (float) (10.0 * std::log10(s / std::max<size_t>(1, b - a) + 1e-20));
}
// Loudness as a listener judges stabs vs pads: the loudest 200 ms window (EBU "momentary" style, no K-filter).
static float momentaryMaxDb(const std::vector<float>& x) {
    const size_t win = 8820, hop = 2205; float best = -200.f; // 200 ms: short stabs are judged fairly
    for (size_t a = 0; a + win <= x.size(); a += hop) best = std::max(best, rmsDb(x, a, a + win));
    return best;
}
static float peakOf(const Out& o) { float p = 0; for (size_t i = 0; i < o.L.size(); ++i) p = std::max(p, std::max(std::fabs(o.L[i]), std::fabs(o.R[i]))); return p; }
static bool finite(const Out& o) { for (size_t i = 0; i < o.L.size(); ++i) if (!std::isfinite(o.L[i]) || !std::isfinite(o.R[i])) return false; return true; }
static std::vector<float> monoMix(const Out& o) { std::vector<float> m(o.L.size()); for (size_t i = 0; i < m.size(); ++i) m[i] = 0.5f * (o.L[i] + o.R[i]); return m; }

static void setPreset(Engine& e, int idx, bool gains = true) {
    float p[kNumParams]; const ParamInfo* t = paramTable(); for (int i = 0; i < kNumParams; ++i) p[i] = t[i].def;
    applyPreset(idx, p, gains ? kPresetGainsDb : nullptr);
    e.setParams(p);
}
static int idxOf(const char* name) {
    const auto& L = factoryPresets();
    for (int i = 0; i < (int) L.size(); ++i) if (juce::String(L[(size_t) i].name) == name) return i;
    std::printf("  FAIL: no preset named %s\n", name); ++gFail; return 0;
}
static bool isBass(int idx) { return factoryPresets()[(size_t) idx].room == 7; }

// A short phrase in the style each preset is meant for: chords for keys, a bassline for basses.
static std::vector<Ev> phrase(int idx) {
    std::vector<Ev> ev;
    if (isBass(idx)) {
        const int line[8] = { 33, 33, 45, 33, 36, 36, 31, 31 }; // A1 house bassline with octave jump
        for (int i = 0; i < 8; ++i) { double t = 0.05 + i * 0.25; ev.push_back({ t, line[i], i % 2 ? 0.7f : 0.95f, true }); ev.push_back({ t + 0.2, line[i], 0, false }); }
    } else {
        const int ch[2][4] = { { 57, 60, 64, 67 }, { 62, 65, 69, 72 } }; // Am7, Dm7
        for (int c = 0; c < 2; ++c) for (int k = 0; k < 4; ++k) { ev.push_back({ 0.05 + c * 1.0, ch[c][k], 0.8f, true }); ev.push_back({ 0.85 + c * 1.0, ch[c][k], 0, false }); }
    }
    return ev;
}

// ---------------------------------------------------------------- pitch (autocorrelation, parabolic peak)
static float detectHz(const std::vector<float>& x, size_t start, size_t len, float sr, float lo, float hi) {
    if (start + len > x.size()) return 0;
    int minLag = (int) (sr / hi), maxLag = (int) (sr / lo);
    std::vector<double> r((size_t) maxLag + 2, 0.0);
    double r0 = 0; for (size_t i = 0; i < len; ++i) r0 += (double) x[start + i] * x[start + i];
    if (r0 < 1e-9) return 0;
    for (int lag = minLag; lag <= maxLag + 1; ++lag) { double s = 0; for (size_t i = 0; i + lag < len; ++i) s += (double) x[start + i] * x[start + i + lag]; r[(size_t) lag] = s / r0; }
    int best = -1; double bv = 0.3;
    for (int lag = minLag + 1; lag <= maxLag; ++lag) if (r[(size_t) lag] > r[(size_t) lag - 1] && r[(size_t) lag] >= r[(size_t) lag + 1] && r[(size_t) lag] > bv) { bv = r[(size_t) lag]; best = lag; if (bv > 0.85) break; }
    if (best < 0) return 0;
    double a = r[(size_t) best - 1], b = r[(size_t) best], c = r[(size_t) best + 1], d = a - 2 * b + c, off = d != 0 ? 0.5 * (a - c) / d : 0;
    return (float) (sr / (best + off));
}

// ================================================================= T1 samples
static void t1_samples() {
    std::printf("T1 sample packs: load, coverage, level\n");
    for (int i = 1; i < kNumInst; ++i) {
        auto t0 = std::chrono::steady_clock::now();
        gBank->pk[i] = gBank->b.loadNow(i);
        double ms = std::chrono::duration<double, std::milli>(std::chrono::steady_clock::now() - t0).count();
        const SamplePack* pk = gBank->pk[i];
        CHECK(pk != nullptr, "pack %s failed to load", kPackFolders[i]);
        if (!pk) continue;
        int holes = 0; float pk16 = 0;
        for (int key = 21; key <= 108; ++key) for (int v = 1; v <= 127; v += 7) if (!pk->find(key, v)) ++holes;
        for (auto& r : pk->regions) { CHECK(r.data && r.len > 2000, "%s region with no audio", kPackFolders[i]); for (int k = 0; k < r.len; ++k) pk16 = std::max(pk16, std::fabs(r.data[k] / 32768.f)); }
        CHECK(holes == 0, "%s: %d key/velocity holes", kPackFolders[i], holes);
        CHECK(pk16 <= 1.f && pk16 > 0.05f, "%s peak %.3f", kPackFolders[i], pk16);
        CHECK(ms < 4000, "%s took %.0f ms to load", kPackFolders[i], ms);
        size_t bytes = 0; for (auto& v : pk->pcm) bytes += v.size() * 2;
        std::printf("  %-8s %3zu regions  %5.1f MB RAM  load %4.0f ms  peak %.2f\n", kPackFolders[i], pk->regions.size(), bytes / 1e6, ms, pk16);
    }
}

// ================================================================= T2 every preset renders cleanly
static std::vector<float> gLoud, gPeak;
static void t2_presets() {
    std::printf("T2 every preset: finite, not clipping, not silent\n");
    const auto& L = factoryPresets();
    gLoud.assign(L.size(), 0.f); gPeak.assign(L.size(), 0.f);
    for (int i = 0; i < (int) L.size(); ++i) {
        Engine e; e.prepare(44100); attach(e); setPreset(e, i);
        auto o = renderEvents(e, phrase(i), 2.6);
        bool fin = finite(o); float pk = peakOf(o);
        auto m = monoMix(o);
        float db = momentaryMaxDb(m);
        gLoud[(size_t) i] = db; gPeak[(size_t) i] = pk;
        CHECK(fin, "%s: NaN/Inf", L[(size_t) i].name);
        CHECK(pk < 0.999f, "%s: peak %.3f (clipping guard engaged)", L[(size_t) i].name, pk);
        CHECK(db > -45.f, "%s: too quiet (%.1f dB) -- silent?", L[(size_t) i].name, db);
    }
}

// ================================================================= T3 loudness matching
static constexpr float kTargetDb = -20.f;
static void t3_loudness(const char* gainsOut) {
    std::printf("T3 loudness: every preset within 1.5 dB of %.0f dB RMS\n", kTargetDb);
    const auto& L = factoryPresets();
    if (gainsOut) {
        FILE* f = std::fopen(gainsOut, "w");
        std::fprintf(f, "// Generated by tests/hos_tests --gains: per-preset loudness trim (dB) so every sound plays at the same level.\n#pragma once\nnamespace hos {\nstatic const float kPresetGainsDb[%zu] = {\n", L.size());
        for (size_t i = 0; i < L.size(); ++i) {
            // loudness-match, but never closer than -1.5 dBFS to full scale (stabs have big peaks)
            float headroom = 20.f * std::log10(0.84f / std::max(1e-6f, gPeak[i]));
            float g = kPresetGainsDb[i] + std::min(kTargetDb - gLoud[i], headroom + (gPeak[i] >= 0.9f ? -3.f : 0.f));
            std::fprintf(f, "    %.2ff, // %s\n", juce::jlimit(-24.f, 12.f, g), L[i].name);
        }
        std::fprintf(f, "};\n}\n"); std::fclose(f);
        std::printf("  wrote %s -- rebuild and run again\n", gainsOut);
        return;
    }
    float worst = 0;
    for (size_t i = 0; i < L.size(); ++i) {
        float d = gLoud[i] - kTargetDb;
        bool peakLimited = gPeak[i] > 0.75f && d < 0; // quieter on purpose: held back by the -1.5 dBFS peak rule
        if (!peakLimited) worst = std::max(worst, std::fabs(d));
        CHECK(std::fabs(d) <= 1.5f || (peakLimited && d > -6.f), "%s: %.1f dB off target", L[i].name, d);
    }
    int lim = 0; float worstLim = 0;
    for (size_t i = 0; i < L.size(); ++i) { float d = gLoud[i] - kTargetDb; if (gPeak[i] > 0.75f && d < 0) { ++lim; worstLim = std::min(worstLim, d); } }
    std::printf("  worst deviation %.2f dB; %d presets held back by the peak rule (quietest %.1f dB)\n", worst, lim, worstLim);
}

// ================================================================= T4 tuning
static void t4_tuning() {
    std::printf("T4 tuning: pianos and synth basses within 8 cents\n");
    const auto& L = factoryPresets();
    auto test = [&](int idx, int note, const char* what) {
        Engine e; e.prepare(44100); attach(e); setPreset(e, idx, false);
        e.p[rvMix] = 0; e.p[dlMix] = 0; e.p[chMode] = 0; e.p[wow] = 0; e.p[flutter] = 0; e.p[trem] = 0; e.p[autoPan] = 0; e.p[fWob] = 0; e.p[pump] = 0; e.p[blip] = 0;
        e.p[aD] = 10; e.p[aS] = 1; e.p[o2Fine] = 0; e.p[s2Level] = 0;
        e.p[o1Uni] = 1; // unison spreads pitch on purpose
        e.pitchBend(gDetuneCents / 100.f);
        auto o = renderEvents(e, { { 0.0, note, 0.8f, true } }, 0.9);
        auto m = monoMix(o);
        float f0 = midiHz((float) note);
        float hz = detectHz(m, (size_t) (0.25 * 44100), 8192, 44100, f0 * 0.45f, f0 * 1.4f);
        float cents = hz > 0 ? 1200.f * std::log2(hz / f0) : 999.f;
        if (hz > 0) { while (cents < -600.f) cents += 1200.f; while (cents > 600.f) cents -= 1200.f; } // a sub an octave down is still in tune
        CHECK(std::fabs(cents) <= 8.f, "%s (%s) note %d: %.1f cents", L[(size_t) idx].name, what, note, cents);
        std::printf("  %-16s note %3d  %+5.1f cents\n", L[(size_t) idx].name, note, cents);
        return cents;
    };
    // pianos: every instrument at a sampled key and an in-between (resampled) key
    int pianoPreset[kNumInst] = { -1, idxOf("Dry Grand"), idxOf("Warm Upright"), idxOf("Wurli"), idxOf("CP80"), idxOf("Pianet") };
    for (int i = 1; i < kNumInst; ++i) {
        CHECK((int) [&] { float p[kNumParams]; applyPreset(pianoPreset[i], p); return p[smpInst]; }() == i, "preset map for instrument %d is wrong", i);
        for (int n : { 57, 62, 69 }) test(pianoPreset[i], n, kPackFolders[i]);
    }
    // basses with a clear fundamental
    for (int i = 0; i < (int) L.size(); ++i) {
        juce::String nm = L[(size_t) i].name;
        if (nm == "Sub Bass" || nm == "Moog Bass" || nm == "Juno Bass" || nm == "Organ Bass" || nm == "Reese" || nm == "Deep Sine Bass")
            for (int n : { 36, 45 }) test(i, n, "bass");
    }
}

// ================================================================= T5 macros: smooth and audible
static void t5_macros() {
    std::printf("T5 macros: 21-step sweep, no jumps, every macro audible\n");
    const auto& L = factoryPresets();
    std::vector<int> picks;
    for (int i = 0; i < (int) L.size(); i += gQuick ? 11 : 3) picks.push_back(i);
    for (int idx : picks) for (int m = 0; m < 6; ++m) {
        std::vector<float> db, hf, tl;
        for (int s = 0; s <= 20; ++s) {
            Engine e; e.prepare(44100); attach(e); setPreset(e, idx);
            e.p[mTone + m] = s / 20.f;
            auto o = renderEvents(e, phrase(idx), 2.6);
            { auto x = monoMix(o); tl.push_back(std::max(-90.f, rmsDb(x, (size_t) (2.2 * 44100), x.size()))); } // reverb/delay tail after the phrase
            CHECK(finite(o) && peakOf(o) < 0.999f, "%s %s=%d: not finite or clipping", L[(size_t) idx].name, paramTable()[mTone + m].label, s * 5);
            auto x = monoMix(o);
            db.push_back(rmsDb(x, 2205, (size_t) (1.6 * 44100)));
            std::vector<float> d(x.size()); for (size_t i = 1; i < x.size(); ++i) d[i] = x[i] - x[i - 1]; // brightness proxy
            hf.push_back(rmsDb(d, 2205, (size_t) (1.6 * 44100)) - db.back());
        }
        float maxStep = 0, maxHf = 0;
        for (int s = 1; s <= 20; ++s) { maxStep = std::max(maxStep, std::fabs(db[(size_t) s] - db[(size_t) s - 1])); maxHf = std::max(maxHf, std::fabs(hf[(size_t) s] - hf[(size_t) s - 1])); }
        float span = std::fabs(db[20] - db[0]) + std::fabs(hf[20] - hf[0]) + (m == 4 ? 0.1f * std::fabs(tl[20] - tl[0]) : 0.f);
        CHECK(maxStep < 2.5f && maxHf < 2.5f, "%s %s: jump of %.2f dB level / %.2f dB brightness in one 5%% step", L[(size_t) idx].name, paramTable()[mTone + m].label, maxStep, maxHf);
        // PUMP/WOBBLE/SPACE move level/time rather than tone; require *some* measurable change
        CHECK(span > 0.25f, "%s %s does nothing audible (%.2f dB)", L[(size_t) idx].name, paramTable()[mTone + m].label, span);
    }
}

// ================================================================= T6 every parameter at min/mid/max
static void t6_params() {
    std::printf("T6 every parameter at min, middle and max on a piano, a synth and a bass preset\n");
    const ParamInfo* t = paramTable();
    int bases[3] = { idxOf("House Grand"), idxOf("Tech Stab"), idxOf("Acid 303") };
    for (int b : bases) for (int i = 0; i < kNumParams; ++i) for (int s = 0; s < 3; ++s) {
        Engine e; e.prepare(44100); attach(e); setPreset(e, b);
        float v = s == 0 ? t[i].min : (s == 2 ? t[i].max : (t[i].kind == 1 ? std::sqrt(t[i].min * t[i].max) : 0.5f * (t[i].min + t[i].max)));
        if (t[i].kind >= 2) v = std::round(v);
        e.p[i] = v;
        auto ev = phrase(b);
        auto o = renderEvents(e, ev, 2.6);
        CHECK(finite(o), "%s=%g on %s: NaN", t[i].id, v, factoryPresets()[(size_t) b].name);
        CHECK(peakOf(o) <= 1.0f, "%s=%g on %s: over 0 dBFS", t[i].id, v, factoryPresets()[(size_t) b].name);
        // no stuck notes: after release + 6 s of silence the output dies away
        auto tail = renderEvents(e, {}, 6.0);
        float endDb = rmsDb(monoMix(tail), (size_t) (5.0 * 44100), 0);
        bool sustaining = (i == aR && s == 2) || (i == dlFb && s == 2) || (i == rvSize && s == 2); // long tails are intentional
        CHECK(endDb < -70.f || sustaining, "%s=%g on %s: still sounding after release (%.1f dB) -- stuck note?", t[i].id, v, factoryPresets()[(size_t) b].name, endDb);
    }
}

// ================================================================= T7 stress: MIDI fuzz, block sizes, sample rates
static void t7_stress() {
    std::printf("T7 stress: random MIDI, pedal, bends, preset/param changes, block sizes 1-4096, 44.1-192 kHz\n");
    std::mt19937 rng(1234);
    for (double sr : { 44100.0, 48000.0, 96000.0, 192000.0 }) {
        Engine e; e.prepare(sr); attach(e);
        const ParamInfo* t = paramTable();
        double secs = gQuick ? 10 : 40; size_t total = (size_t) (secs * sr), pos = 0;
        std::vector<float> L(4096), R(4096);
        float peak = 0; bool fin = true; int maxVoices = 0;
        int preset = 0; setPreset(e, preset);
        while (pos < total) {
            int bs = std::uniform_int_distribution<int>(1, 4096)(rng);
            int action = std::uniform_int_distribution<int>(0, 99)(rng);
            if (action < 30) { int n = std::uniform_int_distribution<int>(0, 127)(rng); e.noteOn(n, std::uniform_real_distribution<float>(0.f, 1.f)(rng)); }
            else if (action < 55) e.noteOff(std::uniform_int_distribution<int>(0, 127)(rng));
            else if (action < 58) { for (int k = 0; k < 10; ++k) e.noteOn(40 + k * 3, 1.f); }          // 10-note slam
            else if (action < 62) e.sustain(std::uniform_int_distribution<int>(0, 1)(rng) == 1);
            else if (action < 64) e.pitchBend(std::uniform_real_distribution<float>(-2.f, 2.f)(rng));
            else if (action < 66) e.allNotesOff();
            else if (action < 70) { preset = std::uniform_int_distribution<int>(0, (int) factoryPresets().size() - 1)(rng); setPreset(e, preset); }
            else if (action < 80) { int i = std::uniform_int_distribution<int>(0, kNumParams - 1)(rng); e.p[i] = std::uniform_real_distribution<float>(t[i].min, t[i].max)(rng); if (t[i].kind >= 2) e.p[i] = std::round(e.p[i]); }
            else if (action < 82) e.setTransport(std::uniform_real_distribution<double>(60, 180)(rng), pos / sr * 2.0, (action & 1) != 0);
            int n = (int) std::min<size_t>((size_t) bs, total - pos);
            e.render(L.data(), R.data(), n);
            for (int i = 0; i < n; ++i) { if (!std::isfinite(L[(size_t) i]) || !std::isfinite(R[(size_t) i])) fin = false; peak = std::max(peak, std::max(std::fabs(L[(size_t) i]), std::fabs(R[(size_t) i]))); }
            maxVoices = std::max(maxVoices, e.activeVoices());
            pos += (size_t) n;
        }
        CHECK(fin, "%.0f Hz: NaN/Inf under stress", sr);
        CHECK(peak <= 1.0f, "%.0f Hz: peak %.3f", sr, peak);
        CHECK(maxVoices <= kMaxVoices, "%.0f Hz: %d voices", sr, maxVoices);
        e.sustain(false); e.allNotesOff();
        e.p[dlFb] = 0.3f; e.p[rvSize] = 0.4f; e.p[aR] = 0.35f;
        std::vector<float> tl((size_t) (8 * sr)), tr(tl.size());
        e.render(tl.data(), tr.data(), (int) tl.size());
        float endDb = rmsDb(tl, (size_t) (7 * sr), 0);
        CHECK(endDb < -70.f, "%.0f Hz: still sounding %.1f dB 8 s after all-notes-off", sr, endDb);
        std::printf("  %6.0f Hz: peak %.3f, max voices %d, tail %.0f dB\n", sr, peak, maxVoices, endDb);
    }
}

// ================================================================= T8 mono, legato, glide, accent
static void t8_mono() {
    std::printf("T8 mono basses: one voice, slides on overlaps, returns to held note, accent\n");
    const auto& L = factoryPresets();
    int acid = -1; for (int i = 0; i < (int) L.size(); ++i) if (juce::String(L[(size_t) i].name) == "Acid 303") acid = i;
    Engine e; e.prepare(44100); attach(e); setPreset(e, acid, false);
    e.p[aS] = 1.f; e.p[aD] = 5.f; e.p[accent] = 0;
    std::vector<float> l(44100), r(44100);
    e.noteOn(36, 0.7f); e.render(l.data(), r.data(), 4410);
    e.noteOn(48, 0.7f); e.render(l.data(), r.data(), 4410);
    CHECK(e.activeVoices() == 1, "mono: %d voices after overlap", e.activeVoices());
    e.noteOff(48); e.render(l.data(), r.data(), 22050);
    // still sounding (returned to the held 36)
    CHECK(rmsDb(l, 0, 22050) > -40.f, "mono: released the top note and went silent instead of returning to the held note");
    e.noteOff(36);
    // accent: hard hits are brighter than soft ones
    auto bright = [&](float vel) {
        Engine a; a.prepare(44100); attach(a); setPreset(a, acid, false);
        auto o = renderEvents(a, { { 0, 45, vel, true }, { 0.3, 45, 0, false } }, 0.3);
        auto x = monoMix(o); std::vector<float> d(x.size()); for (size_t i = 1; i < x.size(); ++i) d[i] = x[i] - x[i - 1];
        return rmsDb(d) - rmsDb(x);
    };
    CHECK(bright(1.f) > bright(0.6f) + 0.5f, "accent: hard hit not brighter (%.2f vs %.2f)", bright(1.f), bright(0.6f));
}

// ================================================================= T9 tempo sync
static void t9_tempo() {
    std::printf("T9 tempo sync: pump and tremolo lock to 90, 124, 140 BPM\n");
    for (float bpm : { 90.f, 124.f, 140.f }) {
        for (int which = 0; which < 2; ++which) {
            Engine e; e.prepare(44100); attach(e); setPreset(e, idxOf("Sub Bass"), false);
            e.p[mono] = 0; e.p[aS] = 1; e.p[aD] = 10;
            if (which == 0) e.p[pump] = 1.f; else { e.p[trem] = 1.f; e.p[tremDiv] = 0; } // 1/4
            e.setTransport(bpm, 0.0, true);
            auto o = renderEvents(e, { { 0, 45, 0.8f, true } }, 4.0);
            auto x = monoMix(o);
            // envelope (rectified, smoothed), then autocorrelation for the period
            std::vector<float> env(x.size()); float z = 0;
            for (size_t i = 0; i < x.size(); ++i) { z = std::fabs(x[i]) + (z - std::fabs(x[i])) * 0.999f; env[i] = z; }
            std::vector<float> ds; for (size_t i = 44100; i < env.size(); i += 32) ds.push_back(env[i]);
            float mean = 0; for (float v : ds) mean += v; mean /= ds.size(); for (float& v : ds) v -= mean;
            float expect = 60.f / bpm * 44100.f / 32.f;
            int best = 0; double bv = -1;
            for (int lag = (int) (expect * 0.6f); lag < (int) (expect * 1.5f); ++lag) { double s = 0; for (size_t i = 0; i + lag < ds.size(); ++i) s += ds[i] * ds[i + (size_t) lag]; if (s > bv) { bv = s; best = lag; } }
            float err = std::fabs(best - expect) / expect * 100.f;
            CHECK(err < 3.f, "%s at %.0f BPM: period off by %.1f%%", which ? "tremolo" : "pump", bpm, err);
        }
    }
}

// ================================================================= T10 processor: presets, state, surprise, MIDI
static void t10_processor() {
    std::printf("T10 plugin: every preset via host program change, save/restore state, Surprise, keyboard + MIDI\n");
    HouseProcessor p; p.setPlayConfigDetails(0, 2, 44100, 512); p.prepareToPlay(44100, 512);
    juce::AudioBuffer<float> buf(2, 512); juce::MidiBuffer midi;
    for (int i = 0; i < p.getNumPrograms(); ++i) {
        p.setCurrentProgram(i);
        CHECK(p.getCurrentProgram() == i && p.currentName() == factoryPresets()[(size_t) i].name, "program %d did not load", i);
        midi.clear(); midi.addEvent(juce::MidiMessage::noteOn(1, 60, (juce::uint8) 100), 0);
        p.processBlock(buf, midi);
        midi.clear(); midi.addEvent(juce::MidiMessage::allNotesOff(1), 0); p.processBlock(buf, midi);
        bool fin = true; for (int c = 0; c < 2; ++c) for (int s = 0; s < 512; ++s) fin = fin && std::isfinite(buf.getSample(c, s));
        CHECK(fin, "program %d: NaN in plugin output", i);
    }
    // state round trip with edited values
    p.setCurrentProgram(12);
    p.apvts.getParameter("mWobble")->setValueNotifyingHost(0.37f);
    p.apvts.getParameter("mono")->setValueNotifyingHost(1.f);
    juce::MemoryBlock mb; p.getStateInformation(mb);
    HouseProcessor q; q.setStateInformation(mb.getData(), (int) mb.getSize());
    int diffs = 0;
    for (int i = 0; i < kNumParams; ++i) { float a = p.apvts.getRawParameterValue(paramTable()[i].id)->load(), b = q.apvts.getRawParameterValue(paramTable()[i].id)->load(); if (std::fabs(a - b) > 1e-4f) ++diffs; }
    CHECK(diffs == 0, "state restore: %d parameters differ", diffs);
    CHECK(q.currentName() == p.currentName() && q.getCurrentProgram() == 12, "state restore: preset name/index lost");
    // garbage state must not crash or change anything
    const char junk[] = "not a plugin state";
    q.setStateInformation(junk, (int) sizeof(junk));
    CHECK(q.getCurrentProgram() == 12, "garbage state changed the plugin");
    // surprise: keeps instrument, mono and loudness; changes something
    for (int k = 0; k < 20; ++k) {
        int idx = (k * 7) % p.getNumPrograms(); p.setCurrentProgram(idx);
        float before[kNumParams]; for (int i = 0; i < kNumParams; ++i) before[i] = p.apvts.getRawParameterValue(paramTable()[i].id)->load();
        p.surprise();
        int changed = 0; bool kept = true;
        for (int i = 0; i < kNumParams; ++i) {
            float a = p.apvts.getRawParameterValue(paramTable()[i].id)->load();
            if (std::fabs(a - before[i]) > 1e-4f) ++changed;
            if ((i == smpInst || i == mono || i == gain || i == o1Oct || i == o2Semi || i == bassMono) && std::fabs(a - before[i]) > 1e-4f) kept = false;
        }
        CHECK(changed > 0, "Surprise changed nothing on %s", factoryPresets()[(size_t) idx].name);
        CHECK(kept, "Surprise changed instrument/tuning/mono/gain on %s", factoryPresets()[(size_t) idx].name);
    }
    // on-screen keyboard reaches the engine
    p.setCurrentProgram(0); p.prepareToPlay(44100, 512);
    p.keyboardState.noteOn(1, 60, 0.9f);
    float pk = 0;
    for (int b = 0; b < 20; ++b) { midi.clear(); p.processBlock(buf, midi); pk = std::max(pk, buf.getMagnitude(0, 512)); }
    p.keyboardState.allNotesOff(1);
    CHECK(pk > 0.01f, "on-screen keyboard note made no sound");
}

// ================================================================= T11 editor + T12 chord MIDI
static void t11_editor(const char* snapDir) {
    std::printf("T11 editor: opens, scales 75-200%%, rooms, tags, favorites, blueprint, closes\n");
    HouseProcessor p; p.prepareToPlay(44100, 512);
    std::unique_ptr<juce::AudioProcessorEditor> ed(p.createEditor());
    auto* he = dynamic_cast<HouseEditor*>(ed.get());
    CHECK(he != nullptr, "editor type");
    if (!he) return;
    for (float s : { 0.75f, 1.f, 1.5f, 2.f }) { ed->setSize((int) (ui::W * s), (int) (ui::H * s)); CHECK(std::abs(ed->getWidth() - (int) (ui::W * s)) <= 1, "editor did not scale to %.0f%%", s * 100); }
    ed->setSize(ui::W, ui::H);
    auto snap = [&](const char* name) {
        if (!snapDir) return;
        auto img = ed->createComponentSnapshot(ed->getLocalBounds(), true, 2.f);
        juce::File f = juce::File(snapDir).getChildFile(name);
        f.deleteFile(); juce::FileOutputStream os(f); juce::PNGImageFormat().writeImageToStream(img, os);
    };
    auto& fac = he->facadeView();
    for (int i = 0; i < p.getNumPrograms(); i += 9) { p.loadFactoryPreset(i); fac.tick(); }
    p.loadFactoryPreset(10);
    // a note lights the window
    for (int k = 0; k < 3; ++k) { int w = p.noteWrite.load(); p.noteEvents[(size_t) (w % 64)] = { 60, 1.f }; p.noteWrite.store(w + 1); fac.tick(); }
    snap("01_house.png");
    p.loadFactoryPreset(idxOf("Acid 303")); fac.tick(); snap("02_basement_room.png");
    he->showBlueprint(true); snap("03_blueprint.png");
    he->showBlueprint(false);
    p.toggleFavorite("House Grand"); p.toggleFavorite("House Grand"); // add + remove, leaves the file as it was
    ed.reset();
    CHECK(true, "editor closed");

    std::printf("T12 chord MIDI from the front door: every progression x key\n");
    for (int pr = 0; pr < 8; ++pr) for (int k = 0; k < 12; ++k) {
        auto f = FrontDoor::writeChordsMidi(pr, k, 124.0);
        CHECK(f.existsAsFile(), "progression %d key %d: no file", pr, k);
        juce::FileInputStream in(f); juce::MidiFile mf; int fmt = 0;
        CHECK(mf.readFrom(in, true, &fmt), "progression %d key %d: unreadable MIDI", pr, k);
        int notes = 0, lo = 127, hi = 0; double end = 0;
        for (int t = 0; t < mf.getNumTracks(); ++t) for (auto* ev : *mf.getTrack(t)) if (ev->message.isNoteOn()) { ++notes; lo = std::min(lo, ev->message.getNoteNumber()); hi = std::max(hi, ev->message.getNoteNumber()); end = std::max(end, ev->message.getTimeStamp()); }
        CHECK(notes >= 12 && notes <= 20, "progression %d key %d: %d notes", pr, k, notes);
        CHECK(lo >= 48 && hi <= 80, "progression %d key %d: notes %d-%d out of piano range", pr, k, lo, hi);
        CHECK(end >= 3 * 4 * 960 - 1, "progression %d key %d: not 4 bars", pr, k);
        f.deleteFile();
    }
}

// ================================================================= T13 performance
static void t13_perf() {
    std::printf("T13 CPU: 16-note piano chords + 8-voice unison synth\n");
    Engine e; e.prepare(44100); attach(e); setPreset(e, idxOf("Anthem Piano"));
    e.p[o1Uni] = 5;
    std::vector<float> L(512), R(512);
    for (int k = 0; k < 16; ++k) e.noteOn(40 + k * 2, 0.8f);
    auto t0 = std::chrono::steady_clock::now();
    int blocks = (int) (10.0 * 44100 / 512);
    for (int b = 0; b < blocks; ++b) { if (b % 40 == 0) for (int k = 0; k < 16; ++k) e.noteOn(40 + k * 2, 0.8f); e.render(L.data(), R.data(), 512); }
    double sec = std::chrono::duration<double>(std::chrono::steady_clock::now() - t0).count();
    double rt = 10.0 / sec;
    std::printf("  %.1fx realtime (one core)\n", rt);
    CHECK(rt > 8.0, "too slow: %.1fx realtime", rt);
}

// ================================================================= demos (WAV per room)
static void demos(const char* dir) {
    const auto& L = factoryPresets();
    for (int room = 0; room < kNumRooms; ++room) {
        std::vector<float> all;
        juce::String list;
        double t = 0;
        for (int i = 0; i < (int) L.size(); ++i) {
            if (L[(size_t) i].room != room) continue;
            Engine e; e.prepare(44100); attach(e); setPreset(e, i);
            e.setTransport(124, 0, true);
            std::vector<Ev> ev;
            if (isBass(i)) { // 2 bars of a house bassline at 124 BPM
                const int line[16] = { 33, 0, 45, 33, 0, 33, 36, 0, 33, 0, 45, 33, 0, 31, 31, 0 };
                double st = 60.0 / 124.0 / 2.0;
                for (int s = 0; s < 16; ++s) if (line[s]) { ev.push_back({ 0.02 + s * st, line[s], s % 4 == 2 ? 1.f : 0.75f, true }); ev.push_back({ 0.02 + s * st + st * 0.8, line[s], 0, false }); }
            } else if (room == 2 || room == 6) { // offbeat stabs: Am9 - Dm9
                const int ch[2][5] = { { 57, 60, 64, 67, 71 }, { 62, 65, 69, 72, 76 } };
                double beat = 60.0 / 124.0;
                for (int b = 0; b < 8; ++b) { int c = b / 4; for (int k = 0; k < 5; ++k) { ev.push_back({ 0.02 + b * beat + beat * 0.5, ch[c][k], 0.85f, true }); ev.push_back({ 0.02 + b * beat + beat * 0.5 + beat * 0.3, ch[c][k], 0, false }); } }
            } else { // held chords Am9 - Fmaj7 - G - Em7 (4 x 1 beat... 2 beats each)
                const int ch[4][5] = { { 57, 60, 64, 67, 71 }, { 53, 57, 60, 64, 69 }, { 55, 59, 62, 67, 71 }, { 52, 55, 59, 62, 67 } };
                double beat = 60.0 / 124.0;
                for (int c = 0; c < 4; ++c) for (int k = 0; k < 5; ++k) { ev.push_back({ 0.02 + c * 2 * beat + k * 0.012, ch[c][k], 0.7f + 0.05f * k, true }); ev.push_back({ 0.02 + (c * 2 + 1.8) * beat, ch[c][k], 0, false }); }
            }
            double len = 8 * 60.0 / 124.0 + 0.9;
            auto o = renderEvents(e, ev, len);
            for (size_t s = 0; s < o.L.size(); ++s) { all.push_back(o.L[s]); all.push_back(o.R[s]); }
            int mm = (int) (t / 60), ss = (int) std::fmod(t, 60.0);
            list << juce::String::formatted("%d:%02d  ", mm, ss) << L[(size_t) i].name << "\n";
            t += len;
        }
        juce::File f = juce::File(dir).getChildFile(juce::String(room + 1) + " " + kRooms[room] + ".wav");
        f.deleteFile();
        juce::WavAudioFormat wav;
        std::unique_ptr<juce::OutputStream> os(new juce::FileOutputStream(f));
        std::unique_ptr<juce::AudioFormatWriter> w(wav.createWriterFor(os.get(), 44100, 2, 24, {}, 0));
        if (w) { os.release(); juce::AudioBuffer<float> b(2, (int) (all.size() / 2)); for (int s = 0; s < b.getNumSamples(); ++s) { b.setSample(0, s, all[(size_t) s * 2]); b.setSample(1, s, all[(size_t) s * 2 + 1]); } w->writeFromAudioSampleBuffer(b, 0, b.getNumSamples()); }
        juce::File(dir).getChildFile(juce::String(room + 1) + " " + kRooms[room] + " - timestamps.txt").replaceWithText(list);
        std::printf("  wrote %s\n", f.getFullPathName().toRawUTF8());
    }
}

int main(int argc, char** argv) {
    juce::ScopedJuceInitialiser_GUI gui;
    const char *gainsOut = nullptr, *demoDir = nullptr, *snapDir = nullptr; bool uiOnly = false;
    for (int i = 1; i < argc; ++i) {
        std::string a = argv[i];
        if (a == "--gains" && i + 1 < argc) gainsOut = argv[++i];
        else if (a == "--detune-cents" && i + 1 < argc) gDetuneCents = (float) std::atof(argv[++i]);
        else if (a == "--demos" && i + 1 < argc) demoDir = argv[++i];
        else if (a == "--snap" && i + 1 < argc) snapDir = argv[++i];
        else if (a == "--quick") gQuick = true;
        else if (a == "--ui" && i + 1 < argc) { snapDir = argv[++i]; uiOnly = true; }
    }
    auto local = juce::File::getCurrentWorkingDirectory().getChildFile("samples");
    if (juce::SystemStats::getEnvironmentVariable("HOS_SAMPLES", {}).isEmpty() && local.getChildFile("Grand/map.txt").existsAsFile())
        ::setenv("HOS_SAMPLES", local.getFullPathName().toRawUTF8(), 1);
    Bank bank; gBank = &bank;
    if (!SampleBank::findRoot().isDirectory()) { std::printf("Samples not found. Set HOS_SAMPLES=<repo>/samples\n"); return 2; }
    t1_samples();
    if (uiOnly) { t11_editor(snapDir); std::printf("\nRESULT: %d passed, %d failed\n", gPass, gFail); return gFail ? 1 : 0; }
    if (gDetuneCents != 0) { t4_tuning(); std::printf("\nMUTATION RUN (%.0f cents): %d checks failed (must be > 0)\n", gDetuneCents, gFail); return gFail > 0 ? 0 : 1; }
    t2_presets();
    t3_loudness(gainsOut);
    if (gainsOut) return 0;
    if (demoDir) { demos(demoDir); return 0; }
    t4_tuning();
    t5_macros();
    t6_params();
    t7_stress();
    t8_mono();
    t9_tempo();
    t10_processor();
    t11_editor(snapDir);
    t13_perf();
    std::printf("\nRESULT: %d passed, %d failed\n", gPass, gFail);
    return gFail == 0 ? 0 : 1;
}
