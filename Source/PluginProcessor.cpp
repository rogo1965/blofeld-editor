#include "PluginProcessor.h"
#include "PluginEditor.h"

using namespace blofeld;

namespace
{
    juce::String paramId (ModelType t, const Def& d) { return (t == ModelType::Single ? "s_" : "m_") + juce::String (d.key); }

    juce::String paramName (ModelType t, const Def& d)
    {
        juce::String s (t == ModelType::Multi ? "M " : "");
        s << d.section << " " << d.label;
        return s.substring (0, 60);
    }

    void addParams (juce::AudioProcessorValueTreeState::ParameterLayout& layout, ModelType t)
    {
        const BlofeldModel tmp (t);
        for (int i = 0; i < tmp.numDefs; ++i)
        {
            const Def& d = tmp.defs[i];
            const juce::ParameterID pid { paramId (t, d), 1 };
            const int def = tmp.defaultValue (i);
            switch (d.kind)
            {
                case Kind::Choice:
                {
                    juce::StringArray c;
                    for (int k = 0; k < d.numChoices; ++k) c.add (juce::String (d.choices[k]).trim());
                    layout.add (std::make_unique<juce::AudioParameterChoice> (pid, paramName (t, d), c, def));
                    break;
                }
                case Kind::Bool:
                    layout.add (std::make_unique<juce::AudioParameterBool> (pid, paramName (t, d), def != 0));
                    break;
                case Kind::Int:
                {
                    const Def* dp = &d;
                    layout.add (std::make_unique<juce::AudioParameterInt> (pid, paramName (t, d), d.min, d.max, def,
                        juce::AudioParameterIntAttributes().withStringFromValueFunction (
                            [dp] (int v, int) { return BlofeldModel::display (*dp, v); })));
                    break;
                }
            }
        }
    }
}

BlofeldEditorProcessor::BlofeldEditorProcessor()
    : AudioProcessor (BusesProperties().withOutput ("Output", juce::AudioChannelSet::stereo(), true)),
      apvts (*this, nullptr, "BLOFELD", createLayout())
{
    for (auto t : { ModelType::Single, ModelType::Multi })
    {
        auto& m = model (t);
        auto& vec = t == ModelType::Single ? singleParams : multiParams;
        for (int i = 0; i < m.numDefs; ++i)
        {
            const auto id = paramId (t, m.defs[i]);
            idToRef[id] = { t, i };
            vec.push_back (apvts.getParameter (id));
            apvts.addParameterListener (id, this);
        }
    }

    io.onDump = [this] (const ParsedDump& d) { handleDump (d); };
    io.onShortMessageIn = [this] (const juce::MidiMessage& m)
    {
        // Patch changed on the Blofeld (it sends bank select + program change): follow it.
        if (m.isController() && (m.getControllerNumber() == 0 || m.getControllerNumber() == 32))
        {
            const int v = m.getControllerValue();
            if (v <= 7) { currentBank = v; currentMode = ModelType::Single; }
            else if (v == 127) currentMode = ModelType::Multi;
            return;
        }
        if (m.isProgramChange())
        {
            if (currentMode == ModelType::Multi) currentMulti = m.getProgramChangeNumber();
            else currentProgram = m.getProgramChangeNumber();
            if (followBlofeld.load())
            {
                const int token = ++followToken;
                juce::Timer::callAfterDelay (300, [this, token, flag = alive]
                {
                    if (flag->load() && token == followToken) fetch (currentMode);
                });
            }
        }
    };

    keyboardState.addListener (this);
    startTimer (50);
    if (io.openByName ("Blofeld"))
        juce::MessageManager::callAsync ([this, flag = alive] { if (flag->load()) onConnected(); });
}

BlofeldEditorProcessor::~BlofeldEditorProcessor()
{
    alive->store (false);
    stopTimer();
    keyboardState.removeListener (this);
    for (auto& kv : idToRef) apvts.removeParameterListener (kv.first, this);
}

juce::AudioProcessorValueTreeState::ParameterLayout BlofeldEditorProcessor::createLayout()
{
    juce::AudioProcessorValueTreeState::ParameterLayout layout;
    addParams (layout, ModelType::Single);
    addParams (layout, ModelType::Multi);
    return layout;
}

