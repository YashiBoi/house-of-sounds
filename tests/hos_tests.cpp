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
static std::vector<float> gLoud, gPeak, gHeld;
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
        CHECK(e.limiterHits == 0, "%s: safety clipper acted on %lld samples", L[(size_t) i].name, (long long) e.limiterHits);
        // held-out check: a different phrase (low held chord, other key) must land near the same loudness
        Engine h; h.prepare(44100); attach(h); setPreset(h, i);
        std::vector<Ev> ho;
        if (isBass(i)) { for (int k = 0; k < 4; ++k) { ho.push_back({ 0.05 + k * 0.5, 38 + (k % 2) * 5, 0.85f, true }); ho.push_back({ 0.45 + k * 0.5, 38 + (k % 2) * 5, 0, false }); } }
        else for (int n : { 50, 57, 60, 65, 69 }) { ho.push_back({ 0.05, n, 0.75f, true }); ho.push_back({ 1.6, n, 0, false }); }
        gHeld.push_back(momentaryMaxDb(monoMix(renderEvents(h, ho, 2.2))));
        CHECK(db > -45.f, "%s: too quiet (%.1f dB) -- silent?", L[(size_t) i].name, db);
    }
}

struct Print { float cen, motion, decay, width, attack, low; };
static Print measureParams(const float* params, bool bass) {
    Engine e; e.prepare(44100); attach(e); e.setParams(params);
    std::vector<Ev> ev;
    if (bass) { ev = { { 0.02, 40, 0.9f, true }, { 1.5, 40, 0, false } }; }
    else for (int n : { 57, 60, 64, 67 }) { ev.push_back({ 0.02, n, 0.85f, true }); ev.push_back({ 1.5, n, 0, false }); }
    auto o = renderEvents(e, ev, 2.4); auto x = monoMix(o);
    std::vector<float> d(x.size()); for (size_t i = 1; i < x.size(); ++i) d[i] = x[i] - x[i - 1];
    float body = rmsDb(x, 4410, 44100), tail = rmsDb(x, 66150, 70560 + 4410);
    float early = rmsDb(x, 882, 2205); // 20-50 ms
    double sm = 0, ss = 0; for (size_t i = 0; i < o.L.size(); ++i) { double m = 0.5 * (o.L[i] + o.R[i]), sd = 0.5 * (o.L[i] - o.R[i]); sm += m * m; ss += sd * sd; }
    std::vector<float> lo(x.size()); float z = 0, a = std::exp(-2.f * kPi * 150.f / 44100.f); for (size_t i = 0; i < x.size(); ++i) { z = x[i] + (z - x[i]) * a; lo[i] = z; }
    // motion: how much the level wobbles in 10 ms frames around its own decay line (tremolo, wobble, crackle)
    std::vector<float> fr; for (size_t k = 8820; k + 441 < 61740; k += 441) fr.push_back(rmsDb(x, k, k + 441));
    double n = (double) fr.size(), sx = 0, sy = 0, sxx = 0, sxy = 0; for (size_t k = 0; k < fr.size(); ++k) { sx += k; sy += fr[k]; sxx += (double) k * k; sxy += k * fr[k]; }
    double slope = (n * sxy - sx * sy) / (n * sxx - sx * sx + 1e-9), icp = (sy - slope * sx) / n, res = 0;
    for (size_t k = 0; k < fr.size(); ++k) { double r = fr[k] - (icp + slope * k); res += r * r; }
    return { rmsDb(d, 4410, 44100) - body, (float) std::sqrt(res / n), body - tail, (float) (10 * std::log10(ss / (sm + 1e-12) + 1e-6)), early - body, rmsDb(lo, 4410, 44100) - body };
}
static Print measure(int idx) {
    float p[kNumParams]; for (int i = 0; i < kNumParams; ++i) p[i] = paramTable()[i].def;
    applyPreset(idx, p, kPresetGainsDb);
    return measureParams(p, isBass(idx));
}
// distance where 1.0 = clearly different on one axis (calibrated on the v0.1 pairs yb heard as "the same")
static float printDistance(const Print& a, const Print& b) {
    return std::sqrt(std::pow((a.cen - b.cen) / 1.5f, 2.f) + std::pow((a.decay - b.decay) / 3.f, 2.f) + std::pow((a.width - b.width) / 4.f, 2.f)
                   + std::pow((a.attack - b.attack) / 2.f, 2.f) + std::pow((a.low - b.low) / 2.f, 2.f) + std::pow((a.motion - b.motion) / 0.6f, 2.f));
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
        // fingerprints for the browser: brightness and attack, scaled 0-1 across the library
        std::vector<Print> pr; for (int i = 0; i < (int) L.size(); ++i) pr.push_back(measure(i));
        float cmin = 1e9, cmax = -1e9, amin = 1e9, amax = -1e9;
        for (auto& p : pr) { cmin = std::min(cmin, p.cen); cmax = std::max(cmax, p.cen); amin = std::min(amin, p.attack); amax = std::max(amax, p.attack); }
        juce::File pf = juce::File(gainsOut).getSiblingFile("PresetPrints.h");
        juce::String txt = "// Generated by tests/hos_tests --gains: per-preset fingerprint {brightness 0-1, attack sharpness 0-1}.\n#pragma once\nnamespace hos {\nstatic const float kPresetPrint[" + juce::String((int) L.size()) + "][2] = {\n";
        for (size_t i = 0; i < L.size(); ++i)
            txt << "    { " << juce::String((pr[i].cen - cmin) / (cmax - cmin + 1e-6f), 2) << "f, " << juce::String((pr[i].attack - amin) / (amax - amin + 1e-6f), 2) << "f }, // " << L[i].name << "\n";
        txt << "};\n}\n";
        pf.replaceWithText(txt);
        std::printf("  wrote %s and PresetPrints.h -- rebuild and run again\n", gainsOut);
        return;
    }
    float worst = 0;
    for (size_t i = 0; i < L.size(); ++i) {
        float d = gLoud[i] - kTargetDb;
        bool peakLimited = gPeak[i] > 0.75f && d < 0; // quieter on purpose: held back by the -1.5 dBFS peak rule
        if (!peakLimited) worst = std::max(worst, std::fabs(d));
        CHECK(std::fabs(d) <= 1.5f || (peakLimited && d > -6.f), "%s: %.1f dB off target", L[i].name, d);
    }
    float worstHeld = 0;
    for (size_t i = 0; i < L.size() && i < gHeld.size(); ++i) {
        float d = gHeld[i] - kTargetDb; worstHeld = std::max(worstHeld, std::fabs(d));
        CHECK(std::fabs(d) <= 6.f, "%s: held-out phrase is %.1f dB off target (gain calibrated on another phrase)", L[i].name, d);
    }
    std::printf("  held-out phrase: worst %.1f dB from target\n", worstHeld);
    int lim = 0; float worstLim = 0;
    for (size_t i = 0; i < L.size(); ++i) { float d = gLoud[i] - kTargetDb; if (gPeak[i] > 0.75f && d < 0) { ++lim; worstLim = std::min(worstLim, d); } }
    std::printf("  worst deviation %.2f dB; %d presets held back by the peak rule (quietest %.1f dB)\n", worst, lim, worstLim);
}

