#include "PluginEditor.h"
#include "NoteNames.h"

using namespace midimap;

namespace colours
{
    const juce::Colour background { 0xff1d2025 };
    const juce::Colour panel      { 0xff262a31 };
    const juce::Colour rowA       { 0xff23272d };
    const juce::Colour rowB       { 0xff292d34 };
    const juce::Colour widget     { 0xff30353d };
    const juce::Colour outline    { 0xff3d434c };
    const juce::Colour text       { 0xffe4e6ea };
    const juce::Colour dimText    { 0xff8b929c };
    const juce::Colour accent     { 0xff4fa3e0 };
    const juce::Colour error      { 0xffe06060 };
}

//==============================================================================
class MidiMappingEditor::LookAndFeel final : public juce::LookAndFeel_V4
{
public:
    LookAndFeel()
    {
        using namespace colours;
        setColourScheme ({ background, panel, widget, outline, text, accent, text, widget, text });

        setColour (juce::ResizableWindow::backgroundColourId, background);
        setColour (juce::ComboBox::backgroundColourId, widget);
        setColour (juce::ComboBox::outlineColourId, outline);
        setColour (juce::ComboBox::textColourId, text);
        setColour (juce::ComboBox::arrowColourId, dimText);
        setColour (juce::ComboBox::focusedOutlineColourId, accent);
        setColour (juce::PopupMenu::backgroundColourId, panel);
        setColour (juce::PopupMenu::highlightedBackgroundColourId, accent.withAlpha (0.35f));
        setColour (juce::PopupMenu::textColourId, text);
        setColour (juce::PopupMenu::highlightedTextColourId, text);
        setColour (juce::TextEditor::backgroundColourId, widget);
        setColour (juce::TextEditor::outlineColourId, outline);
        setColour (juce::TextEditor::focusedOutlineColourId, accent);
        setColour (juce::TextEditor::textColourId, text);
        setColour (juce::TextEditor::highlightColourId, accent.withAlpha (0.4f));
        setColour (juce::CaretComponent::caretColourId, accent);
        setColour (juce::TextButton::buttonColourId, widget);
        setColour (juce::TextButton::buttonOnColourId, accent);
        setColour (juce::TextButton::textColourOffId, text);
        setColour (juce::TextButton::textColourOnId, text);
        setColour (juce::Label::textColourId, text);
        setColour (juce::ScrollBar::thumbColourId, outline.brighter (0.3f));
        setColour (juce::TooltipWindow::backgroundColourId, panel.brighter (0.15f));
        setColour (juce::TooltipWindow::textColourId, text);
        setColour (juce::TooltipWindow::outlineColourId, outline);
    }

    juce::Font getComboBoxFont (juce::ComboBox&) override        { return juce::FontOptions (14.0f); }
    juce::Font getPopupMenuFont() override                       { return juce::FontOptions (14.0f); }
    juce::Font getTextButtonFont (juce::TextButton&, int) override { return juce::FontOptions (14.0f); }
};

//==============================================================================
NoteSelector::NoteSelector()
{
    nameBox.addItemList (pitchClassNames(), 1);
    nameBox.setTooltip ("Note name");
    nameBox.onChange = [this] { commitFromCombos(); };

    for (int oct = lowestOctave; oct <= highestOctave; ++oct)
        octaveBox.addItem (juce::String (oct), oct - lowestOctave + 1);

    octaveBox.setTooltip ("Octave (C4 = MIDI note 60)");
    octaveBox.onChange = [this] { commitFromCombos(); };

    textBox.setJustification (juce::Justification::centred);
    textBox.setSelectAllWhenFocused (true);
    textBox.setInputRestrictions (4, "ABCDEFGabcdefg#-0123456789");
    textBox.setTooltip ("Type a note (e.g. D#6, Eb3) or a MIDI number (0-127), then press Enter");
    textBox.onReturnKey = [this] { commitFromText(); };
    textBox.onFocusLost = [this] { commitFromText(); };
    textBox.onEscapeKey = [this] { updateWidgets(); };

    numberLabel.setJustificationType (juce::Justification::centredLeft);
    numberLabel.setColour (juce::Label::textColourId, colours::dimText);
    numberLabel.setTooltip ("MIDI note number");
    numberLabel.setFont (juce::FontOptions (12.0f));

    for (auto* c : std::initializer_list<juce::Component*> { &nameBox, &octaveBox, &textBox, &numberLabel })
        addAndMakeVisible (c);

    updateWidgets();
}