juce::RangedAudioParameter* BlofeldEditorProcessor::paramFor (ModelType t, int i)
{
    auto& v = t == ModelType::Single ? singleParams : multiParams;
    return juce::isPositiveAndBelow (i, (int) v.size()) ? v[(size_t) i] : nullptr;
}

void BlofeldEditorProcessor::setValue (ModelType t, int i, int value)
{
    if (auto* p = paramFor (t, i))
        p->setValueNotifyingHost (p->convertTo0to1 ((float) value));   // -> parameterChanged -> Blofeld
}

void BlofeldEditorProcessor::beginGesture (ModelType t, int i) { if (auto* p = paramFor (t, i)) p->beginChangeGesture(); }
void BlofeldEditorProcessor::endGesture   (ModelType t, int i) { if (auto* p = paramFor (t, i)) p->endChangeGesture(); }

void BlofeldEditorProcessor::parameterChanged (const juce::String& id, float newValue)
{
    auto it = idToRef.find (id);
    if (it == idToRef.end()) return;
    auto& m = model (it->second.type);
    std::vector<RawEdit> edits;
    m.set (it->second.index, juce::roundToInt (newValue), suppressSend.load() ? nullptr : &edits);
    if (suppressSend.load()) return;
    noteLocalEdit();
    if (it->second.type == ModelType::Single)
        for (auto& e : edits) io.queueParam (e.address, e.value);
    else
    {
        // The Blofeld has no parameter-change message for Multis: resend the whole Multi (debounced).
        if (! multiDirty.exchange (true)) multiDirtySince = juce::Time::getMillisecondCounter();
    }
}

void BlofeldEditorProcessor::pushModelToParameters (ModelType t)
{
    auto& m = model (t);
    const auto bytesCopy = m.bytes;
    suppressSend = true;
    for (int i = 0; i < m.numDefs; ++i)
        if (auto* p = paramFor (t, i))
            p->setValueNotifyingHost (p->convertTo0to1 ((float) m.get (i)));
    suppressSend = false;
    m.bytes = bytesCopy;
}

// ---------------------------------------------------------------------------------------
void BlofeldEditorProcessor::handleDump (const ParsedDump& d)
{
    // librarian bank read?
    if (job.kind == Job::Read && job.waiting && d.type == job.type)
    {
        const bool match = d.type == ModelType::Multi ? d.number == job.index : (d.bank == job.bank && d.number == job.index);
        if (match)
        {
            library.banks[(size_t) (d.type == ModelType::Multi ? 0 : job.bank)][(size_t) job.index] = d.data;
            job.waiting = false; job.retries = 0;
            if (++job.index >= 128) { job.index = 0; ++job.bank; }
            if (onLibraryChanged) onLibraryChanged();
            return;
        }
    }
    if (! d.isEditBuffer())
    {
        // a stored patch arrived (e.g. sent from the Blofeld's menu): put it in the library
        if (library.type != d.type) { library = Library(); library.type = d.type; }
        library.banks[(size_t) (d.type == ModelType::Multi ? 0 : juce::jlimit (0, 7, d.bank))][(size_t) juce::jlimit (0, 127, d.number)] = d.data;
        if (onLibraryChanged) onLibraryChanged();
        return;
    }

    auto& m = model (d.type);
    const bool fromPoll = pollInFlight;
    pollInFlight = false;
    if (fromPoll && juce::Time::getMillisecondCounter() - lastLocalEditMs < 2500) return;
    if (m.bytes == d.data) { if (! fromPoll) status ((d.type == ModelType::Single ? "Sound: " : "Multi: ") + m.getName()); return; }

    m.bytes = d.data;
    pushModelToParameters (d.type);
    currentMode = d.type;
    status ((d.type == ModelType::Single ? "Sound received: " : "Multi received: ") + m.getName()
            + (d.checksumOk ? juce::String() : "  (checksum mismatch)"));
    if (onModelChanged) onModelChanged (d.type);
}

void BlofeldEditorProcessor::fetch (ModelType t)
{
    io.queueSysEx (makeRequest (io.deviceId.load(), t, kEditBank, 0));
}

