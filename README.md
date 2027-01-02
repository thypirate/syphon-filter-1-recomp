# Syphon Filter Recompiled

Static recompilation of **Syphon Filter** (USA v1.1, SCUS-94240) built on
[psxrecomp](https://github.com/mstan/psxrecomp), using the fork
[thypirate/psxrecomp](https://github.com/thypirate/psxrecomp) for this game's fixes.

> [!NOTE]
> Unofficial port (latest release:
> [v0.6.2](https://github.com/thypirate/syphon-filter-1-recomp/releases/tag/v0.6.2)). **The whole game is playable
> from start to finish.** You need your own copy of the game, which is not included. A BIOS dump of your own console
> is recommended; without one the free OpenBIOS is used.

<p align="center">
  <img src="assets/sf1-georgia-street-gameplay.jpg" alt="Gabe Logan on Georgia Street by a burning police car, running in the recompiled port at 16:9" width="800"><br>
  <sub>Screenshot of the recompiled port (Georgia Street, 16:9, 4x internal resolution). Syphon Filter © Sony Interactive Entertainment LLC.</sub>
</p>

# Status

- **Playable from start to finish**: all 20 campaign levels, from the first mission to the ending.
- **Boots** through the fast high-level BIOS path or a full boot with a real SCPH-1001 BIOS. It reaches the title
  screen and the attract demo, and plays the typed briefings and the mission movies.
- **Native code**: the boot executable is recompiled in full, and the overlays are compiled to native code too. In a
  run through all 20 levels, nothing was left to the interpreter.
- **Controller**: DualShock analog stick. Save states work.
- **Disc check**: USA v1.1 (SCUS-94240). The build checks the dump's checksum and refuses other versions.
- **Released**: [v0.6.2](../../releases/tag/v0.6.2), build kits for Windows, Linux and macOS.

# Features

The features of the [Syphon Filter 2](https://github.com/thypirate/syphon-filter-2-recomp) and
[Syphon Filter 3](https://github.com/thypirate/syphon-filter-3-recomp) ports. You set them in the launcher, and most
of them in the in-game menu too:

- **High resolution**, windowed or fullscreen.
- **Widescreen up to 21:9** in gameplay (16:9 by default). Story movies fill the screen width.
- **60 fps Smooth Motion**: gameplay looks like 60 fps, while the game runs at its original speed.
- **Smooth graphics**: no more PS1 wobble or warped textures.
- **Smarter camera**: it no longer looks through walls, and walls and floors next to it stay drawn.
- **Look settings**: stable texture filtering, fine dither, a polish shader and cleaner movies.
- **In-game menu** in the game's style (F10, Ctrl+L or Select+L3): display, graphics, audio, game and system
  pages. The full menu needs OpenGL; other renderers keep the small menu.
- **Right-stick camera**, optional.
- **Mouse aim and remappable controls**, both optional.
- **Notice of a new version** in the launcher. The launcher tells you when a new version is out. It asks GitHub at most
  once a day and downloads nothing. GitHub sees your internet address, as with every visit. You can turn it
  off under Settings, General.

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

- Windows 10 or later (64-bit) and about 3 GB of free disk space. Linux and macOS kits are also available. The macOS
  kit was played on an Apple M1 (first mission, with an earlier version); the Linux kit is untested for this game.

Get the newest build kit from the [Releases](../../releases) page (Windows:
`SyphonFilter-vX.Y.Z-windows-x64-build-kit.zip`). A kit is not the game: it is the source plus a launcher that builds
the game on your computer from your own disc. It holds no game code, disc data or Sony BIOS.

1. Extract the kit to a short folder, such as `C:\SF1`.
2. Double-click **`SyphonFilter.exe`**. The first start downloads the build tools once (about 200 MB, with their own
   Python).
3. Press **Browse** and choose your disc's `.cue` file. A BIOS is optional.
4. Press **Generate & rebuild**. It checks the disc, builds the game in a few minutes, then starts it.
5. To play again, double-click `SyphonFilter.exe`.

A disc that is not the expected dump stops the build and changes nothing. `Build_From_Disc.cmd` in the kit runs the
same build from a console window. It needs Python, or uses the one the setup installed. `BUILD_FROM_DISC.txt` has the
details and the Linux and macOS steps.

# Report a bug

Found a bug? [Open a bug report](https://github.com/thypirate/syphon-filter-1-recomp/issues/new?template=bug_report.yml).
The form asks for your kit version, system, settings and where in the game it happened. A screenshot, short video or
save state helps most. For a crash or freeze, also attach `psx_last_run_report.json` from the kit folder or its
`build-release` folder. It holds folder paths, so replace your user name in it first.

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
├── symbols.toml                   names of identified game routines and addresses
├── seeds/, codegen_setup.*        recompiler inputs (function entry points)
├── catalog_identity.json, disc_probe.json, .recomp.json   disc identity from the scaffold's probe
├── mods/preloaded/                option packages, one per feature (Mods page in the launcher)
├── src/                           the features' code (sf1_*.c)
├── assets/                        the app icon and the README screenshot
├── packaging/                     kit scripts and player instructions
├── scripts/                       release, kit and test scripts (version, packaging, exe audit, boot test)
├── docs/                          RELEASING.md (how a release is made and checked), TESTING.md (test variables)
├── CHANGELOG.md                   changes for players, by release
├── .github/, .githooks/           release workflows and the pre-push test-build hook
├── psxrecomp/                     the framework (submodule: thypirate/psxrecomp fork)
├── recomp-ui/                     the launcher (submodule: thypirate/recomp-ui fork)
├── port-common/                   shared post-effect presets (submodule: thypirate/psx-port-common)
└── VERSION                        base version
```


# Legal

This port's original code is licensed under the [MIT License](LICENSE). The exceptions are the files that come
from the [PSXRecomp](https://github.com/mstan/psxrecomp) project template, listed in
[LICENSE-PolyForm.md](LICENSE-PolyForm.md): they stay under the PolyForm Noncommercial License 1.0.0, like
[PSXRecomp](psxrecomp/LICENSE) itself. `recomp-ui/` has its own [MIT license](recomp-ui/LICENSE).
`port-common/` (the post-effect presets, shared with the other ports) has its own [MIT license](port-common/LICENSE).

Builds and build kits include PSXRecomp, so they are for noncommercial use only. PSXRecomp's
[additional permissions](psxrecomp/PERMISSIONS.md) (free access, voluntary donations) apply to them. Releases must be
free to download and play.

Syphon Filter and its artwork are © Sony Interactive Entertainment; no game data is included.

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
- **[Michroma](https://github.com/googlefonts/Michroma-font)** by the Michroma Project Authors (SIL Open Font License
  1.1): the font of the in-game menu, the save states screen and the launcher.
- **[OpenBIOS](https://github.com/grumpycoders/pcsx-redux)** from the PCSX-Redux project: the free PS1 BIOS
  bundled with releases.
- **[Beetle PSX](https://github.com/libretro/beetle-psx-libretro)** (Mednafen): the reference emulator the
  recompiled game is tested against.
- **[Ghidra](https://github.com/NationalSecurityAgency/ghidra)** and **[REA](https://github.com/morluto/rea)**:
  reverse engineering of the game's code.
- **[Syphon Filter PC](https://github.com/Madxbio97/SF-pc-port)** by Madxbio97: an earlier PC port of the same
  disc. Its published research notes were used as leads, each checked against the disc; none of its code is used.
- **[SDL3](https://github.com/libsdl-org/SDL)**, libchdr, zlib, libwebp, toml11, stb_image, xxHash, json11,
  TinyCC, the Python embeddable package (overlay toolchain) and the other libraries listed in
  [psxrecomp/THIRD_PARTY_ATTRIBUTION.md](psxrecomp/THIRD_PARTY_ATTRIBUTION.md).


# Disclaimer

This is a ai-assisted human-led project, meaning the code, framework fixes and reverse engineering analysis are largely ai-written but i always test the builds and features to make sure the game runs 100% with no issues.
