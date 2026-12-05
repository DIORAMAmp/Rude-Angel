# Rude Angel v1.00 — DIORAMAmp

A VST3 model of the Blue Angel, built at component level from the schematics. No cabinet simulation — use your IR loader.

![Rude Angel](docs/Rude-Angel-GUI.png)

*All trademarks, service marks, and trade names are the property of their respective owners. Any references to third-party products or brands are for identification and compatibility purposes only and do not indicate sponsorship, endorsement, or affiliation by the trademark holders.*

## What's modelled

The Mesa/Boogie Blue Angel, from the factory drawings (preamp, power amp BLUAPUR.S01, power supplies BLUASUPP.S01) and the voltages printed on them. See `docs/CIRCUIT_NOTES.md` for how the drawings were read and which parts are estimated.

**Signal path:**
1. **Inputs 1 and 2:** 1M5 ∥ 180 pF / 3M3 ∥ 47 pF into 1M ∥ 500 pF. Input 2 is the padded one.
2. **V1a** 12AX7, then **V1b**, a cathode follower driving the tone stack.
3. **Tone stack:** 250 pF treble cap, 180K slope, .1 / .047, Treble 250KA, Bass 250KA, Mid 25KL. **Fat** adds 180 pF to the treble cap.
4. **Volume** 1M with a 120 pF bright cap. **Bright** connects .005 + 330K from V2a's grid to its cathode.
5. **V2a, V2b.** V2b feeds the reverb driver and, through 680K, the **Reverb** pot and the factory level trim.
6. **Mojo module:** a PNP Darlington (MPSA63) emitter follower on the −15 V supply. It drives the FX loop at low impedance; its circuit was traced from photos of a real module.
7. **Spring reverb:** V3 (both halves in parallel) drives a transformer and a 3-spring tank, and V4a recovers it.
8. **V4b** (FX return) feeds the **long-tail phase inverter** (V5), with negative feedback from the 8 Ω tap.
9. **Power stage:** 4 × EL84 + 2 × 6V6 on one output transformer, cathode-biased, Class A. **Progressive Linkage** connects the EL84 cathodes, the 6V6 cathodes or both.
10. **Speaker load:** 1x12 Celestion Custom 90, 2x12 Vintage 30 or 4x10 Jensen P10R, on the 4, 8 or 16 Ω jack.
11. **Supply:** 5AR4 rectifier with sag, choke, RC filter chain; the preamp's 180 V rail has its own diodes.

The phase inverter, the six output tubes, the output transformer (leakage, winding capacitance, DCR, core loss, saturation), the speaker load and the feedback loop are solved together, with no delay inside the loop.

The plugin is called "Rude Angel" (file `Rude Angel.vst3`). Each new version installs over the previous one, and projects open with it. The version number is shown at the bottom left of the panel and in the host's plugin info.

## Controls

**Front panel**
* **Inputs 1 / 2:** click a jack to select it; its LED lights.
* **Bright / Fat:** up = Bright.
* **Volume:** the gain, as on the amp; there is no master.
  * Low settings are cleaner and brighter: the 120 pF bright cap passes more top when the pot is turned down.
  * High settings push the power section into clipping.
* **Treble, Mid, Bass** (default 5). Mid is the drawing's 25K rheostat. Above about 7 it mostly adds level: the "gain control" the manual describes.
* **Reverb** (default 0).
* **Progressive Linkage:** a 3-position knob (default Simul-Link).
  * **Simul-Link** runs all six tubes (about 38 W).
  * **4 x EL84** opens the 6V6 cathodes (about 33 W).
  * **2 x 6V6** opens the EL84 cathodes (about 18 W on the 4 Ω jack).
  * The supply rises when fewer tubes draw current, as on the amp.
* **Power:** up = on (blue LED lit); down = bypassed. It's also the host's bypass.
  * Bypassed, the output is the input delayed by the plugin's latency (so it stays time-aligned), with a 10 ms crossfade.
  * After 1 s bypassed the amp stops processing (no CPU), and it resumes from idle.

