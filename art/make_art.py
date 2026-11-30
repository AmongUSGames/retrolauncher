"""Generates icon.png (48x48), banner.png (256x128) and banner.wav for Retro Launcher."""
from PIL import Image, ImageDraw, ImageFont
import math, struct, wave

FONT = "/usr/share/fonts/truetype/dejavu/DejaVuSans-Bold.ttf"

def vgrad(size, top, bot):
    w, h = size
    im = Image.new("RGB", size)
    px = im.load()
    for y in range(h):
        t = y / max(1, h - 1)
        c = tuple(int(top[i] + (bot[i] - top[i]) * t) for i in range(3))
        for x in range(w):
            px[x, y] = c
    return im

def rr(size, box, r):
    m = Image.new("L", size, 0)
    ImageDraw.Draw(m).rounded_rectangle(box, radius=r, fill=255)
    return m

def device(S):
    """A dark rounded tile holding a 4x3 wall of colored game-cartridge badges."""
    im = Image.new("RGBA", (S, S), (0, 0, 0, 0))
    pad = int(S * .05)
    body = (pad, pad, S - pad, S - pad)
    im.paste(vgrad((S, S), (60, 74, 98), (16, 22, 36)), (0, 0), rr((S, S), body, int(S * .16)))
    d = ImageDraw.Draw(im)
    ow = max(2, S // 40)
    d.rounded_rectangle(body, radius=int(S * .16), outline=(8, 12, 20, 255), width=ow)
    cols = [(150, 190, 90), (170, 110, 220), (90, 120, 230), (230, 90, 80),
            (170, 170, 190), (70, 70, 80), (230, 120, 60), (70, 150, 160),
            (60, 110, 200), (210, 60, 110), (150, 150, 160), (240, 170, 60)]
    gx0, gy0 = S * .15, S * .17
    cw, ch, gap = S * .15, S * .18, S * .035
    for i, c in enumerate(cols):
        x = gx0 + (i % 4) * (cw + gap); y = gy0 + (i // 4) * (ch + gap)
        d.rounded_rectangle((x, y, x + cw, y + ch), radius=int(S * .02), fill=c + (255,), outline=(10, 16, 26, 255), width=max(1, S // 140))
    # play triangle on a cyan bar along the bottom
    by0, by1 = int(S * .74), int(S * .88)
    d.rounded_rectangle((int(S * .15), by0, int(S * .85), by1), radius=int(S * .03), fill=(0, 150, 200, 255), outline=(8, 12, 18, 255), width=max(2, S // 80))
    cx, cy, r = S // 2, (by0 + by1) // 2, int(S * .045)
    d.polygon([(cx - r * .7, cy - r), (cx - r * .7, cy + r), (cx + r * 1.1, cy)], fill=(255, 255, 255, 255))
    return im

def make_icon():
    S = 768
    big = device(S)
    big.resize((48, 48), Image.LANCZOS).save("../icon.png")
    big.resize((192, 192), Image.LANCZOS).save("icon_preview.png")

def make_banner():
    W, H, K = 256, 128, 4
    S = (W * K, H * K)
    im = vgrad(S, (46, 66, 92), (14, 22, 36)).convert("RGBA")
    d = ImageDraw.Draw(im)
    for i in range(6):                       # faint game tiles behind the title
        x = int(S[0] * (0.06 + i * 0.16)); y = int(S[1] * (0.08 if i % 2 == 0 else 0.62))
        d.rounded_rectangle((x, y, x + int(S[0] * .12), y + int(S[1] * .28)), radius=int(S[1] * .04), fill=(0, 170, 218, 70))
    font = ImageFont.truetype(FONT, int(S[1] * 0.17))
    text = "Retro Launcher"
    tw = d.textlength(text, font=font)
    tx = (S[0] - tw) / 2; ty = S[1] * 0.39
    for i in range(14, 0, -1):
        d.text((tx + i * 1.4, ty + i * 1.4), text, font=font, fill=(4, 8, 16, 255))
    d.text((tx, ty), text, font=font, fill=(255, 255, 255, 255), stroke_width=K, stroke_fill=(0, 104, 156, 255))
    out = im.convert("RGB").resize((W, H), Image.LANCZOS)
    out.save("../banner.png"); out.save("banner_preview.png")

def make_audio():
    rate = 32000
    notes = [(523.25, .12), (659.25, .12), (783.99, .12), (1046.5, .40)]
    samples = []
    for f, dur in notes:
        n = int(rate * dur)
        for i in range(n):
            t = i / rate
            env = min(1, i / 120) * math.exp(-t * 5.5)
            samples.append(int(14000 * env * (math.sin(2 * math.pi * f * t) + .3 * math.sin(4 * math.pi * f * t)) / 1.3))
    with wave.open("../banner.wav", "wb") as w:
        w.setnchannels(1); w.setsampwidth(2); w.setframerate(rate)
        w.writeframes(b"".join(struct.pack("<h", s) for s in samples))

if __name__ == "__main__":
    make_icon(); make_banner(); make_audio()
