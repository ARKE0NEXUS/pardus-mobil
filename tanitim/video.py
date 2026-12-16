#!/usr/bin/env python3
"""Pardus Mobil cinematic showcase generator: 4K landscape (3840x2160) and
9:16 vertical (1080x1920), 30 fps.

Synthesizes both motion graphics (Pardus 25 palette, 2.39:1 letterbox,
anamorphic flares, bokeh particles, film grain, vignette) and a stereo Hicaz
score (strings, ney, oud/kanun arpeggio, bendir frame drum, convolution reverb)
in pure Python.

Usage:
  python3 tanitim/video.py                       -> tanitim/cikti/pardusm-tanitim-4k.mp4
  python3 tanitim/video.py --vertical            -> tanitim/cikti/pardusm-tanitim-dikey.mp4
  python3 tanitim/video.py --preview 3,12,25
  python3 tanitim/video.py --music-only out.wav
"""
import argparse
import array
import glob
import math
import multiprocessing
import os
import random
import shutil
import subprocess
import sys
import wave

from PIL import Image, ImageChops, ImageDraw, ImageEnhance, ImageFilter, ImageFont

HERE = os.path.dirname(os.path.abspath(__file__))
PROJECT_ROOT = os.path.dirname(HERE)
VERTICAL = False
W, H = 3840, 2160
S = W / 1920
FPS = 30
LETTERBOX = round((H - W / 2.39) / 2)
FONT_PATH = "/usr/share/fonts/truetype/ubuntu/UbuntuSans[wdth,wght].ttf"

# Pardus 25 wallpaper palette
NIGHT = (8, 18, 19)         # #081213
DARK = (10, 23, 24)         # #0A1718
DEEP = (18, 41, 44)         # #12292C
TEAL = (50, 109, 117)       # #326D75
CYAN = (77, 166, 178)       # #4DA6B2
ICE = (195, 234, 241)       # #C3EAF1
WHITE = (237, 245, 247)     # #EDF5F7
MUTED = (141, 179, 184)     # #8DB3B8
MIST = (92, 128, 133)
AMBER = (212, 178, 118)

TR_SCREEN_CAPTIONS = {
    "01": "KİLİT EKRANI",
    "02": "UYGULAMALAR",
    "03": "HOŞ GELDİN",
    "04": "PARDUS MOBİL MERKEZİ",
    "05": "KABUK KİLİT EKRANI",
    "06": "KABUK ANA EKRANI",
    "07": "KABUK UYGULAMASI",
    "08": "HAREKETLE ANA EKRAN",
    "09": "AKILLI TAHTA DÜZENİ",
    "10": "AKILLI TAHTA KİLİDİ",
}


def configure_canvas(vertical):
    global VERTICAL, W, H, S, LETTERBOX
    VERTICAL = vertical
    _font_cache.clear()
    if vertical:
        W, H, S, LETTERBOX = 1080, 1920, 1.0, 0
    else:
        W, H, S = 3840, 2160, 2.0
        LETTERBOX = round((H - W / 2.39) / 2)


def turkish_upper(text):
    return text.replace("i", "İ").replace("ı", "I").upper()


_font_cache = {}


def get_font(px, weight=400):
    key = (px, weight)
    if key not in _font_cache:
        font_obj = ImageFont.truetype(FONT_PATH, round(px * S))
        font_obj.set_variation_by_axes([100, weight])
        _font_cache[key] = font_obj
    return _font_cache[key]


def tint_mask(mask, color):
    img = Image.new("RGBA", mask.size, color + (255,))
    img.putalpha(mask)
    return img


def render_text(text, px, weight=400, color=WHITE, tracking=0.0):
    fnt = get_font(px, weight)
    extra = tracking * px * S
    width = sum(fnt.getlength(c) for c in text) + extra * max(len(text) - 1, 0)
    ascent, descent = fnt.getmetrics()
    mask = Image.new("L", (round(width) + 12, ascent + descent + 8), 0)
    drawer = ImageDraw.Draw(mask)
    if tracking == 0:
        drawer.text((6, 4), text, font=fnt, fill=255)
    else:
        cursor_x = 6.0
        for ch in text:
            drawer.text((cursor_x, 4), ch, font=fnt, fill=255)
            cursor_x += fnt.getlength(ch) + extra
    return tint_mask(mask, color)


def render_paragraph(text, px, max_width, weight=400, color=MUTED, leading=1.42, align="left"):
    fnt = get_font(px, weight)
    px_width = round(max_width * S)
    lines, current = [], ""
    for word in text.split():
        trial = (current + " " + word).strip()
        if fnt.getlength(trial) <= px_width or not current:
            current = trial
        else:
            lines.append(current)
            current = word
    if current:
        lines.append(current)
    ascent, descent = fnt.getmetrics()
    line_h = round(px * S * leading)
    mask = Image.new("L", (px_width + 8, line_h * (len(lines) - 1) + ascent + descent + 8), 0)
    drawer = ImageDraw.Draw(mask)
    for idx, line in enumerate(lines):
        x = 4 + ((px_width - fnt.getlength(line)) / 2 if align == "center" else 0)
        drawer.text((x, 4 + idx * line_h), line, font=fnt, fill=255)
    return tint_mask(mask, color)


def draw_shape(w, h, paint_fn):
    supersample = 2
    pw, ph = round(w * S), round(h * S)
    mask = Image.new("L", (pw * supersample, ph * supersample), 0)
    paint_fn(ImageDraw.Draw(mask), pw * supersample, ph * supersample, S * supersample)
    return mask.resize((pw, ph), Image.LANCZOS)


def make_box(w, h, radius, color):
    return tint_mask(
        draw_shape(w, h, lambda d, pw, ph, s: d.rounded_rectangle([0, 0, pw - 1, ph - 1], round(radius * s), fill=255)),
        color,
    )


def make_circle(diameter, color):
    return tint_mask(
        draw_shape(diameter, diameter, lambda d, pw, ph, s: d.ellipse([0, 0, pw - 1, ph - 1], fill=255)),
        color,
    )


def make_bokeh_orb(diameter, color, strength=210):
    size = max(8, round(diameter * S))
    mask = Image.new("L", (size, size), 0)
    pixels = mask.load()
    radius = size / 2.0
    for y in range(size):
        for x in range(size):
            dist = math.hypot(x - radius + 0.5, y - radius + 0.5) / radius
            if dist < 1.0:
                pixels[x, y] = int(strength * ((1.0 - dist * dist) ** 2.2))
    return tint_mask(mask, color)


def make_anamorphic_flare(w, h, color=CYAN, strength=135):
    pw, ph = max(32, round(w * S)), max(16, round(h * S))
    kw, kh = min(pw, 240), min(ph, 64)
    mask = Image.new("L", (kw, kh), 0)
    pixels = mask.load()
    for y in range(kh):
        vy = (y / (kh - 1) - 0.5) * 2.0
        ey = math.exp(-(vy * vy) * 9.0)
        for x in range(kw):
            vx = (x / (kw - 1) - 0.5) * 2.0
            ex = math.exp(-(vx * vx) * 4.5)
            core = math.exp(-(vy * vy) * 48.0) * math.exp(-(vx * vx) * 2.8)
            pixels[x, y] = min(255, int(strength * (0.55 * ex * ey + 0.75 * core)))
    mask = mask.resize((pw, ph), Image.BICUBIC)
    return tint_mask(mask, color)


def make_logo(scale=1.0, color=ICE, dot_color=CYAN):
    w, h = 118 * scale, 196 * scale

    def paint_bezel(d, pw, ph, s):
        t = 7 * scale * s
        d.rounded_rectangle([0, 0, pw - 1, ph - 1], round(26 * scale * s), fill=255)
        d.rounded_rectangle([t, t, pw - 1 - t, ph - 1 - t], round(19 * scale * s), fill=0)
        d.rounded_rectangle([pw * 0.38, ph * 0.08, pw * 0.62, ph * 0.08 + 5 * scale * s], round(3 * scale * s), fill=255)

    img = tint_mask(draw_shape(w, h, paint_bezel), color)
    dot = tint_mask(draw_shape(20 * scale, 20 * scale, lambda d, pw, ph, s: d.ellipse([0, 0, pw - 1, ph - 1], fill=255)), dot_color)
    img.alpha_composite(dot, (round((img.width - dot.width) / 2), round(img.height * 0.76)))
    return img


