#include "PluginProcessor.h"
#include "PluginEditor.h"

using namespace hos;

juce::AudioProcessorValueTreeState::ParameterLayout HouseProcessor::createLayout() {
    juce::AudioProcessorValueTreeState::ParameterLayout layout;
    const ParamInfo* t = paramTable();
    for (int i = 0; i < kNumParams; ++i) {
        const auto& pi = t[i];
        juce::ParameterID id { pi.id, 1 };
        switch (pi.kind) {
            case 2: {
                juce::String idS(pi.id);
                auto attr = juce::AudioParameterIntAttributes().withStringFromValueFunction([idS](int v, int) {
                    if (idS.endsWith("Semi")) return (v > 0 ? "+" : "") + juce::String(v) + " st";
                    if (idS.endsWith("Oct")) return (v > 0 ? "+" : "") + juce::String(v) + " oct";
                    return juce::String(v); });
                layout.add(std::make_unique<juce::AudioParameterInt>(id, pi.label, (int) pi.min, (int) pi.max, (int) pi.def, attr));
                break;
            }
            case 3: layout.add(std::make_unique<juce::AudioParameterBool>(id, pi.label, pi.def > 0.5f)); break;
            case 4: {
                int n = 0; auto names = choiceNames(i, n); juce::StringArray sa;
                for (int k = 0; k < n; ++k) sa.add(names[k]);
                layout.add(std::make_unique<juce::AudioParameterChoice>(id, pi.label, sa, (int) pi.def));
                break;
            }
            case 1: {
                juce::NormalisableRange<float> r(pi.min, pi.max);
                r.setSkewForCentre(std::sqrt(pi.min * pi.max));
                bool hz = pi.max > 100.f;
                bool ratio = juce::String(pi.id).contains("Ratio");
                auto attr = juce::AudioParameterFloatAttributes().withStringFromValueFunction([hz, ratio](float v, int) {
                    if (ratio) return juce::String(v, 2) + " x";
                    if (hz) return v >= 1000.f ? juce::String(v / 1000.f, 1) + " kHz" : juce::String((int) std::round(v)) + " Hz";
                    return v >= 1.f ? juce::String(v, 2) + " s" : juce::String((int) std::round(v * 1000.f)) + " ms"; });
                layout.add(std::make_unique<juce::AudioParameterFloat>(id, pi.label, r, pi.def, attr));
                break;
            }
            default: {
                // units a musician reads: % for 0-1 amounts, dB, semitones, cents
                juce::String idS(pi.id); int unit = 0; // 0 plain, 1 percent, 2 dB, 3 semitones, 4 cents
                if (idS == "gain" || idS == "presence" || idS == "volume") unit = 2;
                else if (idS == "blip") unit = 3;
                else if (idS.endsWith("Fine") || idS == "wow" || idS == "flutter") unit = 4;
                else if (pi.min >= 0.f && pi.max <= 1.f) unit = 1;
                else if (idS == "fEnv") unit = 5;
                else if (idS == "width") unit = 6;
                auto attr = juce::AudioParameterFloatAttributes().withStringFromValueFunction([unit](float v, int) {
                    switch (unit) {
                        case 1: return juce::String((int) std::round(v * 100.f)) + "%";
                        case 2: return (v > 0.05f ? "+" : "") + juce::String(v, 1) + " dB";
                        case 3: return juce::String(v, 1) + " st";
                        case 4: return juce::String(v, 1) + " ct";
                        case 5: return (v > 0.005f ? "+" : "") + juce::String((int) std::round(v * 100.f)) + "%";
                        case 6: return juce::String((int) std::round(v * 100.f)) + "%";
                        default: return juce::String(v, 2);
                    } });
                layout.add(std::make_unique<juce::AudioParameterFloat>(id, pi.label, juce::NormalisableRange<float>(pi.min, pi.max, 0.0f), pi.def, attr));
            }
        }
    }
    juce::StringArray names; for (auto& p : factoryPresets()) names.add(p.name);
    layout.add(std::make_unique<juce::AudioParameterChoice>(juce::ParameterID { "preset", 1 }, "Preset", names, 0));
    return layout;
}

