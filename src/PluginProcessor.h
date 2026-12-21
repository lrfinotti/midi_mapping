#pragma once

#include <juce_audio_processors/juce_audio_processors.h>
#include "MappingXml.h"

#include <array>
#include <atomic>

/**
    MIDI effect that remaps incoming notes through a user-defined table and then
    shifts them by a global octave/semitone offset.

    Processing order for every note:
        1. look the incoming note up in the mapping table (unmapped notes pass through)
        2. add octaves * 12 + semitones
        3. drop the note if the result falls outside 0..127

    Note-offs (and polyphonic aftertouch) always follow the note-on they belong to,
    so changing mappings or the shift while notes are held never leaves notes hanging.
*/
class MidiMappingProcessor final : public juce::AudioProcessor,
                                   public juce::ChangeBroadcaster
{
public:
    MidiMappingProcessor();
    ~MidiMappingProcessor() override = default;

    //==============================================================================
    void prepareToPlay (double sampleRate, int samplesPerBlock) override;
    void releaseResources() override;
    bool isBusesLayoutSupported (const BusesLayout&) const override { return true; }

    void processBlock (juce::AudioBuffer<float>&, juce::MidiBuffer&) override;
    void processBlock (juce::AudioBuffer<double>&, juce::MidiBuffer&) override;

    //==============================================================================
    juce::AudioProcessorEditor* createEditor() override;
    bool hasEditor() const override { return true; }

    const juce::String getName() const override { return JucePlugin_Name; }
    bool acceptsMidi() const override  { return true; }
    bool producesMidi() const override { return true; }
    bool isMidiEffect() const override { return true; }
    double getTailLengthSeconds() const override { return 0.0; }

    int getNumPrograms() override { return 1; }
    int getCurrentProgram() override { return 0; }
    void setCurrentProgram (int) override {}
    const juce::String getProgramName (int) override { return "Default"; }
    void changeProgramName (int, const juce::String&) override {}

    void getStateInformation (juce::MemoryBlock& destData) override;
    void setStateInformation (const void* data, int sizeInBytes) override;

    //==============================================================================
    // Message-thread API used by the editor

    std::vector<midimap::Mapping> getMappings() const;

    /** Replaces the mapping list. If notifyListeners is true, attached editors are
        told to rebuild (use false when the editor itself made the change). */
    void setMappings (std::vector<midimap::Mapping> newMappings, bool notifyListeners);

    midimap::MapDocument getDocument() const;
    void loadDocument (const midimap::MapDocument& doc);

    juce::AudioProcessorValueTreeState& getParameters() { return parameters; }

    juce::File lastFileLocation;

    static constexpr const char* octaveParamId   = "octave";
    static constexpr const char* semitoneParamId = "semitone";

private:
    template <typename SampleType>
    void process (juce::AudioBuffer<SampleType>&, juce::MidiBuffer&);

    int mapNote (int note) const noexcept;
    void resetNoteTracking() noexcept;
    void rebuildTable();

    static juce::AudioProcessorValueTreeState::ParameterLayout createLayout();

    juce::AudioProcessorValueTreeState parameters;
    juce::AudioParameterInt* octaveParam   = nullptr;
    juce::AudioParameterInt* semitoneParam = nullptr;

    mutable juce::CriticalSection mappingLock;
    std::vector<midimap::Mapping> mappings;   // guarded by mappingLock

    // Lock-free lookup used by the audio thread: -1 = no mapping
    std::array<std::atomic<int>, 128> table;

    // Audio thread only: for every [channel][input note], the note actually sent
    // on note-on (notInUse if none, droppedNote if it was out of range).
    static constexpr int notInUse = -1, droppedNote = -2;
    std::array<std::array<int, 128>, 16> activeNotes;

    juce::MidiBuffer outputBuffer;

    JUCE_DECLARE_NON_COPYABLE_WITH_LEAK_DETECTOR (MidiMappingProcessor)
};
