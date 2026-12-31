"""Build the built-in 4.3-inch (480x272) MiOS ("Light Field / Xiaomi HyperOS") theme package.

V115 (Asuka OS3.9.83) Scheme C Typography + Visual Balance:
  - All MiOS Home digits (Speed, Power W White/Gold/Cyan, Range, Block SOC,
    Top SOC battery %, Clock Hour/Minute) 4x-supersampled in Ninebot stock
    Number_Neutral.ttf (clean, sleek automotive numerals, zero blocky edges).
  - All MiOS Home Chinese & English labels (READY, P 驻车, 充电中, 瞬时功率,
    高能输出, 动能回收, 系统正常, 7 gear badges, km/h, km, %, W, Gear Circle)
    4x-supersampled in HarmonyOS Sans SC Regular / Bold.
  - Preserves all V112 refinements:
      * 36-frame 20 fps SU7 neon car boot -> strict 0-LSB #000000 tail frame
      * Feathered YU7 gold dot-matrix with 0px overlap against 60fps bg_anim ROI
      * Calm cool-silver Park (P) light-field glow
      * Ice-Cyan (#22D3EE) Regen energy state
      * 4-frame sequential flowing turn chevrons (<<< / >>>)
"""
from __future__ import annotations

import io
import json
import math
import sys
import tempfile
import zipfile
from pathlib import Path

from PIL import Image, ImageDraw, ImageFont

THIS_DIR = Path(__file__).resolve().parent


def _find_repo_root() -> Path:
    for p in (THIS_DIR, *THIS_DIR.parents):
        if (p / "nbtheme-creator-pack" / "scripts" / "theme_compiler.py").is_file():
            return p
    raise FileNotFoundError("Could not locate repo root containing nbtheme-creator-pack")


REPO_ROOT = _find_repo_root()
NBTHEME_SRC = REPO_ROOT / "Ninebot_4.3" / "nbtheme-replicas" / "miui_ui" / "miui_ui_43.nbtheme"
COMPILER_DIR = REPO_ROOT / "nbtheme-creator-pack" / "scripts"
UNPACKED_FONTS = (
    REPO_ROOT / "runtime" / "ninebot-field-logs" / "n3-ota-20261216" / "tft-1945" / "unpacked" / "fonts"
)

F_NUM_NEUT = str(UNPACKED_FONTS / "Number_Neutral.ttf")
F_HARM_R = r"C:\Windows\Fonts\HarmonyOS_Sans_SC_Regular.ttf"
F_HARM_B = r"C:\Windows\Fonts\HarmonyOS_Sans_SC_Bold.ttf"


def _f_num(sz: int) -> ImageFont.FreeTypeFont:
    return ImageFont.truetype(F_NUM_NEUT, sz)


def _f_hr(sz: int) -> ImageFont.FreeTypeFont:
    return ImageFont.truetype(F_HARM_R, sz)


def _f_hb(sz: int) -> ImageFont.FreeTypeFont:
    return ImageFont.truetype(F_HARM_B, sz)


def _to_png(im: Image.Image) -> bytes:
    buf = io.BytesIO()
    im.save(buf, "PNG", optimize=True)
    return buf.getvalue()


def _to_yuv420_jpg(im: Image.Image, quality: int = 92) -> bytes:
    rgb = im.convert("RGB")
    buf = io.BytesIO()
    rgb.save(buf, "JPEG", quality=quality, subsampling=2, optimize=False, progressive=False)
    return buf.getvalue()


