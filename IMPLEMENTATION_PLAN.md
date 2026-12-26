# Piano Scrape VST3: implementation plan

**Status:** approved by Stephen, 2026-12-25, and all seven steps were built as version 0.3.0; 0.4.0 adds Help (the PDF, inside the plugin) and About, with the dedication and quote that Stephen gave. "Works very well" in Cubase. Its groans are in the Studio's take-off. It is on GitHub as a private repository, SJHOne/Piano-Scrape, with a draft release v0.4.0 that Stephen publishes.
**Idea and measurements:** `E:\Claude\Ideas\piano-scrape-vst3.md`

## Aim
One function: scrape the bass strings of a piano frame with the mouse, and get a sound ready for the Radiophonic Studio's tape machines. A full TARDIS effect is the Studio's job, not this plugin's.

Stephen on the trials, 2026-12-25: 3 (softer groans) "very accurate"; 4 (softest, tape pushed hard) "very useful too"; 5 (five strings, then across) "very good as well, although moving away from the traditional TARDIS sound". Wants all of them, chosen by the way the strings are scraped.

## The way you scrape chooses the sound
| Gesture | Sound | Trial |
|---|---|---|
| Along one low string, gently | The groan: a tone that rises and falls with the hand | 3 |
| The same, pressing hard | Darker and thicker: more grit, tape pushed hard | 4 |
| Along another string | The same stroke, higher and thinner as the strings go up | 5, first part |
| Across the strings | Each one plucked in turn, the scrape carrying on over the next | 5, last part |

- **Speed** sets the loudness and the pitch of the moving tone. **Place** on the string sets which notes ring. **Turning back** makes a new swell.
- **Pressing** with a mouse: turn the wheel while dragging, or set the Press knob. A pen's own pressure is used if it reports one.
- These run into one another. There is no switch between them.

## Controls
- **Scrape:** Press, Edge (coin or key: blunt or sharp), Damping (a hand resting on the strings).
- **Treatment,** each with its own switch: Tape speed (0 to -24 semitones), Tape (saturation), Tone (low, high), Echo, Plate. Then Output. All off is the raw scrape.
- **Presets:** Raw scrape, Groan (3), Groan pushed hard (4), Across the strings (5), and a few of our own.
- **Last stroke:** Play again, Turn over, and **Drag as WAV** to the Studio's window, a folder or a music program.

## Keys and automation
- A key repeats the last stroke, or a stored one, on the string of that note. Harder keys press harder. So parts can be played and exported.
- Eight stroke stores, saved with the song. One is filled by dragging.
- Coin position, contact and pressure are also parameters, so a live drag can be recorded as automation. *To be tried in Cubase.*

## Engine
As the trial, in plain C++17 without JUCE:

    hand -> smoothed path -> turns of copper crossed -> clicks + friction noise -> the string's notes + ringing bands -> tape -> tone -> echo + plate

- **Slowed while you play.** A real tape cannot be slowed as it is recorded. But a slowed scrape is the same as scraping a bigger, lower instrument, so with Tape speed down the model itself is scaled. The groan is heard under the hand, at once.
- **Turn over** needs a finished stroke, so it works on the last or stored stroke only.
- **Strings:** about 20 wound bass strings. Lower ones are longer, with thicker copper. Each is a mistuned pair, damped as in trial 3. Only strings that sound are calculated.
- **Hand path:** positions arrive unevenly, so the path is smoothed over some 20 ms. That delay is the price of no steps in the sound.
- **Repeatable:** a stored stroke gives the same sound every time, whatever the block size, unless Vary is turned up.
- The fixed tone curves of trials 3 and 4 become part of the string and tape models, fitted once and left alone.

## Window
- The board fills it: iron frame, bridge, tuning pins, copper-wound strings, a coin that follows the mouse. Controls in a strip below, meter and last stroke beside them.
- Blender renders as for the 1022 and the Oramics bench: one still board, one coin, moving parts as sheets. Strings blur by drawing, not by render. Scales as one piece.
- Our own design of frame. No maker's name.

