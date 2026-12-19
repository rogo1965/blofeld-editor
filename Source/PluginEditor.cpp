#include "PluginEditor.h"
#include <map>

using blofeld::ModelType;

BlofeldEditorUI::BlofeldEditorUI (BlofeldEditorProcessor& p)
    : AudioProcessorEditor (p), proc (p), player (p)
{
    for (auto* c : std::initializer_list<juce::Component*> {
             &inBox, &outBox, &channelBox, &deviceBox, &rescanButton, &connectButton,
             &singleButton, &multiButton, &bankBox, &programBox, &prevButton, &nextButton,
             &fetchButton, &sendButton, &patchMenuButton, &nameLabel, &nameEditor,
             &statusLabel, &monitorLabel, &forwardToggle, &sendOnLoadToggle, &followToggle, &showKeysToggle, &zoomBox,
             &tabs, &player })
        content.addAndMakeVisible (c);
    addAndMakeVisible (content);
    content.onResize = [this] { layoutContent(); };
    content.onPaint  = [this] (juce::Graphics& g) { paintContent (g); };

    // --- connection ---
    inBox.setTextWhenNothingSelected ("MIDI In (from Blofeld)");
    outBox.setTextWhenNothingSelected ("MIDI Out (to Blofeld)");
    for (int ch = 1; ch <= 16; ++ch) channelBox.addItem ("Ch " + juce::String (ch), ch);
    channelBox.setSelectedId (proc.midiChannel.load(), juce::dontSendNotification);
    channelBox.setTooltip ("The Blofeld's Global MIDI channel (Global menu > Channel): notes and patch changes go here");
    channelBox.onChange = [this] { proc.midiChannel = channelBox.getSelectedId(); };
    deviceBox.addItem ("Dev ID: any", 128);
    for (int d = 0; d < 127; ++d) deviceBox.addItem ("Dev ID " + juce::String (d), d + 1);
    deviceBox.setSelectedId (proc.getIO().deviceId.load() == 0x7F ? 128 : proc.getIO().deviceId.load() + 1, juce::dontSendNotification);
    deviceBox.setTooltip ("SysEx device ID (Blofeld Global menu > Device ID). \"any\" (broadcast) works with a single Blofeld.");
    deviceBox.onChange = [this] { const int id = deviceBox.getSelectedId(); proc.getIO().deviceId = id == 128 ? 0x7F : id - 1; };
    rescanButton.onClick  = [this] { refreshPorts(); };
    connectButton.onClick = [this] { connectSelected(); };

    // --- mode + patch browser ---
    singleButton.onClick = [this] { setMode (ModelType::Single); proc.fetch (ModelType::Single); };
    multiButton.onClick  = [this] { setMode (ModelType::Multi);  proc.fetch (ModelType::Multi); };
    singleButton.setTooltip ("Edit the Sound in the Blofeld's edit buffer");
    multiButton.setTooltip ("Edit the Multi (16 parts). Select a Multi to put the Blofeld into Multi mode.");
    for (int n = 0; n < 128; ++n) programBox.addItem (juce::String (n + 1).paddedLeft ('0', 3), n + 1);
    bankBox.onChange    = [this] { choosePatch (bankBox.getSelectedId() - 1, programBox.getSelectedId() - 1); };
    programBox.onChange = [this] { choosePatch (bankBox.getSelectedId() - 1, programBox.getSelectedId() - 1); };
    auto step = [this] (int dir)
    {
        if (uiMode == ModelType::Multi) { choosePatch (0, (proc.currentMulti + dir + 128) % 128); return; }
        int b = proc.currentBank, n = proc.currentProgram + dir;
        if (n > 127) { n = 0;   b = (b + 1) % 8; }
        if (n < 0)   { n = 127; b = (b + 7) % 8; }
        choosePatch (b, n);
    };
    prevButton.onClick = [step] { step (-1); };
    nextButton.onClick = [step] { step (+1); };

    fetchButton.setTooltip ("Read the Blofeld's current Sound / Multi into the editor");
    sendButton.setTooltip ("Write the editor's Sound / Multi into the Blofeld's edit buffer (use Patch... > Store to keep it)");
    fetchButton.onClick = [this] { proc.fetch (uiMode); setStatus ("Requested..."); };
    sendButton.onClick  = [this] { proc.send (uiMode); setStatus ("Sent to the Blofeld's edit buffer."); };
    patchMenuButton.setTooltip ("Store into the Blofeld's memory, or load / save a .syx file");
    patchMenuButton.onClick = [this] { showPatchMenu(); };

    nameEditor.setEditable (true);
    nameEditor.setColour (juce::Label::outlineColourId, juce::Colours::grey);
    nameEditor.onTextChange = [this] { proc.setPatchName (uiMode, nameEditor.getText().substring (0, 16)); };

    forwardToggle.setToggleState (proc.forwardTrackMidi.load(), juce::dontSendNotification);
    forwardToggle.onClick = [this] { proc.forwardTrackMidi = forwardToggle.getToggleState(); };
    sendOnLoadToggle.setToggleState (proc.sendPatchOnLoad.load(), juce::dontSendNotification);
    sendOnLoadToggle.onClick = [this] { proc.sendPatchOnLoad = sendOnLoadToggle.getToggleState(); };
    followToggle.setToggleState (proc.followBlofeld.load(), juce::dontSendNotification);
    followToggle.setTooltip ("When you change the patch on the Blofeld itself, the editor re-reads it automatically");
    followToggle.onClick = [this] { proc.followBlofeld = followToggle.getToggleState(); };
    showKeysToggle.setToggleState (true, juce::dontSendNotification);
    showKeysToggle.onClick = [this] { layoutContent(); };
    for (int z : { 60, 70, 80, 90, 100, 110, 125, 150, 175, 200 }) zoomBox.addItem ("Zoom " + juce::String (z) + "%", z);
    zoomBox.setSelectedId (proc.uiZoomPercent.load(), juce::dontSendNotification);
    zoomBox.setTooltip ("Scale the whole window. Drag the bottom-right corner to resize.");
    zoomBox.onChange = [this] { applyZoom (zoomBox.getSelectedId()); };

    monitorLabel.setFont (uiFont (11.0f));
    monitorLabel.setColour (juce::Label::textColourId, juce::Colours::grey);

    proc.onModelChanged = [this] (ModelType t) { if (t != uiMode) setMode (t); refreshPatchBar(); };
    proc.onStatus = [this] (const juce::String& s) { setStatus (s); };
    proc.onLibraryChanged = [this] { if (libraryPage != nullptr) libraryPage->refresh(); };

    tabs.setTabBarDepth (28);
    tabs.setOutline (0);
    buildPages();
    refreshPorts();
    setMode (proc.currentMode);
    setResizable (true, true);
    applyZoom (proc.uiZoomPercent.load());
    startTimerHz (12);
}

