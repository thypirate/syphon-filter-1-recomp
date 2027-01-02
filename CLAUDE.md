# CLAUDE.md

This file provides guidance to Claude Code (claude.ai/code) when working with code in this repository.

## What this repo is

An investigation and static-recompilation project for **Syphon Filter (USA v1.1), SCUS-94240** (one disc), built on
the [PSXRecomp](https://github.com/mstan/psxrecomp) framework (PolyForm Noncommercial 1.0.0). Two goals, in order:

1. **Understand** how the shipped game works (boot EXE, `\BIN\*.OVL` overlays, `\FOG\*.FOG` level packs, main loop)
   from the original bytes. Findings go to `scratchpad.md` with addresses and evidence.
2. **Reproduce and test**: recompile it with PSXRecomp, check the native build against the Beetle PSX reference
   (`psx-beetle`) running the same disc, then port the features of the Syphon Filter 2 and 3 ports.

SF1 uses the same Eidetic engine as Syphon Filter 2 and 3 (sister projects `thypirate/syphon-filter-2-recomp` and
`thypirate/syphon-filter-3-recomp`). Find their engine sites in SF1 by byte pattern, not by address. The project
layout is PSXRecomp's New Project Layout (scaffolded 2026-12-14): game code and config at the root, `psxrecomp/` as a
root-level submodule on the user's fork `thypirate/psxrecomp`, branch `main`, and `recomp-ui/` (the
launcher) on the fork `thypirate/recomp-ui`, branch `master`.

Status: phase 4 (release). The game builds and boots (HLE BIOS path and a full LLE boot through SCPH-1001), and
all 20 campaign levels load and play from the level library, with no code left to the interpreter in a run through
them. Every planned feature of the SF2 and SF3 ports is in `main`: widescreen up to 21:9, Smooth Motion 60 fps,
PGXP geometry with character geometry and the depth buffer, look settings, near clip, camera collision, distant
characters, analog stick, right-stick camera and mouse aim. The README shows the port's own drawn icon and a
gameplay screenshot, no official art. v0.1.0 released 2026-12-15 (build kits; the macOS kit was published without its
Mac test build, `skip_macos_verify`). v0.1.1 released 2026-12-17 (near walls drawn whole, PARK fog in every Smooth
Motion frame). v0.1.2 released 2026-12-19 (sniper scope with Smooth Motion). v0.5.0 followed on 2026-12-23, v0.6.0 (the
in-game menu, Smooth Motion fixes) and v0.6.1 (a framework update, small fixes) on 2026-12-30, and v0.6.2 (a
framework update) on 2027-01-02 (`CHANGELOG.md`). The `VERSION` file holds the version. The game is playable from
start to finish (owner, 2026-12-19). Next steps: `plan.md` (local) and the newest "Session handoff" in `scratchpad.md` (local).

## Windows build (primary)

Native build with the retcomm `cmake-clang-v1` pack (llvm-mingw clang 22, UCRT; ships cmake, ninja, zlib, SDL3 and
Python 3.12). Work in Git Bash and source the pack's `env.sh` first in every shell: Git Bash puts its own
`/mingw64/bin` ahead of the toolchain, and a foreign `libstdc++`/`libc++` DLL makes tools exit non-zero with no
output (`psxrecomp/docs/WINDOWS_TOOLCHAIN_TRAPS.md`). Use the pack's `python` (or `py -3`); a bare `python` or
`python3` outside it is the Microsoft Store stub.

```bash
source ~/.local/share/retcomm/toolchains/cmake-clang-v1/latest/env.sh
./psxrecomp/tools/ci/build_emitters.sh --build-dir build-win-recompiler
export PSXRECOMP_GAME="$PWD/build-win-recompiler/psxrecomp-game.exe" PSXRECOMP_BIOS="$PWD/build-win-recompiler/psxrecomp-bios.exe"
python psxrecomp/psxrecomp_cli.py generate --config game.toml --project-root . \
  --disc "disc/Syphon Filter (v1.1).cue" --bios bios/SCPH1001.BIN
python psxrecomp/psxrecomp_cli.py rebuild --config game.toml --project-root . --build-dir build-win --no-pgo
build-win/SyphonFilter_Recompiled.exe
```

