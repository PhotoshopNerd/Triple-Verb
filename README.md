# TRIPLE-VERB — by REDTAILS AUDIO LAB

A JUCE 8 / C++17 stereo reverb plugin (VST3, AU, and Standalone) featuring three distinct reverberation topologies, vintage era coloration, full MIDI CC & Program Change control, 210 factory presets, and an upscale vintage hardware faceplate.

---

## Features

### 3 Reverberation Topologies (12 Voicings Total)
* **FDN 8x8** (*Room, Chamber, Hall, Cathedral*): Colorless 8-line paraunitary Feedback Delay Network with 4-stage true-stereo input diffusion, 8-tap stratified velvet-noise early scatterer, length-proportional 2-band HF/LF damping, and time-varying Cayley–Givens orthogonal matrix rotations.
* **Dattorro (v2.3)** (*Plate, Vintage 80s, Lush, Shimmer*): Upgraded 4-branch Hadamard-coupled figure-8 tank with 4-point Hermite cubic interpolation, transient-aware input conditioning, sample-rate independent 2-band damping, zero-cost multi-tap stereo extraction, transparent high-threshold soft-limiting, a 7 Hz tank DC blocker, and 8 kHz smoothed octave shimmer.
* **Non-Lin 64** (*Gated, Reverse, Bloom, Early ER*): 64-tap (32 stereo pairs) stratified velvet-noise multi-tap engine with independent L/R polarities, per-mode RMS energy normalization, and 4-zone cascaded air absorption.

### Era Color Stage
* **1970s:** Analog transformer harmonic saturation (`tanh`) paired with an 11 kHz 1-pole warmth roll-off.
* **1980s:** Vintage 12-bit DAC quantization paired with a 14 kHz reconstruction filter.
* **Modern:** Transparent, uncolored 32-bit floating-point signal path.

### Analog Control Section (12 Knobs)

Each knob uses tailored response curves (`NormalisableRange` skew) and per-engine DSP scaling so every control feels musical across all three topologies:

* **PRE-DELAY (`0.0 – 250.0 ms`, skewed toward short times):** Delays the dry stereo signal feeding the reverb engine via smoothed 4-point Hermite fractional delay lines (`25 ms` slew) to separate direct transients from the early reflections without pitch glitches during automation.
* **DECAY (`0.15 – 20.0 s`, skewed toward `0.5 – 4.0 s`):**
  * **FDN 8x8:** Sets the exact mid-band $T_{60}$ decay time by calculating per-line feedback gains $g_i = 10^{-3 L_i / T_{60}}$ matched to each delay line's round-trip length (plus automatic input gain compensation at long tails).
  * **Dattorro:** Sets the loop $T_{60}$ across the 4-branch figure-8 tank (clamped safely to `0.962` max feedback, or `0.86` in *Shimmer* mode to balance octave regeneration). Holding **CC 64** overrides Decay to `20.0 s`.
  * **Non-Lin 64:** Scales the non-linear tap window duration alongside `SIZE` via $	ext{clamp}((0.12 + 0.14 \cdot 	ext{Decay}) \cdot 	ext{Size},\; 0.08	ext{ s},\; 1.45	ext{ s})$, smoothly slewed over `25 ms`.
* **SIZE (`0.40x – 2.00x`, linear):** Multiplies the virtual room dimensions on top of the active sub-mode's base scale (`30 ms` slew in FDN/Dattorro; `25 ms` window slew in Non-Lin 64):
  * **FDN 8x8:** Scales the 8 main delay lines (`29.7–73.9 ms`) around the sub-mode multiplier (*Room* `0.62x`, *Chamber* `0.85x`, *Hall* `1.15x`, *Cathedral* `1.55x`).
  * **Dattorro:** Scales both the tank all-pass diffusers (`11.3–17.3 ms`) and main tank delays (`48.9–64.3 ms`) around the sub-mode multiplier (*Plate* `0.88x`, *Vintage 80s* `1.05x`, *Lush* `1.35x`, *Shimmer* `1.45x`).
  * **Non-Lin 64:** Stretches or compresses the 64-tap velvet-noise time window (`80 ms` to `1.45 s` total span).
