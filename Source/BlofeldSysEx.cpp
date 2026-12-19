#include "BlofeldSysEx.h"
#include "BlofeldModel.h"

namespace blofeld
{
namespace
{
    juce::MidiMessage fromFull (const std::vector<juce::uint8>& v) { return juce::MidiMessage::createSysExMessage (v.data() + 1, (int) v.size() - 2); }
    juce::uint8 dev (int id) { return (juce::uint8) juce::jlimit (0, 0x7F, id); }
}

bool isBlofeldSysEx (const juce::MidiMessage& m)
{
    if (! m.isSysEx() || m.getSysExDataSize() < 4) return false;
    auto* d = m.getSysExData();
    return d[0] == 0x3E && d[1] == 0x13;
}

juce::MidiMessage makeParamChange (int id, int address, int value)
{
    return fromFull ({ 0xF0, 0x3E, 0x13, dev (id), 0x20, 0x00,
                       (juce::uint8) ((address >> 7) & 0x7F), (juce::uint8) (address & 0x7F), (juce::uint8) (value & 0x7F), 0xF7 });
}

juce::MidiMessage makeRequest (int id, ModelType t, int bank, int number)
{
    if (t == ModelType::Single)
        return fromFull ({ 0xF0, 0x3E, 0x13, dev (id), 0x00, (juce::uint8) bank, (juce::uint8) number, 0x00, 0xF7 });
    return fromFull ({ 0xF0, 0x3E, 0x13, dev (id), 0x01, (juce::uint8) bank, (juce::uint8) number, 0xF7 });
}

juce::MidiMessage makeDump (int id, ModelType t, int bank, int number, const std::vector<juce::uint8>& data)
{
    std::vector<juce::uint8> v { 0xF0, 0x3E, 0x13, dev (id), (juce::uint8) (t == ModelType::Single ? 0x10 : 0x11),
                                 (juce::uint8) (bank & 0x7F), (juce::uint8) (number & 0x7F) };
    int sum = 0;
    for (auto b : data) { v.push_back ((juce::uint8) (b & 0x7F)); sum += b & 0x7F; }
    v.push_back ((juce::uint8) (sum & 0x7F));
    v.push_back (0xF7);
    return fromFull (v);
}

std::vector<juce::MidiMessage> makeSelect (ModelType t, int channel, int bank, int number)
{
    const int ch = juce::jlimit (1, 16, channel);
    if (t == ModelType::Multi)
        return { juce::MidiMessage::controllerEvent (ch, 0, 127), juce::MidiMessage::programChange (ch, number) };
    return { juce::MidiMessage::controllerEvent (ch, 32, bank), juce::MidiMessage::programChange (ch, number) };
}

std::optional<ParsedDump> parseDump (const juce::uint8* raw, int size)
{
    if (size < 10 || raw[0] != 0xF0 || raw[1] != 0x3E || raw[2] != 0x13 || raw[size - 1] != 0xF7) return std::nullopt;
    ParsedDump p;
    if (raw[4] == 0x10 && size == kSoundDumpSize)      p.type = ModelType::Single;
    else if (raw[4] == 0x11 && size == kMultiDumpSize) p.type = ModelType::Multi;
    else return std::nullopt;
    p.bank = raw[5];
    p.number = raw[6];
    const int n = BlofeldModel::sizeFor (p.type);
    p.data.assign (raw + 7, raw + 7 + n);
    int sum = 0;
    for (auto b : p.data) sum += b;
    const int cs = raw[7 + n];
    p.checksumOk = cs == 0x7F || (sum & 0x7F) == cs;
    return p;
}

std::vector<ParsedDump> readSyxFile (const juce::File& f, juce::String& error)
{
    std::vector<ParsedDump> out;
    juce::MemoryBlock mb;
    if (! f.loadFileAsData (mb)) { error = "Could not read the file."; return out; }
    const auto* b = (const juce::uint8*) mb.getData();
    const int n = (int) mb.getSize();
    int other = 0;
    for (int i = 0; i < n; ++i)
    {
        if (b[i] != 0xF0) continue;
        int j = i + 1;
        while (j < n && b[j] != 0xF7) ++j;
        if (j >= n) break;
        if (auto p = parseDump (b + i, j - i + 1)) out.push_back (std::move (*p));
        else ++other;
        i = j;
    }
    if (out.empty()) error = other > 0 ? "No Blofeld Sound or Multi dumps in this file (it has other SysEx)." : "No SysEx data in this file.";
    return out;
}

bool writeSyxFile (const juce::File& f, const std::vector<juce::MidiMessage>& msgs)
{
    f.deleteFile();
    juce::FileOutputStream out (f);
    if (! out.openedOk()) return false;
    for (auto& m : msgs) out.write (m.getRawData(), (size_t) m.getRawDataSize());
    return true;
}

juce::String nameFromData (ModelType t, const std::vector<juce::uint8>& d)
{
    const int s = BlofeldModel::nameStartFor (t);
    if ((int) d.size() < s + 16) return {};
    juce::String n;
    for (int i = 0; i < 16; ++i) n << (juce::juce_wchar) juce::jmax (32, (int) (d[(size_t) (s + i)] & 0x7F));
    return n.trimEnd();
}

juce::String bankName (ModelType t, int bank)
{
    return t == ModelType::Multi ? juce::String ("Multi") : juce::String::charToString ((juce::juce_wchar) ('A' + juce::jlimit (0, 7, bank)));
}
} // namespace blofeld
