// House of Sounds -- engine (plain C++17, no JUCE), so it can be built and tested anywhere.
// Voices mix a sampled piano layer and a synth layer. Distortion is per voice, before voices are mixed,
// so chords stay clean; bus saturation is off unless a preset or the DRIVE/WARMTH macro asks for it.
#pragma once
#include "Params.h"
#include <atomic>
#include <cmath>
#include <cstdint>
#include <cstring>
#include <vector>
#include <array>
#include <algorithm>

namespace hos {

constexpr float kPi = 3.14159265358979f;
constexpr float kTwoPi = 6.28318530717958f;
constexpr int kMaxVoices = 32;
constexpr int kCtl = 16; // control-rate block
constexpr int kNumInst = 6; // 0 = off
static const int kSmoothed[] = { smpLevel, s2Level, o1Level, o2Level, subLevel, ring, fmLevel, noiseLvl, width, gain, volume };

inline float clampf(float x, float a, float b) { return x < a ? a : (x > b ? b : x); }
inline float lerpf(float a, float b, float t) { return a + (b - a) * t; }
inline float midiHz(float n) { return 440.f * std::exp2((n - 69.f) / 12.f); }
inline float dbLin(float db) { return std::pow(10.f, db / 20.f); }
// Pade tanh approximation (error < 2% over the range used), much cheaper than std::tanh per sample.
inline float ftanh(float x) { x = x < -3.f ? -3.f : (x > 3.f ? 3.f : x); return x * (27.f + x * x) / (27.f + 9.f * x * x); }

// ---- sample data (filled by the loader, read-only for the engine) ---------------------------
struct SampleRegion {
    int lokey = 0, hikey = 127, lovel = 1, hivel = 127, root = 60;
    float tune = 0, gain = 1, rms = 0.1f; // tune in cents, gain linear, rms of the first 0.3 s (Soft Hit level match)
    const int16_t* data = nullptr; int len = 0; double rate = 44100.0;
};
struct SamplePack {
    std::vector<SampleRegion> regions;
    std::vector<std::vector<int16_t>> pcm; // owns the audio
    const SampleRegion* find(int key, int vel) const {
        const SampleRegion* best = nullptr; int bestD = 1 << 30;
        for (auto& r : regions) {
            if (vel < r.lovel || vel > r.hivel) continue;
            if (key >= r.lokey && key <= r.hikey) return &r;
            int d = key < r.lokey ? r.lokey - key : key - r.hikey; // outside every range: nearest region
            if (d < bestD) { bestD = d; best = &r; }
        }
        return best;
    }
};

// Sine lookup (4096 points, linear interpolation): ~-100 dB error, far cheaper than std::sin per sample.
inline float fsin(float ph01) {
    static const std::vector<float> tab = [] { std::vector<float> t(4097); for (int i = 0; i <= 4096; ++i) t[(size_t) i] = std::sin(kTwoPi * i / 4096.f); return t; }();
    float x = ph01 - std::floor(ph01); float f = x * 4096.f; int i = (int) f; if (i > 4095) i = 4095;
    return tab[(size_t) i] + (tab[(size_t) i + 1] - tab[(size_t) i]) * (f - i);
}

struct Rng {
    uint32_t s = 0x12345678u;
    explicit Rng(uint32_t seed = 1) : s(seed ? seed : 1) {}
    uint32_t next() { s ^= s << 13; s ^= s >> 17; s ^= s << 5; return s; }
    float uni() { return (next() >> 8) * (1.0f / 16777216.0f); }
    float bip() { return uni() * 2.f - 1.f; }
};

inline float polyBlep(float t, float dt) {
    if (t < dt) { t /= dt; return t + t - t * t - 1.f; }
    if (t > 1.f - dt) { t = (t - 1.f) / dt; return t * t + t + t + 1.f; }
    return 0.f;
}

// First-order antiderivative anti-aliased tanh.
struct AdaaTanh {
    float x1 = 0.f;
    static float F(float x) { float a = std::fabs(x); return a > 12.f ? a - 0.6931472f : std::log(std::cosh(x)); }
    float process(float x) {
        float d = x - x1, y;
        if (std::fabs(d) < 1e-4f) y = std::tanh(0.5f * (x + x1));
        else y = (F(x) - F(x1)) / d;
        x1 = x;
        return y;
    }
};

// Zero-delay-feedback state-variable filter (Zavalishin / Simper).
struct Svf {
    float ic1 = 0, ic2 = 0, k = 1, a1 = 0, a2 = 0, a3 = 0;
    void set(float fc, float sr, float q) {
        fc = clampf(fc, 10.f, sr * 0.45f);
        float g = std::tan(kPi * fc / sr); k = 1.f / q;
        a1 = 1.f / (1.f + g * (g + k)); a2 = g * a1; a3 = g * a2;
    }
    void reset() { ic1 = ic2 = 0; }
    inline void tick(float v0, float& lp, float& bp, float& hp) {
        float v3 = v0 - ic2;
        float v1 = a1 * ic1 + a2 * v3;
        float v2 = ic2 + a2 * ic1 + a3 * v3;
        ic1 = 2.f * v1 - ic1; ic2 = 2.f * v2 - ic2;
        lp = v2; bp = v1; hp = v0 - k * v1 - v2;
    }
};

struct Biquad {
    float b0 = 1, b1 = 0, b2 = 0, a1 = 0, a2 = 0, z1 = 0, z2 = 0;
    void setLP(float fc, float sr, float q = 0.7071f) {
        float w = kTwoPi * clampf(fc, 10.f, sr * 0.49f) / sr, c = std::cos(w), al = std::sin(w) / (2.f * q), n = 1.f / (1.f + al);
        b0 = (1.f - c) * 0.5f * n; b1 = (1.f - c) * n; b2 = b0; a1 = -2.f * c * n; a2 = (1.f - al) * n;
    }
    void setHP(float fc, float sr, float q = 0.7071f) {
        float w = kTwoPi * clampf(fc, 10.f, sr * 0.49f) / sr, c = std::cos(w), al = std::sin(w) / (2.f * q), n = 1.f / (1.f + al);
        b0 = (1.f + c) * 0.5f * n; b1 = -(1.f + c) * n; b2 = b0; a1 = -2.f * c * n; a2 = (1.f - al) * n;
    }
    // RBJ peaking / shelving
    void setPeak(float fc, float sr, float q, float db) {
        float A = std::pow(10.f, db / 40.f), w = kTwoPi * clampf(fc, 10.f, sr * 0.49f) / sr, al = std::sin(w) / (2.f * q), c = std::cos(w);
        float n = 1.f / (1.f + al / A);
        b0 = (1.f + al * A) * n; b1 = -2.f * c * n; b2 = (1.f - al * A) * n; a1 = b1; a2 = (1.f - al / A) * n;
    }
    void setLowShelf(float fc, float sr, float db) {
        float A = std::pow(10.f, db / 40.f), w = kTwoPi * clampf(fc, 10.f, sr * 0.49f) / sr, c = std::cos(w), s = std::sin(w);
        float al = s / 2.f * std::sqrt(2.f), sa = 2.f * std::sqrt(A) * al;
        float n = 1.f / ((A + 1) + (A - 1) * c + sa);
        b0 = A * ((A + 1) - (A - 1) * c + sa) * n; b1 = 2 * A * ((A - 1) - (A + 1) * c) * n; b2 = A * ((A + 1) - (A - 1) * c - sa) * n;
        a1 = -2 * ((A - 1) + (A + 1) * c) * n; a2 = ((A + 1) + (A - 1) * c - sa) * n;
    }
    void setHighShelf(float fc, float sr, float db) {
        float A = std::pow(10.f, db / 40.f), w = kTwoPi * clampf(fc, 10.f, sr * 0.49f) / sr, c = std::cos(w), s = std::sin(w);
        float al = s / 2.f * std::sqrt(2.f), sa = 2.f * std::sqrt(A) * al;
        float n = 1.f / ((A + 1) - (A - 1) * c + sa);
        b0 = A * ((A + 1) + (A - 1) * c + sa) * n; b1 = -2 * A * ((A - 1) + (A + 1) * c) * n; b2 = A * ((A + 1) + (A - 1) * c - sa) * n;
        a1 = 2 * ((A - 1) - (A + 1) * c) * n; a2 = ((A + 1) - (A - 1) * c - sa) * n;
    }
    inline float tick(float x) { float y = b0 * x + z1; z1 = b1 * x - a1 * y + z2; z2 = b2 * x - a2 * y; return y; }
    void reset() { z1 = z2 = 0; }
};

struct Adsr {
    enum St { Idle, A, D, S, R } st = Idle;
    float v = 0, aInc = 1, dC = 0, sL = 1, rC = 0;
    void set(float a, float d, float s, float r, float sr) {
        aInc = 1.f / std::max(1.f, a * sr);
        dC = std::exp(-1.f / std::max(1.f, d * sr * 0.25f));
        rC = std::exp(-1.f / std::max(1.f, r * sr * 0.25f));
        sL = s;
    }
    void on(bool retrigger) { if (retrigger || st == Idle || st == R) st = A; }
    void off() { if (st != Idle) st = R; }
    void kill() { st = Idle; v = 0; }
    inline float tick() {
        switch (st) {
            case A: v += aInc; if (v >= 1.f) { v = 1.f; st = D; } break;
            case D: v = sL + (v - sL) * dC; if (std::fabs(v - sL) < 1e-4f) { v = sL; st = sL < 1e-4f ? Idle : S; } break;
            case S: v = sL; break;
            case R: v *= rC; if (v < 1e-5f) { v = 0; st = Idle; } break;
            default: break;
        }
        return v;
    }
};

struct Player { const SampleRegion* r = nullptr; double pos = 0, inc = 0; float comp = 1; };

struct Voice {
    bool active = false, held = false, sustained = false;
    int note = 60; int velRaw = 100; float vel = 1.f; uint64_t age = 0;
    float curPitch = 60, tgtPitch = 60;
    float accentAmt = 0, blipV = 0, hammerV = 0;
    Player pl[2];
    float ph1[5] = {}, ph2 = 0, subPh = 0, fmPh = 0, tinePh = 0, fmEnv = 0, fmY = 0, tineEnv = 0, fmEnvC = 0;
    float inc1 = 0, inc2 = 0, uniDet[5] = {};
    Adsr amp, fenv;
    Svf fa, fb;
    Biquad acidHp;
    AdaaTanh drv;
    float cutSm = -1, fcur = 1000, airLp1 = 0, airLp2 = 0, panL = 1, panR = 1, softG = 1;
    Rng rng;
};

// Each room is an acoustic space (Rooms as acoustic spaces): a little tone, weight, glue and air of its own.
struct RoomFx { float tilt, shelf, comp, verb, size, width, sat; };
inline const RoomFx& roomFx(int r) {
    static const RoomFx t[8] = {
        { -0.10f, 1.0f, 0.00f, 0.06f, 0.20f, 1.00f, 0.00f }, // Living Room: warm, dry room
        {  0.12f, 0.0f, 0.15f, 0.07f, 0.35f, 1.00f, 0.00f }, // Piano House: bright 90s plate
        {  0.05f, 0.0f, 0.20f, 0.04f, 0.15f, 1.00f, 0.00f }, // Bouncy Keys: tight and punchy
        {  0.00f, 0.0f, 0.00f, 0.05f, 0.25f, 1.25f, 0.00f }, // Studio: clean and wide
        { -0.20f, 0.5f, 0.00f, 0.12f, 0.50f, 1.10f, 0.00f }, // Chill Keys: soft and roomy
        { -0.10f, 0.0f, 0.00f, 0.06f, 0.30f, 1.00f, 0.12f }, // Shaky Keys: tape-warm
        {  0.00f, 0.0f, 0.00f, 0.12f, 0.70f, 1.10f, 0.00f }, // Organs & Chords: hall
        { -0.15f, 2.5f, 0.35f, 0.05f, 0.15f, 0.90f, 0.15f }, // Basement: dark, compressed club
    };
    return t[r < 0 ? 0 : (r > 7 ? 7 : r)];
}

class Engine {
public:
    float p[kNumParams];
    float lv[kNumParams] {}; // smoothed copies of the level parameters (see kSmoothed)
    int64_t limiterHits = 0; // test hook: samples where the safety clipper had to act
    std::atomic<const SamplePack*> packs[kNumInst];
    int64_t clock = 0;