**Sag** (0–10, default 5): scales the rectifier / winding resistance and the choke.
* 5 = the schematic's supply, 0 = stiff, 10 = twice the supply impedance.
* The idle voltages stay the same at every setting; only the drop under load changes.
* The effect is modest: the output tubes are cathode-biased Class A and draw nearly the same current idle and flat out.

**Output** (click the hand-written line; the arrow shows the one in use)
* **Speaker:** volts across the speaker; 0 dBFS = 25 V peak (39 W into 8 Ω). Clipping into a real speaker overshoots on each edge (voice-coil inductance), so peaks above 0 dBFS are normal.
  * **Speaker Load:**
    * **1x12 Custom 90:** the combo's Celestion Custom 90, in an open back.
    * **2x12 Vintage 30:** a closed-back 2x12.
    * **4x10 Jensen P10R:** four 8 Ω alnico Jensens in series-parallel, open back.
  * **Jack:** the 4 / 8 / 16 ohm jack the speaker is plugged into (default 8).
    * All three loads are 8 Ω, so 8 is the matched jack.
    * The manual recommends the 4 Ω jack for the 2 x 6V6 position: the 6V6 pair then sees the plate load it wants, and gives more power and headroom.
* **DI Out:** the amp's slave jack. The **DI Level** pot (25KL, linear) sits across the 8 Ω tap, with its wiper into a 10K input.
  * The power amp keeps driving the speaker load and jack chosen under Speaker, and that load shapes the signal, as on the real amp.
  * **DI Level** slider (default 5): drag the handle, or drag / double-click the value box. 10 = the full 8 Ω tap; 5 ≈ −10 dB.
  * 0 dBFS = +24 dBu (12.28 V peak).
