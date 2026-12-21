// Headless test host for midi_mapping.
//  - unit tests for note naming and the XML format
//  - processor tests (linked directly)
//  - loads the built .vst3 through JUCE's VST3 hosting and checks MIDI flows
//  - renders the editor to a PNG (optional argument: output path)

#include <juce_audio_processors/juce_audio_processors.h>
#include "NoteNames.h"
#include "MappingXml.h"
#include "PluginProcessor.h"

using namespace midimap;

static int failures = 0;

#define CHECK(cond) \
    do { if (! (cond)) { ++failures; std::cerr << "FAIL " << __FILE__ << ":" << __LINE__ << ": " #cond "\n"; } } while (0)

template <typename A, typename B>
static void checkEq (const A& a, const B& b, const char* what, int line)
{
    if (! (a == b))
    {
        ++failures;
        std::cerr << "FAIL line " << line << ": " << what << " -> got " << juce::String (a) << ", expected " << juce::String (b) << "\n";
    }
}
#define CHECK_EQ(a, b) checkEq ((a), (b), #a, __LINE__)

//==============================================================================
static void testNoteNames()
{
    CHECK_EQ (noteToName (60), juce::String ("C4"));
    CHECK_EQ (noteToName (0), juce::String ("C-1"));
    CHECK_EQ (noteToName (127), juce::String ("G9"));
    CHECK_EQ (noteToName (87), juce::String ("D#6"));
    CHECK_EQ (noteToName (128), juce::String());

    CHECK_EQ (nameToNote ("C4"), 60);
    CHECK_EQ (nameToNote ("c4"), 60);
    CHECK_EQ (nameToNote (" D#6 "), 87);
    CHECK_EQ (nameToNote ("Eb3"), 51);
    CHECK_EQ (nameToNote ("bb3"), 58);
    CHECK_EQ (nameToNote ("C-1"), 0);
    CHECK_EQ (nameToNote ("Cb4"), 59);
    CHECK_EQ (nameToNote ("B#3"), 60);
    CHECK_EQ (nameToNote ("G9"), 127);
    CHECK_EQ (nameToNote ("G#9"), -1);
    CHECK_EQ (nameToNote ("Cb-1"), -1);
    CHECK_EQ (nameToNote ("60"), 60);
    CHECK_EQ (nameToNote ("127"), 127);
    CHECK_EQ (nameToNote ("128"), -1);
    CHECK_EQ (nameToNote ("H4"), -1);
    CHECK_EQ (nameToNote ("C"), -1);
    CHECK_EQ (nameToNote ("C#"), -1);
    CHECK_EQ (nameToNote (""), -1);
    CHECK_EQ (nameToNote ("C4x"), -1);

    for (int n = 0; n <= 127; ++n)
        CHECK_EQ (nameToNote (noteToName (n)), n);
}

static void testXml()
{
    MapDocument doc;
    doc.octaves = -2;
    doc.semitones = 7;
    doc.mappings = { { 60, 63 }, { 36, 38 }, { 127, 0 } };

    const auto text = toXml (doc)->toString();
    std::cout << "Example export:\n" << text << "\n";

    juce::String error;
    auto back = fromXmlString (text, error);
    CHECK (back.has_value());
    if (back)
    {
        CHECK_EQ (back->octaves, -2);
        CHECK_EQ (back->semitones, 7);
        CHECK (back->mappings == doc.mappings);
    }

    // Hand-written file, numbers + flats, no transpose element
    auto hand = fromXmlString ("<midi_mapping><map from='Db2' to='40'/></midi_mapping>", error);
    CHECK ((hand.has_value() && hand->mappings.size() == 1 && hand->mappings[0] == Mapping { 37, 40 } && hand->octaves == 0));

    CHECK (! fromXmlString ("<midi_mapping><map from='X1' to='C4'/></midi_mapping>", error).has_value());
    CHECK (error.contains ("mapping #1"));
    CHECK (! fromXmlString ("<something/>", error).has_value());
    CHECK (! fromXmlString ("not xml", error).has_value());

    // Out of range shifts are clamped
    auto clamped = fromXmlString ("<midi_mapping><transpose octaves='9' semitones='-40'/></midi_mapping>", error);
    CHECK (clamped && clamped->octaves == 5 && clamped->semitones == -12);
}

//==============================================================================
struct Event { bool on; int ch, note, vel; };

static std::vector<Event> run (juce::AudioProcessor& p, const juce::MidiBuffer& in)
{
    juce::AudioBuffer<float> audio (juce::jmax (p.getTotalNumInputChannels(), p.getTotalNumOutputChannels()), 64);
    juce::MidiBuffer midi (in);
    p.processBlock (audio, midi);

    std::vector<Event> out;
    for (const auto meta : midi)
    {
        const auto m = meta.getMessage();
        if (m.isNoteOnOrOff())
            out.push_back ({ m.isNoteOn(), m.getChannel(), m.getNoteNumber(), m.getVelocity() });
    }
    return out;
}

static juce::MidiBuffer notes (std::initializer_list<Event> events)
{
    juce::MidiBuffer b;
    int pos = 0;
    for (auto& e : events)
        b.addEvent (e.on ? juce::MidiMessage::noteOn (e.ch, e.note, (juce::uint8) e.vel)
                         : juce::MidiMessage::noteOff (e.ch, e.note, (juce::uint8) e.vel), pos++);
    return b;
}

static void setInt (juce::AudioProcessor& p, int index, int value, int lo, int hi)
{
    p.getParameters()[index]->setValueNotifyingHost ((float) (value - lo) / (float) (hi - lo));
}

static void testProcessor()
{
    MidiMappingProcessor p;
    p.prepareToPlay (48000.0, 64);

    // Pass-through with no mapping
    auto out = run (p, notes ({ { true, 1, 60, 100 }, { false, 1, 60, 0 } }));
    CHECK (out.size() == 2 && out[0].note == 60 && out[0].on && out[0].vel == 100 && ! out[1].on);

    // Mapping
    p.setMappings ({ { 60, 63 }, { 60, 70 } /* duplicate, ignored */, { 62, 50 } }, false);
    out = run (p, notes ({ { true, 2, 60, 90 }, { true, 2, 62, 80 }, { true, 2, 64, 70 } }));
    CHECK (out.size() == 3 && out[0].note == 63 && out[0].ch == 2 && out[1].note == 50 && out[2].note == 64);

    // Change shift while notes held: note-offs must follow their note-ons
    setInt (p, 0, 1, -5, 5);     // +1 octave
    setInt (p, 1, -2, -12, 12);  // -2 semitones
    out = run (p, notes ({ { false, 2, 60, 0 }, { false, 2, 62, 0 }, { false, 2, 64, 0 } }));
    CHECK (out.size() == 3 && out[0].note == 63 && out[1].note == 50 && out[2].note == 64);

    // Map first, then shift: 60 -> 63 -> 63 + 12 - 2 = 73
    out = run (p, notes ({ { true, 1, 60, 100 }, { false, 1, 60, 0 } }));
    CHECK (out.size() == 2 && out[0].note == 73 && out[1].note == 73);

    // Out of range notes are dropped (both on and off)
    setInt (p, 0, 5, -5, 5);
    out = run (p, notes ({ { true, 1, 120, 100 } }));
    CHECK (out.empty());
    setInt (p, 0, 0, -5, 5);
    out = run (p, notes ({ { false, 1, 120, 0 } }));
    CHECK (out.empty());

    // Mapping changed while note held
    setInt (p, 1, 0, -12, 12);
    run (p, notes ({ { true, 1, 62, 100 } }));             // -> 50
    p.setMappings ({}, false);
    out = run (p, notes ({ { false, 1, 62, 0 } }));
    CHECK (out.size() == 1 && out[0].note == 50);

    // State round trip
    p.setMappings ({ { 36, 38 } }, false);
    setInt (p, 0, -3, -5, 5);
    juce::MemoryBlock state;
    p.getStateInformation (state);

    MidiMappingProcessor q;
    q.setStateInformation (state.getData(), (int) state.getSize());
    CHECK (q.getMappings() == p.getMappings());
    CHECK_EQ (q.getDocument().octaves, -3);
}

//==============================================================================
static void testVst3 (const juce::File& pngOut)
{
    const juce::String path (MIDI_MAPPING_VST3_PATH);
    std::cout << "Loading " << path << "\n";

    juce::VST3PluginFormat format;
    juce::OwnedArray<juce::PluginDescription> types;
    format.findAllTypesForFile (types, path);
    CHECK_EQ (types.size(), 1);
    if (types.isEmpty())
        return;

    const auto& desc = *types[0];
    std::cout << "  name=" << desc.name << " category=" << desc.category << " manufacturer=" << desc.manufacturerName
              << " ins=" << desc.numInputChannels << " outs=" << desc.numOutputChannels
              << " isInstrument=" << (int) desc.isInstrument << "\n";
    CHECK_EQ (desc.name, juce::String ("midi_mapping"));

    juce::String error;
    auto instance = format.createInstanceFromDescription (desc, 48000.0, 64, error);
    CHECK (instance != nullptr);
    if (instance == nullptr)
    {
        std::cerr << "  error: " << error << "\n";
        return;
    }

    CHECK (instance->acceptsMidi());
    CHECK (instance->producesMidi());
    std::cout << "  params:";
    for (auto* prm : instance->getParameters())
        if (! prm->getName (40).startsWith ("MIDI CC"))
        std::cout << " [" << prm->getName (40) << " = " << prm->getCurrentValueAsText() << "]";
    std::cout << "\n";

    instance->prepareToPlay (48000.0, 64);
    auto out = run (*instance, notes ({ { true, 1, 60, 100 }, { false, 1, 60, 0 } }));
    CHECK (out.size() == 2 && out[0].note == 60);

    // Octave param: +2 -> 84
    auto params = instance->getParameters();
    CHECK (params.size() >= 2);
    if (params.size() >= 2)
    {
        params[0]->setValueNotifyingHost (7.0f / 10.0f);
        out = run (*instance, notes ({ { true, 1, 60, 100 }, { false, 1, 60, 0 } }));
        CHECK (out.size() == 2 && out[0].note == 84 && out[1].note == 84);
        std::cout << "  octave=" << params[0]->getCurrentValueAsText() << ": C4 -> " << noteToName (out.empty() ? -1 : out[0].note) << "\n";
    }

    // State save/restore through the VST3 wrapper
    juce::MemoryBlock state;
    instance->getStateInformation (state);
    CHECK (state.getSize() > 0);
    instance->setStateInformation (state.getData(), (int) state.getSize());

    // Editor
    std::unique_ptr<juce::AudioProcessorEditor> editor (instance->createEditorAndMakeActive());
    CHECK (editor != nullptr);
    if (editor != nullptr)
        std::cout << "  editor size " << editor->getWidth() << "x" << editor->getHeight() << "\n";
    editor.reset();
    instance->releaseResources();

    // Render the editor of a direct instance with some mappings (for visual review)
    if (pngOut != juce::File())
    {
        MidiMappingProcessor p;
        p.setMappings ({ { 36, 38 }, { 37, 42 }, { 60, 63 }, { 37, 49 }, { 72, 84 } }, false);
        setInt (p, 0, -1, -5, 5);
        setInt (p, 1, 3, -12, 12);
        std::unique_ptr<juce::AudioProcessorEditor> ed (p.createEditor());
        auto img = ed->createComponentSnapshot (ed->getLocalBounds(), true, 2.0f);
        pngOut.deleteFile();
        juce::FileOutputStream os (pngOut);
        juce::PNGImageFormat().writeImageToStream (img, os);
        std::cout << "Editor snapshot written to " << pngOut.getFullPathName() << "\n";
    }
}

//==============================================================================
// Drives the real editor: Export... -> Save, change mappings, Import... -> Open.
template <typename T>
static T* findChild (juce::Component& root, std::function<bool (T&)> pred)
{
    for (auto* c : root.getChildren())
    {
        if (auto* t = dynamic_cast<T*> (c); t != nullptr && c->isShowing() && pred (*t))
            return t;
        if (auto* found = findChild<T> (*c, pred))
            return found;
    }
    return nullptr;
}

static juce::TextButton* button (juce::Component& root, const juce::String& text)
{
    return findChild<juce::TextButton> (root, [&] (juce::TextButton& b) { return b.getButtonText() == text; });
}

static void pump (int ms = 300)
{
    juce::MessageManager::getInstance()->runDispatchLoopUntil (ms);
}

static void snapshot (juce::Component& c, const juce::File& out)
{
    auto img = c.createComponentSnapshot (c.getLocalBounds(), true, 2.0f);
    out.deleteFile();
    juce::FileOutputStream os (out);
    juce::PNGImageFormat().writeImageToStream (img, os);
}

static void testFileDialogs (const juce::File& pngDir)
{
    const auto dir = juce::File::createTempFile ("midi_mapping_test");
    dir.createDirectory();
    const auto file = dir.getChildFile ("test_map.xml");

    MidiMappingProcessor p;
    p.setMappings ({ { 36, 38 }, { 60, 63 } }, false);
    p.lastFileLocation = file;
    std::unique_ptr<juce::AudioProcessorEditor> ed (p.createEditor());

    // On screen so the components are "showing" (needed for real clicks)
    ed->addToDesktop (juce::ComponentPeer::windowHasTitleBar);
    ed->setVisible (true);
    pump();

    auto* exportButton = button (*ed, "Export...");
    CHECK (exportButton != nullptr);
    if (exportButton == nullptr) return;
    exportButton->triggerClick();
    pump();

    auto* dialog = findChild<juce::FileChooserDialogBox> (*ed, [] (auto&) { return true; });
    CHECK (dialog != nullptr);   // dialog opened inside the editor
    if (dialog == nullptr) return;
    if (pngDir != juce::File())
        snapshot (*ed, pngDir.getChildFile ("export_dialog.png"));

    auto* save = button (*dialog, "Save");
    CHECK (save != nullptr);
    if (save == nullptr) return;
    save->triggerClick();
    pump();

    CHECK (file.existsAsFile());
    std::cout << "Exported via dialog:\n" << file.loadFileAsString() << "\n";
    CHECK (findChild<juce::FileChooserDialogBox> (*ed, [] (auto&) { return true; }) == nullptr);

    // Change state, then import it back
    p.setMappings ({ { 1, 2 } }, true);
    setInt (p, 0, 4, -5, 5);
    pump();

    // Import through the dialog; returns false if something was missing
    auto importFile = [&] (const juce::String& choice, const juce::String& png) -> bool
    {
        button (*ed, "Import...")->triggerClick();
        pump();
        auto* dlg = findChild<juce::FileChooserDialogBox> (*ed, [] (auto&) { return true; });
        CHECK (dlg != nullptr);
        if (dlg == nullptr) return false;
        if (auto* browser = findChild<juce::FileBrowserComponent> (*dlg, [] (auto&) { return true; }))
            browser->setFileName (file.getFileName());
        auto* open = button (*dlg, "Open");
        CHECK (open != nullptr);
        if (open == nullptr) return false;
        open->triggerClick();
        pump();

        auto* alert = findChild<juce::AlertWindow> (*ed, [] (auto&) { return true; });

        if (choice.isEmpty())
        {
            CHECK (alert == nullptr);   // nothing to lose -> no question asked
            return true;
        }

        CHECK (alert != nullptr);       // prompt shown inside the editor
        if (alert == nullptr) return false;
        CHECK (! alert->isOnDesktop());
        if (png.isNotEmpty() && pngDir != juce::File())
            snapshot (*ed, pngDir.getChildFile (png));
        auto* b = button (*alert, choice);
        CHECK (b != nullptr);
        if (b == nullptr) return false;
        b->triggerClick();
        pump();
        CHECK (findChild<juce::AlertWindow> (*ed, [] (auto&) { return true; }) == nullptr);
        return true;
    };

    const std::vector<Mapping> fileMappings { { 36, 38 }, { 60, 63 } };

    // Cancel: nothing changes
    if (! importFile ("Cancel", {})) return;
    CHECK ((p.getMappings() == std::vector<Mapping> { { 1, 2 } }));
    CHECK_EQ (p.getDocument().octaves, 4);

    // Add: appended, current shift kept
    if (! importFile ("Add", "import_prompt.png")) return;
    CHECK ((p.getMappings() == std::vector<Mapping> { { 1, 2 }, { 36, 38 }, { 60, 63 } }));
    CHECK_EQ (p.getDocument().octaves, 4);

    // Add again: clashes are kept (and highlighted); first occurrence still wins
    if (! importFile ("Add", {})) return;
    CHECK_EQ ((int) p.getMappings().size(), 5);
    if (pngDir != juce::File())
        snapshot (*ed, pngDir.getChildFile ("after_add.png"));

    // Replace: file contents including its shift
    if (! importFile ("Replace", {})) return;
    CHECK (p.getMappings() == fileMappings);
    CHECK_EQ (p.getDocument().octaves, 0);

    // Empty plugin: imports straight away without asking
    p.setMappings ({}, true);
    pump();
    if (! importFile ({}, {})) return;
    CHECK (p.getMappings() == fileMappings);

    ed->removeFromDesktop();
    ed.reset();
    dir.deleteRecursively();
}

int main (int argc, char** argv)
{
    juce::ScopedJuceInitialiser_GUI init;

    testNoteNames();
    testXml();
    testProcessor();
    testVst3 (argc > 1 ? juce::File (juce::String (argv[1])) : juce::File());
    testFileDialogs (argc > 1 ? juce::File (juce::String (argv[1])).getParentDirectory() : juce::File());

    std::cout << (failures == 0 ? "ALL TESTS PASSED" : juce::String (failures) + " FAILURE(S)") << "\n";
    return failures == 0 ? 0 : 1;
}