def _render_digit_tile(
    ch: str, w: int, h: int, font_sz_4x: int, rgb: tuple[int, int, int]
) -> bytes:
    """Render one crisp 4x-supersampled Number_Neutral digit or '-' sign centered in (w, h)."""
    S = 4
    W, H = w * S, h * S
    im = Image.new("RGBA", (W, H), (0, 0, 0, 0))
    dr = ImageDraw.Draw(im)
    if ch == "-":
        # Sleek rounded minus bar scaled proportionally to tile size
        bw = max(S * 4, int(W * 0.56))
        bh = max(S * 2, int(H * 0.14))
        x0 = (W - bw) // 2
        y0 = (H - bh) // 2
        dr.rounded_rectangle((x0, y0, x0 + bw, y0 + bh), bh // 2, fill=(*rgb, 255))
    else:
        f = _f_num(font_sz_4x)
        # Align all digits to common vertical cap baseline using '0' bbox so 0..9 never jitter vertically
        bb0 = f.getbbox("0")
        bb = f.getbbox(ch)
        gw = bb[2] - bb[0]
        gh0 = bb0[3] - bb0[1]
        x = (W - gw) // 2 - bb[0]
        y = (H - gh0) // 2 - bb0[1]
        dr.text((x, y), ch, fill=(*rgb, 255), font=f)
    return _to_png(im.resize((w, h), Image.Resampling.LANCZOS))


def _render_digit_bank(
    w: int, h: int, font_sz_4x: int, rgb: tuple[int, int, int]
) -> list[bytes]:
    """Return 11 PNGs: '0'..'9' and '-'."""
    return [_render_digit_tile(ch, w, h, font_sz_4x, rgb) for ch in "0123456789-"]


def _render_suffix_tile(
    text: str, w: int, h: int, font_sz_4x: int, rgb: tuple[int, int, int], y_bias: float = 0.62
) -> bytes:
    """Render a bottom-aligned unit suffix ('km', '%') in HarmonyOS Sans Regular."""
    S = 4
    W, H = w * S, h * S
    im = Image.new("RGBA", (W, H), (0, 0, 0, 0))
    dr = ImageDraw.Draw(im)
    f = _f_hr(font_sz_4x)
    dr.text((S * 2, int(H * y_bias)), text, fill=(*rgb, 255), font=f, anchor="lm")
    return _to_png(im.resize((w, h), Image.Resampling.LANCZOS))


def _make_gear_circle(letter: str, ring_rgb: tuple[int, int, int]) -> bytes:
    """Crisp 4x-supersampled 22x22 circular gear badge (E, A, 1, 2, D, S, P)."""
    S = 4
    W = 22 * S
    im = Image.new("RGBA", (W, W), (0, 0, 0, 0))
    dr = ImageDraw.Draw(im)
    dr.ellipse((4, 4, W - 5, W - 5), fill=(8, 12, 18, 235), outline=(*ring_rgb, 255), width=5)
    f = _f_hb(46)
    dr.text((W // 2, W // 2 + 1), letter, fill=(246, 250, 255, 255), font=f, anchor="mm")
    return _to_png(im.resize((22, 22), Image.Resampling.LANCZOS))


def _make_power_label(text: str, rgb: tuple[int, int, int], bold: bool = False) -> bytes:
    """Crisp 4x-supersampled 56x16 right-aligned power mode label."""
    S = 4
    W, H = 56 * S, 16 * S
    im = Image.new("RGBA", (W, H), (0, 0, 0, 0))
    dr = ImageDraw.Draw(im)
    f = _f_hb(46) if bold else _f_hr(46)
    dr.text((W - 4, H // 2), text, fill=(*rgb, 255), font=f, anchor="rm")
    return _to_png(im.resize((56, 16), Image.Resampling.LANCZOS))


def _make_status_label(kind: str) -> bytes:
    """Crisp 4x-supersampled 68x18 top-center status label (READY / P 驻车 / 充电中)."""
    S = 4
    W, H = 68 * S, 18 * S
    im = Image.new("RGBA", (W, H), (0, 0, 0, 0))
    dr = ImageDraw.Draw(im)
    if kind == "ready":
        # Sleek modern automotive tracked READY in HarmonyOS Sans Bold (vibrant MiOS emerald)
        f = _f_hb(50)
        chars = list("READY")
        track = 8
        widths = [f.getlength(c) for c in chars]
        tot = sum(widths) + track * (len(chars) - 1)
        cx = (W - tot) / 2.0
        for c, cw in zip(chars, widths):
            dr.text((cx + cw / 2.0, H // 2), c, fill=(46, 232, 138, 255), font=f, anchor="mm")
            cx += cw + track
    elif kind == "park":
        f_p = _f_hb(52)
        f_t = _f_hr(48)
        # Crisp 'P' + soft gap + '驻车' centered cleanly
        wp = f_p.getlength("P")
        wt = f_t.getlength("驻车")
        gap = 14
        x0 = (W - (wp + gap + wt)) / 2.0
        dr.text((x0, H // 2), "P", fill=(255, 255, 255, 255), font=f_p, anchor="lm")
        dr.text((x0 + wp + gap, H // 2), "驻车", fill=(216, 224, 236, 255), font=f_t, anchor="lm")
    else:
        f = _f_hb(48)
        dr.text((W // 2, H // 2), "充电中", fill=(34, 211, 238, 255), font=f, anchor="mm")
    return _to_png(im.resize((68, 18), Image.Resampling.LANCZOS))


def _make_system_ok() -> bytes:
    """Crisp 4x-supersampled 72x16 bottom-left '● 系统正常' badge."""
    S = 4
    W, H = 72 * S, 16 * S
    im = Image.new("RGBA", (W, H), (0, 0, 0, 0))
    dr = ImageDraw.Draw(im)
    # Soft outer glow + crisp emerald dot
    dr.ellipse((4, H // 2 - 14, 32, H // 2 + 14), fill=(46, 232, 138, 70))
    dr.ellipse((8, H // 2 - 10, 28, H // 2 + 10), fill=(52, 236, 142, 255))
    f = _f_hr(46)
    dr.text((44, H // 2), "系统正常", fill=(54, 226, 132, 255), font=f, anchor="lm")
    return _to_png(im.resize((72, 16), Image.Resampling.LANCZOS))


def _make_mode_badge(text: str, rgb: tuple[int, int, int]) -> bytes:
    """Crisp 4x-supersampled 36x19 bottom-right riding mode badge + sleek underline."""
    S = 4
    W, H = 36 * S, 19 * S
    im = Image.new("RGBA", (W, H), (0, 0, 0, 0))
    dr = ImageDraw.Draw(im)
    f = _f_hb(48)
    dr.text((W // 2, H // 2 - 6), text, fill=(*rgb, 255), font=f, anchor="mm")
    tw = int(f.getlength(text))
    ux0 = max(6, (W - tw) // 2)
    ux1 = min(W - 6, ux0 + tw)
    dr.rounded_rectangle((ux0, H - 12, ux1, H - 5), 3, fill=(*rgb, 235))
    return _to_png(im.resize((36, 19), Image.Resampling.LANCZOS))


def _tunnel():
    """Sample a continuous amber light field, then split only for the 16 KiB decoder limit."""
    side=Image.new("RGBA",(144,200))
    def smooth(t):
        t=min(1.,max(0.,t))
        return t*t*(3-2*t)
    for j in range(200):
        y=j-99.5
        for i in range(144):
            x=i+0.5
            # Curved rows recede towards the vanishing point, with a soft edge
            # on both sides of each emitter. No region-level opacity steps.
            z=x+0.0035*y*y
            u=(z+0.00095*z*z)/6.7
            v=y*(1+0.0020*x)/6.65
            r2=((u-round(u))*5.8)**2+((v-round(v))*6.4)**2
            ring=math.exp(-((z-85)/39)**2)
            edge=smooth(x/29)*smooth((144-x)/31)*smooth((100-abs(y))/24)
            clear=0.105+0.895*smooth(math.hypot(max(0,abs(x-63)-44),max(0,abs(y)-23))/33)
            core=math.exp(-r2*0.86)
            halo=math.exp(-r2*0.20)
            strength=(0.22+0.78*ring)*edge*clear
            a=min(255,round(strength*(12+70*halo+246*core)))
            side.putpixel((i,j),(255,211,52,a))
    for im in (side,side.transpose(Image.Transpose.FLIP_LEFT_RIGHT)):
        for y in (0,100):
            tile=_to_png(im.crop((0,y,144,y+100)))
            assert len(tile)<=16384,len(tile)
            yield tile


def _mode_glow(raw: bytes, park: bool) -> bytes:
    """Spread the gear tint, retaining a faint diagonal texture."""
    from PIL import ImageFilter
    src=Image.open(io.BytesIO(raw)).convert("RGBA")
    color=(141,159,183) if park else tuple(hi for _,hi in src.getextrema()[:3])
    a=src.getchannel("A").resize((284,103),Image.Resampling.LANCZOS)
    soft=a.filter(ImageFilter.GaussianBlur(3.6))
    a=Image.blend(soft,a,0.16).point(lambda v:round(v*(0.46 if park else 0.64)))
    img=Image.new("RGBA",a.size,color+(0,))
    img.putalpha(a)
    data=_to_png(img)
    assert len(data)<16384
    return data


def _make_regen_slider() -> bytes:
    """Crisp 4x-supersampled ice-cyan regenerative braking slider (86x10)."""
    S = 4
    W, H = 86 * S, 10 * S
    im = Image.new("RGBA", (W, H), (0, 0, 0, 0))
    dr = ImageDraw.Draw(im)
    cy = H // 2
    dr.rounded_rectangle((6, cy - 6, W - 6, cy + 6), 6, fill=(44, 54, 68, 255))
    mid = int(W * 0.52)
    dr.rounded_rectangle((6, cy - 6, mid, cy + 6), 6, fill=(34, 211, 238, 255))
    dr.ellipse((mid - 16, cy - 16, mid + 16, cy + 16), fill=(34, 211, 238, 95))
    dr.ellipse((mid - 11, cy - 11, mid + 11, cy + 11), fill=(186, 248, 255, 255))
    return _to_png(im.resize((86, 10), Image.Resampling.LANCZOS))


def _make_flowing_turn_frames(is_right: bool) -> list[bytes]:
    """4-frame sequential 3-chevron flowing turn arrows (24x12, 4x supersampled)."""
    frames = []
    S = 4
    W, H = 24 * S, 12 * S
    waves = [
        (0.95, 0.25, 0.12),
        (0.35, 1.00, 0.28),
        (0.14, 0.40, 1.00),
        (0.10, 0.16, 0.36),
    ]
    xs = [18, 46, 74] if is_right else [78, 50, 22]
    for intensities in waves:
        im = Image.new("RGBA", (W, H), (0, 0, 0, 0))
        dr = ImageDraw.Draw(im)
        for cx, amp in zip(xs, intensities):
            a = int(255 * amp)
            col = (24, 238, 122, a) if amp > 0.6 else (18, 214, 106, a)
            if is_right:
                pts = [(cx - 10, 10), (cx + 10, H // 2), (cx - 10, H - 10)]
            else:
                pts = [(cx + 10, 10), (cx - 10, H // 2), (cx + 10, H - 10)]
            dr.line(pts, fill=col, width=10, joint="curve")
        frames.append(_to_png(im.resize((24, 12), Image.Resampling.LANCZOS)))
    return frames


def _refine_bg_base(raw_jpg: bytes) -> bytes:
    """Keep OLED-pure #000000 canvas, crisp dividers, and redraw 'km/h' & 'W' in HarmonyOS Sans."""
    im = Image.open(io.BytesIO(raw_jpg)).convert("RGB")
    dr = ImageDraw.Draw(im)
    # 1. Clean bottom bar (y=242..271) with balanced hairline dividers (x=134, x=414)
    dr.rectangle((0, 241, 479, 271), fill=(0, 0, 0))
    dr.line([(8, 242), (471, 242)], fill=(38, 44, 54), width=1)
    dr.line([(134, 248), (134, 266)], fill=(48, 54, 66), width=1)
    dr.line([(414, 248), (414, 266)], fill=(48, 54, 66), width=1)
    # 2. Clean top-left battery outline & redraw 'km/h' and 'W' in HarmonyOS Sans Regular (4x)
    dr.rectangle((216, 155, 264, 171), fill=(0, 0, 0))
    dr.rectangle((434, 141, 456, 160), fill=(0, 0, 0))
    # 4x supersampled crisp 'km/h' and 'W'
    kmh = Image.new("RGBA", (48 * 4, 16 * 4), (0, 0, 0, 0))
    ImageDraw.Draw(kmh).text((24 * 4, 8 * 4), "km/h", fill=(138, 152, 172, 255), font=_f_hr(40), anchor="mm")
    im.paste(kmh.resize((48, 16), Image.Resampling.LANCZOS), (216, 154), kmh.resize((48, 16), Image.Resampling.LANCZOS))
    dr.rectangle((0,241,479,271),fill="black")
    dr.line((10,248,469,248),fill="#292F38")
    for x in (111,369): dr.line((x,254,x,266),fill="#353B45")
    dr.rectangle((208,153,272,173),fill="black")
    # V117 Wing-B: cleanly remove static white arcs and static speed rail tracks from bg/base.jpg
    # so zero-angle fallback sprites (a/189..190) and tilted I4 strips own [140..183] and [289..332]
    # with zero black-mask workarounds.
    dr.rectangle((140, 64, 183, 197), fill="black")
    dr.rectangle((289, 64, 332, 197), fill="black")
    
    dr.rectangle((432,12,445,31),fill="black")
    dr.rectangle((0,0,106,34),fill="black")
    for x in (32,361):
        dr.rectangle((x-2,127,x+84,135),fill="black")

    # A wide static skirt shares the animated tile's edge samples.
    for y in range(160,248):
        for x in range(104,376):
            rgb=_light(x,y,0)
            im.putpixel((x,y),tuple(max(a,b) for a,b in zip(im.getpixel((x,y)),rgb)))
    return _to_yuv420_jpg(im, quality=95)


def _light(x,y,pulse):
    # Pixel-aligned, deterministic grain avoids flicker on the RGB565 panel.
    dx=x-239.5
    dy=y-221
    def smooth(t):
        t=max(0.,min(1.,t))
        return t*t*(3.-2.*t)
    edge=smooth((248-y)/22)*smooth((y-160)/22)*smooth((136-abs(dx))/40)
    skirt=31*math.exp(-.5*((dx/54)**2+(dy/22)**2))*edge
    core=pulse*smooth((80-abs(dx))/80)*smooth((y-192)/30)*smooth((239-y)/16)
    grain=(((x*73+y*157+x*y*19)&255)/255-.5)*2.6
    return tuple(max(0,round((skirt+core)*k+grain*smooth(skirt/6))) for k in (.83,.94,1.05))


def _cubic_bezier_pts(p0, p1, p2, p3, steps=96):
    pts = []
    for k in range(steps + 1):
        t = k / steps
        mt = 1.0 - t
        x = mt**3 * p0[0] + 3 * mt**2 * t * p1[0] + 3 * mt * t**2 * p2[0] + t**3 * p3[0]
        y = mt**3 * p0[1] + 3 * mt**2 * t * p1[1] + 3 * mt * t**2 * p2[1] + t**3 * p3[1]
        pts.append((x, y))
    return pts


def _make_wing_b_static_arc(side: int) -> bytes:
    """4x-supersampled 44x134 static 0-deg white arc + dark speed rail track (left=-1, right=+1)."""
    S = 4
    ox = 140 if side < 0 else 289
    oy = 64
    W, H = 44 * S, 134 * S
    im = Image.new("RGBA", (W, H), (0, 0, 0, 0))
    dr = ImageDraw.Draw(im)
    # Dark speed rail track at screen x=169..172 (L) or 307..310 (R), y=78..184
    rx = (169 if side < 0 else 307) - ox
    ry = 78 - oy
    dr.rectangle((rx * S, ry * S, (rx + 4) * S - 1, (ry + 107) * S - 1), fill=(52, 57, 69, 255))
    # Exact Wing-B cubic Bezier white arc: P0=(240+s*80,76.5), P1=(240+s*96,122), P2=(240+s*96,140), P3=(240+s*80,185.5)
    pts = _cubic_bezier_pts(
        ((240 + side * 80 - ox) * S, (76.5 - oy) * S),
        ((240 + side * 96 - ox) * S, (122.0 - oy) * S),
        ((240 + side * 96 - ox) * S, (140.0 - oy) * S),
        ((240 + side * 80 - ox) * S, (185.5 - oy) * S),
        steps=120,
    )
    w_px = max(1, round(2.1 * S))
    dr.line(pts, fill=(243, 248, 255, 255), width=w_px, joint="curve")
    r_cap = w_px / 2.0
    for px, py in (pts[0], pts[-1]):
        dr.ellipse((px - r_cap, py - r_cap, px + r_cap, py + r_cap), fill=(243, 248, 255, 255))
    return _to_png(im.resize((44, 134), Image.Resampling.LANCZOS))


def _make_wing_b_g_shade() -> bytes:
    """124x76 smooth radial dark vignette inside G region (344,166) for high-power golden dots."""
    w, h = 124, 76
    im = Image.new("RGBA", (w, h), (0, 0, 0, 0))
    px = im.load()
    cx, cy = 403.0 - 344.0, 204.0 - 166.0  # (59, 38)
    rx, ry = 85.0, 46.0
    for y in range(h):
        dy = (y + 0.5 - cy) / ry
        for x in range(w):
            dx = (x + 0.5 - cx) / rx
            r = math.hypot(dx, dy)
            if r >= 1.0:
                a = 0
            elif r <= 0.30:
                a = 255
            elif r <= 0.71:
                t = (r - 0.30) / 0.41
                a = round(255 * (1.0 - t) + 238 * t)
            else:
                t = (r - 0.71) / 0.29
                a = round(238 * (1.0 - t))
            if a > 0:
                px[x, y] = (0, 0, 0, a)
    return _to_png(im)


def _make_wing_b_g_scale() -> bytes:
    """124x76 static G-axis, 15 symmetric ticks, and fixed 'G' unit at screen (451, 205)."""
    w, h = 124, 76
    im = Image.new("RGBA", (w, h), (0, 0, 0, 0))
    dr = ImageDraw.Draw(im)
    ax, cy = 375 - 344, 204 - 166  # (31, 38)
    # 15 symmetric ticks: j = -7..+7, step 4 px, gap 5 px from axis
    for j in range(-7, 8):
        v = cy + j * 4
        tw = 12 if j == 0 else (4 if (j % 2) else 8)
        col = (175, 185, 195, 255) if j == 0 else (57, 73, 85, 255)
        dr.rectangle((ax - tw - 5, v, ax - 6, v), fill=col)
        dr.rectangle((ax + 5, v, ax + 5 + tw - 1, v), fill=col)
    # Vertical axis x=375, y=175..233 (59 px)
    dr.rectangle((ax, cy - 29, ax, cy + 29), fill=(70, 87, 103, 255))
    # Fixed 'G' unit at screen left x=451 (local 107), center y=205 (local 39), 10 px #A7B2C0
    S = 4
    g_im = Image.new("RGBA", (14 * S, 16 * S), (0, 0, 0, 0))
    ImageDraw.Draw(g_im).text((0, 8 * S), "G", fill=(167, 178, 192, 255), font=_f_hb(10 * S), anchor="lm")
    g_sm = g_im.resize((14, 16), Image.Resampling.LANCZOS)
    im.alpha_composite(g_sm, (451 - 344, (205 - 166) - 8))
    return _to_png(im)


def _make_wing_b_g_na() -> bytes:
    """124x76 unavailable state '—  G' centered at (405, 204) in #94A6BA."""
    S = 4
    W, H = 124 * S, 76 * S
    im = Image.new("RGBA", (W, H), (0, 0, 0, 0))
    dr = ImageDraw.Draw(im)
    dr.text(((405 - 344) * S, (204 - 166) * S), "\u2014  G", fill=(148, 166, 186, 255), font=_f_hb(15 * S), anchor="mm")
    return _to_png(im.resize((124, 76), Image.Resampling.LANCZOS))


def _make_wing_b_cursor(rgb: tuple[int, int, int]) -> bytes:
    """Pre-rendered 52x21 twin wings + glowing center dot (4x supersampled + soft 7px halo).
    Anchor center in sprite: x=26.5 (maps to screen 375.5 -> left=349), y=10 (maps to cursor_y -> top=cursor_y-10)."""
    from PIL import ImageFilter
    S = 4
    w, h = 52, 21
    W, H = w * S, h * S
    cx_w = 26 * S          # wing symmetry axis x=26 (screen 375)
    cx_d = int(26.5 * S)   # dot center x=26.5 (screen 375.5)
    cy = 10 * S
    # 1. Soft Gaussian glow layer (browser shadowBlur ~ 7 px -> sigma ~ 3.2 px)
    glow = Image.new("RGBA", (W, H), (0, 0, 0, 0))
    gdr = ImageDraw.Draw(glow)
    r_dot = 3.1 * S
    gdr.ellipse((cx_d - r_dot, cy - r_dot, cx_d + r_dot, cy + r_dot), fill=(*rgb, 235))
    glow = glow.filter(ImageFilter.GaussianBlur(radius=3.2 * S))
    # 2. Crisp twin wings + outer dot + near-white inner core (#F5FFFD)
    fg = Image.new("RGBA", (W, H), (0, 0, 0, 0))
    fdr = ImageDraw.Draw(fg)
    for s in (-1, 1):
        poly = [
            (cx_w + s * 5 * S, cy),
            (cx_w + s * 17 * S, cy - 2 * S),
            (cx_w + s * 22 * S, cy - 2 * S),
            (cx_w + s * 17 * S, cy + 1 * S),
        ]
        fdr.polygon(poly, fill=(*rgb, 255))
    fdr.ellipse((cx_d - r_dot, cy - r_dot, cx_d + r_dot, cy + r_dot), fill=(*rgb, 255))
    r_core = 1.66 * S
    fdr.ellipse((cx_d - r_core, cy - r_core, cx_d + r_core, cy + r_core), fill=(245, 255, 253, 255))
    out = Image.alpha_composite(glow, fg)
    return _to_png(out.resize((w, h), Image.Resampling.LANCZOS))


def _make_wing_b_g_glyph(ch: str) -> bytes:
    """Crisp 4x-supersampled fixed-width 16px SemiBold #F3F8FF glyph for G readout."""
    S = 4
    w = 5 if ch == "." else 9
    h = 18
    W, H = w * S, h * S
    im = Image.new("RGBA", (W, H), (0, 0, 0, 0))
    dr = ImageDraw.Draw(im)
    col = (243, 248, 255, 255)
    if ch == ".":
        r = int(1.35 * S)
        cx = W // 2
        cy = int(H * 0.72)
        dr.ellipse((cx - r, cy - r, cx + r, cy + r), fill=col)
    elif ch in ("+", "-"):
        # Clean symmetric mathematical '+' and '−' aligned to digit vertical center
        bw = int(5.4 * S)
        bh = int(1.5 * S)
        cx, cy = W // 2, H // 2
        dr.rounded_rectangle((cx - bw // 2, cy - bh // 2, cx + bw // 2, cy + bh // 2), bh // 2, fill=col)
        if ch == "+":
            dr.rounded_rectangle((cx - bh // 2, cy - bw // 2, cx + bh // 2, cy + bw // 2), bh // 2, fill=col)
    else:
        f = _f_num(16 * S)
        bb0 = f.getbbox("0")
        bb = f.getbbox(ch)
        gw = bb[2] - bb[0]
        gh0 = bb0[3] - bb0[1]
        x = (W - gw) // 2 - bb[0]
        y = (H - gh0) // 2 - bb0[1]
        dr.text((x, y), ch, fill=col, font=f)
    return _to_png(im.resize((w, h), Image.Resampling.LANCZOS))


def _make_wing_b_chevrons(side: int, lit_count: int) -> bytes:
    """22x12 strip of 4 lean chevrons for left (-1) or right (+1) with baked dark shadow."""
    from PIL import ImageFilter
    S = 4
    w, h = 22, 12
    W, H = w * S, h * S
    sh = Image.new("RGBA", (W, H), (0, 0, 0, 0))
    fg = Image.new("RGBA", (W, H), (0, 0, 0, 0))
    sdr = ImageDraw.Draw(sh)
    fdr = ImageDraw.Draw(fg)
    cy = H // 2
    ox = 192 if side < 0 else 266
    for j in range(4):
        sx = 240 + side * (27 + j * 5) - ox
        pts = [
            ((sx - 1.5 * side) * S, cy - 3 * S),
            ((sx + 1.5 * side) * S, cy),
            ((sx - 1.5 * side) * S, cy + 3 * S),
        ]
        col = (119, 220, 255, 255) if j < lit_count else (52, 65, 77, 255)
        sdr.line(pts, fill=(0, 0, 0, 220), width=max(1, round(2.6 * S)), joint="curve")
        fdr.line(pts, fill=col, width=max(1, round(1.5 * S)), joint="curve")
    sh = sh.filter(ImageFilter.GaussianBlur(radius=1.4 * S))
    return _to_png(Image.alpha_composite(sh, fg).resize((w, h), Image.Resampling.LANCZOS))


def _make_wing_b_lean_glyph(text: str, w: int, rgb: tuple[int, int, int], use_num: bool = False) -> bytes:
    """13px SemiBold lean angle glyph (w x 16) with soft dark shadow for animated road legibility."""
    from PIL import ImageFilter
    S = 4
    h = 16
    W, H = w * S, h * S
    f = _f_num(13 * S) if use_num else _f_hb(13 * S)
    sh = Image.new("RGBA", (W, H), (0, 0, 0, 0))
    fg = Image.new("RGBA", (W, H), (0, 0, 0, 0))
    if use_num and len(text) == 1:
        bb0 = f.getbbox("0")
        bb = f.getbbox(text)
        x = (W - (bb[2] - bb[0])) // 2 - bb[0]
        y = (H - (bb0[3] - bb0[1])) // 2 - bb0[1]
        ImageDraw.Draw(sh).text((x, y), text, fill=(0, 0, 0, 235), font=f)
        ImageDraw.Draw(fg).text((x, y), text, fill=(*rgb, 255), font=f)
    else:
        ImageDraw.Draw(sh).text((W // 2, H // 2), text, fill=(0, 0, 0, 235), font=f, anchor="mm")
        ImageDraw.Draw(fg).text((W // 2, H // 2), text, fill=(*rgb, 255), font=f, anchor="mm")
    sh = sh.filter(ImageFilter.GaussianBlur(radius=1.6 * S))
    return _to_png(Image.alpha_composite(sh, fg).resize((w, h), Image.Resampling.LANCZOS))


def _build_boot_frames(zf: zipfile.ZipFile) -> dict[str, bytes]:
    """Build 36-frame 20 fps SU7 neon car silhouette boot with strict 0-LSB #000000 tail."""
    out: dict[str, bytes] = {}
    for i in range(28):
        im = Image.open(io.BytesIO(zf.read(f"boot/{i:03d}.jpg"))).convert("RGB")
        out[f"boot/{i:03d}.jpg"] = _to_yuv420_jpg(im, quality=88)
    last_car = Image.open(io.BytesIO(zf.read("boot/027.jpg"))).convert("RGB")
    black = Image.new("RGB", (480, 272), (0, 0, 0))
    for k in range(7):
        alpha = max(0.0, 1.0 - (k + 1) / 7.5)
        faded = Image.blend(black, last_car, alpha)
        out[f"boot/{28 + k:03d}.jpg"] = _to_yuv420_jpg(faded, quality=86)
    out["boot/035.jpg"] = _to_yuv420_jpg(black, quality=85)
    return out


def build_mios_rfs(stock=None) -> bytes:
    """Compile the built-in 4.3" MiOS theme package into an uncompressed ROMFS (.rfs)."""
    if str(COMPILER_DIR) not in sys.path:
        sys.path.insert(0, str(COMPILER_DIR))
    import theme_compiler  # type: ignore

    assets: dict[str, bytes] = {}
    with zipfile.ZipFile(NBTHEME_SRC, "r") as zf:
        manifest = json.loads(zf.read("theme.json").decode("utf-8"))

        # 1. Background: refined base.jpg + 24 ROI frames (160x48 @ 60fps, VE zero-decode reuse)
        assets["bg/base.jpg"] = _refine_bg_base(zf.read("bg/base.jpg"))
        for i in range(24):
            roi_im = Image.new("RGB",(160,48))
            pulse=18+5*math.cos(math.tau*i/24)
            roi_im.putdata([_light(x,y,pulse) for y in range(192,240) for x in range(160,320)])
            assets[f"bg/{i:03d}.jpg"] = _to_yuv420_jpg(roi_im, quality=97)

        # 2. Boot animation: 36 frames @ 20 fps with 0-LSB pure black handoff
        assets.update(_build_boot_frames(zf))

        # 3. Base sprites 000..224 copied first, then Scheme C fonts + visual polish overlaid
        for i in range(225):
            raw = zf.read(f"assets/a/{i:03d}.png")
            if i <= 6:
                raw = _mode_glow(zf.read("assets/a/004.png") if i==6 else raw, i==6)
            assets[f"a/{i:03d}.png"] = raw
        for i,tile in enumerate(_tunnel()):
            assets[f"a/{7+i:03d}.png"]=tile

        # 3b. Scheme C Typography: Number_Neutral digits + HarmonyOS Sans SC labels (4x supersampled)
        # Speed digits (47..57): 44x46 pure white Number_Neutral
        for k, data in enumerate(_render_digit_bank(44, 46, 296, (255, 255, 255))):
            assets[f"a/{47 + k:03d}.png"] = data
        # Gear Circle (58..64): 22x22 HarmonyOS Sans Bold
        gear_specs = [
            ("E", (68, 224, 138)),
            ("A", (48, 200, 238)),
            ("1", (255, 152, 56)),
            ("2", (184, 112, 255)),
            ("D", (226, 236, 250)),
            ("S", (248, 86, 86)),
            ("P", (212, 220, 234)),
        ]
        for k, (ltr, col) in enumerate(gear_specs):
            assets[f"a/{58 + k:03d}.png"] = _make_gear_circle(ltr, col)
        # Power Label (65=瞬时功率, 66=高能输出, 225=动能回收)
        assets["a/065.png"] = _make_power_label("瞬时功率", (218, 228, 242), bold=False)
        assets["a/066.png"] = _make_power_label("高能输出", (255, 194, 82), bold=True)
        assets["a/225.png"] = _make_power_label("动能回收", (34, 211, 238), bold=True)

        # Medium digits (14x18): Power W White (88..98), Gold (99..109), Cyan (226..236)
        for k, data in enumerate(_render_digit_bank(14, 18, 92, (246, 250, 255))):
            assets[f"a/{88 + k:03d}.png"] = data
        for k, data in enumerate(_render_digit_bank(14, 18, 92, (255, 190, 74))):
            assets[f"a/{99 + k:03d}.png"] = data
        for k, data in enumerate(_render_digit_bank(14, 18, 92, (34, 211, 238))):
            assets[f"a/{226 + k:03d}.png"] = data

        # Range (110..120 digits + 121 'km') & Block SOC (122..132 digits + 133 '%')
        for k, data in enumerate(_render_digit_bank(14, 18, 92, (246, 250, 255))):
            assets[f"a/{110 + k:03d}.png"] = data
            assets[f"a/{122 + k:03d}.png"] = data
        assets["a/121.png"] = _render_suffix_tile("km", 22, 18, 42, (152, 166, 186), y_bias=0.60)
        assets["a/133.png"] = _render_suffix_tile("%", 16, 18, 42, (152, 166, 186), y_bias=0.58)

        # Top-Left Battery Percentage (134..144 digits + 145 '%'): sleek 10x12 Number_Neutral
        for k, data in enumerate(_render_digit_bank(10, 12, 62, (240, 246, 255))):
            assets[f"a/{134 + k:03d}.png"] = data
        assets["a/145.png"] = _render_suffix_tile("%", 14, 12, 36, (172, 186, 206), y_bias=0.55)

        # Top-Center Status (151=READY, 152=P 驻车, 153=充电中): refined HarmonyOS Sans Bold
        assets["a/151.png"] = _make_status_label("ready")
        assets["a/152.png"] = _make_status_label("park")
        assets["a/153.png"] = _make_status_label("charge")

        # Top-Right Clock (160..170): sleek 9x12 Number_Neutral
        for k, data in enumerate(_render_digit_bank(9, 12, 60, (226, 234, 246))):
            assets[f"a/{160 + k:03d}.png"] = data

        # Bottom-Left System OK (171)
        assets["a/171.png"] = _make_system_ok()

        # Bottom-Right Mode Badges (182..188): 7 gears in HarmonyOS Sans Bold
        mode_specs = [
            ("节能", (60, 214, 130)),
            ("助力", (42, 196, 236)),
            ("X1",  (255, 146, 52)),
            ("X2",  (180, 108, 255)),
            ("标准", (56, 152, 255)),
            ("运动", (244, 68, 68)),
            ("驻车", (152, 162, 178)),
        ]
        for k, (txt, col) in enumerate(mode_specs):
            assets[f"a/{182 + k:03d}.png"] = _make_mode_badge(txt, col)

        # 4. Regen Cyan slider (237)
        assets["a/237.png"] = _make_regen_slider()

        # 5. 4-frame sequential flowing turn arrows (238..241 = Left, 242..245 = Right)
        for k, data in enumerate(_make_flowing_turn_frames(is_right=False)):
            assets[f"a/{238 + k:03d}.png"] = data
        for k, data in enumerate(_make_flowing_turn_frames(is_right=True)):
            assets[f"a/{242 + k:03d}.png"] = data

    # 6. Refine manifest geometry for crisp Scheme C spacing
    widgets = manifest["widgets"]
    widgets[0].update(x=98,y=141)
    assert widgets[4]["name"] == "Dots R bottom"
    for i in range(4):
        widgets[1+i].update(x=8 if i<2 else 328,y=36+100*(i%2))
    # Power Label (8): 56x16 right-aligned to x=444
    widgets[8]["x"] = 388
    widgets[8]["y"] = 107
    # Power W (10): 14x18 right-aligned just left of 'W' at x=437
    widgets[10]["x"] = 435
    widgets[10]["y"] = 140
    widgets[10]["w"] = 14
    # Remove duplicate Power W High (index 11)
    assert widgets[10]["name"] == "Power W" and widgets[11]["name"] == "Power W High"
    del widgets[11]
    # Note: indices >= 11 shifted down by 1!
    # Range (now 11): 14x18 at (32, 108)
    assert widgets[11]["name"] == "Range"
    widgets[11]["y"] = 108
    widgets[11]["w"] = 14
    # Block SOC (now 13): 14x18 at (32, 140)
    assert widgets[13]["name"] == "Block SOC"
    widgets[13]["y"] = 140
    widgets[13]["w"] = 14
    # Top SOC (now 14): 10x12 at (36, 14)
    assert widgets[14]["name"] == "Top SOC"
    widgets[14]["x"] = 36
    widgets[14]["y"] = 14
    widgets[14]["w"] = 10
    # Status (now 21): 68x18 centered dead-center at x=240 (206..274)
    assert widgets[21]["name"] == "Status"
    widgets[21]["x"] = 206
    widgets[21]["y"] = 12
    # Turn L (now 22) & Turn R (now 23): symmetric around 206..274
    assert widgets[22]["name"] == "Turn L" and widgets[23]["name"] == "Turn R"
    widgets[22]["x"] = 178
    widgets[22]["y"] = 15
    widgets[23]["x"] = 278
    widgets[23]["y"] = 15
    # Hour (26) & Minute (27): 9x12 at y=16
    assert widgets[26]["name"] == "Hour" and widgets[27]["name"] == "Minute"
    widgets[26]["y"] = 16
    widgets[27]["y"] = 16
    # System OK (28): 72x16 at (16, 249)
    assert widgets[28]["name"] == "System OK"
    widgets[28]["y"] = 249
    # Mode (36): 36x19 at (428, 248)
    assert widgets[36]["name"] == "Mode"
    widgets[36]["x"] = 428
    widgets[36]["y"] = 248

    # Remap widget indices > 11 down by 1 in rules
    new_rules = []
    for r in manifest["rules"]:
        widx = r["widget"]
        if widx == 11:
            new_rules.append({
                "widget": 10, "prop": "power", "op": ">=", "threshold": 2000,
                "action": "set_asset", "param": 99,
            })
            continue
        if widx == 10 and r["action"] == "show" and r["param"] == 0:
            continue
        if widx > 11:
            r = dict(r, widget=widx - 1)
        if r["widget"] in (22, 23) and r["action"] == "blink":
            new_rules.append({
                "widget": r["widget"], "prop": r["prop"], "op": ">", "threshold": 0,
                "action": "show", "param": 1,
            })
            new_rules.append({
                "widget": r["widget"], "prop": r["prop"], "op": ">", "threshold": 0,
                "action": "anim_cycle", "param": 640,
            })
            continue
        new_rules.append(r)

    # Upgrade Turn L (22) and Turn R (23) widgets to 4-frame flowing icons
    widgets[22]["asset_base"] = 238
    widgets[22]["asset_count"] = 4
    widgets[23]["asset_base"] = 242
    widgets[23]["asset_count"] = 4

    # Add Regen rules (regen == 1 -> Ice Cyan label 225, slider 237, digits 226)
    # and high-power dot-matrix gentle breathing pulse (1850ms cycle)
    new_rules.extend([
        {"widget": 8,  "prop": "regen", "op": "==", "threshold": 1, "action": "set_asset", "param": 225},
        {"widget": 9,  "prop": "regen", "op": "==", "threshold": 1, "action": "set_asset", "param": 237},
        {"widget": 10, "prop": "regen", "op": "==", "threshold": 1, "action": "set_asset", "param": 226},
        {"widget": 1,  "prop": "power", "op": ">=", "threshold": 2000, "action": "pulse_opa", "param": 1850},
        {"widget": 2,  "prop": "power", "op": ">=", "threshold": 2000, "action": "pulse_opa", "param": 1850},
        {"widget": 3,  "prop": "power", "op": ">=", "threshold": 2000, "action": "pulse_opa", "param": 1850},
        {"widget": 4,  "prop": "power", "op": ">=", "threshold": 2000, "action": "pulse_opa", "param": 1850},
    ])

    # V115. Keep all widget indices stable for the integer motion layer.
    if stock is None:
        import build_os2_v26 as pack
        stock=pack.read_rom((pack.OUT/"asuka_os26.rfs").read_bytes()[128:])
    original=REPO_ROOT/"runtime/ninebot-field-logs/n3-ota-20261216/tft-1945/unpacked/skins/default/skin/image"
    files={18: '0d68a25007686d2cfde0b1bc6273b470bb34c2da.png', 347: 'e47edc68eb407076914cb2ea1aad9898d062dd86.png', 391: 'fd60ffd031548b415c6e1f054aea1455b1bcd94b.png', 125: '6005574c356242f22c443fc438d56aec5d4f13ec.png', 113: '5653142b62edc44511de79249459aadd780e4fac.png', 270: 'b322f50079b17f1bc1a08420d19e4741ed11d97b.png', 317: 'd0085b7f493ec8e9ce25e1fdfe45a5e35aab8844.png', 160: '709f3a7a0c9d339db1a9599684389a391a183958.png', 228: '966778045be9ad70e58efbc4643446cc92831e06.png', 2: '041a5769de8164132fbb5d988d5dfdb0ec17255b.png', 236: '9c6d2f882b4b65828161aa33c6181e57aa5c8c47.png', 272: 'b4c99f95abff22beb4a2ca327ed3302197b6a174.png', 257: 'a87354b35c61defe99e5fb4875d7f5db223e64c4.png', 57: '30026b2b85b6c20fe2e0a1e3ecee16af3133eb89.png', 21: '10c916933452c3809c6ff815cb841e3f2f0046b5.png'}
    def sprite(aid,source,w,h):
        im=Image.open(io.BytesIO(source) if isinstance(source,bytes) else original/files[source]).convert("RGBA")
        im=im.crop(im.getbbox())
        k=min(w/im.width,h/im.height)
        im=im.resize((round(im.width*k),round(im.height*k)),Image.Resampling.LANCZOS)
        tile=Image.new("RGBA",(w,h))
        tile.alpha_composite(im,((w-im.width)//2,(h-im.height)//2))
        assets[f"a/{aid:03d}.png"]=_to_png(tile)
    for i in [*range(11,47),*range(67,88),*range(189,225)]:
        assets[f"a/{i:03d}.png"]=_to_png(Image.new("RGBA",(1,1)))
    large=['10247911d89e26e545cf370d3935341e20ed8609.png', 'd1cae0829e2c03ed05231c98e7dea6dfd5d9f8ee.png', 'b98a422febd0231576c0ea128208aad113a9ab77.png', '1c3dd53b43c381f019e7c2f9ba778fe9283f40fe.png', 'cd24d1d52debaf93de79132da79eca495d67bb60.png', 'f35a6238e655c21bba6e55c1192ddf0739edb852.png', 'cc9d0d9bd4250fa1449fe3d19436a887d936a26b.png', '8cf60ed2e23ba3e50735d145b7f36476e016ba41.png', 'e208337274f91f34e2b9ea34fbd3c0af805b955b.png', 'd29975ce48dcc3a91d2e5ccb0dbfb370b5ca9181.png', 'c8a6d743921f9f1179121f7885f1a36a91b5d1b9.png', '1cf8fb453dabe9ae6af753049d79c92d7a11457d.png', '279dd1cb8db7ea1aefe12571347adf50e041a630.png', '5fc3617418895ed5647464a3dd3504cc9cbd9eab.png', '7b109699c27eaabaa225efa94f4f7b7fc34ec268.png', '55bb83b304a95b8d32bd24d580d878d65664c1d0.png', '7d3c73441f564e2ffe002a35bb6e323a5c8a4a22.png']
    files.update(enumerate(large,500))
    sprite(11,511,66,54)
    sprite(12,21,32,11)
    # Read the actual ordinary high-beam binding, not the smart E023 icon.
    layout=original.parents[2]/"00000001_0001/skin/json/system_status_bottom_bar_view.json"
    nodes={v["name"]:v for v in json.loads(layout.read_text("utf-8-sig"))["children"]}
    high=nodes["regulation_far_beam"]
    assert ord(high["characters"][-1])==0xE035
    assert ord(nodes["status_bar_far_beam_smart"]["characters"][-1])==0xE023
    font=ImageFont.truetype(str(UNPACKED_FONTS/"Ninebot_Icon.ttf"),high["fontSize"]*4)
    assert font.getname()[0]==high["fontName"]["family"]
    tile=Image.new("RGBA",(128,128))
    color=tuple(round(high["fills"][0]["color"][c]*255) for c in "rgb")
    ImageDraw.Draw(tile).text((64,64),high["characters"][-1],font=font,anchor="mm",fill=color+(255,))
    # 1945 rain_fog_mode has a 36px toast, no separate status glyph.
    # Its blue channel is the exact white foreground coverage over #F28100.
    fog=Image.open(original/"7cb883237749c485d68fc45cf89e6fa80b6c08b0.png").convert("RGBA")
    assert fog.size==(36,36) and fog.getpixel((18,18))==(242,129,0,255)
    mark=Image.new("RGBA",fog.size,(242,129,0,255))
    mark.putalpha(fog.getchannel("B"))
    for n,src in enumerate([347,391,_to_png(tile),_to_png(mark),stock["skin/asuka_os/tt_cruise.png"]]):
        sprite(146+n,src,14,14)
        widgets[16+n].update(x=96+n*16,y=13)
    widgets[14].update(x=31,y=13)
    widgets[15].update(x=14,w=63)
    assert widgets[14]["x"]+3*10+14 < 86 < widgets[16]["x"]
    assert widgets[20]["x"]+14+4 <= widgets[22]["x"]
    for n,src in enumerate([317,160,2,228]):
        sprite(172+n,src,18,16)
        widgets[29+n].update(x=12+22*n,y=252)
    for n,src in enumerate([stock["skin/asuka_os/tcs_off.png"],stock["skin/asuka_os/tcs_on.png"]]):
        sprite(180+n,src,32,16)
    sprite(159,270,14,14)
    widgets[24].update(x=336)
    widgets[25].update(x=355)
    for i in [5,37]:
        widgets[i]=dict(name="Speed rail",type="bar",prop="speed",x=169 if i==5 else 307,y=78,w=4,h=107,min=0,max=100,vertical=True,color_idx=2)
    widgets[9]=dict(name="Power",type="bar",prop="power",x=361,y=130,w=83,h=3,min=0,max=4000,color_idx=2)
    widgets[11].update(x=70,align="center",y=104)
    widgets[13].update(x=73,align="center",y=141)
    widgets[12].update(prop="trip_min",max=1600)
    widgets[15].update(prop="trip_min",max=1600,w=63)
    widgets[6].update(y=95)
    assets["a/031.png"]=_render_suffix_tile("km",18,16,38,(165,178,196),y_bias=0.57)
    # Use the matching 76x95 OEM glyph bank for speed and odometer.
    for k in range(11):
        img=Image.open(original/large[k]).convert("RGBA")
        assert img.size==(76,95)
        for base,size in [(47,(48,60)),(20,(12,15))]:
            assets[f"a/{base+k:03d}.png"]=_to_png(img.resize(size,Image.Resampling.LANCZOS))
    widgets[6].update(w=48,y=96)
    widgets[28]=dict(name="Units",type="icon",prop="park",x=224,y=160,asset_base=12)
    widgets[35].update(x=383,y=252)
    widgets[36].update(y=250)
    for i in [33,34]:widgets[i].update(y=254)
    widgets.extend([dict(name="Park",type="icon",prop="park",visible=False,x=207,y=103,asset_base=11),
                    dict(name="ODO km",type="digits",prop="trip_km10",x=12,y=252,w=12,asset_base=20,asset_count=4,suffix_asset=True)])
    for i in range(2):
        wing=Image.new("RGBA",(128,576))
        d=ImageDraw.Draw(wing)
        for j in range(28):
            d.arc((4+j*4,4,640+j*4,572),134,226,fill=(171,222,255,int(175*(1-j/28)**2)),width=5)
        # Leave the numbers and units legible as each arc travels past.
        alpha=wing.getchannel("A")
        for y in range(576):
            gain=0.12+0.88*min(1,max(0,abs(y/4-72)-32)/21)
            if gain<1:
                alpha.paste(alpha.crop((0,y,128,y+1)).point(lambda a:int(a*gain)),(0,y))
        wing.putalpha(alpha)
        if i:wing=wing.transpose(Image.Transpose.FLIP_LEFT_RIGHT)
        assets[f"a/{32+i:03d}.png"]=_to_png(wing.resize((32,144),Image.Resampling.LANCZOS))
        widgets.append(dict(type="icon",name="Shift wing",prop="gear",x=175 if not i else 273,y=59,asset_base=32+i))
    # V118: Dynamic MiOS Scheme C bottom dock (mios_dock.h) owns the bottom page icons.
    # Keep widget 42 as a 1x1 transparent placeholder so all MiOS widget indices remain stable.
    assets["a/034.png"] = _to_png(Image.new("RGBA", (1, 1), (0, 0, 0, 0)))
    widgets.append(dict(type="icon",name="Pages",prop="radar_l",x=174,y=250,asset_base=34))
    for side in ("radar_l","radar_r"):
        new_rules.append(dict(widget=42,prop=side,op=">",threshold=0,action="show",param=0))
    manifest["palette"].append("#22D3EE")
    new_rules[:]=[r for r in new_rules if r["widget"]!=28 and not (r["widget"]==9 and r["action"]=="set_asset")]
    for widget,prop,op,v,act,param in [(6,"park","==",1,"show",0),(28,"park","==",1,"show",0),(38,"park","==",1,"show",1),
        (39,"fault_mask","!=",0,"show",0),(12,"soc","<=",20,"set_color",1),(9,"power",">=",2000,"set_color",3),(9,"regen","==",1,"set_color",4)]:
        new_rules.append(dict(widget=widget,prop=prop,op=op,threshold=v,action=act,param=param))
    manifest["name"] = "MiOS Light Field 4.3"
    manifest["theme_id"] = 0x4D494F53  # "MIOS"
    assets["a/246.png"] = _make_gear_circle("R", (255,178,60))
    assets["a/247.png"] = _make_mode_badge("\u5012\u8f66", (255,178,60))
    for i,asset in [(7,246),(36,247)]:
        new_rules.append(dict(widget=i,prop="gear",op="==",threshold=7,action="set_asset",param=asset))
        new_rules.append(dict(widget=i,prop="gear",op="==",threshold=8,action="show",param=0))
    new_rules[:]=[dict(r,prop="park",threshold=1,op="==") if r["widget"]==21 and r["prop"]=="gear" else r for r in new_rules]
    # Twelve 8 px cells with a translucent 1 px joint. Underlying fill stays continuous.
    joints=Image.new("RGBA",(4,107))
    for y in range(8,107,9):
        ImageDraw.Draw(joints).line((0,y,3,y),fill=(0,0,0,165))
    assets["a/248.png"]=_to_png(joints)
    for x in (169,307):
        widgets.append(dict(type="icon",name="Rail joints",prop="speed",x=x,y=78,asset_base=248))

    # V117 Wing-B pre-rendered sprites (placed in unused asset IDs 189..223 and 67..76):
    #   189/190: static 0-deg white arcs + dark speed rail tracks (44x134)
    #   191: high-power dark vignette inside G region (124x76)
    #   192: G scale + vertical axis + fixed 'G' unit (124x76)
    #   193: G unavailable '—  G' (124x76)
    #   194/195/196: twin wings + glowing dot (pos #62EDD7, neg #FF965E, zero #CCD5DF)
    #   197..209: fixed-width 16px SemiBold G digits '0'..'9', '+', '-', '.'
    #   210..214 / 215..219: left/right 4-chevron lean strips (0..4 lit)
    #   220: neutral '0°' (#94A6BA), 221: '左', 222: '右', 223: '°' (#77DCFF)
    #   67..76: cyan 13px lean angle digits '0'..'9'
    assets["a/189.png"] = _make_wing_b_static_arc(-1)
    assets["a/190.png"] = _make_wing_b_static_arc(+1)
    assets["a/191.png"] = _make_wing_b_g_shade()
    assets["a/192.png"] = _make_wing_b_g_scale()
    assets["a/193.png"] = _make_wing_b_g_na()
    assets["a/194.png"] = _make_wing_b_cursor((98, 237, 215))   # #62EDD7 mint cyan
    assets["a/195.png"] = _make_wing_b_cursor((255, 150, 94))   # #FF965E warm orange
    assets["a/196.png"] = _make_wing_b_cursor((204, 213, 223))  # #CCD5DF cool white
    for k, ch in enumerate("0123456789+-."):
        assets[f"a/{197 + k:03d}.png"] = _make_wing_b_g_glyph(ch)
    for k in range(5):
        assets[f"a/{210 + k:03d}.png"] = _make_wing_b_chevrons(-1, k)
        assets[f"a/{215 + k:03d}.png"] = _make_wing_b_chevrons(+1, k)
    assets["a/220.png"] = _make_wing_b_lean_glyph("0\u00b0", 22, (148, 166, 186), use_num=False)
    assets["a/221.png"] = _make_wing_b_lean_glyph("\u5de6", 14, (119, 220, 255), use_num=False)
    assets["a/222.png"] = _make_wing_b_lean_glyph("\u53f3", 14, (119, 220, 255), use_num=False)
    assets["a/223.png"] = _make_wing_b_lean_glyph("\u00b0", 7, (119, 220, 255), use_num=False)
    for k in range(10):
        assets[f"a/{67 + k:03d}.png"] = _make_wing_b_lean_glyph(str(k), 8, (119, 220, 255), use_num=True)
    for aid in [*range(189, 224), *range(67, 77)]:
        assert len(assets[f"a/{aid:03d}.png"]) <= 16384, (aid, len(assets[f"a/{aid:03d}.png"]))

    # Keep the established slot IDs. Draw backgrounds below their animated fills.
    assert len(widgets)==45 and all(f"a/{a:03d}.png" not in assets for a in (249,250,251))
    with zipfile.ZipFile(NBTHEME_SRC) as zf:
        src=Image.open(io.BytesIO(zf.read("bg/base.jpg"))).convert("RGB")
    top=Image.new("RGBA",(74,17))
    top.paste(src.crop((19,14,34,27)),(0,0))
    d=ImageDraw.Draw(top)
    d.rectangle((1,15,63,16),fill="#353D49")
    d.line((73,1,73,15),fill="#29313A")
    assets["a/249.png"]=_to_png(top)
    w_im = Image.new("RGBA", (18 * 4, 16 * 4), (0, 0, 0, 0))
    ImageDraw.Draw(w_im).text((3 * 4, 10 * 4), "W", fill=(148, 162, 182, 255), font=_f_hr(40), anchor="lm")
    power=Image.new("RGBA",(94,28))
    ImageDraw.Draw(power).rectangle((0,0,82,2),fill="#353D49")
    power.alpha_composite(w_im.resize((18,16),Image.Resampling.LANCZOS),(76,12))
    assets["a/251.png"]=_to_png(power)
    assets["a/250.png"]=_to_png(Image.new("RGBA",(83,3),"#353D49"))
    colon=Image.new("RGBA",(2,6))
    for y in (0,4): ImageDraw.Draw(colon).rectangle((0,y,1,y+1),fill="#EDF3FA")
    assets["a/034.png"]=_to_png(colon)
    widgets[42]=dict(type="icon",name="Clock colon",prop="hour",x=438,y=19,asset_base=34)
    new_rules[:]=[r for r in new_rules if r["widget"]!=42]
    for i,x,y,aid in [(12,32,130,250),(9,361,130,251),(15,13,13,249)]:
        assert widgets[i]["type"]=="bar"
        for rule in new_rules:
            if rule["widget"]==i:rule["widget"]=len(widgets)
        widgets.append(widgets[i])
        widgets[i]=dict(type="icon",name=f"Track {i}",prop="park",x=x,y=y,asset_base=aid)
    assets["a/252.png"] = _make_gear_circle("H", (69,226,163))
    assets["a/253.png"] = _make_mode_badge("驻坡", (69,226,163))
    for i,asset in [(7,252),(36,253)]:
        new_rules.append(dict(widget=i,prop="gear",op="==",threshold=9,action="set_asset",param=asset))
    manifest["rules"] = new_rules
    manifest["boot_animation"] = {"fps": 20, "frame_count": 36}
    manifest["free_speed_layout"] = True
    manifest["smooth_telemetry"] = True
    manifest["keep_stock_safety_bar"] = False
    manifest["shift_pause_anim"] = False

    # Immutable RV32 LVGL I8 descriptors. Payload pointers relocated after CRC validation.
    import struct, zlib
    headers, pixels = bytearray(), bytearray()
    for n in (7,8,9,10,191):
        img = Image.open(io.BytesIO(assets[f'a/{n:03d}.png'])).convert('RGBA')
        w,h = img.size
        assert (w,h) == ((124,76) if n==191 else (144,100))
        rgb = 0 if n==191 else 0xffd334
        assert all((r<<16|g<<8|b)==rgb for r,g,b,a in img.get_flattened_data())
        size = 1024+w*h
        headers.extend(struct.pack('<I4HIII',0x0A19,w,h,w,0,size,120+len(pixels),0))
        for i in range(256):
            pixels.extend(struct.pack('<I',rgb | (i<<24)))
        pixels.extend(img.getchannel('A').tobytes())
    assets['dots.i8'] = bytes(headers+pixels)
    assert zlib.crc32(assets["dots.i8"]) == 0x1d3e8332
    return theme_compiler.compile_active_rfs(manifest, assets)


def install_mios_rfs() -> bytes:
    """Entry point invoked by build_os3_v115.py to embed skin/asuka_os/mios.rfs."""
    return build_mios_rfs()


if __name__ == "__main__":
    blob = build_mios_rfs()
    print(f"Built MiOS 4.3\" Scheme C built-in ROMFS: {len(blob):,} bytes")
