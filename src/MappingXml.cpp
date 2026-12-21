#include "MappingXml.h"
#include "NoteNames.h"

namespace midimap
{
    static const juce::Identifier rootTag      { "midi_mapping" };
    static const juce::Identifier transposeTag { "transpose" };
    static const juce::Identifier mapTag       { "map" };

    std::unique_ptr<juce::XmlElement> toXml (const MapDocument& doc)
    {
        auto root = std::make_unique<juce::XmlElement> (rootTag);
        root->setAttribute ("version", 1);

        auto* transpose = root->createNewChildElement (transposeTag);
        transpose->setAttribute ("octaves", doc.octaves);
        transpose->setAttribute ("semitones", doc.semitones);

        for (const auto& m : doc.mappings)
        {
            auto* e = root->createNewChildElement (mapTag);
            e->setAttribute ("from", noteToName (m.from));
            e->setAttribute ("to", noteToName (m.to));
        }

        return root;
    }

    std::optional<MapDocument> fromXml (const juce::XmlElement& xml, juce::String& error)
    {
        if (! xml.hasTagName (rootTag))
        {
            error = "Not a midi_mapping file (root element is <" + xml.getTagName() + ">)";
            return std::nullopt;
        }

        MapDocument doc;

        if (auto* t = xml.getChildByName (transposeTag))
        {
            doc.octaves   = juce::jlimit (minOctaveShift, maxOctaveShift, t->getIntAttribute ("octaves", 0));
            doc.semitones = juce::jlimit (minSemitoneShift, maxSemitoneShift, t->getIntAttribute ("semitones", 0));
        }

        int index = 0;

        for (auto* e : xml.getChildWithTagNameIterator (mapTag.toString()))
        {
            ++index;
            const auto fromText = e->getStringAttribute ("from");
            const auto toText   = e->getStringAttribute ("to");
            const auto from = nameToNote (fromText);
            const auto to   = nameToNote (toText);

            if (from < 0 || to < 0)
            {
                error = "Invalid note in mapping #" + juce::String (index) + ": from=\""
                        + fromText + "\" to=\"" + toText + "\"";
                return std::nullopt;
            }

            doc.mappings.push_back ({ from, to });
        }

        return doc;
    }

    std::optional<MapDocument> fromXmlString (const juce::String& text, juce::String& error)
    {
        juce::XmlDocument parser (text);
        auto xml = parser.getDocumentElement();

        if (xml == nullptr)
        {
            error = "XML parse error: " + parser.getLastParseError();
            return std::nullopt;
        }

        return fromXml (*xml, error);
    }
}