BlofeldEditorUI::~BlofeldEditorUI()
{
    proc.onModelChanged = nullptr;
    proc.onStatus = nullptr;
    proc.onLibraryChanged = nullptr;
}

void BlofeldEditorUI::buildPages()
{
    juce::StringArray tabOrder;
    std::map<juce::String, std::pair<PageComponent*, std::map<juce::String, SectionBox*>>> byTab;
    for (auto t : { ModelType::Single, ModelType::Multi })
    {
        auto& m = proc.model (t);
        for (int i = 0; i < m.numDefs; ++i)
        {
            const auto& d = m.defs[i];
            juce::String tab (d.tab);
            if (tab == "Arp" || tab == "Arp Steps") continue;     // on the Arp page
            if (! byTab.count (tab)) { tabOrder.add (tab); byTab[tab] = { new PageComponent(), {} }; }
            auto& entry = byTab[tab];
            juce::String sec (d.section);
            if (! entry.second.count (sec))
            {
                auto box = std::make_unique<SectionBox> (sec);
                entry.second[sec] = box.get();
                entry.first->addSection (std::move (box));
            }
            entry.second[sec]->add (std::make_unique<ParamControl> (proc, t, i));
        }
    }
    for (auto& kv : byTab)
    {
        auto& secs = kv.second.first->sections;
        std::stable_sort (secs.begin(), secs.end(), [] (const auto& a, const auto& b)
        {
            auto key = [] (SectionBox& s) { auto n = s.getName(); return (n == "Mixer" || n == "Patch" ? "zz" : n == "Multi" ? " " : "") + n; };
            return key (*a).compareNatural (key (*b)) < 0;
        });
    }
    const juce::StringArray preferred { "Osc", "Filter", "Env", "LFO", "Mod", "FX" };
    juce::StringArray ordered;
    for (auto& t : preferred) if (tabOrder.contains (t)) ordered.add (t);
    for (auto& t : tabOrder)  if (! ordered.contains (t)) ordered.add (t);

    for (auto& tab : ordered)
    {
        if (tab.startsWith ("Multi") && arpPage == nullptr)
        {
            arpPage = new ArpStepPage (proc);
            tabs.addTab ("Arp", juce::Colour (0xff26292d), arpPage, true);
            pages.push_back ({ nullptr, nullptr });
        }
        auto* vp = new juce::Viewport();
        vp->setScrollBarsShown (true, false);
        vp->setViewedComponent (byTab[tab].first, true);
        tabs.addTab (tab, tab.startsWith ("Multi") ? juce::Colour (0xff2b2f3a) : juce::Colour (0xff26292d), vp, true);
        pages.push_back ({ byTab[tab].first, vp });
    }
    libraryPage = new LibraryPage (proc);
    tabs.addTab ("Library", juce::Colour (0xff2b3a2f), libraryPage, true);
    pages.push_back ({ nullptr, nullptr });
}

