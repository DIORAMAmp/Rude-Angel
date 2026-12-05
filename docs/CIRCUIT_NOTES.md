# Rude Angel — circuit notes

Rude Angel (formerly Blue Angle) models the MESA/Boogie Blue Angel.

## Sources

- **MESA/Boogie Blue Angel factory drawings:** preamp; power amp (file BLUAPUR.S01); power supplies (file BLUASUPP.S01). All voltages quoted below are the ones printed on them (power tubes "shown in Simul-Link position, all tubes on, no signal").
- **Blue Angel owner's manual:** controls, Progressive Linkage (2 x 6V6 ≈ 18 W, 4 x EL84 33 W, Simul-Link 38 W), speaker jacks (use the 4 Ω jack with the 6V6s), parts sheet.
- **MESA's product page (archived):** 5 x 12AX7 + 5AR4; 1x12 combo with a Celestion Custom 90, 4x10 combo with Jensen alnico 10s.
- **Photos of a real Mojo module** (both sides of the board, marked "SUB BLUES"; component values read from the colour bands; traces mapped from the solder side onto the component side).
- **A service write-up** of a BA-1D board, with photos of the supply caps. It confirms the 30 µF values and the 180 V preamp rail.
- **Speakers:**
  - **Jensen P10R data sheet (8 Ω):** Re 6.68 Ω, fs 97 Hz, Qms 14.83, Mms 15.2 g, Bl 5.83 T·m, Sd 330 cm², Le 0.54 mH.
  - **MESA's Custom 90 data:** Re 6.9 Ω, fs 85 Hz, 99 dB, 1.75" coil, 50 oz ceramic magnet.
- **Tube data:**
  - **EL84:** Philips (250 V / 250 V / −7.3 V → 48 mA, gm 11.3 mS, ra 38 kΩ; push-pull point 290 V / −10.4 V → 36 mA).
  - **6V6GT:** RCA (250 / 250 / −12.5 V → 45 mA, gm 4.1 mS, ra 52 kΩ; 315 / 225 / −13 V → 34 mA).
  - Koren pentode parameters were fitted to these points; both fits are within 1 % on current and 4 % on gm.

## Topology as drawn

**Preamp**
- **Inputs:**
  - Input 1: 1M5 || 180 pF to V1a's grid. Its jack switch grounds the tip when nothing is plugged in.
  - Input 2: 3M3 || 47 pF to V1a's grid.
  - Grid: 1M || 500 pF to ground.
  - Input 2 therefore works into Input 1's network as a pad: −8.3 dB at low frequencies, more above 300 Hz ("breathier and hollow" in the manual).
- **V1a:** 100K plate from E (180 V), 1K5 || 3.3 µF cathode; 117 V / 1 V drawn.
- **V1b:** cathode follower. Plate on E, grid on V1a's plate, 100K cathode resistor; 118 V drawn.
- **Tone stack** (Fender blackface layout):
  - Treble cap 250 pF from the feed to the top of TREBLE 250KA. A second branch, a capacitor (≈ 250 pF, label partly legible) in series with 10M, runs alongside it; with 10M in series its effect is small.
  - FAT: 180 pF switched in parallel with the treble cap.
  - Slope 180K to the junction of .1 µF (to the treble pot's bottom) and .047 µF (to MID's top).
  - BASS 250KA and MID 25KL are rheostats; TREBLE's wiper is the output.
