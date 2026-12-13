"""Generate the original 'Amp Head' skin (images + AmpHead.json) from skins/TUI.json.
Usage: python3 tools/make_amp_skin.py   (run from repo root)"""
import json, math, random, re
from PIL import Image, ImageDraw, ImageFilter

S = 4  # supersample
BRASS = (201, 164, 84); BRASS_D = (120, 92, 38); AMBER = (255, 170, 40)
PANEL = (30, 29, 31)

def knob_frames(bipolar):
    n, sz = 127, 90
    strip = Image.new("RGBA", (sz, sz * n), (0, 0, 0, 0))
    for i in range(n):
        v = i / (n - 1)
        im = Image.new("RGBA", (sz * S, sz * S), (0, 0, 0, 0)); d = ImageDraw.Draw(im)
        c = sz * S / 2
        a0, a1 = 135, 405  # degrees, clockwise from +x (screen coords), 270 sweep
        # track + value arc
        r = 41 * S
        d.arc([c - r, c - r, c + r, c + r], a0, a1, fill=(70, 66, 60, 255), width=3 * S)
        if bipolar:
            mid = (a0 + a1) / 2; ang = a0 + v * (a1 - a0)
            lo, hi = sorted((mid, ang))
        else:
            lo, hi = a0, a0 + v * (a1 - a0)
        if hi - lo > 0.5:
            d.arc([c - r, c - r, c + r, c + r], lo, hi, fill=AMBER + (255,), width=3 * S)
        # knob body: radial brass gradient + knurled rim
        R = 32 * S
        for k in range(R, 0, -2):
            t = k / R
            col = tuple(int(BRASS_D[j] + (BRASS[j] - BRASS_D[j]) * (1 - t) ** 0.7 + 25 * (1 - t) ** 3) for j in range(3))
            d.ellipse([c - k, c - k, c + k, c + k], fill=col + (255,))
        for q in range(36):
            th = math.radians(q * 10)
            d.line([c + math.cos(th) * (R - 5 * S), c + math.sin(th) * (R - 5 * S),
                    c + math.cos(th) * R, c + math.sin(th) * R], fill=(60, 45, 15, 255), width=S)
        d.ellipse([c - R, c - R, c + R, c + R], outline=(40, 30, 10, 255), width=S)
        # pointer
        ang = math.radians(a0 + v * (a1 - a0))
        d.line([c + math.cos(ang) * 10 * S, c + math.sin(ang) * 10 * S,
                c + math.cos(ang) * 28 * S, c + math.sin(ang) * 28 * S], fill=(25, 20, 10, 255), width=4 * S)
        strip.paste(im.resize((sz, sz), Image.LANCZOS), (0, i * sz))
    return strip

def toggle(on):
    im = Image.new("RGBA", (64 * S, 32 * S), (0, 0, 0, 0)); d = ImageDraw.Draw(im)
    d.rounded_rectangle([2 * S, 2 * S, 62 * S, 30 * S], 14 * S, fill=(52, 49, 46, 255), outline=BRASS_D + (255,), width=2 * S)
    x = 46 if on else 18
    d.ellipse([(x - 11) * S, 5 * S, (x + 11) * S, 27 * S], fill=(AMBER if on else (150, 140, 120)) + (255,), outline=(30, 25, 10, 255), width=S)
    return im.resize((64, 32), Image.LANCZOS)

def seg(on):
    im = Image.new("RGBA", (122 * S, 40 * S), (0, 0, 0, 0)); d = ImageDraw.Draw(im)
    d.rounded_rectangle([2 * S, 2 * S, 120 * S, 38 * S], 6 * S,
                        fill=((AMBER + (255,)) if on else (45, 43, 41, 255)), outline=BRASS_D + (255,), width=2 * S)
    return im.resize((122, 40), Image.LANCZOS)

def background():
    random.seed(7)
    W, H = 1280, 800
    im = Image.new("RGB", (W, H), PANEL); px = im.load()
    for y in range(H):  # faint brushed grain
        g = random.randint(-3, 3)
        for x in range(W):
            px[x, y] = tuple(max(0, min(255, PANEL[j] + g + (x * 7 + y) % 3 - 1)) for j in range(3))
    d = ImageDraw.Draw(im)
    for y0 in (0, H - 14):  # brass trim bars top and bottom
        d.rectangle([0, y0, W, y0 + 14], fill=BRASS_D)
        d.rectangle([0, y0 + 3, W, y0 + 5], fill=BRASS)
    return im

if __name__ == "__main__":
    out = "skins/"
    knob_frames(False).save(out + "amp_knob_uni.png")
    knob_frames(True).save(out + "amp_knob_bi.png")
    toggle(True).save(out + "amp_toggle_on.png"); toggle(False).save(out + "amp_toggle_off.png")
    seg(True).save(out + "amp_seg2_on.png"); seg(False).save(out + "amp_seg2_off.png")
    background().save(out + "amp_bg.png")
    t = open(out + "TUI.json").read()
    for a, b in [("knob_uni.png", "amp_knob_uni.png"), ("knob_bi.png", "amp_knob_bi.png"),
                 ("toggle_on.png", "amp_toggle_on.png"), ("toggle_off.png", "amp_toggle_off.png"),
                 ("seg2_on.png", "amp_seg2_on.png"), ("seg2_off.png", "amp_seg2_off.png")]:
        t = t.replace('"%s"' % a, '"%s"' % b)
    t = t.replace('"ff6a6a6c"', '"ffc9a454"')      # parameter names -> brass
    t = t.replace('"ffd31145"', '"ffffaa28"')      # focus outline -> amber
    # page backgrounds (tabs only, not overlays): use the panel image
    d = json.loads(t)
    for tab in d["pageData"]["tabs"]:
        bd = tab["componentDefinition"]["backgroundData"]
        bd["focussed"]["image"] = bd["unfocussed"]["image"] = "amp_bg.png"
    json.dump(d, open(out + "AmpHead.json", "w"))
