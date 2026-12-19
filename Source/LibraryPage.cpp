#include "LibraryPage.h"

using blofeld::ModelType;

//==============================================================================
juce::Rectangle<int> SlotGrid::cell (int i) const
{
    const int cols = 8, rows = 16;
    const float w = (float) getWidth() / cols, h = (float) getHeight() / rows;
    return juce::Rectangle<float> ((i / rows) * w, (i % rows) * h, w, h).toNearestInt().reduced (1);
}

int SlotGrid::slotAt (juce::Point<int> p) const
{
    for (int i = 0; i < 128; ++i) if (cell (i).contains (p)) return i;
    return -1;
}

void SlotGrid::paint (juce::Graphics& g)
{
    g.fillAll (juce::Colour (0xff17191c));
    const auto& lib = proc.library;
    g.setFont (uiFont (12.0f));
    for (int i = 0; i < 128; ++i)
    {
        auto r = cell (i);
        const bool has = ! lib.banks[(size_t) bank][(size_t) i].empty();
        g.setColour (i == selected ? accentColour().darker (0.4f) : has ? juce::Colour (0xff2c3035) : juce::Colour (0xff202328));
        g.fillRect (r);
        g.setColour (i == selected ? juce::Colours::white : juce::Colours::grey);
        g.drawText (juce::String (i + 1).paddedLeft ('0', 3), r.removeFromLeft (30), juce::Justification::centredRight);
        g.setColour (has ? juce::Colours::white : juce::Colours::darkgrey);
        g.drawText (has ? lib.nameAt (bank, i) : "-", r.reduced (5, 0), juce::Justification::centredLeft);
    }
}

void SlotGrid::mouseDown (const juce::MouseEvent& e)
{
    const int s = slotAt (e.getPosition());
    if (s >= 0) { selected = s; repaint(); if (onSelect) onSelect(); }
}

void SlotGrid::mouseDoubleClick (const juce::MouseEvent& e)
{
    if (slotAt (e.getPosition()) >= 0 && onAudition) onAudition();
}

//==============================================================================
LibraryPage::LibraryPage (BlofeldEditorProcessor& p) : proc (p), grid (p)
{
    for (auto* c : std::initializer_list<juce::Component*> { &typeBox, &bankBox, &getButton, &getAllButton, &sendButton, &cancelButton,
             &openButton, &saveBankButton, &saveAllButton, &saveOneButton, &auditionButton, &fromEditorButton, &writeSlotButton,
             &progress, &selLabel, &help, &grid })
        addAndMakeVisible (c);

    typeBox.addItem ("Sounds", 1);
    typeBox.addItem ("Multis", 2);
    typeBox.setSelectedId (proc.library.type == ModelType::Multi ? 2 : 1, juce::dontSendNotification);
    typeBox.onChange = [this] { fillBanks(); refresh(); };
    bankBox.onChange = [this] { grid.bank = viewBank(); refresh(); };
    fillBanks();

    getButton.setTooltip ("Read the chosen bank (128 patches, about 30 s) from the Blofeld");
    getButton.onClick = [this] { proc.libRead (viewType(), viewBank(), viewBank()); };
    getAllButton.setTooltip ("Read all 1024 Sounds (banks A-H, about 4 minutes) - a full backup");
    getAllButton.onClick = [this] { proc.libRead (ModelType::Single, 0, 7); };
    sendButton.setTooltip ("Write every patch shown into the same bank of the Blofeld");
    sendButton.onClick = [this]
    {
        const int bank = viewBank();
        const auto where = viewType() == ModelType::Multi ? juce::String ("the Multi memory") : "bank " + blofeld::bankName (ModelType::Single, bank);
        confirm ("Send bank to Blofeld", "This overwrites the patches in " + where + " of the Blofeld that have a patch in this list.\n"
                 "Tip: back up first (Get all 8 banks, then Save all .syx).\n\nContinue?", [this, bank] { proc.libWriteBank (bank, bank); });
    };
    cancelButton.onClick = [this] { proc.libCancel(); };

    openButton.setTooltip ("Open a .syx file: one patch goes into the editor; banks fill this list");
    openButton.onClick = [this] { openFile(); };
    saveBankButton.onClick = [this] { saveFile (false); };
    saveAllButton.setTooltip ("Save every bank in the list into one .syx file");
    saveAllButton.onClick = [this] { saveFile (true); };
    saveOneButton.onClick = [this] { saveSelected(); };

    auditionButton.setTooltip ("Load the selected patch into the editor and the Blofeld's edit buffer (or double-click it)");
    auditionButton.onClick = [this] { proc.libAudition (viewBank(), grid.selected); };
    fromEditorButton.setTooltip ("Put the editor's current patch into the selected slot of this list");
    fromEditorButton.onClick = [this] { proc.libFromEditor (viewBank(), grid.selected); };
    writeSlotButton.setTooltip ("Store only the selected patch into the Blofeld at the same bank / number");
    writeSlotButton.onClick = [this]
    {
        const int bank = viewBank(), n = grid.selected;
        if (proc.library.banks[(size_t) bank][(size_t) n].empty()) return;
        confirm ("Write slot", "Overwrite Blofeld " + (viewType() == ModelType::Multi ? juce::String ("Multi ") : blofeld::bankName (ModelType::Single, bank))
                 + juce::String (n + 1).paddedLeft ('0', 3) + " with \"" + proc.library.nameAt (bank, n) + "\"?",
                 [this, bank, n] { proc.libWriteSlot (bank, n, bank, n); progress.setText ("Written.", juce::dontSendNotification); });
    };

    grid.onSelect   = [this] { refresh(); };
    grid.onAudition = [this] { proc.libAudition (viewBank(), grid.selected); };

    help.setFont (uiFont (11.5f));
    help.setColour (juce::Label::textColourId, juce::Colours::grey);
    help.setText ("Double-click a patch to hear it (loads into the editor + Blofeld edit buffer; nothing is stored). All 8 Sound banks "
                  "and the Multis are writable. Files: standard Blofeld .syx (single patches, banks or full backups, e.g. from the "
                  "Blofeld itself, Edisyn or the Waldorf sound sets).", juce::dontSendNotification);
    help.setJustificationType (juce::Justification::topLeft);
    refresh();
}

