// BlofeldMidiIO.h — owns the Blofeld's USB MIDI ports directly (NOT through the DAW),
// because VST3 has no reliable way to pass SysEx to the host's MIDI output.
//
// Threading:
//  - queueParam() and queueShortMessage() are safe from the audio thread.
//  - queueSysEx(), open(), close() are for the message thread.
//  - A background thread drains the queues and paces SysEx so the Blofeld isn't flooded.
#pragma once
#include <juce_audio_devices/juce_audio_devices.h>
#include <array>
#include <atomic>
#include <deque>
#include <functional>
#include "BlofeldSysEx.h"

class BlofeldMidiIO : private juce::Thread,
                    private juce::MidiInputCallback
{
public:
    BlofeldMidiIO();
    ~BlofeldMidiIO() override;

    struct PortList { juce::Array<juce::MidiDeviceInfo> inputs, outputs; };
    static PortList listPorts();

    bool openByName (const juce::String& nameFilter = "Blofeld");
    bool open (const juce::String& inputIdentifier, const juce::String& outputIdentifier);
    void close();
    bool isOpen() const noexcept { return output != nullptr; }
    juce::String getStatus() const;

    /** Coalescing single-parameter edit: only the latest value per address is sent. */
    void queueParam (int address, int value) noexcept;     // Sound edit buffer parameter change
    void queueShortMessage (const juce::MidiMessage& m) noexcept;
    void queueSysEx (const juce::MidiMessage& m, int pauseAfterMs = -1);

    std::atomic<int> sysExGapMs { 4 };
    bool isIdle() const;   // nothing queued to send

    // --- receiving (called on the message thread) ---------------------------------
    std::function<void (const blofeld::ParsedDump&)> onDump;
    std::atomic<int> deviceId { 0x7F };      // 7F = broadcast (every Blofeld answers)
    std::function<void (const juce::MidiMessage&)> onShortMessageIn;   // notes / program changes from the Blofeld

    // --- activity monitor (any thread writes, UI polls) ---------------------------
    juce::String getLastSent() const;
    juce::String getLastReceived() const;
    std::atomic<int> sentCount { 0 }, receivedCount { 0 };

private:
    void run() override;
    void handleIncomingMidiMessage (juce::MidiInput*, const juce::MidiMessage&) override;
    void sendNow (const juce::MidiMessage& m);
    void noteSent (const juce::MidiMessage& m);

    std::unique_ptr<juce::MidiInput> input;
    std::unique_ptr<juce::MidiOutput> output;
    juce::String inputName, outputName;
    mutable juce::CriticalSection portLock;

    static constexpr int kMaxAddr = 384;
    std::array<std::atomic<int>, kMaxAddr> pending;
    std::atomic<bool> anyPending { false };

    struct Short { juce::uint8 b[3]; juce::uint8 len; };
    static constexpr int kShortFifoSize = 1024;
    juce::AbstractFifo shortFifo { kShortFifoSize };
    juce::SpinLock shortWriteLock;
    std::array<Short, kShortFifoSize> shortBuffer {};

    std::shared_ptr<std::atomic<bool>> alive = std::make_shared<std::atomic<bool>> (true);

    juce::CriticalSection sysExLock;
    std::deque<std::pair<juce::MidiMessage, int>> sysExQueue;

    mutable juce::CriticalSection monitorLock;
    juce::String lastSent, lastReceived;

    JUCE_DECLARE_NON_COPYABLE_WITH_LEAK_DETECTOR (BlofeldMidiIO)
};