void NoteSelector::setNote (int newNote)
{
    note = juce::jlimit (0, maxNote, newNote);
    updateWidgets();
}

void NoteSelector::setNoteInternal (int newNote)
{
    newNote = juce::jlimit (0, maxNote, newNote);
    const bool changed = newNote != note;
    note = newNote;
    updateWidgets();

    if (changed && onChange != nullptr)
        onChange (note);
}

void NoteSelector::updateWidgets()
{
    const auto oct = octaveOf (note);

    // Octave 9 only goes up to G9 (MIDI 127)
    for (int pc = 0; pc < 12; ++pc)
        nameBox.setItemEnabled (pc + 1, makeNote (pc, oct) <= maxNote);

    nameBox.setSelectedId (pitchClassOf (note) + 1, juce::dontSendNotification);
    octaveBox.setSelectedId (oct - lowestOctave + 1, juce::dontSendNotification);
    textBox.setText (noteToName (note), juce::dontSendNotification);
    textBox.setColour (juce::TextEditor::outlineColourId, colours::outline);
    numberLabel.setText (juce::String (note), juce::dontSendNotification);
}

void NoteSelector::commitFromCombos()
{
    const auto pc  = nameBox.getSelectedId() - 1;
    const auto oct = octaveBox.getSelectedId() - 1 + lowestOctave;

    if (pc < 0 || oct < lowestOctave)
        return;

    setNoteInternal (juce::jmin (maxNote, makeNote (pc, oct)));
}

void NoteSelector::commitFromText()
{
    const auto parsed = nameToNote (textBox.getText());

    if (parsed >= 0)
    {
        setNoteInternal (parsed);
    }
    else
    {
        updateWidgets();   // revert to the last valid note
        textBox.setColour (juce::TextEditor::outlineColourId, colours::error);
        textBox.repaint();
    }
}

void NoteSelector::resized()
{
    auto r = getLocalBounds();
    nameBox.setBounds (r.removeFromLeft (62));
    r.removeFromLeft (4);
    octaveBox.setBounds (r.removeFromLeft (54));
    r.removeFromLeft (4);
    textBox.setBounds (r.removeFromLeft (52));
    r.removeFromLeft (4);
    numberLabel.setBounds (r);
}

//==============================================================================
MappingRow::MappingRow()
{
    addAndMakeVisible (fromSelector);
    addAndMakeVisible (toSelector);
    addAndMakeVisible (deleteButton);

    fromSelector.onChange = [this] (int) { if (onChange) onChange(); };
    toSelector.onChange   = [this] (int) { if (onChange) onChange(); };

    deleteButton.setTooltip ("Remove this mapping");
    deleteButton.onClick = [this] { if (onDelete) onDelete(); };
}

void MappingRow::setMapping (const Mapping& m)
{
    fromSelector.setNote (m.from);
    toSelector.setNote (m.to);
}

void MappingRow::setDuplicate (bool isDuplicate)
{
    if (duplicate != isDuplicate)
    {
        duplicate = isDuplicate;
        setTooltip (duplicate ? "This source note is already mapped above; this row is ignored" : juce::String());
        repaint();
    }
}

