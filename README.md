# Adelie

A small polyphonic subtractive synth, by Maxence Marchand, 2026.

![Version](https://img.shields.io/badge/version-2.1.0-f2d230?style=flat-square&labelColor=13171c)
![License](https://img.shields.io/badge/license-GPL%20v3-f2d230?style=flat-square&labelColor=13171c)
![Language](https://img.shields.io/badge/language-C%2B%2B17-f2d230?style=flat-square&labelColor=13171c)
![Formats](https://img.shields.io/badge/formats-VST3%20%7C%20AU%20%7C%20Standalone-f2d230?style=flat-square&labelColor=13171c)
![Platforms](https://img.shields.io/badge/platforms-Windows%20%7C%20macOS%20%7C%20Linux-f2d230?style=flat-square&labelColor=13171c)
![Downloads](https://img.shields.io/github/downloads/mxncmrchnd/adelie/total?style=flat-square&color=f2d230&labelColor=13171c)
![Repo Size](https://img.shields.io/github/repo-size/mxncmrchnd/adelie?style=flat-square&color=f2d230&labelColor=13171c)

![screenshot](./adelie2.png)

## Summary

- [Installation](#installation)
    - [Direct download](#direct-download)
    - [Build from source](#build-from-source)
- [Requirements](#requirements)
- [Features](#features)
- [Demo project](#demo-project)
- [Dependencies](#dependencies)
- [License](#license)

## Installation

### Direct download

Download the files from the [latest release](https://github.com/mxncmrchnd/adelie/releases/latest):

| File | Contents |
|---|---|
| [`Adelie-2.1.0-VST3.zip`](https://github.com/mxncmrchnd/adelie/releases/download/v2.1.0/Adelie-2.1.0-VST3.zip) | The VST3 plugin, one bundle for Windows, macOS and Linux |
| [`Adelie-2.1.0-macOS-AU.zip`](https://github.com/mxncmrchnd/adelie/releases/download/v2.1.0/Adelie-2.1.0-macOS-AU.zip) | The Audio Unit, for Logic Pro and GarageBand |
| `Adelie-2.1.0-Standalone-<platform>.zip` | The standalone app, for [Windows](https://github.com/mxncmrchnd/adelie/releases/download/v2.1.0/Adelie-2.1.0-Standalone-Windows.zip), [macOS](https://github.com/mxncmrchnd/adelie/releases/download/v2.1.0/Adelie-2.1.0-Standalone-macOS.zip) or [Linux](https://github.com/mxncmrchnd/adelie/releases/download/v2.1.0/Adelie-2.1.0-Standalone-Linux.zip) |

Unzip, then move the plugin to your plugin folder, and rescan plugins in your DAW:

| Platform | VST3 (`Adelie.vst3`) | AU (`Adelie.component`) |
|---|---|---|
| Windows | `C:\Program Files\Common Files\VST3` | |
| macOS | `/Library/Audio/Plug-Ins/VST3` | `/Library/Audio/Plug-Ins/Components` |
| Linux | `~/.vst3` | |

On macOS, the builds are not notarized, so Gatekeeper may refuse to open them. Remove the quarantine flag once, in a terminal:

```bash
xattr -dr com.apple.quarantine /Library/Audio/Plug-Ins/VST3/Adelie.vst3
```

(Same for `Adelie.component` or `Adelie.app`.)

### Build from source

```bash
git clone https://github.com/mxncmrchnd/adelie.git
cd adelie
cmake -B build -DCMAKE_BUILD_TYPE=Release
cmake --build build --config Release
```

JUCE is downloaded automatically. To use a local copy instead, add `-DJUCE_DIR=path/to/JUCE` to the first `cmake` command.

The built plugin and app are in `build/Adelie_artefacts/Release`.

## Requirements

- 64-bit Windows, macOS 10.13 or later (Apple Silicon and Intel), or 64-bit Linux
- A VST3 host (FL Studio, Ableton Live, Reaper, Bitwig...), an AU host on macOS (Logic Pro, GarageBand), or none with the standalone app

## Features

**Oscillators**
- 3 oscillators, each with 5 waveforms: sine, saw, triangle, pulse (with pulse width), white noise, anti-aliased
- Volume, octave, semitone, fine tuning and pan per oscillator
- Unison up to 8 voices, with detune and stereo spread
- Start phase: free, random or reset
- Hard sync, FM and ring modulation from oscillator 1 on oscillators 2 and 3

**Filters**
- High-pass then low-pass, per voice, each with cutoff, resonance, 12 or 24 dB slope and key tracking
- Frequency response display
- Filter drive

**Envelopes and modulation**
- Amp envelope (ADSR)
- Mod envelope, 2 LFOs (5 shapes, free or tempo-synced, retrigger), velocity, mod wheel and aftertouch as sources
- Modulation slots with a destination and an amount: pitch, oscillator volume, pulse width, FM, filter cutoffs, resonance, amp, pan

**Voicing**
- Polyphonic (up to 16 voices, voice stealing) or monophonic (note priority, legato or retrigger)
- Glide, in mono and poly
- Pitch bend range, velocity sensitivity
- Arpeggiator: up, down, up/down, random, as played; 1 to 4 octaves, synced rate, gate, latch

**Analog and quality**
- Drift: random wander of the oscillator pitch and the filter cutoffs
- Oversampling: off, 2x or 4x

**Effects**
- Distortion, chorus, phaser, delay (synced or free, ping-pong), reverb, 3-band EQ, compressor

**Presets and interface**
- 25 factory presets (basses, leads, arps, plucks, pads, chords, drums) and user presets
- Oscilloscope, on-screen keyboard
- Output soft clipper
- Dark and light themes
- Resizable window

## Demo project

*work in progress*

## Dependencies

- [JUCE 8](https://juce.com/) (downloaded by CMake)
- CMake 3.22+
- A C++17 compiler:
    - Windows: [Visual Studio](https://visualstudio.microsoft.com/) or the [Build Tools](https://visualstudio.microsoft.com/visual-cpp-build-tools), with "Desktop development with C++"
    - macOS: Xcode
    - Linux: GCC or Clang, plus the JUCE development packages:
      ```bash
      sudo apt install libasound2-dev libjack-jackd2-dev libfreetype6-dev libfontconfig1-dev \
        libx11-dev libxcomposite-dev libxcursor-dev libxext-dev libxinerama-dev \
        libxrandr-dev libxrender-dev libgl1-mesa-dev
      ```

## License

Adelie is licensed under the [GPL v3](./LICENSE) license, in compliance with the JUCE open source license.

This project uses the Inter typeface by Rasmus Andersson. Inter is an open-source font licensed under the SIL Open Font License 1.1 (see [assets/fonts/OFL.txt](./assets/fonts/OFL.txt)).