HouseProcessor::HouseProcessor()
    : AudioProcessor(BusesProperties().withOutput("Output", juce::AudioChannelSet::stereo(), true)),
      apvts(*this, nullptr, "HOUSE", createLayout()) {
    const ParamInfo* t = paramTable();
    for (int i = 0; i < kNumParams; ++i) raw[(size_t) i] = apvts.getRawParameterValue(t[i].id);
    apvts.addParameterListener("preset", this);
    loadFavorites();
    for (int r = 0; r < 8; ++r) { const auto& L = factoryPresets(); for (int i = 0; i < (int) L.size(); ++i) if (L[(size_t) i].room == r) { morphPreset[(size_t) r] = i; break; } }
    loadFactoryPreset(0);
    missing = !bank->hasRoot();
    syncPacks();
    // Load the other pianos in the background too (about 40 MB of FLAC, ~1 s on one core), so automating the
    // Piano or Preset parameter never lands on a piano that is not loaded yet.
    if (!missing) for (int i = 1; i < kNumInst; ++i) bank->request(i, [](const SamplePack*) {});
    startTimerHz(15);
}
HouseProcessor::~HouseProcessor() { stopTimer(); apvts.removeParameterListener("preset", this); cancelPendingUpdate(); }

bool HouseProcessor::isBusesLayoutSupported(const BusesLayout& l) const {
    return l.getMainOutputChannelSet() == juce::AudioChannelSet::stereo();
}

// Hands loaded packs to the engine and asks the bank for the piano the current sound needs.
void HouseProcessor::syncPacks() {
    int inst = (int) raw[(size_t) smpInst]->load();
    bool busy = false;
    for (int i = 1; i < kNumInst; ++i) {
        if (auto* pk = bank->get(i)) { if (engine.packs[i].load() != pk) engine.setPack(i, pk); }
        else if (i == inst && !missing) {
            if (bank->hasFailed(i)) { missing = true; continue; } // shown on the sign board; never retried in a loop
            bank->request(i, [](const SamplePack*) {}); busy = true;
        }
    }
    loadingNow = busy;
}

void HouseProcessor::prepareToPlay(double sr, int) {
    engine.prepare(sr);
    int inst = (int) raw[(size_t) smpInst]->load();
    if (inst > 0 && !missing) engine.setPack(inst, bank->loadNow(inst)); // offline renders must not start silent
}

void HouseProcessor::processBlock(juce::AudioBuffer<float>& buffer, juce::MidiBuffer& midi) {
    juce::ScopedNoDenormals noDenormals;
    for (int i = 0; i < kNumParams; ++i) snapshot[i] = raw[(size_t) i]->load();
    engine.setParams(snapshot);
    if (auto* ph = getPlayHead()) {
        if (auto pos = ph->getPosition()) {
            double bpm = pos->getBpm().orFallback(120.0);
            engine.setTransport(bpm, pos->getPpqPosition().orFallback(0.0), pos->getIsPlaying());
            bpmNow = bpm;
        }
    }
    buffer.clear();
    if (isNonRealtime()) { // offline export: a piano switched by automation must be loaded before its notes play
        int inst = (int) snapshot[smpInst];
        if (inst > 0 && !missing && engine.packs[inst].load() == nullptr) engine.setPack(inst, bank->loadNow(inst));
    }
    float* L = buffer.getWritePointer(0);
    float* R = buffer.getNumChannels() > 1 ? buffer.getWritePointer(1) : L;
    int pos = 0, n = buffer.getNumSamples();
    keyboardState.processNextMidiBuffer(midi, 0, n, true);
    if (previewOn.load()) { // the door's play button: inject the progression at the host tempo
        double beatsPerSample = bpmNow.load() / 60.0 / getSampleRate(), b0 = previewBeat, b1 = b0 + beatsPerSample * n;
        bool stop = previewStopReq.exchange(false) || b0 >= 16.0;
        for (auto& cn : previewNotes) {
            if (!stop && cn.beat >= b0 && cn.beat < b1) { midi.addEvent(juce::MidiMessage::noteOn(16, cn.note, (juce::uint8) cn.vel), (int) ((cn.beat - b0) / beatsPerSample)); }
            double e = cn.beat + cn.len;
            if (stop ? (cn.beat < b0 && e >= b0) : (e >= b0 && e < b1)) midi.addEvent(juce::MidiMessage::noteOff(16, cn.note), stop ? 0 : (int) ((e - b0) / beatsPerSample));
        }
        previewBeat = b1;
        if (stop) previewOn = false;
    }
    for (const auto meta : midi) {
        int t = juce::jlimit(0, n, meta.samplePosition);
        if (t > pos) { engine.render(L + pos, R + pos, t - pos); pos = t; }
        const auto m = meta.getMessage();
        if (m.isNoteOn()) { engine.noteOn(m.getNoteNumber(), m.getFloatVelocity());
            if (m.getChannel() != 16) { auto& w = pcWeight[(size_t) (m.getNoteNumber() % 12)]; w.store(std::min(64.f, w.load() + 0.5f + m.getFloatVelocity())); } int w = noteWrite.load(); noteEvents[(size_t) (w % 64)] = { m.getNoteNumber(), m.getFloatVelocity() }; noteWrite.store(w + 1); }
        else if (m.isNoteOff()) engine.noteOff(m.getNoteNumber());
        else if (m.isPitchWheel()) engine.pitchBend((m.getPitchWheelValue() - 8192) / 8192.f * 2.f);
        else if (m.isController()) {
            int cc = m.getControllerNumber();
            if (cc == 64) engine.sustain(m.getControllerValue() >= 64);
            else if (cc == 120 || cc == 123) engine.allNotesOff();
        } else if (m.isAllNotesOff() || m.isAllSoundOff()) engine.allNotesOff();
    }
    if (pos < n) engine.render(L + pos, R + pos, n - pos);
    meterPump = engine.pumpGainNow(); meterWobble = engine.wobbleNow(); meterVoices = engine.activeVoices(); meterBeat = engine.beatNow();
    for (auto& w : pcWeight) w.store(w.load() * 0.9995f); // older notes count less (about a minute to fade)
    float pk = buffer.getMagnitude(0, n);
    level.store(std::max(pk, level.load() * 0.9f));
    midi.clear();
}

