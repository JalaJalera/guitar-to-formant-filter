# Guitar Formant 0.2.0

JUCE 8 VST3 audio effect with MIDI output. Play one clean note at a time.

## Routing

1. Insert on a mono or stereo guitar track. Stereo is averaged for analysis.
2. Select the effect's MIDI output as the input of an instrument track in a host that supports MIDI from effects. Events use channel 1. Gate sets the RMS threshold for pitch tracking only.
3. For envelope transfer, send a separate sustained broadband sound to the Carrier sidechain and set Wet to 100%. Avoid feedback loops. With the sidechain disabled the guitar filters itself. At 0% Wet you hear dry guitar and still get MIDI.
4. Start with low monitoring volume and adjust Wet gain. Strong inputs can clip. An enabled but silent sidechain gives a silent wet signal.

## Build locally

Use CMake 3.22+, Git and a C++17 compiler. On Arch Linux install base-devel, git, cmake, alsa-lib, freetype2, fontconfig, libx11, libxext, libxrandr, libxinerama and libxcursor. CMake fetches JUCE 8.0.6. For an existing checkout add -DFETCHCONTENT_SOURCE_DIR_JUCE=/absolute/path/to/JUCE to configure.

```sh
cmake -S . -B build -DCMAKE_BUILD_TYPE=Release
cmake --build build --config Release --parallel 3
ctest --test-dir build -C Release --output-on-failure
```

On Linux copy the complete bundle and rescan plug-ins in the host.

```sh
mkdir -p ~/.vst3
cp -R "build/GuitarFormant_artefacts/Release/VST3/Guitar Formant.vst3" ~/.vst3/
```

For DSP tests alone configure with -DBUILD_PLUGIN=OFF.

## Design and limits

Engine.h tracks D2–E6 using a downsampled YIN difference curve every ~5 ms. Two consistent estimates trigger a note. Five misses release it. Velocity follows RMS. Synthetic transitions in Tests.cpp took 27–35 ms at 44.1, 48 and 96 kHz before host buffering. Real playing may differ. No chord separation, pitch bend or dedicated same-note pick detection.

A parallel bank of 24 logarithmically spaced bandpasses tracks rectified guitar amplitude (8 ms attack, 80 ms release). Matching carrier bands are weighted and summed. This coarse envelope retains dynamics and can emphasize individual harmonics. Filter analysis runs independently of MIDI.

Before live use check real guitar attacks, muting, bypass, MIDI routing, sidechain levels and parameter recall in your DAW.

## Cepstral smoothing (v0.2)

Enabled by default. Switch it off for the original band envelopes. At 100% wet, try a bright external carrier to hear the difference. Saved v0.1 presets lack the new parameters, so check the switch after loading.

The guitar passes through a Hann analysis window (2048 samples at 44.1/48 kHz, 4096 at 96 kHz) with a quarter-window hop. The real cepstrum comes from the log magnitude spectrum with a floor 60 dB below the frame peak. A symmetric low-quefrency lifter tapers over the final quarter of its passband. Transforming back and exponentiating gives a smooth magnitude curve. The 24 filter gains sample this curve, normalized to the strongest original band, with 8 ms smoothing. This preserves overall playing dynamics approximately. Gain may change between modes.

- Start at 2.5 ms. Decrease toward 0.5 ms for broader peaks or high notes.
- Increase toward 8 ms for finer detail and more audible harmonic structure.
- To suppress pitch structure, keep the cutoff below the fundamental period. At 440 Hz that period is about 2.27 ms.

At 48 kHz the analysis spans 42.7 ms and updates every 10.7 ms. The wet envelope responds later than the dry attack. There is no added audio delay line or change to MIDI detection. The FFT work runs in bursts on the audio thread. Check CPU headroom at small block sizes.

Tests compare the 1 kHz harmonic and 1.1 kHz gap of a synthetic 200 Hz comb at two cutoff settings and check that a broad 1 kHz peak survives. This measures the estimated envelope before carrier filtering.