int LibraryPage::viewBank() const { return viewType() == ModelType::Multi ? 0 : juce::jmax (0, bankBox.getSelectedId() - 1); }

void LibraryPage::fillBanks()
{
    bankBox.clear (juce::dontSendNotification);
    if (viewType() == ModelType::Multi) { bankBox.addItem ("Multis 1-128", 1); bankBox.setSelectedId (1, juce::dontSendNotification); }
    else
    {
        for (int b = 0; b < 8; ++b) bankBox.addItem ("Bank " + blofeld::bankName (ModelType::Single, b), b + 1);
        bankBox.setSelectedId (1, juce::dontSendNotification);
    }
    getAllButton.setVisible (viewType() == ModelType::Single);
    grid.bank = viewBank();
}

void LibraryPage::confirm (const juce::String& title, const juce::String& msg, std::function<void()> action)
{
    juce::AlertWindow::showOkCancelBox (juce::MessageBoxIconType::WarningIcon, title, msg, "Yes", "Cancel", this,
        juce::ModalCallbackFunction::create ([action] (int r) { if (r == 1) action(); }));
}

void LibraryPage::refresh()
{
    const auto& lib = proc.library;
    if (lib.type != viewType())
    {
        bool any = false;
        for (auto& b : lib.banks) for (auto& s : b) if (! s.empty()) any = true;
        if (any) { typeBox.setSelectedId (lib.type == ModelType::Multi ? 2 : 1, juce::dontSendNotification); fillBanks(); }
    }
    grid.bank = viewBank();
    const int count = lib.count (viewBank());
    const bool busy = proc.libraryBusy();
    progress.setText (busy || proc.libraryProgress.isNotEmpty() ? proc.libraryProgress
                      : (count == 0 ? juce::String ("Empty - get a bank from the Blofeld or open a .syx file")
                                    : lib.source + "  (" + juce::String (count) + " in this bank)"),
                      juce::dontSendNotification);
    const int n = grid.selected;
    selLabel.setText ("Selected: " + juce::String (n + 1).paddedLeft ('0', 3) + " " + lib.nameAt (viewBank(), n), juce::dontSendNotification);
    for (auto* b : { &getButton, &getAllButton, &sendButton, &openButton, &auditionButton, &fromEditorButton, &writeSlotButton })
        b->setEnabled (! busy);
    cancelButton.setEnabled (busy);
    grid.repaint();
}

void LibraryPage::openFile()
{
    chooser = std::make_unique<juce::FileChooser> ("Open Blofeld SysEx file", juce::File::getSpecialLocation (juce::File::userDocumentsDirectory), "*.syx;*.mid");
    chooser->launchAsync (juce::FileBrowserComponent::openMode | juce::FileBrowserComponent::canSelectFiles, [this] (const juce::FileChooser& fc)
    {
        auto f = fc.getResult();
        if (! f.existsAsFile()) return;
        juce::String err;
        auto entries = blofeld::readSyxFile (f, err);
        if (entries.empty()) { progress.setText (err, juce::dontSendNotification); return; }
        if (entries.size() == 1)
        {
            proc.loadIntoEditor (entries[0].type, entries[0].data, true);
            progress.setText ("Loaded " + f.getFileName() + " into the editor and the Blofeld's edit buffer.", juce::dontSendNotification);
            return;
        }
        BlofeldEditorProcessor::Library lib;
        lib.type = entries[0].type;
        lib.source = f.getFileName();
        int next = 0, skipped = 0, firstBank = -1;
        for (auto& e : entries)
        {
            if (e.type != lib.type) { ++skipped; continue; }
            int bank, slot;
            if (! e.isEditBuffer()) { bank = lib.type == ModelType::Multi ? 0 : juce::jlimit (0, 7, e.bank); slot = e.number; }
            else { bank = lib.type == ModelType::Multi ? 0 : juce::jlimit (0, 7, next / 128); slot = next % 128; }
            lib.banks[(size_t) bank][(size_t) slot] = e.data;
            if (firstBank < 0) firstBank = bank;
            next = bank * 128 + slot + 1;
        }
        proc.library = lib;
        proc.libraryProgress.clear();
        typeBox.setSelectedId (lib.type == ModelType::Multi ? 2 : 1, juce::dontSendNotification);
        fillBanks();
        bankBox.setSelectedId (juce::jmax (0, firstBank) + 1, juce::dontSendNotification);
        refresh();
        if (skipped) progress.setText (progress.getText() + "  (" + juce::String (skipped) + " patches of the other type skipped)", juce::dontSendNotification);
    });
}

