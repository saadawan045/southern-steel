# Southern Steel

A guitar amp plugin (VST3, Windows) with eleven tones inspired by Dimebag Darrell's records: nine Pantera albums, Damageplan's *New Found Power* and *Rebel Meets Rebel*.

![Southern Steel](docs/v5.2.0.png)

## How accurate are the tones?

They are informed approximations. No one has published Dime's exact settings per album, and the album targets in `Source/Presets.h` are **estimates, not measurements of the records**. The index card in the plugin says how good the evidence is for each album. *Far Beyond Driven* (three Randalls at once) and *Reinventing the Steel* (RG100, one SM58) are the best documented; the 1980s albums and *Rebel Meets Rebel* have no documented rig.

To get closer to a record, open the **Match** unit and load a song from the album (WAV, FLAC or MP3 that you own). The plugin listens to the sides of the stereo mix, where double-tracked guitars usually sit, and fits its EQ to them. **Refine** then fits it to your own guitar while you play the same riff. It matches EQ only, not gain or playing.

![Match](docs/match.png)

## Install

1. **[Download the latest version](https://github.com/saadawan045/southern-steel/raw/main/releases/Southern-Steel-v5.2.0.zip)** (v5.2.0, 2.4 MB) and unzip it. Older versions are in [`releases/`](releases/).
2. Copy `Southern Steel.vst3` into `C:\Program Files\Common Files\VST3`.
3. Rescan plugins in your DAW.

## Listen

[`demos/All albums back to back.wav`](demos/) plays one riff through every album in release order (rendered with v5.0.0). The rest of `demos/` has each album on its own. `demos/Your squeals/` compares pinch harmonics before and after v5.0.0. The files in `demos/Your playing/` were rendered with v2.0.0.

## Use

- **Setlist:** click an album to load its tone.
- **Pedalboard:** the signal runs left to right, from the guitar to the speakers. Drag units to reorder them. The footswitches turn them on and off.
- **IN meter:** aim for your loudest peaks to reach the green mark (-8 dB).
- **Squeal:** lifts pinch harmonics and leaves ordinary notes alone.
- **Noise gate:** stop playing for a second or two. The gate learns how noisy your guitar is and sets itself just above that, and the hum filter notches out steady hum. *Hum + Squeal* also catches a lone, loud whistle.
- **Doubler:** switch it off if you record two takes and pan them yourself.

For live use, choose an ASIO driver and a 128-sample buffer, and open the plugin window once before the set.

## Build

Needs Visual Studio 2022 Build Tools (C++ and CMake) and [JUCE 8.0.15](https://github.com/juce-framework/JUCE/releases/tag/8.0.15).

```
build.bat <JUCE folder> <short build folder>
```

Keep the build folder path short; Windows path limits apply.

## Test

The build also makes `SteelCheck.exe`:

```
SteelCheck "<path to Southern Steel.vst3>" <output folder>     full check
SteelCheck --stage hum    <dry guitar.wav> <start seconds>     hum filter
SteelCheck --stage buzz   <dry guitar.wav> <start seconds> <idle noise.wav> <first album> <last album>
SteelCheck --stage faults <dry guitar.wav> <start seconds>     breaks every unit on purpose
SteelCheck --stage rates  <dry guitar.wav> <start seconds>     sample rates, buffers, restarts
SteelCheck --stage soak   <dry guitar.wav> <minutes> <seed>    long simulated sessions
SteelCheck --stage live   <dry guitar.wav> <seconds> <seed> -1 <buffer>
```

## Layout

| Path | What it is |
|---|---|
| `Source/Engine.h` | Audio engine: amps, cabinets, effects, fault recovery |
| `Source/HumHunter.h` | Finds hum while you are not playing |
| `Source/Match.h` | Record matching |
| `Source/Presets.h`, `Curves.h` | The eleven tones |
| `Source/Editor.cpp` | Interface |
| `Tests/` | Checks and stress tests |
| `releases/` | The plugin as it was at each version |

See [CHANGELOG.md](CHANGELOG.md) for the timeline.

## Licence

Southern Steel is free software under the [GNU AGPLv3](LICENSE): you may use, change and share it, and anything you distribute that is built on it must stay open under the same licence.

## Credits

Built with [JUCE](https://juce.com), used here under the AGPLv3. Written with Claude Code. Not affiliated with or endorsed by Pantera, the Abbott estate, Randall, Dunlop/MXR, Furman, Krank or Shure.
