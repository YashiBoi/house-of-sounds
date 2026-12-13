#include "PluginEditor.h"
#include "BinaryData.h"

using namespace hos;

// ================================================================== look
HouseLook::HouseLook() {
    medFace = juce::Typeface::createSystemTypefaceFor(BinaryData::IBMPlexSansCondensedMedium_ttf, BinaryData::IBMPlexSansCondensedMedium_ttfSize);
    semiFace = juce::Typeface::createSystemTypefaceFor(BinaryData::IBMPlexSansCondensedSemiBold_ttf, BinaryData::IBMPlexSansCondensedSemiBold_ttfSize);
    monoFace = juce::Typeface::createSystemTypefaceFor(BinaryData::IBMPlexMonoMedium_ttf, BinaryData::IBMPlexMonoMedium_ttfSize);
    setDefaultSansSerifTypeface(medFace);
    setColour(juce::ListBox::backgroundColourId, juce::Colours::transparentBlack);
    setColour(juce::ComboBox::textColourId, ui::ink);
    setColour(juce::PopupMenu::backgroundColourId, ui::night);
    setColour(juce::PopupMenu::textColourId, ui::ink);
    setColour(juce::PopupMenu::highlightedBackgroundColourId, ui::lamp);
    setColour(juce::PopupMenu::highlightedTextColourId, ui::night);
    setColour(juce::Label::textColourId, ui::ink);
    setColour(juce::ScrollBar::thumbColourId, ui::dim.withAlpha(0.5f));
    setColour(juce::Slider::textBoxTextColourId, ui::ink);
    setColour(juce::Slider::textBoxOutlineColourId, juce::Colours::transparentBlack);
    setColour(juce::TooltipWindow::textColourId, ui::night);
    setColour(juce::MidiKeyboardComponent::keyDownOverlayColourId, ui::lamp);
    setColour(juce::MidiKeyboardComponent::mouseOverKeyOverlayColourId, ui::lamp.withAlpha(0.35f));
    setColour(juce::MidiKeyboardComponent::whiteNoteColourId, ui::ink);
    setColour(juce::MidiKeyboardComponent::blackNoteColourId, ui::brick);
    setColour(juce::MidiKeyboardComponent::keySeparatorLineColourId, ui::line);
    setColour(juce::MidiKeyboardComponent::shadowColourId, juce::Colours::transparentBlack);
}

void HouseLook::drawRotarySlider(juce::Graphics& g, int x, int y, int w, int h, float pos, float a0, float a1, juce::Slider& s) {
    auto b = juce::Rectangle<float>((float) x, (float) y, (float) w, (float) h).reduced(4.f);
    float d = std::min(b.getWidth(), b.getHeight()); auto c = b.getCentre();
    auto r = juce::Rectangle<float>(d, d).withCentre(c);
    float ang = a0 + pos * (a1 - a0);
    // scale: 11 ticks, longer at 0, 50 and 100 (reads like a printed panel)
    for (int t = 0; t <= 10; ++t) {
        float ta = a0 + (a1 - a0) * t / 10.f; bool major = t % 5 == 0;
        auto p1 = c.getPointOnCircumference(d * 0.5f + 2.f, ta), p2 = c.getPointOnCircumference(d * 0.5f + (major ? 7.f : 4.5f), ta);
        g.setColour(ui::ink.withAlpha(major ? 0.55f : 0.3f)); g.drawLine({ p1, p2 }, 1.f);
    }
    // track
    juce::Path track; track.addCentredArc(c.x, c.y, d * 0.5f - 2.f, d * 0.5f - 2.f, 0, a0, a1, true);
    g.setColour(ui::line); g.strokePath(track, juce::PathStrokeType(3.f, juce::PathStrokeType::curved, juce::PathStrokeType::rounded));
    if (pos > 0.001f) {
        juce::Path val; val.addCentredArc(c.x, c.y, d * 0.5f - 2.f, d * 0.5f - 2.f, 0, a0, ang, true);
        g.setColour(ui::lamp); g.strokePath(val, juce::PathStrokeType(3.f, juce::PathStrokeType::curved, juce::PathStrokeType::rounded));
    }
    // body: a brass doorknob
    auto k = r.reduced(d * 0.17f);
    g.setColour(s.isMouseOverOrDragging() ? ui::ink : ui::ink.withAlpha(0.88f)); g.fillEllipse(k);
    g.setColour(ui::night);
    juce::Point<float> p1 = c.getPointOnCircumference(k.getWidth() * 0.12f, ang), p2 = c.getPointOnCircumference(k.getWidth() * 0.42f, ang);
    g.drawLine({ p1, p2 }, 2.4f);
}

void HouseLook::drawLinearSlider(juce::Graphics& g, int x, int y, int w, int h, float pos, float, float, juce::Slider::SliderStyle, juce::Slider& s) {
    float cy = y + h * 0.5f;
    g.setColour(ui::ink.withAlpha(0.25f)); g.fillRect((float) x, cy - 1.f, (float) w, 2.f);
    g.setColour(ui::ink); g.fillRect((float) x, cy - 1.5f, pos - x, 3.f);
    g.setColour(s.isMouseOverOrDragging() ? ui::lamp : ui::ink);
    g.fillRect(juce::Rectangle<float>(6.f, 14.f).withCentre({ pos, cy }));
}

void HouseLook::drawToggleButton(juce::Graphics& g, juce::ToggleButton& b, bool hl, bool) {
    auto r = b.getLocalBounds().toFloat();
    auto box = r.removeFromLeft(r.getHeight()).reduced(4.f);
    g.setColour(ui::ink); g.drawRect(box, 1.5f);
    if (b.getToggleState()) g.fillRect(box.reduced(3.f));
    g.setColour(hl ? ui::ink : ui::ink.withAlpha(0.85f)); g.setFont(text(13.f));
    g.drawText(b.getToggleState() ? "On" : "Off", r.withTrimmedLeft(4.f), juce::Justification::centredLeft);
}