* **DIFFUSION (`0.00 – 1.00`, linear):** Controls echo density build-up at the input and inside the feedback network:
  * **All Engines:** Scales the feedback coefficients of the true-stereo 4-stage cascaded all-pass input diffuser (`4.77–13.21 ms` prime-offset L/R chains).
  * **FDN 8x8:** Also controls an equal-power blend into the 8-tap stratified velvet-noise pre-scatterer and increases the base rotation angles of the Cayley–Givens mixing matrix.
  * **Dattorro:** Also scales the internal tank all-pass diffuser feedback gain (`0.32` to `0.58`).
* **DAMPING (`500 – 18,000 Hz`, logarithmic):** Controls high-frequency absorption inside the reverb tail:
  * **FDN 8x8 & Dattorro:** Sets the 1-pole low-pass shelf cutoff and computes length-proportional high-frequency $T_{60}$ attenuation per delay line so shorter lines do not over-darken relative to longer lines.
  * **Non-Lin 64:** Drives a 4-stage cascaded Horner low-pass chain across four chronological tap zones (earliest 8 pairs pass through 1 filter pole; latest 8 pairs pass through 4 poles for realistic progressive air absorption).
* **BASS DAMP (`0.00 – 1.00`, linear):** Controls low-frequency energy buildup in the tail:
  * **FDN 8x8 & Dattorro:** Applies a length-proportional 1-pole low-shelf cut (`250 Hz` crossover in FDN 8x8; `220 Hz` in Dattorro) inside each feedback loop, shortening low-end $T_{60}$ up to `5.5x` faster than mid-band decay at `1.00`.
  * **Non-Lin 64:** Subtracts a 1-pole low-pass sidechain from the summed multi-tap output to tighten low-end bloom.
* **LOW CUT (`20 – 1,000 Hz`, skewed):** Post-engine 1-pole high-pass filter applied to the stereo wet signal after the Era Color stage to keep sub-bass and low-mid mud out of the mix.
* **HIGH CUT (`1,000 – 20,000 Hz`, skewed):** Post-engine 1-pole low-pass filter applied to the stereo wet signal for final top-end air shaping.
* **MOD RATE (`0.05 – 4.00 Hz`, skewed toward slow rates):** Sets the master speed for prime-ratio quadrature oscillators inside each engine:
  * **FDN 8x8:** Drives 8 delay-line chorus LFOs (`0.85x–1.13x` ratios) plus 4 time-varying Cayley–Givens matrix rotation LFOs (`0.41x–1.13x` ratios).
  * **Dattorro:** Drives 4 branch quadrature LFOs (`0.73x, 1.00x, 1.37x, 1.61x` ratios) summed with two slow incommensurate drift oscillators (`0.113 Hz` and `0.179 Hz`) to eliminate periodic pitch warble.
  * **Non-Lin 64:** Drives 4 multi-phase quadrature LFOs (`0.79x, 1.00x, 1.27x, 1.53x`) assigned across interleaved velvet-noise taps.
* **MOD DEPTH (`0.00 – 1.00`, linear):** Scales delay-line pitch excursion and matrix motion:
  * **FDN 8x8:** Scales delay modulation up to `1.8 ms` alongside time-varying orthogonal matrix rotation depth (`0.35` rad) for lush chorus without detuning.
  * **Dattorro:** Scales main tank delay excursion up to `2.4 ms` and tank all-pass excursion up to `0.75 ms` via 4-point Hermite interpolation.
  * **Non-Lin 64:** Scales L/R opposing tap jitter up to `±1.8 ms`, automatically tapered to zero near the hard cutoff edges of *Gated* and *Reverse* modes to prevent boundary clicks.
