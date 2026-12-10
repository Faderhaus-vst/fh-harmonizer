# FH Harmonizer

A harmonizer (VST3, Windows) by Faderhaus. Up to four extra voices sung in key: the plugin follows your pitch, finds
the scale note and stacks thirds, fourths, fifths, sixths or octaves on it (scale degrees in 7-note scales).

- **Key:** key and scale by hand, or **Sync** from FH Key Finder (FH Key Link).
- **Voices:** 1-4, each with interval, level and pan; **MIDI mode:** held MIDI notes become the harmony.
- **Choir:** humanize (pitch drift and timing spread per voice), formant keep (100 % = natural voice), width,
  lead voice on/off, harmony level, output.
- **Display:** piano roll with your voice and all harmony voices, scale notes highlighted.
- **Presets:** Pop Thirds, Octave Doubler, Gospel Choir, Wide Choir, Dark Fifths, MIDI Chords.
- Latency 25 ms (reported to the host). English by default, German in Faderhaus; light and dark; scalable window.

## Routing in FL Studio

Put the plugin on the vocal mixer track. To play the internal synth, add a **MIDI Out** channel in the Channel Rack,
set its port to the one shown in the plugin's wrapper (Settings → MIDI input port) and write notes in its piano roll.
For the sidechain: route the instrument's mixer track to the vocal track with **Sidechain to this track**, then pick
it as input 2 in the wrapper's Processing tab (or in the plugin's sidechain input).

## Build

```
cmake -S . -B build -A x64
cmake --build build --config Release
build\PbHarmonizerTest_artefacts\Release\PbHarmonizerTest.exe
```

`kit/` and `design/` are copies of the shared plugin kit and design system.