void HouseLook::drawButtonBackground(juce::Graphics& g, juce::Button& b, const juce::Colour&, bool hl, bool down) {
    auto r = b.getLocalBounds().toFloat().reduced(0.5f);
    if (b.getProperties()["flat"]) { // text-only controls: a lamp underline marks "on", a faint one marks hover
        if (b.getToggleState()) { g.setColour(ui::lamp); g.fillRect(r.getX() + 2.f, r.getBottom() - 2.f, r.getWidth() - 4.f, 2.f); }
        juce::ignoreUnused(down, hl);
        return;
    }
    bool on = b.getToggleState();
    g.setColour(on ? ui::lamp : (down ? ui::line : (hl ? ui::line.brighter(0.15f) : ui::night.withAlpha(0.55f))));
    g.fillRect(r);
    g.setColour(on ? ui::lamp : ui::line.brighter(0.4f)); g.drawRect(r, 1.f);
}
void HouseLook::drawButtonText(juce::Graphics& g, juce::TextButton& b, bool hl, bool) {
    if (b.getProperties()["flat"]) {
        g.setColour(!b.isEnabled() ? ui::dim.withAlpha(0.4f) : (b.getToggleState() ? ui::lamp : (hl ? ui::ink : ui::ink.withAlpha(0.8f))));
        g.setFont(text((float) b.getProperties().getWithDefault("size", 15.0), true));
        g.drawText(b.getButtonText(), b.getLocalBounds(), juce::Justification::centred);
        return;
    }
    g.setColour(!b.isEnabled() ? ui::dim : (b.getToggleState() ? ui::night : ui::ink)); g.setFont(text(14.f, true));
    g.drawText(b.getButtonText(), b.getLocalBounds(), juce::Justification::centred);
}
void HouseLook::drawComboBox(juce::Graphics& g, int w, int h, bool, int, int, int, int, juce::ComboBox& c) {
    auto r = juce::Rectangle<float>(0, 0, (float) w, (float) h).reduced(0.5f);
    g.setColour(ui::night.withAlpha(0.6f)); g.fillRect(r);
    g.setColour(c.isMouseOver() ? ui::lamp : ui::line.brighter(0.4f)); g.drawRect(r, 1.f);
    juce::Path tri; float tx = w - 14.f, ty = h * 0.5f;
    tri.addTriangle(tx - 4, ty - 2, tx + 4, ty - 2, tx, ty + 3);
    g.setColour(ui::ink); g.fillPath(tri);
}
void HouseLook::drawPopupMenuBackground(juce::Graphics& g, int w, int h) {
    g.fillAll(ui::night); g.setColour(ui::line.brighter(0.3f)); g.drawRect(0, 0, w, h);
}
void HouseLook::drawTooltip(juce::Graphics& g, const juce::String& t, int w, int h) {
    g.fillAll(ui::ink); g.setColour(ui::night); g.setFont(text(14.f));
    g.drawFittedText(t, 8, 4, w - 16, h - 8, juce::Justification::centredLeft, 4);
}
juce::Label* HouseLook::createSliderTextBox(juce::Slider& s) {
    auto* l = LookAndFeel_V4::createSliderTextBox(s);
    l->setFont(mono(12.f)); l->setColour(juce::Label::textColourId, ui::ink);
    l->setColour(juce::Label::backgroundColourId, juce::Colours::transparentBlack); l->setColour(juce::Label::outlineColourId, juce::Colours::transparentBlack);
    l->setJustificationType(juce::Justification::centredRight);
    return l;
}
juce::Rectangle<int> HouseLook::getTooltipBounds(const juce::String& t, juce::Point<int> pos, juce::Rectangle<int> area) {
    int w = juce::jmin(320, (int) juce::GlyphArrangement::getStringWidth(text(14.f), t) + 20);
    int lines = 1 + (int) juce::GlyphArrangement::getStringWidth(text(14.f), t) / 300;
    int h = 10 + 18 * lines;
    return juce::Rectangle<int>(pos.x + 12, pos.y + 16, w, h).constrainedWithin(area);
}

// ================================================================== room windows
// One simple object per room, so a lit window tells you where you are without reading.
static juce::Path roomSilhouette(int room, juce::Rectangle<float> r) {
    juce::Path p; auto b = r.reduced(r.getWidth() * 0.18f, r.getHeight() * 0.14f);
    float x = b.getX(), y = b.getY(), w = b.getWidth(), h = b.getHeight(), fl = b.getBottom();
    switch (room) {
        case 0: p.addRectangle(x, fl - h * 0.35f, w * 0.62f, h * 0.35f); p.addRectangle(x, fl - h * 0.6f, w * 0.12f, h * 0.6f); // sofa + lamp
                p.addRectangle(x + w * 0.8f, y + h * 0.1f, w * 0.03f, h * 0.9f); p.addTriangle(x + w * 0.7f, y + h * 0.3f, x + w * 0.93f, y + h * 0.3f, x + w * 0.815f, y); break;
        case 1: p.addRectangle(x, fl - h * 0.45f, w, h * 0.18f); p.addTriangle(x + w * 0.05f, fl - h * 0.45f, x + w * 0.75f, fl - h * 0.45f, x + w * 0.2f, y); // grand piano, lid up
                p.addRectangle(x + w * 0.1f, fl - h * 0.27f, w * 0.05f, h * 0.27f); p.addRectangle(x + w * 0.85f, fl - h * 0.27f, w * 0.05f, h * 0.27f); break;
        case 2: p.addEllipse(x + w * 0.35f, y + h * 0.05f, h * 0.45f, h * 0.45f); p.addEllipse(x + w * 0.2f, fl - h * 0.08f, w * 0.6f, h * 0.08f); break; // bouncing ball + shadow
        case 3: p.addRectangle(x + w * 0.08f, y, w * 0.3f, h); p.addRectangle(x + w * 0.62f, y, w * 0.3f, h); break; // studio monitors
        case 4: p.addEllipse(x + w * 0.3f, y, w * 0.4f, h * 0.55f); p.addRectangle(x + w * 0.38f, fl - h * 0.35f, w * 0.24f, h * 0.35f); break; // plant
        case 5: for (int i = 0; i < 4; ++i) { juce::Path wv; wv.startNewSubPath(x, y + h * (0.2f + 0.2f * i)); // shaky lines
                    for (int k = 1; k <= 8; ++k) wv.lineTo(x + w * k / 8.f, y + h * (0.2f + 0.2f * i) + ((k % 2) ? -3.f : 3.f));
                    juce::PathStrokeType(2.f).createStrokedPath(wv, wv); p.addPath(wv); } break;
        case 6: for (int i = 0; i < 6; ++i) { float ph = h * (0.45f + 0.1f * (i < 3 ? i : 5 - i)); p.addRectangle(x + w * (0.08f + 0.14f * i), fl - ph, w * 0.09f, ph); } break; // organ pipes
        default: p.addEllipse(b.getCentreX() - h * 0.45f, y + h * 0.05f, h * 0.9f, h * 0.9f); break; // speaker cone (bass)
    }
    return p;
}
void RoomWindow::paint(juce::Graphics& g) {
    auto r = getLocalBounds().toFloat();
    auto glass = r.withTrimmedBottom(22.f).withSizeKeepingCentre(juce::jmin(r.getWidth() - 12.f, 128.f), r.getHeight() - 26.f);
    // frame
    g.setColour(ui::line.brighter(0.25f)); g.fillRect(glass.expanded(4.f));
    auto dark = juce::Colour(0xff1a1c22);
    g.setColour(selected ? ui::lamp : (hasMatches ? dark.interpolatedWith(ui::lamp, 0.12f) : dark)); g.fillRect(glass);
    if (selected) { // what is in the room, in silhouette against the lamp light
        g.setColour(ui::night.withAlpha(0.32f)); g.fillPath(roomSilhouette(roomIndex, glass));
        if (glow > 0.01f) { g.setColour(ui::ink.withAlpha(0.35f * glow)); g.fillRect(glass); }
    }
    // muntins (window bars)
    g.setColour(ui::line.brighter(0.25f));
    g.fillRect(glass.getCentreX() - 1.5f, glass.getY(), 3.f, glass.getHeight());
    g.fillRect(glass.getX(), glass.getCentreY() - 1.5f, glass.getWidth(), 3.f);
    if (isMouseOver() && !selected) { g.setColour(ui::ink.withAlpha(0.6f)); g.drawRect(glass.expanded(4.f), 1.5f); }
    // sill + label
    auto sill = r.removeFromBottom(22.f);
    g.setColour(ui::line.brighter(0.1f)); g.fillRect(sill.removeFromTop(4.f).withSizeKeepingCentre(glass.getWidth() + 18.f, 4.f));
    g.setColour(selected ? ui::lamp : ui::ink.withAlpha(hasMatches ? 0.9f : 0.4f));
    g.setFont(look.text(14.f, selected)); g.drawText(hos::kRooms[roomIndex], sill, juce::Justification::centred);
}

