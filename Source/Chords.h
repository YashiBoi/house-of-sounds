// House of Sounds -- chord progressions, house rhythms ("grooves") and key detection, shared by the front door
// (MIDI drag-out), the door's play button (preview inside the plugin) and the tests. Plain C++, no JUCE.
#pragma once
#include <vector>
#include <cmath>
#include <array>
#include <string>

namespace hos {

struct ChordNote { double beat, len; int note; int vel; };
struct ChordDef { int root; int q; };
struct ProgDef { const char* name; bool minor; ChordDef c[4]; };
struct GrooveHit { double start, len; int vel; };
struct GrooveDef { const char* name; std::vector<GrooveHit> hits; }; // one bar of 4 beats

// qualities: 0 m7, 1 m9, 2 maj7, 3 maj9, 4 dom7, 5 m11 (rootless shape), 6 minor triad+oct, 7 major triad+oct
inline const int (&chordQuality(int q))[5] {
    static const int kQual[8][5] = { { 0, 3, 7, 10, -1 }, { 0, 3, 7, 10, 14 }, { 0, 4, 7, 11, -1 }, { 0, 4, 7, 11, 14 }, { 0, 4, 7, 10, -1 }, { 3, 7, 10, 14, 17 }, { 0, 3, 7, 12, -1 }, { 0, 4, 7, 12, -1 } };
    return kQual[q < 0 ? 0 : (q > 7 ? 7 : q)];
}
inline const char* qualityName(int q) { static const char* n[8] = { "m7", "m9", "maj7", "maj9", "7", "m11", "m", "" }; return n[q < 0 ? 0 : (q > 7 ? 7 : q)]; }
inline const char* keyName(int k) { static const char* n[12] = { "C", "C#", "D", "D#", "E", "F", "F#", "G", "G#", "A", "A#", "B" }; return n[((k % 12) + 12) % 12]; }

inline const std::vector<ProgDef>& progressions() {
    static const std::vector<ProgDef> P = {
        { "Deep house  i9 - iv9", true, { { 0, 1 }, { 5, 1 }, { 0, 1 }, { 5, 1 } } },
        { "Chandler shift (one m11 shape moved)", true, { { 0, 5 }, { -2, 5 }, { -4, 5 }, { -2, 5 } } },
        { "90s anthem  i - VI - III - VII", true, { { 0, 6 }, { 8, 7 }, { 3, 7 }, { 10, 7 } } },
        { "Garage  i9 - VII7 - VImaj7 - v7", true, { { 0, 1 }, { 10, 4 }, { 8, 2 }, { 7, 0 } } },
        { "Uplifting  I - V - vi - IV", false, { { 0, 3 }, { 7, 7 }, { 9, 0 }, { 5, 3 } } },
        { "Soulful  ii9 - V7 - Imaj9", false, { { 2, 1 }, { 7, 4 }, { 0, 3 }, { 0, 3 } } },
        { "Melancholy  i9 - VImaj7 - VII7 - iv9", true, { { 0, 1 }, { 8, 2 }, { 10, 4 }, { 5, 1 } } },
        { "Tech  one chord  i7", true, { { 0, 0 }, { 0, 0 }, { 0, 0 }, { 0, 0 } } },
    };
    return P;
}

inline const std::vector<GrooveDef>& grooves() {
    static const std::vector<GrooveDef> G = {
        { "Held chords", { { 0.0, 3.85, 100 } } },
        { "90s offbeat stabs", { { 0.5, 0.25, 112 }, { 1.5, 0.25, 104 }, { 2.5, 0.25, 112 }, { 3.5, 0.25, 104 } } },
        { "Garage skip (2-step)", { { 0.0, 0.3, 110 }, { 0.75, 0.25, 92 }, { 1.5, 0.3, 104 }, { 2.5, 0.25, 96 }, { 3.25, 0.3, 108 } } },
        { "Deep house push", { { 0.0, 1.4, 96 }, { 2.0, 1.0, 90 }, { 3.5, 0.45, 104 } } },
        { "Tech stabs", { { 0.75, 0.15, 110 }, { 1.5, 0.15, 100 }, { 2.25, 0.15, 110 }, { 3.0, 0.15, 96 }, { 3.75, 0.15, 104 } } },
        { "Bouncy keys", { { 0.0, 0.2, 110 }, { 0.5, 0.2, 92 }, { 1.25, 0.2, 104 }, { 2.0, 0.2, 110 }, { 2.5, 0.2, 92 }, { 3.25, 0.2, 104 } } },
    };
    return G;
}

// 4 bars: one chord per bar, played in the chosen rhythm. Chord roots stay between C3 and B3 (MIDI 48-59).
inline std::vector<ChordNote> buildChords(int prog, int groove, int key) {
    const auto& P = progressions(); const auto& G = grooves();
    prog = prog < 0 ? 0 : (prog >= (int) P.size() ? (int) P.size() - 1 : prog);
    groove = groove < 0 ? 0 : (groove >= (int) G.size() ? (int) G.size() - 1 : groove);
    std::vector<ChordNote> out;
    for (int bar = 0; bar < 4; ++bar) {
        const auto& ch = P[(size_t) prog].c[bar];
        int root = 48 + (((key + ch.root) % 12) + 12) % 12;
        for (auto& h : G[(size_t) groove].hits)
            for (int iv : chordQuality(ch.q)) if (iv >= 0) out.push_back({ bar * 4.0 + h.start, h.len, root + iv, h.vel });
    }
    return out;
}

inline std::string chordLabel(int prog, int bar, int key) {
    const auto& c = progressions()[(size_t) prog].c[bar];
    return std::string(keyName(key + c.root)) + qualityName(c.q);
}

// Krumhansl-Kessler key profiles: correlate the pitch-class weights of what was played with each of 24 keys.
struct KeyGuess { int root = 9; bool minor = true; float confidence = 0; };
inline KeyGuess detectKey(const std::array<float, 12>& pc) {
    static const float maj[12] = { 6.35f, 2.23f, 3.48f, 2.33f, 4.38f, 4.09f, 2.52f, 5.19f, 2.39f, 3.66f, 2.29f, 2.88f };
    static const float mnr[12] = { 6.33f, 2.68f, 3.52f, 5.38f, 2.60f, 3.53f, 2.54f, 4.75f, 3.98f, 2.69f, 3.34f, 3.17f };
    auto corr = [&](const float* prof, int root) {
        float mx = 0, my = 0; for (int i = 0; i < 12; ++i) { mx += pc[(size_t) i]; my += prof[i]; } mx /= 12; my /= 12;
        float sxy = 0, sxx = 0, syy = 0;
        for (int i = 0; i < 12; ++i) { float x = pc[(size_t) ((i + root) % 12)] - mx, y = prof[i] - my; sxy += x * y; sxx += x * x; syy += y * y; }
        return sxx > 0 ? sxy / std::sqrt(sxx * syy) : 0.f;
    };
    KeyGuess best; float bv = -2, second = -2;
    for (int r = 0; r < 12; ++r) for (int m = 0; m < 2; ++m) {
        float c = corr(m ? mnr : maj, r);
        if (c > bv) { second = bv; bv = c; best.root = r; best.minor = m == 1; } else if (c > second) second = c;
    }
    best.confidence = bv - second; // a small margin means "not sure"
    return best;
}

} // namespace hos