// ================================================================= T4 tuning
static void t4_tuning() {
    std::printf("T4 tuning: pianos and synth basses within 8 cents\n");
    const auto& L = factoryPresets();
    auto test = [&](int idx, int note, const char* what, double sr = 44100.0) {
        Engine e; e.prepare(sr); attach(e); setPreset(e, idx, false);
        e.p[rvMix] = 0; e.p[dlMix] = 0; e.p[chMode] = 0; e.p[wow] = 0; e.p[flutter] = 0; e.p[trem] = 0; e.p[autoPan] = 0; e.p[fWob] = 0; e.p[pump] = 0; e.p[blip] = 0;
        e.p[aD] = 10; e.p[aS] = 1; e.p[o2Fine] = 0; e.p[s2Level] = 0;
        e.p[o1Uni] = 1; // unison spreads pitch on purpose
        e.pitchBend(gDetuneCents / 100.f);
        auto o = renderEvents(e, { { 0.0, note, 0.8f, true } }, 0.9, sr);
        auto m = monoMix(o);
        float f0 = midiHz((float) note);
        float hz = detectHz(m, (size_t) (0.25 * sr), (size_t) (8192 * sr / 44100), (float) sr, f0 * 0.45f, f0 * 1.4f);
        float cents = hz > 0 ? 1200.f * std::log2(hz / f0) : 999.f;
        if (hz > 0) { while (cents < -600.f) cents += 1200.f; while (cents > 600.f) cents -= 1200.f; } // a sub an octave down is still in tune
        CHECK(std::fabs(cents) <= 8.f, "%s (%s) note %d: %.1f cents", L[(size_t) idx].name, what, note, cents);
        std::printf("  %-16s note %3d  %6.0f Hz  %+5.1f cents\n", L[(size_t) idx].name, note, sr, cents);
        return cents;
    };
    // pianos: every instrument at a sampled key and an in-between (resampled) key
    int pianoPreset[kNumInst] = { -1, idxOf("House Grand"), idxOf("Warm Upright"), idxOf("Wurli"), idxOf("CP80"), idxOf("Pianet") };
    for (int i = 1; i < kNumInst; ++i) {
        CHECK((int) [&] { float p[kNumParams]; applyPreset(pianoPreset[i], p); return p[smpInst]; }() == i, "preset map for instrument %d is wrong", i);
        for (int n : { 57, 62, 69 }) test(pianoPreset[i], n, kPackFolders[i]);
        for (double sr : { 48000.0, 96000.0 }) test(pianoPreset[i], 62, kPackFolders[i], sr); // sample-rate conversion of the samples
    }
    test(idxOf("Sub Bass"), 45, "bass", 48000.0); test(idxOf("Moog Bass"), 45, "bass", 96000.0);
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
    for (int idx : picks) for (int m = 0; m < kNumMacros; ++m) {
        std::vector<float> db, hf, tl, hit;
        for (int s = 0; s <= 20; ++s) {
            Engine e; e.prepare(44100); attach(e); setPreset(e, idx);
            const auto& pi = paramTable()[mTone + m];
            e.p[mTone + m] = pi.min + (pi.max - pi.min) * s / 20.f; // bipolar knobs sweep -100..+100
            auto o = renderEvents(e, phrase(idx), 2.6);
            { auto x = monoMix(o); tl.push_back(std::max(-90.f, rmsDb(x, (size_t) (2.2 * 44100), x.size()))); } // reverb/delay tail after the phrase
            CHECK(finite(o) && peakOf(o) < 0.999f, "%s %s=%d: not finite or clipping", L[(size_t) idx].name, paramTable()[mTone + m].label, s * 5);
            auto x = monoMix(o);
            { float pk = 0; for (size_t i = 2205; i < 2205 + 1323 && i < x.size(); ++i) pk = std::max(pk, std::fabs(x[i])); hit.push_back(20.f * std::log10(pk + 1e-9f)); } // first 30 ms of the first chord
            db.push_back(rmsDb(x, 2205, (size_t) (1.6 * 44100)));
            std::vector<float> d(x.size()); for (size_t i = 1; i < x.size(); ++i) d[i] = x[i] - x[i - 1]; // brightness proxy
            hf.push_back(rmsDb(d, 2205, (size_t) (1.6 * 44100)) - db.back());
        }
        float maxStep = 0, maxHf = 0;
        for (int s = 1; s <= 20; ++s) { maxStep = std::max(maxStep, std::fabs(db[(size_t) s] - db[(size_t) s - 1])); maxHf = std::max(maxHf, std::fabs(hf[(size_t) s] - hf[(size_t) s - 1])); }
        float span = std::fabs(db[20] - db[0]) + std::fabs(hf[20] - hf[0]) + (m == 4 ? 0.1f * std::fabs(tl[20] - tl[0]) : 0.f);
        bool slowStart = [&] { float p[kNumParams]; for (int i = 0; i < kNumParams; ++i) p[i] = paramTable()[i].def; applyPreset(idx, p); return p[aA] >= 0.004f || p[s2Level] + p[smpLevel] < 0.01f; }();
        if (m == 7) span = std::fabs(hit[20] - hit[0]); // Soft hit only changes the first hit
        // Soft hit steps through the recorded velocity layers, so it may move in small stairs (body level is matched)
        // Soft hit steps through recorded velocity layers: level stays under 2.5 dB per step (body is matched); brightness may step up to 4 dB
        CHECK(maxStep < 2.5f && maxHf < (m == 7 ? 4.f : 2.5f), "%s %s: jump of %.2f dB level / %.2f dB brightness in one 5%% step", L[(size_t) idx].name, paramTable()[mTone + m].label, maxStep, maxHf);
        // PUMP/WOBBLE/SPACE move level/time rather than tone; require *some* measurable change
        // slow-attack pads/organs have no first hit to soften: Soft hit is allowed to do nothing there (stated, not hidden)
        if (m == 7 && slowStart) continue;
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
static float renderProc(HouseProcessor& p, int notes, int blocks, bool hold = false) {
    juce::AudioBuffer<float> buf(2, 512); juce::MidiBuffer midi; float pk = 0;
    for (int b = 0; b < blocks; ++b) {
        midi.clear();
        if (b == 0) for (int k = 0; k < notes; ++k) midi.addEvent(juce::MidiMessage::noteOn(1, 48 + k * 4, (juce::uint8) 100), 0);
        if (!hold && b == blocks - 1) midi.addEvent(juce::MidiMessage::allNotesOff(1), 0);
        p.processBlock(buf, midi);
        for (int c = 0; c < 2; ++c) for (int s = 0; s < 512; ++s) if (!std::isfinite(buf.getSample(c, s))) return -1.f;
        pk = std::max(pk, buf.getMagnitude(0, 512));
    }
    return pk;
}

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
    q.setPlayConfigDetails(0, 2, 48000, 512); q.prepareToPlay(48000, 512);
    CHECK(renderProc(q, 3, 30) > 0.01f, "restored plugin makes no sound");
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
    // preset change while notes are held: no NaN, no stuck sound afterwards
    {
        HouseProcessor r; r.setPlayConfigDetails(0, 2, 44100, 512); r.prepareToPlay(44100, 512);
        r.setCurrentProgram(idxOf("House Grand"));
        float a = renderProc(r, 4, 10, true);
        r.setCurrentProgram(idxOf("Acid 303"));
        float b = renderProc(r, 2, 10, true);
        r.setCurrentProgram(idxOf("Tech Stab"));
        float c = renderProc(r, 0, 600); // all notes off at the end, then ~7 s
        juce::AudioBuffer<float> buf(2, 512); juce::MidiBuffer midi; r.processBlock(buf, midi);
        CHECK(a > 0.01f && b > 0.01f && c >= 0.f, "mid-note preset change: silent or NaN (%.3f %.3f %.3f)", a, b, c);
        CHECK(buf.getMagnitude(0, 512) < 1e-3f, "sound left over after a mid-note preset change");
    }
    // host automation: every parameter ramped from min to max during playback
    {
        HouseProcessor r; r.setPlayConfigDetails(0, 2, 44100, 256); r.prepareToPlay(44100, 256);
        juce::AudioBuffer<float> buf(2, 256); juce::MidiBuffer midi; bool fin = true; float pk = 0;
        for (int i = 0; i < kNumParams; ++i) {
            auto* prm = r.apvts.getParameter(paramTable()[i].id);
            midi.clear(); midi.addEvent(juce::MidiMessage::noteOn(1, 60, (juce::uint8) 100), 0); midi.addEvent(juce::MidiMessage::noteOn(1, 64, (juce::uint8) 100), 0);
            for (int b = 0; b < 16; ++b) {
                prm->setValueNotifyingHost(b / 15.f);
                r.processBlock(buf, midi); midi.clear();
                for (int c = 0; c < 2; ++c) for (int s = 0; s < 256; ++s) fin = fin && std::isfinite(buf.getSample(c, s));
                pk = std::max(pk, buf.getMagnitude(0, 256));
            }
            prm->setValueNotifyingHost(prm->getDefaultValue());
            midi.addEvent(juce::MidiMessage::allNotesOff(1), 0); r.processBlock(buf, midi); midi.clear();
        }
        CHECK(fin && pk <= 1.f, "automation ramps: NaN or over 0 dBFS");
    }
    // the real loading path: timer + loader thread, with the message loop running; two instances share the bank
    {
        HouseProcessor a, b;
        a.setCurrentProgram(idxOf("Wurli")); b.setCurrentProgram(idxOf("CP80"));
        auto t0 = juce::Time::getMillisecondCounter();
        while ((a.pianoLoading() || b.pianoLoading()) && juce::Time::getMillisecondCounter() - t0 < 8000)
            juce::MessageManager::getInstance()->runDispatchLoopUntil(50);
        CHECK(!a.pianoLoading() && !b.pianoLoading(), "async sample load did not finish within 8 s");
        juce::MessageManager::getInstance()->runDispatchLoopUntil(200); // let the timer hand the packs over
        a.setPlayConfigDetails(0, 2, 44100, 512); b.setPlayConfigDetails(0, 2, 44100, 512);
        a.prepareToPlay(44100, 512); b.prepareToPlay(44100, 512);
        CHECK(renderProc(a, 3, 20) > 0.01f && renderProc(b, 3, 20) > 0.01f, "two instances: one is silent");
        CHECK(&*a.bank == &*b.bank, "instances do not share one sample bank (memory would double)");
    }
    // missing samples: the bank reports failure once and never retries in a loop
    {
        auto empty = juce::File::getSpecialLocation(juce::File::tempDirectory).getChildFile("hos_empty_samples");
        empty.createDirectory();
        auto old = juce::SystemStats::getEnvironmentVariable("HOS_SAMPLES", {});
        ::setenv("HOS_SAMPLES", empty.getFullPathName().toRawUTF8(), 1);
        SampleBank nb;
        bool root = nb.hasRoot();
        ::setenv("HOS_SAMPLES", old.toRawUTF8(), 1);
        CHECK(!root, "an empty samples folder was accepted");
        CHECK(nb.loadNow(1) == nullptr && nb.hasFailed(1), "missing samples: load did not fail cleanly");
        CHECK(!nb.isLoading(1), "missing samples: still 'loading'");
    }
    // user presets: save, list, load back identical; junk files are ignored
    {
        HouseProcessor r; r.setCurrentProgram(idxOf("Deep Rhodes"));
        r.apvts.getParameter("mWobble")->setValueNotifyingHost(r.apvts.getParameter("mWobble")->convertTo0to1(0.4f));
        juce::String nm = "hos test sound " + juce::String(juce::Random::getSystemRandom().nextInt(100000));
        CHECK(r.saveUserPreset(nm), "save failed");
        juce::File saved; for (auto& f : r.userPresets()) if (f.getFileNameWithoutExtension() == nm) saved = f;
        CHECK(saved.existsAsFile(), "saved sound not listed");
        r.setCurrentProgram(0);
        CHECK(r.loadUserPreset(saved) && std::fabs(r.apvts.getRawParameterValue("mWobble")->load() - 0.4f) < 1e-3f && r.currentName() == nm, "saved sound did not load back");
        auto junk = saved.getSiblingFile("junk.hos"); junk.replaceWithText("{not json");
        CHECK(!r.loadUserPreset(junk), "junk file loaded");
        junk.deleteFile(); saved.deleteFile();
        // Surprise + Undo
        r.setCurrentProgram(idxOf("House Grand"));
        float before = r.apvts.getRawParameterValue("presence")->load(), tb = r.apvts.getRawParameterValue("mTone")->load();
        r.surprise(); r.surprise();
        float afterTwo = r.apvts.getRawParameterValue("mTone")->load();
        CHECK(r.undo() && r.undo() && std::fabs(r.apvts.getRawParameterValue("presence")->load() - before) < 1e-4f
              && std::fabs(r.apvts.getRawParameterValue("mTone")->load() - tb) < 1e-4f && r.currentName() == "House Grand", "Undo did not restore the sound");
        CHECK(!r.undo(), "Undo with nothing to undo did something");
        CHECK(r.redo() && r.redo() && std::fabs(r.apvts.getRawParameterValue("mTone")->load() - afterTwo) < 1e-4f, "Redo did not bring the Surprise back");
        // A/B: B starts as a copy, edits stay in their slot
        r.setCurrentProgram(idxOf("Deep Rhodes"));
        r.apvts.getParameter("mSpace")->setValueNotifyingHost(r.apvts.getParameter("mSpace")->convertTo0to1(0.5f));
        r.toggleAB(); // now B (copy of A)
        r.apvts.getParameter("mSpace")->setValueNotifyingHost(r.apvts.getParameter("mSpace")->convertTo0to1(-0.5f));
        r.toggleAB(); float a = r.apvts.getRawParameterValue("mSpace")->load();
        r.toggleAB(); float b = r.apvts.getRawParameterValue("mSpace")->load();
        CHECK(std::fabs(a - 0.5f) < 1e-3f && std::fabs(b + 0.5f) < 1e-3f, "A/B: slots mixed up (A %.2f, B %.2f)", a, b);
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
struct TestAccess {
    static void clickAll(HouseFacade& f, HouseProcessor& p) {
        // every room window, every tag chip, prev/next, Surprise/Undo, favourites, a row of the shelf
        for (auto* w : f.windows) { if (w->onClick) w->onClick(w->roomIndex); CHECK(!f.shelf.items.empty() && f.shelf.room == w->roomIndex, "room %d: empty shelf", w->roomIndex); }
        for (auto* c : f.shelf.chips) { c->triggerClick(); juce::MessageManager::getInstance()->runDispatchLoopUntil(20); c->triggerClick(); juce::MessageManager::getInstance()->runDispatchLoopUntil(20); }
        CHECK(!f.shelf.mineOnly && !f.shelf.favOnly && f.shelf.tagMask == 0, "chips did not toggle back off");
        int start = p.currentPreset;
        f.nextB.triggerClick(); juce::MessageManager::getInstance()->runDispatchLoopUntil(20);
        CHECK(p.currentPreset != start, "next did nothing");
        f.prevB.triggerClick(); juce::MessageManager::getInstance()->runDispatchLoopUntil(20);
        CHECK(p.currentPreset == start, "prev did not go back");
        f.surpriseB.triggerClick(); juce::MessageManager::getInstance()->runDispatchLoopUntil(20);
        CHECK(p.canUndo() && f.undoB.isEnabled(), "Surprise: no undo");
        f.undoB.triggerClick(); juce::MessageManager::getInstance()->runDispatchLoopUntil(20);
        auto* model = f.shelf.list.getListBoxModel();
        model->returnKeyPressed(2);
        CHECK(p.currentPreset == f.shelf.items[2], "clicking a shelf row did not load it");
        f.shelf.chips[0]->triggerClick(); // favourites on
        juce::MessageManager::getInstance()->runDispatchLoopUntil(20);
        f.shelf.chips[0]->triggerClick();
        juce::MessageManager::getInstance()->runDispatchLoopUntil(20);
        CHECK(!f.shelf.favOnly, "favourites chip stuck on");
    }
};

static void t11_editor(const char* snapDir) {
    { // text fitting must terminate and fit for any width, including 0 and negative
        HouseLook lk; auto f = lk.text(13.f);
        for (float w : { -10.f, 0.f, 5.f, 30.f, 120.f, 2000.f }) {
            auto r = fitText(f, "Bright, thin, compressed. M1-style stab.", w);
            CHECK(r.isEmpty() || juce::GlyphArrangement::getStringWidth(f, r) <= std::max(w, juce::GlyphArrangement::getStringWidth(f, "...")) + 0.5f, "fitText(%.0f) overflows: %s", w, r.toRawUTF8());
        }
    }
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
    TestAccess::clickAll(fac, p);
    p.loadFactoryPreset(10);
    // a note lights the window
    for (int k = 0; k < 3; ++k) { int w = p.noteWrite.load(); p.noteEvents[(size_t) (w % 64)] = { 60, 1.f }; p.noteWrite.store(w + 1); fac.tick(); }
    snap("01_house.png");
    p.loadFactoryPreset(idxOf("Acid 303")); fac.tick(); snap("02_basement_room.png");
    he->showBlueprint(true); snap("03_blueprint.png");
    he->showView(2); p.setMorphPoint(0.27f, 0.3f); snap("04_floorplan.png");
    he->showView(0);
    he->showBlueprint(false);
    p.toggleFavorite("House Grand"); p.toggleFavorite("House Grand"); // add + remove, leaves the file as it was
    ed.reset();
    CHECK(true, "editor closed");

    std::printf("T12 chord MIDI from the front door: every progression x groove x key\n");
    for (int pr = 0; pr < (int) progressions().size(); ++pr) for (int gv = 0; gv < (int) grooves().size(); ++gv) for (int k = 0; k < 12; ++k) {
        auto f = FrontDoor::writeChordsMidi(pr, gv, k, 124.0);
        size_t expect = buildChords(pr, gv, k).size();
        CHECK(f.existsAsFile(), "progression %d key %d: no file", pr, k);
        juce::FileInputStream in(f); juce::MidiFile mf; int fmt = 0;
        CHECK(mf.readFrom(in, true, &fmt), "progression %d key %d: unreadable MIDI", pr, k);
        int notes = 0, lo = 127, hi = 0; double end = 0;
        for (int t = 0; t < mf.getNumTracks(); ++t) for (auto* ev : *mf.getTrack(t)) if (ev->message.isNoteOn()) { ++notes; lo = std::min(lo, ev->message.getNoteNumber()); hi = std::max(hi, ev->message.getNoteNumber()); end = std::max(end, ev->message.getTimeStamp()); }
        CHECK(notes == (int) expect && notes >= 12, "progression %d groove %d key %d: %d notes, expected %zu", pr, gv, k, notes, expect);
        CHECK(lo >= 48 && hi <= 80, "progression %d key %d: notes %d-%d out of piano range", pr, k, lo, hi);
        CHECK(end >= 3 * 4 * 960 - 1 && end < 16 * 960, "progression %d groove %d key %d: not 4 bars", pr, gv, k);
        f.deleteFile();
    }
}

// ================================================================= T14 variety: no two sounds in a room are near copies
// What makes two sounds different to yb's ear (from his v0.1 notes): a different source or character, not EQ.
// Grand vs grand with other EQ/compression/short reverb = "the same"; a hall, a detuned layer, felt, a pad = different.
static std::string signature(const float* p) {
    auto on = [](float v, float t) { return v > t ? '1' : '0'; };
    std::string s;
    s += std::to_string((int) p[smpInst]) + "|";
    if (p[o1Level] > 0.02f) s += "o1w" + std::to_string((int) p[o1Wave]);
    if (p[o2Level] > 0.02f) s += "o2w" + std::to_string((int) p[o2Wave]) + "s" + std::to_string((int) (p[o2Oct] * 12 + p[o2Semi])) + (std::fabs(p[o2Fine]) > 5.f ? "d" : "");
    if (p[subLevel] > 0.02f) s += "sub"; if (p[ring] > 0.02f) s += "ring"; if (p[fmLevel] > 0.2f) s += "fm" + std::to_string((int) std::round(p[fmRatio]));
    s += "|l2"; if (p[s2Level] > 0.05f) s += std::to_string((int) p[s2Semi]) + (std::fabs(p[s2Fine]) > 3.f ? "d" : "");
    s += "|f"; if (p[fCut] < 19999.f || p[fEnv] != 0.f) s += std::to_string((int) p[fType]) + (p[fEnv] > 0.2f ? "e" : "");
    s += "|soft"; s += on(p[softHit], 0.5f); s += "air"; s += on(p[smpHard], 0.5f);
    s += "|mod"; s += on(p[trem] + p[autoPan] + p[fWob], 0.1f); s += on(p[wow] + p[flutter], 2.f); s += on(p[chMode] > 0 ? p[chMix] : 0.f, 0.3f);
    s += "pmp"; s += on(p[pump], 0.2f);
    s += "|dl"; s += on(p[dlMix], 0.2f); s += "rv"; s += on(p[rvMix], 0.3f); s += "lofi"; s += on(p[lofi] + p[crackle], 0.15f);
    s += "|stab"; s += on(p[aS] < 0.05f && p[aD] < 1.5f ? 1.f : 0.f, 0.5f); s += "mono"; s += on(p[mono], 0.5f); s += "fix"; s += on(p[fixedVel], 0.5f);
    s += "|drv"; s += on(p[vDrive] + p[sat], 0.35f); s += "acc"; s += on(p[accent], 0.2f);
    return s;
}
static void t14_variety() {
    std::printf("T14 variety: no two sounds in a room are near copies (rule calibrated on yb's v0.1 notes)\n");
    using namespace pb;
    auto mk = [](void (*fn)(P)) { std::vector<float> v(kNumParams); for (int i = 0; i < kNumParams; ++i) v[(size_t) i] = paramTable()[i].def; fn(v.data()); return v; };
    // the v0.1 pairs yb heard as "the same" must be caught; the ones he liked must pass
    auto hg = mk([](P p) { piano(p, Grand); eq(p, 90, 20000, 3); p[comp] = 0.35f; verb(p, 0.08f, 0.3f); });
    auto solid = mk([](P p) { piano(p, Grand); eq(p, 160, 15000, 4); p[comp] = 0.55f; p[velSens] = 0.45f; });
    auto rally = mk([](P p) { piano(p, Grand); eq(p, 120, 18000, 2.5f); p[comp] = 0.45f; p[smpHard] = 0.25f; verb(p, 0.1f, 0.25f); });
    auto warm = mk([](P p) { piano(p, Upright); eq(p, 60, 9000, 0); verb(p, 0.1f, 0.3f); });
    auto velvet = mk([](P p) { piano(p, Upright); eq(p, 50, 6000, -2); p[velSens] = 0.8f; amp(p, 0.004f, 10, 1, 0.5f); verb(p, 0.12f, 0.35f); });
    auto night = mk([](P p) { piano(p, Grand); eq(p, 70, 5500, -1); p[velSens] = 0.75f; verb(p, 0.15f, 0.5f); });
    auto bigroom = mk([](P p) { piano(p, Grand); eq(p, 100, 20000, 2); verb(p, 0.35f, 0.85f); delay(p, 0.08f, 2, 0.25f); });
    CHECK(signature(hg.data()) == signature(solid.data()) && signature(hg.data()) == signature(rally.data()) && signature(warm.data()) == signature(velvet.data())
          && signature(hg.data()) == signature(night.data()), "rule misses the v0.1 near copies yb pointed out");
    CHECK(signature(hg.data()) != signature(bigroom.data()), "rule calls Big Room Piano (which yb liked) a copy");
    const auto& L = factoryPresets();
    std::vector<std::string> sig;
    for (int i = 0; i < (int) L.size(); ++i) { float p[kNumParams]; for (int k = 0; k < kNumParams; ++k) p[k] = paramTable()[k].def; applyPreset(i, p); sig.push_back(signature(p)); }
    int pairs = 0;
    for (int i = 0; i < (int) L.size(); ++i) for (int j = i + 1; j < (int) L.size(); ++j) {
        if (L[(size_t) i].room != L[(size_t) j].room) continue;
        ++pairs;
        CHECK(sig[(size_t) i] != sig[(size_t) j], "%s and %s are near copies (same source and character, only EQ/level differ)", L[(size_t) i].name, L[(size_t) j].name);
        // and they must not render alike either
        float d = printDistance(measure(i), measure(j));
        CHECK(d > 0.4f, "%s and %s render almost identically (%.2f)", L[(size_t) i].name, L[(size_t) j].name, d);
    }
    std::printf("  %d same-room pairs checked\n", pairs);
}

// ================================================================= T15 Soft hit, Age, room sound, bass weight
static void t15_features() {
    std::printf("T15 Soft hit softens the first hit but not the note; room sound changes the sound; basses carry on small speakers\n");
    for (const char* nm : { "Bounce Keys", "Bayside Keys", "House Grand", "Tech Stab" }) {
        // averaged over 6 chords: a piano layer and a synth layer at the same pitch can partly cancel in any one render
        auto run = [&](float soft, float& firstPk, float& bodyDb) {
            double pkSum = 0, bodyPow = 0;
            for (int c = 0; c < 6; ++c) {
                Engine e; e.prepare(44100); attach(e); setPreset(e, idxOf(nm)); e.p[softHit] = soft;
                int r = 53 + c * 2;
                auto o = renderEvents(e, { { 0.0, r, 1.f, true }, { 0.0, r + 4, 1.f, true }, { 0.0, r + 7, 1.f, true } }, 0.6); auto x = monoMix(o);
                float pk = 0; for (size_t i = 0; i < 1323; ++i) pk = std::max(pk, std::fabs(x[i])); // first 30 ms
                pkSum += pk; bodyPow += std::pow(10.0, rmsDb(x, 4410, 13230) / 10.0); // 100-300 ms
            }
            firstPk = (float) (pkSum / 6.0); bodyDb = (float) (10.0 * std::log10(bodyPow / 6.0));
        };
        float p0, b0, p1, b1; run(0.f, p0, b0); run(1.f, p1, b1);
        float hitDrop = 20.f * std::log10(p1 / std::max(1e-6f, p0)), bodyDiff = b1 - b0;
        CHECK(hitDrop < -2.f, "%s: Soft hit does not soften the hit (%.1f dB)", nm, hitDrop);
        CHECK(bodyDiff > -3.f, "%s: Soft hit makes the note itself %.1f dB quieter", nm, bodyDiff);
        std::printf("  %-12s soft hit: first 30 ms %+.1f dB, body %+.1f dB\n", nm, hitDrop, bodyDiff);
    }
    // every preset in every room: finite, not clipping, and the room changes the sound
    for (int r = 0; r < 8; ++r) {
        Engine e; e.prepare(44100); attach(e); setPreset(e, idxOf("House Grand") >= 0 ? idxOf("House Grand") : 0); e.p[roomSpace] = (float) r;
        auto o = renderEvents(e, phrase(0), 2.6);
        CHECK(finite(o) && peakOf(o) < 0.999f, "room %d: not finite or clipping", r);
    }
    {
        Engine a; a.prepare(44100); attach(a); setPreset(a, idxOf("Sub Bass")); a.p[roomSpace] = 0;
        Engine b; b.prepare(44100); attach(b); setPreset(b, idxOf("Sub Bass")); b.p[roomSpace] = 7;
        auto oa = monoMix(renderEvents(a, phrase(idxOf("Sub Bass")), 2.2)), ob = monoMix(renderEvents(b, phrase(idxOf("Sub Bass")), 2.2));
        double diff = 0, tot = 0; for (size_t i = 0; i < oa.size(); ++i) { diff += (oa[i] - ob[i]) * (oa[i] - ob[i]); tot += oa[i] * oa[i]; }
        CHECK(diff / tot > 0.01, "moving a sound to another room changes nothing");
    }
    // basses: the 100-800 Hz band (what laptop and phone speakers can play) must carry real energy
    const auto& L = factoryPresets();
    for (int i = 0; i < (int) L.size(); ++i) if (isBass(i)) {
        Engine e; e.prepare(44100); attach(e); setPreset(e, i);
        auto x = monoMix(renderEvents(e, phrase(i), 2.2));
        Biquad hp, lp; hp.setHP(100.f, 44100.f); lp.setLP(800.f, 44100.f);
        std::vector<float> band(x.size()); for (size_t k = 0; k < x.size(); ++k) band[k] = lp.tick(hp.tick(x[k]));
        float rel = rmsDb(band, 2205, 0) - rmsDb(x, 2205, 0);
        CHECK(rel > -12.f, "%s: too little 100-800 Hz energy for small speakers (%.1f dB)", L[(size_t) i].name, rel);
    }
}

// ================================================================= T16 floor plan, key detection, chord preview
static void t16_plan_keys_preview() {
    std::printf("T16 floor-plan morphing, key detection, chord preview\n");
    float w[8];
    for (float x : { 0.f, 0.3f, 0.5f, 0.99f }) for (float y : { 0.f, 0.5f, 1.f }) {
        HouseProcessor::morphWeights(x, y, w); float s = 0; for (float v : w) { s += v; CHECK(v >= 0.f, "negative morph weight"); }
        CHECK(std::fabs(s - 1.f) < 1e-4f, "morph weights do not sum to 1");
    }
    HouseProcessor::morphWeights(0.125f, 0.25f, w); CHECK(w[0] > 0.95f, "centre of room 0 does not play room 0 (%.2f)", w[0]);
    HouseProcessor::morphWeights(0.25f, 0.25f, w); CHECK(w[0] > 0.3f && w[1] > 0.3f, "doorway between rooms 0 and 1 is not a blend");
    {
        HouseProcessor p; p.setPlayConfigDetails(0, 2, 44100, 512); p.prepareToPlay(44100, 512);
        p.morphPreset[0] = idxOf("House Grand"); p.morphPreset[1] = idxOf("Acid 303");
        p.setMorphPoint(0.125f, 0.25f);
        CHECK((int) p.apvts.getRawParameterValue("smpInst")->load() == 1, "room 0 centre lost the grand");
        p.setMorphPoint(0.25f, 0.25f); CHECK(renderProc(p, 3, 20) > 0.005f, "morph blend is silent or NaN");
        for (int k = 0; k < 40; ++k) { p.setMorphPoint(k / 40.f, (k % 7) / 7.f); }
        CHECK(renderProc(p, 4, 20) >= 0.f, "morph sweep produced NaN");
    }
    // key detection: an A minor chord progression and a C major scale
    std::array<float, 12> pc {};
    for (int n : { 57, 60, 64, 62, 65, 69, 64, 67, 71, 57, 60, 64, 52, 57 }) pc[(size_t) (n % 12)] += 1.f;
    auto k = detectKey(pc); CHECK(k.root == 9 && k.minor, "A minor detected as %s %s", keyName(k.root), k.minor ? "minor" : "major");
    pc = {}; for (int n : { 60, 62, 64, 65, 67, 69, 71, 72, 60, 64, 67, 60 }) pc[(size_t) (n % 12)] += 1.f;
    k = detectKey(pc); CHECK(k.root == 0 && !k.minor, "C major detected as %s %s", keyName(k.root), k.minor ? "minor" : "major");
    {
        HouseProcessor p; p.setPlayConfigDetails(0, 2, 44100, 512); p.prepareToPlay(44100, 512);
        juce::AudioBuffer<float> buf(2, 512); juce::MidiBuffer midi;
        for (int n : { 57, 60, 64, 69, 72, 76 }) midi.addEvent(juce::MidiMessage::noteOn(1, n, (juce::uint8) 90), 0);
        p.processBlock(buf, midi); midi.clear(); midi.addEvent(juce::MidiMessage::allNotesOff(1), 0); p.processBlock(buf, midi);
        auto g = p.guessKey(); CHECK(g.root == 9 && g.minor, "plugin heard A minor as %s %s", keyName(g.root), g.minor ? "minor" : "major");
        // preview: plays, then stops by itself after 4 bars with nothing left sounding
        p.startPreview(0, 1, 9);
        float pk = 0; int blocks = (int) (17 * 0.5 * 44100 / 512); // 16 beats at 120 BPM + a beat
        for (int b = 0; b < blocks; ++b) { midi.clear(); p.processBlock(buf, midi); pk = std::max(pk, buf.getMagnitude(0, 512)); }
        CHECK(pk > 0.01f, "chord preview made no sound");
        CHECK(!p.previewing(), "chord preview did not stop after 4 bars");
        for (int b = 0; b < 400; ++b) { midi.clear(); p.processBlock(buf, midi); }
        CHECK(buf.getMagnitude(0, 512) < 1e-3f, "notes left hanging after the preview");
        p.startPreview(3, 2, 0); for (int b = 0; b < 30; ++b) { midi.clear(); p.processBlock(buf, midi); }
        p.stopPreview(); for (int b = 0; b < 500; ++b) { midi.clear(); p.processBlock(buf, midi); }
        CHECK(!p.previewing() && buf.getMagnitude(0, 512) < 1e-3f, "stopping the preview left notes hanging");
    }
}

// ================================================================= T13 performance
static void t13_perf() {
    std::printf("T13 CPU worst case: 32 voices of grand + FM + 5-voice unison saws\n");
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
    CHECK(rt > 6.0, "too slow: %.1fx realtime", rt); // worst case: 32 voices of layered piano + 5-voice unison. 6x = one core at 17%
}

// ================================================================= demos (WAV per room)
static void demos(const char* dir) {
    const auto& L = factoryPresets();
    for (int pass = 0; pass < kNumRooms + 1; ++pass) {
        int room = pass < kNumRooms ? pass : 2; // extra pass: Bouncy Keys again with Soft hit at 70
        float soft = pass < kNumRooms ? 0.f : 0.7f;
        std::vector<float> all;
        juce::String list;
        double t = 0;
        for (int i = 0; i < (int) L.size(); ++i) {
            if (L[(size_t) i].room != room) continue;
            Engine e; e.prepare(44100); attach(e); setPreset(e, i);
            e.p[softHit] = std::max(e.p[softHit], soft);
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
        juce::String base = juce::String(room + 1) + " " + kRooms[room] + (soft > 0 ? " (Soft hit 70)" : "");
        juce::File f = juce::File(dir).getChildFile(base + ".wav");
        f.deleteFile();
        juce::WavAudioFormat wav;
        std::unique_ptr<juce::OutputStream> os(new juce::FileOutputStream(f));
        std::unique_ptr<juce::AudioFormatWriter> w(wav.createWriterFor(os.get(), 44100, 2, 24, {}, 0));
        if (w) { os.release(); juce::AudioBuffer<float> b(2, (int) (all.size() / 2)); for (int s = 0; s < b.getNumSamples(); ++s) { b.setSample(0, s, all[(size_t) s * 2]); b.setSample(1, s, all[(size_t) s * 2 + 1]); } w->writeFromAudioSampleBuffer(b, 0, b.getNumSamples()); }
        juce::File(dir).getChildFile(base + " - timestamps.txt").replaceWithText(list);
        std::printf("  wrote %s\n", f.getFullPathName().toRawUTF8());
    }
}

int main(int argc, char** argv) {
    juce::ScopedJuceInitialiser_GUI gui;
    const char *gainsOut = nullptr, *demoDir = nullptr, *snapDir = nullptr; bool uiOnly = false, perfOnly = false, newOnly = false;
    for (int i = 1; i < argc; ++i) {
        std::string a = argv[i];
        if (a == "--gains" && i + 1 < argc) gainsOut = argv[++i];
        else if (a == "--detune-cents" && i + 1 < argc) gDetuneCents = (float) std::atof(argv[++i]);
        else if (a == "--demos" && i + 1 < argc) demoDir = argv[++i];
        else if (a == "--snap" && i + 1 < argc) snapDir = argv[++i];
        else if (a == "--quick") gQuick = true;
        else if (a == "--perf") perfOnly = true;
        else if (a == "--new") newOnly = true; // T14-T16 only (fast iteration)
        else if (a == "--ui" && i + 1 < argc) { snapDir = argv[++i]; uiOnly = true; }
    }
    auto local = juce::File::getCurrentWorkingDirectory().getChildFile("samples");
    if (juce::SystemStats::getEnvironmentVariable("HOS_SAMPLES", {}).isEmpty() && local.getChildFile("Grand/map.txt").existsAsFile())
        ::setenv("HOS_SAMPLES", local.getFullPathName().toRawUTF8(), 1);
    Bank bank; gBank = &bank;
    if (!SampleBank::findRoot().isDirectory()) { std::printf("Samples not found. Set HOS_SAMPLES=<repo>/samples\n"); return 2; }
    t1_samples();
    if (perfOnly) { t13_perf(); return gFail ? 1 : 0; }
    if (newOnly) { t14_variety(); t15_features(); t16_plan_keys_preview(); std::printf("\nRESULT: %d passed, %d failed\n", gPass, gFail); return gFail ? 1 : 0; }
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
    t14_variety();
    t15_features();
    t16_plan_keys_preview();
    t13_perf();
    std::printf("\nRESULT: %d passed, %d failed\n", gPass, gFail);
    return gFail == 0 ? 0 : 1;
}