    Engine() {
        const ParamInfo* t = paramTable();
        for (int i = 0; i < kNumParams; ++i) p[i] = t[i].def;
        for (auto& a : packs) a.store(nullptr);
        for (int i : kSmoothed) lv[i] = p[i];
    }

    void setPack(int inst, const SamplePack* pk) { if (inst > 0 && inst < kNumInst) packs[inst].store(pk); }

    void prepare(double sampleRate) {
        sr = (float) sampleRate;
        chBuf[0].assign((size_t) (sr * 0.03f) + 4, 0.f); chBuf[1] = chBuf[0];
        dlBuf[0].assign((size_t) (sr * 4.2f) + 4, 0.f); dlBuf[1] = dlBuf[0];
        static const int base[8] = { 1557, 1617, 1491, 1422, 1277, 1356, 1188, 1116 };
        for (int i = 0; i < 8; ++i) { rvLen[i] = (int) (base[i] * sr / 44100.f * 1.5f); rvBuf[i].assign((size_t) rvLen[i] + 8, 0.f); rvIdx[i] = 0; rvLp[i] = 0; }
        preBuf.assign((size_t) (sr * 0.012f) + 2, 0.f); preW = 0;
        activityDecay = std::exp(-1.f / (0.5f * sr));
        softRec = std::exp(-1.f / (0.025f * sr));
        airC1 = std::exp(-kTwoPi * 2000.f / sr); airC2 = std::exp(-kTwoPi * 4000.f / sr);
        cTilt = std::exp(-kTwoPi * 900.f / sr); cAtt = std::exp(-1.f / (0.015f * sr)); cRel = std::exp(-1.f / (0.12f * sr));
        cDl = std::exp(-kTwoPi * 4000.f / sr); cSide = std::exp(-kTwoPi * 120.f / sr); // crackle fades 0.5 s after the last note ends
        for (auto& v : voices) v.acidHp.setHP(44.f, sr);
        reset();
    }