void MappingRow::paint (juce::Graphics& g)
{
    g.fillAll (index % 2 == 0 ? colours::rowA : colours::rowB);

    if (duplicate)
    {
        g.setColour (colours::error.withAlpha (0.18f));
        g.fillAll();
        g.setColour (colours::error);
        g.fillRect (0, 0, 3, getHeight());
    }

    g.setColour (colours::dimText);
    g.setFont (juce::FontOptions (12.0f));
    g.drawText (juce::String (index + 1), 0, 0, 30, getHeight(), juce::Justification::centred);

    // Arrow between the two selectors
    const auto arrowArea = juce::Rectangle<float> ((float) fromSelector.getRight(), 0.0f,
                                                   (float) (toSelector.getX() - fromSelector.getRight()),
                                                   (float) getHeight());
    const auto c = arrowArea.getCentre();
    juce::Path arrow;
    arrow.startNewSubPath (c.x - 8.0f, c.y);
    arrow.lineTo (c.x + 7.0f, c.y);
    arrow.startNewSubPath (c.x + 2.0f, c.y - 5.0f);
    arrow.lineTo (c.x + 7.0f, c.y);
    arrow.lineTo (c.x + 2.0f, c.y + 5.0f);
    g.setColour (duplicate ? colours::error : colours::accent);
    g.strokePath (arrow, juce::PathStrokeType (1.8f, juce::PathStrokeType::curved, juce::PathStrokeType::rounded));
}

void MappingRow::resized()
{
    auto r = getLocalBounds().reduced (0, 4);
    r.removeFromLeft (30);
    deleteButton.setBounds (r.removeFromRight (26).withTrimmedRight (0));
    r.removeFromRight (10);
    fromSelector.setBounds (r.removeFromLeft (210));
    r.removeFromLeft (34);
    toSelector.setBounds (r.removeFromLeft (210));
}

//==============================================================================
MidiMappingEditor::MidiMappingEditor (MidiMappingProcessor& p)
    : AudioProcessorEditor (p), processor (p), lnf (std::make_unique<LookAndFeel>())
{
    setLookAndFeel (lnf.get());

    titleLabel.setText ("MIDI Mapping", juce::dontSendNotification);
    titleLabel.setFont (juce::FontOptions (20.0f, juce::Font::bold));
    addAndMakeVisible (titleLabel);

    auto setupShiftBox = [this] (juce::ComboBox& box, juce::Label& label, const juce::String& text,
                                 int lo, int hi, const char* paramId,
                                 std::unique_ptr<juce::AudioProcessorValueTreeState::ComboBoxAttachment>& attachment)
    {
        label.setText (text, juce::dontSendNotification);
        label.setJustificationType (juce::Justification::centredRight);
        label.setColour (juce::Label::textColourId, colours::dimText);
        addAndMakeVisible (label);

        for (int v = lo; v <= hi; ++v)
            box.addItem (v > 0 ? "+" + juce::String (v) : juce::String (v), v - lo + 1);

        box.setJustificationType (juce::Justification::centred);
        addAndMakeVisible (box);
        attachment = std::make_unique<juce::AudioProcessorValueTreeState::ComboBoxAttachment> (
            processor.getParameters(), paramId, box);
    };

    setupShiftBox (octaveBox, octaveLabel, "Octave", minOctaveShift, maxOctaveShift,
                   MidiMappingProcessor::octaveParamId, octaveAttachment);
    setupShiftBox (semitoneBox, semitoneLabel, "Semitone", minSemitoneShift, maxSemitoneShift,
                   MidiMappingProcessor::semitoneParamId, semitoneAttachment);
    octaveBox.setTooltip ("Shift all output notes by whole octaves");
    semitoneBox.setTooltip ("Shift all output notes by semitones");

    addButton.setTooltip ("Add a new note mapping");
    addButton.setColour (juce::TextButton::buttonColourId, colours::accent.withAlpha (0.85f));
    addButton.onClick = [this] { addMapping(); };
    importButton.setTooltip ("Load a MIDI map from an XML file");
    importButton.onClick = [this] { importMap(); };
    exportButton.setTooltip ("Save the current MIDI map as an XML file");
    exportButton.onClick = [this] { exportMap(); };
    clearButton.setTooltip ("Remove all mappings");
    clearButton.onClick = [this]
    {
        if (rows.empty())
            return;

        showAlert ("Clear mappings", "Remove all " + juce::String ((int) rows.size()) + " mappings?",
                   { { "Clear", 1 }, { "Cancel", 0 } },
                   [this] (int result)
                   {
                       if (result == 1)
                       {
                           processor.setMappings ({}, false);
                           rebuildRows();
                           setStatus ("All mappings cleared");
                       }
                   });
    };

    for (auto* b : { &addButton, &importButton, &exportButton, &clearButton })
        addAndMakeVisible (b);

    for (auto* l : { &fromHeader, &toHeader })
    {
        l->setColour (juce::Label::textColourId, colours::dimText);
        l->setFont (juce::FontOptions (13.0f, juce::Font::bold));
        addAndMakeVisible (l);
    }
    fromHeader.setText ("FROM", juce::dontSendNotification);

    shiftHeader.setText ("THEN SHIFT ALL NOTES", juce::dontSendNotification);
    shiftHeader.setColour (juce::Label::textColourId, colours::dimText);
    shiftHeader.setFont (juce::FontOptions (13.0f, juce::Font::bold));
    shiftHeader.setTooltip ("Applied after the mappings above, to mapped and unmapped notes alike");
    addAndMakeVisible (shiftHeader);
    toHeader.setText ("TO", juce::dontSendNotification);

    emptyHint.setText ("No mappings yet. Click + to add one.\nUnmapped notes pass through unchanged.",
                       juce::dontSendNotification);
    emptyHint.setJustificationType (juce::Justification::centred);
    emptyHint.setColour (juce::Label::textColourId, colours::dimText);
    addChildComponent (emptyHint);

    statusLabel.setFont (juce::FontOptions (12.0f));
    addAndMakeVisible (statusLabel);

    viewport.setViewedComponent (&rowContainer, false);
    viewport.setScrollBarsShown (true, false);
    viewport.setScrollBarThickness (8);
    addAndMakeVisible (viewport);

    processor.addChangeListener (this);
    rebuildRows();

    setResizable (true, true);
    setResizeLimits (620, 330, 1400, 1600);
    setSize (620, 500);
}