* **WIDTH (`0.00 – 1.50`, linear):** Post-EQ Mid/Side stereo width control (`20 ms` slew). `0.00` sums the wet reverb to mono, `1.00` preserves the engine's native stereo field, and `1.50` widens the side channel by `+50%`.
* **MIX (`0.00 – 1.00`, linear):** Equal-power trigonometric dry/wet crossfade ($	ext{Dry} = \cos(rac{\pi}{2} m)$, $	ext{Wet} = \sin(rac{\pi}{2} m)$, `20 ms` slew) that avoids the `-3 dB` to `-6 dB` center dip of linear crossfades (`0.00` = 100% dry, `1.00` = 100% wet).

### Preset Browser & Hardware UI
* **210 Factory Presets** across 12 categories (`All`, `Rooms`, `Chambers`, `Plates`, `Gated (80s)`, `Shimmer`, and more), plus custom **User Preset** saving (`SAVE`), `<` / `>` category stepping, and `INIT` reset.
* **Vintage Hardware Faceplate:** Brushed brass & antique ivory nameplate, walnut side cheeks, illuminated LED topology/voicing/era switches, fluted knobs, and a real-time 60 FPS amber phosphor tail visualizer.

---

## MIDI Control & Automation

Triple-Verb supports both **DAW host automation / DAW MIDI Learn** (for every knob and switch) and **direct MIDI input** for continuous controllers, sustain-pedal freeze, and Program Change preset switching—without flooding your DAW's automation list with unused MIDI CC parameters.

| MIDI Message | Target Control / Action | Range / Behavior |
| :--- | :--- | :--- |
| **CC 1** | Mod Depth (Mod Wheel) | `0.00` – `1.00` |
| **CC 14** | Engine Topology | `FDN 8x8` / `Dattorro` / `Non-Lin` |
| **CC 15** | Voicing / Sub-Mode | `Mode 1` – `Mode 4` |
| **CC 16** | Era Color | `1970s` / `1980s` / `Modern` |
| **CC 20** | Pre-Delay | `0.0` – `250.0 ms` |
| **CC 21** | Decay | `0.15` – `20.0 s` |
| **CC 22** | Size | `0.40x` – `2.00x` |
| **CC 23** | Diffusion | `0.00` – `1.00` |
| **CC 24** | Damping | `500` – `18,000 Hz` |
| **CC 25** | Bass Damp | `0.00` – `1.00` |
| **CC 26** | Mod Rate | `0.05` – `4.00 Hz` |
| **CC 27** | Low Cut | `20` – `1,000 Hz` |
| **CC 28** | High Cut | `1,000` – `20,000 Hz` |
| **CC 29** | Width | `0.00` – `1.50` |
| **CC 64** | Sustain Pedal Freeze | `>= 64` holds `20.0 s` infinite tail; `< 64` releases |
| **CC 91** | Mix (GM Reverb Send) | `0.00` – `1.00` |
| **Program Change** | Load Preset | Selects preset `0` – `N-1` (Factory + User presets) |

---

## Cloud Build (GitHub Actions)

The included workflow (`.github/workflows/build-vst3.yml`) builds universal macOS (Apple Silicon + Intel), Windows, and Linux binaries automatically:

1. Push changes to `main` (or open the **Actions** tab and manually run **Build VST3 & AU**).
2. Download the compiled artifact for your OS (`Triple-Verb-windows-latest`, `Triple-Verb-macos-latest`, or `Triple-Verb-ubuntu-latest`).
3. Copy the `.vst3` (or `.component` on macOS) bundle into your system plug-in folder:
   * **Windows:** `C:\Program Files\Common Files\VST3\`
   * **macOS:** `/Library/Audio/Plug-Ins/VST3/` (or `Components/` for AU)
   * **Linux:** `~/.vst3/`

---

## Local Build (CMake + JUCE 8)

Requires CMake 3.22+ and a C++17 compiler (JUCE 8.0.4 is fetched automatically during configuration):

```bash
cmake -B build -DCMAKE_BUILD_TYPE=Release
cmake --build build --config Release --target TripleVerb_VST3 --parallel
```

To build the Standalone app as well, omit `--target TripleVerb_VST3` or use `--target TripleVerb_Standalone`.
