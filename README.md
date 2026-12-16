# Flehr 1.0 + FlehrFX 1.0

Free plugins for Windows (VST3, 64-bit). Made by [Sawdat](https://soundcloud.com/sawdat), 2027.

**Flehr** is a synth where you grow a sound instead of programming it. A seed grows a plant, and every branch of the plant is part of the sound.

**FlehrFX** is Flehr's six effects as an effect plugin you can put on any track.

## Download

[Flehr-Windows-x64.zip](https://github.com/Flourishnoursa/Flehr/releases/latest/download/Flehr-Windows-x64.zip)

## Install

1. Unzip.
2. Copy `Flehr.vst3` and `FlehrFX.vst3` to `C:\Program Files\Common Files\VST3`.
3. Rescan plugins in your DAW. Flehr is an instrument; FlehrFX is an effect.

`Flehr.exe` and `FlehrFX.exe` run without a DAW.

## Flehr

- **GROW** grows a new plant from a random seed. **MUTATE** grows from a nearby seed and keeps the branches you edited. **PRUNE** cuts the plant back one season.
- **Seasons**: Sprout (2 branches), Young (3), Grown (5) and Bloom (6). A bigger plant is a fuller sound.
- **Branches**: each one is a saw, square, FM, noise, pluck or sub voice. Each has pitch, level, spread, cutoff and wobble controls. Click a branch on the plant to edit it.
- **Growth envelope**: drag its points to set attack, decay, sustain and release.
- **Garden**: seven ready-grown plants.
- **Root from audio**: drop in a sound (or click the box to choose one). Flehr grows the plant that sounds closest to it and shows how close the match is.
- **Nature controls**:
  - WIND moves the sound.
  - SOIL adds warmth.
  - SUN sets the brightness.
  - RAIN adds space.
  - MUTATION makes every key a slightly different sibling of the plant.
  - Also GLIDE, VOICES and VOLUME.
- **FX tab**: the six FlehrFX effects. They follow the plant's season.

## FlehrFX

The six effects, in chain order:

| Effect | What it does | Controls |
|---|---|---|
| ROOTS | Saturation and sub | drive, sub, tone |
| VINE | Chorus | rate, depth, width |
| BREEZE | A filter that sways with the tempo | cutoff, resonance, sway |
| POLLEN | Grain delay | time, scatter, feedback |
| CANOPY | Reverb | size, damp, bloom |
| THORN | Bit crusher | bits, rate, grit |

- Every effect has an on/off switch and a mix control.
- Drag the chips in the chain strip to change the order.
- **SEASON** scales all six effects at once.
- **GROW** and **MUTATE** make new settings from a seed.

## Build from source

You need CMake 3.22 or newer and Visual Studio 2022 or newer. Run `build_windows.bat`. JUCE 8.0.9 downloads automatically.

Fonts are Barlow (SIL Open Font License).