MidiMappingEditor::~MidiMappingEditor()
{
    if (activeAlert != nullptr)
    {
        removeChildComponent (activeAlert);
        activeAlert->exitModalState (0);   // deleted asynchronously by the modal manager
    }

    processor.removeChangeListener (this);
    octaveAttachment.reset();
    semitoneAttachment.reset();
    setLookAndFeel (nullptr);
}

void MidiMappingEditor::changeListenerCallback (juce::ChangeBroadcaster*)
{
    rebuildRows();
}

//==============================================================================
void MidiMappingEditor::rebuildRows()
{
    rows.clear();

    for (const auto& m : processor.getMappings())
    {
        auto row = std::make_unique<MappingRow>();
        row->setMapping (m);
        row->onChange = [this] { pushMappingsToProcessor(); };
        row->onDelete = [this, r = row.get()] { removeRow (r); };
        rowContainer.addAndMakeVisible (*row);
        rows.push_back (std::move (row));
    }

    refreshRowState();
    layoutRows();
}

void MidiMappingEditor::layoutRows()
{
    const auto width = viewport.getMaximumVisibleWidth();
    rowContainer.setSize (width, (int) rows.size() * MappingRow::rowHeight);

    for (size_t i = 0; i < rows.size(); ++i)
        rows[i]->setBounds (0, (int) i * MappingRow::rowHeight, width, MappingRow::rowHeight);
}

int MidiMappingEditor::refreshRowState()
{
    std::array<bool, 128> seen {};
    int duplicates = 0;

    for (size_t i = 0; i < rows.size(); ++i)
    {
        const auto from = rows[i]->getMapping().from;
        const bool dup = seen[(size_t) from];
        seen[(size_t) from] = true;
        duplicates += dup ? 1 : 0;
        rows[i]->setIndex ((int) i);
        rows[i]->setDuplicate (dup);
    }

    emptyHint.setVisible (rows.empty());
    clearButton.setEnabled (! rows.empty());

    if (duplicates > 0)
        setStatus (juce::String (duplicates) + (duplicates == 1 ? " row has" : " rows have")
                       + " a source note that is already mapped (highlighted rows are ignored)", true);
    else
        setStatus ({});

    return duplicates;
}