    void reset() {
        for (auto& v : voices) { v.active = false; v.amp.kill(); v.fenv.kill(); v.fa.reset(); v.fb.reset(); v.acidHp.reset(); }
        for (auto& b : chBuf) std::fill(b.begin(), b.end(), 0.f);
        for (auto& b : dlBuf) std::fill(b.begin(), b.end(), 0.f);
        for (auto& b : rvBuf) std::fill(b.begin(), b.end(), 0.f);
        std::fill(preBuf.begin(), preBuf.end(), 0.f);
        for (auto& f : eqs) f.reset();
        std::memset(rvLp, 0, sizeof(rvLp)); std::memset(dlLp, 0, sizeof(dlLp));
        compEnv = 0; held.clear(); ctlLeft = 0; sideLp = 0;
    }

    void setParams(const float* src) { std::memcpy(p, src, sizeof(p)); }
    void setTransport(double bpmIn, double ppqIn, bool playingIn) {
        bpm = clampf((float) bpmIn, 20.f, 400.f); if (playingIn) { ppq = ppqIn; ppqValid = true; } playing = playingIn;
    }
    void pitchBend(float semis) { bend = semis; }
    void sustain(bool on) {
        sus = on;
        if (!on) for (auto& v : voices) if (v.active && v.sustained && !v.held) { v.sustained = false; releaseVoice(v); }
    }

    // ---- notes -----------------------------------------------------------------------------
    void noteOn(int note, float velocity) {
        note = std::clamp(note, 0, 127);
        int vr = p[fixedVel] > 0.5f ? 127 : std::clamp((int) std::lround(velocity * 127.f), 1, 127);
        if (p[mono] > 0.5f) {
            bool legato = !held.empty();
            held.erase(std::remove(held.begin(), held.end(), note), held.end());
            held.push_back(note);
            Voice* v = nullptr;
            for (auto& x : voices) if (x.active) { if (!v) v = &x; else { x.amp.off(); x.fenv.off(); x.held = false; } }
            if (v && legato && v->amp.st != Adsr::R && v->amp.st != Adsr::Idle) { // slide: no retrigger
                v->note = note; v->tgtPitch = (float) note; v->held = true; v->sustained = false;
                return;
            }
            startVoice(v ? *v : *pickVoice(), note, vr, true);
            return;
        }
        // poly: a repeated key restarts its own voice (like a real piano re-strike)
        for (auto& v : voices) if (v.active && v.note == note && (v.held || v.sustained)) { v.held = false; v.sustained = false; releaseVoice(v); }
        startVoice(*pickVoice(), note, vr, true);
    }
    void noteOff(int note) {
        if (p[mono] > 0.5f) {
            held.erase(std::remove(held.begin(), held.end(), note), held.end());
            for (auto& v : voices) if (v.active && v.held && v.note == note) {
                if (!held.empty()) { v.note = held.back(); v.tgtPitch = (float) held.back(); return; }
                v.held = false;
                if (sus) v.sustained = true; else releaseVoice(v);
            }
            return;
        }
        for (auto& v : voices) if (v.active && v.held && v.note == note) {
            v.held = false;
            if (sus) v.sustained = true; else releaseVoice(v);
        }
    }
    void allNotesOff() {
        held.clear(); sus = false;
        for (auto& v : voices) if (v.active) { v.held = false; v.sustained = false; releaseVoice(v); }
    }
    int activeVoices() const { int n = 0; for (auto& v : voices) n += v.active ? 1 : 0; return n; }
    float pumpGainNow() const { return pumpG; }
    float wobbleNow() const { return pitchWob; }
    double beatNow() const { return ppq; }

    // ---- render ------------------------------------------------------------------------------
    void render(float* outL, float* outR, int n) {
        for (int i = 0; i < n; ++i) {
            if (ctlLeft <= 0) { controlTick(); ctlLeft = kCtl; }
            --ctlLeft;
            float L = 0, R = 0;
            bool any = false;
            for (auto& v : voices) if (v.active) { voiceSample(v, L, R); any = true; }
            activity = any ? 1.f : activity * activityDecay;
            busSample(L, R);
            outL[i] = L; outR[i] = R;
            ++clock;
            double beatsPerSample = bpm / 60.0 / sr;
            ppq += beatsPerSample; // free-runs when the host is stopped
        }
    }

private:
    float sr = 44100.f, bpm = 120.f, bend = 0.f;
    double ppq = 0; bool ppqValid = false, playing = false, sus = false;
    Voice voices[kMaxVoices];
    uint64_t ageCounter = 0;
    std::vector<int> held;
    int ctlLeft = 0;
    // smoothed macros + derived values (control rate)
    float mc[kNumMacros] = {}, wowPh = 0, flutPh = 0, wowDrift = 0, pitchWob = 0, cutMul = 1, fWobOct = 0;
    float voiceDrive = 0, busSat = 0, chorusMix = 0, tremDepth = 0, panDepth = 0, pumpDepth = 0, rvSend = 0, dlSend = 0, toneT = 0, warmT = 0;
    int chorusModeNow = 0;
    float softRec = 0.999f, compAmt = 0, lofiAmt = 0, crackleAmt = 0, roomWidth = 1, rvSizeNow = 0.67f; bool tiltOn = false;
    float airC1 = 0, airC2 = 0, activityDecay = 0.99998f, cTilt = 0, tiltGh = 1, tiltGl = 1, cLofi = 0, cAtt = 0, cRel = 0, compMakeup = 1, cDl = 0, cSide = 0, rvG[8] = {};
    float tremG = 1, panV = 0, pumpG = 1, tineC = 0.9996f, activity = 0, outGain = 1;
    Rng busRng { 77 };