// ================================================================== preset shelf
PresetShelf::PresetShelf(HouseProcessor& p, HouseLook& l) : proc(p), look(l) {
    list.setRowHeight(24); list.setOutlineThickness(0);
    list.setTitle("Preset list");
    addAndMakeVisible(list);
    auto addChip = [this](const juce::String& name, const juce::String& tip, std::function<void(bool)> fn) {
        auto* b = chips.add(new juce::TextButton(name));
        b->setClickingTogglesState(true); b->setTooltip(tip); b->getProperties().set("flat", true); b->getProperties().set("size", 14.0);
        b->onClick = [b, fn] { fn(b->getToggleState()); };
        addAndMakeVisible(b);
    };
    addChip("Favorites", "Show only sounds you starred, from every room.", [this](bool on) { favOnly = on; refresh(); if (onFilterChanged) onFilterChanged(); });
    addChip("My sounds", "Sounds you saved with Save.", [this](bool on) { mineOnly = on; refresh(); if (onFilterChanged) onFilterChanged(); });
    for (int t = 0; t < kNumTags; ++t)
        addChip(kTagNames[t], juce::String("Show ") + kTagNames[t] + " sounds from every room. Combine tags to narrow down.", [this, t](bool on) {
            tagMask = on ? (tagMask | (1 << t)) : (tagMask & ~(1 << t)); refresh(); if (onFilterChanged) onFilterChanged(); });
}

void PresetShelf::resized() {
    auto r = getLocalBounds();
    auto top = r.removeFromTop(26);
    for (int i = 0; i < chips.size(); ++i) { chips[i]->setBounds(top.removeFromLeft(i < 2 ? 84 : 52)); top.removeFromLeft(6); }
    r.removeFromTop(8);
    list.setBounds(r);
}

void PresetShelf::paint(juce::Graphics& g) {
    auto r = list.getBounds().toFloat().expanded(4.f);
    g.setColour(ui::night.withAlpha(0.65f)); g.fillRect(r);
    g.setColour(ui::line.brighter(0.2f)); g.drawRect(r, 1.f);
    if (items.empty()) { g.setColour(ui::dim); g.setFont(look.text(15.f));
        g.drawText(mineOnly ? "Nothing saved yet: shape a sound, then press Save." : (favOnly ? "No favorites yet: click the star next to a sound." : "No sounds match these tags."), r, juce::Justification::centred); }
}

void PresetShelf::refresh() {
    items.clear();
    const auto& L = factoryPresets();
    if (mineOnly) { mine = proc.userPresets(); for (int k = 0; k < mine.size(); ++k) items.push_back(-(k + 1)); list.updateContent(); list.deselectAllRows(); repaint(); return; }
    bool global = favOnly || tagMask != 0;
    for (int i = 0; i < (int) L.size(); ++i) {
        if (!global && L[(size_t) i].room != room) continue;
        if (favOnly && !proc.favorites.contains(L[(size_t) i].name)) continue;
        if (tagMask && (L[(size_t) i].tags & tagMask) != tagMask) continue;
        items.push_back(i);
    }
    list.updateContent();
    auto it = std::find(items.begin(), items.end(), proc.currentPreset);
    if (it != items.end()) { list.selectRow((int) (it - items.begin()), true, true); list.scrollToEnsureRowIsOnscreen((int) (it - items.begin())); }
    else list.deselectAllRows();
    repaint();
}

