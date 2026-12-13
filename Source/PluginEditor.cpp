#include "PluginEditor.h"
#include "BinaryData.h"
#include "PresetPrints.h"

using namespace hos;

// ================================================================== look
HouseLook::HouseLook() {
    medFace = juce::Typeface::createSystemTypefaceFor(BinaryData::ArchivoMedium_ttf, BinaryData::ArchivoMedium_ttfSize);
    semiFace = juce::Typeface::createSystemTypefaceFor(BinaryData::ArchivoSemiBold_ttf, BinaryData::ArchivoSemiBold_ttfSize);
    displayFace = juce::Typeface::createSystemTypefaceFor(BinaryData::BigShouldersDisplayBold_ttf, BinaryData::BigShouldersDisplayBold_ttfSize);
    monoFace = juce::Typeface::createSystemTypefaceFor(BinaryData::DMMonoMedium_ttf, BinaryData::DMMonoMedium_ttfSize);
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
    setColour(juce::MidiKeyboardComponent::blackNoteColourId, juce::Colour(0xff0e0e10));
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
    // value arc: from the 12 o'clock "as designed" point on bipolar knobs, from the start on the others
    bool bip = s.getMinimum() < 0.0;
    float from = bip ? (a0 + a1) * 0.5f : a0;
    if (std::fabs(ang - from) > 0.01f) {
        juce::Path val; val.addCentredArc(c.x, c.y, d * 0.5f - 2.f, d * 0.5f - 2.f, 0, std::min(from, ang), std::max(from, ang), true);
        g.setColour(ui::lamp); g.strokePath(val, juce::PathStrokeType(3.f, juce::PathStrokeType::curved, juce::PathStrokeType::rounded));
    }
    // body: a brass doorknob
    auto k = r.reduced(d * 0.17f);
    // one light source for the whole plugin: top-left. Knobs cast a shadow down-right and are domed.
    g.setColour(juce::Colours::black.withAlpha(0.45f)); g.fillEllipse(k.translated(1.5f, 3.f).expanded(1.f));
    g.setColour(juce::Colour(0xff6b5a44)); g.fillEllipse(k.expanded(1.5f)); // brass rim
    auto top = s.isMouseOverOrDragging() ? juce::Colour(0xfffff6e2) : juce::Colour(0xfff3e8d0);
    g.setGradientFill(juce::ColourGradient(top, k.getX() + k.getWidth() * 0.3f, k.getY() + k.getHeight() * 0.25f, juce::Colour(0xffb7a785), k.getRight(), k.getBottom(), true));
    g.fillEllipse(k);
    g.setColour(juce::Colours::white.withAlpha(0.5f)); g.fillEllipse(k.getX() + k.getWidth() * 0.22f, k.getY() + k.getHeight() * 0.14f, k.getWidth() * 0.28f, k.getHeight() * 0.16f);
    bool changed = std::fabs(s.getValue() - s.getDoubleClickReturnValue()) > 1e-3;
    g.setColour(changed ? ui::lamp.darker(0.35f) : ui::night);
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
    // raised plate: shadow below, lighter top edge, darker bottom (pressed = flips)
    g.setColour(juce::Colours::black.withAlpha(0.45f)); g.fillRoundedRectangle(r.translated(0.f, 2.f), 3.f);
    auto c0 = on ? ui::lamp.brighter(0.1f) : juce::Colour(0xff3a332d).brighter(hl ? 0.15f : 0.f), c1 = on ? ui::lamp.darker(0.25f) : juce::Colour(0xff221d1a);
    g.setGradientFill(juce::ColourGradient(down ? c1 : c0, 0, r.getY(), down ? c0 : c1, 0, r.getBottom(), false));
    g.fillRoundedRectangle(r, 3.f);
    g.setColour(juce::Colours::white.withAlpha(on ? 0.35f : 0.12f)); g.drawHorizontalLine((int) r.getY() + 1, r.getX() + 3.f, r.getRight() - 3.f);
    g.setColour(juce::Colours::black.withAlpha(0.6f)); g.drawRoundedRectangle(r, 3.f, 1.f);
}
void HouseLook::drawButtonText(juce::Graphics& g, juce::TextButton& b, bool hl, bool) {
    if (b.getProperties()["flat"]) {
        bool primary = b.getProperties()["primary"];
        g.setColour(!b.isEnabled() ? ui::dim.withAlpha(0.4f) : ((b.getToggleState() || primary) ? ui::lamp : (hl ? ui::ink : ui::ink.withAlpha(0.85f))));
        g.setFont(text((float) b.getProperties().getWithDefault("size", 15.0), true));
        g.drawText(b.getButtonText(), b.getLocalBounds(), juce::Justification::centred);
        return;
    }
    g.setColour(!b.isEnabled() ? ui::dim : (b.getToggleState() ? ui::night : ui::ink)); g.setFont(text(14.f, true));
    g.drawText(b.getButtonText(), b.getLocalBounds(), juce::Justification::centred);
}
void HouseLook::drawComboBox(juce::Graphics& g, int w, int h, bool, int, int, int, int, juce::ComboBox& c) {
    auto r = juce::Rectangle<float>(0, 0, (float) w, (float) h).reduced(0.5f);
    // recessed well: dark fill, inner shadow on top, light lip on the bottom edge
    g.setColour(juce::Colour(0xff121214)); g.fillRoundedRectangle(r, 3.f);
    g.setGradientFill(juce::ColourGradient(juce::Colours::black.withAlpha(0.55f), 0, r.getY(), juce::Colours::transparentBlack, 0, r.getY() + 6.f, false)); g.fillRoundedRectangle(r, 3.f);
    g.setColour(juce::Colours::white.withAlpha(0.1f)); g.drawHorizontalLine((int) r.getBottom() - 1, r.getX() + 3.f, r.getRight() - 3.f);
    g.setColour(c.isMouseOver() ? ui::lamp : juce::Colours::black.withAlpha(0.7f)); g.drawRoundedRectangle(r, 3.f, 1.f);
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
    auto glass = r.withTrimmedBottom(18.f).withSizeKeepingCentre(juce::jmin(r.getWidth() - 12.f, 112.f), r.getHeight() - 22.f);
    // stone lintel above, painted frame with a lit inner edge
    g.setColour(juce::Colour(0xff6b6258)); g.fillRect(glass.getX() - 7.f, glass.getY() - 8.f, glass.getWidth() + 14.f, 5.f);
    g.setColour(juce::Colour(0xff2a2420)); g.fillRect(glass.expanded(4.f));
    g.setColour(juce::Colour(0xffd9cdb4).withAlpha(0.85f)); g.drawRect(glass.expanded(3.f), 1.5f);
    auto dark = juce::Colour(0xff151923);
    if (selected) g.setGradientFill(juce::ColourGradient(juce::Colour(0xffffd08a), glass.getCentreX(), glass.getCentreY(), ui::lamp.darker(0.15f), glass.getX(), glass.getY(), true));
    else g.setGradientFill(juce::ColourGradient(dark.brighter(hasMatches ? 0.12f : 0.f), glass.getCentreX(), glass.getY(), dark, glass.getCentreX(), glass.getBottom(), false));
    g.fillRect(glass);
    g.setGradientFill(juce::ColourGradient(juce::Colours::black.withAlpha(0.5f), 0, glass.getY(), juce::Colours::transparentBlack, 0, glass.getY() + 8.f, false)); g.fillRect(glass.withHeight(8.f));
    g.setGradientFill(juce::ColourGradient(juce::Colours::black.withAlpha(0.35f), glass.getX(), 0, juce::Colours::transparentBlack, glass.getX() + 6.f, 0, false)); g.fillRect(glass.withWidth(6.f));
    // every room shows what is inside: dim when unlit, in silhouette against the lamp when lit
    g.setColour(selected ? juce::Colour(0xff4a2a18).withAlpha(0.45f) : ui::lamp.withAlpha(hasMatches ? 0.14f : 0.06f));
    g.fillPath(roomSilhouette(roomIndex, glass));
    if (selected) {
        if (glow > 0.01f) { g.setColour(ui::ink.withAlpha(0.3f * glow)); g.fillRect(glass); }
        // dancers: one per sounding note (up to 6), bobbing on the beat
        int n = juce::jmin(dancers, 6);
        for (int i = 0; i < n; ++i) {
            float x = glass.getX() + glass.getWidth() * (i + 0.5f) / 6.f;
            float bob = std::abs(std::sin(juce::MathConstants<float>::pi * (beat + i * 0.17f))) * 3.f;
            float base = glass.getBottom() - 2.f - bob, hgt = glass.getHeight() * 0.42f;
            g.setColour(ui::night.withAlpha(0.75f));
            g.fillEllipse(x - 2.5f, base - hgt - 5.f, 5.f, 5.f);
            g.fillRoundedRectangle(x - 2.f, base - hgt, 4.f, hgt, 2.f);
        }
    }
    if (selected) { // curtains drawn back
        g.setColour(juce::Colour(0xff8a3b2c).withAlpha(0.85f));
        juce::Path cl; cl.startNewSubPath(glass.getX(), glass.getY()); cl.lineTo(glass.getX() + 16.f, glass.getY()); cl.quadraticTo(glass.getX() + 6.f, glass.getCentreY(), glass.getX() + 10.f, glass.getBottom()); cl.lineTo(glass.getX(), glass.getBottom()); cl.closeSubPath();
        g.fillPath(cl); g.fillPath(cl, juce::AffineTransform::scale(-1.f, 1.f, glass.getCentreX(), 0));
    }
    g.setColour(juce::Colour(0xffd9cdb4).withAlpha(0.85f)); // glazing bars
    g.fillRect(glass.getCentreX() - 1.f, glass.getY(), 2.f, glass.getHeight());
    g.fillRect(glass.getX(), glass.getCentreY() - 1.f, glass.getWidth(), 2.f);
    if (!selected) { g.setColour(juce::Colours::white.withAlpha(0.06f)); juce::Path refl; refl.addTriangle(glass.getX(), glass.getY(), glass.getX() + 26.f, glass.getY(), glass.getX(), glass.getY() + 20.f); g.fillPath(refl); }
    if (isMouseOver() && !selected) { g.setColour(ui::lamp.withAlpha(0.7f)); g.drawRect(glass.expanded(3.f), 1.5f); }
    auto sill = r.removeFromBottom(18.f);
    auto sl = sill.removeFromTop(4.f).withSizeKeepingCentre(glass.getWidth() + 16.f, 4.f);
    g.setColour(juce::Colour(0xff7a7066)); g.fillRect(sl); g.setColour(juce::Colours::black.withAlpha(0.4f)); g.fillRect(sl.withTop(sl.getBottom()));
    static const char* what[8] = { "grands, uprights", "90s M1-style stabs", "short stab keys", "electric pianos", "soft, lo-fi keys", "wobbly keys", "organs, chord stabs", "basses" };
    juce::String nm = hos::kRooms[roomIndex];
    // name and description share one baseline (two sizes centred separately would sit at different heights)
    auto f1 = look.text(13.f, true), f2 = look.text(12.f);
    float w1 = juce::GlyphArrangement::getStringWidth(f1, nm), w2 = juce::GlyphArrangement::getStringWidth(f2, what[roomIndex]);
    int x0 = (int) std::round(sill.getCentreX() - (w1 + 7.f + w2) * 0.5f), base = (int) std::round(sill.getBottom() - 3.f);
    g.setColour(selected ? ui::lamp : ui::ink.withAlpha(hasMatches ? 0.95f : 0.45f)); g.setFont(f1);
    g.drawSingleLineText(nm, x0, base);
    g.setColour(ui::dim.withAlpha(hasMatches ? 1.f : 0.5f)); g.setFont(f2);
    g.drawSingleLineText(what[roomIndex], x0 + (int) std::round(w1 + 7.f), base);
}

