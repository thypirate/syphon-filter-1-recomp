# Changelog

This file lists notable changes to the Syphon Filter recompilation, for players and contributors.

The format follows [Keep a Changelog](https://keepachangelog.com/en/1.1.0/). Versions follow
[Semantic Versioning](https://semver.org); the `VERSION` file holds the current one, set by each release's
`chore: release X.Y.Z` commit (see `docs/RELEASING.md`). Releases are build kits on the GitHub Releases page.

Settings written as `SF1_...=value` are environment variables for test runs. Players set the same options in the
launcher.

## [Unreleased]

### Added

- **New in-game menu.** F10, Ctrl+L, or Select + L3 on a controller now opens a full menu in the game's own style: metal
  frame, grid and scope, drawn for this port in coarse pixels. Five pages: Display (fullscreen, window size, scanlines,
  smoothing, dithering), Graphics (renderer, internal resolution, PGXP, antialiasing, CRT filter), Audio (volume), Game
  (Smooth Motion, picture shape, steady geometry) and System (pause, restart, return to the launcher, quit). L1 and R1
  change page, and the mouse works too. Changes are saved and show in the launcher. Some settings restart the game when
  the menu closes, and the menu says so at the bottom: save first. The menu needs the OpenGL renderer; the others keep
  the small one.
- **Save states screen in the same style.** F7 shows the slots in the menu's metal frame, with the selected slot's
  picture in the scope window. The keys and buttons are the same as before.
- **Launcher in the same style.** The launcher, its settings and the first-start setup that builds the game from your
  disc use the menu's frame, grid, colours and font. Everything is where it was.

### Fixed

- **Smooth Motion works again at very high resolutions.** Above 16x the original resolution, for example 4K with 2x
  supersampling or 8K, it switched itself off without a message and the game ran at 20 fps. The in-between frames are
  now drawn there too, as many as the graphics card has time for.
- **Sound no longer cuts out when the PC falls slightly behind.** When drawing took a little too long (a high internal
  resolution, a slower graphics card or a busy PC), the game could run 1 to 5% slow without dropping any in-between
  frame, and the sound could cut out. It now skips an in-between frame as soon as it is one frame late, so
  the game and its sound catch up.
- **Where saves live.** `BUILD_FROM_DISC.txt` and the last line `build_from_disc.sh` prints said saves live in
  `build-release/`. Memory cards and save states are in `saves/` at the top of the kit; `build-release/` holds the
  settings.
- **Thin diagonal HUD lines no longer shimmer with Smooth Motion.** At an internal resolution of 2x or more, the
  in-between frames drew the line from an item's name to the item (for example from "Flak Jacket" to its crate)
  slightly beside where the game frames have it. It now lands on the same pixels.
- **No more flicker of the whole picture with Smooth Motion.** Some in-between frames drew the game's full-screen shade
  or fog twice, along with the HUD. The second museum level's room flickered darker, up to ten times a second even when
  standing still; the park's fog flashed brighter now and then; and the see-through parts of the HUD flickered. Each
  layer is now drawn once.
- **No more HUD blink with Smooth Motion.** Now and then, for example while running in the first subway level, two
  in-between frames were drawn without the HUD: the radar, armor and weapon went off for a moment. They now stay on.
- **Radar markers and HUD bars no longer slide from one place to another with Smooth Motion.** When the bar at the
  radar's edge that shows a direction changed sides, or a new bar such as DANGER appeared under ARMOR, the in-between
  frames slid it over from the place of another bar. Such pieces now change with the game's own frames.
- **The mission clock's digits stay in line with Smooth Motion.** While the clock moved to its place at the start of a
  level, the in-between frames could slide a digit over from the one beside it, so digits overlapped or swapped places
  for a moment. Letters and digits on the HUD now move only together with their label.
- **No more broken pictures at a camera cut with Smooth Motion.** When the view jumped to another camera in the same
  place, for example after a failed mission in the museum, two in-between frames showed a torn view from between the two
  cameras. The old view now stays until the game shows the new one.
- **Walls close to the camera no longer lose their edge with Smooth Motion.** When the camera was right beside a wall, the
  in-between frames could leave out the part of the wall nearest to it, so a strip at the side of the picture flickered.
  They now draw the wall up to the edge, as the game's own frames do.
- **No more black moment at the start of the cave level.** In its opening scene, a wall that the original game never
  draws covered the whole picture for a moment, so the scene flickered or went black. It is no longer drawn there.

### Changed

- **The experimental Anchored and Smooth character modes are gone.** Corrected remains the default. If you used Original,
  choose it again once under Mods > Character Geometry > Characters.
- **No folder window after a build.** When the Windows build finishes, the game's folder no longer opens in Explorer.
  The build window still shows where the game is.

- **Framework updated to PSXRecomp 12a19be4.** When the game writes the same display mode again (most games do it
  every frame), the renderer no longer stops to wait for the game. The setup program can build the game without a
  window (`--prepare`), for RecompLauncher. Test runs: injected debug input now hands Player 1 back as a neutral pad
  when it ends, so a held direction no longer carries into a savestate. Quitting the game no longer writes a freeze
  report. Reading the disc right after the game pauses it now takes as long as on a console. Builds with the Vulkan
  renderer now follow the dithering setting there too; OpenGL draws the same picture as before.

- **Options are read with the framework's helpers.** The game reads its launcher options through PSXRecomp's shared
  option helpers instead of its own copies of the same code. Every option does what it did before. For test runs,
  `SF1_WIDESCREEN` now takes the same values as the other ports: `16_9`, `16:9`, `21_9` or `fit`.

- **Colour presets come from a shared repository.** The eight post-effect files (Polish, Vivid, Cinematic, Crisp)
  now live in [psx-port-common](https://github.com/thypirate/psx-port-common), MIT, a submodule at `port-common/`.
  The build copies them into `shaders/`, and kits ship them there as before. The presets look the same.
  `git submodule update --init --recursive` fetches it.

- **Engine enhancements come from a shared source.** Character geometry, widescreen, near clip, mouse aim and the
  right-stick camera now use one shared copy in [psx-port-common](https://github.com/thypirate/psx-port-common)
  (`port-common/sf-engine/`, the modules this game uses); this repository keeps only the game's own table of
  addresses and values. The mod manifests are written from shared templates (`port-common/tools/sf_manifests.py`,
  values in `mods/preloaded/sf_engine_manifests.toml`). Every option does what it did before.

- **Release kits come from the shared pipeline in psx-port-common.** The kit scripts, the player scripts (`Build_From_Disc.cmd`, `build_from_disc.sh`, `play.sh`) and the release workflow are now one shared copy; this port keeps only its values in `packaging/port.env`. The player scripts pick up fixes the other ports already had: `build_from_disc.sh` also takes `--bios=`, `--disc` and `--disc=`, and `play.sh` takes `--bios`.

- **Unused developer debug commands removed from the scene module.** Scene debug subcommands and counters that no test script used are gone, along with the per-frame bookkeeping they needed. No change in play; the commands the test scripts use reply as before.

- **Part of the Smooth Motion code is now shared with the other ports.** The functions of the scene module that are
  the same in all four games, or differ in a line or two, moved to `port-common/smooth-motion/`. Those that only Syphon
  Filter 2 has the same way moved to `port-common/sf-engine/sf_smooth_scene.h`. No change in play: the compiler makes the
  same machine code for the module as before.

- **An unused A/B test switch is gone from the Smooth Motion code.** `SF1_CLIP_BOX` was only there to compare a fix
  with the picture before it, and nothing used it any more. No change in play: the fix stays on.

- **Camera collision code is shared.** The camera wall-collision helpers now come from
  `port-common/sf-engine/sf_camera_collision.h`; play behaviour is unchanged. Unused smoothing and probe modes
  are no longer part of this module.

- **No console logo in the launcher.** The launcher no longer shows the PlayStation shapes next to the game title, and
  the build kit no longer carries official box art, disc art or console logos for other consoles.

## [0.5.0] - 2026-12-23

### Added

- **Story movies at full width in widescreen.** The movies are 2:1 pictures, but the wide view kept them inside a 4:3
  screen, with black bars on all four sides. They now grow to the width of the screen, uncropped and unstretched: at
  2560x1440 the picture goes from 1920x960 to 2560x1280. At 21:9 they fill the height. Logos, the title and the 4:3
  aspect are unchanged. "Movies in widescreen" in the Widescreen options brings the original size back
  (`SF1_MOVIE_FIT=original` for a test run).

### Fixed

- **Right edge of the movies cut off.** The last 8 picture columns were drawn black, a guard in PSXRecomp meant for
  other games. The movies have picture there, so it now shows, at every aspect ratio.
- **A pause of about 3.5 seconds right after the game starts.** The game stood still while it read the whole disc
  image to label replays. That now happens in the background.
- **No controller after loading a savestate.** A savestate made while a DualShock was in its setup mode, loaded with a
  plain digital pad, left the game without a working controller.
- **RecompLauncher on Linux and macOS.** The launcher could not start the game from the Linux and macOS kits: their
  start program, `build-release/play.sh`, only exists after a build. Those kits now have `play.sh` at the top. It
  builds the game from your disc on its first start (10 to 30 minutes), then plays; later starts play at once.
- **Build kit: a second build changed the Windows Path again.** "Generate & rebuild" no longer adds a second
  compiler folder to the user's Path or empties the cached compiler.
- **A short freeze during the opening logos the first time the game starts (Windows).** On the first start after an
  install or an update, the game compiles some code in the background. Starting that compiler ran on the game's own
  thread and could take a fifth of a second or more on a busy PC, so the picture stopped and the sound could drop
  out. The compiler now starts from a background thread. (PSXRecomp update.)
- **Speech, music and movie sound play the way the console plays them.** The game's XA audio from the disc is now
  resampled with the PlayStation CD controller's own filter, in place of a simpler one that played it slightly
  louder (about 0.8 dB), a little duller in the highs and with faint high-pitched artefacts. (PSXRecomp update.)
- **With no pad picked in the launcher, the pad you press becomes Player 1.** On a PC with more than one pad (or with
  Steam's virtual pad), Player 1 could get a pad that sends nothing. Now pressing a button on another connected pad
  moves Player 1 to it. A pad picked in the launcher never moves. (PSXRecomp update.)

### Changed

- **Disc loading takes the time a real drive takes.** The drive now needs time to move to a distant part of the
  disc, as on the console. Some loads take a little longer: the title screen comes about 2 seconds later after
  power-on, the pause between the first two logo movies is about a third of a second longer, and after a mission's
  opening movie the first radio voice, and with it the mission, starts about 2 seconds later. The mission start now
  comes within 0.3 seconds of the console's timing (measured against the Beetle PSX emulator).

- **Faster on Windows.** The Windows build kit now builds the game with link-time optimisation, which lets the
  compiler optimise across the whole program. The game's main thread needs 9 to 14% less CPU time in the busiest
  levels, and the slowest moments 4 to 20% less; the picture is the same. The game file is about 2 MB larger. The
  Linux and macOS kits are unchanged.

- **The port's original code is now under the MIT License.** Files from the PSXRecomp project template stay under the
  PolyForm Noncommercial License 1.0.0 (listed in `LICENSE-PolyForm.md`), and so does PSXRecomp. The build kits and
  the game they build include PSXRecomp, so they are still for noncommercial use only.

## [0.1.2] - 2026-12-19

### Fixed

- **Sniper scope flickering with Smooth Motion.** Looking through the scope, two pictures in three showed only the
  zoomed view, stretched right across the screen without the scope, the HUD or the dark surround. The game draws the
  zoomed view as a second, smaller picture inside the frame, and Smooth Motion took it for the whole frame. The
  in-between pictures now keep both views, each moving with its own camera, and the scope opens and closes smoothly.

## [0.1.1] - 2026-12-17

### Fixed

- **Near walls and floors no longer bend or break into slabs.** The game cut big near walls and floors into smaller
  pieces at flat on-screen midpoints, so brick lines, tiles and skirting boards bent and stepped at every piece edge
  as the camera moved, and a wall beside the camera could break into offset slabs. With smooth rendering (PGXP) they
  are now drawn whole; the classic look keeps the game's own cutting. `SF1_SUBDIV_WHOLE=0` restores the pieces, and
  `SF1_SUBDIV_WHOLE_CLAMPED=0` only for walls with a corner far past the screen edge.
- **PARK fog no longer flickers.** With Smooth Motion on, two of every three frames were drawn without the park's
  green fog, so the picture flashed between fog and dark. The fog is now in every frame, as in the game's own frames.

## [0.1.0] - 2026-12-15

### Added

- **Build kits.** Releases are kits that build the game on your computer from your own disc (USA v1.1,
  SCUS-94240). On Windows, double-click `SyphonFilter.exe`: its setup asks for the disc, installs the build tools
  and builds the game; `Build_From_Disc.cmd` is the alternative. On Linux and macOS, `build_from_disc.sh`. The build
  checks the disc and recompiles the game from it. No game data, recompiled game code or BIOS is included; the free
  OpenBIOS is used unless you add your own SCPH-1001 dump.
- **Smooth rendering** by default, as in the Syphon Filter 2 and 3 ports. Sub-pixel geometry (PGXP) with
  perspective-correct textures, so walls and floors stop wobbling and textures stop swimming, stable texture
  filtering, a fine dither and the polish shader on 3D only. Colour presets (Polish, Vivid, Cinematic, Crisp,
  Polish on every pixel) and an enhanced movie filter for the movies.
- **Depth buffer** for Smooth rendering, on by default: the scene is sorted by real depth. The sky and backdrop keep
  the original draw order, so the night sky no longer covers SUBWAY's buildings. `PSX_PGXP_DEPTH=0` turns it off.
- **Character geometry.** Faces, heads and hands stay joined: characters get the same sub-pixel geometry as the
  world, thin seams are welded, and a character depth test sorts each character and the gun it holds. Choices:
  Corrected (default), Original (the PS1 shape), Anchored and Smooth (both experimental).
  `SF1_CHAR_GEOMETRY=corrected` (or `original`, `anchor`, `smooth`) sets it for a test run.
- **Widescreen up to 21:9** in 3D gameplay; 16:9 is the default. "Fit to window (up to 21:9)" follows the window's
  shape. Menus, briefings and movies stay 4:3 and the HUD stays centred. `SF1_WIDESCREEN=21:9` (or `16:9`, `fit`)
  sets it for a test run; `SF1_WIDESCREEN=4:3` gives the original picture. A Widescreen option, "Side bars on 4:3
  screens", can fill the black bars beside 4:3 screens with a dimmed copy of the picture's edges instead: Mirror,
  Stretch edges or Repeat. `SF1_SIDE_FILL` sets it for a test run.
- **Smooth Motion, 60 fps.** The game still runs at its original 20 fps; two in-between pictures are drawn for each
  game frame (world, characters, objects, effects and HUD), so the picture moves at 60 fps with no added input lag.
  In-engine cutscenes are smooth too; movies keep their own frame rate. Screen fades can be smooth or keep the
  original steps. `SF1_60FPS=0` turns it off.
- **Near wall drawing.** Walls and floors next to the camera stay drawn in their true shape instead of vanishing or
  stretching. `SF1_NEAR_CLIP=0` turns it off.
- **Analog stick.** The pad is locked in analog mode, as the game never switches it over: full tilt runs, half tilt
  walks. A 20% deadzone stops a worn stick from walking on its own.
- **Camera wall collision.** The follow camera stays in front of walls and boxes instead of passing through them:
  at the BASEEXT start a box no longer hides Gabe, and in CAVE2 the camera no longer sits inside a pillar. An
  optional Steady camera (experimental) eases in before a wall. `SF1_CAMERA_COLLISION=0` gives the original camera.
- **Distant characters keep their full model**, so enemies no longer change shape and shading as they come
  closer. The level's scenery keeps the original draw distance. `SF1_FULL_MODELS=0` turns it off.
- **Optional right-stick camera.** Enable it under Mods > Right Stick Camera to look around Gabe with the right
  stick. Release the stick to return to the follow view. Aiming (L1, R1), pausing and cutscenes hand the view back
  to the game's camera. The same panel has sensitivity, deadzone and vertical inversion settings. It is off by
  default. `SF1_RIGHT_STICK_CAMERA=1` (or `0`) sets it for a test run.
- **Optional mouse aim.** Enable it under Mods > Mouse Aim to turn the aim with the mouse while you hold L1. Click
  to capture the mouse and press Escape to release it. The same panel has sensitivity (Slow, Normal, Fast) and
  inverted Y. It is off by default; `SF1_MOUSE_AIM=1` (or `0`) sets it for a test run.
- Contributors: an ahead-of-time profile for the game's code overlays (menus, title, every level), so they run as
  compiled code from the first frame; savestates of every level for testing (`scripts/make_level_saves.py`); and
  the release tooling (`docs/RELEASING.md`), ported from the Syphon Filter 2 port.

### Fixed

- **Long freeze after Gabe dies on Georgia Street.** The game sent the graphics chip a looping list, and the port
  stalled for about four and a half minutes before "Mission Failed". It now goes straight on.
- **Screen shake while letterbox bars slide** with Smooth Motion, in in-engine cutscenes, at the SUBWAY level
  start and during radio calls: the bottom bar no longer jumps up and back, and the picture between the bars no
  longer shakes up and down by a pixel or two. The bars now slide in smooth steps.
- **White flash in the SUBWAY intro** with Smooth Motion: the in-between frames now keep the screen fade.
- **Radio calls dropping to 20 fps** with Smooth Motion: the letterbox bars now slide at 60 fps when Gabe kneels
  for a radio call.
- **Torn wedge on the radar** with Smooth Motion: when an enemy's ping square appeared, two in-between frames drew
  a large torn triangle across the radar's top.
- **Held guns missed by the character depth test**: guns held by Gabe and the enemies were never marked as part of
  the character holding them, so with the depth buffer they kept the PS1 draw order. They now sort against the
  body.