void MidiMappingEditor::pushMappingsToProcessor()
{
    std::vector<Mapping> v;
    v.reserve (rows.size());

    for (auto& r : rows)
        v.push_back (r->getMapping());

    processor.setMappings (std::move (v), false);
    refreshRowState();
}

void MidiMappingEditor::addMapping()
{
    std::array<bool, 128> used {};
    for (auto& r : rows)
        used[(size_t) r->getMapping().from] = true;

    // Suggest the note after the last source (or C4), skipping notes already mapped
    int from = rows.empty() ? 60 : rows.back()->getMapping().from + 1;

    for (int i = 0; i < 128; ++i, ++from)
        if (! used[(size_t) (from % 128)])
            break;

    from %= 128;

    auto mappings = processor.getMappings();
    mappings.push_back ({ from, from });
    processor.setMappings (std::move (mappings), false);
    rebuildRows();

    viewport.setViewPosition (0, rowContainer.getHeight());
}

void MidiMappingEditor::removeRow (MappingRow* row)
{
    // Defer: we're inside the row's own button callback
    juce::MessageManager::callAsync ([safe = juce::Component::SafePointer<MidiMappingEditor> (this), row]
    {
        if (safe == nullptr)
            return;

        auto& rs = safe->rows;
        auto it = std::find_if (rs.begin(), rs.end(), [row] (auto& r) { return r.get() == row; });

        if (it == rs.end())
            return;

        const auto viewPos = safe->viewport.getViewPosition();
        rs.erase (it);
        safe->pushMappingsToProcessor();
        safe->layoutRows();
        safe->viewport.setViewPosition (viewPos);
    });
}

//==============================================================================
static juce::File defaultLocation (const juce::File& last)
{
    if (last != juce::File())
        return last;

    return juce::File::getSpecialLocation (juce::File::userHomeDirectory).getChildFile ("midi_map.xml");
}

void MidiMappingEditor::launchFileChooser (const juce::String& title, int flags,
                                           std::function<void (const juce::File&)> onChosen)
{
    // JUCE's "native" Linux dialog runs kdialog/zenity as child processes. Inside
    // hosts that set LD_LIBRARY_PATH to their bundled libraries (e.g. the official
    // Ardour binaries) those programs fail to start, so no dialog ever appears.
    // Use JUCE's built-in, statically linked file browser instead, shown inside
    // the plugin window (parent component = this editor).
    fileChooser = std::make_unique<juce::FileChooser> (title, defaultLocation (processor.lastFileLocation), "*.xml",
                                                       false,   // useOSNativeDialogBox
                                                       false,   // treatFilePackagesAsDirectories
                                                       this);   // parent: embed in the editor

    fileChooser->launchAsync (flags, [onChosen = std::move (onChosen)] (const juce::FileChooser& fc)
    {
        const auto file = fc.getResult();

        if (file != juce::File())
            onChosen (file);
    });

    fitFileChooserDialog();
    fitAlert();
}

void MidiMappingEditor::fitFileChooserDialog()
{
    for (auto* child : getChildren())
        if (auto* dialog = dynamic_cast<juce::FileChooserDialogBox*> (child))
            dialog->setBounds (getLocalBounds().reduced (8));
}

void MidiMappingEditor::exportMap()
{
    launchFileChooser ("Export MIDI map",
                       juce::FileBrowserComponent::saveMode
                         | juce::FileBrowserComponent::canSelectFiles
                         | juce::FileBrowserComponent::warnAboutOverwriting,
        [safe = juce::Component::SafePointer<MidiMappingEditor> (this)] (juce::File file)
        {
            if (safe == nullptr)
                return;

            if (! file.hasFileExtension ("xml"))
                file = file.withFileExtension ("xml");

            const auto xml = toXml (safe->processor.getDocument());

            if (xml != nullptr && xml->writeTo (file))
            {
                safe->processor.lastFileLocation = file;
                safe->setStatus ("Exported to " + file.getFullPathName());
            }
            else
            {
                safe->setStatus ("Could not write " + file.getFullPathName(), true);
            }
        });
}