const juce::String HouseProcessor::getProgramName(int index) {
    const auto& L = factoryPresets();
    return index >= 0 && index < (int) L.size() ? juce::String(L[(size_t) index].name) : juce::String();
}

void HouseProcessor::setAllParams(const float* values, bool includeGlobals) {
    applyingPreset = true;
    const ParamInfo* t = paramTable();
    for (int i = 0; i < kNumParams; ++i) {
        if (!includeGlobals && isGlobalParam(i)) continue;
        if (auto* p = apvts.getParameter(t[i].id)) p->setValueNotifyingHost(p->convertTo0to1(values[i]));
    }
    applyingPreset = false;
}

void HouseProcessor::loadFactoryPreset(int index) {
    const auto& L = factoryPresets();
    if (index < 0 || index >= (int) L.size()) return;
    if (!juce::MessageManager::getInstance()->isThisTheMessageThread()) { pendingPreset = index; triggerAsyncUpdate(); return; }
    float v[kNumParams];
    for (int i = 0; i < kNumParams; ++i) v[i] = raw[(size_t) i]->load();
    applyPreset(index, v, kPresetGainsDb);
    setAllParams(v, false);
    currentPreset = index; presetName = L[(size_t) index].name;
    if (auto* pp = apvts.getParameter("preset")) { applyingPreset = true; pp->setValueNotifyingHost(pp->convertTo0to1((float) index)); applyingPreset = false; }
    notifyUi();
}

// Surprise: nudges tone, wobble, space and envelope around the current preset. Never changes the
// instrument, tuning, mono/bass settings or loudness, so the result stays usable in the same song.
void HouseProcessor::surprise() {
    float v[kNumParams];
    for (int i = 0; i < kNumParams; ++i) v[i] = raw[(size_t) i]->load();
    pushUndo();
    applyPreset(currentPreset, v, kPresetGainsDb);
    auto nudge = [&](int id, float amt) {
        const auto& pi = paramTable()[id];
        float x = v[id] + (rng.nextFloat() * 2.f - 1.f) * amt * (pi.max - pi.min);
        v[id] = juce::jlimit(pi.min, pi.max, x);
    };
    auto nudgeLog = [&](int id, float octaves) { const auto& pi = paramTable()[id]; v[id] = juce::jlimit(pi.min, pi.max, v[id] * std::exp2((rng.nextFloat() * 2.f - 1.f) * octaves)); };
    nudge(presence, 0.15f); nudge(mTone, 0.15f); nudge(mWarmth, 0.15f);
    if (v[fCut] < 19999.f) nudgeLog(fCut, 0.6f);
    nudgeLog(aD, 0.4f); nudgeLog(aR, 0.4f); nudgeLog(eD, 0.4f);
    nudge(fRes, 0.08f);
    if (rng.nextFloat() < 0.4f) { v[chMode] = (float) rng.nextInt(4); v[chMix] = 0.2f + 0.4f * rng.nextFloat(); }
    if (rng.nextFloat() < 0.35f) v[mWobble] = 0.15f + 0.3f * rng.nextFloat();
    v[rvMix] = juce::jlimit(0.f, 0.35f, v[rvMix] + 0.15f * (rng.nextFloat() - 0.4f));
    v[dlMix] = juce::jlimit(0.f, 0.25f, v[dlMix] + 0.12f * (rng.nextFloat() - 0.6f));
    if (v[smpInst] > 0.5f && rng.nextFloat() < 0.3f) { v[s2Level] = 0.2f + 0.3f * rng.nextFloat(); v[s2Semi] = rng.nextBool() ? 12.f : 0.f; v[s2Fine] = v[s2Semi] > 0 ? 0.f : 8.f; }
    setAllParams(v, false);
    presetName = juce::String(factoryPresets()[(size_t) currentPreset].name) + " *";
    if (onPresetChanged) onPresetChanged();
}