// ================================================================== preset shelf
PresetShelf::PresetShelf(HouseProcessor& p, HouseLook& l) : proc(p), look(l) {
    list.setRowHeight(21); list.setOutlineThickness(0);
    list.setTitle("Preset list");
    list.setWantsKeyboardFocus(true);
    addAndMakeVisible(list);
    auto addChip = [this](const juce::String& name, const juce::String& tip, std::function<void(bool)> fn) {
        auto* b = chips.add(new juce::TextButton(name));
        b->setClickingTogglesState(true); b->setTooltip(tip); b->getProperties().set("flat", true); b->getProperties().set("size", 14.0);
        b->onClick = [this, b, fn] { fn(b->getToggleState()); refresh(); saveUiState(); if (onFilterChanged) onFilterChanged(); };
        addAndMakeVisible(b);
    };
    addChip("Favorites", "Sounds you starred, from every room.", [this](bool on) { favOnly = on; });
    addChip("My sounds", "Sounds you saved with Save.", [this](bool on) { mineOnly = on; });
    for (int t = 0; t < kNumTags; ++t)
        addChip(kTagNames[t], juce::String(kTagNames[t]) + " sounds from every room. Combine tags to narrow down.", [this, t](bool on) { tagMask = on ? (tagMask | (1 << t)) : (tagMask & ~(1 << t)); });
    search.setTextToShowWhenEmpty("Search all sounds", ui::dim);
    search.setFont(look.text(14.f));
    search.setColour(juce::TextEditor::backgroundColourId, juce::Colour(0xff121214)); // same well as the combos
    search.setColour(juce::TextEditor::outlineColourId, juce::Colours::black.withAlpha(0.7f));
    search.setColour(juce::TextEditor::focusedOutlineColourId, ui::lamp);
    search.setColour(juce::TextEditor::textColourId, ui::ink);
    search.setTitle("Search");
    search.onTextChange = [this] { refresh(); saveUiState(); if (onFilterChanged) onFilterChanged(); };
    search.onReturnKey = [this] { if (!items.empty()) { loadRow(0); list.grabKeyboardFocus(); } };
    addAndMakeVisible(search);
    // restore what the window showed last time
    room = proc.uiRoom; tagMask = proc.uiTags; favOnly = proc.uiFav; mineOnly = proc.uiMine;
    search.setText(proc.uiSearch, false);
    syncChips();
}
void PresetShelf::syncChips() {
    chips[0]->setToggleState(favOnly, juce::dontSendNotification); chips[1]->setToggleState(mineOnly, juce::dontSendNotification);
    for (int t = 0; t < kNumTags; ++t) chips[2 + t]->setToggleState((tagMask >> t) & 1, juce::dontSendNotification);
}
void PresetShelf::saveUiState() {
    proc.uiRoom = room; proc.uiTags = tagMask; proc.uiFav = favOnly; proc.uiMine = mineOnly; proc.uiSearch = search.getText();
    proc.uiScroll = list.getVerticalScrollBar().getCurrentRangeStart() > 0 ? (int) list.getVerticalScrollBar().getCurrentRangeStart() : 0;
}
void PresetShelf::resized() {
    auto r = getLocalBounds();
    auto top = r.removeFromTop(26);
    search.setBounds(top.removeFromRight(176).withTrimmedRight(0));
    for (int i = 0; i < chips.size(); ++i) { chips[i]->setBounds(top.removeFromLeft(i < 2 ? 78 : 46)); top.removeFromLeft(4); }
    r.removeFromTop(14);
    list.setBounds(r.reduced(10, 0).withTrimmedBottom(10)); // room for the cabinet frame on every side
}
void PresetShelf::paint(juce::Graphics& g) {
    auto r = list.getBounds().toFloat().expanded(4.f);
    // a dark wooden cabinet: grain on the frame, plain inside so the names stay easy to read
    auto frame = r.expanded(6.f);
    g.setGradientFill(juce::ColourGradient(juce::Colour(0xff4a3226), 0, frame.getY(), juce::Colour(0xff2c1e17), 0, frame.getBottom(), false));
    g.fillRoundedRectangle(frame, 3.f);
    g.setColour(juce::Colours::black.withAlpha(0.2f)); for (float y = frame.getY() + 3.f; y < frame.getBottom(); y += 5.f) g.drawHorizontalLine((int) y, frame.getX(), frame.getRight());
    g.setColour(juce::Colour(0xff111214)); g.fillRect(r);
    if (items.empty()) {
        g.setColour(ui::dim); g.setFont(look.text(15.f));
        g.drawText(mineOnly ? "Nothing saved yet: shape a sound, then press Save." : (favOnly ? "No favorites yet: click the star next to a sound." : "No sounds match."), r, juce::Justification::centred);
    }
}
void PresetShelf::refresh() {
    refreshing = true;
    items.clear();
    const auto& L = factoryPresets();
    auto q = search.getText().trim().toLowerCase();
    if (mineOnly) { mine = proc.userPresets(); for (int k = 0; k < mine.size(); ++k) if (q.isEmpty() || mine[k].getFileNameWithoutExtension().toLowerCase().contains(q)) items.push_back(-(k + 1)); }
    else for (int i = 0; i < (int) L.size(); ++i) {
        const auto& pd = L[(size_t) i];
        if (!global() && pd.room != room) continue;
        if (favOnly && !proc.favorites.contains(pd.name)) continue;
        if (tagMask && (pd.tags & tagMask) != tagMask) continue;
        if (q.isNotEmpty()) {
            juce::String hay = juce::String(pd.name) + " " + pd.hint + " " + kRooms[pd.room];
            for (int t = 0; t < kNumTags; ++t) if (pd.tags & (1 << t)) hay << " " << kTagNames[t];
            bool all = true; for (auto& w : juce::StringArray::fromTokens(q, " ", "")) if (w.isNotEmpty() && !hay.toLowerCase().contains(w)) all = false;
            if (!all) continue;
        }
        items.push_back(i);
    }
    list.updateContent();
    auto it = std::find(items.begin(), items.end(), proc.currentPreset);
    if (it != items.end()) { list.selectRow((int) (it - items.begin()), true, true); list.scrollToEnsureRowIsOnscreen((int) (it - items.begin())); }
    else list.deselectAllRows();
    refreshing = false;
    repaint();
}
void PresetShelf::paintListBoxItem(int row, juce::Graphics& g, int w, int h, bool selected) {
    if (row < 0 || row >= (int) items.size()) return;
    if (items[(size_t) row] < 0) {
        auto f = mine[-items[(size_t) row] - 1];
        bool cur = proc.currentName() == f.getFileNameWithoutExtension();
        if (selected || cur) { g.setColour(ui::lamp.withAlpha(0.18f)); g.fillRect(0, 0, w, h); }
        g.setColour(cur ? ui::lamp : ui::ink); g.setFont(look.text(16.f, cur));
        g.drawText(f.getFileNameWithoutExtension(), 36, 0, w - 50, h, juce::Justification::centredLeft);
        return;
    }
    int idx = items[(size_t) row];
    const auto& pd = factoryPresets()[(size_t) idx];
    bool cur = idx == proc.currentPreset;
    if (cur) { g.setColour(ui::lamp.withAlpha(0.18f)); g.fillRect(0, 0, w, h); g.setColour(ui::lamp); g.fillRect(0, 3, 3, h - 6); }
    else if (selected) { g.setColour(ui::line.withAlpha(0.6f)); g.fillRect(0, 0, w, h); }
    bool fav = proc.favorites.contains(pd.name);
    juce::Path star; star.addStar({ 16.f, h * 0.5f }, 5, 3.6f, 8.f, 0.f);
    g.setColour(fav ? ui::lamp : ui::dim.withAlpha(0.6f));
    if (fav) g.fillPath(star); else g.strokePath(star, juce::PathStrokeType(1.2f));
    // fingerprint: the sound's shape at a glance. Line = how it starts and fades (spike = stab, swell = pad);
    // colour = brightness (dim brown = dark, lamp = bright).
    {
        float br = kPresetPrint[idx][0], at = kPresetPrint[idx][1];
        juce::Path env; float x0 = 30.f, x1 = 50.f, yb = h - 6.f, yt = 6.f;
        float peakX = x0 + 1.f + (1.f - at) * 9.f;
        env.startNewSubPath(x0, yb); env.lineTo(peakX, yt);
        env.quadraticTo(peakX + 2.f + 4.f * at, yt + (yb - yt) * (0.2f + 0.6f * at), x1, yb - (yb - yt) * (0.6f - 0.5f * at));
        g.setColour(ui::line.brighter(0.5f).interpolatedWith(ui::lamp, br).withAlpha(0.8f)); g.strokePath(env, juce::PathStrokeType(1.4f));
    }
    auto nameFont = look.text(16.f, cur);
    g.setColour(cur ? ui::lamp : ui::ink); g.setFont(nameFont);
    float nw = juce::GlyphArrangement::getStringWidth(nameFont, pd.name);
    g.drawText(pd.name, 54, 0, (int) nw + 4, h, juce::Justification::centredLeft);
    juce::String tags; for (int t = 0; t < kNumTags; ++t) if (pd.tags & (1 << t)) tags << kTagNames[t] << "  ";
    if (global()) tags = juce::String(kRooms[pd.room]) + "   " + tags;
    g.setColour(ui::dim); g.setFont(look.text(13.f));
    // tags sit in one column so they read as data, not as part of the name
    int tx = juce::jmax(260, 54 + (int) nw + 14);
    g.drawText(tags.trim(), tx, 0, w - tx - 8, h, juce::Justification::centredLeft);
}
void PresetShelf::loadRow(int row) {
    if (row < 0 || row >= (int) items.size()) return;
    int idx = items[(size_t) row];
    if (idx < 0) proc.loadUserPreset(mine[-idx - 1]); else proc.loadFactoryPreset(idx);
    saveUiState();
}
void PresetShelf::listBoxItemClicked(int row, const juce::MouseEvent& e) {
    if (row < 0 || row >= (int) items.size()) return;
    int idx = items[(size_t) row];
    if (idx >= 0 && e.x < 28) { proc.toggleFavorite(factoryPresets()[(size_t) idx].name); refresh(); return; }
    loadRow(row);
}
// Arrow keys move the selection; the selected sound loads straight away.
void PresetShelf::selectedRowsChanged(int lastRow) {
    if (refreshing || lastRow < 0) return;
    int idx = items[(size_t) lastRow];
    if (idx >= 0 && idx == proc.currentPreset) return;
    loadRow(lastRow);
}
juce::String PresetShelf::getNameForRow(int row) {
    if (row < 0 || row >= (int) items.size()) return {};
    return items[(size_t) row] < 0 ? mine[-items[(size_t) row] - 1].getFileNameWithoutExtension() : juce::String(factoryPresets()[(size_t) items[(size_t) row]].name);
}

