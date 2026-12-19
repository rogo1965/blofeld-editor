// BlofeldSysEx.h — Waldorf Blofeld SysEx (Blofeld SysEx spec 1.04 + Edisyn's findings).
//
//   Header        F0 3E 13 <dev> <msg> ...            dev 00..7E, 7F = broadcast
//   SNDR  00      sound request     F0 3E 13 dev 00 BB NN 00 F7       BB 00-07 = bank A-H, 7F 00 = edit buffer
//   SNDD  10      sound dump        F0 3E 13 dev 10 BB NN <383 data> CS F7    (392 bytes)
//   SNDP  20      parameter change  F0 3E 13 dev 20 00 HH LL VV F7    (sound mode edit buffer)
//   MULR  01      multi request     F0 3E 13 dev 01 BB NN F7          BB 00 = multis 1-128, 7F 00 = edit buffer
//   MULD  11      multi dump        F0 3E 13 dev 11 BB NN <416 data> CS F7    (425 bytes)
//   CS = sum of the data bytes & 7F (7F is always accepted). No 7-bit packing: data are plain bytes.
//   A dump sent with BB NN of a real location is stored there directly (all 8 sound banks are writable).
//   Patch select: CC32 (or CC0) = bank 0..7 + Program Change; Multis: CC0 = 127 + Program Change.
#pragma once
#include <juce_audio_basics/juce_audio_basics.h>
#include <optional>
#include <vector>
#include "BlofeldTypes.h"

namespace blofeld
{
constexpr int kEditBank = 0x7F;
constexpr int kSoundDumpSize = 392, kMultiDumpSize = 425;

juce::MidiMessage makeParamChange (int deviceId, int address, int value);
juce::MidiMessage makeRequest (int deviceId, ModelType, int bank, int number);    // bank kEditBank = edit buffer
juce::MidiMessage makeDump (int deviceId, ModelType, int bank, int number, const std::vector<juce::uint8>& data);
std::vector<juce::MidiMessage> makeSelect (ModelType, int channel, int bank, int number);

struct ParsedDump
{
    ModelType type;
    int bank = kEditBank, number = 0;   // where it came from (kEditBank = edit buffer)
    std::vector<juce::uint8> data;
    bool checksumOk = true;
    bool isEditBuffer() const { return bank >= 0x7F || (type == ModelType::Single && bank > 7) ; }
};
std::optional<ParsedDump> parseDump (const juce::uint8* raw, int size);
inline std::optional<ParsedDump> parseDump (const juce::MidiMessage& m) { return parseDump (m.getRawData(), m.getRawDataSize()); }
bool isBlofeldSysEx (const juce::MidiMessage& m);

// files
std::vector<ParsedDump> readSyxFile (const juce::File&, juce::String& error);
bool writeSyxFile (const juce::File&, const std::vector<juce::MidiMessage>&);
juce::String nameFromData (ModelType, const std::vector<juce::uint8>&);
juce::String bankName (ModelType, int bank);
} // namespace blofeld
