#pragma once
#include <juce_audio_processors/juce_audio_processors.h>
#include <juce_audio_utils/juce_audio_utils.h>
#include <array>
#include <unordered_map>
#include "BlofeldMidiIO.h"
#include "BlofeldModel.h"

class BlofeldEditorProcessor : public juce::AudioProcessor,
                               private juce::AudioProcessorValueTreeState::Listener,
                               private juce::MidiKeyboardState::Listener,
                               private juce::Timer
{
public:
    using ModelType = blofeld::ModelType;

    BlofeldEditorProcessor();
    ~BlofeldEditorProcessor() override;

    // --- AudioProcessor -----------------------------------------------------------
    void prepareToPlay (double, int) override {}
    void releaseResources() override {}
    bool isBusesLayoutSupported (const BusesLayout&) const override { return true; }
    using AudioProcessor::processBlock;
    void processBlock (juce::AudioBuffer<float>&, juce::MidiBuffer&) override;
    juce::AudioProcessorEditor* createEditor() override;
    bool hasEditor() const override { return true; }
    const juce::String getName() const override { return JucePlugin_Name; }
    bool acceptsMidi() const override { return true; }
    bool producesMidi() const override { return false; }
    bool isMidiEffect() const override { return false; }
    double getTailLengthSeconds() const override { return 0.0; }
    int getNumPrograms() override { return 1; }
    int getCurrentProgram() override { return 0; }
    void setCurrentProgram (int) override {}
    const juce::String getProgramName (int) override { return {}; }
    void changeProgramName (int, const juce::String&) override {}
    void getStateInformation (juce::MemoryBlock&) override;
    void setStateInformation (const void*, int) override;

    // --- Blofeld data ---------------------------------------------------------------
    BlofeldMidiIO& getIO() noexcept { return io; }
    blofeld::BlofeldModel& model (ModelType t) noexcept { return t == ModelType::Single ? single : multi; }

    int  getValue (ModelType t, int defIndex) { return model (t).get (defIndex); }
    void setValue (ModelType, int defIndex, int value);
    void beginGesture (ModelType, int defIndex);
    void endGesture (ModelType, int defIndex);

    void fetch (ModelType);
    void send (ModelType);                              // to the edit buffer
    void selectPatch (ModelType, int bank, int number);
    bool storeToSlot (ModelType, int bank, int number, juce::String& error);   // writes Blofeld memory
    ModelType currentMode = ModelType::Single;
    int currentBank = 0, currentProgram = 0, currentMulti = 0;

    juce::String getPatchName (ModelType t) { return model (t).getName(); }
    void setPatchName (ModelType, const juce::String&);
    void loadIntoEditor (ModelType, const std::vector<juce::uint8>& data, bool sendToBlofeld);

    // --- player ---------------------------------------------------------------------
    juce::MidiKeyboardState keyboardState;
    std::atomic<int> midiChannel { 1 };       // the Blofeld's global channel
    std::atomic<int> velocity { 100 };
    void sendToBlofeld (juce::MidiMessage m);
    void allNotesOff();
    std::atomic<bool> forwardTrackMidi { true };
    std::atomic<bool> sendPatchOnLoad  { true };

    // --- librarian ------------------------------------------------------------------------
    struct Library
    {
        ModelType type = ModelType::Single;
        std::array<std::array<std::vector<juce::uint8>, 128>, 8> banks;   // Singles: A-H; Multis: bank 0 only
        juce::String source;
        juce::String nameAt (int bank, int i) const
        {
            const auto& d = banks[(size_t) bank][(size_t) i];
            return d.empty() ? juce::String() : blofeld::nameFromData (type, d);
        }
        int count (int bank) const { int n = 0; for (auto& s : banks[(size_t) bank]) if (! s.empty()) ++n; return n; }
    };
    Library library;
    std::function<void()> onLibraryChanged;
    juce::String libraryProgress;
    bool libraryBusy() const { return job.kind != Job::None; }
    void libRead (ModelType, int firstBank, int lastBank);
    void libWriteBank (int libraryBank, int blofeldBank);
    void libWriteSlot (int libraryBank, int slot, int blofeldBank, int number);
    void libCancel();
    void libAudition (int bank, int slot);
    void libFromEditor (int bank, int slot);

    // --- follow the Blofeld ---------------------------------------------------------------
    std::atomic<bool> followBlofeld { true };

    // --- editor window --------------------------------------------------------------------
    std::atomic<int> uiZoomPercent { 100 }, uiWidth { 1080 }, uiHeight { 800 };

    std::function<void (ModelType)> onModelChanged;
    std::function<void (const juce::String&)> onStatus;
    void onConnected() { fetch (currentMode); }

private:
    static juce::AudioProcessorValueTreeState::ParameterLayout createLayout();
    void parameterChanged (const juce::String& id, float newValue) override;
    void handleNoteOn (juce::MidiKeyboardState*, int, int, float) override;
    void handleNoteOff (juce::MidiKeyboardState*, int, int, float) override;
    void handleDump (const blofeld::ParsedDump&);
    void pushModelToParameters (ModelType);
    juce::RangedAudioParameter* paramFor (ModelType, int defIndex);
    void timerCallback() override;
    void status (const juce::String& s) { if (onStatus) onStatus (s); }
    void noteLocalEdit() { lastLocalEditMs = juce::Time::getMillisecondCounter(); }

    struct Job
    {
        enum Kind { None, Read, WaitIdle } kind = None;
        ModelType type = ModelType::Single;
        int bank = 0, lastBank = 0, index = 0, retries = 0;
        bool waiting = false;
        juce::uint32 deadline = 0;
    } job;
    void stepJob();
    void finishJob (const juce::String&);

    BlofeldMidiIO io;
    blofeld::BlofeldModel single { ModelType::Single }, multi { ModelType::Multi };
    juce::AudioProcessorValueTreeState apvts;

    struct Ref { ModelType type; int index; };
    std::unordered_map<juce::String, Ref> idToRef;
    std::vector<juce::RangedAudioParameter*> singleParams, multiParams;
    std::atomic<bool> suppressSend { false };
    std::atomic<bool> multiDirty { false };
    juce::uint32 multiDirtySince = 0, lastLocalEditMs = 0, lastPollMs = 0;
    bool pollInFlight = false;
    int followToken = 0;
    std::shared_ptr<std::atomic<bool>> alive = std::make_shared<std::atomic<bool>> (true);

    JUCE_DECLARE_NON_COPYABLE_WITH_LEAK_DETECTOR (BlofeldEditorProcessor)
};