void BlofeldEditorUI::layoutPages()
{
    for (auto& [page, vp] : pages)
        if (page != nullptr) page->layoutForWidth (juce::jmax (300, tabs.getWidth() - vp->getScrollBarThickness() - 4));
}

void BlofeldEditorUI::setMode (ModelType t)
{
    uiMode = t;
    singleButton.setToggleState (t == ModelType::Single, juce::dontSendNotification);
    multiButton.setToggleState (t == ModelType::Multi, juce::dontSendNotification);
    for (auto* b : { &singleButton, &multiButton }) b->setColour (juce::TextButton::buttonOnColourId, accentColour().darker (0.3f));
    bankBox.clear (juce::dontSendNotification);
    if (t == ModelType::Multi) bankBox.addItem ("Multi", 1);
    else for (int b = 0; b < 8; ++b) bankBox.addItem ("Bank " + blofeld::bankName (ModelType::Single, b), b + 1);
    refreshPatchBar();
}

void BlofeldEditorUI::refreshPatchBar()
{
    bankBox.setSelectedId (uiMode == ModelType::Multi ? 1 : proc.currentBank + 1, juce::dontSendNotification);
    programBox.setSelectedId ((uiMode == ModelType::Multi ? proc.currentMulti : proc.currentProgram) + 1, juce::dontSendNotification);
    if (! nameEditor.isBeingEdited()) nameEditor.setText (proc.getPatchName (uiMode), juce::dontSendNotification);
}

void BlofeldEditorUI::choosePatch (int bank, int program)
{
    if (bank < 0 || program < 0) return;
    proc.selectPatch (uiMode, bank, program);
    refreshPatchBar();
    setStatus ("Selecting " + (uiMode == ModelType::Multi ? juce::String ("Multi ") : blofeld::bankName (ModelType::Single, bank))
               + juce::String (program + 1).paddedLeft ('0', 3) + "...");
}