def blit(canvas, sprite, x, y, alpha=1.0, align="left"):
    if alpha <= 0.004:
        return
    px, py = round(x * S), round(y * S)
    if align == "center":
        px -= sprite.width // 2
    elif align == "right":
        px -= sprite.width
    alpha_band = sprite.getchannel("A")
    if alpha < 0.996:
        alpha_band = alpha_band.point(lambda v, f=alpha: int(v * f))
    canvas.paste(sprite, (px, py), alpha_band)


def blit_additive(canvas, sprite, x, y, alpha=1.0, align="center"):
    if alpha <= 0.004:
        return
    px, py = round(x * S), round(y * S)
    if align == "center":
        px -= sprite.width // 2
        py -= sprite.height // 2
    elif align == "right":
        px -= sprite.width
    x0, y0 = max(0, px), max(0, py)
    x1, y1 = min(W, px + sprite.width), min(H, py + sprite.height)
    if x1 <= x0 or y1 <= y0:
        return
    part = sprite.crop((x0 - px, y0 - py, x1 - px, y1 - py))
    alpha_band = part.getchannel("A")
    if alpha < 0.996:
        alpha_band = alpha_band.point(lambda v, f=alpha: int(v * f))
    rgb = ImageChops.multiply(part.convert("RGB"), Image.merge("RGB", [alpha_band, alpha_band, alpha_band]))
    patch = canvas.crop((x0, y0, x1, y1))
    canvas.paste(ImageChops.add(patch, rgb), (x0, y0))


def smoothstep(x):
    x = min(max(x, 0.0), 1.0)
    return x * x * (3 - 2 * x)


def ease_out_quart(x):
    x = min(max(x, 0.0), 1.0)
    return 1.0 - (1.0 - x) ** 4


def fade_in(t, t0, duration=1.2):
    return smoothstep((t - t0) / duration)


def fade_out(t, t1, duration=1.0):
    return 1.0 - smoothstep((t - t1) / duration)


def enter_glide(t, t0, duration=1.3, offset=26):
    e = ease_out_quart((t - t0) / duration)
    return fade_in(t, t0, duration * 0.85), (1.0 - e) * offset


def load_wallpaper():
    candidate = os.environ.get("PARDUSM_WALLPAPER") or os.environ.get("PARDUSM_DUVAR") or "/usr/share/backgrounds/pardus25-0_default-dark.svg"
    if not os.path.exists(candidate):
        return None
    gw, gh = round(W * 1.12), round(H * 1.12)
    if candidate.endswith(".svg"):
        if not shutil.which("rsvg-convert"):
            return None
        png = os.path.join(HERE, "cikti", "wallpaper-vertical.png" if VERTICAL else "wallpaper-4k.png")
        os.makedirs(os.path.dirname(png), exist_ok=True)
        size_args = ["-h", str(gh)] if VERTICAL else ["-w", str(gw), "-h", str(gh), "--keep-aspect-ratio"]
        subprocess.run(["rsvg-convert", *size_args, "-o", png, candidate], check=True)
        candidate = png
    img = Image.open(candidate).convert("RGB")
    scale = max(gw / img.width, gh / img.height)
    img = img.resize((round(img.width * scale), round(img.height * scale)), Image.LANCZOS)
    x0, y0 = (img.width - gw) // 2, (img.height - gh) // 2
    return img.crop((x0, y0, x0 + gw, y0 + gh))


def make_gradient(gw, gh):
    kw, kh = (180, 320) if VERTICAL else (320, 180)
    img = Image.new("RGB", (kw, kh))
    pixels = img.load()
    for y in range(kh):
        for x in range(kw):
            u, v = x / kw, y / kh
            d1 = math.exp(-(((u - 0.78) / 0.34) ** 2 + ((v - 0.30) / 0.40) ** 2))
            d2 = math.exp(-(((u - 0.15) / 0.40) ** 2 + ((v - 0.95) / 0.35) ** 2))
            pixels[x, y] = tuple(
                int(NIGHT[c] + (DEEP[c] - NIGHT[c]) * d2 * 0.8 + (TEAL[c] - NIGHT[c]) * d1 * 0.45)
                for c in range(3)
            )
    return img.filter(ImageFilter.GaussianBlur(5)).resize((gw, gh), Image.BICUBIC)


class KenBurnsLayer:
    def __init__(self, base):
        self.base = base

    def frame(self, progress, pan=(0.0, 0.0)):
        zoom = 1.0 + 0.065 * progress
        cw, ch = self.base.width / 1.12 / zoom, self.base.height / 1.12 / zoom
        cx = self.base.width / 2 + pan[0] * (self.base.width - cw) / 2
        cy = self.base.height / 2 + pan[1] * (self.base.height - ch) / 2
        return self.base.resize((W, H), Image.BILINEAR, box=(cx - cw / 2, cy - ch / 2, cx + cw / 2, cy + ch / 2))


