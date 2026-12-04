# Scrapyard — VST3 drum instrument

A port of the **Scrapyard Beat Rack** web page to a C++/JUCE **VST3 instrument** for Ableton Live 12 (or any VST3 host).

- 8 pads with 24 synthesized sounds (metal, concrete, stone, kicks, snares, hats) built from modal resonators
- A voice granulator that chops a recording you load into grains
- A 16-step pattern with Dice, Mutate and three grooves (Scrapyard, Drum & Bass, Half-time)
- A master bus: drive, rust (ring mod and decimation), reverb (feedback delay network), EQ and a look-ahead limiter
- **Locked to the DAW's tempo** (see below)

![Editor](screenshot.png)

## Using it in Live 12

1. Drag **Scrapyard** from *Plug-Ins → VST3* onto a MIDI track.
2. Press play in Live. The built-in pattern plays in time with Live.
3. Play or program MIDI notes to hit pads directly:

| Note (Live naming) | MIDI # | Plays |
|---|---|---|
| C1 – G1 | 36 – 43 | pads 1 – 8 |
| G#1 | 44 | voice grain burst |

To use only MIDI clips, press **Clear grid**. The pads still respond to notes.

### Tempo sync
- **Live playing:** every audio block, the sequencer reads Live's tempo and song position. The pattern stays on Live's 16th-note grid and follows tempo changes and automation, loop braces, and jumps in the arrangement. When you start mid-bar it picks up on the correct step. The host test measured every hit within 3 samples (under 0.1 ms) of the grid at 87.5, 120, 128, 140 and 174 BPM.
- **Live stopped:** with **Run** on, the pattern keeps playing at Live's current tempo, which is useful for auditioning. With Run off, it's silent until you press play or send notes.
- One pattern is 16 sixteenth notes, which is one bar of 4/4.

### State
Your pattern, the sounds on each pad, all knob settings and the path of the loaded voice file are saved with your Live set. All 38 controls can be automated and mapped to MIDI in Live.

## Building

You need **CMake 3.22+** and a compiler:
- **macOS:** Xcode, or the Command Line Tools
- **Windows:** Visual Studio 2022 with the *Desktop development with C++* workload

JUCE 8.0.9 is downloaded automatically during configuration. If you put a JUCE checkout in `./JUCE`, the build uses that instead.

```bash
cmake -B build -DCMAKE_BUILD_TYPE=Release
```

```bash
cmake --build build --config Release
```

The plug-in is copied to the standard VST3 folder automatically:
- macOS: `~/Library/Audio/Plug-Ins/VST3/Scrapyard.vst3`
- Windows: `C:\Program Files\Common Files\VST3\Scrapyard.vst3` (run the build from an Administrator terminal, or configure with `-DSCRAPYARD_COPY_AFTER_BUILD=OFF` and copy it yourself from `build/Scrapyard_artefacts/Release/VST3/`)

For a Mac universal binary (Apple Silicon and Intel), add `-DCMAKE_OSX_ARCHITECTURES="arm64;x86_64"` to the configure command.

In Live: **Settings → Plug-Ins → Use VST3 Plug-In System Folders: On**, then **Rescan**.

### Building without a compiler: GitHub Actions
Push this folder to a GitHub repository. The workflow in `.github/workflows/build.yml` builds the macOS (universal) and Windows VST3s on every push. Download them from the run's **Artifacts**.

The macOS build is ad-hoc signed, not notarized. If macOS blocks it, run this once:

```bash
xattr -dr com.apple.quarantine ~/Library/Audio/Plug-Ins/VST3/Scrapyard.vst3
```

## Code layout

The DSP core is plain C++17 with **no JUCE dependency**. Each module does one job and can be tested on its own.

```
Source/
  dsp/                      pure C++, no JUCE
    Random.h                lock-free RNG for the audio thread
    Materials.h/.cpp        the 24 sound recipes, factory kits, pad panning
    ModalPadVoice.h/.cpp    one pad: 6 resonators + noise/click exciter + crackle + grain AM + sine thump
    Granulator.h/.cpp       24-grain voice granulator (Hermite interpolation, Hann window)
    Pattern.h/.cpp          16-step pattern (lock-free atomics), dice / mutate with groove bias tables
    Babble.h/.cpp           synthetic placeholder voice
    ScrapyardEngine.h/.cpp  wires it together: sequencer, pads, granulator, master bus
    effects/                one module per file
      Drive.h  Rust.h  FdnReverb.h  DcBlocker.h  Shelf.h  Limiter.h  DelayLine.h
  plugin/                   JUCE wrapper
    Parameters.h            all automatable parameters (APVTS layout)
    PluginProcessor.h/.cpp  MIDI, host tempo sync, sample-accurate triggering, voice loading, state
  ui/                       JUCE editor
    ScrapLookAndFeel.h      steel and safety-orange look
    Components.h            PadButton, StepGrid, WaveformView (drop files here), Knob
    PluginEditor.h/.cpp     layout
tests/
  EngineRenderTest.cpp      headless DSP test; writes a WAV
  HostTest.cpp              loads the built .vst3 like a DAW: MIDI, tempo sync, state, editor
  EditorSnapshot.cpp        renders the editor to a PNG
```

To add a sound, add a row to `Materials.cpp`. To add an effect, write a class with `process(l, r, amount)` in `effects/` and call it in `ScrapyardEngine::renderSample`.

### Tests

```bash
ctest --test-dir build -C Release
```

To build the VST3 host test and the editor snapshot tool too, configure with `-DSCRAPYARD_BUILD_HOST_TEST=ON`. Then run the host test against the built plug-in:

```bash
build/scrapyard_host_test_artefacts/Release/scrapyard_host_test build/Scrapyard_artefacts/Release/VST3/Scrapyard.vst3
```

## Notes
- Live microphone recording from the web page isn't included: instruments in Live have no audio input. Record into an audio clip, export it, then use **Load voice file** or drag the file onto the waveform. WAV, AIFF, FLAC, MP3 and OGG load on every platform; M4A loads on macOS. The first 20 s are used.
- JUCE is licensed under AGPLv3 or a commercial JUCE licence. Building for your own use is fine. If you distribute the plug-in, check JUCE's licence terms.
