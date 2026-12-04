# Black Cat

A tube saturator and a six band tube EQ in one free plugin, by Studio 87. VST3 for Windows, macOS and Linux, plus a standalone app.

![Black Cat](docs/screenshot.png)

- **Tube**: pentode and triode stages in series, optional parallel 12AX7 grit (Alt Tube A smooth, B aggressive), density, air, calibration, level matched.
- **EQ**: three tube boost bands, three clean cut bands, high-pass, low-pass, E-SAT tube colour, 1X or 2X range, series or parallel.
- **Either order**: drag any empty part of a module to the other side. Each module has an LED switch.
- **Channel modes**: Mono, Stereo, Mid/Side (Mid, Side and Bass Mono) and Dual Mono. Stereo Turbo widens with a mono safety verdict.
- **Smooth**: oversampled with anti-aliasing, click free knobs and switches, latency reported to the host.
- **Private**: no telemetry, no network calls, works fully offline.

It is an original design. It does not copy any other product's code, name, layout or presets.

## Install

Download the zip from the [latest release](../../releases/latest). It holds an installer per system, the PDF manual and `INSTALL.txt` with install and uninstall steps. The installers are not signed, so Windows and macOS show a warning; `INSTALL.txt` explains how to continue.

## Build from source

    cmake -S . -B build -DCMAKE_BUILD_TYPE=Release
    cmake --build build --parallel

JUCE 8.0.16 is fetched by CMake. DSP tests (no JUCE needed): `sh tests/run.sh`.

## Status

First release. The DSP is measured offline (aliasing, level match, latency, clicks, M/S, tests with sanitizers) but has not been tuned by ear on real material yet, and the installers are not yet tested on real Macs or in real Flatpak DAWs. See [ROADMAP.md](ROADMAP.md).

## Support

Free and open source, AGPL-3.0-or-later. If you like it you can say thanks at [ko-fi.com/studio87](https://ko-fi.com/studio87). Nothing is locked and nothing nags.