void BlofeldEditorProcessor::send (ModelType t)
{
    io.queueSysEx (makeDump (io.deviceId.load(), t, kEditBank, 0, model (t).bytes));
    noteLocalEdit();
}

void BlofeldEditorProcessor::selectPatch (ModelType t, int bank, int number)
{
    currentMode = t;
    if (t == ModelType::Multi) currentMulti = number; else { currentBank = bank; currentProgram = number; }
    for (auto& m : makeSelect (t, midiChannel.load(), bank, number)) io.queueShortMessage (m);
    const int token = ++followToken;
    juce::Timer::callAfterDelay (t == ModelType::Multi ? 600 : 300, [this, t, token, flag = alive]
    {
        if (flag->load() && token == followToken) fetch (t);
    });
}

bool BlofeldEditorProcessor::storeToSlot (ModelType t, int bank, int number, juce::String& error)
{
    if (! io.isOpen()) { error = "Not connected"; return false; }
    io.queueSysEx (makeDump (io.deviceId.load(), t, t == ModelType::Multi ? 0 : bank, number, model (t).bytes));
    // Blofeld firmware quirk (Edisyn): after a write, request the edit buffer so the "Receiving" screen goes away.
    io.queueSysEx (makeRequest (io.deviceId.load(), t, kEditBank, 0));
    noteLocalEdit();
    status ("Stored \"" + model (t).getName() + "\" to " + (t == ModelType::Multi ? "Multi " : bankName (t, bank))
            + juce::String (number + 1).paddedLeft ('0', 3));
    return true;
}

void BlofeldEditorProcessor::setPatchName (ModelType t, const juce::String& name)
{
    std::vector<RawEdit> e;
    model (t).setName (name, &e);
    noteLocalEdit();
    if (t == ModelType::Single) for (auto& x : e) io.queueParam (x.address, x.value);
    else if (! multiDirty.exchange (true)) multiDirtySince = juce::Time::getMillisecondCounter();
}

void BlofeldEditorProcessor::loadIntoEditor (ModelType t, const std::vector<juce::uint8>& data, bool sendIt)
{
    auto& m = model (t);
    if (data.size() != m.bytes.size()) return;
    m.bytes = data;
    pushModelToParameters (t);
    currentMode = t;
    if (sendIt) send (t);
    noteLocalEdit();
    if (onModelChanged) onModelChanged (t);
}

// --- timer: multi resend, librarian jobs, follow polling ---------------------------------
void BlofeldEditorProcessor::timerCallback()
{
    const auto now = juce::Time::getMillisecondCounter();
    if (multiDirty.load() && now - lastLocalEditMs > 150)
    {
        multiDirty = false;
        send (ModelType::Multi);
    }
    if (job.kind != Job::None) { stepJob(); return; }

    if (pollInFlight && now - lastPollMs > 1500) pollInFlight = false;
    if (! followBlofeld.load() || ! io.isOpen() || ! io.isIdle()) return;
    if (now - lastLocalEditMs < 3000 || now - lastPollMs < 2000) return;
    lastPollMs = now;
    pollInFlight = true;
    fetch (currentMode);
}

// --- librarian ---------------------------------------------------------------------------
void BlofeldEditorProcessor::libRead (ModelType t, int firstBank, int lastBank)
{
    if (! io.isOpen()) { status ("Not connected"); return; }
    if (library.type != t) library = Library();
    library.type = t;
    if (t == ModelType::Multi) firstBank = lastBank = 0;
    for (int b = firstBank; b <= lastBank; ++b) for (auto& s : library.banks[(size_t) b]) s.clear();
    library.source = t == ModelType::Multi ? juce::String ("Blofeld Multis")
                   : firstBank == lastBank ? "Blofeld bank " + bankName (t, firstBank) : juce::String ("Blofeld, all banks");
    job = {};
    job.kind = Job::Read; job.type = t; job.bank = firstBank; job.lastBank = lastBank;
    if (onLibraryChanged) onLibraryChanged();
}

