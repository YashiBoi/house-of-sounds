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
const juce::Colour dim    { 0xffb0a594 }; // 6.2:1 on brick, 7.5:1 on night (WCAG AA)
const juce::Colour lamp   { 0xffffb347 };
const juce::Colour warn   { 0xffe5484d };
const juce::Colour plan   { 0xff17324f };
constexpr int W = 1000, H = 700;
}

// shortens a string to fit maxW px, ending in "..."; never loops forever (pluginval Editor Automation hang, v0.2.1)
juce::String fitText(const juce::Font& f, juce::String s, float maxW);

class HouseLook : public juce::LookAndFeel_V4 {
public:
    HouseLook();
    juce::Font text(float h, bool bold = false) const { return juce::Font(juce::FontOptions(bold ? semiFace : medFace).withHeight(h)); }
    juce::Font mono(float h) const { return juce::Font(juce::FontOptions(monoFace).withHeight(h)); } // all numbers
    // Big Shoulders Display: drawn from Chicago signage, the city house music came from. Names and labels only.
    juce::Font display(float h) const { return juce::Font(juce::FontOptions(displayFace).withHeight(h)); }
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
    juce::Typeface::Ptr medFace, semiFace, monoFace, displayFace;
};

class RoomWindow : public juce::Component, public juce::SettableTooltipClient {
public:
    RoomWindow(int room, HouseLook& l) : roomIndex(room), look(l) { setTitle(hos::kRooms[room]); setRepaintsOnMouseActivity(true); }
    void paint(juce::Graphics&) override;
    void mouseUp(const juce::MouseEvent& e) override { if (e.mouseWasClicked() && onClick) onClick(roomIndex); }
    std::function<void(int)> onClick;
    int roomIndex; bool selected = false, hasMatches = true; float glow = 0;
    int dancers = 0; float beat = 0; // dancers in the lit window: one per sounding note, bobbing to the tempo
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
    juce::TextEditor search;
    bool global() const { return favOnly || mineOnly || tagMask != 0 || search.getText().trim().isNotEmpty(); }
    void syncChips();
    void saveUiState();
private:
    HouseProcessor& proc; HouseLook& look;
    juce::OwnedArray<juce::TextButton> chips;
    bool loadingFromSelection = false, refreshing = false;
    int getNumRows() override { return (int) items.size(); }
    void paintListBoxItem(int row, juce::Graphics&, int w, int h, bool selected) override;
    void listBoxItemClicked(int row, const juce::MouseEvent&) override;
    void selectedRowsChanged(int lastRow) override;
    void returnKeyPressed(int row) override { loadRow(row); }
    void loadRow(int row);
    juce::String getNameForRow(int row) override;
};

class FrontDoor : public juce::Component, public juce::SettableTooltipClient, private juce::Timer {
public:
    FrontDoor(HouseProcessor& p, HouseLook& l);
    void paint(juce::Graphics&) override;
    void resized() override;
    void mouseDrag(const juce::MouseEvent&) override;
    void mouseEnter(const juce::MouseEvent&) override { hover = true; repaint(); }
    void mouseExit(const juce::MouseEvent&) override { hover = false; repaint(); }
    static juce::File writeChordsMidi(int progression, int groove, int key, double bpm); // public for tests
    juce::ComboBox prog, groove, key;
    juce::TextButton playB { "Play" }, bellB { "Find key" };
    std::vector<int> highlightNotes() const; // the first chord, shown on the keyboard
    std::function<void()> onChordsChanged;
    void updateKeyNames();
private:
    HouseProcessor& proc; HouseLook& look;
    bool hover = false, dragging = false;
    juce::Rectangle<int> doorArea, namesArea;
    juce::String bellNote;
    void timerCallback() override;
};

