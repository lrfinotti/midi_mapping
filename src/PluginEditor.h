#pragma once

#include <juce_audio_processors/juce_audio_processors.h>
#include "PluginProcessor.h"

//==============================================================================
/** Lets the user pick a note with two drop-downs (name + octave) or by typing
    it (e.g. "D#6", "Eb3" or a MIDI number such as "63"). */
class NoteSelector final : public juce::Component
{
public:
    NoteSelector();

    void setNote (int note);
    int getNote() const noexcept { return note; }

    std::function<void (int)> onChange;

    void resized() override;

private:
    void updateWidgets();
    void commitFromCombos();
    void commitFromText();
    void setNoteInternal (int newNote);

    int note = 60;
    juce::ComboBox nameBox, octaveBox;
    juce::TextEditor textBox;
    juce::Label numberLabel;

    JUCE_DECLARE_NON_COPYABLE_WITH_LEAK_DETECTOR (NoteSelector)
};

//==============================================================================
class MappingRow final : public juce::Component,
                         public juce::SettableTooltipClient
{
public:
    MappingRow();

    void setMapping (const midimap::Mapping& m);
    midimap::Mapping getMapping() const { return { fromSelector.getNote(), toSelector.getNote() }; }

    void setDuplicate (bool isDuplicate);
    void setIndex (int i) { index = i; repaint(); }

    std::function<void()> onChange, onDelete;

    void paint (juce::Graphics&) override;
    void resized() override;

    static constexpr int rowHeight = 34;

private:
    NoteSelector fromSelector, toSelector;
    juce::TextButton deleteButton { juce::CharPointer_UTF8 ("\xc3\x97") };   // ×
    bool duplicate = false;
    int index = 0;

    JUCE_DECLARE_NON_COPYABLE_WITH_LEAK_DETECTOR (MappingRow)
};

//==============================================================================
class MidiMappingEditor final : public juce::AudioProcessorEditor,
                                private juce::ChangeListener
{
public:
    explicit MidiMappingEditor (MidiMappingProcessor&);
    ~MidiMappingEditor() override;

    void paint (juce::Graphics&) override;
    void resized() override;

private:
    class LookAndFeel;

    void changeListenerCallback (juce::ChangeBroadcaster*) override;

    void rebuildRows();
    void layoutRows();
    void pushMappingsToProcessor();
    int refreshRowState();   // returns the number of clashing (ignored) rows
    void addMapping();
    void removeRow (MappingRow*);
    void importMap();
    void applyImport (const midimap::MapDocument& doc, const juce::File& file, bool addToCurrent);
    void showAlert (const juce::String& title, const juce::String& message,
                    const std::vector<std::pair<juce::String, int>>& buttons,
                    std::function<void (int)> onResult);
    void fitAlert();
    void exportMap();
    void launchFileChooser (const juce::String& title, int flags, std::function<void (const juce::File&)> onChosen);
    void fitFileChooserDialog();
    void setStatus (const juce::String& text, bool isError = false);

    static constexpr int headerHeight = 56, shiftHeight = 56, statusHeight = 28;

    MidiMappingProcessor& processor;
    std::unique_ptr<LookAndFeel> lnf;

    juce::Label titleLabel, shiftHeader, octaveLabel, semitoneLabel;
    juce::ComboBox octaveBox, semitoneBox;
    std::unique_ptr<juce::AudioProcessorValueTreeState::ComboBoxAttachment> octaveAttachment, semitoneAttachment;

    juce::TextButton addButton    { "+  Add mapping" };
    juce::TextButton importButton { "Import..." };
    juce::TextButton exportButton { "Export..." };
    juce::TextButton clearButton  { "Clear" };

    juce::Label fromHeader, toHeader, emptyHint, statusLabel;

    juce::Viewport viewport;
    juce::Component rowContainer;
    std::vector<std::unique_ptr<MappingRow>> rows;

    std::unique_ptr<juce::FileChooser> fileChooser;
    juce::Component::SafePointer<juce::AlertWindow> activeAlert;
    juce::TooltipWindow tooltipWindow { this, 600 };

    JUCE_DECLARE_NON_COPYABLE_WITH_LEAK_DETECTOR (MidiMappingEditor)
};
