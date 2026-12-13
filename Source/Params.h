// House of Sounds -- parameter table. One list drives the engine, presets, host automation and the Blueprint page.
#pragma once
#include <cstddef>

namespace hos {

// Kinds: 0 linear float, 1 log float (Hz/seconds), 2 integer, 3 bool, 4 choice (max = count-1)
// X(id, label, min, max, default, kind, group)
#define HOS_PARAMS \
    X(smpInst,  "Piano",           0, 5, 0, 4, "PIANO") \
    X(smpLevel, "Piano Level",     0, 1, 0, 0, "PIANO") \
    X(s2Level,  "Layer 2 Level",   0, 1, 0, 0, "PIANO") \
    X(s2Semi,   "Layer 2 Semi",    -12, 24, 12, 2, "PIANO") \
    X(s2Fine,   "Layer 2 Fine",    -50, 50, 0, 0, "PIANO") \
    X(smpHard,  "Air",             0, 1, 0, 0, "PIANO") \
    X(o1Wave,   "Osc1 Wave",       0, 5, 0, 4, "SYNTH") \
    X(o1Level,  "Osc1 Level",      0, 1, 0, 0, "SYNTH") \
    X(o1Oct,    "Osc1 Octave",     -3, 2, 0, 2, "SYNTH") \
    X(o1Uni,    "Osc1 Unison",     1, 5, 1, 2, "SYNTH") \
    X(o1Det,    "Osc1 Detune",     0, 1, 0.2f, 0, "SYNTH") \
    X(o2Wave,   "Osc2 Wave",       0, 5, 0, 4, "SYNTH") \
    X(o2Level,  "Osc2 Level",      0, 1, 0, 0, "SYNTH") \
    X(o2Oct,    "Osc2 Octave",     -3, 3, 0, 2, "SYNTH") \
    X(o2Semi,   "Osc2 Semi",       -12, 12, 0, 2, "SYNTH") \
    X(o2Fine,   "Osc2 Fine",       -50, 50, 0, 0, "SYNTH") \
    X(subLevel, "Sub Level",       0, 1, 0, 0, "SYNTH") \
    X(ring,     "Ring Mod",        0, 1, 0, 0, "SYNTH") \
    X(fmLevel,  "FM Level",        0, 1, 0, 0, "SYNTH") \
    X(fmRatio,  "FM Ratio",        0.5f, 16, 1, 1, "SYNTH") \
    X(fmIndex,  "FM Amount",       0, 1, 0.3f, 0, "SYNTH") \
    X(fmDecay,  "FM Decay",        0.01f, 4, 0.4f, 1, "SYNTH") \
    X(fmFb,     "FM Feedback",     0, 1, 0, 0, "SYNTH") \
    X(fmTine,   "FM Tine",         0, 1, 0, 0, "SYNTH") \
    X(noiseLvl, "Noise",           0, 0.2f, 0, 0, "SYNTH") \
    X(fType,    "Filter Type",     0, 4, 0, 4, "FILTER") \
    X(fCut,     "Cutoff",          30, 20000, 20000, 1, "FILTER") \
    X(fRes,     "Resonance",       0, 1, 0.1f, 0, "FILTER") \
    X(fEnv,     "Filter Env",      -1, 1, 0, 0, "FILTER") \
    X(fKey,     "Key Track",       0, 1, 0.5f, 0, "FILTER") \
    X(fVel,     "Filter Velocity", 0, 1, 0.3f, 0, "FILTER") \
    X(vDrive,   "Voice Drive",     0, 1, 0, 0, "FILTER") \
    X(aA, "Amp Attack",   0.001f, 4, 0.002f, 1, "ENV") \
    X(aD, "Amp Decay",    0.01f, 10, 1, 1, "ENV") \
    X(aS, "Amp Sustain",  0, 1, 1, 0, "ENV") \
    X(aR, "Amp Release",  0.01f, 4, 0.35f, 1, "ENV") \
    X(eA, "Filt Attack",  0.001f, 4, 0.002f, 1, "ENV") \
    X(eD, "Filt Decay",   0.01f, 4, 0.3f, 1, "ENV") \
    X(eS, "Filt Sustain", 0, 1, 0, 0, "ENV") \
    X(eR, "Filt Release", 0.01f, 4, 0.3f, 1, "ENV") \
    X(mono,     "Mono",            0, 1, 0, 3, "PLAY") \
    X(glide,    "Glide",           0.005f, 0.5f, 0.06f, 1, "PLAY") \
    X(accent,   "Accent",          0, 1, 0, 0, "PLAY") \
    X(velSens,  "Velocity",        0, 1, 0.6f, 0, "PLAY") \
    X(fixedVel, "Fixed Velocity",  0, 1, 0, 3, "PLAY") \
    X(blip,     "Pitch Blip",      0, 12, 0, 0, "PLAY") \
    X(trem,     "Tremolo",         0, 1, 0, 0, "WOBBLE") \
    X(tremDiv,  "Tremolo Rate",    0, 5, 3, 4, "WOBBLE") \
    X(autoPan,  "Auto-Pan",        0, 1, 0, 0, "WOBBLE") \
    X(wow,      "Wow",             0, 15, 0, 0, "WOBBLE") \
    X(flutter,  "Flutter",         0, 5, 0, 0, "WOBBLE") \
    X(fWob,     "Filter Wobble",   0, 1, 0, 0, "WOBBLE") \
    X(fWobDiv,  "Filter Wobble Rate", 0, 5, 2, 4, "WOBBLE") \
    X(chMode,   "Chorus",          0, 3, 0, 4, "FX") \
    X(chMix,    "Chorus Mix",      0, 1, 0.5f, 0, "FX") \
    X(comp,     "Punch",           0, 1, 0, 0, "FX") \
    X(sat,      "Saturation",      0, 1, 0, 0, "FX") \
    X(lofi,     "Lo-fi",           0, 1, 0, 0, "FX") \
    X(crackle,  "Vinyl",           0, 1, 0, 0, "FX") \
    X(pump,     "Pump Depth",      0, 1, 0, 0, "FX") \
    X(pumpDiv,  "Pump Rate",       0, 1, 0, 4, "FX") \
    X(dlMix,    "Delay",           0, 1, 0, 0, "FX") \
    X(dlDiv,    "Delay Time",      0, 3, 1, 4, "FX") \
    X(dlFb,     "Delay Feedback",  0, 0.85f, 0.3f, 0, "FX") \
    X(rvMix,    "Reverb",          0, 1, 0, 0, "FX") \
    X(rvSize,   "Reverb Size",     0, 1, 0.4f, 0, "FX") \
    X(lowCut,   "Low Cut",         20, 1000, 20, 1, "EQ") \
    X(highCut,  "High Cut",        1000, 20000, 20000, 1, "EQ") \
    X(presence, "Presence",        -6, 9, 0, 0, "EQ") \
    X(bassMono, "Bass Mono",       0, 1, 1, 3, "EQ") \
    X(width,    "Width",           0, 1.5f, 1, 0, "EQ") \
    X(gain,     "Preset Gain",     -24, 12, 0, 0, "EQ") \
    X(mTone,    "Tone",            -1, 1, 0, 0, "MACRO") \
    X(mWarmth,  "Warmth",          -1, 1, 0, 0, "MACRO") \
    X(mWobble,  "Wobble",          -1, 1, 0, 0, "MACRO") \
    X(mPump,    "Pump",            -1, 1, 0, 0, "MACRO") \
    X(mSpace,   "Space",           -1, 1, 0, 0, "MACRO") \
    X(mDrive,   "Drive",           -1, 1, 0, 0, "MACRO") \
    X(mAge,     "Age",             0, 1, 0, 0, "MACRO") \
    X(softHit,  "Soft Hit",        0, 1, 0, 0, "MACRO") \
    X(roomSpace, "Room Sound",     0, 7, 0, 4, "PLAY") \
    X(volume,   "Volume",          -24, 6, 0, 0, "GLOBAL")

constexpr int kNumMacros = 8; // mTone..softHit are contiguous
enum ParamId {
#define X(id, label, mn, mx, df, kind, grp) id,
    HOS_PARAMS
#undef X
    kNumParams
};

struct ParamInfo { const char* id; const char* label; float min, max, def; int kind; const char* group; };

inline const ParamInfo* paramTable() {
    static const ParamInfo t[] = {
#define X(id, label, mn, mx, df, kind, grp) { #id, label, (float) (mn), (float) (mx), (float) (df), kind, grp },
        HOS_PARAMS
#undef X
    };
    return t;
}

inline bool isGlobalParam(int i) { return i == volume; }

inline const char* const* choiceNames(int i, int& n) {
    static const char* inst[] = { "Off", "Grand", "Upright", "Wurli", "CP80", "Pianet" };
    static const char* wave[] = { "Saw", "Square", "Pulse", "Triangle", "Sine", "Organ" };
    static const char* ft[] = { "LP 12", "LP 24", "Band", "High", "Acid" };
    static const char* div[] = { "1/4", "1/8", "1/8T", "1/16", "1/16T", "1/32" };
    static const char* ch[] = { "Off", "I", "II", "I+II" };
    static const char* pd[] = { "1/4", "1/8" };
    static const char* dd[] = { "1/16", "1/8", "1/8 dot", "1/4" };
    static const char* rooms[] = { "Living Room", "Piano House", "Bouncy Keys", "Studio", "Chill Keys", "Shaky Keys", "Organs & Chords", "Basement" };
    switch (i) {
        case smpInst: n = 6; return inst;
        case o1Wave: case o2Wave: n = 6; return wave;
        case fType: n = 5; return ft;
        case tremDiv: case fWobDiv: n = 6; return div;
        case chMode: n = 4; return ch;
        case pumpDiv: n = 2; return pd;
        case roomSpace: n = 8; return rooms;
        case dlDiv: n = 4; return dd;
        default: n = 0; return nullptr;
    }
}

// Beats per division for tremDiv / fWobDiv
inline double divBeats(int d) {
    static const double b[] = { 1.0, 0.5, 1.0 / 3.0, 0.25, 1.0 / 6.0, 0.125 };
    return b[d < 0 ? 0 : (d > 5 ? 5 : d)];
}
inline double delayBeats(int d) {
    static const double b[] = { 0.25, 0.5, 0.75, 1.0 };
    return b[d < 0 ? 0 : (d > 3 ? 3 : d)];
}

} // namespace hos