void PresetShelf::paintListBoxItem(int row, juce::Graphics& g, int w, int h, bool selected) {
    if (row < 0 || row >= (int) items.size()) return;
    if (items[(size_t) row] < 0) { // one of the user's own sounds
        auto f = mine[-items[(size_t) row] - 1];
        bool cur = proc.currentName() == f.getFileNameWithoutExtension();
        if (selected || cur) { g.setColour(ui::lamp.withAlpha(0.18f)); g.fillRect(0, 0, w, h); }
        g.setColour(cur ? ui::lamp : ui::ink); g.setFont(look.text(16.f, cur));
        g.drawText(f.getFileNameWithoutExtension(), 36, 0, w - 50, h, juce::Justification::centredLeft);
        return;
    }
    const auto& pd = factoryPresets()[(size_t) items[(size_t) row]];
    bool cur = items[(size_t) row] == proc.currentPreset;
    if (cur) { g.setColour(ui::lamp.withAlpha(0.18f)); g.fillRect(0, 0, w, h); g.setColour(ui::lamp); g.fillRect(0, 3, 3, h - 6); }
    else if (selected) { g.setColour(ui::line.withAlpha(0.6f)); g.fillRect(0, 0, w, h); }
    // star
    bool fav = proc.favorites.contains(pd.name);
    juce::Path star; star.addStar({ 18.f, h * 0.5f }, 5, 3.6f, 8.f, 0.f);
    g.setColour(fav ? ui::lamp : ui::dim.withAlpha(0.6f));
    if (fav) g.fillPath(star); else g.strokePath(star, juce::PathStrokeType(1.2f));
    g.setColour(cur ? ui::lamp : ui::ink); g.setFont(look.text(16.f, cur));
    g.drawText(pd.name, 36, 0, w / 2 - 20, h, juce::Justification::centredLeft);
    g.setColour(ui::dim); g.setFont(look.text(13.f));
    juce::String tags; for (int t = 0; t < kNumTags; ++t) if (pd.tags & (1 << t)) tags << kTagNames[t] << "  ";
    bool global = favOnly || tagMask != 0 || mineOnly;
    g.drawText(global ? juce::String(kRooms[pd.room]) + "   " + tags.trim() : tags.trim(), w / 2 + 10, 0, w / 2 - 20, h, juce::Justification::centredRight);
}

void PresetShelf::listBoxItemClicked(int row, const juce::MouseEvent& e) {
    if (row < 0 || row >= (int) items.size()) return;
    int idx = items[(size_t) row];
    if (idx < 0) { proc.loadUserPreset(mine[-idx - 1]); list.repaint(); return; }
    if (e.x < 34) { proc.toggleFavorite(factoryPresets()[(size_t) idx].name); refresh(); return; }
    proc.loadFactoryPreset(idx);
}
juce::String PresetShelf::getNameForRow(int row) {
    if (row < 0 || row >= (int) items.size()) return {};
    return items[(size_t) row] < 0 ? mine[-items[(size_t) row] - 1].getFileNameWithoutExtension() : juce::String(factoryPresets()[(size_t) items[(size_t) row]].name);
}

// ================================================================== front door: drag chords out
namespace {
struct Chord { int root; int q; };
// qualities: 0 m7, 1 m9, 2 maj7, 3 maj9, 4 dom7, 5 m11 (rootless shape), 6 minor triad+oct, 7 major triad+oct
const int kQual[8][5] = { { 0, 3, 7, 10, -1 }, { 0, 3, 7, 10, 14 }, { 0, 4, 7, 11, -1 }, { 0, 4, 7, 11, 14 }, { 0, 4, 7, 10, -1 }, { 3, 7, 10, 14, 17 }, { 0, 3, 7, 12, -1 }, { 0, 4, 7, 12, -1 } };
struct Prog { const char* name; Chord c[4]; };
const Prog kProgs[] = {
    { "Deep house  i9 - iv9", { { 0, 1 }, { 5, 1 }, { 0, 1 }, { 5, 1 } } },
    { "Chandler shift  (one m11 shape moved)", { { 0, 5 }, { -2, 5 }, { -4, 5 }, { -2, 5 } } },
    { "90s anthem  i - VI - III - VII", { { 0, 6 }, { 8, 7 }, { 3, 7 }, { 10, 7 } } },
    { "Garage  i9 - VII7 - VImaj7 - v7", { { 0, 1 }, { 10, 4 }, { 8, 2 }, { 7, 0 } } },
    { "Uplifting  I - V - vi - IV", { { 0, 3 }, { 7, 7 }, { 9, 0 }, { 5, 3 } } },
    { "Soulful  ii9 - V7 - Imaj9", { { 2, 1 }, { 7, 4 }, { 0, 3 }, { 0, 3 } } },
    { "Melancholy  i9 - VImaj7 - VII7 - iv9", { { 0, 1 }, { 8, 2 }, { 10, 4 }, { 5, 1 } } },
    { "Tech  one chord  i7", { { 0, 0 }, { 0, 0 }, { 0, 0 }, { 0, 0 } } },
};
const char* kKeys[] = { "C", "C#", "D", "D#", "E", "F", "F#", "G", "G#", "A", "A#", "B" };
}

juce::File FrontDoor::writeChordsMidi(int progression, int keyIdx, double bpm) {
    progression = juce::jlimit(0, (int) std::size(kProgs) - 1, progression); keyIdx = juce::jlimit(0, 11, keyIdx);
    juce::MidiMessageSequence seq;
    const int tpq = 960;
    seq.addEvent(juce::MidiMessage::tempoMetaEvent((int) (60000000.0 / juce::jlimit(40.0, 300.0, bpm))), 0);
    seq.addEvent(juce::MidiMessage::timeSignatureMetaEvent(4, 4), 0);
    for (int bar = 0; bar < 4; ++bar) {
        const auto& ch = kProgs[progression].c[bar];
        int root = 48 + ((keyIdx + ch.root) % 12 + 12) % 12; // chord roots stay between C3 and B3
        double t0 = bar * 4.0 * tpq, t1 = t0 + 4.0 * tpq - 30.0;
        for (int k = 0; k < 5; ++k) {
            int iv = kQual[ch.q][k]; if (iv < 0) continue;
            int n = root + iv;
            seq.addEvent(juce::MidiMessage::noteOn(1, n, (juce::uint8) 100), t0);
            seq.addEvent(juce::MidiMessage::noteOff(1, n), t1);
        }
    }
    seq.updateMatchedPairs();
    juce::MidiFile mf; mf.setTicksPerQuarterNote(tpq); mf.addTrack(seq);
    juce::String nm = juce::String(kProgs[progression].name).upToFirstOccurrenceOf("  ", false, false) + " in " + kKeys[keyIdx];
    auto f = juce::File::getSpecialLocation(juce::File::tempDirectory).getChildFile("House of Sounds - " + juce::File::createLegalFileName(nm) + ".mid");
    f.deleteFile();
    juce::FileOutputStream out(f);
    if (!out.openedOk() || !mf.writeTo(out)) return {};
    out.flush();
    return f;
}

juce::StringArray FrontDoor::chordNames(int progression, int keyIdx) {
    static const char* qn[8] = { "m7", "m9", "maj7", "maj9", "7", "m11", "m", "" };
    juce::StringArray out;
    progression = juce::jlimit(0, (int) std::size(kProgs) - 1, progression);
    for (auto& ch : kProgs[progression].c) out.add(juce::String(kKeys[((keyIdx + ch.root) % 12 + 12) % 12]) + qn[ch.q]);
    return out;
}

