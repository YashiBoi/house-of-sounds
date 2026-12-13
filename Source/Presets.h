// House of Sounds -- factory presets. Each preset starts from parameter defaults, then sets what it needs.
// Pianos: 1 Grand (Salamander), 2 Upright (Upright KW), 3 Wurli, 4 CP80, 5 Pianet (Greg Sullivan).
// No legal Korg M1 samples exist: "90s" pianos are a bright, thin, compressed grand plus a small FM layer.
#pragma once
#include "Params.h"
#include <vector>
#include <algorithm>

namespace hos {
using P = float*;
enum Tag { T90s = 1, TDeep = 2, TTech = 4, TUkg = 8, TChill = 16 };
static const char* const kRooms[] = { "Living Room", "Piano House", "Bouncy Keys", "Studio", "Chill Keys", "Shaky Keys", "Organs & Chords", "Basement" };
constexpr int kNumRooms = 8;
static const char* const kTagNames[] = { "90s", "Deep", "Tech", "UKG", "Chill" };
constexpr int kNumTags = 5;
struct PresetDef { const char* name; int room; int tags; void (*fn)(P); const char* hint; };

namespace pb {
enum { Grand = 1, Upright = 2, Wurli = 3, CP80 = 4, Pianet = 5 };
enum { Saw, Square, Pulse, Tri, Sine, Organ };
enum { LP12, LP24, BP, HP, Acid };
inline void piano(P p, int inst, float lvl = 0.9f) { p[smpInst] = (float) inst; p[smpLevel] = lvl; }
inline void layer2(P p, float lvl, int semi, float fine = 0) { p[s2Level] = lvl; p[s2Semi] = (float) semi; p[s2Fine] = fine; }
inline void amp(P p, float a, float d, float s, float r) { p[aA] = a; p[aD] = d; p[aS] = s; p[aR] = r; }
inline void fenv(P p, float a, float d, float s, float r) { p[eA] = a; p[eD] = d; p[eS] = s; p[eR] = r; }
inline void stab(P p, float decay, float rel = 0.12f) { amp(p, 0.002f, decay, 0.f, rel); }
inline void osc1(P p, int w, float lvl, int oct = 0, int uni = 1, float det = 0.2f) { p[o1Wave] = (float) w; p[o1Level] = lvl; p[o1Oct] = (float) oct; p[o1Uni] = (float) uni; p[o1Det] = det; }
inline void osc2(P p, int w, float lvl, int oct = 0, int semi = 0, float fine = 0) { p[o2Wave] = (float) w; p[o2Level] = lvl; p[o2Oct] = (float) oct; p[o2Semi] = (float) semi; p[o2Fine] = fine; }
inline void filt(P p, int t, float cut, float res = 0.1f, float env = 0, float key = 0.5f) { p[fType] = (float) t; p[fCut] = cut; p[fRes] = res; p[fEnv] = env; p[fKey] = key; }
inline void fm(P p, float lvl, float ratio, float idx, float dec, float fb = 0, float tine = 0) { p[fmLevel] = lvl; p[fmRatio] = ratio; p[fmIndex] = idx; p[fmDecay] = dec; p[fmFb] = fb; p[fmTine] = tine; }
inline void eq(P p, float lc, float hc = 20000, float pres = 0) { p[lowCut] = lc; p[highCut] = hc; p[presence] = pres; }
inline void chorus(P p, int mode, float mix) { p[chMode] = (float) mode; p[chMix] = mix; }
inline void verb(P p, float mix, float size = 0.4f) { p[rvMix] = mix; p[rvSize] = size; }
inline void delay(P p, float mix, int div = 1, float fb = 0.3f) { p[dlMix] = mix; p[dlDiv] = (float) div; p[dlFb] = fb; }
inline void shake(P p, float tremAmt, int div, float pan, float wowC, float flut) { p[trem] = tremAmt; p[tremDiv] = (float) div; p[autoPan] = pan; p[wow] = wowC; p[flutter] = flut; }
inline void bass(P p, float glideT = 0.06f) { p[mono] = 1; p[glide] = glideT; p[velSens] = 0.35f; p[lowCut] = 30.f; } // nothing useful lives under 30 Hz
inline void m1(P p) { // 90s house piano core: bright, thin, compressed
    piano(p, Grand, 0.85f); eq(p, 180, 18000, 9); p[comp] = 0.6f; fm(p, 0.08f, 1.f, 0.35f, 0.25f, 0.1f, 0.25f); p[velSens] = 0.35f; p[smpHard] = 0.7f;
}
inline void epBody(P p) { amp(p, 0.002f, 3.f, 0.f, 0.3f); fm(p, 0.55f, 1.f, 0.18f, 1.2f, 0.f, 0.45f); osc1(p, Sine, 0.f); }
inline void bassAmp(P p, float d, float s, float r = 0.06f) { amp(p, 0.002f, d, s, r); }
} // namespace pb

inline const std::vector<PresetDef>& factoryPresets() {
    using namespace pb;
    static const std::vector<PresetDef> L = {
    // ---------------- 0 Living Room: solid pianos (each one a different piano, not a different EQ) ----------------
    { "House Grand", 0, T90s | TDeep, [](P p) { piano(p, Grand); eq(p, 90, 20000, 5); p[smpHard] = 0.45f; p[comp] = 0.35f; verb(p, 0.08f, 0.3f); }, "Bright, solid grand. Start here." },
    { "Pop Grand", 0, TTech | TDeep, [](P p) { piano(p, Grand, 0.85f); layer2(p, 0.18f, 12); eq(p, 150, 20000, 8); p[smpHard] = 0.7f; p[comp] = 0.6f; p[width] = 1.3f; chorus(p, 1, 0.15f); }, "Very bright and wide with an octave sparkle: sits on top of a full mix." },
    { "Felt Piano", 0, TChill | TDeep, [](P p) { piano(p, Grand); p[softHit] = 0.85f; eq(p, 60, 3200, -3); p[velSens] = 0.8f; amp(p, 0.004f, 10, 1, 0.6f); verb(p, 0.1f, 0.25f); }, "Felt between hammer and string: soft, close, intimate." },
    { "Wide Grand", 0, TDeep, [](P p) { piano(p, Grand, 0.75f); layer2(p, 0.35f, 0, 6.f); eq(p, 100, 19000, 3); p[width] = 1.4f; chorus(p, 1, 0.2f); verb(p, 0.12f, 0.35f); }, "Mono body plus a bright, wider copy." },
    { "Warm Upright", 0, TDeep | TChill, [](P p) { piano(p, Upright); eq(p, 60, 9000, 0); verb(p, 0.1f, 0.3f); }, "Darker living-room upright." },
    { "Honky Tonk", 0, T90s | TUkg, [](P p) { piano(p, Upright, 0.75f); layer2(p, 0.6f, 0, 16.f); eq(p, 140, 16000, 5); p[smpHard] = 0.5f; p[comp] = 0.4f; }, "Two upright strings out of tune with each other: bar-room bite." },
    { "Big Room Piano", 0, T90s, [](P p) { piano(p, Grand); eq(p, 100, 20000, 2); verb(p, 0.35f, 0.85f); delay(p, 0.08f, 2, 0.25f); }, "Grand in a big hall, for breakdowns." },
    { "Dub Piano", 0, TDeep | TTech, [](P p) { piano(p, Grand); eq(p, 250, 7000, 2); filt(p, LP12, 2600, 0.2f, 0, 0.3f); delay(p, 0.32f, 2, 0.55f); verb(p, 0.12f, 0.5f); stab(p, 1.2f, 0.2f); }, "Filtered piano stab with long dotted echoes (dub/deep house)." },
    { "Pad Piano", 0, TDeep | TChill, [](P p) { piano(p, Grand, 0.8f); osc1(p, Saw, 0.16f, 0, 5, 0.35f); osc2(p, Tri, 0.12f, -1); filt(p, LP12, 1600, 0.1f, 0, 0.2f); amp(p, 0.004f, 10, 1, 1.4f); chorus(p, 1, 0.4f); verb(p, 0.25f, 0.7f); }, "Piano with a string-pad halo: long chords and breakdowns." },
    { "Stage Upright", 0, TDeep | TUkg, [](P p) { piano(p, Upright); eq(p, 130, 18000, 8); p[comp] = 0.5f; p[smpHard] = 0.7f; }, "Upright made bright and forward." },
    // ---------------- 1 Piano House: 90s stabs ----------------
    { "90s House Piano", 1, T90s, [](P p) { m1(p); verb(p, 0.06f, 0.3f); }, "Bright, thin, compressed. M1-style stab." },
    { "Vogue Stab", 1, T90s, [](P p) { m1(p); p[fixedVel] = 1; stab(p, 0.9f, 0.12f); }, "Every hit at full velocity, short and hard." },
    { "Rave Piano", 1, T90s, [](P p) { m1(p); chorus(p, 2, 0.45f); verb(p, 0.15f, 0.5f); }, "M1-style piano with Juno chorus." },
    { "Octave Stab", 1, T90s | TUkg, [](P p) { m1(p); layer2(p, 0.5f, 12); stab(p, 1.1f, 0.15f); }, "Piano doubled an octave up." },
    { "Anthem Piano", 1, T90s, [](P p) { m1(p); osc1(p, Saw, 0.12f, 0, 3, 0.35f); filt(p, LP12, 2200, 0.1f, 0, 0.3f); amp(p, 0.004f, 10, 1, 0.6f); verb(p, 0.25f, 0.6f); }, "Piano with a soft pad under it, for big chords." },
    { "Garage Piano", 1, TUkg, [](P p) { m1(p); stab(p, 0.45f, 0.08f); eq(p, 220, 12000, 4); }, "Short and choppy, for UKG stabs." },
    { "Filter Piano", 1, T90s | TTech, [](P p) { m1(p); filt(p, LP12, 900, 0.25f, 0, 0.2f); p[fWob] = 0.6f; p[fWobDiv] = 0; }, "Built-in filter sweep. Turn TONE to open it." },
    { "Organ-Piano", 1, T90s, [](P p) { m1(p); osc1(p, Organ, 0.28f); amp(p, 0.002f, 4, 0.4f, 0.2f); }, "Piano layered with organ, 90s style." },
    { "Hands Up Piano", 1, T90s, [](P p) { m1(p); layer2(p, 0.35f, -12); delay(p, 0.12f, 2, 0.3f); verb(p, 0.12f, 0.4f); }, "Piano plus a lower octave and a dotted delay." },
    // ---------------- 2 Bouncy Keys ----------------
    { "Bounce Keys", 2, TTech | TDeep, [](P p) { piano(p, Grand, 0.8f); p[smpHard] = 0.35f; osc1(p, Organ, 0.3f); stab(p, 0.32f, 0.08f); eq(p, 150, 14000, 3); p[comp] = 0.5f; }, "Short plucky piano-organ stab." },
    { "Tech Stab", 2, TTech, [](P p) { osc1(p, Saw, 0.7f, 0, 3, 0.25f); osc2(p, Square, 0.3f, 1); filt(p, LP24, 600, 0.25f, 0.55f, 0.4f); fenv(p, 0.001f, 0.18f, 0, 0.1f); stab(p, 0.25f, 0.08f); chorus(p, 1, 0.3f); }, "Plucky chord stab, short decay." },
    { "Rubber Keys", 2, TTech | TDeep, [](P p) { piano(p, Pianet, 0.9f); p[blip] = 2.f; stab(p, 0.35f, 0.1f); p[comp] = 0.5f; }, "Bouncy keys with a tiny pitch blip on the attack." },
    { "Offbeat Organ", 2, TTech | T90s, [](P p) { osc1(p, Organ, 0.8f); stab(p, 0.2f, 0.06f); chorus(p, 1, 0.3f); eq(p, 200, 12000, 2); }, "Short organ stab for offbeat chords." },
    { "Bayside Keys", 2, TTech, [](P p) { piano(p, Grand, 0.8f); p[smpHard] = 0.45f; fm(p, 0.25f, 2.f, 0.4f, 0.2f, 0.f, 0.3f); stab(p, 0.4f, 0.1f); eq(p, 170, 15000, 5); p[pump] = 0.35f; p[comp] = 0.5f; }, "Bright stab, pump on." },
    { "Pluck Chords", 2, TTech | TDeep, [](P p) { osc1(p, Saw, 0.6f, 0, 2, 0.15f); osc2(p, Tri, 0.4f, 1); filt(p, LP12, 900, 0.15f, 0.6f, 0.4f); fenv(p, 0.001f, 0.25f, 0, 0.1f); stab(p, 0.5f, 0.12f); verb(p, 0.1f, 0.3f); }, "Synth pluck chord stab." },
    { "Juno Stab", 2, T90s | TDeep, [](P p) { osc1(p, Saw, 0.7f, 0, 1); osc2(p, Pulse, 0.35f); filt(p, LP24, 1400, 0.2f, 0.35f, 0.4f); fenv(p, 0.001f, 0.3f, 0.2f, 0.2f); stab(p, 0.5f, 0.15f); chorus(p, 1, 0.65f); }, "Saw chord stab with Juno chorus I." },
    { "Minimal Pluck", 2, TTech, [](P p) { osc1(p, Square, 0.6f); filt(p, LP12, 500, 0.3f, 0.65f, 0.5f); fenv(p, 0.001f, 0.09f, 0, 0.05f); stab(p, 0.15f, 0.05f); eq(p, 250); }, "Dry, thin and short." },
    { "Hollow Stab", 2, TTech | TUkg, [](P p) { osc1(p, Square, 0.6f); osc2(p, Square, 0.3f, 1); filt(p, BP, 1100, 0.3f, 0.3f, 0.5f); fenv(p, 0.001f, 0.2f, 0, 0.1f); stab(p, 0.3f, 0.08f); }, "Square-wave band-pass stab." },
    { "Devotion Keys", 2, TTech | TDeep, [](P p) { piano(p, Grand, 0.8f); p[smpHard] = 0.4f; osc1(p, Organ, 0.22f); stab(p, 0.5f, 0.1f); eq(p, 160, 14000, 4); p[comp] = 0.55f; p[pump] = 0.25f; }, "Upright-organ bounce keys with light pump." },
    // ---------------- 3 Studio: electric pianos ----------------
    { "Deep Rhodes", 3, TDeep, [](P p) { epBody(p); p[fmTine] = 0.35f; chorus(p, 1, 0.4f); eq(p, 80, 9000, 0); p[velSens] = 0.75f; }, "Warm tine e-piano. Try minor 7th/9th chords." },
    { "Chandler Keys", 3, TDeep, [](P p) { epBody(p); p[vDrive] = 0.45f; p[fmIndex] = 0.28f; chorus(p, 2, 0.45f); verb(p, 0.12f, 0.35f); p[velSens] = 0.7f; }, "Rhodes-style keys that bark when played hard, with soft chorus." },
    { "Wurli", 3, TDeep | TChill, [](P p) { piano(p, Wurli); eq(p, 60, 16000, 1); }, "Sampled Wurlitzer EP200." },
    { "Wurli Drive", 3, TDeep | TTech, [](P p) { piano(p, Wurli); p[vDrive] = 0.45f; eq(p, 90, 12000, 2); p[comp] = 0.3f; }, "Wurlitzer with gentle overdrive." },
    { "CP80", 3, T90s | TDeep, [](P p) { piano(p, CP80); eq(p, 70, 18000, 1.5f); }, "Sampled Yamaha CP80 electric grand." },
    { "Pianet", 3, TDeep | TTech, [](P p) { piano(p, Pianet); eq(p, 90, 20000, 3); p[smpHard] = 0.3f; }, "Sampled Hohner Pianet T: short and bright." },
    { "FM Piano", 3, T90s, [](P p) { amp(p, 0.002f, 2.5f, 0, 0.25f); fm(p, 0.6f, 1.f, 0.35f, 0.6f, 0.1f, 0.6f); p[velSens] = 0.7f; }, "DX7-style bell e-piano." },
    { "LA Piano", 3, T90s, [](P p) { piano(p, Grand, 0.7f); fm(p, 0.35f, 1.f, 0.3f, 0.7f, 0.05f, 0.5f); chorus(p, 2, 0.35f); verb(p, 0.15f, 0.4f); }, "FM e-piano layered with grand: the classic layer." },
    { "Tremolo Rhodes", 3, TDeep | TChill, [](P p) { epBody(p); shake(p, 0.45f, 1, 0.5f, 0, 0); p[tremDiv] = 3; }, "E-piano with synced tremolo and stereo pan." },
    { "CP Chorus", 3, TDeep | T90s, [](P p) { piano(p, CP80); chorus(p, 1, 0.55f); verb(p, 0.1f, 0.3f); }, "CP80 with Juno-style chorus." },
    // ---------------- 4 Chill Keys ----------------
    { "Soft Keys", 4, TChill, [](P p) { piano(p, Upright); amp(p, 0.01f, 10, 1, 0.6f); eq(p, 40, 5000, -2); p[velSens] = 0.8f; verb(p, 0.14f, 0.4f); }, "Mellow upright, soft attack." },
    { "Dream Piano", 4, TChill, [](P p) { piano(p, Grand); eq(p, 60, 9000, 0); verb(p, 0.4f, 0.9f); delay(p, 0.1f, 2, 0.35f); }, "Grand with a long gentle reverb." },
    { "Lo-fi Keys", 4, TChill | TUkg, [](P p) { piano(p, Upright); p[lofi] = 0.35f; p[crackle] = 0.25f; eq(p, 120, 6500, 0); shake(p, 0, 3, 0, 4, 0.8f); }, "Worn, filtered, a little crackle." },
    { "Glass Keys", 4, TChill, [](P p) { amp(p, 0.004f, 3.f, 0, 0.5f); fm(p, 0.5f, 3.f, 0.22f, 1.f, 0.f, 0.3f); chorus(p, 2, 0.4f); verb(p, 0.25f, 0.6f); }, "Soft, airy FM e-piano." },
    { "Bedroom Rhodes", 4, TChill | TDeep, [](P p) { epBody(p); p[fmTine] = 0.15f; eq(p, 60, 4500, -2); chorus(p, 1, 0.35f); }, "Muted Rhodes, low tone." },
    { "Mist Piano", 4, TChill, [](P p) { piano(p, Grand, 0.8f); osc1(p, Tri, 0.12f, 0, 3, 0.3f); filt(p, LP12, 1800); amp(p, 0.05f, 10, 1, 0.9f); verb(p, 0.3f, 0.7f); }, "Piano plus a soft pad." },
    { "Night Wurli", 4, TChill | TDeep, [](P p) { piano(p, Wurli); fm(p, 0.18f, 1.f, 0.1f, 1.5f); // a soft FM body carries held chords after the Wurli sample fades
         eq(p, 50, 5000, -1); verb(p, 0.2f, 0.5f); shake(p, 0.15f, 2, 0.2f, 0, 0); }, "Dark, slow Wurlitzer." },
    { "Music Box Keys", 4, TChill, [](P p) { piano(p, Pianet, 0.6f); fm(p, 0.35f, 4.f, 0.2f, 0.4f, 0.f, 0.4f); layer2(p, 0.4f, 12); eq(p, 300); verb(p, 0.25f, 0.6f); }, "High and delicate." },
    { "Apologise Keys", 4, TChill | TUkg, [](P p) { piano(p, Upright); eq(p, 90, 7500, 0); p[comp] = 0.3f; verb(p, 0.18f, 0.45f); shake(p, 0, 3, 0.15f, 2, 0.4f); }, "Chill garage keys: soft, slightly worn." },
    // ---------------- 5 Shaky Keys ----------------
    { "Shaky Piano", 5, TChill | TDeep, [](P p) { piano(p, Grand); shake(p, 0, 3, 0.2f, 9, 1.5f); chorus(p, 1, 0.3f); verb(p, 0.1f, 0.35f); }, "Grand with tape-style pitch wobble." },
    { "Warble Keys", 5, TChill, [](P p) { piano(p, Upright); chorus(p, 1, 0.8f); shake(p, 0, 3, 0, 5, 0.5f); }, "Slow detuned chorus." },
    { "Tape Upright", 5, TChill | TUkg, [](P p) { piano(p, Upright); shake(p, 0, 3, 0, 10, 3); eq(p, 80, 7000); p[sat] = 0.2f; }, "Wow and flutter, slightly dull." },
    { "Tremolo Piano", 5, TDeep | T90s, [](P p) { piano(p, Grand); shake(p, 0.55f, 3, 0, 0, 0); }, "Synced 1/16 tremolo." },
    { "Wobble Rhodes", 5, TDeep | TChill, [](P p) { epBody(p); shake(p, 0, 3, 0.3f, 8, 1.f); chorus(p, 1, 0.4f); }, "E-piano with pitch wobble." },
    { "Vinyl Piano", 5, TChill, [](P p) { piano(p, Grand); p[crackle] = 0.45f; p[lofi] = 0.2f; eq(p, 150, 8000); shake(p, 0, 3, 0, 4, 0.6f); }, "Old-record color, light crackle." },
    { "Detuned Grand", 5, TDeep, [](P p) { piano(p, Grand, 0.7f); layer2(p, 0.6f, 0, 12.f); }, "Two grand layers 12 cents apart." },
    { "Seasick Keys", 5, TChill, [](P p) { piano(p, Upright); shake(p, 0.2f, 1, 0.4f, 15, 4); chorus(p, 2, 0.5f); }, "Deep wobble, for effect." },
    // ---------------- 6 Organs & Chords ----------------
    { "Organ Bass Stab", 6, T90s, [](P p) { osc1(p, Organ, 0.75f); osc2(p, Square, 0.15f, 3); filt(p, LP12, 1500, 0.1f, 0.35f, 0.3f); fenv(p, 0.001f, 0.25f, 0, 0.1f); amp(p, 0.002f, 0.6f, 0.45f, 0.1f); chorus(p, 1, 0.25f); }, "M1 'Organ 2' style, played higher as chords." },
    { "Gospel Organ", 6, T90s | TDeep, [](P p) { osc1(p, Organ, 0.8f); amp(p, 0.005f, 1, 1, 0.08f); chorus(p, 3, 0.5f); p[sat] = 0.15f; }, "Drawbar organ with fast rotary-style chorus." },
    { "Deep Chord", 6, TDeep | TTech, [](P p) { osc1(p, Saw, 0.6f, 0, 2, 0.2f); osc2(p, Square, 0.3f, 0, 0, 6); filt(p, LP24, 700, 0.3f, 0.35f, 0.3f); fenv(p, 0.001f, 0.35f, 0.1f, 0.2f); stab(p, 0.6f, 0.2f); delay(p, 0.2f, 2, 0.45f); verb(p, 0.15f, 0.5f); }, "Dub/deep house chord stab with delay." },
    { "Garage Organ", 6, TUkg, [](P p) { osc1(p, Organ, 0.8f); stab(p, 0.25f, 0.06f); eq(p, 180, 12000, 3); p[comp] = 0.4f; }, "Short UKG organ stab." },
    { "Pad Chords", 6, TDeep | TChill, [](P p) { osc1(p, Saw, 0.5f, 0, 5, 0.4f); osc2(p, Tri, 0.4f, -1); filt(p, LP24, 1600, 0.1f); amp(p, 0.3f, 2, 0.9f, 1.2f); chorus(p, 1, 0.5f); verb(p, 0.3f, 0.7f); }, "Warm pad for long chords." },
    // ---------------- 7 Basement: basses ----------------
    { "Organ Bass", 7, T90s | TUkg, [](P p) { bass(p); p[mono] = 0; osc1(p, Organ, 0.8f); osc2(p, Square, 0.18f, 3); filt(p, LP12, 900, 0.1f, 0.45f, 0.4f); fenv(p, 0.001f, 0.25f, 0, 0.1f); bassAmp(p, 0.6f, 0.5f, 0.08f); chorus(p, 1, 0.2f); }, "M1 'Organ 2' style (Show Me Love)." },
    { "Garage Organ Bass", 7, TUkg, [](P p) { bass(p); osc1(p, Square, 0.6f); p[subLevel] = 0.5f; p[ring] = 0.3f; osc2(p, Sine, 0.f, 1); filt(p, LP12, 700, 0.2f, 0.4f, 0.4f); fenv(p, 0.001f, 0.2f, 0.1f, 0.1f); p[vDrive] = 0.35f; bassAmp(p, 0.5f, 0.6f); }, "Square + sub with ring mod and drive (UKG)." },
    { "Acid 303", 7, T90s | TTech, [](P p) { bass(p, 0.06f); osc1(p, Saw, 0.9f); filt(p, Acid, 500, 0.75f, 0.45f, 0.2f); fenv(p, 0.001f, 0.45f, 0, 0.05f); bassAmp(p, 1.2f, 0.f, 0.05f); p[accent] = 0.8f; p[velSens] = 0.2f; }, "Squelchy filter, accent on hard hits, slide on overlaps." },
    { "Acid Soft", 7, TTech | TDeep, [](P p) { bass(p, 0.06f); osc1(p, Square, 0.9f); filt(p, Acid, 400, 0.55f, 0.3f, 0.2f); fenv(p, 0.001f, 0.6f, 0, 0.05f); bassAmp(p, 1.2f, 0.f, 0.05f); p[accent] = 0.4f; }, "Mellow 303 on a square wave." },
    { "Sub Bass", 7, TDeep | TTech | TUkg | T90s, [](P p) { bass(p, 0.04f); osc1(p, Sine, 0.95f); bassAmp(p, 1, 1, 0.04f); p[aA] = 0.004f; }, "Clean sine sub." },
    { "Rubber Bass", 7, TDeep, [](P p) { bass(p, 0.05f); osc1(p, Sine, 0.6f, 0); osc2(p, Sine, 0.5f, 1); p[ring] = 0.35f; filt(p, LP24, 300, 0.45f, 0.4f, 0.3f); fenv(p, 0.03f, 0.3f, 0.2f, 0.1f); bassAmp(p, 0.45f, 0.5f); }, "Round, bouncy deep house bass." },
    { "Moog Bass", 7, TDeep | T90s, [](P p) { bass(p, 0.05f); osc1(p, Saw, 0.6f); osc2(p, Saw, 0.5f, 0, 0, -7); p[subLevel] = 0.35f; filt(p, LP24, 350, 0.3f, 0.5f, 0.3f); fenv(p, 0.001f, 0.28f, 0.15f, 0.1f); bassAmp(p, 0.6f, 0.7f); p[vDrive] = 0.2f; }, "Fat ladder-filter bass." },
    { "Rolling Bass", 7, TTech, [](P p) { bass(p, 0.03f); osc1(p, Saw, 0.7f); p[subLevel] = 0.45f; filt(p, LP24, 260, 0.25f, 0.55f, 0.3f); fenv(p, 0.001f, 0.12f, 0, 0.05f); bassAmp(p, 0.16f, 0.f, 0.05f); }, "Short plucky tech house bass (decay ~150 ms)." },
    { "Offbeat Bass", 7, TTech | T90s, [](P p) { bass(p, 0.03f); osc1(p, Saw, 0.8f); filt(p, LP12, 450, 0.2f, 0.4f, 0.3f); fenv(p, 0.001f, 0.25f, 0.2f, 0.08f); bassAmp(p, 0.3f, 0.3f, 0.06f); delay(p, 0.1f, 2, 0.2f); }, "Short saw bass for offbeats, dotted delay." },
    { "Reese", 7, TUkg, [](P p) { bass(p, 0.06f); osc1(p, Saw, 0.6f); osc2(p, Saw, 0.6f, 0, 0, 40); filt(p, LP24, 1200, 0.15f); bassAmp(p, 1, 1, 0.024f); p[subLevel] = 0.35f; }, "Two saws detuned ~40 cents, UKG/speed garage." },
    { "Speed Garage Wobble", 7, TUkg, [](P p) { bass(p, 0.06f); osc1(p, Saw, 0.6f); osc2(p, Saw, 0.6f, 0, 0, 22); p[subLevel] = 0.4f; filt(p, LP24, 380, 0.45f, 0.f, 0.3f); p[fWob] = 0.55f; p[fWobDiv] = 1; p[vDrive] = 0.35f; bassAmp(p, 1, 1, 0.05f); }, "Reese with a tempo-synced 1/8 filter wobble." },
    { "FM Bass", 7, T90s, [](P p) { bass(p, 0.04f); bassAmp(p, 0.5f, 0.4f, 0.06f); fm(p, 0.8f, 1.f, 0.45f, 0.2f, 0.35f); p[subLevel] = 0.3f; }, "Solid/Lately-style FM bass: velocity sets the snap." },
    { "Garage FM Bass", 7, TUkg, [](P p) { bass(p, 0.04f); bassAmp(p, 0.37f, 0.2f, 0.05f); fm(p, 0.7f, 1.f, 0.55f, 0.21f, 0.2f); osc2(p, Sine, 0.3f, 3); p[subLevel] = 0.4f; filt(p, LP12, 1200, 0.5f, 0.35f, 0.3f); fenv(p, 0.215f, 0.17f, 0, 0.05f); }, "FM bass with a filter envelope (UK bassline)." },
    { "Deep Sine Bass", 7, TDeep, [](P p) { bass(p, 0.05f); osc1(p, Sine, 0.85f); osc2(p, Sine, 0.3f, 1); p[vDrive] = 0.55f; bassAmp(p, 0.8f, 0.8f, 0.05f); }, "Sine plus its octave, driven: deep and still heard on small speakers." },
    { "Pluck Bass", 7, TTech | TDeep, [](P p) { bass(p, 0.03f); osc1(p, Square, 0.6f); p[subLevel] = 0.4f; filt(p, LP12, 400, 0.3f, 0.6f, 0.3f); fenv(p, 0.001f, 0.1f, 0, 0.05f); bassAmp(p, 0.22f, 0.f); }, "Short and punchy." },
    { "Bassline House", 7, TUkg, [](P p) { bass(p, 0.07f); osc1(p, Saw, 0.6f, 0, 3, 0.3f); osc2(p, Square, 0.4f, 1); filt(p, LP24, 900, 0.35f, 0.3f, 0.4f); fenv(p, 0.001f, 0.2f, 0.4f, 0.1f); p[vDrive] = 0.5f; p[subLevel] = 0.45f; bassAmp(p, 1, 1); }, "Mid-heavy, detuned, distorted (bassline house)." },
    { "Donk Bass", 7, TUkg | T90s, [](P p) { bass(p, 0.03f); fm(p, 0.7f, 2.f, 0.6f, 0.06f, 0.f); p[subLevel] = 0.4f; bassAmp(p, 0.2f, 0.f, 0.05f); }, "Bouncy FM 'donk' with a fast pitchy attack." },
    { "Juno Bass", 7, TDeep | T90s, [](P p) { bass(p, 0.04f); osc1(p, Pulse, 0.6f); p[subLevel] = 0.55f; filt(p, LP24, 500, 0.25f, 0.35f, 0.3f); fenv(p, 0.001f, 0.3f, 0.3f, 0.1f); bassAmp(p, 0.5f, 0.7f); }, "Pulse + sub, the classic deep house bass." },
    { "Wub Organ Bass", 7, TUkg, [](P p) { bass(p, 0.05f); osc1(p, Organ, 0.7f); p[subLevel] = 0.45f; filt(p, LP12, 500, 0.35f, 0.f, 0.3f); p[fWob] = 0.45f; p[fWobDiv] = 0; bassAmp(p, 1, 1, 0.05f); }, "Garage organ bass with a slow 1/4 'wub'." },
    { "Hoover Bass", 7, T90s | TUkg, [](P p) { bass(p, 0.12f); osc1(p, Saw, 0.6f, 0, 5, 0.7f); osc2(p, Pulse, 0.4f, -1); filt(p, LP12, 2500, 0.1f); chorus(p, 2, 0.6f); bassAmp(p, 1, 1, 0.1f); p[bassMono] = 1; }, "Wide 90s rave unison bass (bass stays mono)." },
    { "Tech Sub Pluck", 7, TTech, [](P p) { bass(p, 0.02f); osc1(p, Tri, 0.8f); p[subLevel] = 0.3f; p[blip] = 1.f; bassAmp(p, 0.25f, 0.f, 0.04f); }, "Triangle sub with a click: tight tech house low end." },
    { "Minimal Bass", 7, TTech, [](P p) { bass(p, 0.02f); osc1(p, Square, 0.5f); osc2(p, Sine, 0.6f, -1); filt(p, LP24, 300, 0.4f, 0.4f, 0.3f); fenv(p, 0.001f, 0.08f, 0, 0.05f); bassAmp(p, 0.2f, 0.f); }, "Dry, clicky minimal bass." },
    };
    return L;
}

inline void applyPreset(int index, float* p, const float* gainsDb = nullptr) {
    const auto& L = factoryPresets();
    if (index < 0 || index >= (int) L.size()) return;
    const ParamInfo* t = paramTable();
    float keepVol = p[volume];
    for (int i = 0; i < kNumParams; ++i) p[i] = t[i].def;
    p[roomSpace] = (float) L[(size_t) index].room; // a sound plays in its own room unless moved
    L[(size_t) index].fn(p);
    if (L[(size_t) index].room == 7) { // Basement: basses get weight you can hear on small speakers too
        p[vDrive] = std::max(p[vDrive], 0.3f);
        if (p[subLevel] > 0.f) p[subLevel] = std::min(1.f, p[subLevel] * 1.3f + 0.1f);
    }
    p[volume] = keepVol;
    if (gainsDb) p[gain] += gainsDb[index];
}

} // namespace hos
