# Test runs

An environment variable overrides a launcher option for one run. The saved settings do not change. In Git Bash, from
the project folder:

```bash
SF1_60FPS=0 build-win/SyphonFilter_Recompiled.exe
```

| Variable | Values | What it overrides |
|---|---|---|
| `SF1_60FPS` | `1`, `0` | Smooth 60 fps |
| `SF1_SMOOTH_FADES` | `1`, `0` | Full-screen fades at 60 fps |
| `SF1_WIDESCREEN` | `16:9`, `21:9`, `4:3`, `fit` | Aspect ratio |
| `SF1_SIDE_FILL` | `black`, `mirror`, `stretch`, `repeat` | Side bars of 4:3 pictures |
| `SF1_MOVIE_FIT` | `full`, `original` | Movie size |
| `SF1_CAMERA_COLLISION` | `0` | Camera wall collision: off |
| `SF1_STEADY_CAMERA` | `1`, `0` | Steady camera |
| `SF1_RIGHT_STICK_CAMERA` | `1`, `0` | Right stick orbits the camera |
| `SF1_MOUSE_AIM` | `1`, `0` | Mouse aim |
| `SF1_NEAR_CLIP` | `0` | Near-wall drawing: off |
| `SF1_FULL_MODELS` | `1`, `0` | Distant characters with their full model |
| `SF1_CHAR_GEOMETRY` | `corrected`, `original` | How characters are drawn |
| `SF1_CHAR_PGXP` | `1` | The same as `SF1_CHAR_GEOMETRY=corrected` |
| `SF1_CHAR_DEPTH` | `1`, `0` | Character depth test |
| `PSX_PGXP_WELD` | `1`, `0` | Weld seams between character parts |
| `PSX_PGXP_CULLING` | `1`, `0` | Precise culling |
