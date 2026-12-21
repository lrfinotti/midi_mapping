# midi_mapping

A small VST3 MIDI effect for Linux (tested with Ardour) that remaps and transposes
MIDI notes on a MIDI track.

- **Octave** (-5 … +5) and **Semitone** (-12 … +12) shift drop-downs (both
  automatable host parameters). They sit at the bottom because the shift is
  applied after the mappings.
- **+ Add mapping** adds a row that sends one note to another. Each note can be
  picked with drop-downs (note name + octave) or typed directly: `D#6`, `Eb3`,
  `c4` or a MIDI number such as `63`.
- **Export…** / **Import…** save and load the map as a small human-readable XML file.
  If the plugin already has mappings or a shift, Import asks whether to
  **Replace** them with the file, including its shift, or **Add** the file's
  mappings to the current ones, keeping the current shift. Source notes that
  clash after adding are highlighted for you to resolve.
- The map and shift values are also saved with your Ardour session.

## How notes are processed

1. The incoming note is looked up in the mapping list. If it has no mapping, it
   passes through as it is.
2. The octave and semitone shift is added to the result.
3. If the final note falls outside 0–127, it is dropped.

Notes are named with **C4 = MIDI note 60**, so the range is C-1 (0) to G9 (127).
If two rows use the same source note, only the first one counts; the later row is
highlighted in red. Note-offs always match the note-on they belong to, so changing
the map or the shift while you hold notes does not leave notes stuck. All other
MIDI messages (CC, pitch bend, program change, …) pass through unchanged.

## File format

```xml
<?xml version="1.0" encoding="UTF-8"?>
<midi_mapping version="1">
  <transpose octaves="0" semitones="0"/>
  <map from="C2" to="D2"/>
  <map from="C#2" to="F#2"/>
</midi_mapping>
```

Exported files use sharp note names. When importing, flats (`Eb3`) and plain MIDI
numbers (`from="60"`) work too. `<transpose>` is optional. See
[examples/drum_remap.xml](examples/drum_remap.xml).

## Binary release

A prebuilt x86_64 binary built on Debian Sid (it needs glibc ≥ 2.43, libfreetype6
and libfontconfig1) is attached to each
[GitHub release](https://github.com/lrfinotti/midi_mapping/releases). Unpack it and
copy `midi_mapping.vst3` to `~/.vst3/`.

## Building

Requirements: CMake ≥ 3.22, a C++20 compiler, Ninja (optional) and the X11,
freetype and fontconfig development headers. On Debian/Ubuntu:

```bash
sudo apt install build-essential cmake ninja-build libx11-dev libxext-dev libfreetype-dev libfontconfig-dev
```

These X11 headers are optional. When they are installed, JUCE enables extra
features such as multi-monitor and HiDPI detection and cursor themes:

```bash
sudo apt install libxrandr-dev libxinerama-dev libxcursor-dev libxrender-dev libxcomposite-dev libxi-dev
```

Clone the repository with its submodule (JUCE) and build:

```bash
git clone --recursive https://github.com/lrfinotti/midi_mapping.git
cd midi_mapping
cmake -B build -G Ninja -DCMAKE_BUILD_TYPE=Release
cmake --build build
```

Install it to `~/.vst3`, where Ardour looks for VST3 plugins:

```bash
cmake --install build
```

In Ardour, open *Window → Plugin Manager*, run a rescan if needed, and add
**midi_mapping** to a MIDI track before the instrument.

The JUCE GUI toolkit is linked statically, and by default so are libstdc++ and
libgcc (`-DMIDI_MAPPING_STATIC_RUNTIME=OFF` turns that off). At run time the
plugin needs only libc, freetype and fontconfig, which Ardour itself already uses.

### Tests

`midi_mapping_tests` is built along with the plugin. It is a headless host that
runs unit tests, loads the built `.vst3` and sends MIDI through it. Give it a path
and it also renders the editor to a PNG:

```bash
./build/midi_mapping_tests_artefacts/Release/midi_mapping_tests editor.png
```

## License

midi_mapping is built on [JUCE](https://juce.com), whose open-source license is
the AGPLv3, so this plugin is released under the **GNU AGPLv3** as well (see
[LICENSE](LICENSE)). Distributing a closed-source version would require a
commercial JUCE license.
