#pragma once
#include <juce_audio_utils/juce_audio_utils.h>
#include <juce_audio_processors/juce_audio_processors.h>
#include "PluginProcessor.h"

// Concept: a townhouse at night, drawn flat like an architect's elevation.
// Roof = title, sign board = the sound's name, upper-floor windows = rooms (categories),
// ground floor = preset shelf + front door (drag chords out), basement = the six macro knobs + keyboard.
// "Blueprint" flips to a plan view with every parameter.
namespace ui {
const juce::Colour night  { 0xff12151c };
const juce::Colour brick  { 0xff2b2521 };
const juce::Colour line   { 0xff463c34 };
const juce::Colour ink    { 0xfff0e6d2 };
const juce::Colour dim    { 0xff9a8f80 };
const juce::Colour lamp   { 0xffffb347 };
const juce::Colour warn   { 0xffe5484d };
const juce::Colour plan   { 0xff17324f };
constexpr int W = 1000, H = 700;
}

class HouseLook : public juce::LookAndFeel_V4 {
public:
    HouseLook();
    juce::Font text(float h, bool bold = false) const { return juce::Font(juce::FontOptions(bold ? semiFace : medFace).withHeight(h)); }
    juce::Font mono(float h) const { return juce::Font(juce::FontOptions(monoFace).withHeight(h)); } // all numbers
    void drawRotarySlider(juce::Graphics&, int x, int y, int w, int h, float pos, float a0, float a1, juce::Slider&) override;
    void drawLinearSlider(juce::Graphics&, int x, int y, int w, int h, float pos, float minP, float maxP, juce::Slider::SliderStyle, juce::Slider&) override;
    void drawToggleButton(juce::Graphics&, juce::ToggleButton&, bool hl, bool down) override;
    void drawButtonBackground(juce::Graphics&, juce::Button&, const juce::Colour&, bool hl, bool down) override;
    void drawButtonText(juce::Graphics&, juce::TextButton&, bool, bool) override;
    void drawComboBox(juce::Graphics&, int w, int h, bool down, int, int, int, int, juce::ComboBox&) override;
    juce::Font getComboBoxFont(juce::ComboBox&) override { return text(14.f); }
    juce::Font getPopupMenuFont() override { return text(15.f); }
    juce::Font getLabelFont(juce::Label& l) override { return dynamic_cast<juce::Slider*>(l.getParentComponent()) ? mono(12.f) : text(13.f); }
    void drawPopupMenuBackground(juce::Graphics&, int w, int h) override;
    void drawTooltip(juce::Graphics&, const juce::String&, int w, int h) override;
    juce::Rectangle<int> getTooltipBounds(const juce::String&, juce::Point<int>, juce::Rectangle<int>) override;
    juce::Label* createSliderTextBox(juce::Slider&) override;
private:
    juce::Typeface::Ptr medFace, semiFace, monoFace;
};

class RoomWindow : public juce::Component, public juce::SettableTooltipClient {
public:
    RoomWindow(int room, HouseLook& l) : roomIndex(room), look(l) { setTitle(hos::kRooms[room]); setRepaintsOnMouseActivity(true); }
    void paint(juce::Graphics&) override;
    void mouseUp(const juce::MouseEvent& e) override { if (e.mouseWasClicked() && onClick) onClick(roomIndex); }
    std::function<void(int)> onClick;
    int roomIndex; bool selected = false, hasMatches = true; float glow = 0;
private:
    HouseLook& look;
};

class PresetShelf : public juce::Component, private juce::ListBoxModel {
    friend struct TestAccess;
public:
    PresetShelf(HouseProcessor& p, HouseLook& l);
    void resized() override;
    void paint(juce::Graphics&) override;
    void refresh();
    int room = 0, tagMask = 0; bool favOnly = false, mineOnly = false;
    juce::Array<juce::File> mine; // user presets, shown as negative item ids
    std::function<void()> onFilterChanged;
    std::vector<int> items;
    juce::ListBox list { "Presets", this };
private:
    HouseProcessor& proc; HouseLook& look;
    juce::OwnedArray<juce::TextButton> chips;
    int getNumRows() override { return (int) items.size(); }
    void paintListBoxItem(int row, juce::Graphics&, int w, int h, bool selected) override;
    void listBoxItemClicked(int row, const juce::MouseEvent&) override;
    void returnKeyPressed(int row) override { if (row >= 0 && row < (int) items.size()) { int i = items[(size_t) row]; if (i >= 0) proc.loadFactoryPreset(i); else proc.loadUserPreset(mine[-i - 1]); } }
    juce::String getNameForRow(int row) override;
};

