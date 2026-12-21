#include "PluginProcessor.h"
#include "PluginEditor.h"
#include "NoteNames.h"

using namespace midimap;

MidiMappingProcessor::MidiMappingProcessor()
    : AudioProcessor (BusesProperties()),   // pure MIDI effect: no audio buses
      parameters (*this, nullptr, "midi_mapping_params", createLayout())
{
    octaveParam   = dynamic_cast<juce::AudioParameterInt*> (parameters.getParameter (octaveParamId));
    semitoneParam = dynamic_cast<juce::AudioParameterInt*> (parameters.getParameter (semitoneParamId));
    jassert (octaveParam != nullptr && semitoneParam != nullptr);

    for (auto& t : table)
        t.store (-1, std::memory_order_relaxed);

    resetNoteTracking();
}

juce::AudioProcessorValueTreeState::ParameterLayout MidiMappingProcessor::createLayout()
{
    auto signedLabel = [] (int v, int) { return v > 0 ? "+" + juce::String (v) : juce::String (v); };

    juce::AudioProcessorValueTreeState::ParameterLayout layout;
    layout.add (std::make_unique<juce::AudioParameterInt> (
        juce::ParameterID { octaveParamId, 1 }, "Octave shift",
        minOctaveShift, maxOctaveShift, 0,
        juce::AudioParameterIntAttributes().withStringFromValueFunction (signedLabel)
                                           .withLabel ("oct")));
    layout.add (std::make_unique<juce::AudioParameterInt> (
        juce::ParameterID { semitoneParamId, 1 }, "Semitone shift",
        minSemitoneShift, maxSemitoneShift, 0,
        juce::AudioParameterIntAttributes().withStringFromValueFunction (signedLabel)
                                           .withLabel ("st")));
    return layout;
}

//==============================================================================
void MidiMappingProcessor::prepareToPlay (double, int samplesPerBlock)
{
    outputBuffer.ensureSize ((size_t) juce::jmax (256, samplesPerBlock) * 3);
    resetNoteTracking();
}

void MidiMappingProcessor::releaseResources()
{
    resetNoteTracking();
}

void MidiMappingProcessor::resetNoteTracking() noexcept
{
    for (auto& channel : activeNotes)
        channel.fill (notInUse);
}

int MidiMappingProcessor::mapNote (int note) const noexcept
{
    const auto mapped = table[(size_t) note].load (std::memory_order_relaxed);
    const auto result = (mapped >= 0 ? mapped : note)
                      + octaveParam->get() * 12 + semitoneParam->get();

    return (result >= 0 && result <= maxNote) ? result : droppedNote;
}

void MidiMappingProcessor::processBlock (juce::AudioBuffer<float>& audio, juce::MidiBuffer& midi)   { process (audio, midi); }
void MidiMappingProcessor::processBlock (juce::AudioBuffer<double>& audio, juce::MidiBuffer& midi)  { process (audio, midi); }

template <typename SampleType>
void MidiMappingProcessor::process (juce::AudioBuffer<SampleType>& audio, juce::MidiBuffer& midi)
{
    audio.clear();   // no audio is produced (normally there are no channels at all)
    outputBuffer.clear();

    for (const auto meta : midi)
    {
        const auto msg = meta.getMessage();
        const auto pos = meta.samplePosition;

        if (msg.isNoteOn())
        {
            const auto ch   = msg.getChannel() - 1;
            const auto note = msg.getNoteNumber();
            auto& active    = activeNotes[(size_t) ch][(size_t) note];

            // Re-triggered without a note-off: release the previous output note first
            if (active >= 0)
                outputBuffer.addEvent (juce::MidiMessage::noteOff (ch + 1, active), pos);

            active = mapNote (note);

            if (active >= 0)
                outputBuffer.addEvent (juce::MidiMessage::noteOn (ch + 1, active, msg.getVelocity()), pos);
        }
        else if (msg.isNoteOff())
        {
            const auto ch   = msg.getChannel() - 1;
            const auto note = msg.getNoteNumber();
            auto& active    = activeNotes[(size_t) ch][(size_t) note];

            const auto out = (active == notInUse) ? mapNote (note) : active;
            active = notInUse;

            if (out >= 0)
                outputBuffer.addEvent (juce::MidiMessage::noteOff (ch + 1, out, msg.getVelocity()), pos);
        }
        else if (msg.isAftertouch())
        {
            const auto ch   = msg.getChannel() - 1;
            const auto note = msg.getNoteNumber();
            const auto active = activeNotes[(size_t) ch][(size_t) note];
            const auto out  = (active == notInUse) ? mapNote (note) : active;

            if (out >= 0)
                outputBuffer.addEvent (juce::MidiMessage::aftertouchChange (ch + 1, out, msg.getAfterTouchValue()), pos);
        }
        else
        {
            if (msg.isAllNotesOff() || msg.isAllSoundOff())
                activeNotes[(size_t) msg.getChannel() - 1].fill (notInUse);

            outputBuffer.addEvent (msg, pos);
        }
    }

    midi.swapWith (outputBuffer);
}

//==============================================================================
std::vector<Mapping> MidiMappingProcessor::getMappings() const
{
    const juce::ScopedLock sl (mappingLock);
    return mappings;
}

void MidiMappingProcessor::setMappings (std::vector<Mapping> newMappings, bool notifyListeners)
{
    {
        const juce::ScopedLock sl (mappingLock);
        mappings = std::move (newMappings);
        rebuildTable();
    }

    if (notifyListeners)
        sendChangeMessage();
}

void MidiMappingProcessor::rebuildTable()
{
    std::array<int, 128> fresh;
    fresh.fill (-1);

    // The first mapping for a given source note wins; later duplicates are ignored.
    for (const auto& m : mappings)
        if (juce::isPositiveAndBelow (m.from, 128) && fresh[(size_t) m.from] < 0)
            fresh[(size_t) m.from] = juce::jlimit (0, maxNote, m.to);

    for (size_t i = 0; i < table.size(); ++i)
        table[i].store (fresh[i], std::memory_order_relaxed);
}

MapDocument MidiMappingProcessor::getDocument() const
{
    MapDocument doc;
    doc.octaves   = octaveParam->get();
    doc.semitones = semitoneParam->get();
    doc.mappings  = getMappings();
    return doc;
}

void MidiMappingProcessor::loadDocument (const MapDocument& doc)
{
    auto setInt = [] (juce::AudioParameterInt* p, int value)
    {
        p->beginChangeGesture();
        p->setValueNotifyingHost (p->convertTo0to1 ((float) value));
        p->endChangeGesture();
    };

    setInt (octaveParam, doc.octaves);
    setInt (semitoneParam, doc.semitones);
    setMappings (doc.mappings, true);
}

//==============================================================================
void MidiMappingProcessor::getStateInformation (juce::MemoryBlock& destData)
{
    if (auto xml = toXml (getDocument()))
        copyXmlToBinary (*xml, destData);
}

void MidiMappingProcessor::setStateInformation (const void* data, int sizeInBytes)
{
    if (auto xml = getXmlFromBinary (data, sizeInBytes))
    {
        juce::String error;

        if (auto doc = fromXml (*xml, error))
            loadDocument (*doc);
    }
}

//==============================================================================
juce::AudioProcessorEditor* MidiMappingProcessor::createEditor()
{
    return new MidiMappingEditor (*this);
}

juce::AudioProcessor* JUCE_CALLTYPE createPluginFilter()
{
    return new MidiMappingProcessor();
}
