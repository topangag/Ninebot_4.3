import sys, runpy, os
sys.path.append(sys.prefix + "/Lib/site-packages")
"""ASUKA-OS4-OS41 (v146) Fix mem-expand proj_live gate + real-vehicle page slide + CMA cache thrashing."""
import build_os2_v26 as pack
from build_os2_v26 import base, read_rom, OLD_V21_REAL

OUT_SUBDIR = os.environ.get("V146_OUT_SUBDIR", "asuka-os3-v146")
OUT = pack.OUT.parent / OUT_SUBDIR
SAFE_SLOT_BIN = OUT / 'Asuka-OS4-OS41-V146-SAFE-SLOT.bin'
STOCK_OS_ONLY_BIN = OUT / pack.STOCK_OS_ONLY_BIN.name

def recolor_arc_png(raw_png, alpha_boost=1.0):
    from io import BytesIO
    from PIL import Image
    im = Image.open(BytesIO(raw_png)).convert('RGBA')
    px = list(im.get_flattened_data()) if hasattr(im, 'get_flattened_data') else list(im.getdata())
    out_px = []
    for _, _, _, a in px:
        if a == 0:
            out_px.append((0, 0, 0, 0))
        else:
            na = a if alpha_boost == 1.0 else min(255, int(a * alpha_boost + 0.5))
            out_px.append((255, 255, 255, na))
    im.putdata(out_px)
    buf = BytesIO()
    im.save(buf, 'PNG', optimize=True)
    return buf.getvalue()

