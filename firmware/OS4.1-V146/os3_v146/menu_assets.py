# Offline 4x-supersampled icon/typography rasterization for OS3.9.5 (480x272)
# All Liquid Glass surfaces (sidebar, droplet pills, 4 widgets, floating menu) are rendered
# in REAL TIME via LVGL native translucent vector styles + dynamic speed/gear optical refraction.
from PIL import Image, ImageDraw, ImageFont
from io import BytesIO
from pathlib import Path
import math

def _load_official_carplay_icon():
    src = Path(__file__).resolve().parent / "ic_carplay.png"
    im = Image.open(src).convert("RGBA")
    bbox = im.getbbox()
    if bbox:
        im = im.crop(bbox)
    return im

def assets():
    out = {}
    def emit_name(name, im):
        b = BytesIO()
        im.save(b, "PNG", optimize=True)
        out["skin/asuka_os/" + name] = b.getvalue()

    def emit(i, im):
        emit_name("m%02d.png" % i, im)

    def font(sz): return ImageFont.truetype("C:/Windows/Fonts/HarmonyOS_Sans_SC_Regular.ttf", sz)
    def font_b(sz): return ImageFont.truetype("C:/Windows/Fonts/HarmonyOS_Sans_SC_Bold.ttf", sz)

    def draw_cat_icon_4x(j, fg, fill_soft):
        S = 80
        im = Image.new("RGBA", (S, S), (0, 0, 0, 0))
        dr = ImageDraw.Draw(im)
        if j == 0:
            dr.rounded_rectangle((10, 14, 70, 56), 10, fill=fill_soft, outline=fg, width=6)
            dr.line([(24, 68), (56, 68)], fill=fg, width=6)
            dr.line([(40, 56), (40, 68)], fill=fg, width=6)
            dr.line([(22, 40), (34, 30), (46, 38), (58, 24)], fill=fg, width=5)
        elif j == 1:
            dr.rounded_rectangle((10, 14, 70, 64), 10, fill=fill_soft, outline=fg, width=6)
            dr.polygon([(14, 56), (32, 34), (48, 48), (58, 38), (66, 56)], fill=(fg[0], fg[1], fg[2], 110))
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
        return im.resize((16, 16), Image.Resampling.LANCZOS)

    # Separate 4x-supersampled 16x16 category icons for MiOS pure-black expanding/collapsing rail & header
    mi_blue = (41, 121, 255)
    for j in range(5):
        emit_name(f"c_ico{j}.png", draw_cat_icon_4x(j, (132, 144, 162, 220), (132, 144, 162, 24)))
        emit_name(f"c_ica{j}.png", draw_cat_icon_4x(j, (255, 255, 255, 255), (mi_blue[0], mi_blue[1], mi_blue[2], 82)))
        emit_name(f"c_ich{j}.png", draw_cat_icon_4x(j, (74, 158, 255, 255), (mi_blue[0], mi_blue[1], mi_blue[2], 60)))

    # Minimal MiOS bottom key hint bar (m42.png, 468x22) matching MiOS Home y=242 1px hairline
    bot = Image.new("RGBA", (468 * 2, 22 * 2), (0, 0, 0, 0))
    bd = ImageDraw.Draw(bot)
    bd.line([(4, 2), (468 * 2 - 4, 2)], fill=(38, 44, 54, 255), width=2)
    f_key = font_b(19)
    f_dsc = font(19)
    for hx, key, desc in [(92, "▲▼", "选择"), (378, "中键", "确认 / 展开"), (716, "长按", "返回")]:
        bd.text((hx, 24), key, fill=(232, 238, 246, 245), font=f_key, anchor="lm")
        kw = int(f_key.getlength(key))
        bd.text((hx + kw + 10, 24), desc, fill=(134, 146, 164, 235), font=f_dsc, anchor="lm")
    bd.ellipse((326, 21, 332, 27), fill=(62, 72, 88, 220))
    bd.ellipse((664, 21, 670, 27), fill=(62, 72, 88, 220))
    emit_name("m42.png", bot.resize((468, 22), Image.Resampling.LANCZOS))

    labels = [
        "仪表显示", "主题管理", "投屏雷达", "按键系统", "车辆控制", "快捷菜单",
        "按键映射", "确认恢复默认？", "屏幕亮度 · 实验", "TCS 状态标识", "开机动画",
        "叠加换挡动画", "叠加加速隧道", "叠加电压标识", "叠加边缘光效", "仪表日志",
        "按键映射", "跟随车辆", "40%", "60%", "80%", "100%", "显示", "隐藏", "跟随主题",
        "内置", "关闭", "自定义 A", "自定义 B", "自定义 C", "当前", "选择", "允许手机读取",
        "恢复默认", "系统设置", "设置", "行车锁定", "星环", "上传至 A", "上传至 B", "上传至 C"
    ]
    # 42 is the fixed key hint strip.
    labels += ["", "GE2D 加速", "待自检", "已回退", "已就绪", "关闭", "开启", "雷达界面显示", "正在播放"]
    for i, t in enumerate(labels, 1):
        if i == 42: continue
        f2 = font_b(25) if i <= 5 else (font_b(26) if i in (35, 36) else font(27))
        pad = 4
        w2 = pad + int(f2.getlength(t)) + 10
        im = Image.new("RGBA", (w2, 56), (0, 0, 0, 0))
        dr = ImageDraw.Draw(im)
        if i in (31, 33, 46, 48):
            col = "#4da3ff"
        elif i in (8, 37, 45):
            col = "#fbbf24"
        elif i in (35, 36):
            col = "#f4f7fc"
        elif i in (27, 44, 47):
            col = "#7e8a9e"
        else:
            col = "#edf2fa"
        dr.text((pad, 28), t, col, f2, anchor="lm")
        im_out = im.resize((w2 // 2, 28), Image.Resampling.LANCZOS)
        emit(i, im_out)

    # m57.png: Built-in MiOS Light Field wallpaper label ("米系光域")
    f_mios = font_b(27)
    w_m = 4 + int(f_mios.getlength("米系光域")) + 10
    im_m = Image.new("RGBA", (w_m, 56), (0, 0, 0, 0))
    ImageDraw.Draw(im_m).text((4, 28), "米系光域", "#58b0ff", f_mios, anchor="lm")
    emit(57, im_m.resize((w_m // 2, 28), Image.Resampling.LANCZOS))

    # V126: Settings Dynamic CMA Memory Reclamation labels (m82..m87)
    for mid, txt, col in [
        (82, "内存扩容", "#edf2fa"),
        (83, "开启", "#4da3ff"),
        (84, "已开启", "#4da3ff"),
        (85, "待静止", "#fbbf24"),
        (86, "已开启", "#4da3ff"),
        (87, "未生效", "#fbbf24"),
    ]:
        f_p = font(27)
        wp = 4 + int(f_p.getlength(txt)) + 10
        imp = Image.new("RGBA", (wp, 56), (0, 0, 0, 0))
        ImageDraw.Draw(imp).text((4, 28), txt, col, f_p, anchor="lm")
        emit(mid, imp.resize((wp // 2, 28), Image.Resampling.LANCZOS))

    # V112: Unify legacy settings labels (v_item*, v_val*, v_page*, v_gear*, v_key*, v_act*, ring_val)
    # to the exact same crisp 2x-supersampled MiOS HyperOS typography and pure-black OLED color hierarchy.
    def emit_mios_text(fname, text, col="#edf2fa", bold=False):
        f2 = font_b(27) if bold else font(27)
        pad = 4
        w2 = pad + int(f2.getlength(text)) + 10
        im = Image.new("RGBA", (w2, 56), (0, 0, 0, 0))
        ImageDraw.Draw(im).text((pad, 28), text, col, f2, anchor="lm")
        emit_name(fname, im.resize((w2 // 2, 28), Image.Resampling.LANCZOS))

    v_items = [
        "TCS 牵引力", "ABS 防抱死", "能量回收", "坐垫感应", "边撑感应", "坡道驻车",
        "自动关机", "声浪开关", "声浪强度", "驾驶模式", "超速提醒", "低电量提醒",
        "主页壁纸", "过渡动画", "自动进入", "断线返回", "显示量程", "扫描动效",
        "手机蓝牙", "投屏信号", "雷达数据", "启动页面", "恢复全部",
    ]
    for i, t in enumerate(v_items):
        emit_mios_text(f"v_item{i}.png", t, "#edf2fa")

    v_vals = {
        0: ("关闭", "#7e8a9e"), 1: ("开启", "#4da3ff"), 4: ("纯黑", "#d6e1f0"),
        5: ("舒缓", "#d6e1f0"), 6: ("快速", "#4da3ff"), 7: ("已连接", "#4da3ff"),
        8: ("未连接", "#7e8a9e"), 9: ("在线", "#4da3ff"), 10: ("离线", "#7e8a9e"),
        11: ("确认恢复", "#fbbf24"), 12: ("已恢复", "#4da3ff"), 13: ("只读", "#7e8a9e"),
        14: ("30 km/h", "#d6e1f0"), 15: ("45 km/h", "#d6e1f0"), 16: ("60 km/h", "#d6e1f0"),
        17: ("10%", "#d6e1f0"), 18: ("20%", "#d6e1f0"), 19: ("30%", "#d6e1f0"),
        20: ("25 m", "#d6e1f0"), 21: ("40 m", "#d6e1f0"), 22: ("弱", "#d6e1f0"),
        23: ("强", "#4da3ff"), 24: ("暂不支持", "#7e8a9e"), 25: ("未知", "#7e8a9e"),
        26: ("低", "#d6e1f0"), 27: ("中", "#d6e1f0"), 28: ("高", "#4da3ff"),
        29: ("车端同步", "#4da3ff"),
    }
    for i, (t, col) in v_vals.items():
        emit_mios_text(f"v_val{i}.png", t, col)

    for i, t in enumerate(["驾驶主页", "CarPlay", "后方雷达", "车辆信息", "系统设置"]):
        emit_mios_text(f"v_page{i}.png", t, "#d6e1f0")
    for i, t in enumerate(["ECO", "ASSIST", "X1", "X2", "DRIVE", "SPORT", "--"]):
        emit_mios_text(f"v_gear{i}.png", t, "#7e8a9e" if i == 6 else "#d6e1f0")
    for i, t in enumerate(["上键短按", "下键短按", "中键短按", "上键长按", "下键长按", "上键双击", "下键双击", "右后短按", "右后长按", "恢复默认"]):
        emit_mios_text(f"v_key{i}.png", t, "#edf2fa")
    for i, t in enumerate(["上一页", "下一页", "快捷菜单", "驾驶主页", "CarPlay", "后方雷达", "车辆信息", "系统设置", "切换壁纸", "切换量程", "不执行"]):
        emit_mios_text(f"v_act{i}.png", t, "#7e8a9e" if i == 10 else "#d6e1f0")
    emit_mios_text("ring_val.png", "居中星环", "#d6e1f0")

    official_cp = _load_official_carplay_icon()

    def draw_carplay_emblem_20(active):
        # 8x supersampled (160x160 -> 20x20) standard Apple CarPlay glyph matching ic_carplay.png proportions:
        # symmetrical open-right circular C-arc (38..322 deg) with round caps + green rounded play triangle.
        S = 160
        im = Image.new("RGBA", (S, S), (0, 0, 0, 0))
        dr = ImageDraw.Draw(im)
        fg = (255, 255, 255, 255) if active else (204, 216, 232, 215)
        tri_col = (24, 236, 102, 255) if active else (22, 224, 96, 255)
        cx, cy = 79.0, 80.0
        R, sw = 64.0, 15.0
        r_mid = R - sw * 0.5
        hr = sw * 0.5
        for k in range(121):
            rad = math.radians(38.0 + (322.0 - 38.0) * k / 120.0)
            px = cx + math.cos(rad) * r_mid
            py = cy + math.sin(rad) * r_mid
            dr.ellipse((px - hr, py - hr, px + hr, py + hr), fill=fg)
        x_left = cx - 0.17 * R
        x_right = cx + 0.46 * R
        half_h = 0.36 * R
        p0, p1, p2 = (x_left, cy - half_h), (x_right, cy), (x_left, cy + half_h)
        vr = 0.085 * R
        gcx = (p0[0] + p1[0] + p2[0]) / 3.0
        gcy = (p0[1] + p1[1] + p2[1]) / 3.0
        def inset(p):
            dx, dy = p[0] - gcx, p[1] - gcy
            d = math.hypot(dx, dy)
            return (p[0] - dx / d * vr * 1.45, p[1] - dy / d * vr * 1.45)
        q0, q1, q2 = inset(p0), inset(p1), inset(p2)
        dr.polygon([q0, q1, q2], fill=tri_col)
        for qa, qb in ((q0, q1), (q1, q2), (q2, q0)):
            for t in range(41):
                u = t / 40.0
                px = qa[0] + (qb[0] - qa[0]) * u
                py = qa[1] + (qb[1] - qa[1]) * u
                dr.ellipse((px - vr, py - vr, px + vr, py + vr), fill=tri_col)
        return im.resize((20, 20), Image.Resampling.LANCZOS)

    # Crisp 4x Supersampled Glass Sidebar Icons (20x20)
    def draw_sb_icon(j, active):
        S = 88
        im = Image.new("RGBA", (S, S), (0, 0, 0, 0))
        dr = ImageDraw.Draw(im)
        if active:
            fg = (255, 255, 255, 255)
            fill_soft = (232, 244, 255, 72)
        else:
            fg = (204, 216, 232, 205)
            fill_soft = (204, 216, 232, 26)
        accent = [(255,182,72), (0,217,73), (61,204,255), (52,211,153), (167,139,250), (255,122,72)][j] + (255,)
        if j == 0:
            dr.polygon([(44, 14), (74, 40), (66, 40), (66, 72), (22, 72), (22, 40), (14, 40)], fill=fill_soft)
            dr.line([(12, 42), (44, 14), (76, 42)], fill=fg, width=7, joint="curve")
            dr.rounded_rectangle((22, 38, 66, 74), 8, outline=fg, width=6)
            dr.rectangle((22, 30, 66, 44), fill=(0, 0, 0, 0))
            dr.line([(12, 42), (44, 14), (76, 42)], fill=fg, width=7, joint="curve")
            dr.rounded_rectangle((36, 52, 52, 74), 6, fill=accent)
        elif j == 1:
            return draw_carplay_emblem_20(active)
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
                dr.ellipse((kx - 10, y - 10, kx + 10, y + 10), fill=accent)
                dr.ellipse((kx - 4, y - 4, kx + 4, y + 4), fill=(26, 34, 46, 255))
        elif j == 5:
            # 4x supersampled vinyl / music icon for standalone Music page
            dr.ellipse((10, 10, 78, 78), fill=fill_soft, outline=fg, width=6)
            dr.arc((22, 22, 66, 66), 20, 110, fill=(fg[0], fg[1], fg[2], 150), width=4)
            dr.arc((22, 22, 66, 66), 200, 290, fill=(fg[0], fg[1], fg[2], 150), width=4)
            dr.ellipse((32, 32, 56, 56), fill=accent)
            dr.ellipse((40, 40, 48, 48), fill=(18, 24, 34, 255))
        return im.resize((20, 20), Image.Resampling.LANCZOS)

    for j in range(6):
        emit_name(f"r_ico{j}.png", draw_sb_icon(j, False))
        emit_name(f"r_ica{j}.png", draw_sb_icon(j, True))

    # Left-aligned compact sidebar titles (104x24)
    sb_titles = ["星环首页", "CarPlay", "后方雷达", "本次骑行", "系统设置", "正在播放"]
    f26 = font(26)
    for j, t in enumerate(sb_titles):
        im = Image.new("RGBA", (208, 48), (0, 0, 0, 0))
        dr = ImageDraw.Draw(im)
        dr.text((4, 24), t, "#f2f7ff", f26, anchor="lm")
        emit_name(f"r_txt{j}.png", im.resize((104, 24), Image.Resampling.LANCZOS))

    # One cached image per shortcut. No new LVGL objects or live frame captures.
    # Illustrations are static page identifiers, never vehicle data.
    for j, title in enumerate(sb_titles):
        fg = ["#ffbd5a","#52eda1","#4dd9ff","#ff9658","#bd9dff","#ff78a5"][j]
        rgb = tuple(bytes.fromhex(fg[1:]))
        row = Image.new("RGBA",(268,28))
        row.alpha_composite(draw_sb_icon(j, True),(2,4))
        typ = Image.new("RGBA",(288,84))
        ImageDraw.Draw(typ).text((2,40),title,"#f3f7ff",font_b(45),anchor="lm")
        row.alpha_composite(typ.resize((96,28),Image.Resampling.LANCZOS),(31,0))
        a = Image.new("RGBA",(288,96))
        pen = ImageDraw.Draw(a)
        def box(x,y,w,h,r,c):
            pen.rounded_rectangle((x*4,y*4,(x+w)*4-1,(y+h)*4-1),4*r,fill=c)
        def line(pts,c,w=1):
            pen.line([(x*4,y*4) for x,y in pts],fill=c,width=4*w,joint="curve")
        def disc(x,y,r,c):
            pen.ellipse(((x-r)*4,(y-r)*4,(x+r)*4,(y+r)*4),fill=c)
        soft=rgb+(100,)
        white="#e4efff"
        dark="#111b2e"
        for x in range(72):
            pen.line((x*4,0,x*4,95),fill=rgb+(int(52*x/72),),width=4)
        if j==1:
            # Miniature dashboard with a route, app stack and playback tile.
            for k,c in enumerate((fg,white,"#ffaa68")):box(12,3+7*k,5,5,1,c)
            box(20,2,29,20,4,"#244858")
            line([(22,7),(33,12),(41,4),(47,4)],"#507486",2)
            line([(27,21),(31,13),(41,13),(45,6)],fg,2)
            disc(41,13,2,white)
            box(51,2,17,20,4,"#196253")
            pen.polygon([(228,31),(228,65),(256,48)],fill=white)
        elif j==0:
            pen.arc((65,4,169,108),148,392,fill=fg,width=7)
            pen.arc((81,20,153,92),176,286,fill=white,width=4)
            line([(29,15),(35,9)],white,2);disc(29,15,2,fg)
            for y in (4,14):
                box(46,y,21,7,2,soft);box(49,y+2,10,2,1,white)
        elif j==2:
            for r in (6,11,16):
                pen.arc(((40-r)*4,(20-r)*4,(40+r)*4,(20+r)*4),180,360,fill=soft,width=4)
            line([(40,20),(48,6)],fg,2);disc(31,12,2,white);disc(40,20,2,fg)
        elif j==3:
            for k,h in enumerate([5,8,7,13,10,15,18,12,16,9,13,19]):
                box(10+k*5,22-h,3,h,1,soft if k<6 else fg)
            line([(11,12),(25,6),(34,9),(44,3),(53,8),(66,3)],white)
        elif j==4:
            for k in range(3):
                y=2+7*k
                box(16,y,5,5,1,fg if k==0 else soft)
                box(24,y+1,13+k*3,2,1,white if k==0 else soft)
                box(51,y,14,6,3,fg if k!=1 else "#516077");disc(54 if k==1 else 62,y+3,2,white)
        else:
            disc(29,12,11,dark);disc(29,12,8,soft);disc(29,12,6,dark);disc(29,12,3,fg)
            box(8,3,18,18,3,"#a34075")
            line([(11,16),(17,10),(23,14)],fg,2);disc(20,7,2,"#ffca87")
            for k,h in enumerate([5,10,16,8,13,18,9,4]):box(44+3*k,12-h/2,2,h,1,fg)
        row.alpha_composite(a.resize((72,24),Image.Resampling.LANCZOS),(194,2))
        emit(51+j,row)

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

    # --- V102 (OS3.9.70) N1 Liquid Glass Now Playing Assets ---
    # 1) r_mhalo.png (168x168): soft dual-tone ambient cover halo (warm amber + subtle indigo)
    mh = Image.new("RGBA", (168, 168), (0, 0, 0, 0))
    mpx = mh.load()
    for y in range(168):
        for x in range(168):
            dx = (x - 84.0) / 84.0
            dy = (y - 84.0) / 84.0
            r2 = dx * dx + dy * dy
            if r2 < 1.0:
                fall = (1.0 - math.sqrt(r2)) ** 1.85
                t_mix = max(0.0, min(1.0, (x + y) / 336.0))
                rr = int(255 * (1.0 - 0.55 * t_mix))
                gg = int(122 * (1.0 - 0.15 * t_mix) + 130 * 0.25 * t_mix)
                bb = int(72 + 174 * t_mix)
                a = int(165 * fall)
                if a > 0:
                    mpx[x, y] = (rr, gg, bb, a)
    emit_name("r_mhalo.png", mh)

    # 2) r_cov_lg.png (84x84): 4x supersampled prominent default album cover with 1px optical rim
    S = 336
    clg = Image.new("RGBA", (S, S), (0, 0, 0, 0))
    cg = Image.new("RGBA", (S, S), (0, 0, 0, 0))
    cgd = ImageDraw.Draw(cg)
    for y in range(S):
        t = y / float(S - 1)
        if t < 0.55:
            u = t / 0.55
            col = (int(27 + 228 * u), int(31 + 91 * u), int(59 + 13 * u), 255)
        else:
            u = (t - 0.55) / 0.45
            col = (int(255 - 196 * u), int(122 + 8 * u), int(72 + 174 * u), 255)
        cgd.line([(0, y), (S - 1, y)], fill=col)
    cgd.ellipse((172, 56, 286, 170), fill=(255, 236, 214, 240))
    cgd.polygon([(0, 224), (88, 176), (176, 224), (260, 242), (336, 198), (336, 336), (0, 336)], fill=(24, 30, 48, 255))
    cgd.polygon([(0, 268), (116, 212), (220, 266), (336, 236), (336, 336), (0, 336)], fill=(15, 20, 34, 255))
    cmask = Image.new("L", (S, S), 0)
    ImageDraw.Draw(cmask).rounded_rectangle((0, 0, S - 1, S - 1), 56, fill=255)
    clg.paste(cg, (0, 0), cmask)
    ImageDraw.Draw(clg).rounded_rectangle((2, 2, S - 3, S - 3), 54, outline=(255, 255, 255, 76), width=4)
    emit_name("r_cov_lg.png", clg.resize((84, 84), Image.Resampling.LANCZOS))

    # --- V106 (OS3.9.74) Official Apple CarPlay Standby (v_cp29.jpg, 480x272, YUV 4:2:0) ---
    cp4 = Image.new("RGBA", (480 * 2, 272 * 2), (0, 0, 0, 255))
    # Soft emerald ambient halo behind the official 88x88 Apple CarPlay icon (1x: 196..284, 58..146)
    glow = Image.new("RGBA", (320, 320), (0, 0, 0, 0))
    gpx = glow.load()
    for gy in range(320):
        dy = (gy - 160.0) / 160.0
        for gx in range(320):
            dx = (gx - 160.0) / 160.0
            r2 = dx * dx + dy * dy
            if r2 < 1.0:
                a = int(42.0 * ((1.0 - math.sqrt(r2)) ** 2.2))
                if a > 0:
                    gpx[gx, gy] = (0, 217, 73, a)
    cp4.alpha_composite(glow, (480 - 160, 204 - 160))
    # Centered official Apple CarPlay squircle at 2x (392..568, 116..292) -> 1x (196..284, 58..146)
    cp_badge = official_cp.resize((176, 176), Image.Resampling.LANCZOS)
    cp4.alpha_composite(cp_badge, (392, 116))
    cpd = ImageDraw.Draw(cp4, "RGBA")
    f_cp_t = font(29)
    f_cp_s = font(22)
    f_cp_h = font(20)
    cpd.text((480, 356), "请打开 Ninebot_4.3 连接投屏", fill=(241, 245, 249, 255), font=f_cp_t, anchor="mm")
    cpd.text((480, 398), "CarPlay / CarLife  ·  自动监听无线投屏", fill=(138, 155, 176, 255), font=f_cp_s, anchor="mm")
    cpd.rounded_rectangle((232, 486, 728, 522), 18, fill=(14, 21, 34, 235), outline=(52, 70, 94, 150), width=2)
    cpd.text((480, 504), "长按中键返回首页   ·   双击打开菜单", fill=(168, 184, 204, 240), font=f_cp_h, anchor="mm")
    cp_out = cp4.convert("RGB").resize((480, 272), Image.Resampling.LANCZOS)
    cp_buf = BytesIO()
    cp_out.save(cp_buf, "JPEG", quality=92, subsampling=2, optimize=False, progressive=False)
    out["skin/asuka_os/v_cp29.jpg"] = cp_buf.getvalue()

    # --- V102 (OS3.9.70) Q2+Q4 Fused Quick Menu Assets (m60=Left Arc Rail, m61..m66=Right Stage Cards) ---
    # m60.png (148x224): 4x supersampled radial handlebar arc + precision ticks + 9-o'clock focus ring
    aw, ah = 148 * 4, 224 * 4
    arc_im = Image.new("RGBA", (aw, ah), (0, 0, 0, 0))
    ad = ImageDraw.Draw(arc_im)
    ox, oy, R = -54 * 4, 112 * 4, 172 * 4
    # Main luminous arc rail
    ad.arc((ox - R, oy - R, ox + R, oy + R), -40, 40, fill=(148, 168, 196, 78), width=6)
    for k in range(-12, 13):
        ang = k * 0.052
        r1 = R - (28 if k % 3 == 0 else 14)
        c_t = (186, 218, 255, 220) if k == 0 else (148, 168, 196, 86)
        w_t = 8 if k == 0 else 4
        ad.line([
            (ox + math.cos(ang) * r1, oy + math.sin(ang) * r1),
            (ox + math.cos(ang) * R, oy + math.sin(ang) * R),
        ], fill=c_t, width=w_t)
    # 9-o'clock glowing focus ring centered at (ox + R, oy) = (118*4, 112*4)
    fx, fy, fr = ox + R, oy, 23 * 4
    ad.ellipse((fx - fr - 10, fy - fr - 10, fx + fr + 10, fy + fr + 10), fill=(56, 189, 248, 28))
    ad.ellipse((fx - fr, fy - fr, fx + fr, fy + fr), fill=(16, 26, 42, 215), outline=(148, 206, 255, 225), width=6)
    emit(60, arc_im.resize((148, 224), Image.Resampling.LANCZOS))

    # m61..m66.png (272x146): V111 clean, uncluttered Quick Menu preview cards (icon + title + concise subtitle)
    q_specs = [
        (0, "仪表首页", "返回主仪表",        (226, 232, 240)),
        (1, "无线投屏", "CarPlay / CarLife", (34, 214, 114)),
        (2, "后方雷达", "盲区监测预警",      (61, 204, 255)),
        (3, "本次骑行", "能耗与均速",        (52, 211, 153)),
        (4, "系统设置", "显示 · 壁纸 · 车辆", (167, 139, 250)),
        (5, "正在播放", "蓝牙音乐同步",      (255, 122, 72)),
    ]
    f_q_tit = font(42)
    f_q_sub = font(24)
    for dest, title, sub, rgb in q_specs:
        W, H = 544, 292
        im = Image.new("RGBA", (W, H), (0, 0, 0, 0))
        dr = ImageDraw.Draw(im, "RGBA")
        # Soft centered accent highlight along inner top rim
        for x in range(36, W - 36):
            u = abs(x - W / 2.0) / (W / 2.0 - 36.0)
            a = int(155 * ((1.0 - u * u) ** 1.6))
            dr.line([(x, 0), (x, 3)], fill=rgb + (a,))

        # Left 66x66 hero icon (2x: 132x132 at 34..166, 72..204)
        if dest == 1:
            cp_hero = official_cp.resize((132, 132), Image.Resampling.LANCZOS)
            im.alpha_composite(cp_hero, (34, 72))
        elif dest == 5:
            dr.rounded_rectangle((34, 72, 166, 204), 30, fill=rgb + (32,), outline=rgb + (130,), width=3)
            cov_m = clg.resize((104, 104), Image.Resampling.LANCZOS)
            im.alpha_composite(cov_m, (48, 86))
        else:
            dr.rounded_rectangle((34, 72, 166, 204), 30, fill=rgb + (32,), outline=rgb + (130,), width=3)
            ico_big = draw_sb_icon(dest, True).resize((72, 72), Image.Resampling.LANCZOS)
            im.alpha_composite(ico_big, (64, 102))

        # Right clean title + 1 short subtitle + small accent bar
        dr.text((200, 112), title, fill=(248, 250, 252, 255), font=f_q_tit, anchor="lm")
        dr.text((200, 164), sub, fill=(154, 174, 198, 245), font=f_q_sub, anchor="lm")
        dr.rounded_rectangle((200, 192, 248, 198), 3, fill=rgb + (235,))
        emit(61 + dest, im.resize((272, 146), Image.Resampling.LANCZOS))

    # m67.png (136x26): concise confirm button label inside GE2D QUICK plate
    c_im = Image.new("RGBA", (136 * 2, 26 * 2), (0, 0, 0, 0))
    ImageDraw.Draw(c_im).text((136, 26), "进入  →", fill=(241, 246, 255, 245), font=font(24), anchor="mm")
    emit(67, c_im.resize((136, 26), Image.Resampling.LANCZOS))

    # m70..m75 (inactive) and m76..m81 (active) 20x20 icons for Q4 radial arc via menu_path()
    for j in range(6):
        emit(70 + j, draw_sb_icon(j, False))
        emit(76 + j, draw_sb_icon(j, True))

    # V118: MiOS Scheme C Dynamic Island bottom dock icons (md_a{d} 18x18 active, md_i{d} 16x16 dim)
    # and 2x-supersampled HarmonyOS Sans SC labels (md_t{d}, 60x16) indexed by dest (0,1,2,4,5).
    oem_dir = Path(__file__).resolve().parents[2] / "unpacked" / "skins" / "default" / "skin" / "image"
    md_oem = {
        0: oem_dir / "5fc3617418895ed5647464a3dd3504cc9cbd9eab.png",  # Home speedometer
        2: oem_dir / "7d3c73441f564e2ffe002a35bb6e323a5c8a4a22.png",  # Radar blind-spot
        4: oem_dir / "279dd1cb8db7ea1aefe12571347adf50e041a630.png",  # Settings 3-bar
        5: oem_dir / "7b109699c27eaabaa225efa94f4f7b7fc34ec268.png",  # Music note
    }
    md_labels = {
        0: "驾驶主页",
        1: "CarPlay",
        2: "后方雷达",
        4: "系统设置",
        5: "正在播放",
    }
    f_md = font_b(22)
    for d, text in md_labels.items():
        if d == 1:
            src_im = official_cp.copy()
        else:
            src_im = Image.open(md_oem[d]).convert("RGBA")
            bb = src_im.getbbox()
            if bb:
                src_im = src_im.crop(bb)
        # Active 18x18 full-color icon (boost Music to vibrant coral-orange circle while preserving OEM white note)
        act_im = src_im.resize((18, 18), Image.Resampling.LANCZOS)
        if d == 5:
            px = act_im.load()
            for yy in range(18):
                for xx in range(18):
                    rr, gg, bb_c, aa = px[xx, yy]
                    if aa > 0 and not (rr > 210 and gg > 210 and bb_c > 210):
                        # Blend muted lavender background to warm coral-orange (#FF7A48) keeping anti-aliased note white
                        w = max(0.0, min(1.0, (min(rr, gg, bb_c) - 135) / 85.0))
                        px[xx, yy] = (
                            int(255 * (1 - w) + rr * w),
                            int(122 * (1 - w) + gg * w),
                            int(72 * (1 - w) + bb_c * w),
                            aa,
                        )
        emit_name(f"md_a{d}.png", act_im)
        # Inactive 16x16 desaturated dim icon matching V117 MiOS dock palette
        dim_im = src_im.resize((16, 16), Image.Resampling.LANCZOS)
        gray = dim_im.convert("L").point(lambda p: min(160, int(p * 0.6 + 28)))
        dim_im = Image.merge("RGBA", (gray, gray, gray, dim_im.getchannel("A")))
        emit_name(f"md_i{d}.png", dim_im)
        # Crisp 2x-supersampled white label (60x16)
        lim = Image.new("RGBA", (120, 32), (0, 0, 0, 0))
        ImageDraw.Draw(lim).text((2, 16), text, fill=(244, 248, 255, 255), font=f_md, anchor="lm")
        emit_name(f"md_t{d}.png", lim.resize((60, 16), Image.Resampling.LANCZOS))

    return out
