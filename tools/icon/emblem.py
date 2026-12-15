"""Build the SF1 emblem masters (1024px) from the official logo, the same way as the SF2 and SF3 ports' emblems.
The SF1 logo has no numeral, so the emblem uses the first letter of the wordmark, the "s".
usage: emblem.py LOGO OUTDIR"""
import sys, colorsys
from PIL import Image, ImageDraw, ImageFilter, ImageChops, ImageEnhance
logo_p, outdir = sys.argv[1:3]
logo = Image.open(logo_p).convert("RGBA")
N = 1024
R = 0.19

def rounded_mask(n, r=R):
    m = Image.new("L", (n, n), 0)
    ImageDraw.Draw(m).rounded_rectangle((0, 0, n - 1, n - 1), radius=int(n * r), fill=255)
    return m

# --- the "s" keyed out of the logo (low saturation = its black body, white outline and grey bevel; the green glow
# around and inside it is dropped)
X0, Y0, X1, Y1 = 108, 226, 172, 382    # logo pixels around the letter (left of the "y")
BAND = (270, 288)                       # logo rows of the bullet trail that crosses the letter
SPAN = (114, 168)                       # letter's width on those rows
reg = logo.crop((X0, Y0, X1, Y1))
px = reg.load(); w, h = reg.size
keep = Image.new("L", reg.size, 0); kp = keep.load()
for y in range(h):
    in_band = BAND[0] <= y + Y0 < BAND[1]
    for x in range(w):
        r, g, b, a = px[x, y]
        if in_band:
            # The trail is semi-transparent over the letter: keep it only inside the letter's width, so the s
            # reads as crossed by it, as in the logo, and no stray line runs off the crop edge.
            if SPAN[0] <= x + X0 <= SPAN[1] and a >= 100:
                kp[x, y] = 255
            continue
        if a < 200: continue
        _, s, v = colorsys.rgb_to_hsv(r / 255, g / 255, b / 255)
        # Bright pixels must be near-white: pale green ones are the glow and the swirl, not the outline.
        if s < (0.12 if v > 0.6 else 0.30):
            kp[x, y] = 255
keep = keep.filter(ImageFilter.MedianFilter(3))
# Close one-pixel gaps where the glow touches the letter's edge, then keep only the letter itself (the largest
# connected region), which drops specks of the logo's grey swirl next to it.
keep = keep.filter(ImageFilter.MaxFilter(3)).filter(ImageFilter.MinFilter(3))
kp = keep.load()
best, seen = [], set()
for sy in range(h):
    for sx in range(w):
        if kp[sx, sy] == 0 or (sx, sy) in seen: continue
        comp, stack = [], [(sx, sy)]; seen.add((sx, sy))
        while stack:
            x, y = stack.pop(); comp.append((x, y))
            for nx, ny in ((x + 1, y), (x - 1, y), (x, y + 1), (x, y - 1)):
                if 0 <= nx < w and 0 <= ny < h and kp[nx, ny] and (nx, ny) not in seen:
                    seen.add((nx, ny)); stack.append((nx, ny))
        if len(comp) > len(best): best = comp
keep = Image.new("L", reg.size, 0); kp = keep.load()
for x, y in best: kp[x, y] = 255
ess = reg.copy(); ess.putalpha(keep)
PAD = 15  # room for the glow blur so it is not clipped to the crop rectangle
padded = Image.new("RGBA", (w + 2 * PAD, h + 2 * PAD), (0, 0, 0, 0))
padded.alpha_composite(ess, (PAD, PAD)); ess = padded; w, h = ess.size
scale = (N * 0.80) / (h - 2 * PAD)
ess = ess.resize((int(w * scale), int(h * scale)), Image.LANCZOS)
tmask = ess.getchannel("A")

def background():
    bg = Image.new("RGBA", (N, N), (8, 12, 18, 255))
    g = Image.new("L", (N, N), 0)
    ImageDraw.Draw(g).ellipse((N * .1, N * .1, N * .9, N * .9), fill=150)
    g = g.filter(ImageFilter.GaussianBlur(N * .12))
    tint = Image.new("RGBA", (N, N), (20, 70, 40, 255)); tint.putalpha(g)
    bg.alpha_composite(tint)
    return bg

for kind in ("navy", "small"):
    img = background()
    ox, oy = (N - ess.width) // 2, (N - ess.height) // 2
    glow = Image.new("RGBA", ess.size, (70, 255, 80, 0))
    glow.putalpha(ImageEnhance.Brightness(tmask.filter(ImageFilter.GaussianBlur(N * .03))).enhance(1.0))
    shadow = Image.new("RGBA", ess.size, (0, 0, 0, 0)); shadow.putalpha(tmask.filter(ImageFilter.GaussianBlur(N * .01)))
    img.alpha_composite(glow, (ox, oy)); img.alpha_composite(glow, (ox, oy))
    img.alpha_composite(shadow, (ox + 6, oy + 8))
    if kind == "small":
        # Bolder white body under the letter so its outline survives 16-24 px.
        bold = Image.new("RGBA", ess.size, (225, 235, 230, 0))
        bold.putalpha(tmask.filter(ImageFilter.MaxFilter(int(N * .03) | 1)))
        img.alpha_composite(bold, (ox, oy))
    img.alpha_composite(ess, (ox, oy))
    # thin green rim
    rim = Image.new("RGBA", (N, N), (0, 0, 0, 0))
    ImageDraw.Draw(rim).rounded_rectangle((6, 6, N - 7, N - 7), radius=int(N * R) - 6, outline=(80, 220, 90, 200), width=12)
    img.alpha_composite(rim)
    img.putalpha(ImageChops.multiply(img.getchannel("A"), rounded_mask(N)))
    img.save(f"{outdir}/emblem_{kind}.png")
