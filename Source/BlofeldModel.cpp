#include "BlofeldModel.h"
#include "BlofeldDefs.h"

namespace blofeld
{
namespace
{
    bool isStepKey (const juce::String& k) { return k.startsWith ("arp") && k.length() > 5 && juce::CharacterFunctions::isDigit (k[3]); }
    const char* const kArpSpeeds[] = { "1/96", "1/48", "1/32", "1/16 T", "1/32 .", "1/16", "1/8T", "1/16 .", "1/8", "1/4 T", "1/8 .", "1/4", "1/2 T", "1/4 .", "1/2", "1/1 T", "1/2 .", "1", "1.5", "2", "2.5", "3", "3.5", "4", "5", "6", "7", "8", "9", "10", "12", "14", "16", "18", "20", "24", "28", "32", "36", "40", "48", "56", "64" };
    const char* const kArpLengths[] = { "1/96", "1/48", "1/32", "1/16 T", "1/32 .", "1/16", "1/8T", "1/16 .", "1/8", "1/4 T", "1/8 .", "1/4", "1/2 T", "1/4 .", "1/2", "1/1 T", "1/2 .", "1", "1.5", "2", "2.5", "3", "3.5", "4", "5", "6", "7", "8", "9", "10", "12", "14", "16", "18", "20", "24", "28", "32", "36", "40", "48", "56", "64", "Legato" };
}

BlofeldModel::BlofeldModel (ModelType t) : type (t), bytes ((size_t) sizeFor (t), 0)
{
    defs    = t == ModelType::Single ? kSingleDefs : kMultiDefs;
    numDefs = t == ModelType::Single ? kSingleDefsCount : kMultiDefsCount;
    for (int i = 0; i < numDefs; ++i)
        set (i, defaultValue (i), nullptr);
    setName (t == ModelType::Single ? "Init" : "Init Multi", nullptr);
}

int BlofeldModel::defaultValue (int i) const
{
    const auto& d = defs[i];
    const juce::String key (d.key);
    if (d.enc == Enc::Octave) return 4;                                     // 8'
    if (isStepKey (key) && ! key.endsWith ("step") && ! key.endsWith ("glide")) return 4;
    if (key == "osc1shape") return 2;                                          // Saw
    if (key == "arpeggiatorpatternlength") return 15;                          // 16 steps
    if (key == "arpeggiatortempo" || key == "arptempo") return 55;             // 120 bpm
    if (key.startsWith ("inst") && key.endsWith ("status")) return 1;          // part plays
    if (d.kind == Kind::Int && d.offset > d.min && d.offset <= d.max) return d.offset;
    if (key.endsWith ("volume") || key.endsWith ("level")) return juce::jmin (d.max, key == "osc1level" || key.startsWith ("inst") || key == "volume" || key == "amplifiervolume" ? 127 : 0);
    if (key.endsWith ("sustain") && key.startsWith ("envelope")) return 127;
    if (key.endsWith ("cutoff")) return 127;
    if (key.endsWith ("hikey") || key.endsWith ("hivel")) return 127;
    if (key.endsWith ("lowvel")) return 1;
    if (key.endsWith ("midi") || key.endsWith ("usb") || key.endsWith ("local")) return 1;
    return d.min;
}

int BlofeldModel::indexOf (const juce::String& key) const
{
    for (int i = 0; i < numDefs; ++i) if (key == defs[i].key) return i;
    return -1;
}

int BlofeldModel::get (int i) const
{
    const auto& d = defs[i];
    const int b = bytes[(size_t) d.raw];
    int v = b;
    switch (d.enc)
    {
        case Enc::Plain:  v = d.kind == Kind::Bool ? ((b != 0) ^ (d.invert != 0) ? 1 : 0) : b; break;
        case Enc::Bits:   v = (b >> d.bit) & ((1 << d.width) - 1); if (d.width == 1 && d.invert) v ^= 1; break;
        case Enc::Octave: v = (b - 16) / 12; break;
    }
    return juce::jlimit (d.min, d.max, v);
}

void BlofeldModel::set (int i, int value, std::vector<RawEdit>* edits)
{
    const auto& d = defs[i];
    const int v = juce::jlimit (d.min, d.max, value);
    int b = bytes[(size_t) d.raw];
    switch (d.enc)
    {
        case Enc::Plain:  b = d.kind == Kind::Bool ? ((v != 0) ^ (d.invert != 0) ? 1 : 0) : v; break;
        case Enc::Bits:
        {
            const int mask = ((1 << d.width) - 1) << d.bit;
            const int x = (d.width == 1 && d.invert) ? (v ^ 1) : v;
            b = (b & ~mask) | ((x << d.bit) & mask);
            break;
        }
        case Enc::Octave: b = 16 + v * 12; break;
    }
    bytes[(size_t) d.raw] = (juce::uint8) (b & 0x7F);
    if (edits) edits->push_back ({ d.raw, b & 0x7F });
}

juce::String BlofeldModel::getName() const
{
    const int s = nameStartFor (type);
    juce::String n;
    for (int i = 0; i < kNameLength; ++i)
    {
        auto c = (juce::juce_wchar) (bytes[(size_t) (s + i)] & 0x7F);
        n << (c < 32 ? juce::juce_wchar (' ') : c);
    }
    return n.trimEnd();
}

void BlofeldModel::setName (const juce::String& name, std::vector<RawEdit>* edits)
{
    const int s = nameStartFor (type);
    auto padded = name.paddedRight (' ', kNameLength).substring (0, kNameLength);
    for (int i = 0; i < kNameLength; ++i)
    {
        int c = (int) padded[i];
        if (c < 32 || c > 126) c = ' ';
        bytes[(size_t) (s + i)] = (juce::uint8) c;
        if (edits) edits->push_back ({ s + i, c });
    }
}

juce::String BlofeldModel::display (const Def& d, int v)
{
    if (d.kind == Kind::Choice && d.choices != nullptr && juce::isPositiveAndBelow (v, d.numChoices))
        return juce::String (d.choices[v]).trim();
    if (d.kind == Kind::Bool) return v ? "On" : "Off";

    const juce::String k (d.key);
    if (isStepKey (k) && k.endsWith ("accent")) return v == 0 ? "Rest" : juce::String (((v - 4) * 96) / 3);
    if (isStepKey (k) && k.endsWith ("timing")) return v == 0 ? "Rand" : juce::String (v - 4);
    if (isStepKey (k) && k.endsWith ("length")) return v == 0 ? "Legato" : juce::String (v - 4);
    if (k == "arpeggiatorpattern") return v == 0 ? "Off" : v == 1 ? "User" : juce::String (v - 1);
    if (k == "arpeggiatorpatternlength") return juce::String (v + 1);
    if (k == "arpeggiatoroctave") return juce::String (v + 1);
    if (k == "arpeggiatortempo" || k == "arptempo") return juce::String (v < 25 ? v * 2 + 40 : v < 101 ? v + 65 : (v - 101) * 5 + 170) + " bpm";
    if (k == "arpeggiatorclock")  return juce::String (kArpSpeeds[juce::jlimit (0, 42, v)]);
    if (k == "arpeggiatorlength") return juce::String (kArpLengths[juce::jlimit (0, 43, v)]);
    if (k.endsWith ("pan") || k.endsWith ("panning"))
        return v == 64 ? "C" : (v < 64 ? "L" + juce::String (64 - v) : "R" + juce::String (v - 64));
    if (k.endsWith ("balance"))
        return v == 64 ? "Mid" : (v < 64 ? "F1 " + juce::String (64 - v) : "F2 " + juce::String (v - 64));
    if (k.startsWith ("inst") && k.endsWith ("channel"))
        return v == 0 ? "Global" : v == 1 ? "Omni" : juce::String (v - 1);
    if (k.startsWith ("inst") && k.endsWith ("number")) return juce::String (v + 1).paddedLeft ('0', 3);
    if (k.startsWith ("inst") && k.endsWith ("bank")) return juce::String::charToString ((juce::juce_wchar) ('A' + juce::jlimit (0, 7, v)));
    if (k.endsWith ("lowkey") || k.endsWith ("hikey")) return juce::MidiMessage::getMidiNoteName (v, true, true, 3);
    if (k.startsWith ("inst") && k.endsWith ("detune")) return juce::String (v - 64);

    const int shown = v - d.offset;
    return (d.offset > 0 && shown > 0 ? "+" : "") + juce::String (shown);
}

juce::String effectParamLabel (int type, int p)
{
    // From Edisyn's WaldorfBlofeld.addEffect(): which slot means what for each effect type.
    static const std::vector<std::vector<std::pair<int, const char*>>> table {
        { },                                                                                   // Bypass
        { { 0, "Speed" }, { 1, "Depth" } },                                                    // Chorus
        { { 0, "Speed" }, { 1, "Depth" }, { 4, "Feedback" }, { 8, "Neg. Polarity" } },         // Flanger
        { { 0, "Speed" }, { 1, "Depth" }, { 4, "Feedback" }, { 5, "Center" }, { 6, "Spacing" }, { 8, "Neg. Polarity" } }, // Phaser
        { { 1, "Drive" }, { 2, "Post Gain" }, { 5, "Cutoff" }, { 9, "Curve" } },               // Overdrive
        { { 0, "Speed" }, { 1, "Depth" }, { 3, "Chorus Mix" }, { 4, "S&H" }, { 5, "Overdrive" } }, // Triple FX
        { { 3, "Length" }, { 4, "Feedback" }, { 5, "Cutoff" }, { 8, "Neg. Polarity" }, { 9, "Spread" } }, // Delay
        { { 10, "Length" }, { 4, "Feedback" }, { 5, "Cutoff" }, { 8, "Neg. Polarity" }, { 9, "Spread" } }, // Clocked delay
        { { 0, "Size" }, { 1, "Shape" }, { 2, "Decay" }, { 5, "Lowpass" }, { 6, "Highpass" }, { 7, "Diffusion" }, { 8, "Damping" } } // Reverb
    };
    if (! juce::isPositiveAndBelow (type, (int) table.size())) return {};
    for (auto& [idx, name] : table[(size_t) type]) if (idx == p) return name;
    return {};
}
} // namespace blofeld