// ================================================================== front door: chords and grooves
juce::File FrontDoor::writeChordsMidi(int progression, int grooveIdx, int keyIdx, double bpm) {
    auto notes = buildChords(progression, grooveIdx, juce::jlimit(0, 11, keyIdx));
    juce::MidiMessageSequence seq;
    const int tpq = 960;
    seq.addEvent(juce::MidiMessage::tempoMetaEvent((int) (60000000.0 / juce::jlimit(40.0, 300.0, bpm))), 0);
    seq.addEvent(juce::MidiMessage::timeSignatureMetaEvent(4, 4), 0);
    for (auto& n : notes) {
        seq.addEvent(juce::MidiMessage::noteOn(1, n.note, (juce::uint8) n.vel), n.beat * tpq);
        seq.addEvent(juce::MidiMessage::noteOff(1, n.note), (n.beat + n.len) * tpq - 1);
    }
    seq.updateMatchedPairs();
    juce::MidiFile mf; mf.setTicksPerQuarterNote(tpq); mf.addTrack(seq);
    const auto& P = progressions()[(size_t) juce::jlimit(0, (int) progressions().size() - 1, progression)];
    juce::String nm = juce::String(P.name).upToFirstOccurrenceOf("  ", false, false) + " - " + grooves()[(size_t) juce::jlimit(0, (int) grooves().size() - 1, grooveIdx)].name
                    + " in " + keyName(keyIdx) + (P.minor ? " minor" : " major");
    auto f = juce::File::getSpecialLocation(juce::File::tempDirectory).getChildFile("House of Sounds - " + juce::File::createLegalFileName(nm) + ".mid");
    f.deleteFile();
    juce::FileOutputStream out(f);
    if (!out.openedOk() || !mf.writeTo(out)) return {};
    out.flush();
    return f;
}
std::vector<int> FrontDoor::highlightNotes() const {
    std::vector<int> v;
    for (auto& n : buildChords(prog.getSelectedId() - 1, 0, key.getSelectedId() - 1)) if (n.beat < 1.0) v.push_back(n.note);
    return v;
}
void FrontDoor::updateKeyNames() {
    bool minor = progressions()[(size_t) juce::jlimit(0, (int) progressions().size() - 1, prog.getSelectedId() - 1)].minor;
    int sel = key.getSelectedId();
    key.clear(juce::dontSendNotification);
    for (int i = 0; i < 12; ++i) key.addItem(juce::String(keyName(i)) + (minor ? " minor" : " major"), i + 1);
    key.setSelectedId(sel > 0 ? sel : 10, juce::dontSendNotification);
}
FrontDoor::FrontDoor(HouseProcessor& p, HouseLook& l) : proc(p), look(l) {
    for (int i = 0; i < (int) progressions().size(); ++i) prog.addItem(progressions()[(size_t) i].name, i + 1);
    for (int i = 0; i < (int) grooves().size(); ++i) groove.addItem(grooves()[(size_t) i].name, i + 1);
    prog.setSelectedId(1, juce::dontSendNotification); groove.setSelectedId(1, juce::dontSendNotification);
    updateKeyNames(); key.setSelectedId(10, juce::dontSendNotification); // A minor
    prog.setTooltip("Chord progression: 4 bars, one chord per bar.");
    groove.setTooltip("Rhythm the chords are played in.");
    key.setTooltip("Key of the chords.");
    playB.setTooltip("Hear these chords with the current sound. Click again to stop.");
    bellB.setTooltip("Doorbell: play a few notes of your song, then press this. It picks the key for you.");
    for (auto* b : { &playB, &bellB }) addAndMakeVisible(b); // boxed, to line up with the combos
    playB.onClick = [this] {
        if (proc.previewing()) proc.stopPreview(); else proc.startPreview(prog.getSelectedId() - 1, groove.getSelectedId() - 1, key.getSelectedId() - 1);
        startTimerHz(10);
    };
    bellB.onClick = [this] {
        auto kg = proc.guessKey();
        if (kg.confidence < 0.02f) { bellNote = "Play a few more notes first"; repaint(); return; }
        bool progMinor = progressions()[(size_t) (prog.getSelectedId() - 1)].minor;
        int root = kg.root;
        if (progMinor && !kg.minor) root = (root + 9) % 12;   // major key -> its relative minor
        if (!progMinor && kg.minor) root = (root + 3) % 12;   // minor key -> its relative major
        key.setSelectedId(root + 1, juce::sendNotification);
        bellNote = juce::String("Heard ") + keyName(kg.root) + (kg.minor ? " minor" : " major");
        repaint();
    };
    for (auto* c : { &prog, &groove, &key }) { addAndMakeVisible(c); c->onChange = [this] { updateKeyNames(); repaint(); if (onChordsChanged) onChordsChanged(); }; }
    setTooltip("Drag the door into FL Studio to drop these chords as MIDI. Drop on an empty Channel Rack slot: dropping on a pattern replaces its notes.");
    setMouseCursor(juce::MouseCursor::DraggingHandCursor);
    setTitle("Front door: drag chords out as MIDI");
}
void FrontDoor::timerCallback() { playB.setButtonText(proc.previewing() ? "Stop" : "Play"); playB.setToggleState(proc.previewing(), juce::dontSendNotification); if (!proc.previewing()) stopTimer(); }
void FrontDoor::resized() {
    auto r = getLocalBounds();
    doorArea = r.removeFromLeft(92).withTrimmedTop(14).withTrimmedBottom(4).translated(8, 0);
    r.removeFromLeft(36);
    prog.setBounds(r.removeFromTop(26)); r.removeFromTop(6);
    groove.setBounds(r.removeFromTop(26)); r.removeFromTop(6);
    key.setBounds(r.removeFromTop(26)); r.removeFromTop(4);
    auto row = r.removeFromTop(26);
    // two equal buttons spanning the combo width, so edges line up with the combos above
    playB.setBounds(row.removeFromLeft((row.getWidth() - 6) / 2)); row.removeFromLeft(6);
    bellB.setBounds(row);
    r.removeFromTop(8);
    namesArea = r;
}
void FrontDoor::paint(juce::Graphics& g) {
    auto d = doorArea.toFloat();
    // stone arch with a keystone, porch light, two steps
    juce::Path arch; arch.addRoundedRectangle(d.getX() - 7.f, d.getY() - 7.f, d.getWidth() + 14.f, d.getHeight() + 7.f, d.getWidth() * 0.5f + 7.f, d.getWidth() * 0.5f + 7.f, true, true, false, false);
    g.setColour(juce::Colour(0xff6b6258)); g.fillPath(arch);
    g.setColour(juce::Colour(0xff8a8076)); g.fillRect(d.getCentreX() - 7.f, d.getY() - 9.f, 14.f, 14.f);
    juce::Path door; door.addRoundedRectangle(d.getX(), d.getY(), d.getWidth(), d.getHeight(), d.getWidth() * 0.5f, d.getWidth() * 0.5f, true, true, false, false);
    g.setGradientFill(juce::ColourGradient(juce::Colour(0xff3f2c21), d.getX(), 0, juce::Colour(0xff2b1d16), d.getRight(), 0, false)); g.fillPath(door);
    // wood grain
    juce::Random rr(9); g.saveState(); g.reduceClipRegion(door);
    for (int i = 0; i < 14; ++i) { float x = d.getX() + rr.nextFloat() * d.getWidth(); g.setColour(juce::Colours::black.withAlpha(0.08f + 0.08f * rr.nextFloat())); g.drawLine(x, d.getY(), x + rr.nextFloat() * 4.f - 2.f, d.getBottom(), 1.f); }
    g.restoreState();
    if (hover || dragging) { g.setColour(ui::lamp); g.fillRect(d.getX() + 4.f, d.getBottom() - 4.f, d.getWidth() - 8.f, 4.f); }
    auto inner = d.reduced(12.f).withTrimmedTop(d.getWidth() * 0.62f);
    for (auto pnl : { inner.removeFromTop(inner.getHeight() * 0.48f).reduced(3.f), inner.reduced(3.f) }) {
        g.setColour(juce::Colours::black.withAlpha(0.3f)); g.drawRect(pnl, 1.5f);
        g.setColour(juce::Colours::white.withAlpha(0.07f)); g.drawLine(pnl.getX() + 1.f, pnl.getBottom(), pnl.getRight(), pnl.getBottom(), 1.f); g.drawLine(pnl.getRight(), pnl.getY() + 1.f, pnl.getRight(), pnl.getBottom(), 1.f);
    }
    g.setColour(juce::Colour(0xffc6a36b)); g.fillEllipse(d.getRight() - 17.f, d.getCentreY() + 10.f, 7.f, 7.f);
    g.setColour(juce::Colour(0xff4a4038)); g.fillRect(d.getX() - 10.f, d.getBottom(), d.getWidth() + 20.f, 4.f);
    // porch lamp (lit while the chords play)
    auto lampPos = juce::Point<float>(d.getRight() + 12.f, d.getY() + 26.f);
    bool on = proc.previewing();
    if (on) { g.setGradientFill(juce::ColourGradient(ui::lamp.withAlpha(0.35f), lampPos.x, lampPos.y, ui::lamp.withAlpha(0.f), lampPos.x + 30.f, lampPos.y, true)); g.fillEllipse(lampPos.x - 30.f, lampPos.y - 30.f, 60.f, 60.f); }
    if (on) { g.setColour(ui::lamp); g.fillRoundedRectangle(lampPos.x - 4.f, lampPos.y - 6.f, 8.f, 11.f, 2.f); }
    // brass plaque inside the door, below the arch, sized to its text
    auto pf = look.text(12.f, true); juce::String pt = dragging ? "drop in FL" : "drag chords";
    float pw = juce::GlyphArrangement::getStringWidth(pf, pt) + 12.f;
    auto plaque = juce::Rectangle<float>(0, 0, juce::jmin(pw, d.getWidth() - 10.f), 18.f).withCentre({ d.getCentreX(), d.getY() + d.getWidth() * 0.5f + 6.f });
    g.setColour(juce::Colour(0xffc6a36b)); g.fillRoundedRectangle(plaque, 2.f);
    g.setColour(juce::Colour(0xff8a6d42)); g.drawRoundedRectangle(plaque.reduced(0.5f), 2.f, 1.f);
    g.setColour(ui::night); g.setFont(pf);
    g.drawSingleLineText(pt, (int) plaque.getCentreX(), (int) plaque.getBottom() - 5, juce::Justification::horizontallyCentred);
    // doormat on the step
    auto mat = juce::Rectangle<float>(d.getCentreX() - 30.f, d.getBottom() - 6.f, 60.f, 6.f);
    g.setColour(juce::Colour(0xff6b4a2e)); g.fillRoundedRectangle(mat, 1.5f);
    g.setColour(juce::Colour(0xff4a321f)); for (float x = mat.getX() + 3.f; x < mat.getRight() - 2.f; x += 4.f) g.drawVerticalLine((int) x, mat.getY() + 1.f, mat.getBottom() - 1.f);
    auto nr = namesArea.toFloat();
    if (bellNote.isNotEmpty()) { g.setColour(ui::lamp); g.setFont(look.text(12.f)); g.drawText(bellNote, nr.removeFromTop(16.f), juce::Justification::centredLeft); }
    g.setFont(look.mono(14.f)); g.setColour(ui::ink);
    juce::String line;
    for (int i = 0; i < 4; ++i) line << chordLabel(prog.getSelectedId() - 1, i, key.getSelectedId() - 1) << (i < 3 ? "  " : "");
    g.drawText(line, nr.removeFromTop(20.f), juce::Justification::centredLeft);
    g.setFont(look.text(12.f)); g.setColour(ui::dim);
    g.drawFittedText("Drop on an empty Channel Rack slot.", nr.removeFromTop(34.f).toNearestInt(), juce::Justification::topLeft, 2, 1.f);
}
void FrontDoor::mouseDrag(const juce::MouseEvent& e) {
    if (dragging || e.getDistanceFromDragStart() < 6 || !doorArea.contains(e.getMouseDownPosition())) return;
    auto f = writeChordsMidi(prog.getSelectedId() - 1, groove.getSelectedId() - 1, key.getSelectedId() - 1, proc.hostBpm());
    if (!f.existsAsFile()) return;
    dragging = true; repaint();
    juce::Component::SafePointer<FrontDoor> safe(this);
    juce::DragAndDropContainer::performExternalDragDropOfFiles({ f.getFullPathName() }, false, this, [safe] { if (safe) { safe->dragging = false; safe->repaint(); } });
}