void MidiMappingEditor::importMap()
{
    launchFileChooser ("Import MIDI map",
                       juce::FileBrowserComponent::openMode | juce::FileBrowserComponent::canSelectFiles,
        [safe = juce::Component::SafePointer<MidiMappingEditor> (this)] (const juce::File& file)
        {
            if (safe == nullptr)
                return;

            juce::String error;
            const auto doc = fromXmlString (file.loadFileAsString(), error);

            if (! doc)
            {
                safe->setStatus ("Import failed: " + error, true);
                return;
            }

            safe->processor.lastFileLocation = file;

            const auto current = safe->processor.getDocument();
            const bool hasContent = ! current.mappings.empty() || current.octaves != 0 || current.semitones != 0;

            if (! hasContent)
            {
                safe->applyImport (*doc, file, false);
                return;
            }

            auto plural = [] (size_t n) { return juce::String ((int) n) + (n == 1 ? " mapping" : " mappings"); };

            safe->showAlert ("Import MIDI map",
                "The plugin already has " + plural (current.mappings.size())
                    + (current.octaves != 0 || current.semitones != 0 ? " and a shift set" : "") + ".\n\n"
                    "Replace: discard the current map and load " + file.getFileName() + " (including its shift).\n\n"
                    "Add: append the " + plural (doc->mappings.size()) + " from the file to the current ones "
                    "and keep the current shift. Clashing source notes are highlighted.",
                { { "Replace", 1 }, { "Add", 2 }, { "Cancel", 0 } },
                [safe, d = *doc, file] (int result)
                {
                    if (safe != nullptr && result != 0)
                        safe->applyImport (d, file, result == 2);
                });
        });
}

void MidiMappingEditor::applyImport (const MapDocument& doc, const juce::File& file, bool addToCurrent)
{
    const auto count = juce::String ((int) doc.mappings.size()) + (doc.mappings.size() == 1 ? " mapping" : " mappings");

    if (addToCurrent)
    {
        auto merged = processor.getMappings();
        merged.insert (merged.end(), doc.mappings.begin(), doc.mappings.end());
        processor.setMappings (std::move (merged), false);
        rebuildRows();

        const auto clashes = refreshRowState();
        setStatus ("Added " + count + " from " + file.getFileName()
                       + (clashes > 0 ? " - " + juce::String (clashes) + (clashes == 1 ? " clash" : " clashes")
                                          + " highlighted (ignored until resolved)"
                                      : juce::String()),
                   clashes > 0);
    }
    else
    {
        processor.loadDocument (doc);   // also notifies us asynchronously
        rebuildRows();
        const auto clashes = refreshRowState();
        setStatus ("Loaded " + count + " from " + file.getFileName()
                       + (clashes > 0 ? " - " + juce::String (clashes) + " highlighted rows are ignored" : juce::String()),
                   clashes > 0);
    }
}

void MidiMappingEditor::showAlert (const juce::String& title, const juce::String& message,
                                   const std::vector<std::pair<juce::String, int>>& buttons,
                                   std::function<void (int)> onResult)
{
    if (activeAlert != nullptr)
        activeAlert->exitModalState (0);

    // Shown inside the editor (not as a separate desktop window), so it can't end
    // up hidden behind the host's plugin window.
    auto* alert = new juce::AlertWindow (title, message, juce::MessageBoxIconType::NoIcon, this);

    for (size_t i = 0; i < buttons.size(); ++i)
    {
        const auto& [text, code] = buttons[i];
        alert->addButton (text, code,
                          i == 0 ? juce::KeyPress (juce::KeyPress::returnKey)
                                 : (code == 0 ? juce::KeyPress (juce::KeyPress::escapeKey) : juce::KeyPress()));
    }

    addAndMakeVisible (alert);   // takes it off the desktop and makes it a child
    activeAlert = alert;
    fitAlert();

    alert->enterModalState (true,
        juce::ModalCallbackFunction::create ([safe = juce::Component::SafePointer<MidiMappingEditor> (this),
                                              onResult = std::move (onResult)] (int result)
        {
            if (safe != nullptr && onResult != nullptr)
                onResult (result);
        }),
        true);
}