    Voice* pickVoice() {
        Voice* best = nullptr;
        for (auto& v : voices) if (!v.active) return &v;
        for (auto& v : voices) if (!v.held && !v.sustained && (!best || v.age < best->age)) best = &v; // oldest released
        if (!best) for (auto& v : voices) if (!best || v.age < best->age) best = &v;
        return best;
    }

    void startVoice(Voice& v, int note, int velRaw, bool retrig) {
        bool wasActive = v.active;
        v.active = true; v.held = true; v.sustained = false; v.note = note; v.velRaw = velRaw;
        float vl = velRaw / 127.f;
        v.vel = lerpf(1.f, vl * vl * 0.85f + 0.15f, p[velSens]);
        v.age = ++ageCounter;
        v.tgtPitch = (float) note;
        if (!(p[mono] > 0.5f && wasActive)) v.curPitch = (float) note;
        v.accentAmt = (velRaw >= 100) ? p[accent] : 0.f;
        v.blipV = p[blip]; v.hammerV = 1.f;
        v.softG = 1.f - 0.6f * p[softHit]; // the hit comes in lighter and recovers over ~25 ms: the note itself keeps its level
        v.rng = Rng((uint32_t) (note * 7919 + (int) v.age));
        // sample players
        int inst = (int) p[smpInst];
        const SamplePack* pk = inst > 0 && inst < kNumInst ? packs[inst].load() : nullptr;
        for (int k = 0; k < 2; ++k) {
            v.pl[k].r = nullptr;
            if (!pk) continue;
            int key = std::clamp(note + (k == 1 ? (int) p[s2Semi] : 0), 0, 127);
            // Soft Hit: play a softer recording of the note at the loudness of the one you played
            int velSel = std::max(1, velRaw - (int) std::lround(60.f * p[softHit]));
            const SampleRegion* hard = pk->find(key, velRaw);
            v.pl[k].r = velSel == velRaw ? hard : pk->find(key, velSel);
            v.pl[k].comp = (hard && v.pl[k].r && v.pl[k].r != hard) ? clampf(hard->rms / std::max(1e-4f, v.pl[k].r->rms), 1.f, 12.f) : 1.f;
            v.pl[k].pos = 0;
        }
        // synth phases: random start for unison so stacks do not phase-cancel
        int uni = std::clamp((int) p[o1Uni], 1, 5);
        for (int u = 0; u < 5; ++u) {
            v.ph1[u] = uni > 1 ? v.rng.uni() : 0.f;
            float s = uni > 1 ? (u / (float) (uni - 1)) * 2.f - 1.f : 0.f;
            v.uniDet[u] = s;
        }
        v.ph2 = 0.f; v.subPh = 0.f; v.fmPh = 0; v.tinePh = 0; v.fmEnv = 1.f; v.tineEnv = 1.f; v.fmY = 0;
        v.fmEnvC = std::exp(-1.f / (std::max(0.01f, p[fmDecay]) * sr)); tineC = std::exp(-1.f / (0.06f * sr));
        float accDecay = v.accentAmt > 0 ? 1.f - 0.6f * v.accentAmt : 1.f;
        v.amp.set(p[aA], p[aD], p[aS], p[aR], sr);
        v.fenv.set(p[eA], p[eD] * accDecay, p[eS], p[eR], sr);
        v.amp.on(retrig); v.fenv.on(retrig);
        if (!wasActive) { v.fa.reset(); v.fb.reset(); v.acidHp.reset(); v.cutSm = -1; v.drv.x1 = 0; }
        { float sp = clampf((note - 64) / 48.f, -1.f, 1.f) * 0.3f * clampf(p[width], 0.f, 1.5f); // piano perspective: low keys left, high keys right
          v.panL = std::sqrt(0.5f * (1.f - sp)) * 1.41421f; v.panR = std::sqrt(0.5f * (1.f + sp)) * 1.41421f; v.airLp1 = v.airLp2 = 0; }
        voiceControl(v); // the first samples must use this note's pitch and filter, not the previous note's
    }

    void releaseVoice(Voice& v) { v.amp.off(); v.fenv.off(); }

