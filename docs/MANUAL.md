# Metcha Ferro: Manual

[Español](MANUAL.es.md) · [Back to README](../README.md)

Metcha Ferro is a stereo tape and microsound music computer for VCV Rack 2.
It records sound onto a **reel**, cuts the reel into **splices**, and plays a
splice either as a tape loop or as a stream of small pieces called **genes**.
Speed, direction, gene size, position and overlap can all be played by hand or
by CV.

## 1. Concepts

* **Reel:** one recording of up to 2.9 minutes, stereo. Each reel is a WAV file in
  `MetchaFerro/reels` inside your Rack user folder, and it is also stored inside
  your patch.
* **Splice:** a section of the reel between two markers. A reel can hold up to 300
  splices. Only one splice plays at a time; ORGANIZE and SHIFT choose it.
* **Gene:** a piece of the current splice. GENE SIZE sets its length (from the whole
  splice down to a few milliseconds), SLIDE sets where in the splice the genes
  start, and MORPH sets how they overlap.

## 2. Panels

Right-click → **Panel**:

* **Classic** (default): the panel with the activity windows (lights).
* **Ferro**: a cleaner panel with a waveform display of the reel, its splices and
  the playheads.

Both panels have the same controls; switching keeps every cable and knob.

## 3. Inputs, outputs and levels

* **IN L[M] / IN R:** audio inputs. With only L patched, the input is mono on both
  sides. Right-click → **Input level**.
  The four input gains are −3 dB, 0 dB (modular), +6 dB and +12 dB (line).
  **Auto-level:** hold REC and press SHIFT. Ferro listens to the input for as long
  as you keep REC held (at least 1 second) and picks the highest of the four gains
  that keeps the peaks within ±5 V. While it listens the REC light blinks in the
  color of the gain it is choosing, and afterwards it shows the chosen one for 2
  seconds: blue −3 dB, green 0 dB, orange +6 dB, purple +12 dB.
* **OUT L / OUT R:** audio outputs, soft-clipped at ±10 V.
* **S.O.S. knob and CV:** sound on sound. Fully left you hear (and record) only the
  input; fully right only the loop. Everything in between mixes both. With a cable
  in S.O.S. CV the knob attenuates the CV, which is normalled to 8 V.

## 4. Playback controls

### VARI-SPEED

Playback speed and direction. The center is stop. To the right the tape plays
forwards, to the left in reverse. At 2:30 (and 9:30 for reverse) the speed is the
original one. Turning further out goes up to +12 semitones; turning towards the
center slows the tape down to about −26 semitones before it stops.

The CV input has an attenuverter. Right-click → **Vari-Speed mode**:

* *Classic (bipolar):* the CV is added to the knob.
* *Bipolar, CV 1 V/oct:* the CV transposes in volts per octave around the knob.
* *Forward only, CV 1 V/oct:* the knob goes from ¼ to 2× forwards and the CV is 1 V/oct.

### GENE SIZE

Fully left, the gene is the whole splice and Ferro behaves like a tape loop.
Turning right divides the splice into shorter and shorter genes, down to
microsound. The genes play one after another through the splice. Attenuverter
and CV.

### SLIDE

Moves the starting point of the genes through the splice. Turning it while
playing moves (scrubs) all playheads at once. Attenuverter and CV.

### MORPH

How genes overlap:

| Position | Result |
|---|---|
| Fully left | Short genes with silence between them |
| 9:00 | Seamless: one gene after another |
| 12:00 | Two genes always overlap |
| 1:00 | Three copies, spread across the stereo field |
| 2:30 and beyond | Four copies; genes 2, 3 and 4 randomly take their own pitch, more often the further you turn |

MORPH CV: 0 to 5 V.

The pitches of genes 2, 3 and 4 are set in the menu (**Morph gene 2/3/4 pitch**). By default they are +1 octave (×2), +1 octave and a fifth (×3) and +2 octaves (×4). Negative values play that gene in reverse.

### ORGANIZE

Chooses the splice. The range of the knob (plus CV, 0 to 5 V) is shared equally
between the splices. The new splice starts when the current gene ends, or at once
if **Organize / Shift change immediately** is on in the menu.

## 5. Buttons

