# House of Sounds

A free house-music instrument for FL Studio (Mac, VST3 + AU): pianos, electric pianos, organs, stabs and basses.

- 83 sounds in 8 rooms (Living Room, Piano House, Bouncy Keys, Studio, Chill Keys, Shaky Keys, Organs & Chords, Basement).
- Real sampled pianos (Salamander grand, Kawai upright, Wurlitzer, CP80, Pianet) plus a synth engine for organs, stabs and basses.
- Eight knobs on every sound: Tone, Warmth, Wobble (the "shaky" knob), Pump (tempo-synced sidechain), Space, Drive, Age, Soft hit; plus Room sound and a floor plan that blends rooms.
- Surprise button, style tags, favorites, and chord progressions you drag out of the front door as MIDI.

Download: [latest build](https://github.com/YashiBoi/house-of-sounds/releases/tag/latest). Easiest: House of Sounds Installer.pkg: double-click; if blocked, System Settings > Privacy & Security > Open Anyway (no Terminal). Credits: CREDITS.txt.

Build: `cmake -B build -G Xcode && cmake --build build --config Release`. Tests: `build/.../hos_tests` from the repo root.