// The editor is told on the message thread only; hosts may restore state from another thread.
void HouseProcessor::notifyUi() {
    if (juce::MessageManager::getInstance()->isThisTheMessageThread()) { syncPacks(); if (onPresetChanged) onPresetChanged(); }
    else { uiDirty = true; triggerAsyncUpdate(); }
}

HouseProcessor::Snap HouseProcessor::snapNow() {
    Snap s; s.v.resize(kNumParams); for (int i = 0; i < kNumParams; ++i) s.v[(size_t) i] = raw[(size_t) i]->load();
    s.name = presetName; s.preset = currentPreset; return s;
}
void HouseProcessor::applySnap(const Snap& s) {
    setAllParams(s.v.data(), false);
    presetName = s.name; currentPreset = s.preset;
    syncPacks();
    if (onPresetChanged) onPresetChanged();
}
bool HouseProcessor::undo() {
    if (history.empty()) return false;
    future.push_back(snapNow()); auto s = history.back(); history.pop_back(); applySnap(s); return true;
}
bool HouseProcessor::redo() {
    if (future.empty()) return false;
    history.push_back(snapNow()); auto s = future.back(); future.pop_back(); applySnap(s); return true;
}
void HouseProcessor::toggleAB() {
    ab[abSlot] = snapNow(); abUsed[abSlot] = true;
    abSlot ^= 1;
    if (!abUsed[abSlot]) { ab[abSlot] = ab[abSlot ^ 1]; abUsed[abSlot] = true; } // B starts as a copy of A
    applySnap(ab[abSlot]);
}

// ---- floor-plan morphing -----------------------------------------------------------------
// Rooms sit on the plan like the windows: 4 across, 2 floors. Weight = 1/distance^3, so standing in a room
// plays that room's sound almost exactly and doorways blend.
void HouseProcessor::morphWeights(float x, float y, float w[8]) {
    float sum = 0;
    for (int i = 0; i < 8; ++i) {
        float cx = ((i % 4) + 0.5f) / 4.f, cy = ((i / 4) + 0.5f) / 2.f;
        float dx = (x - cx) * 4.f, dy = (y - cy) * 2.f; // in room units
        float d = std::sqrt(dx * dx + dy * dy);
        w[i] = 1.f / (d * d * d + 1e-3f); sum += w[i];
    }
    for (int i = 0; i < 8; ++i) w[i] /= sum;
}
void HouseProcessor::setMorphPoint(float x, float y) {
    morphX = juce::jlimit(0.f, 1.f, x); morphY = juce::jlimit(0.f, 1.f, y);
    float w[8]; morphWeights(morphX, morphY, w);
    const ParamInfo* t = paramTable();
    float out[kNumParams] {}; float src[8][kNumParams];
    int nearest = 0; for (int i = 1; i < 8; ++i) if (w[i] > w[nearest]) nearest = i;
    for (int r = 0; r < 8; ++r) { for (int i = 0; i < kNumParams; ++i) src[r][i] = t[i].def; applyPreset(morphPreset[(size_t) r], src[r], kPresetGainsDb); }
    for (int i = 0; i < kNumParams; ++i) {
        if (t[i].kind >= 2) { out[i] = src[nearest][i]; continue; } // switches and choices: nearest room wins
        double acc = 0;
        for (int r = 0; r < 8; ++r) acc += w[r] * (t[i].kind == 1 ? std::log(std::max(1e-6f, src[r][i])) : src[r][i]);
        out[i] = (float) (t[i].kind == 1 ? std::exp(acc) : acc);
    }
    out[volume] = raw[(size_t) volume]->load();
    setAllParams(out, false);
    // name: the two strongest rooms
    int a = nearest, b = a == 0 ? 1 : 0; for (int i = 0; i < 8; ++i) if (i != a && w[i] > w[b]) b = i;
    const auto& L = factoryPresets();
    presetName = w[a] > 0.9f ? juce::String(L[(size_t) morphPreset[(size_t) a]].name)
               : juce::String(L[(size_t) morphPreset[(size_t) a]].name) + " / " + L[(size_t) morphPreset[(size_t) b]].name;
    currentPreset = morphPreset[(size_t) a];
    syncPacks();
    if (onPresetChanged) onPresetChanged();
}

