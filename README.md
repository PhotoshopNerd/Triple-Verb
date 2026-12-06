# TRIPLE-VERB — by REDTAILS AUDIO LAB

A JUCE 8 / C++17 stereo reverb VST3 plugin featuring three distinct reverberation engines, vintage era coloration, 210 factory presets, and an upscale vintage analog faceplate.

## Features
- **3 Reverb Engines**:
  - **FDN 8x8**: 8-line Hadamard orthogonal feedback delay network (Room, Chamber, Concert Hall, Cathedral).
  - **Dattorro**: Figure-8 cross-coupled stereo tank (Plate, Vintage 80s, Lush Ambient, Shimmer).
  - **Non-Lin 64**: 64-tap non-linear multi-tap engine (Gated, Reverse, Bloom, Early Reflections).
- **Era Color Stage**: 1970s Analog Transformer Warmth, 1980s 12-Bit Digital Grit, Modern Clean.
- **210 Factory Presets** across 12 categories + User Preset saving.
- **Upscale Vintage Hardware UI**: Brushed brass & antique ivory nameplate, fluted bakelite knobs, walnut side cheeks, illuminated LED switches, and a real-time 60 FPS amber phosphor tail visualizer.

## Cloud Build (GitHub Actions)
1. Upload the contents of this repository to GitHub.
2. Open the **Actions** tab and run **Build Triple-Verb VST3**.
3. Download your compiled **Windows**, **macOS**, or **Linux** `.vst3` bundle from the workflow Artifacts.

## Local Build (CMake + JUCE 8)
```bash
cmake -B build -DCMAKE_BUILD_TYPE=Release
cmake --build build --config Release --target TripleVerb_VST3 -j 4
```
