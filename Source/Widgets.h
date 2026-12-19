// Widgets.h — reusable editor parts: knobs bound to parameters, sections, pages, the player keyboard.
#pragma once
#include <juce_audio_processors/juce_audio_processors.h>
#include <juce_audio_utils/juce_audio_utils.h>
#include "PluginProcessor.h"

juce::Colour accentColour();
juce::Font uiFont (float size, bool bold = false);

/** One knob / menu / switch bound to a Venom parameter. */
class ParamControl : public juce::Component
{
public:
    ParamControl (BlofeldEditorProcessor&, blofeld::ModelType, int defIndex);
    bool refresh();      // true if the control appeared / disappeared (FX slots)
    void resized() override;
    int cellsWide() const;
    bool shouldShow = true;   // false = hidden (unused effect slot)

private:
    BlofeldEditorProcessor& proc;
    blofeld::ModelType type;
    int index;
    const blofeld::Def& def;
    juce::Label name;
    juce::Slider knob;
    juce::ComboBox combo;
    juce::ToggleButton toggle;
    bool updating = false;
    int shown = -99999;
    int fxParam = -1, fxTypeIndex = -1, fxType = -1;   // effect slots relabel per effect type
    juce::String fxLabel;
};

/** A titled box of controls, e.g. "Env 1 (Amp)". */
class SectionBox : public juce::Component
{
public:
    SectionBox (const juce::String& title);
    void add (std::unique_ptr<ParamControl>);
    juce::Point<int> layoutFor (int maxWidth);    // returns size, positions children
    void paint (juce::Graphics&) override;
    std::vector<std::unique_ptr<ParamControl>> controls;
private:
    juce::String title;
};

/** A tab page: sections flowed left-to-right, scrollable. */
class PageComponent : public juce::Component
{
public:
    void addSection (std::unique_ptr<SectionBox>);
    int layoutForWidth (int width);
    void refresh();
    std::vector<std::unique_ptr<SectionBox>> sections;
};

class PlayerPanel : public juce::Component
{
public:
    explicit PlayerPanel (BlofeldEditorProcessor&);
    void paint (juce::Graphics&) override;
    void resized() override;
private:
    void setOctave (int o);
    BlofeldEditorProcessor& proc;
    juce::Slider pitchWheel, modWheel, velocitySlider;
    juce::Label pitchLabel { {}, "Pitch" }, modLabel { {}, "Mod" }, velLabel { {}, "Velocity" };
    juce::TextButton octDown { "Oct -" }, octUp { "Oct +" }, panic { "Panic" };
    juce::Label octLabel;
    juce::MidiKeyboardComponent keyboard;
    int octave = 3;
};

/** Holds the whole UI at its logical size; the editor scales it for the zoom setting. */
struct ScaledContent : public juce::Component
{
    std::function<void()> onResize;
    std::function<void (juce::Graphics&)> onPaint;
    void resized() override { if (onResize) onResize(); }
    void paint (juce::Graphics& g) override { if (onPaint) onPaint (g); }
};