- The whole build takes about 4 minutes (emitters 33 s, generate 41 s, rebuild 143 s on this PC).
- `--bios` on `generate` builds the retail BIOS backend, needed for the full LLE boot.
- Use `rebuild`, not a bare `cmake --build`: only `rebuild` stages `overlay_toolchain/`, without which every
  overlay gap stays interpreted.
- Export `PSXRECOMP_GAME`/`PSXRECOMP_BIOS` so the CLI never picks stale emitters from another build folder.
- CMake caches hold absolute paths: after moving the project, delete the build folders and rebuild.
- Symlinks need admin on Windows, so `disc/` and `bios/` hold copies of the user's dump and BIOS.
- In Git Bash, `PATH` entries must use the `/c/...` form: a `C:/...` entry splits at the colon.

## Runtime facts

- Release builds open the debug TCP server only with `PSX_DEBUG_SERVER=1`. It takes one JSON command per
  connection. Runtime flags: `--headless`, `--no-launcher`, `--bios`, `--disc`, `--debug-port`; there is no
  `--help`, and an unknown flag launches the game. `PSX_BIOS_HLE=0` gives the full LLE BIOS boot.
- **Ports: SF1 uses 4600-4699** (SF2 4500-4599, SF3 43xx/44xx on this PC). Give each agent or worktree its own
  port, or let the smoke test pick a free one (`--port 0`).
- **Muted, controller-blocked test runs.** Set `SDL_AUDIODRIVER=dummy`, and block a connected pad from feeding
  hidden runs: `SDL_JOYSTICK_ALLOW_BACKGROUND_EVENTS=0 SDL_XINPUT_ENABLED=0 SDL_JOYSTICK_RAWINPUT=0
  SDL_JOYSTICK_HIDAPI=0 SDL_JOYSTICK_WGI=0 SDL_DIRECTINPUT_ENABLED=0 SDL_JOYSTICK_DIRECTINPUT=0
  SDL_JOYSTICK_GAMEINPUT=0 SDL_GAMECONTROLLER_IGNORE_DEVICES_EXCEPT=0x0001/0x0001` (the last one hides a Steam
  Controller, which gets past the others).
- Boot smoke test: `scripts/smoke_boot.py` (muted, free port): the `ps1-recomp` skill's script, pinned in
  `port-common/tools/`, run with this game's values. The game-state word is
  `0x80115c78`: 4 on the title screen, 0 during the attract demo (observed).
- `screenshot` captures native VRAM. Only kill processes you started.
- `game.toml [runtime] overlay_region_floor = 0x13D000`: the overlay and heap arena starts at 0x8013D630, inside
  the boot EXE text (MENU/MOVIE at 0x8013D630, TITLE and the mission overlays at 0x80146630, INIT at 0x8014C0A8).
  Without it overlay code is classed as EXE text and interpreted.

## Savestates of every level

Every Syphon Filter port gets a savestate library of all levels for testing every fix and feature.
`scripts/make_level_saves.py` makes SF1's: a save on the first gameplay frame of each of the 20 campaign levels
(SUBWAY to SILO; TRANSTUN has no level pack), each checked in a fresh process. Built 2026-12-14 in
`analysis/levelsaves/library` (local, never committed): `set1` = levels 0-10 in file slots 01-11, `set2` =
levels 11-19 in slots 00-08, screenshots in `shots/`. UI slot = file slot + 1.

```bash
python -I scripts/make_level_saves.py --exe <build copy>/SyphonFilter_Recompiled.exe [--levels 0 3] [--verify-only]
```