class HouseKeys : public juce::MidiKeyboardComponent {
public:
    using MidiKeyboardComponent::MidiKeyboardComponent;
    std::vector<int> marked; // notes of the selected chord
    void drawWhiteNote(int note, juce::Graphics&, juce::Rectangle<float> area, bool isDown, bool isOver, juce::Colour lineColour, juce::Colour textColour) override;
    void drawBlackNote(int note, juce::Graphics&, juce::Rectangle<float> area, bool isDown, bool isOver, juce::Colour noteFillColour) override;
};

class Basement : public juce::Component {
    friend struct TestAccess;
public:
    Basement(HouseProcessor& p, HouseLook& l);
    void paint(juce::Graphics&) override;
    void resized() override;
    HouseKeys keys;
private:
    HouseProcessor& proc; HouseLook& look;
    static constexpr int kKnobs = hos::kNumMacros;
    juce::Slider knobs[kKnobs], vol;
    std::unique_ptr<juce::AudioProcessorValueTreeState::SliderAttachment> att[kKnobs], volAtt;
    juce::ComboBox roomBox; std::unique_ptr<juce::AudioProcessorValueTreeState::ComboBoxAttachment> roomAtt;
    juce::TextButton octDown { "-" }, octUp { "+" };
    int lowKey = 36;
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

// Floor plan (morphing): the house seen from above. Each room holds one sound; drag the figure to blend.
class FloorPlan : public juce::Component {
    friend struct TestAccess;
public:
    FloorPlan(HouseProcessor& p, HouseLook& l);
    void paint(juce::Graphics&) override;
    void resized() override;
    void mouseDown(const juce::MouseEvent& e) override { moveTo(e.position); }
    void mouseDrag(const juce::MouseEvent& e) override { moveTo(e.position); }
    juce::Rectangle<float> planArea() const { return getLocalBounds().toFloat().reduced(40.f, 0).withTrimmedTop(60.f).withTrimmedBottom(70.f); }
    void refreshBoxes();
private:
    HouseProcessor& proc; HouseLook& look;
    juce::OwnedArray<juce::ComboBox> boxes;
    void moveTo(juce::Point<float> pt);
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
    juce::TextButton prevB { juce::String::fromUTF8("\u2039") }, nextB { juce::String::fromUTF8("\u203a") }, surpriseB { "Surprise" }, undoB { "Undo" }, redoB { "Redo" },
                     abB { "A / B" }, saveB { "Save" }, planB { "Floor plan" }, blueprintB { "All settings" };
    std::function<void(int)> onView; // 1 = all settings, 2 = floor plan
    bool keyPressed(const juce::KeyPress&) override;
private:
    HouseProcessor& proc; HouseLook& look;
    juce::OwnedArray<RoomWindow> windows;
    PresetShelf shelf;
    FrontDoor door;
    Basement basement;
    int readPos = 0;
    bool lastLoad = false, lastMissing = false;
    float meter = 0, sway = 0, breath = 0;
    std::vector<juce::Point<float>> smoke;
    juce::Image backdrop; // static picture of the house, drawn once
    juce::Random fx { 3 };
    void timerCallback() override { tick(); }
    void selectRoom(int r);
    void updateWindows();
    void step(int d);
};

class HouseEditor : public juce::AudioProcessorEditor {
public:
    explicit HouseEditor(HouseProcessor&);
    ~HouseEditor() override;
    void paint(juce::Graphics&) override;
    void resized() override;
    HouseFacade& facadeView() { return facade; }
    FloorPlan& planView() { return plan; }
    void showView(int v); // 0 house, 1 all settings, 2 floor plan
    void showBlueprint(bool on) { showView(on ? 1 : 0); }
private:
    HouseProcessor& proc;
    HouseLook look;
    juce::Component root;
    HouseFacade facade;
    juce::Viewport bpView;
    Blueprint blueprint;
    FloorPlan plan;
    juce::TextButton backB { "Back to the house" };
    juce::TooltipWindow tips { this, 600 };
    int view = 0;
};
