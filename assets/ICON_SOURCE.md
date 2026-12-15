# App icon source

The app icon (`psxrecomp.ico`, `psxrecomp.png`, `psxrecomp.svg`) is built from the official Syphon Filter logo
only, the same way as the Syphon Filter 2 and 3 ports' icons. No cover art is used in it.

- **Logo image:** <https://image.api.playstation.com/vulcan/ap/rnd/202205/1817/6xCxH5UJTE5m0tqZCB5llUa0.png>
  (894x592 transparent logo PNG, the "syphon filter" wordmark over grey ripples and a green glow)
- **Found on:** the PlayStation Store page for the Syphon Filter Classics re-release,
  <https://store.playstation.com/en-gb/concept/10004395> (the image with role LOGO)
- **What was used:** the logo has no numeral, so the icon uses the first letter of the wordmark, the "s", logo
  pixel region x 108-172, y 226-382. It was separated from the glow by alpha and colour (its black body, white
  outline and grey bevel are opaque and low saturation; pale green pixels are the glow and were dropped), and only
  the largest connected region was kept. The bullet trail that crosses the letter (logo rows 270-287) was kept
  only inside the letter's width, x 114-168.
- **What was added:** a dark rounded-square background, a green glow behind the letter and a thin green rim, the
  same as the Syphon Filter 2 and 3 ports' icons. None of that comes from the source image.
- **Sizes:** the `.ico` holds 16, 24, 32, 48, 64, 128 and 256 px. The 16 and 24 px images use a bolder version of
  the letter so it stays readable at that size; 32 px and up use the emblem. `psxrecomp.png` (window icon and
  AppImage icon) is the 512 px emblem; `psxrecomp.svg` wraps a 256 px emblem, since the artwork is raster. The
  letter is about 145 px tall in the logo, so the 512 px image is upscaled and slightly soft.

Syphon Filter and its logo and cover artwork are © Sony Interactive Entertainment LLC. The game was developed by
Eidetic (now Bend Studio). This is an unofficial, noncommercial fan port with no affiliation with Sony or Bend
Studio. The logo and cover are used only to identify the game the port runs, and they will be removed if the rights
holder asks.

## README cover

`syphon-filter_front.jpg` is the square cover from the same store page
(<https://image.api.playstation.com/vulcan/ap/rnd/202204/2823/0WLmn0eqqNUvsKgVUqcYgLdy.png>, the image with role
MASTER, served as JPEG despite the `.png` name), scaled from 1024x1024 to 512x512, the width the README shows it at.
Nothing else is changed. It is used only in the README, until the port runs well enough for a gameplay screenshot
to take its place, as in the Syphon Filter 2 and 3 ports.

## Launcher cover

The launcher comes with no box art: the game's `CMakeLists.txt` passes no `LAUNCHER_BOXART`, so the launcher draws
its own placeholder. A player can show their own cover by putting a PNG, JPG or TGA image in
`build-win/artwork/SCUS-94240/` (in a checkout) or `build-release/artwork/SCUS-94240/` (in a build kit) next to the
exe; a file with `front` in its name is shown first.

## Regenerating

`tools/icon/emblem.py LOGO OUTDIR` builds the 1024 px masters (`emblem_navy.png`, `emblem_small.png`) from the logo
above (download it yourself; it is not committed), then `tools/icon/export.py NAVY_MASTER SMALL_MASTER assets
PREVIEW.png` writes the `.ico`/`.png`/`.svg` and a preview. Run emblem.py with `uv run --with pillow python -I` and
export.py with `uv run --with pillow --with imagequant python -I` (libimagequant shrinks the PNG and SVG).