## Steps
Each is finished and checked before the next.
1. **Engine.** Port the trial. *Done when:* WAVs from C++ match trials 3, 4 and 5 in ring and octave balance within 1 dB, and pass Stephen's ear.
2. **Playable board, plain drawing.** Instrument VST3 and a program that runs alone. *Done when:* Stephen can make trials 3, 4 and 5 by hand, and likes the feel. The step most likely to need changing.
3. **Treatment and last stroke:** the switches, Play again, Turn over, Drag as WAV.
4. **Keys, stores, presets, automation.** *Done when:* a song reopens and exports the same twice.
5. **Graphics:** a still picture for approval, then the build.
6. **With the Studio:** recorded from a plugin slot, and a dragged WAV on the tape shelf. Then, if wanted, the TARDIS starter piece remade with it.
7. **Manual and release,** as for the other two.

Checks at every step: engine tests, host tests, window tests, pluginval at strictness 10, processor cost measured.

**As built in steps 3 and 4:** the last stroke and eight kept ones, saved in the song exactly. A stroke keeps its presses as differences from the Press knob. Turning over reverses the strings alone; tape, echo and plate follow it as usual, and the last faint 2% of ringing is left out so that keys answer at once. That is worked out beforehand for each string, in the background; in an export the program waits for it instead. Turn Over does not act while drawing. With Vary at 0, two exports are identical and block size changes nothing. The coin's three controls can be automated. Not tested by a person yet: dragging the WAV out of the window, and keys in Cubase.

**As built in step 5:** the open piano is one rendered picture (`art/board.py`, `art/pack.py`), with the coin, its shadow and the switches' other position beside it. A ringing string is blurred from the picture itself, at the size the screen shows. With every string moving, at twice the size, a frame takes about 4 ms.

**Checked in step 6**, with the Studio's own test (`rack_tests real`): loads in a slot, plays from the keyboard, is recorded by a machine, comes back when the project reopens; its WAV goes on the shelf and plays on a machine. Dragging by hand on to the Studio's window is not covered by a test. In the take-off, its six groans in place of the present ones come within 2.5 dB of the effect's octave balance, against 5.2 dB now, and follow its swelling equally well (`trial/compare_takeoff.py`).

**The thump** (Stephen's find): the coin flicked down over all the strings in 0.06 s, with Tape Speed at -24 and Damping at 1, is the start of the take-off. Over its first 1.5 s it is 4.8 dB from the effect, where the Studio's drums were 8.9. With the plate's tail on a tape of its own, held up by a fader, 4.3, and the body follows the effect for four seconds. Stephen chose a longer tail still (trial 12, 4.6 dB), and that is in the Studio's take-off. The Thump preset came with 0.4.1.

**Measured in step 1** (engine against the approved trials): ring 4.4 against 4.6 dB for trial 3, 3.5 against 3.5 for 4, 3.9 against 4.7 for 5. Octave balance within 1 dB up to 3.2 kHz, but 1.3 dB out in one octave of trial 4; within 1 dB above. Cost: under 1% of a core for one string, about 5% with all of them ringing.

## Risks
- **Feel.** A mouse is not a hand. Step 2 comes before any graphics for that reason.
- **Processor cost** when crossing all the strings. Quiet strings are dropped; measured in step 1.
- **Hosts** may keep the plugin's WAV drag from landing. A Save button is the fallback.
- **Names.** Sold or given as "Piano Scrape", never "TARDIS", which is the BBC's. The manual may say what it is after, with a note that the BBC has not endorsed it.
- **Recordings** in this folder are for measuring only: kept out of git and out of every release.

## Not included
The hum, the climbing tone, whole take-offs, plain treble strings, hammers and keys as a piano.

## Settled unless Stephen says otherwise
- An instrument only, no effect version: there is nothing for it to process.
- Built as the others: JUCE 9.0.7, CMake, 64-bit Windows, AGPL-3, a git project in this folder.