    // ---- control rate ----------------------------------------------------------------------
    void controlTick() {
        for (int i : kSmoothed) lv[i] += (p[i] - lv[i]) * 0.25f; // ~5 ms at 44.1 kHz
        const float a = 0.02f; // macro smoothing per control block
        for (int i = 0; i < kNumMacros; ++i) mc[i] += (p[mTone + i] - mc[i]) * a * 4.f;
        // Bipolar knobs: 0 = the sound as designed; left takes away what the preset has, right adds.
        float tone = mc[0], warm = mc[1], wob = mc[2], pmp = mc[3], spc = mc[4], drv = mc[5], age = mc[6];
        auto less = [](float x) { return 1.f - std::max(0.f, -x); };
        auto more = [](float x) { return std::max(0.f, x); };
        const RoomFx& rf = roomFx((int) p[roomSpace]);
        float dt = kCtl / sr;
        // wobble: tape wow (slow, drifting) + flutter; Age adds tape wear
        float wowC = p[wow] * less(wob) + 8.f * more(wob) + 6.f * age, flC = p[flutter] * less(wob) + 1.5f * more(wob) + 2.f * age;
        wowDrift += (busRng.bip() * 0.3f - wowDrift) * 0.002f;
        wowPh += (0.55f + wowDrift) * dt; if (wowPh >= 1.f) wowPh -= 1.f;
        flutPh += 7.f * dt; if (flutPh >= 1.f) flutPh -= 1.f;
        pitchWob = (wowC * std::sin(kTwoPi * wowPh) + flC * std::sin(kTwoPi * flutPh)) / 100.f; // semitones
        // tempo-synced LFOs
        double tb = divBeats((int) p[tremDiv]);
        float tph = (float) std::fmod(ppq / tb, 1.0);
        tremDepth = clampf(p[trem] * less(wob) + 0.3f * more(wob), 0.f, 1.f);
        tremG = 1.f - tremDepth * 0.5f * (1.f - std::cos(kTwoPi * tph));
        panDepth = clampf(p[autoPan] * less(wob) + 0.35f * more(wob), 0.f, 1.f);
        panV = panDepth * std::sin(kTwoPi * (float) std::fmod(ppq / 4.0, 1.0)); // one bar
        double wb = divBeats((int) p[fWobDiv]);
        float wph = (float) std::fmod(ppq / wb, 1.0);
        fWobOct = p[fWob] * 3.f * (0.5f - 0.5f * std::cos(kTwoPi * wph)); // 0..3 octaves up
        // pump: sidechain-style duck, deepest on the beat, recovers over ~60% of the division
        pumpDepth = clampf(p[pump] * less(pmp) + more(pmp), 0.f, 1.f);
        double pb = p[pumpDiv] > 0.5f ? 0.5 : 1.0;
        float pph = (float) std::fmod(ppq / pb, 1.0);
        float rec = clampf(pph / 0.6f, 0.f, 1.f); rec = rec * rec * (3.f - 2.f * rec);
        float target = 1.f - pumpDepth * 0.8f * (1.f - rec);
        pumpG += (target - pumpG) * (target < pumpG ? 0.6f : 0.35f);
        // macro-derived amounts
        cutMul = std::exp2(2.5f * tone - 1.5f * warm);
        voiceDrive = clampf(p[vDrive] * less(drv) + 0.6f * more(drv), 0.f, 1.f);
        busSat = clampf(p[sat] * less(drv) + 0.4f * more(drv) + 0.25f * more(warm) + 0.2f * age + rf.sat, 0.f, 1.f);
        chorusModeNow = (int) p[chMode];
        chorusMix = chorusModeNow ? clampf(p[chMix] * less(wob) + 0.4f * more(wob), 0.f, 1.f) : clampf(0.4f * more(wob), 0.f, 1.f);
        if (!chorusModeNow && wob > 0.001f) chorusModeNow = 1;
        bool roomVerb = p[rvMix] < 0.02f;
        rvSend = clampf((p[rvMix] + (roomVerb ? rf.verb : 0.f)) * less(spc) + 0.45f * std::pow(more(spc), 1.3f), 0.f, 1.f);
        dlSend = clampf(p[dlMix] * less(spc) + 0.2f * std::pow(more(spc), 1.3f), 0.f, 1.f);
        compAmt = clampf(p[comp] + rf.comp, 0.f, 1.f);
        lofiAmt = clampf(p[lofi] + 0.45f * age, 0.f, 1.f);
        crackleAmt = clampf(p[crackle] + 0.5f * age, 0.f, 1.f);
        roomWidth = rf.width;
        toneT = tone; warmT = warm;
        float tilt = tone * 0.8f - warm * 0.6f + rf.tilt;
        tiltOn = std::fabs(tilt) > 1e-4f;
        tiltGh = dbLin(tilt * 6.f); tiltGl = dbLin(-tilt * 2.f);
        cLofi = std::exp(-kTwoPi * (12000.f - 8000.f * lofiAmt) / sr);
        compMakeup = dbLin(4.f * compAmt);
        { float rsz = roomVerb ? rf.size : p[rvSize];
          float size = 0.45f + 0.55f * rsz, rt = 0.4f + 4.f * rsz * rsz;
          rvSizeNow = size;
          for (int i = 0; i < 8; ++i) { int len = std::max(10, (int) (rvLen[i] * size)); rvG[i] = std::pow(10.f, -3.f * len / (rt * sr)) * 0.35355f; } }
        // macros brighten/thicken: keep the level steady
        outGain = dbLin(lv[gain] + lv[volume]) * dbLin(-3.f * more(tone) - 2.f * more(-tone) - 1.f * more(wob) - 1.f * more(drv) - 1.f * rf.comp);
        // EQ coefficients (cheap enough at control rate)
        float lc = p[lowCut], hc = std::min(p[highCut], 20000.f) * std::exp2(-1.5f * more(warm) * (p[highCut] > 19000.f ? 1.f : 0.5f) - 2.f * age);
        if (warm < 0.001f && age < 0.001f && p[highCut] >= 19999.f) hc = 20000.f;
        float pres = p[presence] + 6.f * tone;
        float shelf = 4.f * warm + rf.shelf;
        if (lc != eqLc) { eqLc = lc; eqs[0].setHP(lc, sr); eqs[1].setHP(lc, sr); }
        if (hc != eqHc) { eqHc = hc; eqs[2].setLP(hc, sr); eqs[3].setLP(hc, sr); }
        if (pres != eqPres) { eqPres = pres; eqs[4].setHighShelf(3500.f, sr, pres); eqs[5].setHighShelf(3500.f, sr, pres); }
        if (shelf != eqShelf) { eqShelf = shelf; eqs[6].setLowShelf(220.f, sr, shelf); eqs[7].setLowShelf(220.f, sr, shelf); }
        // per-voice control
        for (auto& v : voices) if (v.active) voiceControl(v);
    }

    static float waveSample(int wave, float ph, float inc) {
        switch (wave) {
            case 0: return 2.f * ph - 1.f - polyBlep(ph, inc);
            case 1: { float s = ph < 0.5f ? 1.f : -1.f; float p2 = ph + 0.5f; if (p2 >= 1.f) p2 -= 1.f; return s + polyBlep(ph, inc) - polyBlep(p2, inc); }
            case 2: { float s = ph < 0.25f ? 1.f : -1.f; float p2 = ph + 0.75f; if (p2 >= 1.f) p2 -= 1.f; return s + polyBlep(ph, inc) - polyBlep(p2, inc) + 0.5f; }
            case 3: return 1.f - 4.f * std::fabs(ph - 0.5f);
            case 4: return fsin(ph);
            default: { // organ: 8' + 4' + 2 2/3' + 2' + 1' (sines), percussive-house registration
                float s = fsin(ph) + 0.6f * fsin(2.f * ph) + 0.35f * fsin(3.f * ph)
                        + 0.3f * fsin(4.f * ph) + (inc < 0.06f ? 0.15f * fsin(8.f * ph) : 0.f);
                return s * 0.45f;
            }
        }
    }