| Action | Result |
|---|---|
| **REC** | Start recording into the current splice. The sound recorded is the S.O.S. mix, so the loop can be layered (time lag accumulation). Press REC again to stop. On an empty reel the first recording creates splice 1. Recording always runs at fixed speed and direction, whatever VARI-SPEED and GENE SIZE do: the changes are heard on the next pass. When the reel is full (2.9 minutes) recording stops by itself with a short fade, and the REEL and SPLICE windows flash. |
| **REC + SPLICE** | Hold REC and press SPLICE: record into a new splice at the end of the reel. |
| **SPLICE** | Add a marker at the playhead: the current splice is cut in two. |
| **SHIFT** | Go to the next splice. |
| **SHIFT + SPLICE** | Delete the marker at the end of the current splice (it is joined with the next one). Hold both for 3 s: delete all markers. |
| **SHIFT + REC** | Delete the audio of the current splice. Hold both for 3 s: clear the reel. |
| **REC + SHIFT** | Hold REC and press SHIFT: auto-level the input (2 s). |
| **SPLICE + REC** | Hold SPLICE and press REC: reel mode (see below). |

The menu option **Swap REC / REC+SPLICE** makes a plain REC create a new splice.

### Reel mode

In reel mode ORGANIZE selects one of the saved reels in the reels folder, or a new
empty reel (the last position). The REEL window blinks. Press SPLICE + REC again to
load the selected reel. SHIFT + REC in reel mode moves the selected reel to
`reels/deleted` (it is never erased from disk).

## 6. Gates and clock

* **REC, SPLICE, SHIFT inputs:** a rising edge does the same as pressing the button.
* **CLK:** with a clock patched, Ferro follows it:
  * MORPH up to 12:00: each clock starts a new gene (**gene shift**).
  * MORPH above 12:00: genes are stretched to the clock period (**time stretch**),
    so VARI-SPEED changes pitch while the tempo stays locked.
  * REC starts and stops on the next clock.
  * Right-click → **Clock input**: *Hybrid* (MORPH chooses, as above), *Gene shift only*
    or *Time stretch only*.
* **PLAY:** normalled high. Right-click → **Play input**:
  * *Classic:* high loops; when it goes low the splice plays to its end and stops.
    A rising edge restarts the splice.
  * *Momentary:* plays only while high.
  * *Trigger loop:* every rising edge restarts the splice; low is ignored.

## 7. Outputs

* **EOSG:** short trigger at the end of each splice or gene.
* **CV OUT:** envelope follower of the output (0 to 8 V), or a ramp that rises over
  each gene (right-click → **CV output** → *Gene ramp*).

## 8. Lights (Classic panel)

* **VARI-SPEED arcs:** the arc on the side of the playback direction shows the
  speed: red when stopped, green at 1:1, light blue at +1 octave, peach at −1
  octave. The other arc shows MORPH: amber at 1/1 (seamless), red for gaps,
  overlaps or gene shift with a clock, purple at high MORPH (pitch-shifted copies),
  blue for time stretch. Colors change gradually.
* **REEL window:** a color for each reel. It flashes with the clock, blinks in reel
  mode, and shows pink / white on the new empty reel.
* **SPLICE window:** always shows the color of the current splice (pink, light
  blue, green, lilac, yellow, orange, red, white, then again). It flashes white when
  audio or markers are erased, and with the REEL window when the reel is full.
* **SPLICE button light:** flashes white at the end of each splice or gene.
* **REC button light:** red while recording, blinking red while waiting for the
  clock; blue, green, orange or purple during auto-level (see section 3).
* **SHIFT light:** steady while ready, flashing while a reel is being loaded or saved.
* **CV OUT window:** the whole window glows with CV OUT: dim red at low levels,
  orange and almost yellow at high levels, off at 0 V.

## 9. Reels and files

Right-click → **Reel**:

* **Load reel (WAV)…:** any WAV file (8, 16, 24, 32-bit integer or float, mono or
  stereo, any sample rate). It is resampled to Rack's rate. Cue markers become
  splices.
* **Save reel as (WAV)…:** 32-bit float stereo with the splices as cue markers.
* **Open reels folder** and **Clear reel**.

The reel is saved inside the patch too (`reel.wav` in the patch storage), so a
patch file always opens with its sound.

## 10. Other options

* **Record input only (not the S.O.S. mix):** records just the input, while you
  still hear the mix.
* **Smoother gene windows:** longer fades on each gene, softer for clouds.
* **Phase modulation from IN R (IN L empty):** with IN L unpatched, IN R moves the
  read position of the playheads instead of being recorded.

## 11. Patch ideas

* **Tape looper:** GENE SIZE fully left, MORPH at 9:00. Record a phrase, then layer
  more with S.O.S. around 1:00.
* **Granular cloud:** GENE SIZE around 2:00, MORPH past 1:00, slow LFO on SLIDE.
* **Rhythmic slicer:** clock into CLK, MORPH low, GENE SIZE at 12:00.
* **Time stretch:** clock into CLK, MORPH above 12:00, transpose with VARI-SPEED.
* **Splice sequencer:** stepped CV into ORGANIZE, EOSG into a drum module.

The example patch `patches/Ferro Basic.vcv` contains a reel with four splices.