void MidiMappingEditor::fitAlert()
{
    if (activeAlert == nullptr)
        return;

    auto area = getLocalBounds().reduced (20);
    auto bounds = activeAlert->getBounds().withSizeKeepingCentre (juce::jmin (activeAlert->getWidth(), area.getWidth()),
                                                                  juce::jmin (activeAlert->getHeight(), area.getHeight()));
    activeAlert->setBounds (bounds.withCentre (getLocalBounds().getCentre()));
}

void MidiMappingEditor::setStatus (const juce::String& text, bool isError)
{
    statusLabel.setColour (juce::Label::textColourId, isError ? colours::error : colours::dimText);
    statusLabel.setText (text.isNotEmpty() ? text
                                           : juce::String ((int) rows.size()) + (rows.size() == 1 ? " mapping" : " mappings")
                                               + juce::String (juce::CharPointer_UTF8 ("  \xc2\xb7  C4 = MIDI note 60  \xc2\xb7  mapping is applied before the shift")),
                         juce::dontSendNotification);
}

//==============================================================================
void MidiMappingEditor::paint (juce::Graphics& g)
{
    g.fillAll (colours::background);

    // Header band
    g.setColour (colours::panel);
    g.fillRect (0, 0, getWidth(), headerHeight);
    g.setColour (colours::outline);
    g.drawHorizontalLine (headerHeight, 0.0f, (float) getWidth());

    // Column header underline
    g.drawHorizontalLine (viewport.getY() - 1, 12.0f, (float) getWidth() - 12.0f);

    // Shift panel (applied after the mapping) and status bar
    const auto shiftTop = getHeight() - statusHeight - shiftHeight;
    g.setColour (colours::panel);
    g.fillRect (0, shiftTop, getWidth(), shiftHeight);
    g.setColour (colours::outline);
    g.drawHorizontalLine (shiftTop, 0.0f, (float) getWidth());
    g.drawHorizontalLine (getHeight() - statusHeight, 0.0f, (float) getWidth());
}

void MidiMappingEditor::resized()
{
    auto r = getLocalBounds();

    // Header: title + file actions
    auto header = r.removeFromTop (headerHeight).reduced (14, 12);
    clearButton.setBounds (header.removeFromRight (70));
    header.removeFromRight (8);
    exportButton.setBounds (header.removeFromRight (90));
    header.removeFromRight (8);
    importButton.setBounds (header.removeFromRight (90));
    titleLabel.setBounds (header);

    // Status bar
    statusLabel.setBounds (r.removeFromBottom (statusHeight).reduced (10, 0));

    // Global shift, at the bottom because it is applied after the mappings
    auto shift = r.removeFromBottom (shiftHeight).reduced (14, 12);
    shiftHeader.setBounds (shift.removeFromLeft (180));
    semitoneBox.setBounds (shift.removeFromRight (72));
    semitoneLabel.setBounds (shift.removeFromRight (74));
    shift.removeFromRight (12);
    octaveBox.setBounds (shift.removeFromRight (64));
    octaveLabel.setBounds (shift.removeFromRight (60));

    // Toolbar
    auto toolbar = r.removeFromTop (48).reduced (12, 10);
    addButton.setBounds (toolbar.removeFromLeft (140));

    // Column headers (aligned with MappingRow layout)
    auto headers = r.removeFromTop (22).withTrimmedLeft (12);
    fromHeader.setBounds (headers.getX() + 30, headers.getY(), 210, headers.getHeight());
    toHeader.setBounds (headers.getX() + 30 + 210 + 34, headers.getY(), 210, headers.getHeight());

    // Mapping list
    auto list = r.reduced (12, 6);
    viewport.setBounds (list);
    emptyHint.setBounds (list);
    layoutRows();

    fitFileChooserDialog();
    fitAlert();
}