void BlofeldEditorUI::showPatchMenu()
{
    const auto t = uiMode;
    const int bank = proc.currentBank, num = t == ModelType::Multi ? proc.currentMulti : proc.currentProgram;
    const juce::String slot = (t == ModelType::Multi ? juce::String ("Multi ") : blofeld::bankName (t, bank)) + juce::String (num + 1).paddedLeft ('0', 3);
    juce::PopupMenu m;
    m.addItem (1, "Store \"" + proc.getPatchName (t) + "\" to Blofeld " + slot);
    m.addSeparator();
    m.addItem (2, "Save " + juce::String (t == ModelType::Multi ? "Multi" : "Sound") + " as .syx...");
    m.addItem (3, "Load .syx into the editor...");
    m.addSeparator();
    m.addItem (4, "Open the Library tab");
    m.showMenuAsync (juce::PopupMenu::Options().withTargetComponent (&patchMenuButton), [this, t, bank, num, slot] (int r)
    {
        if (r == 1)
            juce::AlertWindow::showOkCancelBox (juce::MessageBoxIconType::WarningIcon, "Store to Blofeld",
                "Overwrite " + slot + " in the Blofeld's memory with \"" + proc.getPatchName (t) + "\"?", "Store", "Cancel", this,
                juce::ModalCallbackFunction::create ([this, t, bank, num] (int ok)
                {
                    juce::String err;
                    if (ok == 1 && ! proc.storeToSlot (t, bank, num, err)) setStatus (err);
                }));
        else if (r == 2)
        {
            auto msg = blofeld::makeDump (0x7F, t, blofeld::kEditBank, 0, proc.model (t).bytes);
            fileChooser = std::make_unique<juce::FileChooser> ("Save patch",
                juce::File::getSpecialLocation (juce::File::userDocumentsDirectory).getChildFile (proc.getPatchName (t).trim() + ".syx"), "*.syx");
            fileChooser->launchAsync (juce::FileBrowserComponent::saveMode | juce::FileBrowserComponent::warnAboutOverwriting,
                [this, msg] (const juce::FileChooser& fc)
                {
                    auto f = fc.getResult();
                    if (f == juce::File()) return;
                    f = f.withFileExtension ("syx");
                    setStatus (blofeld::writeSyxFile (f, { msg }) ? "Saved " + f.getFullPathName() : "Could not write " + f.getFullPathName());
                });
        }
        else if (r == 3)
        {
            fileChooser = std::make_unique<juce::FileChooser> ("Load patch", juce::File::getSpecialLocation (juce::File::userDocumentsDirectory), "*.syx");
            fileChooser->launchAsync (juce::FileBrowserComponent::openMode | juce::FileBrowserComponent::canSelectFiles, [this] (const juce::FileChooser& fc)
            {
                auto f = fc.getResult();
                if (! f.existsAsFile()) return;
                juce::String err;
                auto entries = blofeld::readSyxFile (f, err);
                if (entries.empty()) { setStatus (err); return; }
                proc.loadIntoEditor (entries[0].type, entries[0].data, true);
                setStatus ("Loaded " + f.getFileName() + (entries.size() > 1 ? " (first of " + juce::String ((int) entries.size()) + " patches - use the Library tab for banks)" : juce::String()));
            });
        }
        else if (r == 4)
            for (int i = 0; i < tabs.getNumTabs(); ++i) if (tabs.getTabNames()[i] == "Library") tabs.setCurrentTabIndex (i);
    });
}

void BlofeldEditorUI::refreshPorts()
{
    auto ports = BlofeldMidiIO::listPorts();
    inputs = ports.inputs; outputs = ports.outputs;
    inBox.clear (juce::dontSendNotification);
    outBox.clear (juce::dontSendNotification);
    for (int i = 0; i < inputs.size(); ++i)
    {
        inBox.addItem (inputs[i].name, i + 1);
        if (inputs[i].name.containsIgnoreCase ("blofeld") && inBox.getSelectedId() == 0) inBox.setSelectedId (i + 1, juce::dontSendNotification);
    }
    for (int i = 0; i < outputs.size(); ++i)
    {
        outBox.addItem (outputs[i].name, i + 1);
        if (outputs[i].name.containsIgnoreCase ("blofeld") && outBox.getSelectedId() == 0) outBox.setSelectedId (i + 1, juce::dontSendNotification);
    }
}

void BlofeldEditorUI::connectSelected()
{
    const int ii = inBox.getSelectedId() - 1, oi = outBox.getSelectedId() - 1;
    const auto inId  = juce::isPositiveAndBelow (ii, inputs.size())  ? inputs[ii].identifier  : juce::String();
    const auto outId = juce::isPositiveAndBelow (oi, outputs.size()) ? outputs[oi].identifier : juce::String();
    if (! proc.getIO().open (inId, outId)) { setStatus ("Could not open port (in use by another app?)"); return; }
    setStatus ("Connected - reading the current patch...");
    proc.onConnected();
}

void BlofeldEditorUI::setStatus (const juce::String& s)
{
    transientStatus = s;
    transientTicks = 12 * 6;
    statusLabel.setText (s, juce::dontSendNotification);
}

void BlofeldEditorUI::timerCallback()
{
    if (transientTicks > 0 && --transientTicks == 0) transientStatus.clear();
    if (transientStatus.isEmpty()) statusLabel.setText (proc.getIO().getStatus(), juce::dontSendNotification);
    auto& io = proc.getIO();
    monitorLabel.setText ("MIDI out #" + juce::String (io.sentCount.load()) + ": " + io.getLastSent()
                          + "     in #" + juce::String (io.receivedCount.load()) + ": " + io.getLastReceived()
                          + "     notes on ch " + juce::String (proc.midiChannel.load()), juce::dontSendNotification);
    const int cur = tabs.getCurrentTabIndex();
    if (juce::isPositiveAndBelow (cur, (int) pages.size()) && pages[(size_t) cur].first != nullptr) pages[(size_t) cur].first->refresh();
    if (arpPage != nullptr && tabs.getCurrentContentComponent() == arpPage) arpPage->refresh();
    if (! nameEditor.isBeingEdited() && nameEditor.getText() != proc.getPatchName (uiMode))
        nameEditor.setText (proc.getPatchName (uiMode), juce::dontSendNotification);
}