- **Volume and Bright:**
  - VOLUME 1M with a fixed 120 pF from its top to the wiper.
  - BRT: .005 µF + 330K from the wiper (V2a's grid) to V2a's cathode.
  - The Bright / Fat toggle closes BRT in one position and FAT in the other.
- **V2a:** 100K plate, 1K5 || 1 µF cathode. Coupling .047 → 220K → V2b's grid (470K and 47 pF to ground).
- **V2b:** 100K plate, 1K5 || 16 µF cathode. Then .047 to node N.
- **Reverb send:** N → 100 Ω → (3M3 || (1K8 + 250 pF)) → V3's grid (1M to ground).
- **Dry path and return:**
  - N → 680K → the top of REVERB 100KL; the bottom goes to ground.
  - The reverb return (.005 µF from V4a's plate) drives the pot's wiper.
- **Level trim:** 680 → 3K3 → factory trim 20KL ("factory preset 6K6") → 330 Ω to ground. .001 µF on the trim's wiper, .01 µF out to the "Mojo module".
- **Mojo module** (from the photos; not on MESA's drawings):
  - **Transistor:** MPSA63 PNP Darlington, emitter follower.
  - **IN** goes straight to the base (the .01 µF on the preamp board is its coupling cap).
  - **Bias:** 1M (brown-black-black-yellow) from the base to ground; 475K (yellow-violet-green-orange) from the base to a bias node; 3K32 (orange-orange-red-brown) from −V to that node, filtered to ground by an electrolytic ("CKR", value not legible).
  - **Collector:** on −V, the amp's −15 V supply ("LO-V negative supplies" on the supply drawing).
  - **Emitter:** 3K32 to ground; a ceramic disc (value not legible) from base to emitter.
  - **Output:** 1 µF / 50 V from the emitter to OUT, with 22K1 (red-red-brown-red-brown) from OUT to ground. The SHLD wire is the ground.
  - **Bias point:** about −10.1 V on the base, −8.8 V on the emitter, 2.7 mA.
  - **Board name:** "SUB BLUES" (MESA's Subway Blues also drives its FX loop with one transistor). This board is a Blue Angel Mojo module.
  - **Other versions:** an X-ray of another Mojo module (a potted one) shows a much denser board: about 40 parts, including two multi-lead devices (transistor arrays or ICs). That fits a forum description of the potted module as a flat graphic EQ with four transistors. Its values can't be read from an X-ray, so it isn't modelled; Blue Angels from different production runs may carry either module.
  - **Drawing:** `docs/mojo_module.png`; also added as page 2 of `docs/Blue-Angel-schematics-with-Mojo-module.pdf` (MESA's three pages with the module inserted after the preamp).
- **FX loop** (jacks empty): FX MIX 25KL with both ends at the dry signal → .02 → 470 → V4b's grid (47K to ground).
- **V4b:** 220K plate from D (265 V), 1K5 || 1 µF cathode; 126 V drawn.
  - Output: 100K → .047 → 1K + 10K + 82K to ground → 100 → .02 → V5a's grid ("IN" on the power-amp page).
- **Reverb driver V3:** both 12AX7 halves in parallel, 1K cathode, .002 µF plate-to-cathode. The plate drives the reverb transformer's primary from B (313 V); plate 306 V, cathode 3 V.
- **Recovery V4a:** grid from the tank with 180 pF + 220K to ground; the footswitch jack shorts the grid. 220K plate from E (170 V drawn), 1K unbypassed cathode; 77 V.

**Power amp**
- **Phase inverter V5:**
  - V5a's grid is the input; 1M from each grid to the tail tap X.
  - V5b's grid: .1 µF to F.
  - Tail: cathodes → 1K2 → X → 10K → F → 4K7 → ground.
  - NFB: 33K from the 8 Ω tap into F.
  - Plates: 82K || 120 pF (V5a) and 100K || 120 pF (V5b) to C, 250 pF plate-to-plate. Drawn: plates 238 V, cathodes 23 V.
- **Coupling:** .047 µF, 220K grid leaks to ground, 1K5 stopper to each output grid.
- **Output tubes:**
  - Side A (V5a): two EL84s and one 6V6; side B: the same.
  - All plates on the ends of one primary, centre tap at A (315 V).
  - Screens: 470 Ω each from B (6V6: 1 W); 311 V.
- **Cathodes:**
  - The four EL84s are tied, to 75 Ω 10 W || 220 µF (10 V drawn).
  - The two 6V6s are tied, to 270 Ω 5 W || 220 µF (20 V drawn).
- **PROG. LINKAGE switch:** two decks. Deck 1 connects the EL84 network in Simul and EL84; deck 2 connects the 6V6 network in Simul and 6V6. The tubes left out have open cathodes.
- **Output transformer:** 16 / 8 / 4 Ω taps, common grounded. The NFB and the SLAVE OUT (25KL) are taken from the 8 Ω tap.
  - The plugin's **DI Out** is this slave jack: the 25KL as a linear pot across the 8 Ω tap, its wiper into a 10K input (estimate: a line input). The speaker stays connected.

**Supplies**
- **Main HV:** 275-0-275 VAC, 5AR4 → two 30 µF / 450 V in parallel (160K + 160K bleeder) → STANDBY → A (315 V, .02 µF).
- **Filter chain:** choke → B (313 V, 30 µF) → 1K2 + 1K5 → C (306 V, 30 µF) → 4K7 + 5K6 + 6K8 → D (265 V, 30 µF; 68K + 82K bleeder).
- **E (preamp):** two 1N4007s off the same winding → 100 Ω → 30 µF → 33K → 30 µF → 15K → E (180 V, 30 µF).
- **−15 V:** LEDs and relay, not in the audio path.

## How it's solved

Four nonlinear nodal circuits (`Circuit.h`), each solved implicitly by Newton's method, with trapezoidal integration.

**PRE: the whole preamp, inputs to V5a's grid.**
- **Contents:** V1a, V1b, V2a, V2b and V4b as Koren 12AX7s with grid current, the Mojo module's MPSA63, the grid conduction of V3 and V5a, and every capacitor on the drawing plus the tubes' interelectrode capacitances.
- **MPSA63:** both emitter-base junctions in series (Is fitted to 1.2 V at 2.65 mA), current gain 8000 (MPSA63: 5000 minimum at 10 mA), soft collector saturation below about 0.75 V.
- **Single block:** splitting at the FX loop was tried, but V4b's Miller capacitance couples back across the cut (0.3 dB at 8 kHz), so it stays in one piece.
- **Interpretation:** the drawing shows the tone stack's feed line joined to V1a's plate, which would leave V1b (a cathode follower with its plate on E and a 100K cathode resistor) driving nothing. The model feeds the stack from V1b's cathode, the only reading in which V1b has a job.

**RD / RR: reverb driver and recovery, at the host rate (the tank passes < 5 kHz).**
- **V3:** two sections in parallel (kg1 halved).
- **Transformer primary:** 2K3 DCR (313 → 306 V at 3 mA, from the drawing), 5 H || 22K reflected load.
- **Tank:** the 3-spring tank from Trom-A-Verb.
- **V4a:** returns through its Thevenin output impedance (220K || rp' ≈ 94K) and the .005 µF.

**PA: phase inverter, the six output tubes, the output transformer, the speaker load and the NFB, in one circuit.**
- **Output tubes:** one device with every EL84 and 6V6 plate, grid and cathode, with plate currents referred to the full primary.
- **Cathodes:** each tube type's cathode is a circuit node with its network behind a gliding switch contact.
  - An open cathode floats up until its tubes cut off (about 225 V for the 6V6s, 288 V for the EL84s), so the unused group really is off, as on the amp.
  - Class-A bias shift is modelled: driven hard, the cathode voltages rise and the tubes run colder.
- **Grid conduction:** included for all four grid nodes (the 220K grid leaks set up blocking distortion).
- **Screens:** from B through 470 Ω, currents from the previous sample.

**Supply:**
- Average-value 5AR4 model: 389 V peak behind 300 Ω, 60 µF reservoir. The 300 Ω is fitted so A = 315 V with all six tubes idling; with fewer tubes A rises (339 V EL84s only, 361 V 6V6s only).
- Choke (60 Ω DCR) → B; RC filters → C, D; the E rail sags with the preamp's current.

## Estimates (not given by the sources)

| Part | Value | Basis |
|---|---|---|
| Output transformer | 4 kΩ plate-to-plate at the 8 Ω tap | 4 x EL84 Class A; gives MESA's 33 / 38 W. With an 8 Ω speaker on the 4 Ω jack the 6V6 pair sees 8 kΩ (18 W), matching the manual's advice |
| OT leakage / capacitance / core | 8 + 8 mH, 300 pF, Lm 30 H, saturation 2.4 V·s, DCR 180 Ω + 0.25 Ω | typical 40 W guitar OT, HF corner ≈ 25 kHz |
| Mojo module: electrolytic on the bias node | 10 µF | marking not legible; it only filters the bias (corner < 5 Hz) |
| Mojo module: ceramic disc, base to emitter | 100 pF | marking not legible; across a follower it carries about 1 % of the signal |
| Factory trim (20KL, "6K6") | 6K6 from the wiper to the 330 Ω end | the drawing's note; the other leg is 13K4 |
| Grid capacitor at V1a | 500 pF | the label is 72-dpi; its first digit reads as a 5 |
| Treble-pot series branch | ≈ 250 pF + 10M | label partly legible |
| Reverb transformer | 5 H primary, 22K reflected load | as in Trom-A-Verb (Fender-type driver transformer) |
| Rectifier + winding | 389 V peak behind 300 Ω | fitted to A = 315 V in Simul-Link |
| Custom 90 mechanics | Bl, Mms, Sd of a V30-type driver (same 1.75" coil, 50 oz magnet); Qms 3.5 | MESA gives only Re, fs, sensitivity |
| Open-back cabinets | no box compliance; 2 g (1x12) / 2.5 g (4x10) baffle air mass | the combos are open-back |

## What doesn't match exactly

- **12AX7 plates** sit 6–9 V above the drawing (125 vs 117–119 V): 0.55 mA instead of the drawing's 0.63 mA, within tube tolerance.
- **EL84 cathodes** sit at 11.4 V instead of 10 V: 33.9 mA per tube instead of about 30.
- **Hum, noise, the slave out and the FX loop with something plugged in** aren't modelled.