void BlofeldEditorProcessor::stepJob()
{
    const auto now = juce::Time::getMillisecondCounter();
    if (job.kind == Job::WaitIdle)
    {
        if (io.isIdle()) finishJob ("Done: " + library.source);
        return;
    }
    if (job.bank > job.lastBank) { finishJob ("Read " + library.source); return; }
    if (! job.waiting)
    {
        io.queueSysEx (makeRequest (io.deviceId.load(), job.type, job.type == ModelType::Multi ? 0 : job.bank, job.index), 20);
        job.waiting = true;
        job.deadline = now + 1500;
        const int done = job.index;
        libraryProgress = "Reading " + (job.type == ModelType::Multi ? juce::String ("Multi") : bankName (job.type, job.bank))
                          + " " + juce::String (done + 1) + " / 128";
        if (onLibraryChanged) onLibraryChanged();
    }
    else if (now > job.deadline)
    {
        job.waiting = false;
        if (++job.retries > 1) { job.retries = 0; if (++job.index >= 128) { job.index = 0; ++job.bank; } }
    }
}

void BlofeldEditorProcessor::finishJob (const juce::String& msg)
{
    job = {};
    libraryProgress = msg;
    noteLocalEdit();
    status (msg);
    if (onLibraryChanged) onLibraryChanged();
}

void BlofeldEditorProcessor::libCancel() { if (job.kind != Job::None) finishJob ("Cancelled"); }

void BlofeldEditorProcessor::libWriteSlot (int libBank, int slot, int bank, int number)
{
    const auto& d = library.banks[(size_t) libBank][(size_t) slot];
    if (d.empty()) return;
    io.queueSysEx (makeDump (io.deviceId.load(), library.type, library.type == ModelType::Multi ? 0 : bank, number, d), 250);
}

void BlofeldEditorProcessor::libWriteBank (int libBank, int bank)
{
    if (! io.isOpen()) { status ("Not connected"); return; }
    int n = 0;
    for (int i = 0; i < 128; ++i)
        if (! library.banks[(size_t) libBank][(size_t) i].empty()) { libWriteSlot (libBank, i, bank, i); ++n; }
    io.queueSysEx (makeRequest (io.deviceId.load(), library.type, kEditBank, 0));   // clears the "Receiving" screen
    job = {};
    job.kind = Job::WaitIdle;
    library.source = juce::String (n) + " patches written to " + (library.type == ModelType::Multi ? juce::String ("Multis") : "bank " + bankName (library.type, bank));
    libraryProgress = "Writing " + juce::String (n) + " patches (about " + juce::String (n / 4 + 1) + " s)...";
    if (onLibraryChanged) onLibraryChanged();
}

void BlofeldEditorProcessor::libAudition (int bank, int slot)
{
    const auto& d = library.banks[(size_t) bank][(size_t) slot];
    if (d.empty()) return;
    loadIntoEditor (library.type, d, true);
    status ("Loaded \"" + library.nameAt (bank, slot) + "\" into the editor and the Blofeld's edit buffer");
}

void BlofeldEditorProcessor::libFromEditor (int bank, int slot)
{
    if (library.type != currentMode)
    {
        bool empty = true;
        for (auto& b : library.banks) for (auto& s : b) if (! s.empty()) empty = false;
        if (! empty) { status ("The library holds " + juce::String (library.type == ModelType::Single ? "Sounds" : "Multis") + " - switch the editor mode first"); return; }
        library.type = currentMode;
    }
    library.banks[(size_t) (library.type == ModelType::Multi ? 0 : bank)][(size_t) slot] = model (currentMode).bytes;
    if (onLibraryChanged) onLibraryChanged();
}

// --- player -----------------------------------------------------------------------------
void BlofeldEditorProcessor::sendToBlofeld (juce::MidiMessage m)
{
    if (m.getChannel() > 0) m.setChannel (juce::jlimit (1, 16, midiChannel.load()));
    io.queueShortMessage (m);
}

void BlofeldEditorProcessor::handleNoteOn (juce::MidiKeyboardState*, int, int note, float)
{
    sendToBlofeld (juce::MidiMessage::noteOn (1, note, (juce::uint8) juce::jlimit (1, 127, velocity.load())));
}

void BlofeldEditorProcessor::handleNoteOff (juce::MidiKeyboardState*, int, int note, float)
{
    sendToBlofeld (juce::MidiMessage::noteOff (1, note));
}