FrontDoor::FrontDoor(HouseProcessor& p, HouseLook& l) : proc(p), look(l) {
    for (int i = 0; i < (int) std::size(kProgs); ++i) prog.addItem(kProgs[i].name, i + 1);
    for (int i = 0; i < 12; ++i) key.addItem(juce::String(kKeys[i]), i + 1);
    prog.setSelectedId(1, juce::dontSendNotification); key.setSelectedId(10, juce::dontSendNotification); // A minor
    prog.setTooltip("Chord progression to drag out (4 bars, one chord per bar).");
    key.setTooltip("Key of the chords.");
    addAndMakeVisible(prog); addAndMakeVisible(key);
    prog.onChange = [this] { repaint(); }; key.onChange = [this] { repaint(); };
    setTooltip("Drag the door into FL Studio to drop these chords as MIDI. Tip: drop onto an empty Channel Rack slot; dropping on a pattern replaces its notes.");
    setMouseCursor(juce::MouseCursor::DraggingHandCursor);
    setTitle("Front door: drag chords out as MIDI");
}
void FrontDoor::resized() {
    auto r = getLocalBounds();
    doorArea = r.removeFromLeft(104).withTrimmedTop(10);
    r.removeFromLeft(16);
    prog.setBounds(r.removeFromTop(28)); r.removeFromTop(8);
    key.setBounds(r.removeFromTop(28).removeFromLeft(64)); r.removeFromTop(10);
    namesArea = r;
}
void FrontDoor::paint(juce::Graphics& g) {
    auto d = doorArea.toFloat();
    // arch top
    juce::Path door; door.addRoundedRectangle(d.getX(), d.getY(), d.getWidth(), d.getHeight(), d.getWidth() * 0.5f, d.getWidth() * 0.5f, true, true, false, false);
    g.setColour(ui::line.brighter(0.25f)); g.strokePath(door, juce::PathStrokeType(6.f));
    g.setColour(juce::Colour(0xff5a2e22)); g.fillPath(door);
    if (hover || dragging) { g.setColour(ui::lamp); g.fillRect(d.getX() + 4.f, d.getBottom() - 5.f, d.getWidth() - 8.f, 5.f); } // light under the door
    // panels + transom light
    auto inner = d.reduced(12.f).withTrimmedTop(d.getWidth() * 0.62f);
    g.setColour(ui::night.withAlpha(0.35f));
    g.drawRect(inner.removeFromTop(inner.getHeight() * 0.48f).reduced(2.f), 1.5f);
    g.drawRect(inner.reduced(2.f), 1.5f);
    g.setColour(ui::lamp.withAlpha(0.85f)); g.fillEllipse(d.getRight() - 20.f, d.getCentreY() + 6.f, 7.f, 7.f); // knob
    auto plaque = juce::Rectangle<float>(0, 0, 72.f, 20.f).withCentre({ d.getCentreX(), d.getY() + d.getWidth() * 0.42f });
    g.setColour(juce::Colour(0xffc6a36b)); g.fillRect(plaque); // brass plaque
    g.setColour(ui::night); g.setFont(look.text(13.f, true));
    g.drawText(dragging ? "drop in FL" : "drag chords", plaque, juce::Justification::centred);
    // what the door holds: the four chords, one per bar
    auto names = chordNames(prog.getSelectedId() - 1, key.getSelectedId() - 1);
    auto nr = namesArea.toFloat();
    g.setFont(look.text(13.f)); g.setColour(ui::dim);
    g.drawText("4 bars, one chord each", nr.removeFromTop(18.f), juce::Justification::centredLeft);
    g.setFont(look.mono(15.f)); g.setColour(ui::ink);
    for (int i = 0; i < names.size(); ++i) g.drawText(juce::String(i + 1) + "  " + names[i], nr.removeFromTop(20.f), juce::Justification::centredLeft);
    g.setFont(look.text(12.f)); g.setColour(ui::dim);
    g.drawFittedText("Drop on an empty Channel Rack slot: dropping on a pattern replaces its notes.", nr.toNearestInt(), juce::Justification::topLeft, 3);
}
void FrontDoor::mouseDrag(const juce::MouseEvent& e) {
    if (dragging || e.getDistanceFromDragStart() < 6 || !doorArea.contains(e.getMouseDownPosition())) return;
    auto f = writeChordsMidi(prog.getSelectedId() - 1, key.getSelectedId() - 1, proc.hostBpm());
    if (!f.existsAsFile()) return;
    dragging = true; repaint();
    juce::DragAndDropContainer::performExternalDragDropOfFiles({ f.getFullPathName() }, false, this, [this] { dragging = false; repaint(); });
}

