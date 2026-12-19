// LibraryPage.h — "Library" tab: banks of Sounds (A-H) / Multis from the Blofeld or .syx files.
#pragma once
#include "Widgets.h"

class SlotGrid : public juce::Component
{
public:
    explicit SlotGrid (BlofeldEditorProcessor& p) : proc (p) {}
    void paint (juce::Graphics&) override;
    void mouseDown (const juce::MouseEvent&) override;
    void mouseDoubleClick (const juce::MouseEvent&) override;
    int selected = 0, bank = 0;
    std::function<void()> onSelect, onAudition;
private:
    int slotAt (juce::Point<int>) const;
    juce::Rectangle<int> cell (int i) const;
    BlofeldEditorProcessor& proc;
};

class LibraryPage : public juce::Component
{
public:
    explicit LibraryPage (BlofeldEditorProcessor&);
    void resized() override;
    void paint (juce::Graphics&) override;
    void refresh();
private:
    void fillBanks();
    void openFile();
    void saveFile (bool allBanks);
    void saveSelected();
    void confirm (const juce::String& title, const juce::String& msg, std::function<void()> action);
    int viewBank() const;
    blofeld::ModelType viewType() const { return typeBox.getSelectedId() == 2 ? blofeld::ModelType::Multi : blofeld::ModelType::Single; }

    BlofeldEditorProcessor& proc;
    std::unique_ptr<juce::FileChooser> chooser;
    juce::ComboBox typeBox, bankBox;
    juce::TextButton getButton { "Get bank" }, getAllButton { "Get all 8 banks" }, sendButton { "Send bank to Blofeld" }, cancelButton { "Cancel" };
    juce::TextButton openButton { "Open .syx..." }, saveBankButton { "Save bank .syx..." }, saveAllButton { "Save all .syx..." }, saveOneButton { "Save selected..." };
    juce::TextButton auditionButton { "Load into editor" }, fromEditorButton { "Editor -> slot" }, writeSlotButton { "Write slot to Blofeld" };
    juce::Label progress, selLabel, help;
    SlotGrid grid;
};