void BlofeldEditorUI::applyZoom (int percent)
{
    proc.uiZoomPercent = juce::jlimit (50, 200, percent);
    const float z = zoom();
    const juce::ScopedValueSetter<bool> svs (applyingZoom, true);
    setResizeLimits (juce::roundToInt (kMinW * z), juce::roundToInt (kMinH * z), juce::roundToInt (kMaxW * z), juce::roundToInt (kMaxH * z));
    setSize (juce::roundToInt (proc.uiWidth.load() * z), juce::roundToInt (proc.uiHeight.load() * z));
    resized();
}

void BlofeldEditorUI::resized()
{
    const float z = zoom();
    const int lw = juce::roundToInt (getWidth() / z), lh = juce::roundToInt (getHeight() / z);
    if (! applyingZoom) { proc.uiWidth = lw; proc.uiHeight = lh; }
    content.setTransform (juce::AffineTransform::scale (z));
    content.setBounds (0, 0, lw, lh);
}

void BlofeldEditorUI::paintContent (juce::Graphics& g)
{
    g.fillAll (juce::Colour (0xff1d1f22));
    g.setColour (accentColour());
    g.setFont (uiFont (20.0f, true));
    g.drawText ("BLOFELD EDITOR", 12, 8, 300, 24, juce::Justification::centredLeft);
    g.setColour (juce::Colours::grey);
    g.setFont (uiFont (12.0f));
    g.drawText ("for Waldorf Blofeld  v0.1", 190, 8, 220, 24, juce::Justification::centredLeft);
}

void BlofeldEditorUI::layoutContent()
{
    auto r = content.getLocalBounds().reduced (10);
    {
        auto top = r.removeFromTop (30);
        zoomBox.setBounds (top.removeFromRight (120).reduced (2, 3));
        showKeysToggle.setBounds (top.removeFromRight (100).reduced (2, 3));
        followToggle.setBounds (top.removeFromRight (130).reduced (2, 3));
    }
    auto row = r.removeFromTop (26);
    connectButton.setBounds (row.removeFromRight (80).reduced (2, 0));
    rescanButton.setBounds (row.removeFromRight (70).reduced (2, 0));
    deviceBox.setBounds (row.removeFromRight (110).reduced (2, 0));
    channelBox.setBounds (row.removeFromRight (80).reduced (2, 0));
    inBox.setBounds (row.removeFromLeft (row.getWidth() / 2).reduced (2, 0));
    outBox.setBounds (row.reduced (2, 0));
    r.removeFromTop (6);

    row = r.removeFromTop (26);
    singleButton.setBounds (row.removeFromLeft (64).reduced (2, 0));
    multiButton.setBounds (row.removeFromLeft (64).reduced (2, 0));
    row.removeFromLeft (8);
    bankBox.setBounds (row.removeFromLeft (100).reduced (2, 0));
    prevButton.setBounds (row.removeFromLeft (30).reduced (2, 0));
    programBox.setBounds (row.removeFromLeft (70).reduced (2, 0));
    nextButton.setBounds (row.removeFromLeft (30).reduced (2, 0));
    row.removeFromLeft (8);
    fetchButton.setBounds (row.removeFromLeft (64).reduced (2, 0));
    sendButton.setBounds (row.removeFromLeft (64).reduced (2, 0));
    patchMenuButton.setBounds (row.removeFromLeft (80).reduced (2, 0));
    nameLabel.setBounds (row.removeFromLeft (46));
    nameEditor.setBounds (row.removeFromLeft (170).reduced (2, 0));
    r.removeFromTop (6);

    row = r.removeFromTop (24);
    forwardToggle.setBounds (row.removeFromLeft (220));
    sendOnLoadToggle.setBounds (row.removeFromLeft (240));
    statusLabel.setBounds (row);
    monitorLabel.setBounds (r.removeFromTop (18));
    r.removeFromTop (4);

    player.setVisible (showKeysToggle.getToggleState());
    if (player.isVisible())
    {
        player.setBounds (r.removeFromBottom (juce::jlimit (90, 130, r.getHeight() / 5)));
        r.removeFromBottom (8);
    }
    tabs.setBounds (r);
    layoutPages();
}
