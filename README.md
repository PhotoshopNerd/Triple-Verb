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
* **Time & Space:** `Pre-Delay` (0–250 ms), `Decay` (0.15–20.0 s), `Size` (0.4x–2.0x), `Diffusion` (0–100%).
* **Tone & Damping:** `Damping` (500 Hz–18 kHz), `Bass Damp` (0–100%), `Low Cut` (20 Hz–1 kHz), `High Cut` (1 kHz–20 kHz).
* **Modulation & Output:** `Mod Rate` (0.05–4.0 Hz), `Mod Depth` (0–100%), `Width` (0–150% Mid/Side), `Mix` (0–100% equal-power dry/wet).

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