if __name__ == '__main__':
    import hashlib
    stock = base.KIT.parent / 'unpacked/tft_main/firmware_rv32.bin'
    if hashlib.sha256(stock.read_bytes()).hexdigest() != '06aa1058279661b3d5b52501406e9ecdab3339b4d4e768c31594db4d7379fff3':
        raise RuntimeError('CPU counters require verified stock 1945')

    original = pack.OUT / 'asuka_os26.rfs'
    asset_src = base.KIT / 'os2_v35'
    pack.OUT, pack.SRC = OUT, base.KIT / 'os3_v146'
    pack.SAFE_SLOT_BIN, pack.STOCK_OS_ONLY_BIN = SAFE_SLOT_BIN, STOCK_OS_ONLY_BIN
    pack.QEMU_BIN = OUT / 'simulator' / 'Asuka-OS4-OS41-V146-QEMU.sim'

    def compile_v146_wrapper(unpacked, src_file, work_dir):
        fw_path, info = base.compile_clean_slate_firmware(unpacked, work_dir, src_file)
        used = int(info['custom_module_bytes'])
        if used > 0x29680:
            raise RuntimeError(f'DEAD_TEXT overflow: {used} > {0x29680}')
        if int(info['dead_bss_used_bytes']) > 0x1000:
            raise RuntimeError(f"DEAD_BSS overflow: {info['dead_bss_used_bytes']} > {0x1000}")
        return fw_path, info, used
    pack.compile_os2_v26 = compile_v146_wrapper

    import re
    def retired(k):
        return re.fullmatch(r"skin/asuka_os/v_(?:(?:big|sel|row)(?:page|cat|key|act|item|val|gear)[0-9]+|(?:desc|hint)[0-9]+)[.]png", k) or k in {
          'skin/asuka_os/v_cp.jpg', 'skin/asuka_os/v_settings.jpg', 'skin/asuka_os/v_menu.jpg'}
    def trim(data): return {k: v for k, v in data.items() if not retired(k)}
    additions = ["ring.jpg", "ring_hint.png", "ring_row.png", "ring_sel.png", "ring_val.png", "ring_big.png"]
    additions.extend(sorted(p.name for p in asset_src.glob("hud*.png")))

    import base64, subprocess, json
    compact = {}
    def to_yuv420_jpg(raw_jpg):
        from io import BytesIO
        from PIL import Image
        im = Image.open(BytesIO(raw_jpg)).convert('RGB')
        buf = BytesIO()
        im.save(buf, 'JPEG', quality=92, subsampling=2, optimize=False, progressive=False)
        return buf.getvalue()

    def with_standby(root):
        files = read_rom(original.read_bytes()[128:])
        files.pop('skin/asuka_os/v_hint19.png', None)
        files['skin/asuka_os/v_cp29.jpg'] = to_yuv420_jpg((pack.SRC / 'v_cp29.jpg').read_bytes())
        for jk in ('skin/asuka_os/v_info.jpg', 'skin/asuka_os/v_rad.jpg'):
            if jk in files:
                files[jk] = to_yuv420_jpg(files[jk])

        for name in additions:
            raw = (asset_src / name).read_bytes()
            if name.startswith('hud') and name.endswith('.png') and len(name) == 10:
                idx = int(name[3:6])
                if 68 <= idx <= 75:
                    raw = recolor_arc_png(raw, alpha_boost=1.08)
                elif 76 <= idx <= 131:
                    raw = recolor_arc_png(raw, alpha_boost=1.0)
            files["skin/asuka_os/" + name] = raw
        icons = [base64.b64encode(files[f"skin/asuka_os/lamp_{key}_1.png"]).decode()
                 for key in ("position", "low", "high", "fog")]
        encoded = subprocess.check_output(
            ["node", str(asset_src / "compact.cjs")],
            input=json.dumps(icons).encode()
        ).splitlines()
        assert len(encoded) == 6
        for i, data in enumerate(encoded):
            compact[f"skin/asuka_os/small{i}.png"] = base64.b64decode(data)
        for path in sorted(list(pack.SRC.glob("v39_*.png")) + list(pack.SRC.glob("w[0-9][0-9].png"))):
            compact["skin/asuka_os/" + path.name] = path.read_bytes()
        compact["skin/asuka_os/hud015.png"] = subprocess.check_output(["node", str(pack.SRC / "ready.cjs")])
        compact.update(runpy.run_path(str(pack.SRC / "menu_assets.py"))["assets"]())
        compact["skin/asuka_os/mios.rfs"] = runpy.run_path(str(pack.SRC / "mios_assets.py"))["build_mios_rfs"](files)
        files.update(compact)
        from v64_assets import omit
        data = trim(files)
        expected = json.loads((base.KIT / "v64_omit.json").read_text())
        actual = {k: hashlib.sha256(v).hexdigest() for k, v in data.items() if omit(k)}
        if actual != expected:
            raise RuntimeError("asset inventory changed")
        retired_theme = {"skin/ani_frames/asuka24/" + name + ".jpg"
                         for name in [f"{i:03d}" for i in range(192)] + ["left", "right"]}
        retired_theme.update(["skin/asuka_os/v_val2.png", "skin/asuka_os/v_val3.png"])
        from retired107 import retired
        retired_theme.update(retired)
        assert retired_theme <= data.keys()
        from compact107 import compact as reduce_files
        return reduce_files({k: v for k, v in data.items() if k not in expected and k not in retired_theme})

    pack.extract_asuka_only_files = with_standby

    import io, contextlib, tempfile, gzip
    from pathlib import Path
    original_pack = pack.pack_custom_container
    def isolated_pack(parts, dest):
        if dest != pack.QEMU_BIN:
            return original_pack(parts, dest)
        dest.parent.mkdir(parents=True, exist_ok=True)
        with tempfile.TemporaryDirectory(dir=dest.parent) as tmp:
            raw = Path(tmp) / "internal.stage"
            meta = original_pack(parts, raw)
            archive = raw.with_suffix(".gz")
            archive.write_bytes(gzip.compress(raw.read_bytes(), compresslevel=6, mtime=0))
            if hashlib.sha256(gzip.decompress(archive.read_bytes())).hexdigest() != meta["checksums"]["sha256"]:
                raise RuntimeError("sim archive mismatch")
            os.replace(archive, dest)
            meta["path"] = str(dest)
            return meta
    pack.pack_custom_container = isolated_pack
    runpy.run_path(str(pack.SRC / 'fx_assets.py'))['install'](base, pack.SRC)
    output = io.StringIO()
    with contextlib.redirect_stdout(output):
        pack.main()
    for line in output.getvalue().splitlines():
        if 'Module bytes' not in line:
            print(line.replace('Asuka OS 2.6', 'ASUKA-OS4-OS41-V146'))