// ---- chord preview + key detection --------------------------------------------------------
void HouseProcessor::startPreview(int prog, int groove, int key) {
    stopPreview();
    previewNotes = buildChords(prog, groove, key);
    previewBeat = 0; previewStopReq = false; previewOn = true;
}
void HouseProcessor::stopPreview() { if (previewOn) previewStopReq = true; }
KeyGuess HouseProcessor::guessKey() const {
    std::array<float, 12> pc {}; for (int i = 0; i < 12; ++i) pc[(size_t) i] = pcWeight[(size_t) i].load();
    return detectKey(pc);
}

// ---- the user's own sounds: one small JSON file each, in ~/Library/Application Support/House of Sounds/My Sounds
juce::Array<juce::File> HouseProcessor::userPresets() const {
    auto a = userFolder().getChildFile("My Sounds").findChildFiles(juce::File::findFiles, false, "*.hos");
    a.sort();
    return a;
}
bool HouseProcessor::saveUserPreset(const juce::String& name) {
    auto clean = juce::File::createLegalFileName(name.trim());
    if (clean.isEmpty()) return false;
    auto* obj = new juce::DynamicObject();
    obj->setProperty("name", name.trim()); obj->setProperty("format", 1);
    obj->setProperty("basedOn", juce::String(factoryPresets()[(size_t) currentPreset].name));
    auto* ps = new juce::DynamicObject();
    const ParamInfo* t = paramTable();
    for (int i = 0; i < kNumParams; ++i) if (!isGlobalParam(i)) ps->setProperty(t[i].id, raw[(size_t) i]->load());
    obj->setProperty("params", juce::var(ps));
    auto dir = userFolder().getChildFile("My Sounds"); dir.createDirectory();
    bool ok = dir.getChildFile(clean + ".hos").replaceWithText(juce::JSON::toString(juce::var(obj)));
    if (ok) { presetName = name.trim(); if (onPresetChanged) onPresetChanged(); }
    return ok;
}
bool HouseProcessor::loadUserPreset(const juce::File& f) {
    auto v = juce::JSON::parse(f.loadFileAsString());
    auto* ps = v["params"].getDynamicObject();
    if (!ps) return false; // not a House of Sounds file: leave everything as it is
    const ParamInfo* t = paramTable();
    float vals[kNumParams];
    for (int i = 0; i < kNumParams; ++i) {
        vals[i] = raw[(size_t) i]->load();
        if (isGlobalParam(i)) continue;
        vals[i] = t[i].def;
        if (ps->hasProperty(t[i].id)) vals[i] = juce::jlimit(t[i].min, t[i].max, (float) (double) ps->getProperty(t[i].id)); // out-of-range values are clamped
    }
    setAllParams(vals, false);
    presetName = v["name"].toString().isEmpty() ? f.getFileNameWithoutExtension() : v["name"].toString();
    syncPacks();
    if (onPresetChanged) onPresetChanged();
    return true;
}

void HouseProcessor::parameterChanged(const juce::String& id, float v) {
    if (id == "preset" && !applyingPreset) { pendingPreset = (int) std::round(v); triggerAsyncUpdate(); }
}
void HouseProcessor::handleAsyncUpdate() {
    if (uiDirty.exchange(false)) { syncPacks(); if (onPresetChanged) onPresetChanged(); }
    int p = pendingPreset.exchange(-1);
    if (p >= 0 && p != currentPreset) loadFactoryPreset(p);
    else if (p >= 0 && onPresetChanged) onPresetChanged();
}

