# Piano Scrape VST3

The bass strings of a piano frame, scraped with a coin: the raw material for groaning, wheezing machinery. Draw the coin along a string for a groan that follows the speed of your hand, or across the strings to set them ringing. No recordings are used: every sound is calculated.

![The open piano](manual/images/window.jpg)

**[The manual (PDF)](manual/Piano%20Scrape%20Manual.pdf)**

An early version. The plan is `IMPLEMENTATION_PLAN.md`.

- **Hold the left button and draw.** The coin stays in its string's groove until you are well over towards the next. The wheel presses harder.
- **Tape speed** makes the scrape sound taped and slowed, while you play it. **Tape, Tone, Echo and Plate** are switches; all off, with Tape speed at 0, is the raw scrape.

- **Strokes:** the last one is kept. Drag its picture on to a number to keep it for good, in the song. Keys play the chosen stroke, each on its own string from A at note 21 up to E at note 40; other octaves fold on to these. **Vary** makes each repeat a little different.
- **Turn over** plays strokes backwards. **Drag as WAV** takes the chosen stroke to a folder or a track; files are kept in Documents, Piano Scrape.
- **Automation:** Coin Down, Coin String and Coin Place record your hand in the song.

## Code
- `dsp/` the strings and treatments, plain C++17, no JUCE · `plugin/` JUCE 9 plugin and window
- `art/` the Blender script for the window's pictures. Blender is needed only to change them: `blender -b --factory-startup -P art/board.py -- build/art`, then `python art/pack.py build/art` (needs Pillow)
- `manual/` the manual: `python manual/build.py` makes the PDF from `manual.html` (needs Pillow, pypdf, and Chrome or Edge)
- `release/` `Make release.bat` builds, tests, packs and uploads a draft release; with `-NoUpload` it stops at the zip
- `trial/` the first sketches of the sound, in Python; `compare.py` measures the engine against them. They need two recordings that are not in git
- `tests/` engine, plugin and VST3 host tests; `trial` plays the approved strokes to WAV files

## Building
Visual Studio 2022 C++ tools with CMake. The first build downloads JUCE 9.0.7, unless `-DFETCHCONTENT_SOURCE_DIR_JUCE=` names a copy.

    cmake -S . -B build/full -G "Visual Studio 17 2022" -A x64
    cmake --build build/full --config Release --parallel
    sh tests/check.sh

The last needs pluginval in `tools/pluginval`, which is not in git. The plugin and a program that runs alone are in `build/full/PianoScrape_artefacts/Release`.
