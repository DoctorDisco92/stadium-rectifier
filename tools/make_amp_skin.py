"""Generate the original 'Stadium' skin (diamond-plate steel, red machined knobs) as skins/TUI.json.
Reads the layout from skins/Classic.json (the original skin) and writes TUI.json + amp_*.png.
Usage: python3 tools/make_amp_skin.py   (run from repo root; needs Pillow and numpy)"""
import json, math
import numpy as np
from PIL import Image, ImageDraw, ImageFilter

S = 4
RED = (255, 48, 48)
GOLD = "ffd9b45a"

def knob_frames(bipolar):
    n, sz = 127, 90
    strip = Image.new("RGBA", (sz, sz * n), (0, 0, 0, 0))
    a0, a1 = 135, 405
    # static body (brushed red metal), drawn once
    body = Image.new("RGBA", (sz * S, sz * S), (0, 0, 0, 0)); d = ImageDraw.Draw(body)
    c = sz * S / 2; R = 31 * S
    for k in range(R, 0, -2):
        t = k / R
        col = (int(120 + 135 * (1 - t) ** 1.1), int(8 + 45 * (1 - t) ** 2.2), int(10 + 45 * (1 - t) ** 2.2))
        d.ellipse([c - k, c - k, c + k, c + k], fill=col + (255,))
    ov = Image.new("RGBA", body.size, (0, 0, 0, 0)); od = ImageDraw.Draw(ov)   # ImageDraw replaces RGBA pixels, so blend via an overlay
    for q in range(120):  # brushed spokes, kept off the centre so it stays bright
        th = math.radians(q * 3 + 7)
        od.line([c + math.cos(th) * 0.3 * R, c + math.sin(th) * 0.3 * R, c + math.cos(th) * R, c + math.sin(th) * R],
                fill=(255, 190, 190, 22) if q % 2 else (90, 0, 0, 22), width=S)
    od.ellipse([c - 0.3 * R, c - 0.42 * R, c + 0.3 * R, c + 0.18 * R], fill=(255, 140, 130, 60))  # sheen
    clip = Image.new("L", body.size, 0); ImageDraw.Draw(clip).ellipse([c - R, c - R, c + R, c + R], fill=255)
    ov.putalpha(Image.fromarray(np.minimum(np.asarray(ov.getchannel("A")), np.asarray(clip))))
    body = Image.alpha_composite(body, ov); d = ImageDraw.Draw(body)
    d.ellipse([c - R, c - R, c + R, c + R], outline=(25, 4, 4, 255), width=2 * S)
    for i in range(n):
        v = i / (n - 1)
        r = 40 * S
        glow = Image.new("RGBA", (sz * S, sz * S), (0, 0, 0, 0)); g = ImageDraw.Draw(glow)
        g.arc([c - r, c - r, c + r, c + r], a0, a1, fill=(70, 66, 66, 255), width=3 * S)
        if bipolar:
            mid = (a0 + a1) / 2; ang = a0 + v * (a1 - a0); lo, hi = sorted((mid, ang))
        else:
            lo, hi = a0, a0 + v * (a1 - a0)
        lit = Image.new("RGBA", (sz * S, sz * S), (0, 0, 0, 0)); l = ImageDraw.Draw(lit)
        if hi - lo > 0.5:
            l.arc([c - r, c - r, c + r, c + r], lo, hi, fill=RED + (255,), width=3 * S)
        halo = lit.filter(ImageFilter.GaussianBlur(3 * S))
        im = Image.alpha_composite(glow, halo); im = Image.alpha_composite(im, halo); im = Image.alpha_composite(im, lit)
        im = Image.alpha_composite(im, body)
        d2 = ImageDraw.Draw(im)
        ang = math.radians(a0 + v * (a1 - a0))
        d2.line([c + math.cos(ang) * 12 * S, c + math.sin(ang) * 12 * S,
                 c + math.cos(ang) * 27 * S, c + math.sin(ang) * 27 * S], fill=(255, 225, 225, 255), width=3 * S)
        strip.paste(im.resize((sz, sz), Image.LANCZOS), (0, i * sz))
    return strip

def toggle(on):
    im = Image.new("RGBA", (64 * S, 32 * S), (0, 0, 0, 0)); d = ImageDraw.Draw(im)
    d.rounded_rectangle([2 * S, 2 * S, 62 * S, 30 * S], 14 * S, fill=(30, 26, 26, 255), outline=(110, 100, 100, 255), width=2 * S)
    x = 46 if on else 18
    d.ellipse([(x - 11) * S, 5 * S, (x + 11) * S, 27 * S], fill=(RED if on else (150, 140, 140)) + (255,), outline=(20, 5, 5, 255), width=S)
    return im.resize((64, 32), Image.LANCZOS)