// ================================================================== keyboard: black keys black, chord notes marked
void HouseKeys::drawWhiteNote(int note, juce::Graphics& g, juce::Rectangle<float> a, bool down, bool over, juce::Colour lineC, juce::Colour textC) {
    MidiKeyboardComponent::drawWhiteNote(note, g, a, down, over, lineC, textC);
    // ivory: slight shade toward the front edge, a darker lip at the bottom
    g.setGradientFill(juce::ColourGradient(juce::Colours::transparentBlack, 0, a.getY(), juce::Colours::black.withAlpha(0.12f), 0, a.getBottom(), false)); g.fillRect(a.reduced(1.f, 0.f));
    g.setColour(juce::Colours::black.withAlpha(down ? 0.05f : 0.22f)); g.fillRect(a.getX() + 1.f, a.getBottom() - 5.f, a.getWidth() - 2.f, 5.f);
    if (std::find(marked.begin(), marked.end(), note) != marked.end()) { g.setColour(ui::lamp); g.fillEllipse(a.getCentreX() - 3.f, a.getBottom() - 22.f, 6.f, 6.f); }
}
void HouseKeys::drawBlackNote(int note, juce::Graphics& g, juce::Rectangle<float> a, bool down, bool over, juce::Colour fill) {
    MidiKeyboardComponent::drawBlackNote(note, g, a, down, over, fill);
    // ebony: a lit top face that is shorter at the front, like a real raised key
    auto face = a.reduced(a.getWidth() * 0.14f, 0.f).withTrimmedBottom(a.getHeight() * (down ? 0.06f : 0.12f));
    g.setGradientFill(juce::ColourGradient(juce::Colour(0xff3a3a40), 0, face.getY(), juce::Colour(0xff17171a), 0, face.getBottom(), false));
    g.fillRoundedRectangle(face, 1.5f);
    if (std::find(marked.begin(), marked.end(), note) != marked.end()) { g.setColour(ui::lamp); g.fillEllipse(a.getCentreX() - 2.5f, a.getBottom() - 10.f, 5.f, 5.f); }
}