void BlofeldEditorProcessor::allNotesOff()
{
    keyboardState.allNotesOff (0);
    for (int ch = 1; ch <= 16; ++ch)
    {
        io.queueShortMessage (juce::MidiMessage::allNotesOff (ch));
        io.queueShortMessage (juce::MidiMessage::allSoundOff (ch));
    }
}

void BlofeldEditorProcessor::processBlock (juce::AudioBuffer<float>& buffer, juce::MidiBuffer& midi)
{
    buffer.clear();
    if (forwardTrackMidi.load() && io.isOpen())
        for (const auto meta : midi)
        {
            const auto m = meta.getMessage();
            if (! m.isSysEx()) sendToBlofeld (m);
        }
    midi.clear();
}

// --- state ------------------------------------------------------------------------------
void BlofeldEditorProcessor::getStateInformation (juce::MemoryBlock& dest)
{
    auto state = apvts.copyState();
    state.setProperty ("singleRaw", juce::MemoryBlock (single.bytes.data(), single.bytes.size()).toBase64Encoding(), nullptr);
    state.setProperty ("multiRaw",  juce::MemoryBlock (multi.bytes.data(),  multi.bytes.size()).toBase64Encoding(), nullptr);
    state.setProperty ("mode", (int) currentMode, nullptr);
    state.setProperty ("forwardMidi", forwardTrackMidi.load(), nullptr);
    state.setProperty ("sendOnLoad", sendPatchOnLoad.load(), nullptr);
    state.setProperty ("midiChannel", midiChannel.load(), nullptr);
    state.setProperty ("deviceId", io.deviceId.load(), nullptr);
    state.setProperty ("follow", followBlofeld.load(), nullptr);
    state.setProperty ("uiZoom", uiZoomPercent.load(), nullptr);
    state.setProperty ("uiW", uiWidth.load(), nullptr);
    state.setProperty ("uiH", uiHeight.load(), nullptr);
    if (auto xml = state.createXml()) copyXmlToBinary (*xml, dest);
}

void BlofeldEditorProcessor::setStateInformation (const void* data, int size)
{
    auto xml = getXmlFromBinary (data, size);
    if (xml == nullptr || ! xml->hasTagName (apvts.state.getType())) return;
    auto state = juce::ValueTree::fromXml (*xml);

    forwardTrackMidi = (bool) state.getProperty ("forwardMidi", true);
    sendPatchOnLoad  = (bool) state.getProperty ("sendOnLoad", true);
    midiChannel      = juce::jlimit (1, 16, (int) state.getProperty ("midiChannel", 1));
    io.deviceId      = juce::jlimit (0, 127, (int) state.getProperty ("deviceId", 0x7F));
    followBlofeld    = (bool) state.getProperty ("follow", true);
    currentMode      = (int) state.getProperty ("mode", 0) == 1 ? ModelType::Multi : ModelType::Single;
    uiZoomPercent    = juce::jlimit (50, 200, (int) state.getProperty ("uiZoom", 100));
    uiWidth          = juce::jlimit (600, 3000, (int) state.getProperty ("uiW", 1080));
    uiHeight         = juce::jlimit (400, 2400, (int) state.getProperty ("uiH", 800));

    suppressSend = true;
    apvts.replaceState (state);
    suppressSend = false;

    auto loadRaw = [&state] (const char* prop, BlofeldModel& m)
    {
        juce::MemoryBlock mb;
        if (mb.fromBase64Encoding (state.getProperty (prop).toString()) && mb.getSize() == m.bytes.size())
            std::memcpy (m.bytes.data(), mb.getData(), mb.getSize());
    };
    loadRaw ("singleRaw", single);
    loadRaw ("multiRaw", multi);
    if (sendPatchOnLoad.load()) send (currentMode);
    noteLocalEdit();

    juce::MessageManager::callAsync ([this, flag = alive]
    {
        if (flag->load() && onModelChanged) { onModelChanged (ModelType::Single); onModelChanged (ModelType::Multi); }
    });
}

juce::AudioProcessorEditor* BlofeldEditorProcessor::createEditor() { return new BlofeldEditorUI (*this); }

juce::AudioProcessor* JUCE_CALLTYPE createPluginFilter() { return new BlofeldEditorProcessor(); }
