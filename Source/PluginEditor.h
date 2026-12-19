#pragma once
#include "Widgets.h"
#include "ArpStepPage.h"
#include "LibraryPage.h"

class BlofeldEditorUI : public juce::AudioProcessorEditor, private juce::Timer
{
public:
    explicit BlofeldEditorUI (BlofeldEditorProcessor&);
    ~BlofeldEditorUI() override;
    void paint (juce::Graphics& g) override { g.fillAll (juce::Colour (0xff1d1f22)); }
    void resized() override;

private:
    using ModelType = blofeld::ModelType;
    void timerCallback() override;
    void refreshPorts();
    void connectSelected();
    void setMode (ModelType);
    void choosePatch (int bank, int program);
    void refreshPatchBar();
    void buildPages();
    void layoutPages();
    void layoutContent();
    void paintContent (juce::Graphics&);
    void applyZoom (int percent);
    void setStatus (const juce::String&);
    void showPatchMenu();
    float zoom() const { return (float) proc.uiZoomPercent.load() / 100.0f; }

    BlofeldEditorProcessor& proc;
    ModelType uiMode = ModelType::Single;
    ScaledContent content;

    juce::ComboBox inBox, outBox, channelBox, deviceBox;
    juce::TextButton rescanButton { "Rescan" }, connectButton { "Connect" };
    juce::TextButton singleButton { "Sound" }, multiButton { "Multi" };
    juce::ComboBox bankBox, programBox;
    juce::TextButton prevButton { "<" }, nextButton { ">" };
    juce::TextButton fetchButton { "Fetch" }, sendButton { "Send" }, patchMenuButton { "Patch..." };
    juce::Label nameLabel { {}, "Name" }, nameEditor, statusLabel, monitorLabel;
    juce::ToggleButton forwardToggle { "Play Blofeld from this track" }, sendOnLoadToggle { "Send patch when project loads" };
    juce::ToggleButton followToggle { "Follow Blofeld" }, showKeysToggle { "Keyboard" };
    juce::ComboBox zoomBox;

    juce::TabbedComponent tabs { juce::TabbedButtonBar::TabsAtTop };
    std::vector<std::pair<PageComponent*, juce::Viewport*>> pages;
    ArpStepPage* arpPage = nullptr;
    LibraryPage* libraryPage = nullptr;
    PlayerPanel player;
    std::unique_ptr<juce::FileChooser> fileChooser;

    juce::Array<juce::MidiDeviceInfo> inputs, outputs;
    juce::String transientStatus;
    int transientTicks = 0;
    bool applyingZoom = false;
    static constexpr int kMinW = 780, kMinH = 540, kMaxW = 2400, kMaxH = 1800;

    JUCE_DECLARE_NON_COPYABLE_WITH_LEAK_DETECTOR (BlofeldEditorUI)
};