// ================================================================== basement: macros + keyboard
static const char* kMacroTips[6] = {
    "TONE: brighter and more present. 0 = the sound as designed.",
    "WARMTH: rounder lows, softer highs, a little tape saturation.",
    "WOBBLE: the 'shaky' knob. Adds tape wow, flutter, tremolo, pan and chorus together.",
    "PUMP: sidechain-style ducking on every beat, synced to FL's tempo. No routing needed.",
    "SPACE: adds reverb and a little delay. Presets start dry.",
    "DRIVE: per-note drive (chords stay clean) plus saturation.",
};
Basement::Basement(HouseProcessor& p, HouseLook& l) : proc(p), look(l), keys(p.keyboardState, juce::MidiKeyboardComponent::horizontalKeyboard) {
    for (int i = 0; i < 6; ++i) {
        auto& k = knobs[i];
        k.setSliderStyle(juce::Slider::RotaryHorizontalVerticalDrag);
        k.setTextBoxStyle(juce::Slider::NoTextBox, false, 0, 0);
        k.setRotaryParameters(juce::MathConstants<float>::pi * 1.25f, juce::MathConstants<float>::pi * 2.75f, true);
        k.setTooltip(kMacroTips[i]);
        k.setTitle(paramTable()[mTone + i].label);
        k.setDoubleClickReturnValue(true, 0.0);
        k.onValueChange = [this] { repaint(); };
        att[i] = std::make_unique<juce::AudioProcessorValueTreeState::SliderAttachment>(proc.apvts, paramTable()[mTone + i].id, k);
        addAndMakeVisible(k);
    }
    keys.setAvailableRange(36, 84);
    keys.setOctaveForMiddleC(5); // FL Studio names middle C 'C5'
    keys.setKeyWidth(30.f);
    keys.setWantsKeyboardFocus(false);
    keys.setTitle("Keyboard");
    addAndMakeVisible(keys);
}
void Basement::resized() {
    auto r = getLocalBounds().reduced(24, 0);
    r.removeFromTop(8);
    auto row = r.removeFromTop(96);
    int w = row.getWidth() / 6;
    for (int i = 0; i < 6; ++i) knobs[i].setBounds(row.removeFromLeft(w).removeFromTop(64).withSizeKeepingCentre(64, 64));
    r.removeFromTop(4);
    keys.setBounds(r.withTrimmedBottom(8));
    keys.setKeyWidth(r.getWidth() / 29.f); // 29 white keys: four octaves from C3 (MIDI 36) fill the width
    keys.setLowestVisibleKey(36);
}
void Basement::paint(juce::Graphics& g) {
    auto r = getLocalBounds().toFloat();
    g.setColour(juce::Colour(0xff1d1916)); g.fillRect(r);
    // stone courses
    g.setColour(ui::line.withAlpha(0.35f));
    for (float y = r.getY() + 22.f; y < r.getBottom(); y += 22.f) g.drawHorizontalLine((int) y, r.getX(), r.getRight());
    auto r2 = getLocalBounds().reduced(24, 0); r2.removeFromTop(8);
    auto row = r2.removeFromTop(96);
    int w = row.getWidth() / 6;
    static const char* names[6] = { "Tone", "Warmth", "Wobble", "Pump", "Space", "Drive" };
    for (int i = 0; i < 6; ++i) {
        auto cell = row.removeFromLeft(w); cell.removeFromTop(64);
        g.setColour(ui::ink); g.setFont(look.text(15.f, true));
        g.drawText(names[i], cell.removeFromTop(16), juce::Justification::centred);
        int v = (int) std::round(knobs[i].getValue() * 100.0);
        if (v > 0) { g.setColour(ui::lamp); g.setFont(look.mono(12.f)); g.drawText("+" + juce::String(v) + "%", cell.removeFromTop(15), juce::Justification::centred); }
        else { g.setColour(ui::dim); g.setFont(look.text(12.f)); g.drawText("as designed", cell.removeFromTop(15), juce::Justification::centred); }
    }
}

// ================================================================== blueprint (every parameter)
Blueprint::Blueprint(HouseProcessor& p, HouseLook& l) : proc(p), look(l) {
    const ParamInfo* t = paramTable();
    for (int i = 0; i < kNumParams; ++i) {
        juce::String grp = t[i].group;
        if (grp == "MACRO") continue;
        if (!groups.contains(grp)) groups.add(grp);
        Ctl c; c.id = i;
        c.lab = std::make_unique<juce::Label>(juce::String(), t[i].label);
        c.lab->setFont(look.text(13.f)); c.lab->setColour(juce::Label::textColourId, ui::ink);
        if (t[i].kind == 4) {
            auto* cb = new juce::ComboBox(); int n = 0; auto names = choiceNames(i, n);
            for (int k = 0; k < n; ++k) cb->addItem(names[k], k + 1);
            cAtt.push_back(std::make_unique<juce::AudioProcessorValueTreeState::ComboBoxAttachment>(proc.apvts, t[i].id, *cb));
            c.c.reset(cb);
        } else if (t[i].kind == 3) {
            auto* tb = new juce::ToggleButton("on");
            bAtt.push_back(std::make_unique<juce::AudioProcessorValueTreeState::ButtonAttachment>(proc.apvts, t[i].id, *tb));
            c.c.reset(tb);
        } else {
            auto* s = new juce::Slider(juce::Slider::LinearHorizontal, juce::Slider::TextBoxRight);
            s->setTextBoxStyle(juce::Slider::TextBoxRight, false, 62, 18);
            s->setColour(juce::Slider::textBoxOutlineColourId, juce::Colours::transparentBlack);
            s->setColour(juce::Slider::textBoxBackgroundColourId, juce::Colours::transparentBlack);
            sAtt.push_back(std::make_unique<juce::AudioProcessorValueTreeState::SliderAttachment>(proc.apvts, t[i].id, *s));
            c.c.reset(s);
        }
        c.c->setTitle(t[i].label);
        addAndMakeVisible(*c.c); addAndMakeVisible(*c.lab);
        ctls.push_back(std::move(c));
    }
}
// Columns follow the signal: sources -> filter and envelopes -> movement -> effects and output.
static const std::vector<std::vector<juce::String>> kPlanColumns = { { "PIANO", "PLAY" }, { "SYNTH" }, { "FILTER", "ENV", "WOBBLE" }, { "FX", "EQ", "GLOBAL" } };
static juce::String planTitle(const juce::String& g) {
    if (g == "PIANO") return "Piano"; if (g == "PLAY") return "Playing"; if (g == "SYNTH") return "Synth";
    if (g == "FILTER") return "Filter"; if (g == "ENV") return "Envelopes"; if (g == "WOBBLE") return "Wobble";
    if (g == "FX") return "Effects"; if (g == "EQ") return "EQ"; if (g == "GLOBAL") return "Output";
    return g;
}
void Blueprint::resized() {
    const int colW = (getWidth() - 40) / 4, rowH = 26;
    int maxY = 0;
    for (int col = 0; col < 4; ++col) {
        int y = 16, x = 20 + col * colW;
        for (auto& g : kPlanColumns[(size_t) col]) {
            y += rowH + 4; // heading
            for (auto& c : ctls) if (juce::String(paramTable()[c.id].group) == g) {
                c.lab->setBounds(x, y, 94, rowH - 4);
                c.c->setBounds(x + 96, y + 1, colW - 104, rowH - 6);
                y += rowH;
            }
            y += 14;
        }
        maxY = std::max(maxY, y);
    }
    if (getHeight() != maxY + 12) setSize(getWidth(), maxY + 12);
}
void Blueprint::paint(juce::Graphics& g) {
    g.fillAll(ui::plan);
    // group headings
    g.setFont(look.text(15.f, true));
    for (auto& grp : groups) {
        juce::Rectangle<int> first;
        for (auto& c : ctls) if (juce::String(paramTable()[c.id].group) == grp) { first = c.lab->getBounds(); break; }
        g.setColour(ui::ink); g.drawText(planTitle(grp), first.getX(), first.getY() - 26, 200, 22, juce::Justification::bottomLeft);
        g.setColour(ui::ink.withAlpha(0.35f)); g.drawHorizontalLine(first.getY() - 3, (float) first.getX(), (float) first.getX() + (getWidth() - 40) / 4.f - 12.f);
    }
}

