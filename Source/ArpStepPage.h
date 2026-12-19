// ArpStepPage.h — visual editor for the Blofeld's 16-step user arpeggiator pattern
// (step type, accent, glide, timing, length per step) plus the main arpeggiator settings.
#pragma once
#include "Widgets.h"

class StepGrid : public juce::Component, public juce::SettableTooltipClient
{
public:
    explicit StepGrid (BlofeldEditorProcessor&);
    void paint (juce::Graphics&) override;
    void mouseDown (const juce::MouseEvent&) override;
    void mouseDrag (const juce::MouseEvent&) override;
    void mouseUp (const juce::MouseEvent&) override;
    void refresh() { repaint(); }

    enum Row { StepType, Accent, Glide, Timing, Length, NumRows };
private:
    int idx (int step, Row r) const { return defIndex[(size_t) step][(size_t) r]; }
    int value (int step, Row r) const;
    void setFromMouse (juce::Point<float>, bool firstClick, const juce::ModifierKeys&);
    juce::Rectangle<float> cell (int step, Row r) const;
    juce::Rectangle<float> rowArea (Row r) const;

    BlofeldEditorProcessor& proc;
    std::array<std::array<int, NumRows>, 16> defIndex {};
    int patternIndex = -1, patternLengthIndex = -1;
    int dragRow = -1, glideTarget = 0;
    std::vector<std::pair<int, int>> gestures;
};

class ArpStepPage : public juce::Component
{
public:
    explicit ArpStepPage (BlofeldEditorProcessor&);
    void resized() override;
    void paint (juce::Graphics&) override;
    void refresh();
private:
    void setAll (StepGrid::Row, int value);
    BlofeldEditorProcessor& proc;
    PageComponent settings;
    StepGrid grid;
    juce::TextButton useUserButton { "Use this pattern" }, resetButton { "Reset steps" }, randomButton { "Randomize" };
    juce::Label help;
};
