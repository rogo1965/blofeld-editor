// Round-trip tests for the Blofeld SysEx + model layer (no hardware needed). Run: BlofeldSysExTest
#include <juce_audio_basics/juce_audio_basics.h>
#include "../Source/BlofeldSysEx.h"
#include "../Source/BlofeldModel.h"

static int failures = 0;
#define CHECK(cond) do { if (! (cond)) { ++failures; std::cerr << "FAIL: " #cond " (line " << __LINE__ << ")\n"; } } while (0)

int main()
{
    using namespace blofeld;

    auto pc = makeParamChange (0x7F, 312, 1);
    const auto* r = pc.getRawData();
    CHECK (pc.getRawDataSize() == 10 && r[1] == 0x3E && r[2] == 0x13 && r[4] == 0x20 && r[5] == 0 && r[6] == 2 && r[7] == 56 && r[8] == 1);

    for (auto t : { ModelType::Single, ModelType::Multi })
    {
        BlofeldModel m (t);
        for (size_t i = 0; i < m.bytes.size(); ++i) m.bytes[i] = (juce::uint8) ((i * 37 + 11) & 0x7F);
        auto dump = makeDump (0, t, 3, 77, m.bytes);
        CHECK (dump.getRawDataSize() == (t == ModelType::Single ? kSoundDumpSize : kMultiDumpSize));
        auto p = parseDump (dump);
        CHECK (p && p->type == t && p->bank == 3 && p->number == 77 && p->data == m.bytes && p->checksumOk && ! p->isEditBuffer());
        auto e = parseDump (makeDump (0, t, kEditBank, 0, m.bytes));
        CHECK (e && e->isEditBuffer());

        BlofeldModel fresh (t);
        for (int i = 0; i < fresh.numDefs; ++i)
            for (int v : { fresh.defs[i].min, fresh.defs[i].max })
            {
                fresh.set (i, v, nullptr);
                if (fresh.get (i) != v) { ++failures; std::cerr << "param " << fresh.defs[i].key << " " << v << " -> " << fresh.get (i) << "\n"; }
            }
        std::cout << (t == ModelType::Single ? "sound" : "multi") << ": " << fresh.numDefs << " params\n";
    }

    // packed fields keep their neighbours
    BlofeldModel s (ModelType::Single);
    const int stepI = s.indexOf ("arp05step"), glideI = s.indexOf ("arp05glide"), accI = s.indexOf ("arp05accent");
    s.set (stepI, 6, nullptr); s.set (glideI, 1, nullptr); s.set (accI, 3, nullptr);
    CHECK (s.get (stepI) == 6 && s.get (glideI) == 1 && s.get (accI) == 3);
    CHECK (s.bytes[331] == ((6 << 4) | (1 << 3) | 3));
    const int octI = s.indexOf ("osc1octave");
    s.set (octI, 4, nullptr);
    CHECK (s.bytes[1] == 64);   // 8' = 16 + 4*12
    s.setName ("Alien Bells", nullptr);
    CHECK (s.getName() == "Alien Bells" && nameFromData (ModelType::Single, s.bytes) == "Alien Bells");
    CHECK (effectParamLabel (8, 0) == "Size" && effectParamLabel (1, 5).isEmpty());

    // files
    auto f = juce::File::createTempFile (".syx");
    std::vector<juce::MidiMessage> msgs;
    for (int i = 0; i < 3; ++i) msgs.push_back (makeDump (0, ModelType::Single, 1, i, s.bytes));
    CHECK (writeSyxFile (f, msgs));
    juce::String err;
    auto entries = readSyxFile (f, err);
    CHECK (entries.size() == 3 && entries[2].number == 2 && entries[2].bank == 1);
    f.deleteFile();

    std::cout << (failures == 0 ? "All Blofeld tests passed\n" : "Blofeld tests FAILED\n");
    return failures == 0 ? 0 : 1;
}