- Savestates only load on a build with the same recompiled code: make the set again after code or hook changes.
- Level pick: the level halfword `0x80130C88` has one writer, `set_level` (`0x80014D24`). The script puts a
  sentinel there at the title, pauses the guest when New Game writes it (`PSX_X_DEBUG_PAUSE=1`), writes the
  target level and resumes.
- First gameplay frame: game state `0x80115c78` is 0 and the HUD-position word `0x8011BC98` has left
  `0x04000400`, the off-screen value it holds through briefings and in-engine cutscenes (which also run in state 0).
- Verify judges the HUD at +10 and +120 frames, then only checks that the game runs to +600 frames without a
  freeze: an idle player fails PARK2, WHOUSE and CAVE before +600, which hides the HUD.

## Testing against the original

`psx-beetle` (Beetle PSX standalone with the framework's hook patches) runs the same disc with the same JSON debug
protocol. `port-common/docs/BEETLE_ON_WINDOWS.md` says how to build and run it, muted and without a window. This port's
values: `--disc "disc/Syphon Filter (v1.1).cue" --port 4601`.
Its source copy is `analysis/oracle/beetle-psx-src`; never build into another port's copy. Beetle ignores `quit`, so
stop the process you started. Don't fall back to another emulator.

- Checked 2026-12-14: Beetle boots the disc to the title (game-state word 4 at frame ~1830), the same title value
  as the native build.

## Prior work

[Madxbio97/SF-pc-port](https://github.com/Madxbio97/SF-pc-port) is an earlier PC port of the same disc revision
(same EXE SHA-256). Its `docs/*_FINDINGS.md` addresses and format notes are research leads: verify each one on our
disc before use. Do not copy its code (its `src/psx` CD-ROM/SPU/XA parts follow DuckStation), and do not take its
added lighting, shadows or skyboxes (they break the "same feel, no new effects" rule).

## Layout

- `disc/` (gitignored): the disc and the boot EXE the probe extracted. `bios/SCPH1001.BIN` (gitignored).
- `analysis/` (gitignored): files ripped off the disc, run reports, screenshots, Ghidra projects. Never commit.
- `game.toml`, `catalog_identity.json`, `disc_probe.json`, `.recomp.json`, `seeds/`, `symbols.toml`,
  `codegen_setup.*`, `CMakeLists.txt`: title config, scaffold-generated; edit by hand as evidence comes in.
- `generated/` (gitignored): recompiled game C, produced locally from the player's own disc. Never committed,
  never hand-edited.
- `packaging/`: kit scripts and player texts (`kit/`, `windows/`).
- `packaging/kit/cmake_options.txt`: the kit's build flavor, the CMake options of every player build
  (`port-common/kit/README.md`, "Build flavor"). Run `scripts/check_kit_options.py` after a change to it.
- `scripts/`: this project's tools: version, release zip, build kits, kit cache, setup launcher, exe audit, release
  asset check, boot smoke test, level saves. `psxrecomp/tools/` has the framework's tools; use those, don't
  reimplement.
- `docs/RELEASING.md`: how a release is made, tested locally and published (build kits only, no prebuilt exe).
  `CHANGELOG.md` lists changes for players. `build-win-tools/venv` (local) holds numpy for the exe audit.

## Smooth Motion identity gate

Run it before and after a change to the Smooth Motion code that must not alter anything (about 4-5 minutes). It compares
every picture, in-betweens included, and the guest state. Exit 0 = identical, 1 = different, 2 = incomplete, never a pass.
`--saves` is `analysis/levelsaves/library`; both builds must load those states.

```sh
python -I port-common/tools/smooth_gate.py check --values scripts/smooth_gate.toml --saves <library> \
  --base <old build>.exe --new build-win/SyphonFilter_Recompiled.exe --out analysis/smooth-gate/<label>
```

Run it a second time with `--env SF1_SUBDIV_WHOLE=0 --env SF1_SUBDIV_WHOLE_CLAMPED=0` to reach the polygon-splitting code.
It does not cover compiled overlay code, the governor, Vulkan or scene functions its scenes never run.

## Rules

- **Never commit** disc images, the BIOS, files extracted from the disc, runtime dumps, `generated/`,
  `evidence/`, `analysis/`, build trees, zips, `scratchpad.md`, `plan.md`, `why.md` or `SKILL-FEEDBACK.md`.
  Committed paths are repo-relative, never absolute.
- **Framework rules apply** (`psxrecomp/CLAUDE.md`): faithful core over per-game hacks, no printf debugging or log
  files (use the debug server), unknown is acceptable, guessing is not. `psxrecomp/AGENTS.md` (Beads, `F:/` paths)
  is the upstream author's machine setup and does not apply here. Framework fixes go only to the fork
  `thypirate/psxrecomp` (branch `main`), never upstream, never as patch files here.
- **Evidence over inference.** A finding cites an address plus a debug-server observation or a disassembly
  reference; mark each line O (observed) or I (inferred). Anything else is an open question.
- **Branches and commits.** Every fix, feature or chore gets its own new branch from `main`. Commit only after
  the user has tested and OK'd the change; push only when asked (push the fork first when the submodule pointer
  moved). Subjects `feat: …`, `fix: …`, `chore: …`; the body says why and gives the evidence. The repo's local git
  config has the commit name and the GitHub noreply email.
- **Remote.** GitHub `thypirate/syphon-filter-1-recomp` (public). Non-commercial use only: players bring their own
  disc and BIOS.

## Conventions

- `scratchpad.md` (local) is the running log: baseline facts, findings, decisions, open questions, and a
  "Session handoff" at the end. `plan.md` (local) holds the phases and the next steps. Read both first; update both
  after every change or decision.
- **Agent skills.** Load `ps1-recomp` and `eidetic-engine` before PSXRecomp or engine work. They are copies
  from `thypirate/psx-recomp-skills` in `.claude/skills/` and `.agents/skills/` (gitignored). Re-copy them after
  each skills release. A new worktree doesn't get them from git, so copy them in too, and name them in every
  Codex brief.
- **Learn from SF2 and SF3.** The skills hold the general lessons; the SF2 and SF3 ports hold the working code
  (local clones next to this one: `../_syphon-filter-2-recomp` and
  `../_syphon-filter-3-recomp/syphon-filter-3-recomp`). Before porting or fixing a feature they already
  have, read their `src/sf2_*.c` / `src/sf3_*.c` module, `CHANGELOG.md`, briefs and reports, `docs/RELEASING.md`,
  and the local `why.md` and `scratchpad.md` there. Copy their code as `sf1_*.c` and find each hook site in SF1 by
  byte pattern (the `eidetic-engine` skill's `find_sites.py`), never by SF2/SF3 address.
- Tag lessons for the recomp skills at the start of the line: `[skill:ps1]` (any PS1 game) or `[skill:sf]`
  (Syphon Filter engine).
- Bump the `psxrecomp` submodule deliberately, and record why in `scratchpad.md`. The submodule pointers are the only
  record of the framework commits; `scripts/package_source_kit.sh` refuses a submodule checked out elsewhere.
- `port-common/` is a submodule on `thypirate/psx-port-common` (MIT, branch `main`); its `README.md` describes each part.
  Change shared code there, then bump the pointer in every port. `shaders/` here gets the shared presets at build time
  (untracked); a file of the same name committed there (`git add -f`; none today) overrides the shared one for this
  game only. After a change in `smooth-motion/` (shared part of `src/sf1_scene.c`), run the Smooth Motion identity gate
  in every port. `sf-engine/sf_smooth_scene.h` is shared by SF1 and SF2 only: a change there needs the gate in both.
- Python that reads disc data runs with `-I`; extractor output goes in `analysis/`, never next to scripts.
