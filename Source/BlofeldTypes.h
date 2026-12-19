// BlofeldTypes.h — shared types for the Blofeld parameter tables.
#pragma once
namespace blofeld
{
enum class ModelType { Single = 0, Multi = 1 };
enum class Kind { Int, Choice, Bool };

/** How a parameter is stored in the dump bytes. */
enum class Enc
{
    Plain,    // byte = value
    Bits,     // 'width' bits at position 'bit' (optionally inverted when width == 1)
    Octave    // byte = 16 + value * 12
};

struct Def
{
    const char* key;
    const char* label;
    const char* tab;
    const char* section;
    Kind kind;
    Enc enc;
    int raw, bit, width, invert;
    int min, max, offset;          // displayed value = value - offset
    const char* const* choices;
    int numChoices;
};
} // namespace blofeld
