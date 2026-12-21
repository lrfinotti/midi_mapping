#include "NoteNames.h"

namespace midimap
{
    const juce::StringArray& pitchClassNames()
    {
        static const juce::StringArray names { "C", "C#", "D", "D#", "E", "F",
                                               "F#", "G", "G#", "A", "A#", "B" };
        return names;
    }

    juce::String noteToName (int note)
    {
        if (note < 0 || note > maxNote)
            return {};

        return pitchClassNames()[pitchClassOf (note)] + juce::String (octaveOf (note));
    }

    int nameToNote (const juce::String& input)
    {
        const auto text = input.trim();

        if (text.isEmpty())
            return -1;

        // Plain MIDI number
        if (text.containsOnly ("0123456789"))
        {
            if (text.length() > 3)
                return -1;

            const auto n = text.getIntValue();
            return n <= maxNote ? n : -1;
        }

        auto p = text.getCharPointer();

        static constexpr int letterToPitchClass[] = { 9, 11, 0, 2, 4, 5, 7 }; // A..G
        const auto letter = juce::CharacterFunctions::toUpperCase (p.getAndAdvance());

        if (letter < 'A' || letter > 'G')
            return -1;

        int pitchClass = letterToPitchClass[letter - 'A'];

        // At most one accidental
        const auto acc = *p;

        if (acc == '#' || acc == 0x266F)         { ++pitchClass; ++p; }  // '#' or '♯'
        else if (acc == 'b' || acc == 0x266D)    { --pitchClass; ++p; }  // 'b' or '♭'

        // Octave: optional minus sign followed by digits (required)
        const juce::String rest (p);

        if (rest.isEmpty())
            return -1;

        const bool negative = rest.startsWithChar ('-');
        const auto digits = negative ? rest.substring (1) : rest;

        if (digits.isEmpty() || digits.length() > 2 || ! digits.containsOnly ("0123456789"))
            return -1;

        const int octave = negative ? -digits.getIntValue() : digits.getIntValue();

        if (octave < lowestOctave - 1 || octave > highestOctave + 1)
            return -1;

        const int note = makeNote (pitchClass, octave);
        return (note >= 0 && note <= maxNote) ? note : -1;
    }
}
