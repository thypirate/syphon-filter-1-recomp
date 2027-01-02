# Changelog

This file lists notable changes to the Syphon Filter recompilation, for players and contributors.

The format follows [Keep a Changelog](https://keepachangelog.com/en/1.1.0/). Versions follow
[Semantic Versioning](https://semver.org); the `VERSION` file holds the current one, set by each release's
`chore: release X.Y.Z` commit (see `docs/RELEASING.md`). Releases are build kits on the GitHub Releases page.

Settings written as `SF1_...=value` are environment variables for test runs. Players set the same options in the
launcher.

## [Unreleased]

### Added

- The launcher tells you when a new version is out. It asks GitHub at most once a day and downloads nothing. You can
  turn it off under Settings, General.

## [0.6.2] - 2027-01-02

### Fixed

- **Vulkan: changing the aspect ratio during play can no longer hang the game** or upset the graphics driver. After a
  serious graphics error, the picture stops while the game keeps running instead of crashing. Only builds made with the
  Vulkan SDK have the Vulkan renderer. OpenGL is the default and never had this fault.

### Changed

- **Framework updated to PSXRecomp 2dd5406b.** Smooth Motion now works with Vulkan, but it can skip many in-between
  pictures in heavy scenes. OpenGL is unchanged, remains the default, and stays the best choice. Only builds made with
  the Vulkan SDK have the Vulkan renderer. An earlier build crashed once inside AMD's Vulkan driver. The fix may have
  removed the cause, but this is not proven.
- **The kit holds `.decompbuddy.json` for the Decomp Buddy app**: it has the name, description and installation steps.
  The game does not use it.

## [0.6.1] - 2026-12-30

### Fixed

- **Quitting the game no longer writes a false freeze report.** Closing the game could leave a `psx_freeze_dump_*.json`
  file that claimed it froze.
- **`HOW_TO_RUN.txt` is now next to the built game after every kind of build.** Before, only `Build_From_Disc.cmd`
  copied it into `build-release`; the setup window and `--prepare` did not.
- **Build kits no longer hold screenshots.** The README picture and the framework's pictures of other games are left
  out. The release check now refuses any picture that is not on its list.

### Changed

- **Framework updated to PSXRecomp b0ffcf29.** Disc reads right after the game pauses the disc now take as long as on a
  console. Vulkan now follows the dithering setting; OpenGL is unchanged. With the free OpenBIOS, a number followed by
  letters in a game's data files is now read correctly. **Save states made with OpenBIOS in an older build no longer
  load**; memory cards still work, and save states made with your own BIOS are not affected.
- **Smooth Motion uses the framework's own rule for closing gaps between triangles**, instead of a copy of it. The
  picture stays the same.
- **The left stick now moves through the in-game menu**, one step per push. Before, only the D-pad did.
- **The launcher has its own pictures of the controller and the memory card.** They replace product photos that showed
  another company's logos.
- **More of the Smooth Motion and setup code is shared with the other ports.** No change in play.

## [0.6.0] - 2026-12-29

### Added

- **New in-game menu.** F10, Ctrl+L, or Select + L3 on a controller opens a full menu in the game's own style: Display,
  Graphics, Audio, Game and System. Changes are saved. Some settings restart the game when the menu closes, and the menu
  says so: save first. It needs the OpenGL renderer; the others keep the small menu.
- **Save states screen in the same style.** F7 shows the slots, with a picture of the selected one. The keys and buttons
  are the same as before.
- **Launcher in the same style.** The launcher, its settings and the first-start setup match the menu. Everything is
  where it was.

### Fixed

- **Smooth Motion works again at very high resolutions.** Above 16x the original resolution, for example at 8K, it
  switched itself off and the game ran at 20 fps.
- **Sound no longer cuts out when the PC falls slightly behind.** The game could run 1 to 5% slow. It now skips an
  in-between frame sooner, so game and sound catch up.
- **Where saves live.** The kit's texts named the wrong folder. Memory cards and save states are in `saves/` at the top
  of the kit; `build-release/` holds the settings.
- **Thin diagonal HUD lines no longer shimmer with Smooth Motion.** This showed at 2x internal resolution or more, on
  the line from an item's name to the item.
- **No more flicker of the whole picture with Smooth Motion.** The second museum level flickered darker, the park's fog
  flashed brighter, and see-through parts of the HUD flickered.
- **No more HUD blink with Smooth Motion.** The radar, armor and weapon could go off for a moment, for example in the
  first subway level.
- **Radar markers and HUD bars no longer slide from one place to another with Smooth Motion.** This showed when a radar
  marker changed sides or a bar such as DANGER appeared.
- **The mission clock's digits stay in line with Smooth Motion.** At the start of a level, digits could overlap or swap
  places for a moment.
- **No more broken pictures at a camera cut with Smooth Motion.** A torn view could show for a moment, for example after
  a failed mission in the museum.
- **Walls close to the camera no longer lose their edge with Smooth Motion.** A strip at the side of the picture could
  flicker right beside a wall.
- **No more black moment at the start of the cave level.** A wall that the original game never draws covered the picture
  for a moment.

### Changed

- **The experimental Anchored and Smooth character modes are gone.** Corrected remains the default. If you used
  Original, choose it again once under Mods > Character Geometry > Characters.
- **No folder window after a build.** Explorer no longer opens when the Windows build finishes. The build window still
  shows where the game is.
- **Framework updated to PSXRecomp 08520b96.** The renderer waits less for the game, and RecompLauncher can build the
  game without a window (`--prepare`).
- **Options are read with the framework's helpers.** Every option does what it did before; `SF1_WIDESCREEN` now takes
  the same values as in the other ports.
- **Colour presets come from a shared repository.** They look the same and now live in
  [psx-port-common](https://github.com/thypirate/psx-port-common).
- **Engine enhancements come from a shared source.** No change in play.
- **Release kits come from the shared pipeline in psx-port-common.** `build_from_disc.sh` now also takes `--bios=`,
  `--disc` and `--disc=`, and `play.sh` takes `--bios`.
- **Unused developer debug commands removed from the scene module.** No change in play.
- **Part of the Smooth Motion code is now shared with the other ports.** No change in play.
- **An unused A/B test switch is gone from the Smooth Motion code.** It was `SF1_CLIP_BOX`. No change in play.
- **Camera collision code is shared.** No change in play.
- **Shorter descriptions on the Mods page.** The variables for test runs are listed in `docs/TESTING.md` and work as
  before.
- **No console logo in the launcher.** The PlayStation shapes are gone, and the build kit no longer carries official box
  art, disc art or console logos for other consoles.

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
