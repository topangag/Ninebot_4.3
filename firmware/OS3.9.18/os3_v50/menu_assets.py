# Offline 4x-supersampled icon/typography rasterization for OS3.9.5 (480x272)
# All Liquid Glass surfaces (sidebar, droplet pills, 4 widgets, floating menu) are rendered
# in REAL TIME via LVGL native translucent vector styles + dynamic speed/gear optical refraction.
from PIL import Image, ImageDraw, ImageFont
from io import BytesIO

def assets():
    out = {}
    def emit_name(name, im):
        b = BytesIO()
        im.save(b, "PNG", optimize=True)
        out["skin/asuka_os/" + name] = b.getvalue()

    def emit(i, im):
        emit_name("m%02d.png" % i, im)

    def font(sz): return ImageFont.truetype("C:/Windows/Fonts/msyh.ttc", sz)
    def font_b(sz): return ImageFont.truetype("C:/Windows/Fonts/msyhbd.ttc", sz)

    def draw_cat_icon_4x(j):
        S = 80
        im = Image.new("RGBA", (S, S), (0, 0, 0, 0))
        dr = ImageDraw.Draw(im)
        fg = (242, 248, 255, 250)
        fill_soft = (224, 238, 255, 52)
        if j == 0:
            dr.rounded_rectangle((10, 14, 70, 56), 10, fill=fill_soft, outline=fg, width=6)
            dr.line([(24, 68), (56, 68)], fill=fg, width=6)
            dr.line([(40, 56), (40, 68)], fill=fg, width=6)
            dr.line([(22, 40), (34, 30), (46, 38), (58, 24)], fill=fg, width=5)
        elif j == 1:
            dr.rounded_rectangle((10, 14, 70, 64), 10, fill=fill_soft, outline=fg, width=6)
            dr.polygon([(14, 56), (32, 34), (48, 48), (58, 38), (66, 56)], fill=(242, 248, 255, 110))
            dr.ellipse((48, 22, 58, 32), fill=fg)
        elif j == 2:
            dr.polygon([(40, 12), (66, 64), (40, 50), (14, 64)], fill=fill_soft, outline=fg, width=6)
        elif j == 3:
            dr.rounded_rectangle((10, 18, 70, 60), 12, fill=fill_soft, outline=fg, width=6)
            dr.line([(20, 39), (36, 39)], fill=fg, width=5)
            dr.line([(28, 31), (28, 47)], fill=fg, width=5)
            dr.ellipse((48, 30, 56, 38), fill=fg)
            dr.ellipse((55, 42, 63, 50), fill=fg)
        elif j == 4:
            dr.rounded_rectangle((12, 32, 68, 60), 10, fill=fill_soft, outline=fg, width=6)
            dr.line([(18, 32), (28, 16), (52, 16), (62, 32)], fill=fg, width=6)
            dr.ellipse((20, 42, 30, 52), fill=fg)
            dr.ellipse((50, 42, 60, 52), fill=fg)
        return im.resize((20, 20), Image.Resampling.LANCZOS)

    # Bottom glass keycap hints for floating built-in menu (m42.png, 452x30)
    bot = Image.new("RGBA", (452 * 2, 30 * 2), (0, 0, 0, 0))
    bd = ImageDraw.Draw(bot)
    bd.line([(28, 2), (452 * 2 - 28, 2)], fill=(255, 255, 255, 38), width=2)
    f_key = font(20)
    f_dsc = font(22)
    for hx, key, desc in [(36, "▲▼", "选择"), (360, "中键", "确认"), (688, "长按", "返回")]:
        kw = 62 if len(key) == 2 else 70
        bd.rounded_rectangle((hx, 14, hx + kw, 44), 8, fill=(255, 255, 255, 28), outline=(255, 255, 255, 76), width=2)
        bd.text((hx + kw // 2, 29), key, fill=(228, 238, 250, 240), font=f_key, anchor="mm")
        bd.text((hx + kw + 14, 29), desc, fill=(182, 196, 214, 230), font=f_dsc, anchor="lm")
    emit_name("m42.png", bot.resize((452, 30), Image.Resampling.LANCZOS))

    labels = [
        "显示与动效", "壁纸与开机", "投屏与雷达", "按键与系统", "车辆设置", "快捷菜单",
        "按键映射", "确认恢复默认？", "屏幕亮度 · 实验", "TCS 状态标识", "开机动画",
        "叠加换挡动画", "叠加加速隧道", "叠加电压标识", "叠加边缘光效", "仪表日志",
        "按键映射", "跟随车辆", "40%", "60%", "80%", "100%", "显示", "隐藏", "跟随主题",
        "内置", "关闭", "自定义 A", "自定义 B", "自定义 C", "当前", "选择", "允许手机读取",
        "恢复默认", "选择分类", "设置", "锁定", "星环", "上传至 A", "上传至 B", "上传至 C"
    ]
    # 42 is the fixed key hint strip.
    labels += ["", "GE2D 加速", "待自检", "已回退", "已就绪", "关闭", "开启"]
    for i, t in enumerate(labels, 1):
        if i == 42: continue
        f2 = font(30)
        pad = 60 if i <= 5 else 4
        w2 = pad + int(f2.getlength(t)) + 12
        im = Image.new("RGBA", (w2, 60), (0, 0, 0, 0))
        dr = ImageDraw.Draw(im)
        col = "#96f2ff" if i in (31, 33) else "#f2f7ff"
        dr.text((pad, 30), t, col, f2, anchor="lm")
        im_out = im.resize((w2 // 2, 30), Image.Resampling.LANCZOS)
        if i <= 5:
            im_out.alpha_composite(draw_cat_icon_4x(i - 1), (4, 5))
        emit(i, im_out)

    # Crisp 4x Supersampled Glass Sidebar Icons (20x20)
    def draw_sb_icon(j, active):
        S = 88
        im = Image.new("RGBA", (S, S), (0, 0, 0, 0))
        dr = ImageDraw.Draw(im)
        if active:
            fg = (255, 255, 255, 255)
            fill_soft = (232, 244, 255, 72)
            accent = (255, 255, 255, 255)
        else:
            fg = (204, 216, 232, 205)
            fill_soft = (204, 216, 232, 26)
            accent = (220, 232, 245, 215)
        if j == 0:
            dr.polygon([(44, 14), (74, 40), (66, 40), (66, 72), (22, 72), (22, 40), (14, 40)], fill=fill_soft)
            dr.line([(12, 42), (44, 14), (76, 42)], fill=fg, width=7, joint="curve")
            dr.rounded_rectangle((22, 38, 66, 74), 8, outline=fg, width=6)
            dr.rectangle((22, 30, 66, 44), fill=(0, 0, 0, 0))
            dr.line([(12, 42), (44, 14), (76, 42)], fill=fg, width=7, joint="curve")
            dr.rounded_rectangle((36, 52, 52, 74), 6, fill=fg)
        elif j == 1:
            dr.rounded_rectangle((8, 16, 80, 72), 14, fill=fill_soft, outline=fg, width=6)
            dr.rounded_rectangle((15, 24, 25, 64), 4, fill=fg)
            dr.polygon([(40, 30), (40, 58), (66, 44)], fill=accent)
        elif j == 2:
            c_out = (fg[0], fg[1], fg[2], 125)
            c_mid = (fg[0], fg[1], fg[2], 195)
            for box, col, w in [((6, 6, 82, 82), c_out, 6), ((18, 18, 70, 70), c_mid, 6), ((30, 30, 58, 58), fg, 6)]:
                dr.arc(box, 138, 222, fill=col, width=w)
                dr.arc(box, 318, 42, fill=col, width=w)
            dr.ellipse((36, 36, 52, 52), fill=accent)
        elif j == 3:
            dr.line([(10, 74), (78, 74)], fill=(fg[0], fg[1], fg[2], 130), width=4)
            dr.rounded_rectangle((14, 46, 29, 72), 6, fill=fg)
            dr.rounded_rectangle((36, 20, 51, 72), 6, fill=accent)
            dr.rounded_rectangle((58, 34, 73, 72), 6, fill=fg)
        elif j == 4:
            for y, kx in [(22, 30), (44, 58), (66, 38)]:
                dr.line([(12, y), (76, y)], fill=(fg[0], fg[1], fg[2], 160), width=6)
                dr.ellipse((kx - 10, y - 10, kx + 10, y + 10), fill=accent, outline=fg, width=3)
                dr.ellipse((kx - 4, y - 4, kx + 4, y + 4), fill=(26, 34, 46, 255))
        return im.resize((20, 20), Image.Resampling.LANCZOS)

    for j in range(5):
        emit_name(f"r_ico{j}.png", draw_sb_icon(j, False))
        emit_name(f"r_ica{j}.png", draw_sb_icon(j, True))

    # Left-aligned compact sidebar titles (104x24)
    sb_titles = ["星环首页", "CarPlay", "后方雷达", "本次骑行", "系统设置"]
    f26 = font(26)
    for j, t in enumerate(sb_titles):
        im = Image.new("RGBA", (208, 48), (0, 0, 0, 0))
        dr = ImageDraw.Draw(im)
        dr.text((4, 24), t, "#f2f7ff", f26, anchor="lm")
        emit_name(f"r_txt{j}.png", im.resize((104, 24), Image.Resampling.LANCZOS))

    # Bigger 42x42 Nav direction icons (4x supersampled)
    for d_id in range(1, 10):
        im = Image.new("RGBA", (168, 168), (0, 0, 0, 0))
        dr = ImageDraw.Draw(im)
        c = "#94ffe2"
        if d_id == 1:
            dr.line([(84, 146), (84, 42)], c, 22)
            dr.polygon([(84, 14), (44, 64), (124, 64)], fill=c)
        elif d_id == 2:
            dr.line([(120, 146), (120, 66), (52, 66)], c, 22, joint="curve")
            dr.polygon([(16, 66), (66, 26), (66, 106)], fill=c)
        elif d_id == 3:
            dr.line([(48, 146), (48, 66), (116, 66)], c, 22, joint="curve")
            dr.polygon([(152, 66), (102, 26), (102, 106)], fill=c)
        elif d_id == 4:
            dr.line([(120, 146), (120, 64)], c, 20)
            dr.arc((48, 26, 120, 98), 180, 360, c, 20)
            dr.line([(48, 64), (48, 108)], c, 20)
            dr.polygon([(48, 140), (18, 94), (78, 94)], fill=c)
        elif d_id == 5:
            dr.ellipse((42, 22, 126, 106), outline=c, width=16)
            dr.polygon([(52, 90), (116, 90), (84, 150)], fill=c)
        elif d_id == 6:
            dr.line([(110, 146), (110, 94), (54, 42)], c, 22, joint="curve")
            dr.polygon([(26, 22), (82, 30), (42, 76)], fill=c)
        elif d_id == 7:
            dr.line([(58, 146), (58, 94), (114, 42)], c, 22, joint="curve")
            dr.polygon([(142, 22), (86, 30), (126, 76)], fill=c)
        elif d_id == 8:
            dr.ellipse((38, 38, 130, 130), outline=c, width=16)
            dr.polygon([(84, 12), (58, 48), (110, 48)], fill=c)
        elif d_id == 9:
            dr.line([(56, 146), (56, 52)], c, 16)
            dr.line([(56, 98), (120, 46)], c, 22)
            dr.polygon([(142, 30), (90, 36), (124, 78)], fill=c)
        emit_name(f"r_nav{d_id}.png", im.resize((42, 42), Image.Resampling.LANCZOS))

    # Music note icon (16x16 rendered at 4x 64x64 -> LANCZOS)
    im = Image.new("RGBA", (64, 64), (0, 0, 0, 0))
    dr = ImageDraw.Draw(im)
    dr.line([(24, 48), (24, 14), (52, 8), (52, 40)], "#ffab88", 7)
    dr.ellipse((8, 40, 28, 56), fill="#ffab88")
    dr.ellipse((36, 32, 56, 48), fill="#ffab88")
    emit_name("r_mus.png", im.resize((16, 16), Image.Resampling.LANCZOS))

    # Protruding 51x51 rounded-7 default album cover
    cov = Image.new("RGBA", (51, 51), (0, 0, 0, 0))
    cg = Image.new("RGBA", (51, 51), (0, 0, 0, 0))
    cgd = ImageDraw.Draw(cg)
    for y in range(51):
        t = y / 50.0
        cgd.line([(0, y), (50, y)], fill=(int(54 + 165 * t), int(46 + 76 * t), int(88 - 24 * t), 255))
    cgd.ellipse((14, 13, 37, 36), fill=(255, 190, 128, 255))
    cgd.polygon([(0, 40), (17, 27), (34, 37), (51, 29), (51, 51), (0, 51)], fill=(32, 22, 36, 255))
    cmask = Image.new("L", (51, 51), 0)
    ImageDraw.Draw(cmask).rounded_rectangle((0, 0, 50, 50), 7, fill=255)
    cov.paste(cg, (0, 0), cmask)
    emit_name("r_cov_def.png", cov)

    # 4-frame animated equalizer (r_eqf0..r_eqf3, 24x14)
    eq_frames = [[5, 11, 8, 13, 6], [9, 6, 13, 7, 11], [12, 9, 6, 12, 8], [7, 13, 10, 5, 12]]
    for fi, hs in enumerate(eq_frames):
        eq = Image.new("RGBA", (24, 14), (0, 0, 0, 0))
        eqd = ImageDraw.Draw(eq)
        for i, h in enumerate(hs):
            eqd.rounded_rectangle((i * 5, 14 - h, i * 5 + 2, 14), 1, fill="#ffab88")
            eqd.rectangle((i * 5, 14 - h, i * 5 + 2, 14 - h + 1), fill="#ffe0cf")
        emit_name(f"r_eqf{fi}.png", eq)

    # Exact y=14.5 aligned READY pill (52x12 rendered at 4x 208x48 -> placed at y=9 -> covers y=9..20, center=14.5!)
    rdy = Image.new("RGBA", (208, 48), (0, 0, 0, 0))
    rd = ImageDraw.Draw(rdy)
    rd.rounded_rectangle((2, 2, 205, 45), 22, fill=(14, 48, 38, 215), outline=(88, 232, 174, 210), width=4)
    fb_rdy = ImageFont.truetype("C:/Windows/Fonts/bahnschrift.ttf", 28)
    rd.text((104, 25), "R E A D Y", "#94ffd0", fb_rdy, anchor="mm")
    emit_name("hud015.png", rdy.resize((52, 12), Image.Resampling.LANCZOS))

    # Crisp Plan 1 EVA Neon card headers & DIN units
    fb_u = ImageFont.truetype("C:/Windows/Fonts/bahnschrift.ttf", 22)
    for name, txt, col, dot_c, w in [
        ("r_tr_c1.png", "平均能耗", "#98ffea", "#00f0b5", 68),
        ("r_tr_c2.png", "平均速度", "#94d4ff", "#52bbff", 68),
    ]:
        im = Image.new("RGBA", (w * 2, 16 * 2), (0, 0, 0, 0))
        dr = ImageDraw.Draw(im)
        dr.ellipse((2, 10, 12, 20), fill=dot_c)
        dr.text((18, 16), txt, col, font_b(21), anchor="lm")
        emit_name(name, im.resize((w, 16), Image.Resampling.LANCZOS))

    for name, txt, col, w in [("r_tr_u1.png", "Wh/km", "#7d98a6", 42), ("r_tr_u2.png", "km/h", "#7d98a6", 32)]:
        im = Image.new("RGBA", (w * 2, 16 * 2), (0, 0, 0, 0))
        ImageDraw.Draw(im).text((w * 2 - 2, 16), txt, col, fb_u, anchor="rm")
        emit_name(name, im.resize((w, 16), Image.Resampling.LANCZOS))

    # 24px geometric DIN bold digits (Bahnschrift, 4x supersampled LANCZOS)
    f24b = ImageFont.truetype("C:/Windows/Fonts/bahnschrift.ttf", 98)
    for ch, nm, w in [(str(i), f"r_d{i}.png", 13) for i in range(10)] + [(".", "r_dd.png", 7), ("-", "r_dm.png", 10)]:
        im = Image.new("RGBA", (w * 4, 26 * 4), (0, 0, 0, 0))
        ImageDraw.Draw(im).text((w * 2, 14 * 4), ch, "#ffffff", f24b, anchor="mm")
        emit_name(nm, im.resize((w, 26), Image.Resampling.LANCZOS))
    for ch, nm, w in [("m", "r_um.png", 14), ("km", "r_uk.png", 22)]:
        im = Image.new("RGBA", (w * 2, 16 * 2), (0, 0, 0, 0))
        ImageDraw.Draw(im).text((2, 16), ch, "#c8fff0", ImageFont.truetype("C:/Windows/Fonts/bahnschrift.ttf", 24), anchor="lm")
        emit_name(nm, im.resize((w, 16), Image.Resampling.LANCZOS))

    f11 = font(11)
    im = Image.new("RGBA", (138, 18), (0, 0, 0, 0))
    dr = ImageDraw.Draw(im)
    dr.line([(4, 9), (40, 9)], "#2c3846", 1)
    dr.line([(98, 9), (134, 9)], "#2c3846", 1)
    dr.text((69, 9), "本次骑行", "#9aa6b4", f11, anchor="mm")
    emit_name("r_tr_div.png", im)

    # Continuous 256-level optical refraction overlays (driven in real time via verified AOS_STYLE_IMAGE_OPA):
    # r_glw0.png (48x196): Asuka warm-amber -> EVA crimson right-edge smooth optical falloff for left sidebar
    # r_glw1..3.png (44x68): Smooth elliptical left-edge optical hotspot for right widgets (slides vertically with speed!)
    import math
    def make_refract_mask(w, h, from_right, top_rgb, bot_rgb, v_pow=0.45, h_pow=2.25, peak_a=225.0):
        m = Image.new("RGBA", (w, h), (0, 0, 0, 0))
        px = m.load()
        for y in range(h):
            ny = y / float(max(1, h - 1))
            vy = math.sin(min(1.0, max(0.0, ny)) * math.pi) ** v_pow
            rr = int(top_rgb[0] + (bot_rgb[0] - top_rgb[0]) * ny)
            gg = int(top_rgb[1] + (bot_rgb[1] - top_rgb[1]) * ny)
            bb = int(top_rgb[2] + (bot_rgb[2] - top_rgb[2]) * ny)
            for x in range(w):
                u = (x / float(max(1, w - 1))) if from_right else (1.0 - x / float(max(1, w - 1)))
                a = int(peak_a * (u ** h_pow) * vy)
                if a > 0:
                    px[x, y] = (rr, gg, bb, a)
        return m

    emit_name("r_glw0.png", make_refract_mask(28, 172, True,  (255, 118, 52), (235, 36, 46), v_pow=1.15, h_pow=3.2, peak_a=135.0))
    emit_name("r_glw1.png", make_refract_mask(44, 68,  False, (226, 236, 250), (186, 210, 240), 1.35))
    emit_name("r_glw2.png", make_refract_mask(44, 68,  False, (255, 174, 52),  (245, 130, 26),  1.35))
    emit_name("r_glw3.png", make_refract_mask(44, 68,  False, (255, 56, 44),   (235, 24, 48),   1.35))
    return out
