// House of Sounds -- loads the piano sample packs (FLAC + map.txt) once per process, shared by all instances.
// Packs load lazily, one instrument at a time, on a background thread, so the plugin opens fast.
#pragma once
#include <juce_audio_formats/juce_audio_formats.h>
#include "HouseEngine.h"
#include <mutex>
#include <memory>
#include <future>
#include <map>

namespace hos {

static const char* const kPackFolders[kNumInst] = { "", "Grand", "Upright", "Wurli", "CP80", "Pianet" };

class SampleBank {
public:
    SampleBank() { formats.registerBasicFormats(); }
    ~SampleBank() { pool.removeAllJobs(true, 10000); }

    static juce::File findRoot() {
        juce::Array<juce::File> tries;
        auto env = juce::SystemStats::getEnvironmentVariable("HOS_SAMPLES", {});
        if (env.isNotEmpty()) tries.add(juce::File(env));
        auto exe = juce::File::getSpecialLocation(juce::File::currentExecutableFile);
        tries.add(exe.getParentDirectory().getParentDirectory().getChildFile("Resources/Samples")); // inside a Mac bundle
        tries.add(exe.getParentDirectory().getChildFile("Samples"));
#if JUCE_MAC
        tries.add(juce::File::getSpecialLocation(juce::File::userApplicationDataDirectory).getChildFile("Application Support/House of Sounds/Samples"));
#endif
        for (auto& f : tries) if (f.getChildFile("Grand/map.txt").existsAsFile()) return f;
        return {};
    }

    bool hasRoot() { std::lock_guard<std::mutex> g(m); if (!rootChecked) { root = findRoot(); rootChecked = true; } return root.isDirectory(); }
    const SamplePack* get(int inst) { std::lock_guard<std::mutex> g(m); return inst > 0 && inst < kNumInst ? packs[inst].get() : nullptr; }
    bool isLoading(int inst) { std::lock_guard<std::mutex> g(m); return inst > 0 && inst < kNumInst && loading[inst]; }
    bool hasFailed(int inst) { std::lock_guard<std::mutex> g(m); return inst > 0 && inst < kNumInst && failed[inst]; }

    // Calls done(pack) on the loader thread when ready (or right away if already loaded).
    void request(int inst, std::function<void(const SamplePack*)> done) {
        if (inst <= 0 || inst >= kNumInst) return;
        {
            std::lock_guard<std::mutex> g(m);
            if (packs[inst] || failed[inst]) { auto* pk = packs[inst].get(); done(pk); return; } // a failed pack is not retried
            waiters[inst].push_back(std::move(done));
            if (loading[inst]) return;
            loading[inst] = true;
        }
        pool.addJob([this, inst] { finish(inst, loadPack(inst)); });
    }

    // Blocking load (tests, offline render).
    const SamplePack* loadNow(int inst) {
        if (auto* pk = get(inst)) return pk;
        std::promise<const SamplePack*> pr; auto fu = pr.get_future();
        request(inst, [&pr](const SamplePack* pk) { pr.set_value(pk); });
        return fu.get();
    }

private:
    std::mutex m;
    juce::AudioFormatManager formats;
    juce::ThreadPool pool { 1 };
    juce::File root; bool rootChecked = false;
    std::unique_ptr<SamplePack> packs[kNumInst];
    bool loading[kNumInst] {}, failed[kNumInst] {};
    std::vector<std::function<void(const SamplePack*)>> waiters[kNumInst];

    void finish(int inst, std::unique_ptr<SamplePack> pk) {
        std::vector<std::function<void(const SamplePack*)>> w;
        const SamplePack* raw = nullptr;
        {
            std::lock_guard<std::mutex> g(m);
            loading[inst] = false;
            if (pk) packs[inst] = std::move(pk); else failed[inst] = true;
            raw = packs[inst].get();
            w.swap(waiters[inst]);
        }
        for (auto& f : w) f(raw); // nullptr if the samples are missing: the piano layer stays silent
    }

    std::unique_ptr<SamplePack> loadPack(int inst) {
        if (!hasRoot()) return nullptr;
        auto dir = root.getChildFile(kPackFolders[inst]);
        juce::StringArray lines; lines.addLines(dir.getChildFile("map.txt").loadFileAsString());
        auto pk = std::make_unique<SamplePack>();
        std::map<juce::String, int> fileIndex;
        for (auto& ln : lines) {
            auto t = juce::StringArray::fromTokens(ln, " ", "");
            t.removeEmptyStrings();
            if (t.size() < 8) continue;
            SampleRegion r;
            r.lokey = t[1].getIntValue(); r.hikey = t[2].getIntValue(); r.lovel = t[3].getIntValue(); r.hivel = t[4].getIntValue();
            r.root = t[5].getIntValue(); r.tune = t[6].getFloatValue(); r.gain = dbLin(t[7].getFloatValue());
            if (r.lokey > r.hikey || r.lovel > r.hivel) continue; // malformed line
            auto it = fileIndex.find(t[0]);
            int idx;
            if (it == fileIndex.end()) {
                std::unique_ptr<juce::AudioFormatReader> rd(formats.createReaderFor(dir.getChildFile(t[0])));
                if (!rd || rd->lengthInSamples <= 0 || rd->lengthInSamples > 44100 * 60) continue;
                juce::AudioBuffer<float> buf(1, (int) rd->lengthInSamples);
                rd->read(&buf, 0, (int) rd->lengthInSamples, 0, true, false);
                std::vector<int16_t> pcm((size_t) buf.getNumSamples());
                auto* s = buf.getReadPointer(0);
                for (size_t i = 0; i < pcm.size(); ++i) pcm[i] = (int16_t) juce::jlimit(-32767.f, 32767.f, s[i] * 32767.f);
                idx = (int) pk->pcm.size(); pk->pcm.push_back(std::move(pcm));
                fileIndex[t[0]] = idx;
                rates.push_back(rd->sampleRate);
            } else idx = it->second;
            r.data = nullptr; r.len = (int) pk->pcm[(size_t) idx].size(); r.rate = rates[(size_t) idx];
            regionFile.push_back(idx);
            pk->regions.push_back(r);
        }
        for (size_t i = 0; i < pk->regions.size(); ++i) {
            auto& r = pk->regions[i];
            r.data = pk->pcm[(size_t) regionFile[i]].data(); // vectors no longer move
            // level of the note's body (0.1-0.4 s), not its hammer: Soft Hit matches bodies across velocity layers
            int a0 = std::min(r.len, (int) (0.1 * r.rate)), n = std::min(r.len, (int) (0.4 * r.rate)); double acc = 0;
            for (int k = a0; k < n; ++k) { double x = r.data[k] / 32768.0; acc += x * x; }
            r.rms = (float) std::sqrt(acc / std::max(1, n - a0)) * r.gain + 1e-6f;
        }
        regionFile.clear(); rates.clear();
        if (pk->regions.empty()) return nullptr;
        return pk;
    }
    std::vector<int> regionFile; std::vector<double> rates; // scratch, loader thread only
};

} // namespace hos