void LibraryPage::saveFile (bool allBanks)
{
    const auto& lib = proc.library;
    std::vector<juce::MidiMessage> msgs;
    const int b0 = allBanks ? 0 : viewBank(), b1 = allBanks ? 7 : viewBank();
    for (int b = b0; b <= b1; ++b)
        for (int i = 0; i < 128; ++i)
            if (! lib.banks[(size_t) b][(size_t) i].empty())
                msgs.push_back (blofeld::makeDump (0x7F, lib.type, lib.type == ModelType::Multi ? 0 : b, i, lib.banks[(size_t) b][(size_t) i]));
    if (msgs.empty()) { progress.setText ("Nothing to save.", juce::dontSendNotification); return; }

    const auto name = allBanks ? juce::String ("Blofeld all banks.syx")
                               : (lib.type == ModelType::Multi ? juce::String ("Blofeld Multis.syx") : "Blofeld bank " + blofeld::bankName (lib.type, viewBank()) + ".syx");
    chooser = std::make_unique<juce::FileChooser> ("Save as .syx", juce::File::getSpecialLocation (juce::File::userDocumentsDirectory).getChildFile (name), "*.syx");
    chooser->launchAsync (juce::FileBrowserComponent::saveMode | juce::FileBrowserComponent::warnAboutOverwriting, [this, msgs] (const juce::FileChooser& fc)
    {
        auto f = fc.getResult();
        if (f == juce::File()) return;
        f = f.withFileExtension ("syx");
        progress.setText (blofeld::writeSyxFile (f, msgs) ? "Saved " + juce::String ((int) msgs.size()) + " patches to " + f.getFullPathName()
                                                          : "Could not write the file", juce::dontSendNotification);
    });
}

void LibraryPage::saveSelected()
{
    const auto& lib = proc.library;
    const auto& d = lib.banks[(size_t) viewBank()][(size_t) grid.selected];
    if (d.empty()) return;
    auto msg = blofeld::makeDump (0x7F, lib.type, blofeld::kEditBank, 0, d);
    chooser = std::make_unique<juce::FileChooser> ("Save patch as .syx",
        juce::File::getSpecialLocation (juce::File::userDocumentsDirectory).getChildFile (lib.nameAt (viewBank(), grid.selected).trim() + ".syx"), "*.syx");
    chooser->launchAsync (juce::FileBrowserComponent::saveMode | juce::FileBrowserComponent::warnAboutOverwriting, [this, msg] (const juce::FileChooser& fc)
    {
        auto f = fc.getResult();
        if (f == juce::File()) return;
        f = f.withFileExtension ("syx");
        progress.setText (blofeld::writeSyxFile (f, { msg }) ? "Saved " + f.getFullPathName() : "Could not write the file", juce::dontSendNotification);
    });
}

void LibraryPage::paint (juce::Graphics& g) { g.fillAll (juce::Colour (0xff26292d)); }

void LibraryPage::resized()
{
    auto r = getLocalBounds().reduced (10, 8);
    auto row = r.removeFromTop (28);
    auto put = [&row] (juce::Component& c, int w) { c.setBounds (row.removeFromLeft (w).reduced (2)); };
    put (typeBox, 90); put (bankBox, 120); put (getButton, 90); put (getAllButton, 120); put (sendButton, 150); put (cancelButton, 70);
    progress.setBounds (row.reduced (6, 0));

    r.removeFromTop (4);
    row = r.removeFromTop (28);
    put (openButton, 100); put (saveBankButton, 120); put (saveAllButton, 110); put (saveOneButton, 110);
    row.removeFromLeft (12);
    put (auditionButton, 120); put (fromEditorButton, 100); put (writeSlotButton, 140);
    selLabel.setBounds (row.reduced (6, 0));

    help.setBounds (r.removeFromBottom (32));
    grid.setBounds (r.reduced (0, 6));
}