// ================================================================== bottom strip: knobs, room sound, volume, keyboard
static const char* kMacroTips[kNumMacros] = {
    "Tone: brighter to the right, darker to the left. Middle = the sound as designed. Double-click to reset.",
    "Warmth: right = rounder lows, softer highs, tape saturation. Left = thinner and cleaner.",
    "Wobble: the 'shaky' knob. Right adds tape wow, flutter, tremolo, pan and chorus. Left removes the sound's own wobble.",
    "Pump: sidechain-style ducking on every beat, synced to FL's tempo. Left removes a sound's own pump.",
    "Space: right adds reverb and a little delay. Left makes it drier.",
    "Drive: right adds per-note drive (chords stay clean) and saturation. Left makes it cleaner.",
    "Age: tape wear. Wobble, dust, bit reduction and a duller top, like an old record.",
    "Soft hit: a lighter first hit without a slower attack. Plays a softer recording of the note at the same loudness.",
};
Basement::Basement(HouseProcessor& p, HouseLook& l) : keys(p.keyboardState, juce::MidiKeyboardComponent::horizontalKeyboard), proc(p), look(l) {
    for (int i = 0; i < kKnobs; ++i) {
        auto& k = knobs[i];
        k.setSliderStyle(juce::Slider::RotaryHorizontalVerticalDrag);
        k.setTextBoxStyle(juce::Slider::NoTextBox, false, 0, 0);
        k.setRotaryParameters(juce::MathConstants<float>::pi * 1.25f, juce::MathConstants<float>::pi * 2.75f, true);
        k.setTooltip(kMacroTips[i]);
        k.setTitle(paramTable()[mTone + i].label);
        att[i] = std::make_unique<juce::AudioProcessorValueTreeState::SliderAttachment>(proc.apvts, paramTable()[mTone + i].id, k);
        k.setDoubleClickReturnValue(true, 0.0);
        k.onValueChange = [this] { repaint(); };
        addAndMakeVisible(k);
    }
    vol.setSliderStyle(juce::Slider::RotaryHorizontalVerticalDrag);
    vol.setTextBoxStyle(juce::Slider::NoTextBox, false, 0, 0);
    vol.setRotaryParameters(juce::MathConstants<float>::pi * 1.25f, juce::MathConstants<float>::pi * 2.75f, true);
    vol.setTooltip("Volume of the plugin (stays the same when you change sounds). Double-click for 0 dB.");
    vol.setTitle("Volume");
    volAtt = std::make_unique<juce::AudioProcessorValueTreeState::SliderAttachment>(proc.apvts, "volume", vol);
    vol.setDoubleClickReturnValue(true, 0.0);
    vol.onValueChange = [this] { repaint(); };
    addAndMakeVisible(vol);
    int n = 0; auto names = choiceNames(roomSpace, n);
    for (int i = 0; i < n; ++i) roomBox.addItem(names[i], i + 1);
    roomAtt = std::make_unique<juce::AudioProcessorValueTreeState::ComboBoxAttachment>(proc.apvts, "roomSpace", roomBox);
    roomBox.setTooltip("Acoustics: play this sound as if it were in another room of the house (EQ, space, glue). It does not change the sound itself.");
    roomBox.setTitle("Acoustics");
    addAndMakeVisible(roomBox);
    for (auto* b : { &octDown, &octUp }) { b->getProperties().set("flat", true); b->getProperties().set("size", 18.0); addAndMakeVisible(b); }
    octDown.setTooltip("Keyboard octave down"); octUp.setTooltip("Keyboard octave up");
    // octave buttons move a fixed 4-octave window (C3-C7 in FL's naming by default)
    auto shift = [this](int d) { lowKey = juce::jlimit(12, 72, lowKey + d); keys.setAvailableRange(lowKey, lowKey + 48); keys.setLowestVisibleKey(lowKey); };
    octDown.onClick = [shift] { shift(-12); };
    octUp.onClick = [shift] { shift(12); };
    keys.setAvailableRange(36, 84);
    keys.setOctaveForMiddleC(5); // FL Studio names middle C 'C5'
    keys.setVelocity(0.8f, true); // where you click on a key sets how hard it plays
    keys.setWantsKeyboardFocus(false);
    keys.setScrollButtonsVisible(false); // the - / + buttons change octave
    keys.setTitle("Keyboard");
    addAndMakeVisible(keys);
}
void Basement::resized() {
    auto r = getLocalBounds().reduced(20, 0);
    r.removeFromTop(6);
    auto row = r.removeFromTop(92);
    auto right = row.removeFromRight(190);
    int w = row.getWidth() / kKnobs;
    for (int i = 0; i < kKnobs; ++i) knobs[i].setBounds(row.removeFromLeft(w).removeFromTop(58).withSizeKeepingCentre(56, 56));
    roomBox.setBounds(right.getX(), right.getY() + 30, 116, 26);
    vol.setBounds(right.getRight() - 62, right.getY(), 56, 56);
    r.removeFromTop(2);
    auto kb = r.withTrimmedBottom(6);
    octDown.setBounds(kb.removeFromLeft(24)); octUp.setBounds(kb.removeFromRight(24));
    keys.setBounds(kb);
    keys.setKeyWidth(kb.getWidth() / 29.f); // four octaves fill the width
    keys.setLowestVisibleKey(lowKey);
}
void Basement::paint(juce::Graphics& g) {
    g.setGradientFill(juce::ColourGradient(juce::Colour(0xff24201c), 0, 0, juce::Colour(0xff16130f), 0, (float) getHeight(), false)); g.fillRect(getLocalBounds());
    g.setGradientFill(juce::ColourGradient(juce::Colours::black.withAlpha(0.5f), 0, 0, juce::Colours::transparentBlack, 0, 10.f, false)); g.fillRect(0, 0, getWidth(), 10);
    auto r2 = getLocalBounds().reduced(20, 0); r2.removeFromTop(6);
    auto row = r2.removeFromTop(92);
    auto right = row.removeFromRight(190);
    int w = row.getWidth() / kKnobs;
    static const char* names[kKnobs] = { "Tone", "Warmth", "Wobble", "Pump", "Space", "Drive", "Age", "Soft hit" };
    for (int i = 0; i < kKnobs; ++i) {
        auto cell = row.removeFromLeft(w); cell.removeFromTop(58);
        g.setColour(ui::ink); g.setFont(look.text(14.f, true));
        g.drawSingleLineText(names[i], cell.getCentreX(), cell.getY() + 14, juce::Justification::horizontallyCentred);
        cell.removeFromTop(17);
        int v = (int) std::round(knobs[i].getValue() * 100.0);
        if (v != 0) { g.setColour(ui::lamp); g.setFont(look.mono(12.f)); g.drawText((v > 0 ? "+" : "") + juce::String(v), cell.removeFromTop(15), juce::Justification::centred); }
    }
    g.setColour(ui::ink); g.setFont(look.text(14.f, true));
    g.drawSingleLineText("Acoustics", right.getX(), right.getY() + 20);
    int vc = right.getRight() - 34;
    g.drawSingleLineText("Volume", vc, right.getY() + 72, juce::Justification::horizontallyCentred);
    g.setColour(ui::lamp); g.setFont(look.mono(12.f));
    g.drawSingleLineText(juce::String(vol.getValue(), 1) + " dB", vc, right.getY() + 87, juce::Justification::horizontallyCentred);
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
    { // blueprint paper: fine and coarse grid, like a real architect's sheet
        g.setColour(juce::Colours::white.withAlpha(0.035f));
        for (int x = 0; x < getWidth(); x += 10) g.drawVerticalLine(x, 0.f, (float) getHeight());
        for (int y = 0; y < getHeight(); y += 10) g.drawHorizontalLine(y, 0.f, (float) getWidth());
        g.setColour(juce::Colours::white.withAlpha(0.07f));
        for (int x = 0; x < getWidth(); x += 50) g.drawVerticalLine(x, 0.f, (float) getHeight());
        for (int y = 0; y < getHeight(); y += 50) g.drawHorizontalLine(y, 0.f, (float) getWidth());
    }
    // group headings
    g.setFont(look.text(15.f, true));
    for (auto& grp : groups) {
        juce::Rectangle<int> first;
        for (auto& c : ctls) if (juce::String(paramTable()[c.id].group) == grp) { first = c.lab->getBounds(); break; }
        g.setFont(look.text(15.f, true)); g.setColour(ui::ink); g.drawText(planTitle(grp), first.getX(), first.getY() - 26, 200, 22, juce::Justification::bottomLeft);
        g.setColour(ui::ink.withAlpha(0.35f)); g.drawHorizontalLine(first.getY() - 3, (float) first.getX(), (float) first.getX() + (getWidth() - 40) / 4.f - 12.f);
    }
}


