# Syphon Filter Recompiled
Static recompilation of **Syphon Filter** (USA v1.1, SCUS-94240) built on
[psxrecomp](https://github.com/mstan/psxrecomp), using the fork
[thypirate/psxrecomp](https://github.com/thypirate/psxrecomp) for this game's fixes.

> [!WARNING]
> **Work in progress.** This is an unofficial port and there is no release yet. The project has only just started:
> the disc is identified, but the game does not build or boot yet. You need your own copy of the game, which is
> not included. A BIOS dump of your own console is recommended; without one the free OpenBIOS is used.

<p align="center">
  <img src="assets/sf1-georgia-street-gameplay.jpg" alt="Gabe Logan on Georgia Street by a burning police car, running in the recompiled port at 16:9" width="800"><br>
  <sub>Screenshot of the recompiled port (Georgia Street, 16:9, 4x internal resolution). Syphon Filter © Sony Interactive Entertainment LLC.</sub>
</p>

# Status

- **Disc identified**: USA v1.1 (SCUS-94240). The build checks the dump's checksum and refuses other versions.
- **Next**: first build and boot to the title screen, then every mission playable, then the features of the
  [Syphon Filter 2](https://github.com/thypirate/syphon-filter-2-recomp) and
  [Syphon Filter 3](https://github.com/thypirate/syphon-filter-3-recomp) ports.

# Features

None yet. The plan is the same feature set as the Syphon Filter 2 and 3 ports (high resolution, widescreen,
60 fps Smooth Motion, smooth graphics, colour presets, cleaner movies, smarter camera, analog stick, right-stick
camera, mouse aim, remapping), set in the game's launcher.

|           |             |
| --------- | ----------- |
| Players   | 1           |
| Region    | USA         |
| Discs     | 1           |
| Publisher | 989 Studios |
| Year      | 1999        |

# How to play

You need:

- **Your own copy of Syphon Filter** (USA v1.1, SCUS-94240), dumped as BIN + CUE.
- **Recommended: an SCPH-1001 BIOS** dumped from your own console. Without one, the bundled
  [OpenBIOS](https://github.com/grumpycoders/pcsx-redux) (a free PS1 BIOS) is used.

There is no release yet. Releases will be **build kits**, not the game: the source plus a launcher that builds the
game on your computer from your own disc. A kit holds no game code, disc data or Sony BIOS.

# Build from source

For development. On Windows, in Git Bash, with the retcomm `cmake-clang-v1` toolchain pack:

```bash
git submodule update --init --recursive
source ~/.local/share/retcomm/toolchains/cmake-clang-v1/latest/env.sh
./psxrecomp/tools/ci/build_emitters.sh --build-dir build-win-recompiler
export PSXRECOMP_GAME="$PWD/build-win-recompiler/psxrecomp-game.exe" PSXRECOMP_BIOS="$PWD/build-win-recompiler/psxrecomp-bios.exe"
python psxrecomp/psxrecomp_cli.py generate --config game.toml --project-root . \
  --disc "disc/Syphon Filter (v1.1).cue" --bios bios/SCPH1001.BIN
# Configures, builds, and stages overlay_toolchain/ beside the runtime so
# streamed overlays can be compiled to native code (a bare cmake build
# skips that stage and leaves every overlay gap interpreted).
python psxrecomp/psxrecomp_cli.py rebuild --config game.toml --project-root . --build-dir build-win --no-pgo
build-win/SyphonFilter_Recompiled.exe
```

Put your dumps in `disc/` and `bios/` first (both are gitignored). `generated/`, the game code recompiled from
your disc, stays on your machine and is never committed.

Cover art for a source build goes in `build-win\artwork\SCUS-94240\`. A file with `front` in its name is shown
first.

# Folder structure

```text
syphon-filter-1-recomp/
├── game.toml, game_options.toml   title config: disc identity, video defaults, options
├── symbols.toml, psx_symbols.h    names of identified game routines and addresses
├── seeds/, codegen_setup.*        recompiler inputs (function entry points)
├── catalog_identity.json, disc_probe.json, .recomp.json   disc identity from the scaffold's probe
├── mods/preloaded/                option packages, one per feature (Mods page in the launcher)
├── assets/                        the app icon and the README screenshot
├── packaging/                     release recipe and player instructions
├── scripts/                       packaging scripts
├── tools/                         symbol sync, app icon build (tools/icon, see assets/ICON_SOURCE.md)
├── psxrecomp/                     the framework (submodule: thypirate/psxrecomp fork)
├── recomp-ui/                     the launcher (submodule: thypirate/recomp-ui fork)
└── VERSION                        base version
```


# Legal

This port's own code (everything outside `psxrecomp/` and `recomp-ui/`) is licensed under the
[PolyForm Noncommercial License 1.0.0](LICENSE), the same license as the
[PSXRecomp](psxrecomp/LICENSE) framework it is built on; PSXRecomp's
[additional permissions](psxrecomp/PERMISSIONS.md) (free access, voluntary
donations) apply to it. Releases must be free to download and play. Syphon Filter
and its artwork are © Sony Interactive Entertainment; no game data is included.

You must own the original game. Disc images under `disc/` are gitignored and
must never be committed. Retail BIOS dumps are not redistributed and no C
derived from one may be committed; releases run on the bundled MIT OpenBIOS.


# Credits

- **Syphon Filter**: developed by Eidetic (now Bend Studio) and published by 989 Studios.
  © Sony Interactive Entertainment. No game data is included in this project
  (see the disclaimer below).
- **[PSXRecomp](https://github.com/mstan/psxrecomp)** by mstan: the static recompilation framework this port is
  built on. This game's framework fixes live in the [thypirate/psxrecomp](https://github.com/thypirate/psxrecomp)
  fork.
- **[recomp-ui](https://github.com/RetroPortingToolKit/recomp-ui)**: the launcher, used through the
  [thypirate/recomp-ui](https://github.com/thypirate/recomp-ui) fork.
- **[OpenBIOS](https://github.com/grumpycoders/pcsx-redux)** from the PCSX-Redux project: the free PS1 BIOS
  bundled with releases.
- **[Beetle PSX](https://github.com/libretro/beetle-psx-libretro)** (Mednafen): the reference emulator the
  recompiled game is tested against.
- **[Ghidra](https://github.com/NationalSecurityAgency/ghidra)** and **[REA](https://github.com/morluto/rea)**:
  reverse engineering of the game's code.
- **[Syphon Filter PC](https://github.com/Madxbio97/SF-pc-port)** by Madxbio97: an earlier PC port of the same
  disc. Its published research notes were used as leads, each checked against the disc; none of its code is used.
- **[SDL3](https://github.com/libsdl-org/SDL)**, libchdr, zlib, libwebp, toml11, stb_image, xxHash, json11,
  TinyCC and the other libraries listed in
  [psxrecomp/THIRD_PARTY_ATTRIBUTION.md](psxrecomp/THIRD_PARTY_ATTRIBUTION.md).


# Disclaimer

This is a ai-assisted human-led project, meaning the code, framework fixes and reverse engineering analysis are largely ai-written but i always test the builds and features to make sure the game runs 100% with no issues.
