// BlofeldModel.h — one Blofeld data block (Sound = 383 bytes, Multi = 416 bytes) plus its parameter table.
#pragma once
#include <juce_audio_basics/juce_audio_basics.h>
#include <vector>
#include "BlofeldTypes.h"

namespace blofeld
{
struct RawEdit { int address; int value; };

class BlofeldModel
{
public:
    explicit BlofeldModel (ModelType t);

    ModelType type;
    const Def* defs = nullptr;
    int numDefs = 0;
    std::vector<juce::uint8> bytes;

    static int sizeFor (ModelType t)      { return t == ModelType::Single ? 383 : 416; }
    static int nameStartFor (ModelType t) { return t == ModelType::Single ? 363 : 0; }
    static constexpr int kNameLength = 16;
    static constexpr int kCategoryIndex = 379;

    int get (int defIndex) const;
    void set (int defIndex, int value, std::vector<RawEdit>* editsOut);
    int defaultValue (int defIndex) const;
    int indexOf (const juce::String& key) const;

    juce::String getName() const;
    void setName (const juce::String&, std::vector<RawEdit>* editsOut);
    int getCategory() const { return type == ModelType::Single ? bytes[(size_t) kCategoryIndex] : 0; }

    static juce::String display (const Def& d, int value);
};

/** Labels for the shared effect parameter slots: returns "" when the slot isn't used by that effect type. */
juce::String effectParamLabel (int effectType, int paramIndex);
} // namespace blofeld