// ================================================================== floor plan (morphing)
FloorPlan::FloorPlan(HouseProcessor& p, HouseLook& l) : proc(p), look(l) {
    const auto& L = factoryPresets();
    for (int r = 0; r < 8; ++r) {
        auto* b = boxes.add(new juce::ComboBox());
        for (int i = 0; i < (int) L.size(); ++i) b->addItem(L[(size_t) i].name, i + 1);
        b->setTooltip(juce::String("The sound in the ") + kRooms[r] + ". Any sound can go in any room.");
        b->onChange = [this, r, b] { proc.morphPreset[(size_t) r] = b->getSelectedId() - 1; proc.setMorphPoint(proc.morphX, proc.morphY); repaint(); };
        addAndMakeVisible(b);
    }
    setTitle("Floor plan: drag the figure between rooms to blend their sounds");
    refreshBoxes();
}
void FloorPlan::refreshBoxes() { for (int r = 0; r < 8; ++r) boxes[r]->setSelectedId(proc.morphPreset[(size_t) r] + 1, juce::dontSendNotification); }
void FloorPlan::resized() {
    auto a = planArea();
    for (int r = 0; r < 8; ++r) {
        auto cell = juce::Rectangle<float>(a.getX() + (r % 4) * a.getWidth() / 4.f, a.getY() + (r / 4) * a.getHeight() / 2.f, a.getWidth() / 4.f, a.getHeight() / 2.f);
        boxes[r]->setBounds(cell.reduced(14.f).removeFromBottom(26.f).toNearestInt());
    }
}
void FloorPlan::moveTo(juce::Point<float> pt) {
    auto a = planArea();
    proc.setMorphPoint((pt.x - a.getX()) / a.getWidth(), (pt.y - a.getY()) / a.getHeight());
    repaint();
}
void FloorPlan::paint(juce::Graphics& g) {
    g.fillAll(ui::plan);
    { // blueprint paper: fine and coarse grid, like a real architect's sheet
        g.setColour(juce::Colours::white.withAlpha(0.035f));
        for (int x = 0; x < getWidth(); x += 10) g.drawVerticalLine(x, 0.f, (float) getHeight());
        for (int y = 0; y < getHeight(); y += 10) g.drawHorizontalLine(y, 0.f, (float) getWidth());
        g.setColour(juce::Colours::white.withAlpha(0.07f));
        for (int x = 0; x < getWidth(); x += 50) g.drawVerticalLine(x, 0.f, (float) getHeight());
        for (int y = 0; y < getHeight(); y += 50) g.drawHorizontalLine(y, 0.f, (float) getWidth());
    }
    auto a = planArea();
    g.setColour(ui::ink); g.setFont(look.display(28.f));
    g.drawSingleLineText("Floor plan", 40, 36);
    g.setColour(ui::dim.brighter(0.3f)); g.setFont(look.text(14.f));
    g.drawSingleLineText("Drag the figure. You hear every room, weighted by how near you are: centre of a room = mostly that sound.", 170, 36);
    float w[8]; HouseProcessor::morphWeights(proc.morphX, proc.morphY, w);
    for (int r = 0; r < 8; ++r) {
        auto cell = juce::Rectangle<float>(a.getX() + (r % 4) * a.getWidth() / 4.f, a.getY() + (r / 4) * a.getHeight() / 2.f, a.getWidth() / 4.f, a.getHeight() / 2.f);
        g.setColour(ui::lamp.withAlpha(0.55f * w[r])); g.fillRect(cell.reduced(3.f)); // how much of this room you hear
        auto in = cell.reduced(14.f); int base = (int) in.getY() + 18;
        g.setColour(ui::ink.withAlpha(0.9f)); g.setFont(look.text(15.f, true));
        g.drawSingleLineText(kRooms[r], (int) in.getX(), base);
        g.setColour(ui::lamp); g.setFont(look.mono(13.f));
        g.drawSingleLineText(juce::String((int) std::round(w[r] * 100.f)) + "%", (int) in.getRight(), base, juce::Justification::right);
    }
    // walls with doorways
    g.setColour(ui::ink.withAlpha(0.8f));
    g.drawRect(a, 3.f);
    for (int c = 1; c < 4; ++c) { float x = a.getX() + c * a.getWidth() / 4.f; g.fillRect(x - 1.5f, a.getY(), 3.f, a.getHeight() * 0.18f); g.fillRect(x - 1.5f, a.getCentreY() - a.getHeight() * 0.14f, 3.f, a.getHeight() * 0.28f); g.fillRect(x - 1.5f, a.getBottom() - a.getHeight() * 0.18f, 3.f, a.getHeight() * 0.18f); }
    for (int c = 0; c < 4; ++c) { float x0 = a.getX() + c * a.getWidth() / 4.f; g.fillRect(x0, a.getCentreY() - 1.5f, a.getWidth() * 0.08f, 3.f); g.fillRect(x0 + a.getWidth() * 0.17f, a.getCentreY() - 1.5f, a.getWidth() * 0.08f, 3.f); }
    // the figure
    juce::Point<float> f(a.getX() + proc.morphX * a.getWidth(), a.getY() + proc.morphY * a.getHeight());
    g.setColour(ui::lamp); g.fillEllipse(f.x - 7.f, f.y - 20.f, 14.f, 14.f); g.fillRoundedRectangle(f.x - 6.f, f.y - 5.f, 12.f, 22.f, 4.f);
    g.setColour(ui::ink); g.setFont(look.text(14.f));
    g.drawText("Now playing: " + proc.currentName(), (int) a.getX(), (int) a.getBottom() + 14, (int) a.getWidth(), 24, juce::Justification::centredLeft);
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
    for (auto* b : { &prevB, &nextB, &undoB, &redoB, &abB, &surpriseB, &saveB, &planB, &blueprintB }) { b->getProperties().set("flat", true); addAndMakeVisible(b); }
    prevB.getProperties().set("size", 26.0); nextB.getProperties().set("size", 26.0);
    saveB.getProperties().set("primary", true);
    prevB.setTooltip("Previous sound (or press the up arrow in the list)"); nextB.setTooltip("Next sound (or the down arrow)");
    surpriseB.setTooltip("Surprise: a new variation of this sound (tone, space, envelope, wobble).");
    undoB.setTooltip("Undo: back one step (Surprise, A/B, floor plan, Save)."); redoB.setTooltip("Redo");
    abB.setTooltip("A/B: two versions of the sound. Click to switch; changes stay in the version you are on.");
    saveB.setTooltip("Save this sound under your own name. Find it again under 'My sounds'.");
    planB.setTooltip("Floor plan: blend the sounds of neighbouring rooms by walking between them.");
    blueprintB.setTooltip("Every setting of this sound, drawn as a blueprint.");
    prevB.onClick = [this] { step(-1); }; nextB.onClick = [this] { step(1); };
    surpriseB.onClick = [this] { proc.surprise(); };
    undoB.onClick = [this] { proc.undo(); }; redoB.onClick = [this] { proc.redo(); };
    abB.onClick = [this] { proc.toggleAB(); };
    saveB.onClick = [this] {
        auto* w = new juce::AlertWindow("Save this sound", "Name it. It will appear under 'My sounds'.", juce::MessageBoxIconType::NoIcon, this);
        w->addTextEditor("name", proc.currentName().upToLastOccurrenceOf(" *", false, false) + " (mine)");
        w->addButton("Save", 1, juce::KeyPress(juce::KeyPress::returnKey)); w->addButton("Cancel", 0, juce::KeyPress(juce::KeyPress::escapeKey));
        juce::Component::SafePointer<HouseFacade> safe(this);
        w->enterModalState(true, juce::ModalCallbackFunction::create([safe, w](int r) {
            if (r == 1 && safe) safe->proc.saveUserPreset(w->getTextEditorContents("name"));
        }), true);
    };
    planB.onClick = [this] { if (onView) onView(2); };
    blueprintB.onClick = [this] { if (onView) onView(1); };
    shelf.onFilterChanged = [this] { updateWindows(); };
    door.onChordsChanged = [this] { basement.keys.marked = door.highlightNotes(); basement.keys.repaint(); };
    basement.keys.marked = door.highlightNotes();
    proc.onPresetChanged = [this] { presetChanged(); };
    setWantsKeyboardFocus(true);
    presetChanged();
    if (proc.uiScroll > 0) shelf.list.getVerticalScrollBar().setCurrentRangeStart(proc.uiScroll);
    startTimerHz(30);
}
HouseFacade::~HouseFacade() { proc.onPresetChanged = nullptr; shelf.saveUiState(); }

bool HouseFacade::keyPressed(const juce::KeyPress& k) {
    if (k == juce::KeyPress::upKey || k == juce::KeyPress::leftKey) { step(-1); return true; }
    if (k == juce::KeyPress::downKey || k == juce::KeyPress::rightKey) { step(1); return true; }
    return false;
}
void HouseFacade::step(int d) {
    auto& it = shelf.items;
    if (it.empty()) return;
    auto pos = std::find(it.begin(), it.end(), proc.currentPreset);
    int i = pos == it.end() ? 0 : (int) (pos - it.begin()) + d;
    i = (i % (int) it.size() + (int) it.size()) % (int) it.size();
    if (it[(size_t) i] >= 0) proc.loadFactoryPreset(it[(size_t) i]); else proc.loadUserPreset(shelf.mine[-it[(size_t) i] - 1]);
}
void HouseFacade::selectRoom(int r) {
    shelf.room = r;
    if (shelf.global()) { shelf.tagMask = 0; shelf.favOnly = false; shelf.mineOnly = false; shelf.search.setText({}, false); shelf.syncChips(); }
    shelf.refresh(); shelf.saveUiState(); updateWindows();
}
void HouseFacade::updateWindows() {
    const auto& L = factoryPresets();
    bool global = shelf.global();
    for (auto* w : windows) {
        w->selected = !global && w->roomIndex == shelf.room;
        if (global) { w->hasMatches = false; for (int i : shelf.items) if (i >= 0 && L[(size_t) i].room == w->roomIndex) w->hasMatches = true; }
        else w->hasMatches = true;
        w->repaint();
    }
}
void HouseFacade::presetChanged() {
    int r = factoryPresets()[(size_t) proc.currentPreset].room;
    if (!shelf.global()) shelf.room = r;
    shelf.refresh(); updateWindows();
    undoB.setEnabled(proc.canUndo()); redoB.setEnabled(proc.canRedo());
    abB.setButtonText(proc.abSlot == 0 ? "A / b" : "a / B");
    repaint();
}
void HouseFacade::tick() {
    int w = proc.noteWrite.load();
    float hit = 0;
    if (w - readPos > 64) readPos = w - 64;
    while (readPos < w) { hit = std::max(hit, proc.noteEvents[(size_t) (readPos % 64)].vel); ++readPos; }
    int room = factoryPresets()[(size_t) proc.currentPreset].room;
    int voices = proc.meterVoices.load(); float beat = (float) std::fmod(proc.meterBeat.load(), 1.0);
    for (auto* win : windows) {
        float target = win->roomIndex == room ? hit : 0.f;
        float g0 = win->glow; int d0 = win->dancers; float b0 = win->beat;
        win->glow = std::max(target, win->glow * 0.86f);
        win->dancers = win->selected ? voices : 0; win->beat = beat;
        if (std::fabs(win->glow - g0) > 0.004f || win->dancers != d0 || (win->dancers > 0 && std::fabs(b0 - beat) > 0.02f)) win->repaint();
    }
    // the house as a meter: it breathes with Pump, sways with Wobble, smokes with Drive, gets foggy with Space
    float lv = proc.level.load(); proc.level.store(lv * 0.8f);
    meter = std::max(lv, meter * 0.9f);
    breath = 1.f - proc.meterPump.load();
    sway = proc.meterWobble.load();
    auto pv = [this](const char* id) { return proc.apvts.getRawParameterValue(id)->load(); };
    float drive = juce::jlimit(0.f, 1.f, pv("vDrive") + pv("sat") + juce::jmax(0.f, pv("mDrive")));
    if (meter > 0.01f && fx.nextFloat() < drive * 0.6f) smoke.push_back({ 0.f, 0.f });
    for (auto& s : smoke) { s.y += 1.f; s.x += 0.25f * std::sin(s.y * 0.15f); }
    smoke.erase(std::remove_if(smoke.begin(), smoke.end(), [](auto& s) { return s.y > 40.f; }), smoke.end());
    bool ld = proc.pianoLoading(), ms = proc.samplesMissing();
    if (ld != lastLoad || ms != lastMissing) { lastLoad = ld; lastMissing = ms; }
    repaint(0, 0, ui::W, 66); repaint(30, 516, 940, 12);
}

