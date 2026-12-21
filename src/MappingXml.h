#pragma once

#include <juce_core/juce_core.h>
#include <optional>
#include <vector>

namespace midimap
{
    struct Mapping
    {
        int from = 60;
        int to   = 60;

        bool operator== (const Mapping&) const = default;
    };

    /** Everything that describes a MIDI map: the global shift plus note mappings. */
    struct MapDocument
    {
        int octaves   = 0;   // -5 .. +5
        int semitones = 0;   // -12 .. +12
        std::vector<Mapping> mappings;
    };

    constexpr int minOctaveShift   = -5,  maxOctaveShift   = 5;
    constexpr int minSemitoneShift = -12, maxSemitoneShift = 12;

    /** Builds the human-readable XML representation, e.g.

        <midi_mapping version="1">
          <transpose octaves="0" semitones="0"/>
          <map from="C4" to="D#4"/>
        </midi_mapping>
    */
    std::unique_ptr<juce::XmlElement> toXml (const MapDocument& doc);

    /** Parses XML produced by toXml (note names or MIDI numbers are accepted).
        On failure returns std::nullopt and fills in errorMessage. */
    std::optional<MapDocument> fromXml (const juce::XmlElement& xml, juce::String& errorMessage);

    std::optional<MapDocument> fromXmlString (const juce::String& text, juce::String& errorMessage);
}