juce::File HouseProcessor::userFolder() {
#if JUCE_MAC
    auto f = juce::File::getSpecialLocation(juce::File::userApplicationDataDirectory).getChildFile("Application Support/House of Sounds");
#else
    auto f = juce::File::getSpecialLocation(juce::File::userApplicationDataDirectory).getChildFile("House of Sounds");
#endif
    f.createDirectory();
    return f;
}

void HouseProcessor::loadFavorites() {
    favorites.clear();
    favorites.addLines(userFolder().getChildFile("favorites.txt").loadFileAsString());
    favorites.removeEmptyStrings();
}
void HouseProcessor::toggleFavorite(const juce::String& name) {
    if (favorites.contains(name)) favorites.removeString(name); else favorites.add(name);
    userFolder().getChildFile("favorites.txt").replaceWithText(favorites.joinIntoString("\n"));
}

void HouseProcessor::getStateInformation(juce::MemoryBlock& dest) {
    auto state = apvts.copyState();
    state.setProperty("presetName", presetName, nullptr);
    state.setProperty("presetIndex", currentPreset, nullptr);
    state.setProperty("uiRoom", uiRoom, nullptr); state.setProperty("uiTags", uiTags, nullptr); state.setProperty("uiScroll", uiScroll, nullptr);
    state.setProperty("uiFav", uiFav, nullptr); state.setProperty("uiMine", uiMine, nullptr); state.setProperty("uiSearch", uiSearch, nullptr);
    juce::String mp; for (int r = 0; r < 8; ++r) mp << morphPreset[(size_t) r] << " ";
    state.setProperty("morph", mp.trim(), nullptr); state.setProperty("morphX", morphX, nullptr); state.setProperty("morphY", morphY, nullptr);
    if (auto xml = state.createXml()) copyXmlToBinary(*xml, dest);
}
void HouseProcessor::setStateInformation(const void* data, int size) {
    if (auto xml = getXmlFromBinary(data, size)) {
        if (xml->hasTagName(apvts.state.getType())) {
            cancelPendingUpdate(); pendingPreset = -1; // a queued preset change must not overwrite the restored state
            applyingPreset = true;
            apvts.replaceState(juce::ValueTree::fromXml(*xml));
            // Push every value explicitly: replaceState skips parameters whose stored value looks unchanged (pluginval test, Halo L-015).
            for (auto* prm : getParameters())
                if (auto* rp = dynamic_cast<juce::RangedAudioParameter*>(prm)) {
                    auto v = apvts.state.getChildWithProperty("id", rp->getParameterID()).getProperty("value");
                    if (!v.isVoid()) rp->setValueNotifyingHost(rp->convertTo0to1((float) (double) v));
                }
            applyingPreset = false;
            presetName = apvts.state.getProperty("presetName", presetName).toString();
            currentPreset = juce::jlimit(0, getNumPrograms() - 1, (int) apvts.state.getProperty("presetIndex", currentPreset));
            uiRoom = juce::jlimit(0, 7, (int) apvts.state.getProperty("uiRoom", uiRoom)); uiTags = (int) apvts.state.getProperty("uiTags", uiTags) & 31;
            uiScroll = juce::jmax(0, (int) apvts.state.getProperty("uiScroll", uiScroll));
            uiFav = (bool) apvts.state.getProperty("uiFav", uiFav); uiMine = (bool) apvts.state.getProperty("uiMine", uiMine);
            uiSearch = apvts.state.getProperty("uiSearch", uiSearch).toString().substring(0, 64);
            auto mp = juce::StringArray::fromTokens(apvts.state.getProperty("morph", "").toString(), " ", "");
            if (mp.size() == 8) for (int r = 0; r < 8; ++r) morphPreset[(size_t) r] = juce::jlimit(0, getNumPrograms() - 1, mp[r].getIntValue());
            morphX = juce::jlimit(0.f, 1.f, (float) apvts.state.getProperty("morphX", morphX)); morphY = juce::jlimit(0.f, 1.f, (float) apvts.state.getProperty("morphY", morphY));
            notifyUi();
        }
    }
}

juce::AudioProcessor* JUCE_CALLTYPE createPluginFilter() { return new HouseProcessor(); }
