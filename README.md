<p align="center"><img src="docs/logo.png" width="130" alt="Meow Flipper logo"></p>

# Meow Flipper

Free and open source reverse reverb maker for Linux, Windows and macOS (VST3 and standalone app) by Studio 87. Drop a sound in, and the swell that builds up and lands exactly on it is ready to drag into your song.

<p align="center"><img src="docs/screenshot.png" width="900" alt="Meow Flipper window"><br><sub>The real plugin window.</sub></p>

**[Download the latest release](https://github.com/SpeakingColors/MeowFlipper/releases)** (test builds: measured, not yet tried in many DAWs). [Manual (PDF)](docs/MeowFlipper-manual.pdf)

## What it does
- Reverse reverb from a file you drop in or a sound captured from your track, up to 10 seconds.
- Free, or locked to your song: the swell starts exactly 1/8 to 4 bars before the hit.
- Reverbs: Hall, Plate, Room, Lexicat Hall, Shimmer. Echoes: Digital, Tape, Ping-pong, Analog. Color: Drive, Trans, Fuzz. Six effect orders.
- EQ with a big view, on both, the swell only or the hit only. Solo and compare per band.
- Pitch line over time, up to 3 octaves each way, without changing the timing.
- Drag the result out as a wav, or save it. Your sound is saved in your project.

## Install
One zip for all systems. Linux: open the `linux` folder and double click `MeowFlipper-Setup`. Windows: run the `.exe`. macOS: open the `.pkg`. Details, removing and the "unknown publisher" warning: `INSTALL.txt`. Works offline.

## Build
`cmake -S . -B build -DCMAKE_BUILD_TYPE=Release && cmake --build build` (JUCE is fetched by CMake). Playable mockup: `docs/mockups/MeowFlipper-mockup.html`. Tests: `engine_test` (sound) and `window_test` (the real window).

## Privacy and licence
No telemetry, no network, no data collected. AGPL-3.0-or-later; the logo is not included, see LOGO.txt. Fonts: Barlow Condensed and JetBrains Mono (OFL). Support: https://ko-fi.com/studio87