* **Preamp Out:** the signal where the preamp hands off to the power amp (V5a's grid); 0 dBFS = 30 V peak.
  * The phase inverter, output tubes, transformer and speaker aren't computed: about 45 % less CPU.
  * Sag doesn't apply: the panel shows it greyed out, and it keeps its setting for the other outputs.
* Changing Output re-warms the circuit and fades in over 0.25 s.

**Plugin**
* **Input Level:** −inf … +12 dB, 0 dB at noon.
* **Output Level:** −36 … +24 dB, 0 dB at noon.
* **Oversampling:** 1× / 2× / 4× (default 1×). The circuit never runs below 88.2 kHz, so at 44.1 / 48 kHz 1× runs as 2×. Changing it re-warms the circuit and fades in over 0.25 s.

## Using the panel

* **Knobs:**
  * Hover to show the value (and the MIDI mapping, if any). Drag up or right to turn up, down or left to turn down.
  * Ctrl+drag (Cmd on Mac) moves in 0.01 steps; the mouse wheel works too.
  * Alt+click (Option on Mac) returns to the default.
  * Double-click to type a value: Enter applies it, Esc or a click outside the box cancels it.
* **Progressive Linkage knob:** click it to step 2 x 6V6 → 4 x EL84 → Simul-Link, or click a label to jump there. Dragging and the mouse wheel work too.
* **Switches:** click to flip.
* **Hand-written options** (Output, Speaker Load, the ohm jacks, Oversampling): click a word to select it; its circle, underline or arrow appears.
  * Speaker Load and the jacks show with Output = Speaker only; the DI Level slider with DI Out only.
* **Window size:** drag the hand-drawn lines in the bottom-right corner. The window snaps to 75 / 100 / 125 % (1350 × 675 / 1800 × 900 / 2250 × 1125).
  * The sizes are in screen pixels whatever the system's display scaling. On a Mac they're in points.
  * Every new instance opens at the last size used (`Editor.xml`, next to the presets).
* **Fonts:** TeX Gyre Heros Cn Bold for the boxes and values, TeX Gyre Heros Regular for the version number (GUST Font License), embedded with the artwork (`gui/`).

## Input calibration

**Calibrate Input** (Off / On, default Off) and **Calibration Level** (dBu, default +12 dBu).
* **Off:** 0 dBFS = 1 V peak at the amp's input jack.
* **On:** a full-scale sine (0 dBFS) is treated as your audio interface's maximum input level in dBu, so the first tube sees the voltage your guitar actually produced.
  * Set the Calibration Level to the dBu level that reaches 0 dBFS on your interface's instrument input, at the gain you record with.
  * If you raise the interface's input gain, lower the Calibration Level by the same amount.
* **Input Level** works as an extra trim on top.

## Noise Gate

**Noise Gate** (Off / On, default Off), first in the chain: on the DI signal, before Input Level and the amp.
* **Threshold:** −100 … 0 dBFS, default −80.
* **Hold:** 1 … 200 ms, default 1 ms.
* **Fixed:** pre-open 0 ms, attack 1 ms, release 200 ms, hysteresis 0 dB, full mute when closed.

If the gate chatters on notes dying right at the threshold, raise Hold.

## Presets

The **Preset** box shows the current preset; a `*` after the name means a setting differs from it (it disappears if you set things back). Click it for:
* **Save preset...** — name and save the current settings. It asks before replacing a preset; "Default" is reserved.
* **Save as default** — the current settings become "Default", which every **new** instance starts with. Existing projects are never changed: the host restores each instance's own settings.
* **Rename...** / **Delete current preset** — for user presets. Default can't be renamed or deleted.
* Then **Default** and your presets in alphabetical order (✓ = current).

A preset stores every control except the power switch (bypass). Until you use "Save as default", Default = the factory settings.
* **Folder:**
  * Windows `%APPDATA%\DIORAMAmp\Rude Angel\`
  * macOS `~/Library/Application Support/DIORAMAmp/Rude Angel/`
  * Linux `~/.config/DIORAMAmp/Rude Angel/`
* **Files:** `Default.rudeangelpreset` and `Presets/<name>.rudeangelpreset` (plain XML). Presets saved in one instance appear in all others.
* **Other versions:** presets from older or newer versions load safely; controls a preset doesn't contain take their default value.

## MIDI

* **MIDI Learn:** right-click any knob, switch or option → **MIDI Learn**, then move a pedal or press a footswitch.
  * While learning, the control is outlined in orange. Right-click → **Forget MIDI** removes the mapping.
  * One CC or note drives one control: learning it on another control moves it.
* **Knobs** follow a CC over their full range.
  * **Input Level** is the exception: heel = silence (−inf), toe = 0 dB, never above 0 dB, with a volume-pedal taper.
* **Switches and options** latch: each press (CC value ≥ 64, or a Note On) flips or steps to the next option; releases are ignored. Set the footswitch to momentary mode.
* **MIDI box:** shows the channel. Click it to choose the channel (Omni / 1–16) or clear all mappings.
* **Program Change** selects presets: 0 = Default; 1, 2, … = your presets in alphabetical order.
* **Scope:** mappings and the channel are global (all instances, projects and versions), stored in `MidiMap.xml` in the preset folder.
* **Routing:** the plugin needs to receive MIDI on its track. If the track's input is audio, send your controller to it from a MIDI track.

## How it's modelled

* **Nodal solver:** four nonlinear circuits, each solved implicitly every sample by Newton's method with trapezoidal integration.
  * **Preamp:** inputs to V5a's grid, including the Mojo module.
  * **Reverb driver and recovery:** at the host rate (the tank passes < 5 kHz).
  * **Power amp:** phase inverter, output tubes, transformer, speaker load and feedback.
  * A solve that doesn't converge on a hard pick restarts from the previous sample with damped steps.
* **Tubes:**
  * 12AX7: Koren model with grid current, and the interelectrode capacitances of every stage.
  * EL84 and 6V6: Koren pentode parameters fitted to Philips / RCA data (within 1 % on current and 4 % on gm).
* **Progressive Linkage:** each tube type's cathode is a circuit node behind a gliding switch contact. An open cathode floats up until its tubes cut off, so the unused group really is off. Class-A bias shift is modelled: driven hard, the cathodes rise and the tubes run colder.
* **Switches are pop-free:** Input, Bright / Fat and Progressive Linkage glide (15 / 80 / 120 ms).
* **Reverb sleeps** when Reverb has been at 0 for 8 s: the tank and V4a stop, which saves about 5–10 % CPU. Turning Reverb up wakes it with no click; the springs start empty.
* **Supply:** an average-value 5AR4 model fitted to the drawing's voltages, choke, RC filters; the E rail sags with the preamp's current.
* **Speakers:** electrical analogues of each driver in its cabinet, from the makers' data (Jensen's P10R sheet, Celestion's Custom 90 and Vintage 30 data).

**Model checks** (`tests/tests.cpp`):

| Check | Drawing / manual | Model |
|---|---|---|
| Rails, Simul-Link | A 315, B 313, C 306, D 265, E 180 V | 319, 317, 307, 266, 183 V |
| Output cathodes | EL84 10 V, 6V6 20 V | 11.4 V (33.9 mA per EL84), 20.6 V (35.1 mA per 6V6) |
| Phase inverter | plates 238 V, cathodes 23 V | 243 / 237 V, 22.6 V |
| 12AX7 stages | plates 117–126 V | 125–132 V |
| Negative feedback | 33K / 4K7 from the 8 Ω tap | 11.3 dB |
| Power, 1 kHz into 8 Ω | 2 x 6V6 ≈ 18 W, 4 x EL84 33 W, Simul-Link 38 W | 18.2 W (4 Ω jack), 38.5 W, 41.3 W maximum |
| Mojo module | | emitter −8.84 V, 2.66 mA; never clips |
| DI Out / Preamp Out / Sag | | DI 10 = the 8 Ω tap, DI 5 −10.2 dB; idle rails equal at Sag 0 / 5 / 10 |
| Hard signals (0.3 / 1 / 4 V plucks, 88.2 / 96 / 192 kHz, every mode, everything at 10) | no solver failures | 0 |
| Switching at idle | no pop | −57 dBFS or lower |

Not modelled: hum, noise, and the FX loop with something plugged in.

## Building

Requires CMake ≥ 3.22 and a C++17 compiler. JUCE 8 is fetched automatically (or place it in `./JUCE`).

```
cmake -S . -B build -DCMAKE_BUILD_TYPE=Release
cmake --build build --config Release --target RudeAngel_VST3
```

The `.vst3` bundle ends up in `build/RudeAngel_artefacts/Release/VST3/`.

**Processor:** built for AVX2 / FMA: an Intel processor from 2013 (Haswell) or later, or any AMD Ryzen. For older processors, build with `-DRUDEANGEL_AVX2=OFF`. macOS builds don't use it.

**GitHub:** push this folder to a GitHub repo, including the hidden `.github` folder. `.github/workflows/build.yml` builds Windows x64, macOS universal and Linux VST3s, runs the model checks, and attaches the plugins as downloadable artifacts (Actions tab).

**Install:**
* Windows `C:\Program Files\Common Files\VST3\`
* macOS `~/Library/Audio/Plug-Ins/VST3/` (unsigned build: `xattr -dr com.apple.quarantine "~/Library/Audio/Plug-Ins/VST3/Rude Angel.vst3"`)
* Linux `~/.vst3/`

Then rescan plugins in your host.

## Tests

`ra_tests` (built alongside) prints:
* operating points vs the drawing;
* negative feedback and output power for each Progressive Linkage position;
* input pad and tone checks;
* hard-signal solver checks;
* switching transients;
* reverb sleep and wake-up;
* output modes and Sag;
* CPU use.