    void voiceControl(Voice& v) {
        float dt = kCtl / sr;
        // glide (mono slides) -- exponential, time constant = Glide
        if (v.curPitch != v.tgtPitch) {
            float c = std::exp(-dt / std::max(0.002f, p[glide] * 0.35f));
            v.curPitch = v.tgtPitch + (v.curPitch - v.tgtPitch) * c;
            if (std::fabs(v.curPitch - v.tgtPitch) < 0.001f) v.curPitch = v.tgtPitch;
        }
        v.blipV *= std::exp(-dt / 0.012f);
        float pitch = v.curPitch + bend + pitchWob + v.blipV;
        // synth increments
        float f1 = midiHz(pitch + 12.f * p[o1Oct]);
        v.inc1 = std::min(f1 / sr, 0.45f);
        float f2 = midiHz(pitch + 12.f * p[o2Oct] + p[o2Semi] + p[o2Fine] / 100.f);
        v.inc2 = std::min(f2 / sr, 0.45f);
        // sample increments
        for (int k = 0; k < 2; ++k) {
            auto& pl = v.pl[k];
            if (!pl.r) continue;
            float target = pitch + (k == 1 ? p[s2Semi] + p[s2Fine] / 100.f : 0.f);
            pl.inc = std::exp2((target - pl.r->root - pl.r->tune / 100.f) / 12.f) * pl.r->rate / sr;
        }
        // filter
        float env = v.fenv.v;
        float envOct = (p[fEnv] * 7.f * env * (1.f + 0.8f * v.accentAmt) + v.accentAmt * 1.5f * env) * (1.f - 0.4f * p[softHit]); // Soft hit: a gentler filter blip
        float keyOct = p[fKey] * (pitch - 60.f) / 12.f;
        float velOct = p[fVel] * 2.f * ((v.velRaw / 127.f) - 0.7f);
        float fc = clampf(p[fCut] * cutMul * std::exp2(envOct + keyOct + velOct + fWobOct), 25.f, 20000.f);
        if (v.cutSm < 0) v.cutSm = fc; else v.cutSm += (fc - v.cutSm) * 0.5f;
        v.fcur = v.cutSm;
        int ft = (int) p[fType];
        float q = 0.5f + p[fRes] * (ft == 4 ? 9.f : 6.f);
        if (ft == 1 || ft == 4) q = 0.54f + p[fRes] * (ft == 4 ? 4.f : 3.f); // two stages
        v.fa.set(v.cutSm, sr, q);
        v.fb.set(v.cutSm, sr, ft == 1 || ft == 4 ? 0.54f : q);
    }

    // ---- per sample ------------------------------------------------------------------------
    static inline float hermite(const int16_t* d, int len, double pos) {
        int i = (int) pos; float t = (float) (pos - i);
        auto at = [&](int k) { return (k < 0 || k >= len) ? 0.f : d[k] * (1.f / 32768.f); };
        float xm1 = at(i - 1), x0 = at(i), x1 = at(i + 1), x2 = at(i + 2);
        float c1 = 0.5f * (x1 - xm1), c2 = xm1 - 2.5f * x0 + 2.f * x1 - 0.5f * x2, c3 = 0.5f * (x2 - xm1) + 1.5f * (x0 - x1);
        return ((c3 * t + c2) * t + c1) * t + x0;
    }

    void voiceSample(Voice& v, float& L, float& R) {
        float a = v.amp.tick(); v.fenv.tick();
        if (v.amp.st == Adsr::Idle) { v.active = false; return; }
        float s = 0.f;
        // sample layer (layer 2 sits to the right of layer 1 when nothing after it needs a mono signal)
        float s2 = 0.f;
        if (lv[smpLevel] > 0.0001f || lv[s2Level] > 0.0001f) {
            for (int k = 0; k < 2; ++k) {
                auto& pl = v.pl[k];
                float lvl = k == 0 ? lv[smpLevel] : lv[s2Level];
                if (!pl.r || lvl < 0.0001f) continue;
                if (pl.pos >= pl.r->len) continue;
                float x = hermite(pl.r->data, pl.r->len, pl.pos) * pl.r->gain * pl.comp * lvl;
                if (k == 0) s += x; else s2 += x;
                pl.pos += pl.inc;
            }
            if (p[smpHard] > 0.001f) { // Air: harmonics generated from the top of the piano (a gentle exciter)
                float x = s + s2;
                v.airLp1 = x + (v.airLp1 - x) * airC1; float hp = x - v.airLp1;
                float e = ftanh(hp * 4.f) * 0.25f;
                v.airLp2 = e + (v.airLp2 - e) * airC2; e -= v.airLp2;
                s += e * p[smpHard] * 4.f;
            }
        }
        // synth layer
        float syn = 0.f;
        if (lv[o1Level] > 0.0001f) {
            int uni = std::clamp((int) p[o1Uni], 1, 5), w = (int) p[o1Wave];
            float o = 0;
            for (int u = 0; u < uni; ++u) {
                float inc = v.inc1 * (1.f + v.uniDet[u] * p[o1Det] * 0.012f);
                o += waveSample(w, v.ph1[u], inc);
                v.ph1[u] += inc; if (v.ph1[u] >= 1.f) v.ph1[u] -= 1.f;
            }
            syn += o * lv[o1Level] / std::sqrt((float) uni);
        }
        float o2 = 0.f;
        if (lv[o2Level] > 0.0001f || lv[ring] > 0.0001f) {
            o2 = waveSample((int) p[o2Wave], v.ph2, v.inc2);
            v.ph2 += v.inc2; if (v.ph2 >= 1.f) v.ph2 -= 1.f;
            syn += o2 * lv[o2Level];
            if (lv[ring] > 0.0001f) syn += o2 * waveSample((int) p[o1Wave], v.ph1[0], v.inc1) * lv[ring];
        }
        if (lv[subLevel] > 0.0001f) {
            syn += fsin(v.subPh) * lv[subLevel];
            v.subPh += v.inc1 * 0.5f; if (v.subPh >= 1.f) v.subPh -= 1.f;
        }
        if (lv[fmLevel] > 0.0001f) { // 2-operator FM (DX-style) + decaying high "tine" partial
            float modInc = v.inc1 * p[fmRatio];
            float idx = p[fmIndex] * 6.f * v.fmEnv * (0.4f + 0.6f * v.vel) * (1.f - 0.5f * p[softHit]); // Soft hit: less FM bite
            float m = fsin(v.fmPh + p[fmFb] * 0.2387f * v.fmY);
            v.fmY = m;
            v.fmPh += modInc; if (v.fmPh >= 1.f) v.fmPh -= 1.f;
            float c = fsin(v.subPh * 2.f + idx * m * 0.15915f); // carrier rides the sub phase x2 (= osc1 pitch)
            if (lv[subLevel] <= 0.0001f) { v.subPh += v.inc1 * 0.5f; if (v.subPh >= 1.f) v.subPh -= 1.f; }
            float tine = 0.f;
            if (p[fmTine] > 0.0001f && v.inc1 * 14.f < 0.45f) {
                tine = fsin(v.tinePh) * v.tineEnv * p[fmTine] * v.vel;
                v.tinePh += v.inc1 * 14.f; if (v.tinePh >= 1.f) v.tinePh -= 1.f;
                v.tineEnv *= tineC;
            }
            syn += (c + tine) * lv[fmLevel];
            v.fmEnv *= v.fmEnvC;
        }
        if (lv[noiseLvl] > 0.0001f) syn += v.rng.bip() * lv[noiseLvl];
        // filter: open (20 kHz, no env) means the piano passes untouched
        int ft = (int) p[fType];
        bool filt = p[fCut] < 19999.f || p[fEnv] != 0.f || fWobOct > 0.001f || cutMul < 0.999f;
        auto filter = [&](float x, Svf& f1, Svf& f2) {
            float lp, bp, hp;
            f1.tick(x, lp, bp, hp);
            switch (ft) {
                case 0: return lp;
                case 2: return bp;
                case 3: return hp;
                default: { float l2, b2, h2; f2.tick(lp, l2, b2, h2); return l2; }
            }
        };
        bool split = !filt && voiceDrive <= 0.001f && ft != 4;
        float mix = syn + s + (split ? 0.f : s2);
        if (ft == 4) mix = ftanh(mix * 1.6f) * 0.8f;
        if (filt) mix = filter(mix, v.fa, v.fb);
        if (ft == 4) mix = v.acidHp.tick(mix);
        if (voiceDrive > 0.001f) {
            float g = 1.f + 5.f * voiceDrive;
            mix = lerpf(mix, v.drv.process(mix * g) / std::sqrt(g), voiceDrive);
        }
        if (v.softG < 1.f) v.softG = 1.f - (1.f - v.softG) * softRec;
        float gn = a * v.vel * v.softG * (1.f + 0.35f * v.accentAmt) * 0.45f;
        if (split && s2 != 0.f) { L += (mix * v.panL * 0.9f + s2 * 0.45f) * gn; R += (mix * v.panR * 0.9f + s2 * 1.35f) * gn; }
        else { L += mix * v.panL * gn; R += mix * v.panR * gn; }
    }