def seg(on):
    im = Image.new("RGBA", (122 * S, 40 * S), (0, 0, 0, 0)); d = ImageDraw.Draw(im)
    d.rounded_rectangle([2 * S, 2 * S, 120 * S, 38 * S], 6 * S, fill=((200, 30, 30, 255) if on else (28, 26, 26, 255)),
                        outline=(110, 100, 100, 255), width=2 * S)
    return im.resize((122, 40), Image.LANCZOS)

def lug(w=74, h=20, ss=4):
    """One raised diamond-plate lozenge, lit from the upper left, as an RGBA image."""
    W, H = w * ss, h * ss
    y, x = np.mgrid[0:H, 0:W].astype(np.float32)
    u = (x - W / 2) / (W / 2); v = (y - H / 2) / (H / 2)
    r = np.abs(u) ** 2.2 + np.abs(v) ** 2.2
    inside = np.clip((1 - r) * 5, 0, 1)
    dome = np.sqrt(np.clip(1 - r, 0, 1))
    shade = np.clip(0.35 + 0.35 * dome - 0.3 * u - 0.45 * v, 0, 1)
    lum = 55 + 105 * shade
    a = Image.fromarray(np.stack([lum, lum * 1.01, lum * 1.05, inside * 255], -1).astype(np.uint8), "RGBA")
    return a.resize((w, h), Image.LANCZOS)

def background():
    rng = np.random.default_rng(11)
    W, H = 1280, 800
    base = np.full((H, W, 3), (30, 32, 36), np.float32)
    base += rng.normal(0, 3, (H, W, 1)).astype(np.float32)
    im = Image.fromarray(np.clip(base, 0, 255).astype(np.uint8)).convert("RGBA")
    L = lug(); P = 84
    for j in range(-1, H // P + 2):
        for i in range(-1, W // P + 2):
            ang = 45 if (i + j) % 2 == 0 else -45
            t = L.rotate(ang, expand=True, resample=Image.BICUBIC)
            px, py = i * P + P // 2, j * P + P // 2
            sh = Image.new("RGBA", t.size, (0, 0, 0, 0)); sh.putalpha(t.getchannel("A").point(lambda p: p * 6 // 10))
            im.alpha_composite(sh.filter(ImageFilter.GaussianBlur(2)), (px - t.width // 2 + 3, py - t.height // 2 + 4))
            im.alpha_composite(t, (px - t.width // 2, py - t.height // 2))
    a = np.asarray(im.convert("RGB")).astype(np.float32)
    y, x = np.mgrid[0:H, 0:W].astype(np.float32)
    vig = 1.05 - 0.75 * (((x - W / 2) / (W / 2)) ** 2 * 0.7 + ((y - 300) / 500) ** 2 * 0.8)
    a *= np.clip(vig, 0.3, 1.05)[..., None]
    out = Image.fromarray(np.clip(a, 0, 255).astype(np.uint8))
    d = ImageDraw.Draw(out)
    for y0 in (0, H - 8):
        d.rectangle([0, y0, W, y0 + 6], fill=(150, 112, 40)); d.rectangle([0, y0 + 2, W, y0 + 3], fill=(215, 175, 85))
    return out

if __name__ == "__main__":
    o = "skins/"
    knob_frames(False).save(o + "amp_knob_uni.png"); knob_frames(True).save(o + "amp_knob_bi.png")
    toggle(True).save(o + "amp_toggle_on.png"); toggle(False).save(o + "amp_toggle_off.png")
    seg(True).save(o + "amp_seg2_on.png"); seg(False).save(o + "amp_seg2_off.png")
    background().save(o + "amp_bg.png")
    t = open(o + "Classic.json").read()
    for a, b in [("knob_uni.png", "amp_knob_uni.png"), ("knob_bi.png", "amp_knob_bi.png"),
                 ("toggle_on.png", "amp_toggle_on.png"), ("toggle_off.png", "amp_toggle_off.png"),
                 ("seg2_on.png", "amp_seg2_on.png"), ("seg2_off.png", "amp_seg2_off.png")]:
        t = t.replace('"%s"' % a, '"%s"' % b)
    t = t.replace('"ff6a6a6c"', '"' + GOLD + '"').replace('"ffd31145"', '"ffff3030"')
    d = json.loads(t)
    for tab in d["pageData"]["tabs"]:
        bd = tab["componentDefinition"]["backgroundData"]
        bd["focussed"]["image"] = bd["unfocussed"]["image"] = "amp_bg.png"
    json.dump(d, open(o + "TUI.json", "w"))
