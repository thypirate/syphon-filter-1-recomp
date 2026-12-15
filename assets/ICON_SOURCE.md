# App icon source

The app icon (`psxrecomp.ico`, `psxrecomp.png`, `psxrecomp.svg`) is our own drawing. `tools/icon/emblem.py` draws it
from plain shapes (polygons, a circle, lines and blurs); it reads no image, and no logo, cover art or other game
artwork is used in it. The Syphon Filter 2 and 3 ports' icons are drawn by the same script.

- **Design:** a "1" in seven-segment digits, like a night-vision readout, inside a targeting reticle (a ring with
  ticks and corner brackets), on a dark rounded square with a green glow, faint scan lines and a thin green rim.
- **Sizes:** the `.ico` holds 16, 24, 32, 48, 64, 128 and 256 px. The 16 and 24 px images leave out the reticle and
  use a bigger, bolder numeral so it stays readable at that size; 32 px and up use the full emblem. `psxrecomp.png`
  (window icon and AppImage icon) is the 512 px emblem, because linuxdeploy rejects larger
  AppImage icons. `psxrecomp.svg` wraps a 256 px emblem, since the artwork is raster.

The repository holds no official logo, cover or box art: projects that ship them, in the repository or in a release,
cannot be listed on recomp catalog sites. An earlier icon cut from the official logo and a README cover from the
store page were removed for that reason. Syphon Filter is © Sony Interactive Entertainment LLC; this is an
unofficial, noncommercial fan port with no affiliation with Sony or Bend Studio.

## README screenshot

`sf1-georgia-street-gameplay.jpg` is a frame of the recompiled port itself: the first level, Georgia Street
(internal name SUBWAY), with the default look (16:9, 4x internal resolution), captured with the runtime's
`present_shot` (the composed window output, 1280x720) 600 frames after loading that level's savestate from the
level library. It is used only in the README.

## Launcher cover

The launcher comes with no box art: the game's `CMakeLists.txt` passes no `LAUNCHER_BOXART`, so the launcher draws
its own placeholder. A player can show their own cover by putting a PNG, JPG or TGA image in
`build-win/artwork/SCUS-94240/` (in a checkout) or `build-release/artwork/SCUS-94240/` (in a build kit) next to the
exe; a file with `front` in its name is shown first.

## Regenerating

`tools/icon/emblem.py 1 OUTDIR` draws the 1024 px masters (`emblem_navy.png`, `emblem_small.png`), then
`tools/icon/export.py NAVY_MASTER SMALL_MASTER assets PREVIEW.png` writes the `.ico`/`.png`/`.svg` and a preview. Run
emblem.py with `uv run --with pillow python -I` and export.py with `uv run --with pillow --with imagequant python -I`
(libimagequant shrinks the PNG and SVG). The output is the same on every run.