    // ---- bus -------------------------------------------------------------------------------
    std::vector<float> chBuf[2], dlBuf[2], rvBuf[8], preBuf;
    int chW = 0, dlW = 0, rvLen[8] = {}, rvIdx[8] = {}, preW = 0;
    float chPh = 0, chPh2 = 0, rvLp[8] = {}, dlLp[2] = {}, compEnv = 0, sideLp = 0, crushHold[2] = {}, crushCnt = 0, lofiLp[2] = {}, crackLp = 0;
    Biquad eqs[8];
    float eqLc = -1, eqHc = -1, eqPres = 99, eqShelf = 99;
    AdaaTanh satL, satR;

    inline float rd(const std::vector<float>& b, int w, float d) const {
        float rp = (float) w - d; int N = (int) b.size(); while (rp < 0) rp += (float) N;
        int i0 = (int) rp; float fr = rp - i0; int i1 = i0 + 1; if (i1 >= N) i1 -= N;
        return b[(size_t) i0] + (b[(size_t) i1] - b[(size_t) i0]) * fr;
    }

    void busSample(float& L, float& R) {
        // tone tilt (TONE brightens, WARMTH darkens) around 900 Hz
        if (tiltOn) {
            float a = cTilt, gh = tiltGh, gl = tiltGl;
            tiltLp[0] = L + (tiltLp[0] - L) * a; tiltLp[1] = R + (tiltLp[1] - R) * a;
            L = tiltLp[0] * gl + (L - tiltLp[0]) * gh; R = tiltLp[1] * gl + (R - tiltLp[1]) * gh;
        } else { tiltLp[0] = L; tiltLp[1] = R; }
        if (std::fabs(eqShelf) > 0.001f) { L = eqs[6].tick(L); R = eqs[7].tick(R); }
        // punch compressor: before the effects, 15 ms attack lets the hammer/transient through
        if (compAmt > 0.001f) {
            float x = std::max(std::fabs(L), std::fabs(R));
            float att = cAtt, rel = cRel;
            compEnv = x > compEnv ? x + (compEnv - x) * att : x + (compEnv - x) * rel;
            float th = 0.1f, ratio = 1.f + 3.f * compAmt;
            float g = compEnv > th ? std::pow(compEnv / th, 1.f / ratio - 1.f) : 1.f;
            g *= compMakeup;
            L *= g; R *= g;
        }
        // Juno-style chorus: I ~0.5 Hz, II ~0.83 Hz (triangle), I+II ~9 Hz shallow (sine); L/R LFOs 180 deg apart
        if (chorusMix > 0.001f) {
            static const float rate[4] = { 0.f, 0.5f, 0.83f, 9.f };
            static const float depth[4] = { 0.f, 0.0015f, 0.0018f, 0.0004f };
            int m = std::clamp(chorusModeNow, 1, 3);
            chPh += rate[m] / sr; if (chPh >= 1.f) chPh -= 1.f;
            float lfo = m == 3 ? fsin(chPh) : 1.f - 4.f * std::fabs(chPh - 0.5f);
            float d0 = (0.0035f + depth[m] * lfo) * sr, d1 = (0.0035f - depth[m] * lfo) * sr;
            chBuf[0][(size_t) chW] = L; chBuf[1][(size_t) chW] = R;
            float wl = rd(chBuf[0], chW, d0), wr = rd(chBuf[1], chW, d1);
            chW = (chW + 1) % (int) chBuf[0].size();
            float wet = chorusMix * 0.83f; // wet ~1.6 dB under dry at full mix
            L = L * (1.f - 0.25f * chorusMix) + wl * wet; R = R * (1.f - 0.25f * chorusMix) + wr * wet;
        }
        // saturation (bus), lo-fi, vinyl
        if (busSat > 0.001f) {
            float d = 1.f + 4.f * busSat, c = 1.f / (1.f + 1.5f * busSat);
            L = lerpf(L, satL.process(L * d) * c, busSat); R = lerpf(R, satR.process(R * d) * c, busSat);
        }
        if (lofiAmt > 0.001f) {
            float lf = lofiAmt;
            int hold = 1 + (int) (lf * 3.f);
            if (++crushCnt >= hold) { crushCnt = 0; float q = std::exp2(14.f - 7.f * lf); crushHold[0] = std::round(L * q) / q; crushHold[1] = std::round(R * q) / q; }
            float a = cLofi;
            lofiLp[0] = crushHold[0] + (lofiLp[0] - crushHold[0]) * a; lofiLp[1] = crushHold[1] + (lofiLp[1] - crushHold[1]) * a;
            L = lerpf(L, lofiLp[0], lf); R = lerpf(R, lofiLp[1], lf);
        }
        if (crackleAmt > 0.001f) { // sparse soft clicks: a seasoning, never hiss
            float c = 0.f;
            if (activity > 0.01f && busRng.uni() < crackleAmt * 0.0008f) c = busRng.bip() * 0.05f * crackleAmt * activity;
            crackLp = c + (crackLp - c) * 0.6f;
            L += crackLp; R += crackLp;
        }
        // tremolo + auto-pan (one-bar sine)
        if (tremDepth > 0.0005f) { L *= tremG; R *= tremG; }
        if (std::fabs(panV) > 0.0005f) { float gl = std::sqrt(0.5f * (1.f - panV)) * 1.41421f, gr = std::sqrt(0.5f * (1.f + panV)) * 1.41421f; L *= gl; R *= gr; }
        // tempo-synced ping-pong delay
        if (dlSend > 0.001f) {
            float d = (float) (delayBeats((int) p[dlDiv]) * 60.0 / bpm * sr); d = clampf(d, 1.f, (float) dlBuf[0].size() - 2.f);
            float wl = rd(dlBuf[0], dlW, d), wr = rd(dlBuf[1], dlW, d);
            float a = cDl;
            dlLp[0] = wr + (dlLp[0] - wr) * a; dlLp[1] = wl + (dlLp[1] - wl) * a;
            dlBuf[0][(size_t) dlW] = 0.5f * (L + R) + dlLp[0] * p[dlFb]; dlBuf[1][(size_t) dlW] = dlLp[1] * p[dlFb];
            dlW = (dlW + 1) % (int) dlBuf[0].size();
            L += wl * dlSend * 0.6f; R += wr * dlSend * 0.6f;
        }
        // reverb (8-line FDN)
        if (rvSend > 0.001f) {
            float in = 0.5f * (L + R);
            preBuf[(size_t) preW] = in; float pre = preBuf[(size_t) ((preW + 1) % (int) preBuf.size())]; preW = (preW + 1) % (int) preBuf.size();
            float size = rvSizeNow, damp = 0.35f;
            float o[8];
            for (int i = 0; i < 8; ++i) { int len = std::max(10, (int) (rvLen[i] * size)); int r_ = rvIdx[i] - len; if (r_ < 0) r_ += (int) rvBuf[i].size(); o[i] = rvBuf[i][(size_t) r_]; }
            float h[8];
            float a0 = o[0] + o[1], a1 = o[0] - o[1], a2 = o[2] + o[3], a3 = o[2] - o[3], a4 = o[4] + o[5], a5 = o[4] - o[5], a6 = o[6] + o[7], a7 = o[6] - o[7];
            float b0 = a0 + a2, b1 = a1 + a3, b2 = a0 - a2, b3 = a1 - a3, b4 = a4 + a6, b5 = a5 + a7, b6 = a4 - a6, b7 = a5 - a7;
            h[0] = b0 + b4; h[1] = b1 + b5; h[2] = b2 + b6; h[3] = b3 + b7; h[4] = b0 - b4; h[5] = b1 - b5; h[6] = b2 - b6; h[7] = b3 - b7;
            for (int i = 0; i < 8; ++i) {
                int len = std::max(10, (int) (rvLen[i] * size));
                float g = rvG[i];
                rvLp[i] = h[i] * g + (rvLp[i] - h[i] * g) * damp;
                rvBuf[i][(size_t) rvIdx[i]] = rvLp[i] + pre * 0.35f;
                rvIdx[i] = (rvIdx[i] + 1) % (int) rvBuf[i].size();
            }
            float wl = o[0] + o[2] + o[4] + o[6], wr = o[1] + o[3] + o[5] + o[7];
            L = L * (1.f - 0.25f * rvSend) + wl * 0.5f * rvSend; R = R * (1.f - 0.25f * rvSend) + wr * 0.5f * rvSend;
        }
        // pump (after the effects, like a sidechain on the channel)
        if (pumpDepth > 0.0005f) { L *= pumpG; R *= pumpG; }
        // EQ
        if (eqLc > 20.5f) { L = eqs[0].tick(L); R = eqs[1].tick(R); }
        if (eqHc < 19999.f) { L = eqs[2].tick(L); R = eqs[3].tick(R); }
        if (std::fabs(eqPres) > 0.01f) { L = eqs[4].tick(L); R = eqs[5].tick(R); }
        // width + bass mono (side channel high-passed at 120 Hz)
        float m = 0.5f * (L + R), s = 0.5f * (L - R) * lv[width] * roomWidth;
        if (p[bassMono] > 0.5f) { float a = cSide; sideLp = s + (sideLp - s) * a; s -= sideLp; }
        float g = outGain;
        L = (m + s) * g; R = (m - s) * g;
        // safety: transparent below 0.9, never above 1.0
        auto safe = [](float x) { float a = std::fabs(x); if (a <= 0.9f) return x; float y = 0.9f + 0.1f * std::tanh((a - 0.9f) / 0.1f); return x < 0 ? -y : y; };
        if (std::fabs(L) > 0.9f || std::fabs(R) > 0.9f) ++limiterHits;
        L = safe(L); R = safe(R);
        if (!std::isfinite(L) || !std::isfinite(R)) { L = R = 0; reset(); }
    }
    float tiltLp[2] = {};
};

} // namespace hos