class FrontDoor : public juce::Component, public juce::SettableTooltipClient {
public:
    FrontDoor(HouseProcessor& p, HouseLook& l);
    void paint(juce::Graphics&) override;
    void resized() override;
    void mouseDrag(const juce::MouseEvent&) override;
    void mouseEnter(const juce::MouseEvent&) override { hover = true; repaint(); }
    void mouseExit(const juce::MouseEvent&) override { hover = false; repaint(); }
    static juce::File writeChordsMidi(int progression, int key, double bpm); // public for tests
    juce::ComboBox prog, key;
private:
    HouseProcessor& proc; HouseLook& look;
    bool hover = false, dragging = false;
    juce::Rectangle<int> doorArea, namesArea;
public:
    static juce::StringArray chordNames(int progression, int key);
};

class Basement : public juce::Component {
public:
    Basement(HouseProcessor& p, HouseLook& l);
    void paint(juce::Graphics&) override;
    void resized() override;
private:
    HouseProcessor& proc; HouseLook& look;
    juce::Slider knobs[6];
    std::unique_ptr<juce::AudioProcessorValueTreeState::SliderAttachment> att[6];
    juce::MidiKeyboardComponent keys;
};

class Blueprint : public juce::Component {
public:
    Blueprint(HouseProcessor& p, HouseLook& l);
    void paint(juce::Graphics&) override;
    void resized() override;
private:
    HouseProcessor& proc; HouseLook& look;
    struct Ctl { int id; std::unique_ptr<juce::Component> c; std::unique_ptr<juce::Label> lab; };
    std::vector<Ctl> ctls;
    std::vector<std::unique_ptr<juce::AudioProcessorValueTreeState::SliderAttachment>> sAtt;
    std::vector<std::unique_ptr<juce::AudioProcessorValueTreeState::ComboBoxAttachment>> cAtt;
    std::vector<std::unique_ptr<juce::AudioProcessorValueTreeState::ButtonAttachment>> bAtt;
    juce::StringArray groups;
};

class HouseFacade : public juce::Component, private juce::Timer {
    friend struct TestAccess; // tests click through the UI
public:
    HouseFacade(HouseProcessor& p, HouseLook& l);
    ~HouseFacade() override;
    void paint(juce::Graphics&) override;
    void resized() override;
    void presetChanged();
    void tick(); // public so the snapshot tool can step animations
    juce::TextButton prevB { juce::String::fromUTF8("\u2039") }, nextB { juce::String::fromUTF8("\u203a") }, surpriseB { "Surprise" }, undoB { "Undo" }, saveB { "Save" }, blueprintB { "All settings" };
    juce::ShapeButton favB { "Favorite", juce::Colours::transparentBlack, juce::Colours::transparentBlack, juce::Colours::transparentBlack };
    std::function<void(bool)> onBlueprint;
private:
    HouseProcessor& proc; HouseLook& look;
    juce::OwnedArray<RoomWindow> windows;
    PresetShelf shelf;
    FrontDoor door;
    Basement basement;
    int readPos = 0;
    bool lastLoad = false, lastMissing = false;
    float meter = 0;
    void timerCallback() override { tick(); }
    void selectRoom(int r);
    void updateWindows();
};

class HouseEditor : public juce::AudioProcessorEditor {
public:
    explicit HouseEditor(HouseProcessor&);
    ~HouseEditor() override;
    void paint(juce::Graphics&) override;
    void resized() override;
    HouseFacade& facadeView() { return facade; }
    void showBlueprint(bool on);
private:
    HouseProcessor& proc;
    HouseLook look;
    juce::Component root;
    HouseFacade facade;
    juce::Viewport planView;
    Blueprint blueprint;
    juce::TextButton backB { "Back to the house" };
    juce::TooltipWindow tips { this, 600 };
};