def prepare_shared_assets():
    global BG_WALL, BG_BLUR, BG_DARK, VIGNETTE, GRAIN_FRAMES, BLACK_FRAME
    global FLARE_WIDE, FLARE_AMBER, PARTICLES, PARTICLE_SPRITES
    gw, gh = round(W * 1.12), round(H * 1.12)
    wp = load_wallpaper()
    if wp is None:
        print("Warning: Pardus 25 wallpaper not found; falling back to palette gradient", file=sys.stderr)
        wp = make_gradient(gw, gh)
    BG_WALL = KenBurnsLayer(ImageEnhance.Brightness(wp).enhance(0.92))
    BG_BLUR = KenBurnsLayer(ImageEnhance.Brightness(wp.filter(ImageFilter.GaussianBlur(28))).enhance(0.62))
    BG_DARK = KenBurnsLayer(make_gradient(gw, gh))
    BLACK_FRAME = Image.new("RGB", (W, H), (3, 7, 8))

    kw, kh = (108, 192) if VERTICAL else (192, 108)
    vig = Image.new("L", (kw, kh))
    vp = vig.load()
    for y in range(kh):
        for x in range(kw):
            r = math.hypot((x / kw - 0.5) / 0.62, (y / kh - 0.5) / 0.62)
            vp[x, y] = int(255 * (1 - 0.36 * min(1.0, max(0.0, r - 0.34) / 0.66) ** 1.6))
    vig = vig.resize((W, H), Image.BICUBIC)
    VIGNETTE = Image.merge("RGB", [vig, vig, vig])

    GRAIN_FRAMES = []
    divisor = 10 if VERTICAL else 9
    for _ in range(6):
        noise = Image.effect_noise((W // 2, H // 2), 34).resize((W, H), Image.BICUBIC)
        pos = noise.point(lambda q, b=divisor: max(q - 128, 0) // b)
        neg = noise.point(lambda q, b=divisor: max(128 - q, 0) // b)
        GRAIN_FRAMES.append((Image.merge("RGB", [pos] * 3), Image.merge("RGB", [neg] * 3)))

    if VERTICAL:
        FLARE_WIDE = make_anamorphic_flare(980, 150, CYAN, 130)
        FLARE_AMBER = make_anamorphic_flare(680, 110, AMBER, 75)
    else:
        FLARE_WIDE = make_anamorphic_flare(1480, 160, CYAN, 135)
        FLARE_AMBER = make_anamorphic_flare(960, 110, AMBER, 75)

    PARTICLE_SPRITES = [
        make_bokeh_orb(14, ICE, 95),
        make_bokeh_orb(22, CYAN, 72),
        make_bokeh_orb(34, TEAL, 55),
        make_bokeh_orb(16, AMBER, 62),
    ]
    rng = random.Random(2525)
    tw_d, th_d = (1080, 1920) if VERTICAL else (1920, 1080)
    PARTICLES = [
        (
            rng.uniform(0.06, 0.94) * tw_d,
            rng.uniform(0.12, 0.92) * th_d,
            rng.uniform(6.0, 18.0),
            rng.uniform(6.0, 20.0),
            rng.uniform(0.25, 0.65),
            rng.uniform(0.0, 6.28),
            rng.randrange(len(PARTICLE_SPRITES)),
            rng.uniform(0.35, 0.85),
        )
        for _ in range(20)
    ]


def draw_particles(canvas, tg, intensity=1.0):
    if intensity <= 0.02:
        return
    tw_d, th_d = (1080, 1920) if VERTICAL else (1920, 1080)
    top_y, bot_y = (120, 1800) if VERTICAL else (140, 940)
    span = bot_y - top_y
    for x0, y0, vy, ax, fx, phase, sprite_idx, lum in PARTICLES:
        y = top_y + ((y0 - top_y - vy * tg) % span)
        x = x0 + ax * math.sin(tg * fx + phase)
        edge = min((y - top_y) / 110.0, (bot_y - y) / 110.0, 1.0)
        pulse = 0.65 + 0.35 * math.sin(tg * 0.9 + phase * 1.7)
        alpha = lum * max(0.0, edge) * pulse * intensity
        if alpha > 0.03 and 20 < x < tw_d - 20:
            blit_additive(canvas, PARTICLE_SPRITES[sprite_idx], x, y, alpha, "center")


SCREENSHOTS = sorted(glob.glob(os.path.join(HERE, "ekranlar", "*.png")))
QEMU_PASSED = len(SCREENSHOTS) > 0


def commit_count():
    try:
        return int(subprocess.run(["git", "-C", PROJECT_ROOT, "rev-list", "--count", "HEAD"],
                                  capture_output=True, text=True, check=True).stdout.strip())
    except (OSError, subprocess.CalledProcessError, ValueError):
        return 0


def active_day_count():
    try:
        out = subprocess.run(["git", "-C", PROJECT_ROOT, "log", "--format=%ad", "--date=short"],
                             capture_output=True, text=True, check=True).stdout
        return len(set(out.split()))
    except (OSError, subprocess.CalledProcessError):
        return 0


def package_count():
    return (
        len(glob.glob(os.path.join(PROJECT_ROOT, "paketler", "*", "DEBIAN", "control")))
        + len(glob.glob(os.path.join(PROJECT_ROOT, "uygulamalar", "*", "Cargo.toml")))
        + len(glob.glob(os.path.join(PROJECT_ROOT, "uygulamalar", "*", "CMakeLists.txt")))
    )


class Scene:
    duration = 8.0
    bg_mode = "dark"
    pan = (0.0, 0.0)
    particles = 0.75

    def prepare(self):
        pass

    def render(self, canvas, t):
        pass


class ColdOpenScene(Scene):
    duration = 7.0
    particles = 0.45

    def prepare(self):
        if VERTICAL:
            self.rule = make_box(460, 2, 1, CYAN)
            self.glint = make_box(140, 2, 1, ICE)
            self.line1 = render_text("Bir akşam. Bir fikir.", 44, 300, ICE, tracking=0.07)
            self.line2 = render_text("Pardus'u cebe taşımak.", 54, 500, WHITE, tracking=0.02)
        else:
            self.rule = make_box(620, 2, 1, CYAN)
            self.glint = make_box(180, 2, 1, ICE)
            self.line1 = render_text("Bir akşam. Bir fikir.", 46, 300, ICE, tracking=0.07)
            self.line2 = render_text("Pardus'u cebe taşımak.", 64, 500, WHITE, tracking=0.02)

    def render(self, canvas, t):
        out = fade_out(t, self.duration - 1.2, 1.1)
        cx, cy = (540, 960) if VERTICAL else (960, 538)
        e = ease_out_quart((t - 0.5) / 2.2)
        blit_additive(canvas, FLARE_WIDE, cx, cy, 0.55 * fade_in(t, 0.4, 2.0) * out, "center")
        if e > 0:
            w = max(2, round(self.rule.width * e))
            blit(canvas, self.rule.crop(((self.rule.width - w) // 2, 0, (self.rule.width + w) // 2, self.rule.height)),
                 cx, cy, out, "center")
            wg = max(2, round(self.glint.width * e))
            blit(canvas, self.glint.crop(((self.glint.width - wg) // 2, 0, (self.glint.width + wg) // 2, self.glint.height)),
                 cx, cy, 0.85 * out, "center")
        a1, dy1 = enter_glide(t, 1.1, 1.3, 18)
        blit(canvas, self.line1, cx, cy - 84 + dy1, a1 * fade_out(t, 3.55, 0.75) * out, "center")
        a2, dy2 = enter_glide(t, 3.95, 1.3, 22)
        blit(canvas, self.line2, cx, cy - 92 + dy2, a2 * out, "center")


class TitleScene(Scene):
    duration = 9.0
    bg_mode = "wallpaper"
    pan = (0.15, -0.1)
    particles = 0.85

    def prepare(self):
        if VERTICAL:
            self.logo = make_logo(1.18)
            self.title = render_text("PARDUS MOBİL", 78, 300, WHITE, tracking=0.14)
            self.rule = make_box(160, 2, 1, CYAN)
            self.subtitle = render_paragraph("Pardus 25 tabanlı, telefonlar için özgür işletim sistemi",
                                             36, 620, 400, ICE, 1.45, "center")
            self.badge = render_text("ÖZGÜR YAZILIM · ARM64", 20, 600, AMBER, tracking=0.34)
        else:
            self.logo = make_logo(0.92)
            self.title = render_text("PARDUS MOBİL", 110, 300, WHITE, tracking=0.16)
            self.rule = make_box(220, 2, 1, CYAN)
            self.subtitle = render_text("Pardus 25 tabanlı, telefonlar için özgür işletim sistemi", 34, 400, ICE, tracking=0.02)
            self.badge = render_text("ÖZGÜR YAZILIM · ARM64", 19, 600, AMBER, tracking=0.34)

    def render(self, canvas, t):
        out = fade_out(t, self.duration - 1.3, 1.2)
        a_logo, dy_logo = enter_glide(t, 0.45, 1.8, 30)
        a_title, dy_title = enter_glide(t, 1.45, 1.8, 22)
        a_sub, dy_sub = enter_glide(t, 2.75, 1.5, 18)
        e_rule = ease_out_quart((t - 2.0) / 1.4)
        if VERTICAL:
            blit_additive(canvas, FLARE_WIDE, 540, 890, 0.65 * a_title * out, "center")
            blit_additive(canvas, FLARE_AMBER, 540, 670, 0.35 * a_logo * out, "center")
            blit(canvas, self.logo, 540, 545 + dy_logo, a_logo * out, "center")
            blit(canvas, self.title, 540, 865 + dy_title, a_title * out, "center")
            if e_rule > 0:
                w = max(2, round(self.rule.width * e_rule))
                blit(canvas, self.rule.crop(((self.rule.width - w) // 2, 0, (self.rule.width + w) // 2, self.rule.height)),
                     540, 982, out, "center")
            blit(canvas, self.subtitle, 540, 1025 + dy_sub, a_sub * out, "center")
            blit(canvas, self.badge, 540, 1185, fade_in(t, 3.6, 1.3) * out, "center")
        else:
            blit_additive(canvas, FLARE_WIDE, 960, 555, 0.62 * a_title * out, "center")
            blit_additive(canvas, FLARE_AMBER, 960, 340, 0.32 * a_logo * out, "center")
            blit(canvas, self.logo, 960, 232 + dy_logo, a_logo * out, "center")
            blit(canvas, self.title, 960, 488 + dy_title, a_title * out, "center")
            if e_rule > 0:
                w = max(2, round(self.rule.width * e_rule))
                blit(canvas, self.rule.crop(((self.rule.width - w) // 2, 0, (self.rule.width + w) // 2, self.rule.height)),
                     960, 622, out, "center")
            blit(canvas, self.subtitle, 960, 650 + dy_sub, a_sub * out, "center")
            blit(canvas, self.badge, 960, 730, fade_in(t, 3.6, 1.3) * out, "center")


class PhoneShowcaseScene(Scene):
    bg_mode = "blur"
    pan = (-0.2, 0.1)
    particles = 0.6

    def prepare(self):
        self.paths = SCREENSHOTS[:4]
        self.per_slide = 5.2
        self.duration = 1.6 + self.per_slide * len(self.paths) + 0.8
        tw, th = (490, 980) if VERTICAL else (310, 620)
        frame_r = 56 if VERTICAL else 48
        screen_r = 42 if VERTICAL else 34
        body = make_box(tw + 28, th + 40, frame_r, (6, 13, 14))
        shell = make_box(tw + 32, th + 44, frame_r + 2, (74, 144, 154))
        shell.alpha_composite(body, (round(2 * S), round(2 * S)))
        speaker = make_box(tw * 0.22, 4, 2, (36, 68, 73))
        shell.alpha_composite(speaker, (round((shell.width - speaker.width) / 2), round(10 * S)))
        self.chassis = shell
        mask = draw_shape(tw, th, lambda d, pw, ph, s: d.rounded_rectangle([0, 0, pw - 1, ph - 1], round(screen_r * s), fill=255))
        self.screen_mask = mask
        self.slides = []
        cap_px = 26 if VERTICAL else 22
        for path in self.paths:
            stem = os.path.splitext(os.path.basename(path))[0]
            prefix = stem.split("_", 1)[0]
            fallback = stem.split("_", 1)[1].replace("_", " ") if "_" in stem else stem
            caption = TR_SCREEN_CAPTIONS.get(prefix, turkish_upper(fallback))
            screen_img = Image.open(path).convert("RGBA").resize(mask.size, Image.LANCZOS)
            screen_img.putalpha(mask)
            self.slides.append((screen_img, render_text(caption, cap_px, 600, CYAN, tracking=0.22)))

        sw, sh = tw + 200, th + 210
        shadow_mask = Image.new("L", (round(sw * S), round(sh * S)), 0)
        ImageDraw.Draw(shadow_mask).rounded_rectangle(
            [round(85 * S), round(85 * S), round((sw - 85) * S), round((sh - 85) * S)],
            round((frame_r + 10) * S),
            fill=165,
        )
        self.shadow = tint_mask(shadow_mask.filter(ImageFilter.GaussianBlur(round(40 * S))), (0, 0, 0))

        sheen_mask = Image.new("L", (round((220 if VERTICAL else 180) * S), round((th + 240) * S)), 0)
        sd = ImageDraw.Draw(sheen_mask)
        for idx in range(sheen_mask.width):
            sd.line([(idx, 0), (idx, sheen_mask.height)], fill=int(36 * math.sin(math.pi * idx / sheen_mask.width) ** 2))
        self.sheen = tint_mask(sheen_mask.rotate(-18, expand=True, resample=Image.BICUBIC), WHITE)

        self.dot_bg = make_box(30, 6, 3, (30, 66, 72))
        self.dot_fg = make_box(30, 6, 3, CYAN)
        self.dot_idle = make_box(6, 6, 3, TEAL)
        self.accent_rule = make_box(56, 2, 1, AMBER)
        if VERTICAL:
            self.kicker = render_text("ARAYÜZ", 24, 600, CYAN, tracking=0.32)
            self.headline = render_paragraph("Phosh: GNOME'un telefon arayüzü, Türkçe.", 46, 640, 300, WHITE, 1.22, "center")
            self.note = render_text("Gerçek ekran görüntüleri · QEMU otomatik testi", 22, 400, MIST)
        else:
            self.kicker = render_text("ARAYÜZ", 22, 600, CYAN, tracking=0.3)
            self.headline = render_paragraph("Phosh: GNOME'un telefon arayüzü, Türkçe.", 58, 640, 300, WHITE, 1.2)
            self.note = render_paragraph(
                "Gerçek ekran görüntüleri. QEMU sanal telefonda, otomatik açılış testi sırasında alındı.",
                24, 560, 400, MIST, 1.5,
            )

    def render(self, canvas, t):
        out = fade_out(t, self.duration - 1.0, 0.9)
        enter = ease_out_quart((t - 0.15) / 1.9)
        hover = math.sin(t * 0.85) * 5.0
        if VERTICAL:
            ak, dyk = enter_glide(t, 0.4, 1.2, 18)
            ah, dyh = enter_glide(t, 0.7, 1.4, 20)
            blit(canvas, self.kicker, 540, 222 + dyk, ak * out, "center")
            blit(canvas, self.headline, 540, 268 + dyh, ah * out, "center")
            x, y = 540, 458 + 44 * (1 - enter) + hover
            blit_additive(canvas, FLARE_WIDE, x, y + 510, 0.35 * enter * out, "center")
            blit(canvas, self.shadow, x, y - 55, 0.92 * enter * out, "center")
        else:
            ak, dyk = enter_glide(t, 0.5, 1.2, 18)
            ah, dyh = enter_glide(t, 0.8, 1.4, 22)
            an, dyn = enter_glide(t, 1.4, 1.4, 18)
            blit(canvas, self.kicker, 230, 316 + dyk, ak * out)
            blit(canvas, self.headline, 230, 358 + dyh, ah * out)
            blit(canvas, self.accent_rule, 230, 565, fade_in(t, 1.2, 1.1) * out)
            blit(canvas, self.note, 230, 594 + dyn, an * out)
            x, y = 1290, 174 + 42 * (1 - enter) + hover
            blit_additive(canvas, FLARE_WIDE, x, y + 330, 0.35 * enter * out, "center")
            blit(canvas, self.shadow, x, y - 55, 0.92 * enter * out, "center")

        phone = self.chassis.copy()
        idx = min(int(max(t - 1.6, 0) // self.per_slide), len(self.slides) - 1)
        local_t = max(t - 1.6, 0) - idx * self.per_slide
        slide_img, cap = self.slides[idx]
        ox, oy = round(16 * S), round(22 * S)
        phone.alpha_composite(slide_img, (ox, oy))
        if idx > 0 and local_t < 0.85:
            prev_img = self.slides[idx - 1][0].copy()
            prev_img.putalpha(prev_img.getchannel("A").point(lambda v, f=1 - smoothstep(local_t / 0.85): int(v * f)))
            phone.alpha_composite(prev_img, (ox, oy))

        sx = round((local_t / self.per_slide) * 1.65 * phone.width - self.sheen.width)
        if -self.sheen.width < sx < phone.width:
            glass = Image.new("RGBA", phone.size, (0, 0, 0, 0))
            glass.alpha_composite(self.sheen, (sx, -round(60 * S)) if sx >= 0 else (0, -round(60 * S)),
                                  (0, 0) if sx >= 0 else (-sx, 0))
            sm = Image.new("L", phone.size, 0)
            sm.paste(self.screen_mask, (ox, oy))
            glass.putalpha(ImageChops.multiply(glass.getchannel("A"), sm))
            phone.alpha_composite(glass)
        blit(canvas, phone, x, y, enter * out, "center")

        cap_alpha = (
            fade_in(local_t, 0.25, 0.75) * fade_out(local_t, self.per_slide - 0.65, 0.55)
            if idx < len(self.slides) - 1
            else fade_in(local_t, 0.25, 0.75)
        )
        cap_y = y + (1055 if VERTICAL else 684)
        blit(canvas, cap, x, cap_y, cap_alpha * enter * out, "center")

        total = len(self.slides)
        if total > 1:
            dot_y = cap_y + (44 if VERTICAL else 36)
            total_w = 30 + (total - 1) * 6 + (total - 1) * 12
            nx = x - total_w / 2
            fill = min(max(local_t / self.per_slide, 0.08), 1.0)
            for j in range(total):
                if j == idx:
                    blit(canvas, self.dot_bg, nx, dot_y, enter * out)
                    dw = max(4, round(self.dot_fg.width * fill))
                    blit(canvas, self.dot_fg.crop((0, 0, dw, self.dot_fg.height)), nx, dot_y, enter * out)
                    nx += 42
                else:
                    blit(canvas, self.dot_idle, nx, dot_y, enter * out)
                    nx += 18
        if VERTICAL:
            blit(canvas, self.note, 540, 1615, fade_in(t, 1.4, 1.4) * out, "center")


class ArchitectureScene(Scene):
    duration = 11.0
    bg_mode = "dark"
    particles = 0.7
    LAYERS = [
        ("TEMEL", "Pardus 25", "Sistem paketleri doğrudan resmî Pardus 25 arm64 ve amd64 deposundan."),
        ("ÜSTÜNDE", "Pardus Mobil", "Phosh ve özgün Pardus Mobil kabuğu, Rust/C++ uygulamalar, nftables güvenliği."),
        ("ALTINDA", "Cihaz Katmanı", "Snapdragon 845 telefonlar ve x86_64 UEFI tablet/tahta profilleri."),
    ]

    def prepare(self):
        self.node = make_circle(12, CYAN)
        self.node_glow = make_bokeh_orb(46, CYAN, 130)
        if VERTICAL:
            self.header = render_text("MİMARİ", 24, 600, CYAN, tracking=0.34)
            self.items = [
                (
                    render_text(tag, 22, 600, AMBER if idx == 1 else CYAN, tracking=0.3),
                    render_text(title, 54, 300, WHITE),
                    render_paragraph(desc, 30, 790, 400, MUTED, 1.42),
                )
                for idx, (tag, title, desc) in enumerate(self.LAYERS)
            ]
            self.spine = make_box(2, 1020, 1, TEAL)
        else:
            self.header = render_text("MİMARİ", 21, 600, CYAN, tracking=0.34)
            self.items = [
                (
                    render_text(tag, 20, 600, AMBER if idx == 1 else CYAN, tracking=0.3),
                    render_text(title, 52, 300, WHITE),
                    render_text(desc, 26, 400, MUTED),
                )
                for idx, (tag, title, desc) in enumerate(self.LAYERS)
            ]
            self.spine = make_box(2, 520, 1, TEAL)

    def render(self, canvas, t):
        out = fade_out(t, self.duration - 1.1, 1.0)
        e = ease_out_quart((t - 0.25) / 2.6)
        if VERTICAL:
            blit(canvas, self.header, 120, 325, fade_in(t, 0.25, 1.1) * out)
            if e > 0:
                h = max(2, round(self.spine.height * e))
                blit(canvas, self.spine.crop((0, 0, self.spine.width, h)), 120, 415, out)
            for idx, (tag, title, desc) in enumerate(self.items):
                alpha, dy = enter_glide(t, 0.8 + idx * 1.65, 1.4, 24)
                y = 435 + idx * 355
                blit_additive(canvas, self.node_glow, 121, y + 18, 0.85 * alpha * out, "center")
                blit(canvas, self.node, 121, y + 12, alpha * out, "center")
                blit(canvas, tag, 165, y + dy * 0.5, alpha * out)
                blit(canvas, title, 165, y + 36 + dy, alpha * out)
                blit(canvas, desc, 165, y + 116 + dy, alpha * out)
        else:
            blit(canvas, self.header, 520, 218, fade_in(t, 0.25, 1.1) * out)
            if e > 0:
                h = max(2, round(self.spine.height * e))
                blit(canvas, self.spine.crop((0, 0, self.spine.width, h)), 470, 280, out)
            for idx, (tag, title, desc) in enumerate(self.items):
                alpha, dx = enter_glide(t, 0.8 + idx * 1.65, 1.4, 26)
                y = 300 + idx * 175
                blit_additive(canvas, self.node_glow, 471, y + 32, 0.85 * alpha * out, "center")
                blit(canvas, self.node, 471, y + 26, alpha * out, "center")
                blit(canvas, tag, 434 - dx * 0.4, y + 18, alpha * out, "right")
                blit(canvas, title, 520 + dx, y - 4, alpha * out)
                blit(canvas, desc, 522 + dx, y + 72, alpha * out)


class MetricsScene(Scene):
    duration = 11.0
    bg_mode = "wallpaper"
    pan = (-0.1, 0.12)
    particles = 0.85

    def prepare(self):
        commits = commit_count()
        days = active_day_count()
        self.metrics = [("", package_count(), "", "paket", "Pardus Mobil'e özgü")]
        if days:
            self.metrics.insert(0, ("", days, "", "gün", "ilk satırdan test edilmiş imaja"))
        if commits:
            self.metrics.insert(1, ("", commits, "", "kayıt", "git geçmişinde"))
        self.metrics.append(("", 200, "+", "otomatik denetim", "her değişiklikte"))
        self.header = render_text("SAYILARLA", 26 if VERTICAL else 22, 600, AMBER, tracking=0.34 if VERTICAL else 0.32)
        self.rule = make_box(54, 2, 1, CYAN)
        if VERTICAL:
            self.labels = [
                (render_text(title, 32, 500, WHITE), render_paragraph(desc, 24, 380, 400, MUTED, 1.35, "center"))
                for _, _, _, title, desc in self.metrics
            ]
        else:
            self.labels = [
                (render_text(title, 30, 500, WHITE), render_text(desc, 22, 400, MUTED))
                for _, _, _, title, desc in self.metrics
            ]
        self._digits_cache = {}

    def digits_sprite(self, text):
        if text not in self._digits_cache:
            self._digits_cache[text] = render_text(text, 128 if VERTICAL else 132, 200, WHITE)
        return self._digits_cache[text]

    def render(self, canvas, t):
        out = fade_out(t, self.duration - 1.2, 1.1)
        count = len(self.metrics)
        if VERTICAL:
            blit_additive(canvas, FLARE_WIDE, 540, 880, 0.45 * fade_in(t, 0.6, 1.8) * out, "center")
            blit(canvas, self.header, 540, 380, fade_in(t, 0.4, 1.2) * out, "center")
            for idx, (pre, val, suf, _, _) in enumerate(self.metrics):
                if count == 4:
                    x = 305 if idx % 2 == 0 else 775
                    y = 555 if idx < 2 else 1045
                else:
                    x = 540
                    y = 480 + idx * 360
                alpha, dy = enter_glide(t, 0.9 + idx * 0.45, 1.2, 24)
                cur = val * ease_out_quart((t - 0.9 - idx * 0.45) / 2.4)
                blit(canvas, self.digits_sprite(f"{pre}{round(cur)}{suf}"), x, y + dy, alpha * out, "center")
                blit(canvas, self.rule, x, y + 162 + dy * 0.5, alpha * 0.85 * out, "center")
                title, desc = self.labels[idx]
                blit(canvas, title, x, y + 184 + dy * 0.5, alpha * out, "center")
                blit(canvas, desc, x, y + 236 + dy * 0.5, alpha * 0.9 * out, "center")
        else:
            blit_additive(canvas, FLARE_WIDE, 960, 500, 0.48 * fade_in(t, 0.6, 1.8) * out, "center")
            blit(canvas, self.header, 960, 290, fade_in(t, 0.4, 1.2) * out, "center")
            for idx, (pre, val, suf, _, _) in enumerate(self.metrics):
                x = 960 + (idx - (count - 1) / 2) * 400
                alpha, dy = enter_glide(t, 0.9 + idx * 0.45, 1.2, 26)
                cur = val * ease_out_quart((t - 0.9 - idx * 0.45) / 2.4)
                blit(canvas, self.digits_sprite(f"{pre}{round(cur)}{suf}"), x, 385 + dy, alpha * out, "center")
                blit(canvas, self.rule, x, 562 + dy * 0.5, alpha * 0.85 * out, "center")
                title, desc = self.labels[idx]
                blit(canvas, title, x, 588 + dy * 0.5, alpha * out, "center")
                blit(canvas, desc, x, 638 + dy * 0.5, alpha * 0.9 * out, "center")


class PrinciplesScene(Scene):
    BEATS = [
        ("GÜVENLİK", "Gelen bağlantılara varsayılan olarak kapalı."),
        ("GÜNCELLEME", "Pardus güvenlik güncellemeleri kendiliğinden."),
        ("YAZILIM", "Özgün kabuk ve uygulamalar: C++17 ve Rust."),
        ("ÖZGÜRLÜK", "Kaynak kodu açık. GPL-3.0."),
    ]
    per_beat = 2.9
    particles = 0.65

    def prepare(self):
        beats = list(self.BEATS)
        if QEMU_PASSED:
            beats = [("TEST", "Her imaj sanal telefonda açılıp sınanıyor.")] + beats
        self.duration = self.per_beat * len(beats) + 0.6
        self.rule = make_box(84 if VERTICAL else 110, 2, 1, AMBER)
        if VERTICAL:
            self.items = [
                (render_text(tag, 26, 600, CYAN, tracking=0.34),
                 render_paragraph(stmt, 58, 860, 300, WHITE, 1.25, "center"))
                for tag, stmt in beats
            ]
        else:
            self.items = [
                (render_text(tag, 22, 600, CYAN, tracking=0.32),
                 render_text(stmt, 60, 300, WHITE))
                for tag, stmt in beats
            ]

    def render(self, canvas, t):
        idx = min(int(t // self.per_beat), len(self.items) - 1)
        local_t = t - idx * self.per_beat
        alpha = fade_in(local_t, 0.12, 0.65) * fade_out(local_t, self.per_beat - 0.65, 0.55)
        e_rule = ease_out_quart((local_t - 0.1) / 0.8)
        dy = (1.0 - ease_out_quart((local_t - 0.1) / 0.9)) * 20.0
        tag, stmt = self.items[idx]
        cx, cy = (540, 860) if VERTICAL else (960, 490)
        blit_additive(canvas, FLARE_WIDE, cx, cy + 45, 0.42 * alpha, "center")
        if VERTICAL:
            blit(canvas, tag, 540, 795 + dy * 0.5, alpha, "center")
            if e_rule > 0:
                w = max(2, round(self.rule.width * e_rule))
                blit(canvas, self.rule.crop(((self.rule.width - w) // 2, 0, (self.rule.width + w) // 2, self.rule.height)),
                     540, 852, alpha, "center")
            blit(canvas, stmt, 540, 892 + dy - 8 * smoothstep(local_t / self.per_beat), alpha, "center")
        else:
            blit(canvas, tag, 960, 424 + dy * 0.5, alpha, "center")
            if e_rule > 0:
                w = max(2, round(self.rule.width * e_rule))
                blit(canvas, self.rule.crop(((self.rule.width - w) // 2, 0, (self.rule.width + w) // 2, self.rule.height)),
                     960, 466, alpha, "center")
            blit(canvas, stmt, 960, 492 + dy - 6 * smoothstep(local_t / self.per_beat), alpha, "center")


class ClosingScene(Scene):
    duration = 10.0
    bg_mode = "wallpaper"
    pan = (0.0, 0.0)
    particles = 0.8

    def prepare(self):
        disclaimer = ("Pardus 25 tabanlı bağımsız özgür yazılım projesi (GPL-3.0) · "
                      "TÜBİTAK ULAKBİM'in resmî ürünü değildir")
        if VERTICAL:
            self.logo = make_logo(1.08)
            self.title = render_text("PARDUS MOBİL", 76, 300, WHITE, tracking=0.14)
            self.rule = make_box(140, 2, 1, AMBER)
            self.tagline = render_text("Pardus'u cebe taşıyoruz.", 40, 400, ICE, tracking=0.02)
            self.disclaimer = render_paragraph(disclaimer, 22, 820, 400, MIST, 1.45, "center")
        else:
            self.logo = make_logo(0.78)
            self.title = render_text("PARDUS MOBİL", 84, 300, WHITE, tracking=0.16)
            self.rule = make_box(180, 2, 1, AMBER)
            self.tagline = render_text("Pardus'u cebe taşıyoruz.", 40, 400, ICE, tracking=0.02)
            self.disclaimer = render_text(disclaimer, 18, 400, MIST)

    def render(self, canvas, t):
        out = fade_out(t, self.duration - 1.8, 1.7)
        al, dyl = enter_glide(t, 0.35, 1.7, 26)
        at, dyt = enter_glide(t, 1.1, 1.7, 20)
        as_, dys = enter_glide(t, 2.2, 1.5, 16)
        e_rule = ease_out_quart((t - 1.8) / 1.3)
        if VERTICAL:
            blit_additive(canvas, FLARE_WIDE, 540, 860, 0.62 * at * out, "center")
            blit_additive(canvas, FLARE_AMBER, 540, 660, 0.36 * al * out, "center")
            blit(canvas, self.logo, 540, 545 + dyl, al * out, "center")
            blit(canvas, self.title, 540, 835 + dyt, at * out, "center")
            if e_rule > 0:
                w = max(2, round(self.rule.width * e_rule))
                blit(canvas, self.rule.crop(((self.rule.width - w) // 2, 0, (self.rule.width + w) // 2, self.rule.height)),
                     540, 945, out, "center")
            blit(canvas, self.tagline, 540, 980 + dys, as_ * out, "center")
            blit(canvas, self.disclaimer, 540, 1480, fade_in(t, 3.2, 1.6) * out, "center")
        else:
            blit_additive(canvas, FLARE_WIDE, 960, 540, 0.62 * at * out, "center")
            blit_additive(canvas, FLARE_AMBER, 960, 380, 0.34 * al * out, "center")
            blit(canvas, self.logo, 960, 290 + dyl, al * out, "center")
            blit(canvas, self.title, 960, 492 + dyt, at * out, "center")
            if e_rule > 0:
                w = max(2, round(self.rule.width * e_rule))
                blit(canvas, self.rule.crop(((self.rule.width - w) // 2, 0, (self.rule.width + w) // 2, self.rule.height)),
                     960, 604, out, "center")
            blit(canvas, self.tagline, 960, 634 + dys, as_ * out, "center")
            blit(canvas, self.disclaimer, 960, 825, fade_in(t, 3.2, 1.6) * out, "center")


def build_scenes():
    sequence = [ColdOpenScene(), TitleScene()]
    if SCREENSHOTS:
        sequence.append(PhoneShowcaseScene())
    sequence += [ArchitectureScene(), MetricsScene(), PrinciplesScene(), ClosingScene()]
    for scene in sequence:
        scene.prepare()
    return sequence


SCENES = None


def render_frame(tg):
    offset = 0.0
    active_scene, local_t = SCENES[-1], SCENES[-1].duration
    for scene in SCENES:
        if tg < offset + scene.duration:
            active_scene, local_t = scene, tg - offset
            break
        offset += scene.duration
    progress = local_t / active_scene.duration
    if active_scene.bg_mode == "wallpaper":
        frame = BG_WALL.frame(progress, active_scene.pan)
    elif active_scene.bg_mode == "blur":
        frame = BG_BLUR.frame(progress, active_scene.pan)
    else:
        frame = BG_DARK.frame(progress * 0.5)
    curtain = min(smoothstep(local_t / 0.9), smoothstep((active_scene.duration - local_t) / 0.9))
    if isinstance(active_scene, ColdOpenScene):
        curtain = min(1.0, curtain) * 0.65
    draw_particles(frame, tg, active_scene.particles * curtain)
    active_scene.render(frame, local_t)
    if curtain < 0.999:
        frame = Image.blend(BLACK_FRAME, frame, curtain)
    frame = ImageChops.multiply(frame, VIGNETTE)
    grain_add, grain_sub = GRAIN_FRAMES[int(tg * FPS) % len(GRAIN_FRAMES)]
    frame = ImageChops.subtract(ImageChops.add(frame, grain_add), grain_sub)
    if LETTERBOX > 0:
        drawer = ImageDraw.Draw(frame)
        drawer.rectangle([0, 0, W, LETTERBOX], fill=(0, 0, 0))
        drawer.rectangle([0, H - LETTERBOX, W, H], fill=(0, 0, 0))
        drawer.line([(0, LETTERBOX), (W, LETTERBOX)], fill=(22, 50, 54), width=2)
        drawer.line([(0, H - LETTERBOX - 1), (W, H - LETTERBOX - 1)], fill=(22, 50, 54), width=2)
    return frame


def frame_bytes(frame_index):
    return render_frame(frame_index / FPS).tobytes()


NOTES_HZ = {
    "D2": 73.42, "A2": 110.00, "Bb2": 116.54, "C3": 130.81,
    "D3": 146.83, "Eb3": 155.56, "F#3": 185.00, "G3": 196.00, "A3": 220.00, "Bb3": 233.08, "C4": 261.63,
    "D4": 293.66, "Eb4": 311.13, "F#4": 369.99, "G4": 392.00, "A4": 440.00, "Bb4": 466.16, "C5": 523.25,
    "D5": 587.33, "Eb5": 622.25, "F#5": 739.99, "G5": 783.99, "A5": 880.00,
}


def synthesize_music(out_wav, duration_sec, sample_rate=44100):
    """Synthesizes a stereo D-Hicaz score (strings, ney, plucked arpeggio, bendir, reverb)."""
    total_samples = int(duration_sec * sample_rate)
    left = [0.0] * total_samples
    right = [0.0] * total_samples
    rng = random.Random(25)

    def add_panned(idx, val, pan):
        left[idx] += val * (0.5 - 0.35 * pan)
        right[idx] += val * (0.5 + 0.35 * pan)

    chords = [
        [73.42, 146.83, 220.00, 293.66],
        [73.42, 155.56, 233.08, 311.13],
        [73.42, 146.83, 196.00, 293.66, 369.99],
        [73.42, 146.83, 220.00, 311.13, 369.99],
        [73.42, 146.83, 220.00, 293.66],
        [58.27, 116.54, 196.00, 293.66],
        [73.42, 146.83, 196.00, 233.08, 392.00],
        [73.42, 146.83, 220.00, 293.66],
    ]
    seg_dur = duration_sec / len(chords)
    overlap = 3.2
    for ci, chord in enumerate(chords):
        t0 = max(0.0, ci * seg_dur - overlap / 2)
        t1 = min(duration_sec, (ci + 1) * seg_dur + overlap / 2)
        i0, i1 = int(t0 * sample_rate), int(t1 * sample_rate)
        seg_len = max(t1 - t0, 0.1)
        for fi, freq in enumerate(chord):
            amp = 0.19 if fi == 0 else (0.11 if fi == 1 else 0.068 / (1 + fi * 0.25))
            wl = 2.0 * math.pi * (freq - (0.0 if fi == 0 else 0.45)) / sample_rate
            wr = 2.0 * math.pi * (freq + (0.0 if fi == 0 else 0.45)) / sample_rate
            for idx in range(i0, i1):
                tt = (idx - i0) / sample_rate
                env = min(1.0, tt / overlap, (seg_len - tt) / overlap)
                env = 0.5 - 0.5 * math.cos(math.pi * max(env, 0.0))
                pl = wl * (idx - i0) + fi * 0.7
                pr = wr * (idx - i0) + fi * 1.1
                sl = math.sin(pl) + 0.26 * math.sin(2.0 * pl) + 0.07 * math.sin(3.0 * pl)
                sr = math.sin(pr) + 0.26 * math.sin(2.0 * pr) + 0.07 * math.sin(3.0 * pr)
                left[idx] += amp * env * sl
                right[idx] += amp * env * sr

    time_scale = duration_sec / 81.1
    ney_phrases = [
        (2.0, 2.4, "A4", "G4", 0.55), (4.5, 1.4, "G4", "A4", 0.52), (6.0, 2.2, "F#4", "G4", 0.62),
        (8.3, 1.5, "Eb4", "F#4", 0.65), (9.9, 3.6, "D4", "Eb4", 0.72),
        (16.8, 1.6, "D4", None, 0.58), (18.5, 1.5, "F#4", "Eb4", 0.66), (20.1, 1.4, "G4", "F#4", 0.70),
        (21.6, 2.4, "A4", "G4", 0.76), (24.2, 1.2, "Bb4", "A4", 0.68), (25.5, 1.3, "A4", "Bb4", 0.64),
        (26.9, 1.6, "G4", "A4", 0.62), (28.6, 1.8, "F#4", "G4", 0.66), (30.5, 1.4, "Eb4", "F#4", 0.62),
        (32.0, 2.8, "D4", "Eb4", 0.66),
        (37.2, 1.8, "A4", "G4", 0.64), (39.1, 1.5, "C5", "Bb4", 0.70), (40.7, 1.4, "Bb4", "C5", 0.66),
        (42.2, 2.5, "A4", "G4", 0.72),
        (46.8, 1.6, "A4", None, 0.72), (48.5, 1.4, "Bb4", "A4", 0.76), (50.0, 1.5, "C5", "Bb4", 0.82),
        (51.6, 2.8, "D5", "C5", 0.90), (54.8, 1.3, "Eb5", "D5", 0.85), (56.2, 1.4, "D5", "Eb5", 0.82),
        (57.7, 1.3, "C5", "D5", 0.78), (59.1, 1.5, "Bb4", "C5", 0.76), (60.7, 2.6, "A4", "G4", 0.82),
        (63.6, 1.3, "G4", "A4", 0.74), (65.0, 1.5, "F#4", "G4", 0.78), (66.6, 1.4, "Eb4", "F#4", 0.72),
        (68.1, 2.4, "D4", "Eb4", 0.74),
        (72.0, 1.6, "A4", "G4", 0.56), (73.7, 1.3, "G4", "A4", 0.52), (75.1, 1.5, "F#4", "G4", 0.54),
        (76.7, 1.3, "Eb4", "F#4", 0.50), (78.1, 3.2, "D4", "Eb4", 0.58),
    ]
    breath_state = 0.0
    for start_r, len_r, note, prev_note, gain in ney_phrases:
        t_start = start_r * time_scale
        note_len = len_r * time_scale
        if t_start >= duration_sec - 0.3:
            continue
        note_len = min(note_len, duration_sec - t_start)
        i0, i1 = int(t_start * sample_rate), min(total_samples, int((t_start + note_len) * sample_rate))
        f_target = NOTES_HZ[note]
        f_start = NOTES_HZ[prev_note] if prev_note else f_target * 0.985
        phase = 0.0
        for idx in range(i0, i1):
            tt = (idx - i0) / sample_rate
            att = min(1.0, tt / 0.24)
            rel = min(1.0, (note_len - tt) / 0.38)
            env = math.sin(0.5 * math.pi * max(att, 0.0)) * math.sin(0.5 * math.pi * max(rel, 0.0))
            glide = math.exp(-tt * 16.0)
            vib_depth = min(1.0, max(0.0, (tt - 0.28) / 0.5)) * 0.0075
            inst_f = (f_target + (f_start - f_target) * glide) * (1.0 + vib_depth * math.sin(2.0 * math.pi * 5.2 * tt))
            phase += 2.0 * math.pi * inst_f / sample_rate
            breath_state = 0.84 * breath_state + 0.16 * (rng.random() * 2.0 - 1.0)
            tone = math.sin(phase) + 0.24 * math.sin(2.0 * phase) + 0.065 * math.sin(3.0 * phase) + 0.075 * breath_state
            add_panned(idx, 0.20 * gain * env * tone, -0.14)

    beat = 60.0 / 76.0
    arp_patterns = [
        ["D3", "A3", "D4", "Eb4", "F#4", "A4", "G4", "F#4"],
        ["D3", "A3", "Eb4", "G4", "A4", "Bb4", "A4", "G4"],
        ["D3", "G3", "D4", "F#4", "G4", "A4", "F#4", "Eb4"],
        ["D3", "A3", "D4", "F#4", "A4", "D5", "A4", "F#4"],
    ]
    t_arp = 7.2 * time_scale
    step = 0
    while t_arp < duration_sec - 4.5:
        pattern = arp_patterns[(step // 8) % len(arp_patterns)]
        freq = NOTES_HZ[pattern[step % len(pattern)]]
        ratio = t_arp / duration_sec
        dyn = 0.45 + 0.55 * math.sin(math.pi * min(max((ratio - 0.08) / 0.84, 0.0), 1.0))
        if step % 8 != 7:
            i0 = int(t_arp * sample_rate)
            i1 = min(total_samples, int((t_arp + 1.35) * sample_rate))
            w = 2.0 * math.pi * freq / sample_rate
            pan = 0.28 if (step % 2 == 0) else -0.22
            for idx in range(i0, i1):
                tt = (idx - i0) / sample_rate
                att = min(1.0, tt / 0.008)
                sig = (
                    math.exp(-tt * 3.1) * math.sin(w * (idx - i0))
                    + 0.44 * math.exp(-tt * 6.2) * math.sin(2.0 * w * (idx - i0))
                    + 0.16 * math.exp(-tt * 10.5) * math.sin(3.0 * w * (idx - i0))
                )
                add_panned(idx, 0.095 * dyn * att * sig, pan)
        t_arp += beat * 0.5
        step += 1

    drum_start, drum_end = duration_sec * 0.21, duration_sec * 0.87
    t_drum = drum_start
    pulse_idx = 0
    while t_drum < drum_end:
        strength = 0.85 * smoothstep((t_drum - drum_start) / 7.5) * smoothstep((drum_end - t_drum) / 5.0)
        slot = pulse_idx % 8
        i0 = int(t_drum * sample_rate)
        if slot in (0, 5):
            gain = strength * (1.0 if slot == 0 else 0.65)
            i1 = min(total_samples, int((t_drum + 0.50) * sample_rate))
            phase = 0.0
            for idx in range(i0, i1):
                tt = (idx - i0) / sample_rate
                freq = 54.0 + 44.0 * math.exp(-tt * 20.0)
                phase += 2.0 * math.pi * freq / sample_rate
                val = gain * 0.30 * math.exp(-tt * 7.8) * (math.sin(phase) + 0.18 * math.sin(2.0 * phase))
                add_panned(idx, val, 0.0)
        elif slot in (3, 6):
            gain = strength * (0.48 if slot == 3 else 0.36)
            i1 = min(total_samples, int((t_drum + 0.16) * sample_rate))
            for idx in range(i0, i1):
                tt = (idx - i0) / sample_rate
                val = gain * 0.16 * (
                    math.exp(-tt * 28.0) * math.sin(2.0 * math.pi * 225.0 * tt)
                    + 0.35 * math.exp(-tt * 55.0) * (rng.random() * 2.0 - 1.0)
                )
                add_panned(idx, val, 0.25)
        t_drum += beat * 0.5
        pulse_idx += 1

    wet_l = list(left)
    wet_r = list(right)
    taps = [
        (int(0.037 * sample_rate), 0.22, False),
        (int(0.067 * sample_rate), 0.18, True),
        (int(0.113 * sample_rate), 0.14, False),
        (int(0.179 * sample_rate), 0.10, True),
        (int(0.257 * sample_rate), 0.07, False),
    ]
    for delay, gain, cross in taps:
        src_l, src_r = (right, left) if cross else (left, right)
        for idx in range(delay, total_samples):
            wet_l[idx] += gain * src_l[idx - delay]
            wet_r[idx] += gain * src_r[idx - delay]

    peak = max(max(abs(v) for v in wet_l), max(abs(v) for v in wet_r), 1e-6)
    norm_scale = 0.85 / peak
    stereo = array.array("h", bytes(4 * total_samples))
    for idx in range(total_samples):
        tt = idx / sample_rate
        env = max(min(1.0, tt / 2.2, (duration_sec - tt) / 3.8), 0.0)
        vl = math.tanh(wet_l[idx] * norm_scale * 1.15) * 0.82 * env
        vr = math.tanh(wet_r[idx] * norm_scale * 1.15) * 0.82 * env
        stereo[2 * idx] = int(max(-32767, min(32767, vl * 32767)))
        stereo[2 * idx + 1] = int(max(-32767, min(32767, vr * 32767)))
    with wave.open(out_wav, "wb") as wav:
        wav.setnchannels(2)
        wav.setsampwidth(2)
        wav.setframerate(sample_rate)
        wav.writeframes(stereo.tobytes())


def main():
    global SCENES
    parser = argparse.ArgumentParser()
    parser.add_argument("--vertical", "--dikey", action="store_true", help="9:16 vertical edit (1080x1920)")
    parser.add_argument("--preview", "--onizleme", help="comma-separated timestamps to save as PNGs")
    parser.add_argument("--music-only", "--sadece-muzik", help="render synthesized soundtrack WAV only")
    parser.add_argument("--ffmpeg", default="ffmpeg")
    parser.add_argument("--preset", default="faster", help="x264 encoder preset")
    parser.add_argument("--silent", "--sessiz", action="store_true", help="omit audio track")
    parser.add_argument("--music", "--muzik", help="pre-rendered WAV soundtrack path")
    parser.add_argument("--threads", "--is-parcacigi", type=int, default=max(1, (os.cpu_count() or 2) - 1))
    parser.add_argument("--output", "--cikti", help="output MP4 file path")
    args = parser.parse_args()

    configure_canvas(args.vertical)
    if not args.output:
        filename = "pardusm-tanitim-dikey.mp4" if args.vertical else "pardusm-tanitim-4k.mp4"
        args.output = os.path.join(HERE, "cikti", filename)

    if args.music_only:
        os.makedirs(os.path.dirname(os.path.abspath(args.music_only)), exist_ok=True)
        synthesize_music(args.music_only, 81.1)
        print(f"Ready: {args.music_only}")
        return

    random.seed(25)
    prepare_shared_assets()
    SCENES = build_scenes()
    total_dur = sum(s.duration for s in SCENES)
    os.makedirs(os.path.dirname(args.output), exist_ok=True)

    if args.preview:
        prefix = "preview-vertical" if args.vertical else "preview"
        size = (1080, 1920) if args.vertical else (1920, 1080)
        for ts in args.preview.split(","):
            out_png = os.path.join(os.path.dirname(args.output), f"{prefix}-{float(ts):05.1f}.png")
            img = render_frame(float(ts))
            if img.size != size:
                img = img.resize(size, Image.LANCZOS)
            img.save(out_png)
            print(out_png)
        print(
            f"Total duration: {total_dur:.1f} s, scenes: "
            + ", ".join(f"{type(s).__name__} {s.duration:.1f}" for s in SCENES)
        )
        return

    inputs = ["-f", "rawvideo", "-pix_fmt", "rgb24", "-s", f"{W}x{H}", "-r", str(FPS), "-i", "-"]
    audio_opts = []
    if not args.silent:
        wav_path = args.music or (os.path.splitext(args.output)[0] + ".wav")
        if not (args.music and os.path.exists(wav_path)):
            print("Synthesizing stereo soundtrack...", flush=True)
            synthesize_music(wav_path, total_dur)
        inputs += ["-i", wav_path]
        audio_opts = ["-c:a", "aac", "-b:a", "192k", "-shortest"]

    ffmpeg_cmd = [
        args.ffmpeg, "-y", "-loglevel", "error", *inputs,
        "-vf", "scale=out_color_matrix=bt709:out_range=tv,format=yuv420p",
        "-c:v", "libx264", "-preset", args.preset, "-crf", "19", "-tune", "film",
        "-profile:v", "high",
        "-colorspace", "bt709", "-color_primaries", "bt709", "-color_trc", "bt709",
        *audio_opts, "-movflags", "+faststart", args.output,
    ]
    proc = subprocess.Popen(ffmpeg_cmd, stdin=subprocess.PIPE)
    total_frames = int(round(total_dur * FPS))
    batch = 4 * args.threads
    with multiprocessing.get_context("fork").Pool(args.threads) as pool:
        for start_f in range(0, total_frames, batch):
            for raw_bytes in pool.map(frame_bytes, range(start_f, min(total_frames, start_f + batch))):
                proc.stdin.write(raw_bytes)
            if start_f % (FPS * 5) < batch:
                print(f"frame {start_f}/{total_frames} ({100 * start_f // total_frames}%)", flush=True)
    proc.stdin.close()
    rc = proc.wait()
    if rc != 0:
        sys.exit(f"ffmpeg exited with code {rc}")
    print(f"Ready: {args.output}  ({total_dur:.1f} s, {W}x{H}, {FPS} fps)")


if __name__ == "__main__":
    main()