// ================================================================== the house
HouseFacade::HouseFacade(HouseProcessor& p, HouseLook& l) : proc(p), look(l), shelf(p, l), door(p, l), basement(p, l) {
    for (int i = 0; i < kNumRooms; ++i) {
        auto* w = windows.add(new RoomWindow(i, look));
        w->onClick = [this](int r) { selectRoom(r); };
        w->setTooltip(juce::String("Room: ") + kRooms[i]);
        addAndMakeVisible(w);
    }
    addAndMakeVisible(shelf); addAndMakeVisible(door); addAndMakeVisible(basement);
    for (juce::Component* b : { (juce::Component*) &prevB, (juce::Component*) &nextB, (juce::Component*) &surpriseB, (juce::Component*) &undoB, (juce::Component*) &saveB, (juce::Component*) &blueprintB, (juce::Component*) &favB }) addAndMakeVisible(b);
    for (auto* b : { &prevB, &nextB, &undoB, &saveB, &blueprintB }) b->getProperties().set("flat", true);
    prevB.getProperties().set("size", 26.0); nextB.getProperties().set("size", 26.0);
    undoB.setTooltip("Undo: back to the sound before the last Surprise.");
    saveB.setTooltip("Save this sound under your own name. Find it again under 'My sounds'.");
    undoB.onClick = [this] { proc.undoSurprise(); };
    saveB.onClick = [this] {
        auto* w = new juce::AlertWindow("Save this sound", "Name it. It will appear under 'My sounds'.", juce::MessageBoxIconType::NoIcon, this);
        w->addTextEditor("name", proc.currentName().upToLastOccurrenceOf(" *", false, false) + " (mine)");
        w->addButton("Save", 1, juce::KeyPress(juce::KeyPress::returnKey)); w->addButton("Cancel", 0, juce::KeyPress(juce::KeyPress::escapeKey));
        juce::Component::SafePointer<HouseFacade> safe(this);
        w->enterModalState(true, juce::ModalCallbackFunction::create([safe, w](int r) {
            if (r == 1 && safe) safe->proc.saveUserPreset(w->getTextEditorContents("name"));
        }), true);
    };
    prevB.setTooltip("Previous sound"); nextB.setTooltip("Next sound");
    surpriseB.setTooltip("Surprise: a new variation of this sound (tone, space, envelope, wobble). Click again for another; pick the sound in the list to go back.");
    blueprintB.setTooltip("Every setting of this sound, drawn as a blueprint.");
    favB.setTooltip("Star this sound (adds it to Favorites).");
    { juce::Path star; star.addStar({ 0, 0 }, 5, 4.5f, 11.f, 0.f); favB.setShape(star, false, true, false); favB.setClickingTogglesState(false); favB.setTitle("Favorite"); }
    auto step = [this](int d) {
        auto& it = shelf.items;
        if (it.empty()) return;
        auto pos = std::find(it.begin(), it.end(), proc.currentPreset);
        int i = pos == it.end() ? 0 : (int) (pos - it.begin()) + d;
        i = (i % (int) it.size() + (int) it.size()) % (int) it.size();
        proc.loadFactoryPreset(it[(size_t) i]);
    };
    prevB.onClick = [step] { step(-1); }; nextB.onClick = [step] { step(1); };
    surpriseB.onClick = [this] { proc.surprise(); };
    blueprintB.onClick = [this] { if (onBlueprint) onBlueprint(true); };
    favB.onClick = [this] { proc.toggleFavorite(factoryPresets()[(size_t) proc.currentPreset].name); presetChanged(); };
    shelf.onFilterChanged = [this] { updateWindows(); };
    shelf.room = factoryPresets()[(size_t) proc.currentPreset].room;
    proc.onPresetChanged = [this] { presetChanged(); };
    presetChanged();
    startTimerHz(30);
}
HouseFacade::~HouseFacade() { proc.onPresetChanged = nullptr; }

void HouseFacade::selectRoom(int r) {
    shelf.room = r;
    if (shelf.tagMask || shelf.favOnly || shelf.mineOnly) { // leaving the whole-house filter: clear it so the room shows
        shelf.tagMask = 0; shelf.favOnly = false; shelf.mineOnly = false;
        for (auto* c : shelf.getChildren()) if (auto* b = dynamic_cast<juce::TextButton*>(c)) b->setToggleState(false, juce::dontSendNotification);
    }
    shelf.refresh(); updateWindows();
}
void HouseFacade::updateWindows() {
    const auto& L = factoryPresets();
    bool global = shelf.favOnly || shelf.tagMask != 0 || shelf.mineOnly;
    for (auto* w : windows) {
        w->selected = !global && w->roomIndex == shelf.room;
        if (global) { w->hasMatches = false; for (int i : shelf.items) if (L[(size_t) i].room == w->roomIndex) w->hasMatches = true; }
        else w->hasMatches = true;
        w->repaint();
    }
}
void HouseFacade::presetChanged() {
    int r = factoryPresets()[(size_t) proc.currentPreset].room;
    if (!(shelf.favOnly || shelf.tagMask || shelf.mineOnly)) shelf.room = r;
    undoB.setEnabled(proc.canUndo());
    shelf.refresh(); updateWindows();
    bool fav = proc.favorites.contains(factoryPresets()[(size_t) proc.currentPreset].name);
    favB.setColours(fav ? ui::lamp : juce::Colours::transparentBlack, ui::lamp.withAlpha(0.5f), ui::lamp);
    favB.setOutline(fav ? ui::lamp : ui::dim, 1.2f);
    repaint();
}
void HouseFacade::tick() {
    int w = proc.noteWrite.load();
    float hit = 0;
    if (w - readPos > 64) readPos = w - 64;
    while (readPos < w) { hit = std::max(hit, proc.noteEvents[(size_t) (readPos % 64)].vel); ++readPos; }
    int room = factoryPresets()[(size_t) proc.currentPreset].room;
    for (auto* win : windows) {
        float target = win->roomIndex == room ? hit : 0.f;
        float g0 = win->glow;
        win->glow = std::max(target, win->glow * 0.86f);
        if (std::fabs(win->glow - g0) > 0.004f) win->repaint();
    }
    float lv = proc.level.load(); proc.level.store(lv * 0.8f);
    float m0 = meter; meter = std::max(lv, meter * 0.9f);
    if (std::fabs(meter - m0) > 0.003f) repaint(800, 22, 56, 60);
    bool ld = proc.pianoLoading(), ms = proc.samplesMissing();
    if (ld != lastLoad || ms != lastMissing) { lastLoad = ld; lastMissing = ms; repaint(); }
}

