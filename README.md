![Japan Time faceplate: a black 2U rack unit with power and W/C distribution switches, a rising-sun emblem, a lock lamp and word clock lamps from 44.1 to 192 kHz](docs/faceplate.png)

# Japan Time

A mastering plugin by **wavRely**, modelled on what engineers report hearing from the Abendrot Everest 701 master clock.
VST3, CLAP, LV2 and standalone. Version 1.1.2.

**[Read the full manual](MANUAL.md)** · **[Download the Windows and Linux builds](builds)**

> **Independent project.** Japan Time is not made, endorsed or approved by Abendrot and is not affiliated with it. "Abendrot"
> and "Everest 701" belong to their owner and are used here only to say what the plugin was modelled on. It contains no
> Abendrot schematics, code or recordings, and it has never been compared with a real 701.

## Read this first

A plugin cannot re-clock a converter. It only sees samples, after the clock has done its work. The 701's schematic is not
public either, so nobody can honestly offer a circuit copy. Japan Time therefore has two parts:

1. **The clock itself**, simulated from the published phase noise. At its true level it changes a master by about
   -140 dBFS, which is inaudible.
2. **The voicing**, which is what you hear. It is a set of design choices aimed at the listening reports below.

## What has been tested

| Build | Tested | Not tested |
|---|---|---|
| Windows VST3 | pluginval at its strictest level without its window tests, and a separate test host that opens the window. Both ran under Wine. | Real Windows, Pyramix |
| Linux VST3 | pluginval at its strictest level and Steinberg's validator | |
| CLAP, LV2 | They build | Running in a host |
| macOS | Nothing: no Mac build has been made yet | Everything |

## Installing

Download the zip for your system from [`builds/`](builds) and unzip it.

| System | Copy | To |
|---|---|---|
| Windows, Pyramix | the whole `Japan Time.vst3` folder | `C:\Program Files\Common Files\VST3` |
| Windows, CLAP | `Japan Time.clap` | `C:\Program Files\Common Files\CLAP` |
| Linux | `.vst3`, `.clap`, `.lv2` | `~/.vst3`, `~/.clap`, `~/.lv2` |

Then rescan plugins. The builds are unsigned, so Windows may ask you to confirm the first launch of the standalone app.

## What is in this repository

| Folder | Contents |
|---|---|
| `Source` | The plugin. `ClockEngine.h` is the whole sound engine, with each part marked documented, inferred or design. |
| `Resources` | The rendered faceplate, one image per lamp and switch position, and the panel lettering |
| `art` | The Blender/Cycles script that renders the faceplate |
| `tests` | Engine measurements, host tests and the saved-session check |
| `cross-windows` | How the Windows build was made on Linux |
| `builds` | Ready-to-install Windows and Linux builds |

## Building from source

    cmake -B build -DCMAKE_BUILD_TYPE=Release
    cmake --build build --config Release --parallel

This needs CMake 3.22 and Visual Studio 2022, Xcode, or GCC. JUCE and the CLAP wrapper download by themselves. On a Mac it
also builds an Audio Unit. `.github/workflows/build.yml` does the same on GitHub's machines. To re-render the panel:

    pip install bpy pillow numpy
    python3 art/render_faceplate.py renders 2400 160
    python3 art/prepare_gui_assets.py renders Resources

The supplied Windows files were cross-compiled on Linux with clang-cl and Microsoft's libraries. That build carries a few small
changes to JUCE, listed in `cross-windows/juce-changes.patch`. The one that affects this plugin is a 60 Hz repaint fallback for displays that report no vertical blank.

## Licence

Copyright (C) 2026 wavRely. Japan Time is free software under the [GNU Affero General Public License, version 3](LICENSE).
It comes with no warranty. Third-party parts are listed in [LICENSE-NOTES.md](LICENSE-NOTES.md).
