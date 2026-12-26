# Piano Scrape VST3

The bass strings of a piano frame, scraped with a coin: the raw material for groaning, wheezing machinery. Draw the coin along a string for a groan that follows the speed of your hand, or across the strings to set them ringing. No recordings are used: every sound is calculated.

An early version, for trying the feel. The plan is `IMPLEMENTATION_PLAN.md`.

- **Hold the left button and draw.** The coin stays in its string's groove until you are well over towards the next. The wheel presses harder.
- **Tape speed** makes the scrape sound taped and slowed, while you play it. **Tape, Tone, Echo and Plate** are switches; all off, with Tape speed at 0, is the raw scrape.

## Code
- `dsp/` the strings and treatments, plain C++17, no JUCE · `plugin/` JUCE 9 plugin and window
- `trial/` the first sketches of the sound, in Python; `compare.py` measures the engine against them. They need two recordings that are not in git
- `tests/` engine, plugin and VST3 host tests; `trial` plays the approved strokes to WAV files

## Building
Visual Studio 2022 C++ tools with CMake. The first build downloads JUCE 9.0.7, unless `-DFETCHCONTENT_SOURCE_DIR_JUCE=` names a copy.

    cmake -S . -B build/full -G "Visual Studio 17 2022" -A x64
    cmake --build build/full --config Release --parallel
    sh tests/check.sh

The last needs pluginval in `tools/pluginval`, which is not in git. The plugin and a program that runs alone are in `build/full/PianoScrape_artefacts/Release`.