void HouseFacade::resized() {
    // 8 px grid. Roof 0-58, sign 62-102, rooms 108-230, ground floor 238-516, strip 524-700.
    prevB.setBounds(40, 64, 26, 36); nextB.setBounds(68, 64, 26, 36);
    // header actions sit flush right inside the sign board
    int x = 956;
    std::initializer_list<juce::TextButton*> acts = { &blueprintB, &planB, &saveB, &surpriseB, &abB, &redoB, &undoB };
    for (auto* b : acts) {
        b->getProperties().set("size", 14.0);
        int w = (int) std::ceil(juce::GlyphArrangement::getStringWidth(look.text(14.f, true), b->getButtonText())) + 14;
        if (b == &abB) w = 44;
        x -= w; b->setBounds(x, 66, w, 32); x -= 2;
    }
    const int cellW = 228, x0 = 44;
    for (int i = 0; i < kNumRooms; ++i) windows[i]->setBounds(x0 + (i % 4) * cellW, 108 + (i / 4) * 62, cellW, 60);
    shelf.setBounds(60, 246, 584, 26 + 6 + 10 * 24); // clear of the corner stones on both sides
    door.setBounds(660, 242, 282, 270);
    basement.setBounds(30, 524, 940, 176);

}

juce::String fitText(const juce::Font& f, juce::String s, float maxW) {
    if (juce::GlyphArrangement::getStringWidth(f, s) <= maxW) return s;
    while (s.isNotEmpty() && juce::GlyphArrangement::getStringWidth(f, s + "...") > maxW) s = s.dropLastCharacters(1); // always shrinks
    return s.isEmpty() ? juce::String() : s.trimEnd() + "...";
}

// The static picture of the house (sky, moon, shingled roof, brick walls, stone sill lines) is drawn once at 2x
// and reused; only the living parts (sign, meter, smoke, fog, vine, light spill) are drawn every frame.
static juce::Image makeBackdrop() {
    const float S = 2.f;
    juce::Image img(juce::Image::RGB, (int) (ui::W * S), (int) (ui::H * S), true);
    juce::Graphics g(img);
    g.addTransform(juce::AffineTransform::scale(S));
    juce::Random rnd(11);
    // night sky with a moon
    g.setGradientFill(juce::ColourGradient(juce::Colour(0xff0b1020), 0, 0, juce::Colour(0xff151a28), 0, (float) ui::H, false));
    g.fillRect(0, 0, ui::W, ui::H);
    for (int i = 0; i < 26; ++i) { float x = rnd.nextFloat() * ui::W, y = rnd.nextFloat() * 50.f; if (x > 120 && x < 880 && y > 10) continue; g.setColour(ui::ink.withAlpha(0.2f + 0.4f * rnd.nextFloat())); g.fillEllipse(x, y, 1.6f, 1.6f); }
    g.setGradientFill(juce::ColourGradient(ui::ink.withAlpha(0.18f), 70.f, 28.f, ui::ink.withAlpha(0.f), 110.f, 28.f, true)); g.fillEllipse(30.f, -12.f, 80.f, 80.f);
    g.setColour(juce::Colour(0xffefe3c4)); g.fillEllipse(56.f, 14.f, 28.f, 28.f);
    g.setColour(juce::Colour(0xff10162a)); g.fillEllipse(64.f, 10.f, 26.f, 26.f); // crescent
    // brick walls: staggered bricks, each a slightly different clay
    auto wall = juce::Rectangle<float>(30.f, 58.f, 940.f, 466.f);
    g.setColour(juce::Colour(0xff201a17)); g.fillRect(wall); // mortar
    const float bw = 26.f, bh = 11.f;
    for (int row = 0; row * bh < wall.getHeight(); ++row) {
        float off = (row % 2) ? bw * 0.5f : 0.f;
        for (float x = wall.getX() - off; x < wall.getRight(); x += bw) {
            auto br = juce::Rectangle<float>(x + 1.f, wall.getY() + row * bh + 1.f, bw - 2.f, bh - 2.f).getIntersection(wall);
            if (br.isEmpty()) continue;
            float v = rnd.nextFloat();
            g.setColour(ui::brick.interpolatedWith(juce::Colour(0xff4a3229), 0.15f + 0.35f * v).darker(0.25f * rnd.nextFloat()));
            g.fillRect(br);
            g.setColour(juce::Colours::white.withAlpha(0.035f)); g.fillRect(br.removeFromTop(1.f)); // top edge catches light
        }
    }
    // wall shading: darker toward the edges, like the corners are out of the lamp light
    g.setGradientFill(juce::ColourGradient(juce::Colours::black.withAlpha(0.f), ui::W * 0.5f, 300.f, juce::Colours::black.withAlpha(0.35f), 30.f, 300.f, true));
    g.fillRect(wall);
    // corner quoins (stone blocks at the corners)
    for (int i = 0; i < 20; ++i) for (int side = 0; side < 2; ++side) {
        float y = wall.getY() + 4.f + i * 23.f; if (y > wall.getBottom() - 20.f) break;
        float w = (i % 2) ? 16.f : 10.f, x = side ? wall.getRight() - w : wall.getX();
        g.setColour(juce::Colour(0xff5a524a).withAlpha(0.9f)); g.fillRect(x, y, w, 19.f);
        g.setColour(juce::Colours::black.withAlpha(0.25f)); g.fillRect(x, y + 18.f, w, 1.f);
    }
    // string course (stone band) between floors and the plinth at the ground line
    auto band = [&](float y, float h) {
        g.setGradientFill(juce::ColourGradient(juce::Colour(0xff6b6258), 0, y, juce::Colour(0xff3d3731), 0, y + h, false));
        g.fillRect(22.f, y, 956.f, h);
        g.setColour(juce::Colours::black.withAlpha(0.35f)); g.fillRect(22.f, y + h, 956.f, 2.f);
    };
    band(232.f, 7.f); band(516.f, 9.f);
    // roof: overlapping rows of shingles, ridge cap, eaves board
    juce::Path roof; roof.addTriangle(14.f, 60.f, ui::W * 0.5f, 2.f, ui::W - 14.f, 60.f);
    g.saveState(); g.reduceClipRegion(roof);
    g.setGradientFill(juce::ColourGradient(juce::Colour(0xff4a3127), 0, 0, juce::Colour(0xff2a1c17), 0, 60.f, false)); g.fillPath(roof);
    for (int row = 0; row < 9; ++row) {
        float y = 6.f + row * 6.5f, off = (row % 2) ? 9.f : 0.f;
        for (float x = -off; x < ui::W; x += 18.f) {
            float v = rnd.nextFloat();
            g.setColour(juce::Colour(0xff3b2720).interpolatedWith(juce::Colour(0xff5a3a2e), v * 0.6f));
            g.fillRoundedRectangle(x + 0.5f, y, 17.f, 7.5f, 2.5f);
            g.setColour(juce::Colours::black.withAlpha(0.3f)); g.fillRect(x + 0.5f, y + 6.5f, 17.f, 1.f);
        }
    }
    g.restoreState();
    g.setColour(juce::Colour(0xff6b4a3a)); g.strokePath(roof, juce::PathStrokeType(2.5f));
    g.setColour(juce::Colour(0xff2a1f1a)); g.fillRect(14.f, 58.f, 972.f, 5.f); // eaves board
    // chimney: bricks + cap
    auto chim = juce::Rectangle<float>(806.f, 6.f, 40.f, 40.f);
    g.setColour(juce::Colour(0xff201a17)); g.fillRect(chim);
    for (int r = 0; r < 4; ++r) for (int c = 0; c < 3; ++c) {
        float off = (r % 2) ? 7.f : 0.f;
        auto br = juce::Rectangle<float>(chim.getX() + c * 14.f - off + 1.f, chim.getY() + r * 10.f + 1.f, 12.f, 8.f).getIntersection(chim);
        g.setColour(juce::Colour(0xff4a3229).darker(0.2f * rnd.nextFloat())); g.fillRect(br);
    }
    g.setColour(juce::Colour(0xff5a524a)); g.fillRect(chim.getX() - 4.f, chim.getY() - 4.f, chim.getWidth() + 8.f, 6.f);
    return img;
}