void HouseFacade::resized() {
    // 8 px grid. Roof 0-64, sign 72-116, upper floor 128-296, ground floor 312-520, basement 536-700.
    prevB.setBounds(44, 76, 28, 36); nextB.setBounds(76, 76, 28, 36);
    favB.setBounds(116, 83, 22, 22);
    undoB.setBounds(640, 78, 52, 32); surpriseB.setBounds(696, 78, 88, 32); saveB.setBounds(788, 78, 52, 32); blueprintB.setBounds(848, 78, 104, 32);
    const int cellW = 228, x0 = 44;
    for (int i = 0; i < kNumRooms; ++i) windows[i]->setBounds(x0 + (i % 4) * cellW, 128 + (i / 4) * 86, cellW, 84);
    shelf.setBounds(48, 316, 640, 26 + 8 + 7 * 24);
    door.setBounds(712, 312, 248, 208);
    basement.setBounds(30, 536, 940, 164);
}

void HouseFacade::paint(juce::Graphics& g) {
    g.fillAll(ui::night);
    // roof + chimney (the chimney is the output meter: it glows with the level)
    juce::Path roof; roof.addTriangle(14.f, 66.f, ui::W * 0.5f, 6.f, ui::W - 14.f, 66.f);
    auto chim = juce::Rectangle<float>(808.f, 20.f, 40.f, 46.f);
    g.setColour(juce::Colour(0xff3a2a24)); g.fillRect(chim);
    float lv = juce::jlimit(0.f, 1.f, meter * 1.4f);
    auto slot = chim.reduced(13.f, 8.f);
    g.setColour(ui::night); g.fillRect(slot);
    g.setColour(lv > 0.95f ? ui::warn : ui::lamp); g.fillRect(slot.withTop(slot.getBottom() - slot.getHeight() * lv));
    g.setColour(juce::Colour(0xff3a2a24)); g.fillPath(roof);
    g.setColour(ui::line.brighter(0.3f)); g.strokePath(roof, juce::PathStrokeType(2.f));
    // wordmark in the gable
    g.setColour(ui::ink); g.setFont(look.text(22.f, true));
    g.drawText("House of Sounds", juce::Rectangle<float>(350.f, 30.f, 300.f, 30.f), juce::Justification::centred);
    // facade
    auto facade = juce::Rectangle<float>(30.f, 66.f, 940.f, 466.f);
    g.setColour(ui::brick); g.fillRect(facade);
    g.setColour(ui::line.withAlpha(0.28f));
    for (float y = facade.getY() + 16.f; y < facade.getBottom(); y += 16.f) g.drawHorizontalLine((int) y, facade.getX(), facade.getRight());
    // sign board: the sound's name is the one big element
    auto sign = juce::Rectangle<float>(40.f, 72.f, 920.f, 44.f);
    g.setColour(ui::night.withAlpha(0.9f)); g.fillRect(sign);
    const auto& pd = factoryPresets()[(size_t) proc.currentPreset];
    g.setColour(ui::lamp); g.setFont(look.text(26.f, true));
    auto nameW = juce::jmin(300.f, juce::GlyphArrangement::getStringWidth(look.text(26.f, true), proc.currentName()) + 4.f);
    g.drawText(proc.currentName(), juce::Rectangle<float>(148.f, 72.f, nameW, 44.f), juce::Justification::centredLeft);
    juce::String sub = proc.samplesMissing() ? juce::String("Piano samples not found: run the installer again.")
                     : (proc.pianoLoading() ? juce::String("Loading piano samples...") : juce::String(pd.hint));
    g.setColour(proc.samplesMissing() ? ui::warn : ui::dim); g.setFont(look.text(14.f));
    g.drawFittedText(sub, juce::Rectangle<int>((int) (148.f + nameW + 16.f), 72, juce::jmax(0, (int) (630.f - 148.f - nameW - 16.f)), 44), juce::Justification::centredLeft, 2);
    // floor between the rooms and the ground floor, then the ground line
    g.setColour(ui::line.brighter(0.2f)); g.fillRect(30.f, 300.f, 940.f, 4.f);
    g.setColour(ui::line.brighter(0.3f)); g.fillRect(14.f, 530.f, 972.f, 6.f);
}

// ================================================================== editor
HouseEditor::HouseEditor(HouseProcessor& p) : AudioProcessorEditor(&p), proc(p), facade(p, look), blueprint(p, look) {
    setLookAndFeel(&look);
    root.addAndMakeVisible(facade);
    planView.setViewedComponent(&blueprint, false);
    planView.setScrollBarsShown(true, false);
    root.addChildComponent(planView);
    root.addChildComponent(backB);
    backB.onClick = [this] { showBlueprint(false); };
    facade.onBlueprint = [this](bool on) { showBlueprint(on); };
    addAndMakeVisible(root);
    setResizable(true, true);
    setResizeLimits(ui::W * 3 / 4, ui::H * 3 / 4, ui::W * 2, ui::H * 2);
    if (auto* c = getConstrainer()) c->setFixedAspectRatio((double) ui::W / ui::H);
    setSize(ui::W, ui::H);
}
HouseEditor::~HouseEditor() { setLookAndFeel(nullptr); }
void HouseEditor::paint(juce::Graphics& g) {
    g.fillAll(ui::plan);
    g.addTransform(juce::AffineTransform::scale(getWidth() / (float) ui::W));
    g.setColour(ui::ink); g.setFont(look.text(20.f, true));
    g.drawText("Blueprint", 20, 8, 140, 30, juce::Justification::centredLeft);
    g.setColour(ui::dim); g.setFont(look.text(14.f));
    g.drawText("Every setting of " + proc.currentName() + ". The six knobs in the house add to these.", 150, 8, 600, 30, juce::Justification::centredLeft);
}
void HouseEditor::showBlueprint(bool on) {
    facade.setVisible(!on); planView.setVisible(on); backB.setVisible(on);
}
void HouseEditor::resized() {
    root.setBounds(0, 0, ui::W, ui::H);
    facade.setBounds(0, 0, ui::W, ui::H);
    backB.setBounds(ui::W - 190, 8, 170, 30);
    planView.setBounds(0, 46, ui::W, ui::H - 46);
    blueprint.setSize(ui::W - planView.getScrollBarThickness(), ui::H);
    float s = getWidth() / (float) ui::W;
    root.setTransform(juce::AffineTransform::scale(s));
}

juce::AudioProcessorEditor* HouseProcessor::createEditor() { return new HouseEditor(*this); }
