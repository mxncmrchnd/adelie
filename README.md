# Adelie

A small subtractive synth, by Maxence Marchand, 2026.

![Version](https://img.shields.io/badge/version-1.0.0-808080?style=flat-square)
![License](https://img.shields.io/badge/license-GPL%20v3-808080?style=flat-square)
![Language](https://img.shields.io/badge/language-C%2B%2B-808080?style=flat-square)
![Downloads](https://img.shields.io/github/downloads/mxncmrchnd/adelie/total?style=flat-square&color=808080)
![Repo Size](https://img.shields.io/github/repo-size/mxncmrchnd/adelie?style=flat-square&color=808080)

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

Download if from the [latest Windows release](https://github.com/mxncmrchnd/adelie/releases/download/v1.0.0/adelie_1_0_0_win.zip) or the [latest Linux release](https://github.com/mxncmrchnd/adelie/releases/download/v1.0.0/adelie_1_0_0_linux.zip), and drop the `Adelie.vst3` folder to your location of choice.

### Build from source

```bash
git clone https://github.com/mxncmrchnd/adelie.git
cd adelie
cmake -B build
cmake --build build --config Release
```

Built plugin will be found in `adelie/build/Adelie_artefacts/Release`.

## Requirements

- A VST3-compatible DAW (FL Studio, Ableton, Reaper, etc.)

## Features

- Three oscillators, 5 wave types (sine, saw, triangle, square, white noise)
- Per oscillator detune
- ADSR envelope
- Amplitude and frequency modulation LFOs
- Highpass and lowpass filters
- Polyphonic and monophonic modes, with portamento for monophonic

![screenshot](./screenshot.png)

## Demo project

*work in progress*

## Dependencies

- [JUCE 8](https://juce.com/)
- [Visual Studio Build Tools with Desktop development with C++](https://visualstudio.microsoft.com/visual-cpp-build-tools)
- CMake 3.22+

## License

Adelie is licensed under the [GPL v3](./LICENSE) license, in compliance with the JUCE open source license.

This project uses the Inter typeface by Rasmus Andersson. Inter is an open-source font licensed under the SIL Open Font License 1.1 (see [assets/fonts/OFL.txt](./assets/fonts/OFL.txt)).