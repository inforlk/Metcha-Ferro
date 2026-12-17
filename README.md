# Metcha Ferro: Module for VCV Rack 2

A stereo tape and microsound music computer. Record sound onto a reel of up to
2.9 minutes, cut it into up to 300 splices, and play it back as a tape loop or
as a cloud of small pieces ("genes") at any speed, forwards or backwards. Sound
on sound, clock sync, time stretch and reels saved as WAV files. 20 HP, brand
*Metcha*. Name, panel and code are original.

| Classic panel (default) | Ferro panel |
|---|---|
| ![Classic panel](res/preview.png) | ![Ferro panel](res/preview-ferro.png) |

Right-click the module → **Panel** to switch between the two panels. Cables stay connected.

📖 **Full manual:** [English](docs/MANUAL.md) · [Español](docs/MANUAL.es.md) · 🔊 [Audio examples](#audio-examples)

## Controls

**Audio**

| Control | What it does |
|---|---|
| IN L[M] / R | Stereo input. With R unpatched, L feeds both sides. |
| OUT L / R | Stereo output, soft-clipped at ±10 V. |
| S.O.S. (+ CV) | Sound on sound: mix between the input (left) and the loop (right). It is also what gets recorded, so lower it to replace and raise it to layer. With a cable in the CV jack, the knob attenuates the CV (normalled to 8 V). |

**Playback**

| Control | What it does |
|---|---|
| VARI-SPEED (+ attenuverter, CV) | Speed and direction. Center = stop. Right of center forwards, left reverse. 2:30 and 9:30 = original speed; full right = +12 semitones; near the center down to −26 semitones. |
| GENE SIZE (+ attenuverter, CV) | Length of the pieces. Fully left = the whole splice (tape loop). Turning right cuts the splice into ever smaller genes, down to microsound. |
| SLIDE (+ attenuverter, CV) | Where in the splice the genes are taken from. Turning it live scrubs all playheads. |
| MORPH (+ CV) | Overlap between genes. Left: silence between genes. 9:00: seamless. 12:00: two genes always overlap. 1:00: three copies spread in stereo. 2:30 and beyond: four copies, and genes 2 to 4 randomly take their own pitch (by default +1 octave, +1 octave and a 5th, +2 octaves; set in the menu, also in reverse). |
| ORGANIZE (+ CV) | Selects the splice. Changes on the next gene unless *Organize / Shift change immediately* is on. In reel mode it selects the reel. |

**Buttons and gates**

| Control | What it does |
|---|---|
| REC | Tap: record into the current splice (Time Lag Accumulation, with S.O.S.). Tap again to stop. On an empty reel it creates the first splice. Recording always runs at fixed speed and direction, whatever VARI-SPEED does, and stops by itself when the reel is full (2.9 min; the REEL and SPLICE windows flash). |
| REC + SPLICE | Record into a new splice at the end of the reel. |
| SPLICE | Add a splice marker at the playhead. |
| SHIFT | Jump to the next splice. |
| SHIFT + SPLICE | Delete the marker at the end of the current splice (joins it to the next). Hold 3 s: delete all markers. |
| SHIFT + REC | Delete the audio of the current splice. Hold 3 s: clear the whole reel. In reel mode: move the selected reel to `reels/deleted`. |
| REC + SHIFT | Auto-level: Ferro listens to the input while you keep REC held (at least 1 s) and picks −3, 0, +6 or +12 dB of input gain; the REC light shows it in blue, green, orange or purple. |
| SPLICE + REC | Reel mode: ORGANIZE picks a saved reel (or a new empty one). Press again to load it. |
| REC / SPLICE / SHIFT gates | Same as the buttons. |
| CLK | Clock. With MORPH low each clock starts a new gene (gene shift); with MORPH above 12:00 it locks gene playback to the clock (time stretch). REC waits for the clock when it is patched. |
| PLAY | Gate, normalled high. Low: playback stops at the end of the splice. A rising edge restarts the splice. |
| EOSG | Trigger at the end of each splice or gene. |
| CV OUT | Envelope follower of the output, 0 to 8 V (or a ramp per gene, see options). |

**Lights**

The Classic panel shows the activity windows as lights: the two VARI-SPEED
arcs (speed side: red stopped, green 1:1, light blue +1 octave, peach −1 octave;
opposite side: MORPH, amber at 1/1, red for gaps or overlaps, purple at high
MORPH, blue for time stretch), the REEL window (one color per reel, flashes with
the clock and blinks in reel mode), the SPLICE window (one color per splice,
flashes white when something is erased), the SPLICE button (white at the end of
each gene), the REC button and the CV OUT window (the whole window glows from dim
red to orange and yellow with the CV level). The Ferro panel shows a waveform display of the
reel with its splices and playheads.

## Reels

Reels are stereo WAV files with cue markers for the splices, in the
`MetchaFerro/reels` folder of your Rack user folder. Right-click → **Load reel**
accepts any WAV (8/16/24/32-bit, float, any sample rate; resampled), and
**Save reel as** writes 32-bit float with markers. The reel is also saved inside
your patch, so a `.vcv` file brings its sound with it. Deleted reels are moved
to `reels/deleted`, never erased.

## Audio examples

Rendered with Ferro's own engine (`make demo`) from a reel with two splices: a
plucked saw melody and a chord / kick loop, 4 s each. 48 kHz stereo WAV.
These are recordings of this plugin, not of any hardware.

| File | Settings |
|---|---|
| [1-tape-loop.wav](demos/1-tape-loop.wav) | Splice 1 as a tape loop, 1:1 |
| [2-vari-speed.wav](demos/2-vari-speed.wav) | 1:1, then reverse, then slowed down, then +12 semitones (3 s each) |
| [3-gene-slide.wav](demos/3-gene-slide.wav) | Gene Size 55 %, Slide sweeping from start to end |
| [4-morph-cloud.wav](demos/4-morph-cloud.wav) | Gene Size 50 %, Morph 92 %: overlapping genes with pitch shifts |
| [5-clock-time-stretch.wav](demos/5-clock-time-stretch.wav) | Splice 2, clock every 0.5 s, Morph 50 % (time stretch), +5 semitones |
| [6-organize.wav](demos/6-organize.wav) | Gene Size 30 %, Organize switching splices every 2 s |
| [7-sound-on-sound.wav](demos/7-sound-on-sound.wav) | Loop of splice 1; at 4 s the chords are recorded on top with S.O.S. at 12:00 |

## Installing

1. Download the `.vcvplugin` for your system (Windows, Linux, or macOS Intel / Apple Silicon) from the [latest release](https://github.com/inforlk/Metcha-Ferro/releases/latest).
2. Copy it into the `plugins-<os>-<cpu>` folder of your Rack user folder (in Rack: *Help → Open user folder*).
3. Restart Rack. The module shows up in the browser as **Metcha Ferro** (brand *Metcha*).

## Building from source

1. Set up the build tools for your OS as described in the
   [VCV Rack plugin development guide](https://vcvrack.com/manual/Building#Building-Rack-plugins)
   and download the Rack SDK for your platform.
2. In the plugin folder:
   ```
   export RACK_DIR=/path/to/Rack-SDK
   make            # build the plugin
   make dist       # create dist/MetchaFerro-<version>-<os>-<cpu>.vcvplugin
   make install    # copy it to your Rack plugins folder
   ```
3. Engine tests without opening Rack: `make test` (55 checks of the behaviour described in the manual: speed, direction, genes, EOSG, morph, splices, organize, shift, recording, sound on sound, full reel, clock modes, play modes, options, loop seams and stability).
4. Audio examples without Rack: `make demo` writes the WAV files to `demos/`.
5. CPU benchmark with Rack's compiler flags: `make bench`.

GitHub Actions (`.github/workflows/build-plugin.yml`) runs engine tests and builds all platforms on pushes to `main` and pull requests without changing any published release. For a test build, open **Actions → Build VCV Rack Plugin → Run workflow** and select `windows` (default) or `all`; the `.vcvplugin` files are available as workflow artifacts.

To publish an approved new version, update `plugin.json`, commit it to `main`, and push a new tag `v<plugin.json version>`. The workflow runs the tests, verifies all four packages, generates release notes from the commit history and publishes a new release. Existing releases are never overwritten.

## Files

| File | Contents |
|---|---|
| `src/FerroEngine.hpp` | Tape engine: reel, splices, voices, genes, vari-speed, morph, recording, clock. No Rack dependencies. |
| `src/WavIO.hpp` | WAV reading / writing with cue markers, resampling. |
| `src/MetchaFerro.cpp` | Module: controls, buttons, reels, worker thread, lights, both panels and the menu. |
| `src/FerroPhotoLayout.hpp`, `src/FerroLayout.hpp` | Component positions of the Classic and Ferro panels (generated). |
| `res/MetchaFerroPhoto.svg`, `res/MetchaFerro.svg` | Classic and Ferro panels. |
| `res/components/*.svg` | Knobs and buttons. |
| `tools/make_ferro_panel.py` | Generates the Ferro panel, its components and `FerroLayout.hpp`. |
| `tools/photo/` | Scripts that drew the Classic panel. |
| `tools/make_demo_reel.py` | Builds the example reel and `patches/Ferro Basic.vcv`. |
| `tests/` | Tests (`make test`), audio examples (`make demo`) and benchmark (`make bench`). |

## Patch ideas

* **Tape looper:** Gene Size fully left, Morph at 9:00. Record a phrase with REC, then layer more with S.O.S. around 1:00.
* **Granular cloud:** Gene Size around 2:00, Morph past 1:00, a slow LFO on SLIDE.
* **Rhythmic slicer:** a clock into CLK with Morph low, Gene Size at 12:00: each clock jumps to the next gene.
* **Time stretch:** clock into CLK, Morph above 12:00, and change VARI-SPEED to transpose without changing the tempo.
* **Reverse echoes:** VARI-SPEED at 9:30 and S.O.S. around 2:00 while recording.
* **Splice sequencer:** a stepped CV into ORGANIZE, EOSG into a drum module.

### Example patch

[`patches/Ferro Basic.vcv`](https://github.com/inforlk/Metcha-Ferro/raw/main/patches/Ferro%20Basic.vcv) (click to download it, then open it with **File > Open**) contains Metcha Ferro with an example reel of four splices, connected to the Audio module. Pick your own audio device in the AUDIO module.

## License

Copyright © 2026 Pablo. Licensed under the GNU General Public License v3.0 or later; see [LICENSE](LICENSE).
