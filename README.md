# VoidMath

**Voidmath** is a standalone 64-voice granular synthesizer and chaotic dark-ambient generator built specifically for the **Anbernic RG35XX Plus** (640×480, ARM64 / Knulli / muOS).

<img width="640" height="480" alt="voidmath_index" src="https://github.com/user-attachments/assets/49f25845-4321-44dc-bd26-9dd483043e98" />


Inspired by hardware chaos synths and tactile groovebox interfaces, Voidmath combines a real-time granular engine with 3D strange attractors, internal drone/FM sound sources, a WAV sample browser, and a lush dark shimmer reverb.

---

## Features

<img width="640" height="480" alt="voidmath_p2" src="https://github.com/user-attachments/assets/c21a0af7-0bf2-4baa-a2b0-c537ba2fab7b" />



* **64-Voice Granular Engine:** Real-time ring buffer (up to 8 seconds) with Hermite cubic interpolation, Hann/Tukey/Triangle grain envelopes, reverse grain probability, stereo spread, and `1/sqrt(N)` density gain compensation.
* **4 Mathematical Chaos Attractors:** Real-time differential equation solvers (**Aizawa**, **Lorenz**, **Rössler**, **Thomas**) with 3D phase-portrait visualization and an X/Y/Z modulation matrix routed to Position, Quantized Pitch, Density, Filter Cutoff, or Pan.
* **Musical Scale Quantizer:** Locks chaotic pitch modulation to *Chromatic*, *Dorian*, *Lydian*, *Minor Pentatonic*, *Fifths*, or *Phrygian* scales.
* **Internal Sources & WAV Sample Browser:** Built-in 4-oscillator drone, dark FM engine, and sub-noise generator, plus a built-in browser for loading 16-bit PCM `.wav` files from `samples/` (with automatic resampling to 44.1 kHz).
* **Filter & Dual-Tap Shimmer Reverb:** Stereo State-Variable Filter (`LP24` / `BP12` / `HP24`) followed by a Schroeder reverb with a click-free dual-tap octave shimmer loop, DC-blocker, `tanh` soft-saturation, and brickwall limiter.
* **3-Second Smooth Morphing Randomizer:** Smart dark-ambient patch generator (`Y`) with a 1.5s fade-out, silent buffer reseed, and 1.5s fade-in.
* **100 Preset Slots:** Persistent memory stored in `voidmath.dat` with `*` markers for user-modified slots.

---

## Controls (Anbernic RG35XX Plus)

| Button / Combo | Action |
| :--- | :--- |
| **D-Pad** | Navigate tabs and parameter grid (8×2 knobs) |
| **L1 / R1** | Adjust selected parameter or switch selector option |
| **SELECT + L1 / R1** | Fast parameter adjustment |
| **B + L1 / R1** | Fine parameter adjustment |
| **L2 / R2** | Switch between Page 1 (`MAIN + MATH`) and Page 2 (`SRC + FX`) |
| **A** | Reseed ring buffer / Reset attractor orbit / Open WAV Browser (on `WAV_SEL`) |
| **X** | Toggle buffer `FREEZE` / `LIVE` |
| **SELECT + X** | Open WAV Sample Browser (`samples/`) |
| **Y** | Smart Randomize (3-second smooth crossfade morph) |
| **SELECT + Y** | Quick-save patch to current preset slot (`*`) |
| **START** | Open Preset Memory Manager (`00..99`) |
| **VOL+ / VOL-** | Adjust master output volume (`0%..100%`) |
| **SELECT + VOL+** | Save lossless `640×480` screenshot (`shot_XXX.bmp`) |
| **SELECT + L2 / R2** | Cycle UI frame rate (`10 / 20 / 30 / 60 FPS`) |
| **MENU** or **SELECT + START** | Exit to frontend |

---

## Installation (Knulli / muOS)

1. Download the latest `Voidmath-RG35XXPlus-ARM64` release archive from **Releases** or **Actions**.
2. Copy `Voidmath.sh` and the `Voidmath/` folder to your SD card under `roms/ports/`:
   ```text
   roms/ports/
   ├── Voidmath.sh
   └── Voidmath/
       ├── Voidmath
       └── samples/
           └── your_pad.wav
   ```
3. *(Optional)* Place any **16-bit PCM WAV** files (mono or stereo, 8–96 kHz, up to 20 seconds) into `roms/ports/Voidmath/samples/`.

<img width="640" height="480" alt="voidmath_files" src="https://github.com/user-attachments/assets/f8ca4716-e82f-49fa-9236-d75ff1b081b4" />

   
5. Refresh your game list in Knulli and launch **Voidmath** from the **Ports** section.

---

## Building from Source

The repository includes a GitHub Actions workflow (`.github/workflows/build.yml`) that cross-compiles the binary for `aarch64` inside an `ubuntu:22.04` container.

To build manually on Linux with `g++-aarch64-linux-gnu` and `libsdl2-dev:arm64` installed:

```bash
make
```