void HouseFacade::paint(juce::Graphics& g) {
    if (!backdrop.isValid()) backdrop = makeBackdrop();
    g.drawImageTransformed(backdrop, juce::AffineTransform::scale(0.5f));
    float spc = juce::jlimit(0.f, 1.f, proc.apvts.getRawParameterValue("rvMix")->load() * 2.f + juce::jmax(0.f, proc.apvts.getRawParameterValue("mSpace")->load()));
    float age = proc.apvts.getRawParameterValue("mAge")->load();
    // chimney: the slot is the output meter, smoke rises with Drive
    auto chim = juce::Rectangle<float>(806.f, 6.f, 40.f, 40.f);
    for (auto& sm : smoke) { float a = 1.f - sm.y / 40.f; g.setColour(ui::ink.withAlpha(0.25f * a)); g.fillEllipse(chim.getCentreX() - 4.f + sm.x * 3.f + sway * 20.f, chim.getY() - 8.f - sm.y, 8.f + sm.y * 0.3f, 8.f + sm.y * 0.3f); }
    auto slot = chim.reduced(14.f, 9.f);
    g.setColour(juce::Colour(0xff0e0c0b)); g.fillRect(slot);
    float lv = juce::jlimit(0.f, 1.f, meter * 1.4f);
    g.setColour(lv > 0.95f ? ui::warn : ui::lamp); g.fillRect(slot.withTop(slot.getBottom() - slot.getHeight() * lv));
    // wordmark on the roof, swaying a little with Wobble
    {
        juce::Graphics::ScopedSaveState ss(g);
        g.addTransform(juce::AffineTransform::rotation(juce::jlimit(-0.02f, 0.02f, sway * 0.15f), ui::W * 0.5f, 58.f));
        g.setColour(juce::Colours::black.withAlpha(0.45f)); g.setFont(look.display(30.f));
        g.drawSingleLineText("HOUSE OF SOUNDS", ui::W / 2 + 1, 51, juce::Justification::horizontallyCentred);
        g.setColour(ui::ink); g.drawSingleLineText("HOUSE OF SOUNDS", ui::W / 2, 50, juce::Justification::horizontallyCentred);
    }
    // light from the lit window falls on the brick below it; the house breathes with Pump
    for (auto* w : windows) if (w->selected) {
        auto c = w->getBounds().toFloat().getCentre();
        g.setGradientFill(juce::ColourGradient(ui::lamp.withAlpha(0.16f + 0.1f * w->glow), c.x, c.y, ui::lamp.withAlpha(0.f), c.x + 150.f, c.y + 40.f, true));
        g.fillEllipse(c.x - 150.f, c.y - 70.f, 300.f, 180.f);
    }
    if (breath > 0.01f) { g.setColour(ui::lamp.withAlpha(0.05f * breath)); g.fillRect(30.f, 58.f, 940.f, 466.f); }
    // Age: ivy climbs the corner and the wall darkens with grime
    if (age > 0.01f) {
        juce::Random r(5);
        juce::Path vine; vine.startNewSubPath(40.f, 520.f);
        for (int i = 1; i <= 14; ++i) vine.lineTo(40.f + 10.f * std::sin(i * 1.3f), 520.f - i * 32.f * age);
        g.setColour(juce::Colour(0xff35502c).withAlpha(0.9f)); g.strokePath(vine, juce::PathStrokeType(2.5f));
        for (int i = 1; i <= (int) (24 * age); ++i) {
            float y = 520.f - i * 13.f * age, x = 40.f + 10.f * std::sin(i * 0.52f) + r.nextFloat() * 14.f - 7.f;
            juce::Path leaf; leaf.addEllipse(-5.f, -3.f, 10.f, 6.f);
            g.setColour(juce::Colour(0xff3f6332).interpolatedWith(juce::Colour(0xff5b7a3b), r.nextFloat()));
            g.fillPath(leaf, juce::AffineTransform::rotation(r.nextFloat() * 3.f).translated(x, y));
        }
        g.setGradientFill(juce::ColourGradient(juce::Colours::black.withAlpha(0.f), 0, 300.f, juce::Colours::black.withAlpha(0.28f * age), 0, 516.f, false));
        g.fillRect(30.f, 300.f, 940.f, 216.f);
    }
    // sign board: a dark enamel plate with brass screws
    auto sign = juce::Rectangle<float>(36.f, 62.f, 928.f, 40.f);
    g.setColour(juce::Colours::black.withAlpha(0.5f)); g.fillRoundedRectangle(sign.translated(0.f, 3.f), 3.f);
    g.setColour(juce::Colour(0xff0f1116)); g.fillRoundedRectangle(sign, 3.f);
    g.setColour(juce::Colour(0xffc6a36b).withAlpha(0.55f)); g.drawRoundedRectangle(sign.reduced(1.5f), 3.f, 1.f);
    const auto& pd = factoryPresets()[(size_t) proc.currentPreset];
    float nsz = 30.f; auto nf = look.display(nsz);
    while (nsz > 20.f && juce::GlyphArrangement::getStringWidth(nf, proc.currentName()) > 250.f) nf = look.display(nsz -= 1.f);
    float nameW = juce::GlyphArrangement::getStringWidth(nf, proc.currentName());
    const int base = 91;
    g.setColour(ui::lamp); g.setFont(nf);
    g.drawSingleLineText(proc.currentName(), 102, base);
    juce::String sub = proc.samplesMissing() ? juce::String("Piano samples not found: run the installer again.")
                     : (proc.pianoLoading() ? juce::String("Loading piano samples...") : juce::String(pd.hint));
    auto hf = look.text(13.f);
    int hx = (int) std::round(102.f + nameW + 14.f), maxW = undoB.getX() - 10 - hx;
    sub = fitText(hf, sub, (float) maxW);
    g.setColour(proc.samplesMissing() ? ui::warn : ui::dim); g.setFont(hf);
    if (maxW > 40) g.drawSingleLineText(sub, hx, base);
    // fog rolls along the ground with Space
    if (spc > 0.01f) {
        juce::ColourGradient fog(ui::ink.withAlpha(0.0f), 0, 460.f, ui::ink.withAlpha(0.16f * spc), 0, 516.f, false);
        g.setGradientFill(fog); g.fillRect(30.f, 460.f, 940.f, 56.f);
    }
}

// ================================================================== editor
HouseEditor::HouseEditor(HouseProcessor& p) : AudioProcessorEditor(&p), proc(p), facade(p, look), blueprint(p, look), plan(p, look) {
    setLookAndFeel(&look);
    root.addAndMakeVisible(facade);
    bpView.setViewedComponent(&blueprint, false);
    bpView.setScrollBarsShown(true, false);
    root.addChildComponent(bpView);
    root.addChildComponent(plan);
    root.addChildComponent(backB);
    backB.getProperties().set("flat", true);
    backB.onClick = [this] { showView(0); };
    facade.onView = [this](int v) { showView(v); };
    addAndMakeVisible(root);
    setResizable(true, true);
    setResizeLimits(ui::W * 3 / 4, ui::H * 3 / 4, ui::W * 2, ui::H * 2);
    if (auto* c = getConstrainer()) c->setFixedAspectRatio((double) ui::W / ui::H);
    setSize(ui::W, ui::H);
}
HouseEditor::~HouseEditor() { setLookAndFeel(nullptr); }
void HouseEditor::paint(juce::Graphics& g) {
    g.fillAll(ui::plan);
    { // blueprint paper: fine and coarse grid, like a real architect's sheet
        g.setColour(juce::Colours::white.withAlpha(0.035f));
        for (int x = 0; x < getWidth(); x += 10) g.drawVerticalLine(x, 0.f, (float) getHeight());
        for (int y = 0; y < getHeight(); y += 10) g.drawHorizontalLine(y, 0.f, (float) getWidth());
        g.setColour(juce::Colours::white.withAlpha(0.07f));
        for (int x = 0; x < getWidth(); x += 50) g.drawVerticalLine(x, 0.f, (float) getHeight());
        for (int y = 0; y < getHeight(); y += 50) g.drawHorizontalLine(y, 0.f, (float) getWidth());
    }
    if (view != 1) return;
    g.addTransform(juce::AffineTransform::scale(getWidth() / (float) ui::W));
    g.setColour(ui::ink); g.setFont(look.display(28.f));
    g.drawSingleLineText("All settings", 20, 34);
    g.setColour(ui::dim.brighter(0.3f)); g.setFont(look.text(14.f));
    g.drawSingleLineText("Every setting of " + proc.currentName() + ". The knobs in the house add to these.", 170, 34);
}
void HouseEditor::showView(int v) {
    view = v;
    facade.setVisible(v == 0); bpView.setVisible(v == 1); plan.setVisible(v == 2); backB.setVisible(v != 0);
    if (v == 2) plan.refreshBoxes(); // opening the plan must not change the sound; only moving the figure does
    if (v == 0) facade.presetChanged();
    repaint();
}
void HouseEditor::resized() {
    root.setBounds(0, 0, ui::W, ui::H);
    facade.setBounds(0, 0, ui::W, ui::H);
    plan.setBounds(0, 0, ui::W, ui::H);
    backB.setBounds(ui::W - 190, 8, 170, 30);
    bpView.setBounds(0, 46, ui::W, ui::H - 46);
    blueprint.setSize(ui::W - bpView.getScrollBarThickness(), ui::H);
    float s = getWidth() / (float) ui::W;
    root.setTransform(juce::AffineTransform::scale(s));
}

juce::AudioProcessorEditor* HouseProcessor::createEditor() { return new HouseEditor(*this); }
