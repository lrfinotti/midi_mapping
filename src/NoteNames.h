#pragma once

#include <juce_core/juce_core.h>

namespace midimap
{
    // Note naming follows scientific pitch notation: MIDI note 60 = C4,
    // so the full MIDI range is C-1 (0) .. G9 (127).
    constexpr int lowestOctave  = -1;
    constexpr int highestOctave = 9;
    constexpr int maxNote       = 127;

    /** "C", "C#", "D", ... "B" */
    const juce::StringArray& pitchClassNames();

    /** 60 -> "C4", 61 -> "C#4". Returns an empty string for out-of-range values. */
    juce::String noteToName (int note);

    /** Parses a note name such as "C4", "d#6", "Eb3", "C-1", or a plain MIDI
        number such as "60". Returns the MIDI note (0..127) or -1 if invalid. */
    int nameToNote (const juce::String& text);

    inline int pitchClassOf (int note) { return note % 12; }
    inline int octaveOf (int note)     { return note / 12 - 1; }
    inline int makeNote (int pitchClass, int octave) { return (octave + 1) * 12 + pitchClass; }
}
